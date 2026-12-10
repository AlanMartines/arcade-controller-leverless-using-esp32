#!/usr/bin/env python3
"""Confere as bibliotecas de terceiros copiadas em docs/ (vendor) contra docs/vendor.json.

    python3 firmware/tools/conferir_vendor.py            # offline: sha256 de cada arquivo
    python3 firmware/tools/conferir_vendor.py --rede     # + baixa o .tgz do npm e compara
    python3 firmware/tools/conferir_vendor.py --regravar NOME --tgz ARQ.tgz
        # usado pelo atualizar_vendor.sh: copia os arquivos do pacote e regrava a entrada

docs/vendor.json, uma entrada por pacote:
  nome, versao, licenca (SPDX), tarball (URL do registro npm), integrity
  (sha512 do .tgz, como o npm publica), destino (pasta no repositório), origem
  (pasta dentro do .tgz), incluir (opcional: só estes arquivos da origem),
  licenca_arquivo {de, para} e arquivos {nome: sha256}.

Confere: cada arquivo listado existe com o sha256 certo; nenhum arquivo a mais
no destino (fora o texto da licença); com --rede, o .tgz bate com o integrity
e cada arquivo é idêntico ao do pacote. Só a biblioteca padrão.
"""
import argparse
import base64
import hashlib
import io
import json
import pathlib
import sys
import tarfile
import urllib.request

RAIZ = pathlib.Path(__file__).resolve().parents[2]
VENDOR = RAIZ / "docs" / "vendor.json"


def sha256(dados):
    return hashlib.sha256(dados).hexdigest()


def integrity(dados):
    return "sha512-" + base64.b64encode(hashlib.sha512(dados).digest()).decode()


def ler():
    return json.loads(VENDOR.read_text(encoding="utf-8"))


def membros(tgz_bytes, origem):
    """{nome relativo à origem: bytes} dos arquivos regulares do .tgz."""
    out = {}
    with tarfile.open(fileobj=io.BytesIO(tgz_bytes), mode="r:gz") as tar:
        for m in tar.getmembers():
            if not m.isfile():
                continue
            out[m.name] = tar.extractfile(m).read()
    pref = origem.rstrip("/") + "/"
    return {k[len(pref):]: v for k, v in out.items() if k.startswith(pref) and "/" not in k[len(pref):]}, out


def conferir(pacote, erros, rede):
    destino = RAIZ / pacote["destino"]
    nome = f"{pacote['nome']}@{pacote['versao']}"
    lic = pacote.get("licenca_arquivo", {}).get("para")
    for arq, esperado in sorted(pacote["arquivos"].items()):
        caminho = destino / arq
        if not caminho.is_file():
            erros.append(f"{nome}: falta {pacote['destino']}/{arq}")
        elif sha256(caminho.read_bytes()) != esperado:
            erros.append(f"{nome}: {pacote['destino']}/{arq} mudou (sha256 diferente do vendor.json)")
    if destino.is_dir():
        extras = sorted(p.name for p in destino.iterdir()
                        if p.is_file() and p.name not in pacote["arquivos"] and p.name != lic)
        for e in extras:
            erros.append(f"{nome}: {pacote['destino']}/{e} não está no vendor.json")
    if lic and not (destino / lic).is_file():
        erros.append(f"{nome}: falta o texto da licença {pacote['destino']}/{lic}")
    if not rede:
        return
    with urllib.request.urlopen(pacote["tarball"], timeout=60) as r:  # noqa: S310 (URL fixa do JSON)
        tgz = r.read()
    if integrity(tgz) != pacote["integrity"]:
        erros.append(f"{nome}: o .tgz do registro não bate com o integrity do vendor.json")
        return
    arquivos, todos = membros(tgz, pacote["origem"])
    for arq, esperado in pacote["arquivos"].items():
        if arq not in arquivos:
            erros.append(f"{nome}: {arq} não existe em {pacote['origem']}/ no pacote")
        elif sha256(arquivos[arq]) != esperado:
            erros.append(f"{nome}: {arq} diferente do pacote publicado")
    de = pacote.get("licenca_arquivo", {}).get("de")
    if de and lic and (destino / lic).is_file() and todos.get(de) != (destino / lic).read_bytes():
        erros.append(f"{nome}: {lic} diferente de {de} do pacote")


def regravar(nome, tgz_arq):
    dados = ler()
    pacote = next((p for p in dados["pacotes"] if p["nome"] == nome), None)
    if not pacote:
        sys.exit(f"erro: {nome} não está em docs/vendor.json (acrescente a entrada à mão primeiro)")
    tgz = pathlib.Path(tgz_arq).read_bytes()
    with tarfile.open(fileobj=io.BytesIO(tgz), mode="r:gz") as tar:
        pj = json.loads(tar.extractfile("package/package.json").read())
    arquivos, todos = membros(tgz, pacote["origem"])
    arquivos = {k: v for k, v in arquivos.items() if k.endswith((".js", ".mjs", ".css"))}
    if pacote.get("incluir"):  # só parte da pasta (o build do three.js tem dezenas de arquivos)
        falta = [k for k in pacote["incluir"] if k not in arquivos]
        if falta:
            sys.exit(f"erro: {', '.join(falta)} não existe(m) em {pacote['origem']}/ no pacote")
        arquivos = {k: arquivos[k] for k in pacote["incluir"]}
    if not arquivos:
        sys.exit(f"erro: nada em {pacote['origem']}/ no pacote")
    destino = RAIZ / pacote["destino"]
    lic = pacote.get("licenca_arquivo", {})
    # Só os arquivos que a versão anterior listava saem; nada mais da pasta é tocado.
    for antigo in pacote.get("arquivos", {}):
        (destino / antigo).unlink(missing_ok=True)
    destino.mkdir(parents=True, exist_ok=True)
    for arq, conteudo in sorted(arquivos.items()):
        (destino / arq).write_bytes(conteudo)
    if lic.get("de") in todos:
        (destino / lic["para"]).write_bytes(todos[lic["de"]])
    pacote["versao"] = pj["version"]
    pacote["tarball"] = f"https://registry.npmjs.org/{nome}/-/{nome.split('/')[-1]}-{pj['version']}.tgz"
    pacote["integrity"] = integrity(tgz)
    pacote["arquivos"] = {k: sha256(v) for k, v in sorted(arquivos.items())}
    VENDOR.write_text(json.dumps(dados, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"ok: {nome}@{pj['version']}: {len(arquivos)} arquivos em {pacote['destino']}; "
          "atualize a versão no REUSE.toml, no THIRD_PARTY_NOTICES.txt e confira o site")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--rede", action="store_true", help="baixa os .tgz do npm e compara")
    ap.add_argument("--regravar", metavar="NOME", help="regrava a entrada NOME a partir de --tgz")
    ap.add_argument("--tgz", help=".tgz do npm pack (com --regravar)")
    args = ap.parse_args()
    if args.regravar:
        if not args.tgz:
            ap.error("--regravar precisa de --tgz")
        regravar(args.regravar, args.tgz)
        return 0
    erros = []
    dados = ler()
    for pacote in dados["pacotes"]:
        conferir(pacote, erros, args.rede)
    for e in erros:
        print(f"erro: {e}", file=sys.stderr)
    if erros:
        return 1
    resumo = ", ".join(f"{p['nome']}@{p['versao']} ({len(p['arquivos'])})" for p in dados["pacotes"])
    print(f"ok: vendor igual ao docs/vendor.json{' e ao registro npm' if args.rede else ''}: {resumo}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

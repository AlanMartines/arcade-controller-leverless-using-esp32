#!/usr/bin/env python3
"""Confere se a versão está igual em todos os lugares e se o gravador web não
escreve na NVS.

    python3 firmware/tools/conferir_versao.py [--tag vX.Y.Z] [--notas ARQUIVO]

Confere:
  - firmware/VERSION é X.Y.Z (SemVer);
  - firmware/lib/core/src/version.h (e a cópia do sketch, se existir) tem os
    mesmos MAJOR, MINOR, PATCH e STRING;
  - docs/gravar/manifest.json tem a mesma versão, as partes existem e nenhuma
    cai na NVS (faixa lida da partitions.bin publicada; sem ela, 0x9000–0xDFFF);
  - CHANGELOG.md tem a seção [Não lançado] e a seção [X.Y.Z] - AAAA-MM-DD, que é
    a primeira versão lançada da lista;
  - com --tag, a tag é vX.Y.Z.

--notas ARQUIVO escreve o texto da seção [X.Y.Z] do CHANGELOG (o corpo da
release, usado pelo release.yml em body_path).

Sai com código 1 e uma linha "erro:" por problema.
"""
import argparse
import json
import pathlib
import re
import struct
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
VERSION = RAIZ / "firmware" / "VERSION"
HEADERS = [
    RAIZ / "firmware" / "lib" / "core" / "src" / "version.h",
    RAIZ / "firmware" / "arduino" / "leverless" / "version.h",
]
MANIFEST = RAIZ / "docs" / "gravar" / "manifest.json"
CHANGELOG = RAIZ / "CHANGELOG.md"
NVS_PADRAO = [(0x9000, 0xE000)]
SEMVER = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")
SECAO = re.compile(r"^## \[([^\]]+)\](?:\s+-\s+(\S+))?\s*$")


def ler_versao(erros):
    if not VERSION.is_file():
        erros.append(f"falta {VERSION.relative_to(RAIZ)}")
        return None
    versao = VERSION.read_text(encoding="utf-8").strip()
    if not SEMVER.match(versao):
        erros.append(f"firmware/VERSION não é X.Y.Z: '{versao}'")
        return None
    return versao


def conferir_header(caminho, versao, erros):
    texto = caminho.read_text(encoding="utf-8")
    nome = caminho.relative_to(RAIZ)
    esperado = dict(zip(("MAJOR", "MINOR", "PATCH"), SEMVER.match(versao).groups()))
    for campo, valor in esperado.items():
        m = re.search(rf"#define\s+FW_VERSION_{campo}\s+(\d+)", texto)
        if not m or m.group(1) != valor:
            erros.append(f"{nome}: FW_VERSION_{campo} diferente de {valor}")
    m = re.search(r'#define\s+FW_VERSION_STRING\s+"([^"]*)"', texto)
    if not m or m.group(1) != versao:
        erros.append(f'{nome}: FW_VERSION_STRING diferente de "{versao}"')


def faixas_nvs(tabela):
    """Faixas [início, fim) das partições NVS (tipo 1, subtipo 2) da tabela."""
    if not tabela or not tabela.is_file():
        return NVS_PADRAO
    dados = tabela.read_bytes()
    achadas = []
    for i in range(0, len(dados) - 31, 32):
        if dados[i:i + 2] != b"\xaa\x50":
            continue
        _, tipo, subtipo, offset, tamanho = struct.unpack_from("<HBBII", dados, i)
        if tipo == 1 and subtipo == 2:
            achadas.append((offset, offset + tamanho))
    return achadas or NVS_PADRAO


def conferir_manifest(versao, erros):
    if not MANIFEST.is_file():
        erros.append(f"falta {MANIFEST.relative_to(RAIZ)}")
        return
    try:
        manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    except json.JSONDecodeError as e:
        erros.append(f"manifest.json inválido: {e}")
        return
    if manifest.get("version") != versao:
        erros.append(f"manifest.json: version '{manifest.get('version')}' diferente de {versao}")
    partes = [p for b in manifest.get("builds", []) for p in b.get("parts", [])]
    if not partes:
        erros.append("manifest.json: nenhuma parte em builds[].parts")
        return
    arquivos = []
    tabela = None
    for parte in partes:
        caminho = (MANIFEST.parent / parte.get("path", "")).resolve()
        offset = parte.get("offset")
        if not isinstance(offset, int):
            erros.append(f"manifest.json: offset de {parte.get('path')} não é número")
            continue
        if not caminho.is_file():
            erros.append(f"manifest.json: falta {parte.get('path')}")
            continue
        if offset == 0x8000:
            tabela = caminho
        arquivos.append((offset, caminho))
    for ini_nvs, fim_nvs in faixas_nvs(tabela):
        for offset, caminho in arquivos:
            fim = offset + caminho.stat().st_size
            if offset < fim_nvs and fim > ini_nvs:
                erros.append(
                    f"manifest.json: {caminho.name} (0x{offset:x}–0x{fim - 1:x}) cai na NVS "
                    f"(0x{ini_nvs:x}–0x{fim_nvs - 1:x}); o gravador apagaria a configuração"
                )


def secoes_changelog():
    """Lista (nome, data, linhas) de cada seção "## [...]" do CHANGELOG."""
    secoes = []
    for linha in CHANGELOG.read_text(encoding="utf-8").splitlines():
        m = SECAO.match(linha)
        if m:
            secoes.append((m.group(1), m.group(2), []))
        elif linha.startswith("## "):
            secoes.append((linha[3:].strip(), None, []))
        elif secoes:
            secoes[-1][2].append(linha)
    return secoes


def conferir_changelog(versao, erros):
    if not CHANGELOG.is_file():
        erros.append("falta CHANGELOG.md")
        return None
    secoes = secoes_changelog()
    nomes = [s[0] for s in secoes]
    if "Não lançado" not in nomes:
        erros.append("CHANGELOG.md: falta a seção ## [Não lançado]")
    lancadas = [s for s in secoes if SEMVER.match(s[0])]
    if not lancadas:
        erros.append("CHANGELOG.md: nenhuma versão lançada")
        return None
    if lancadas[0][0] != versao:
        erros.append(f"CHANGELOG.md: a última versão é {lancadas[0][0]}, mas firmware/VERSION é {versao}")
    for nome, data, _ in lancadas:
        if not data or not re.fullmatch(r"\d{4}-\d{2}-\d{2}", data):
            erros.append(f"CHANGELOG.md: a seção [{nome}] não tem data AAAA-MM-DD")
    for nome, _, linhas in lancadas:
        if nome == versao:
            return "\n".join(linhas).strip() + "\n"
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tag", help="tag da release (ex.: v2.1.0)")
    ap.add_argument("--notas", type=pathlib.Path, help="escreve aqui a seção da versão no CHANGELOG")
    args = ap.parse_args()

    erros = []
    versao = ler_versao(erros)
    notas = None
    if versao:
        for h in HEADERS:
            if h.is_file():
                conferir_header(h, versao, erros)
            elif h == HEADERS[0]:
                erros.append(f"falta {h.relative_to(RAIZ)}")
        conferir_manifest(versao, erros)
        notas = conferir_changelog(versao, erros)
        if args.tag is not None and args.tag != f"v{versao}":
            erros.append(f"tag {args.tag} diferente de v{versao} (firmware/VERSION)")
    if args.notas is not None:
        if notas and notas.strip():
            args.notas.write_text(notas, encoding="utf-8")
        else:
            erros.append(f"CHANGELOG.md: seção [{versao}] vazia ou ausente; sem notas da release")

    for e in erros:
        print(f"erro: {e}", file=sys.stderr)
    if erros:
        return 1
    print(f"ok: versão {versao} igual em VERSION, version.h, manifest.json e CHANGELOG; nenhuma parte na NVS")
    return 0


if __name__ == "__main__":
    sys.exit(main())

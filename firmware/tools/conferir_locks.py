#!/usr/bin/env python3
"""Confere os locks Python com hash e a versão do Python deles (A-P2.21).

    python3 firmware/tools/conferir_locks.py

Para cada par .in/.txt (firmware/requirements-ci, firmware/ferramentas-ci e
case/requirements):
  - a pasta tem .python-version, e a versão é a mesma do --python-version do
    comando no cabeçalho do .txt e do comando citado no .in. O Dependabot lê o
    .python-version da pasta: sem ele, resolve com outro Python e falha (foi o
    caso do numpy 2.5, que exige 3.12);
  - toda dependência do .txt tem --hash (o CI instala com --require-hashes);
  - cada versão fixada no .in ("nome==versão") é a mesma do .txt. Se o
    Dependabot subir só o .txt, isto acusa: acerte o .in e regere o .txt com o
    comando do cabeçalho.

Sai com código 1 e uma linha "erro:" por problema.
"""
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
LOCKS = [
    RAIZ / "firmware" / "requirements-ci",
    RAIZ / "firmware" / "ferramentas-ci",
    RAIZ / "case" / "requirements",
]
PIN = re.compile(r"^([A-Za-z0-9][A-Za-z0-9._-]*)(?:\[[^\]]*\])?==([^\s;\\]+)")


def norm(nome):
    return re.sub(r"[-_.]+", "-", nome).lower()


def pins(linhas):
    out = {}
    for linha in linhas:
        m = PIN.match(linha.strip())
        if m:
            out[norm(m.group(1))] = m.group(2)
    return out


def conferir(base, erros):
    rel = base.relative_to(RAIZ)
    arq_in, arq_txt = base.with_suffix(".in"), base.with_suffix(".txt")
    pv = base.parent / ".python-version"
    faltam = [a for a in (arq_in, arq_txt, pv) if not a.is_file()]
    for a in faltam:
        erros.append(f"falta {a.relative_to(RAIZ)} ({rel})")
    if faltam:
        return 0
    versao = pv.read_text(encoding="utf-8").strip()
    if not re.fullmatch(r"3\.\d+", versao):
        erros.append(f"{pv.relative_to(RAIZ)}: esperado 3.N (ex.: 3.12), achado '{versao}'")
    txt = arq_txt.read_text(encoding="utf-8").splitlines()
    ini = arq_in.read_text(encoding="utf-8").splitlines()
    cab = " ".join(l for l in txt[:4] if l.startswith("#"))
    m = re.search(r"uv pip compile .*--python-version (\S+)", cab)
    if not m:
        erros.append(f"{arq_txt.relative_to(RAIZ)}: cabeçalho sem o comando 'uv pip compile ... --python-version'")
    elif m.group(1) != versao:
        erros.append(f"{arq_txt.relative_to(RAIZ)}: gerado com --python-version {m.group(1)}, "
                     f"mas {pv.relative_to(RAIZ)} diz {versao}")
    if "--generate-hashes" not in cab:
        erros.append(f"{arq_txt.relative_to(RAIZ)}: cabeçalho sem --generate-hashes")
    m = re.search(r"--python-version (\S+)", " ".join(l for l in ini if l.startswith("#")))
    if not m or m.group(1) != versao:
        erros.append(f"{arq_in.relative_to(RAIZ)}: o comando citado no cabeçalho deveria usar "
                     f"--python-version {versao}")

    # cada requisito do .txt com hash (o bloco vai até a próxima linha de requisito)
    atual = None
    com_hash = {}
    for linha in txt:
        mm = PIN.match(linha)
        if mm:
            atual = norm(mm.group(1))
            com_hash[atual] = "--hash=" in linha
        elif atual and "--hash=" in linha:
            com_hash[atual] = True
    for nome, tem in sorted(com_hash.items()):
        if not tem:
            erros.append(f"{arq_txt.relative_to(RAIZ)}: {nome} sem --hash")
    if not com_hash:
        erros.append(f"{arq_txt.relative_to(RAIZ)}: nenhum requisito")

    fixados, travados = pins(ini), pins(txt)
    for nome, v in sorted(fixados.items()):
        if nome not in travados:
            erros.append(f"{arq_txt.relative_to(RAIZ)}: falta {nome} (fixado em {arq_in.name})")
        elif travados[nome] != v:
            erros.append(f"{nome}: {arq_in.name} fixa {v} e {arq_txt.name} tem {travados[nome]}; "
                         f"acerte o .in e regere o .txt com o comando do cabeçalho")
    return len(travados)


def main():
    erros = []
    resumo = []
    for base in LOCKS:
        antes = len(erros)
        n = conferir(base, erros)
        if len(erros) == antes:
            resumo.append(f"{base.relative_to(RAIZ)} ({n} pacotes)")
    for e in erros:
        print(f"erro: {e}")
    if erros:
        return 1
    print("ok: locks com hash e .python-version em dia: " + ", ".join(resumo))
    return 0


if __name__ == "__main__":
    sys.exit(main())

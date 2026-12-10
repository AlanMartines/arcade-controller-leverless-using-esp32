#!/usr/bin/env python3
"""Versões fixadas fora do Dependabot (A-P3.50).

    python3 firmware/tools/conferir_versoes_fixas.py [--hoje AAAA-MM-DD] [--meses 6]

Confere:
  - toda "image: kicad/kicad:..." dos workflows é igual ao FROM de
    .github/docker/kicad/Dockerfile (o Dockerfile existe só para o Dependabot
    avisar de imagem nova; quando ele subir o FROM, esta conferência mostra
    onde trocar);
  - cada item de .github/versoes-fixadas.json aparece, como está, em cada
    arquivo listado (uma versão trocada num lugar só vira erro);
  - aviso (não erro) para item com "revisar_desde" mais velho que --meses;
  - aviso se o pytest de case/testes/requirements.txt for diferente do de
    firmware/ferramentas-ci.in.

Sai com código 1 e uma linha "erro:" por problema.
"""
import argparse
import datetime
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
DOCKERFILE = RAIZ / ".github" / "docker" / "kicad" / "Dockerfile"
REGISTRO = RAIZ / ".github" / "versoes-fixadas.json"
WORKFLOWS = RAIZ / ".github" / "workflows"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--hoje", type=datetime.date.fromisoformat, default=datetime.date.today())
    ap.add_argument("--meses", type=int, default=6)
    args = ap.parse_args()
    erros, avisos, ok = [], [], []

    m = re.search(r"^FROM\s+(kicad/kicad:\S+)", DOCKERFILE.read_text(encoding="utf-8"), re.M) \
        if DOCKERFILE.is_file() else None
    if not m:
        erros.append(f"{DOCKERFILE.relative_to(RAIZ)}: sem a linha FROM kicad/kicad:...")
    else:
        ref = m.group(1)
        if "@sha256:" not in ref:
            erros.append(f"{DOCKERFILE.relative_to(RAIZ)}: a imagem precisa do digest (@sha256:...)")
        usos = 0
        for wf in sorted(WORKFLOWS.glob("*.yml")):
            for n, linha in enumerate(wf.read_text(encoding="utf-8").splitlines(), 1):
                mm = re.search(r"image:\s*(kicad/kicad:\S+)", linha)
                if mm:
                    usos += 1
                    if mm.group(1) != ref:
                        erros.append(f"{wf.relative_to(RAIZ)}:{n}: {mm.group(1)} diferente do Dockerfile ({ref})")
        ok.append(f"imagem do KiCad igual em {usos} lugar(es) dos workflows e no Dockerfile")

    registro = json.loads(REGISTRO.read_text(encoding="utf-8"))
    limite = args.hoje - datetime.timedelta(days=round(args.meses * 30.44))
    for item in registro["itens"]:
        for arq in item["arquivos"]:
            caminho = RAIZ / arq
            if not caminho.is_file() or item["valor"] not in caminho.read_text(encoding="utf-8"):
                erros.append(f"{arq}: não tem '{item['valor']}' ({item['nome']}); acerte o arquivo e "
                             f"{REGISTRO.relative_to(RAIZ)} juntos")
        desde = datetime.date.fromisoformat(item["revisar_desde"])
        if desde < limite:
            avisos.append(f"{item['nome']}: fixado/revisto em {desde}, há mais de {args.meses} meses; "
                          f"confira {item['fonte']}")
    ok.append(f"{len(registro['itens'])} versões fixadas à mão iguais nos workflows")

    def pytest_de(arq):
        mm = re.search(r"^pytest==(\S+)", arq.read_text(encoding="utf-8"), re.M) if arq.is_file() else None
        return mm.group(1) if mm else None
    a, b = pytest_de(RAIZ / "case" / "testes" / "requirements.txt"), pytest_de(RAIZ / "firmware" / "ferramentas-ci.in")
    if a and b and a != b:
        avisos.append(f"pytest {a} em case/testes/requirements.txt e {b} em firmware/ferramentas-ci.in")

    for t in avisos:
        print(f"::warning::{t}")
    for t in ok:
        print(f"ok: {t}")
    for t in erros:
        print(f"erro: {t}")
    return 1 if erros else 0


if __name__ == "__main__":
    sys.exit(main())

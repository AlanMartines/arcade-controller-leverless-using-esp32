#!/usr/bin/env python3
"""Lista as regras de torneio conferidas há mais de N meses (R2-P2.17).

    python3 firmware/tools/regras_idade.py [--meses 6] [--hoje AAAA-MM-DD] [--falhar]

Lê:
  - docs/regras.json: a "data" de cada jogo (dia em que a regra foi conferida);
  - docs/torneio.md: a tabela de fontes (| F1 | ... | [dd/mm/aaaa](https://web.archive.org/...) |),
    usando a data de acesso ("Acesso em dd/mm/aaaa") e a data de cada cópia do Wayback.

Imprime uma linha por item vencido. Sai com 0, ou com 1 se --falhar e houver
algo vencido (o lychee.yml usa isso para abrir uma issue). Regulamentos mudam
a cada temporada: este script só lembra de reler, não confere o conteúdo.
"""
import argparse
import datetime
import json
import pathlib
import re
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
REGRAS = RAIZ / "docs" / "regras.json"
TORNEIO = RAIZ / "docs" / "torneio.md"


def menos_meses(data, meses):
    ano, mes = divmod(data.year * 12 + data.month - 1 - meses, 12)
    dia = min(data.day, [31, 29 if ano % 4 == 0 and (ano % 100 or ano % 400 == 0) else 28, 31, 30, 31, 30,
                         31, 31, 30, 31, 30, 31][mes])
    return datetime.date(ano, mes + 1, dia)


def br(texto):
    d, m, a = (int(x) for x in texto.split("/"))
    return datetime.date(a, m, d)


def itens_regras():
    if not REGRAS.is_file():
        return []
    dados = json.loads(REGRAS.read_text(encoding="utf-8"))
    out = []
    for jogo in dados.get("jogos", []):
        if not jogo.get("fonte"):
            continue  # "Livre": sem regra
        try:
            data = datetime.date.fromisoformat(jogo["data"])
        except (KeyError, ValueError):
            out.append((None, f"docs/regras.json: {jogo.get('nome')} sem data AAAA-MM-DD"))
            continue
        out.append((data, f"docs/regras.json: {jogo['nome']} (conferida em {data.isoformat()})"))
    return out


def itens_torneio():
    if not TORNEIO.is_file():
        return []
    texto = TORNEIO.read_text(encoding="utf-8")
    out = []
    acesso = re.search(r"Acesso em (\d{2}/\d{2}/\d{4})", texto)
    if acesso:
        out.append((br(acesso.group(1)), f"docs/torneio.md: acesso às fontes em {acesso.group(1)}"))
    for linha in texto.splitlines():
        m = re.match(r"^\|\s*(F\d+)\s*\|", linha)
        if not m:
            continue
        copias = re.findall(r"\[(?:[A-Za-z-]+, )?(\d{2}/\d{2}/\d{4})\]\(https://web\.archive\.org/", linha)
        if not copias:
            out.append((None, f"docs/torneio.md: fonte {m.group(1)} sem cópia no Wayback"))
            continue
        recente = max(br(c) for c in copias)
        out.append((recente, f"docs/torneio.md: fonte {m.group(1)} (cópia mais nova de {recente.isoformat()})"))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--meses", type=int, default=6)
    ap.add_argument("--hoje", type=datetime.date.fromisoformat, default=datetime.date.today())
    ap.add_argument("--falhar", action="store_true", help="sai com 1 se algo estiver vencido")
    args = ap.parse_args()

    limite = menos_meses(args.hoje, args.meses)
    itens = itens_regras() + itens_torneio()
    vencidos = [t for d, t in itens if d is None or d < limite]
    for t in vencidos:
        print(f"vencido: {t}")
    print(f"{len(itens)} itens; {len(vencidos)} com mais de {args.meses} meses (antes de {limite.isoformat()})")
    return 1 if vencidos and args.falhar else 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Tabelas de docs/case-variantes.md geradas dos relatorio.json (A-P2.35).

Massas, centro de gravidade e a contagem de parafusos, insertos e chapas de
lastro mudam a cada mudança do gerador; copiados à mão, divergiam dos
relatórios. Este script reescreve os blocos entre os marcadores

    <!-- tabela gerada: <nome> (case/tabelas_docs.py) -->
    ...
    <!-- fim da tabela gerada -->

    python3 case/tabelas_docs.py             # reescreve
    python3 case/tabelas_docs.py --conferir  # só confere (sai com 1 se divergir)

Rode depois de gerar o case (padrão e --variantes). Sem CadQuery.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import re
import sys

AQUI = pathlib.Path(__file__).resolve().parent
SAIDA = AQUI / "saida"
DOC = AQUI.parent / "docs" / "case-variantes.md"

# (rótulo, pasta em saida/variantes/ ou "" para o padrão)
LINHAS_MASSA = (
    ("Padrão", ""), ("`--terminal-bandeira`", "terminal_bandeira"), ("`--alavanca`", "alavanca"),
    ("`--carrier-v2`", "carrier_v2"), ("`--alavanca --carrier-v2`", "alavanca_carrier_v2"),
    ("`--tapete`", "tapete"), ("`--layout compacto`", "layout_compacto"),
)


def _num(v, casas=1) -> str:
    """Número no formato do texto (vírgula decimal, sinal de menos tipográfico)."""
    s = f"{v:.{casas}f}" if isinstance(v, float) and casas else f"{round(v)}"
    return s.replace("-", "−").replace(".", ",")


def _rel(pasta: str) -> dict:
    arq = (SAIDA / "variantes" / pasta if pasta else SAIDA) / "relatorio.json"
    return json.loads(arq.read_text(encoding="utf-8"))


def _rotulo(rel: dict) -> str:
    args = rel.get("origem", {}).get("argumentos", [])
    return f"`{' '.join(args)}`" if args else "Padrão"


def tabela_massas() -> str:
    out = ["| Versão | Sem lastro | Com lastro | Centro de gravidade com lastro (x, y, z) |", "|---|---|---|---|"]
    for rotulo, pasta in LINHAS_MASSA:
        m = _rel(pasta)["massa"]
        x, y, z = m["centro_de_gravidade_com_lastro_mm"]
        cx, cy = m["centro_do_contorno_mm"]
        out.append(f"| {rotulo} | {m['total_sem_lastro_g']} g | {m['total_com_lastro_g']} g | "
                   f"{_num(x)}; {_num(y)}; {_num(z)} mm (centro do contorno: {_num(cx)}; {_num(cy)}) |")
    return "\n".join(out)


def _fixacao(rel: dict) -> tuple[str, int, int]:
    n = len(rel["ressaltos"])
    tipo = "M3 × 12 por baixo" if "parafusos_por_baixo" in rel else "M3 × 8 por cima"
    insertos = n + rel.get("alcapao", {}).get("insertos_m3", 0)
    return tipo, n, insertos


def tabela_fixacao() -> str:
    out = ["| Versão | Parafusos do tampo | Insertos M3 (tampo + alçapão) | Chapas de lastro (máximo, mm) | "
           "Massa sem / com lastro |", "|---|---|---|---|---|"]
    pastas = [""] + sorted(d.name for d in (SAIDA / "variantes").iterdir() if (d / "relatorio.json").exists())
    for pasta in pastas:
        rel = _rel(pasta)
        tipo, n, ins = _fixacao(rel)
        chapas = " + ".join(" × ".join(_num(v, 1 if v % 1 else 0) for v in c["chapa_maxima_mm"])
                            for c in rel["lastro"]["molduras"])
        m = rel["massa"]
        out.append(f"| {_rotulo(rel)} | {n} × {tipo} | {ins} | {chapas} | "
                   f"{m['total_sem_lastro_g']} / {m['total_com_lastro_g']} g |")
    return "\n".join(out)


TABELAS = {"massas": tabela_massas, "fixacao": tabela_fixacao}
MARCA = re.compile(r"(<!-- tabela gerada: (\w+) \(case/tabelas_docs\.py\) -->\n)(.*?)(<!-- fim da tabela gerada -->)",
                   re.S)


def atualizar(texto: str) -> str:
    return MARCA.sub(lambda m: m[1] + TABELAS[m[2]]() + "\n" + m[4], texto)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Tabelas de docs/case-variantes.md a partir dos relatorio.json.")
    ap.add_argument("--conferir", action="store_true", help="só confere; sai com 1 se o doc estiver desatualizado")
    a = ap.parse_args(argv)
    atual = DOC.read_text(encoding="utf-8")
    achadas = {m[2] for m in MARCA.finditer(atual)}
    if achadas != set(TABELAS):
        print(f"marcadores em {DOC.name}: {sorted(achadas)}; esperados {sorted(TABELAS)}", file=sys.stderr)
        return 1
    novo = atualizar(atual)
    if a.conferir:
        if novo != atual:
            print(f"{DOC.name}: tabelas desatualizadas; rode python3 case/tabelas_docs.py", file=sys.stderr)
            return 1
        print(f"ok: tabelas de {DOC.name} batem com os relatórios")
        return 0
    DOC.write_text(novo, encoding="utf-8")
    print(f"{DOC.name}: {len(achadas)} tabela(s) atualizada(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

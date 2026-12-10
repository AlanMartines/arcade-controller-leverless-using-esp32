#!/usr/bin/env python3
"""Fatia as peças do case com o PrusaSlicer (CLI) e compara tempo e
filamento com uma referência (R2-P3.13).

Falha (código 1) se alguma peça não fatiar ou se o tempo estimado ou a massa
de filamento mudarem mais que TOLERANCIA em relação a case/fatiamento_base.json.

Uso (a partir de case/):
    python fatiar.py --prusa /caminho/prusa-slicer            # compara
    python fatiar.py --prusa /caminho/prusa-slicer --gravar   # grava a referência
O executável também pode vir da variável PRUSA_SLICER. Versão fixada: 2.8.1
(a última com AppImage para Linux); outra versão muda as estimativas.
Peças: as de saida/ (padrão) e as de cada variante passada com --pasta.
"""
from __future__ import annotations

import argparse
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile

AQUI = pathlib.Path(__file__).resolve().parent
PERFIL = AQUI / "perfis" / "petg_04.ini"
BASE = AQUI / "fatiamento_base.json"
TOLERANCIA = 0.10
VERSAO = "2.8.1"
PECAS_PADRAO = ("tampo", "base", "teste_encaixe", "teste_fixacao", "pes_tpu", "guia_luz", "tampao_24", "tampao_30")


def ler_gcode(texto: str) -> dict:
    """Tempo (s) e filamento (g) dos comentários do fim do G-code."""
    tempo = re.search(r";\s*estimated printing time \(normal mode\)\s*=\s*(.+)", texto)
    gramas = re.search(r";\s*(?:total )?filament used \[g\]\s*=\s*([\d.]+)", texto)
    if not tempo or not gramas:
        raise ValueError("G-code sem 'estimated printing time' ou 'filament used [g]'")
    seg = 0
    for valor, unidade in re.findall(r"(\d+)\s*([dhms])", tempo.group(1)):
        seg += int(valor) * {"d": 86400, "h": 3600, "m": 60, "s": 1}[unidade]
    return {"tempo_s": seg, "filamento_g": round(float(gramas.group(1)), 2)}


def fatiar(prusa: str, stl: pathlib.Path) -> dict:
    with tempfile.TemporaryDirectory() as d:
        saida = pathlib.Path(d) / (stl.stem + ".gcode")
        r = subprocess.run([prusa, "--export-gcode", "--load", str(PERFIL), "--center", "128,128",
                            "--output", str(saida), str(stl)], capture_output=True, text=True)
        if r.returncode or not saida.exists():
            raise RuntimeError(f"{stl.name} não fatiou: {r.stderr.strip()[-400:]}")
        return ler_gcode(saida.read_text(errors="replace"))


def comparar(atual: dict, base: dict, tol=TOLERANCIA) -> list:
    falhas = []
    for nome, v in atual.items():
        if nome not in base:
            falhas.append(f"{nome}: sem referência (rode com --gravar)")
            continue
        for k in ("tempo_s", "filamento_g"):
            b = base[nome][k]
            if b and abs(v[k] - b) / b > tol:
                falhas.append(f"{nome}: {k} {v[k]} contra {b} (> {tol:.0%})")
    return falhas


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--prusa", default=os.environ.get("PRUSA_SLICER", "prusa-slicer"))
    ap.add_argument("--pasta", action="append", default=[], help="pasta de variante (além de saida/)")
    ap.add_argument("--gravar", action="store_true", help="grava a referência em fatiamento_base.json")
    a = ap.parse_args(argv)
    stls = [AQUI / "saida" / f"{n}.stl" for n in PECAS_PADRAO]
    for p in a.pasta:
        stls += sorted(pathlib.Path(p).glob("*.stl"))
    atual, falhas = {}, []
    for stl in stls:
        chave = str(stl.relative_to(AQUI / "saida")) if stl.is_relative_to(AQUI / "saida") else stl.name
        try:
            atual[chave] = fatiar(a.prusa, stl)
            print(f"{chave}: {atual[chave]}")
        except (RuntimeError, ValueError) as e:
            falhas.append(str(e))
    if a.gravar and not falhas:
        BASE.write_text(json.dumps({"prusaslicer": VERSAO, "perfil": PERFIL.name, "pecas": atual},
                                   indent=2, ensure_ascii=False) + "\n")
        print(f"referência gravada em {BASE.name}")
    elif not a.gravar:
        base = json.loads(BASE.read_text())["pecas"] if BASE.exists() else {}
        falhas += comparar(atual, base)
    if falhas:
        print("FALHAS:\n  " + "\n  ".join(falhas))
        return 1
    print("ok: todas as peças fatiaram" + ("" if a.gravar else f" e ficaram dentro de ±{TOLERANCIA:.0%}"))
    return 0


if __name__ == "__main__":
    sys.exit(main())

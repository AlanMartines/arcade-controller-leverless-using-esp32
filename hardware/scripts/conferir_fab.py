#!/usr/bin/env python3
"""Cruza a BOM e a CPL de fábrica com os footprints da placa (R2-P2.25, item 3).

Uso: python3 conferir_fab.py [pasta com bom-jlcpcb.csv, bom-manual.csv e cpl-jlcpcb.csv]  (padrão: ../fab)

Confere, lendo leverless_carrier.kicad_pcb pela API pcbnew:
  - toda peça da placa (menos os furos H*) aparece em exatamente uma das BOMs, com o mesmo footprint;
  - a BOM da JLCPCB tem só footprints com pad SMD, não marcados DNP, cada um com código LCSC (C + dígitos),
    e a quantidade bate com a lista de designadores;
  - a CPL tem exatamente as peças da BOM da JLCPCB, na face certa, e a posição/rotação de cada uma é a da
    placa (origem no canto de baixo à esquerda) com a correção de scripts/cpl_correcoes.csv;
  - todo footprint da CPL tem linha na tabela de correções (mesmo que seja zero).
Sai com código 1 e a lista de problemas se algo não bater.
"""
import csv
import os
import re
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import gerar_bom_cpl as g  # noqa: E402

PCB = os.path.join(HW, "leverless_carrier.kicad_pcb")
TOL_MM, TOL_DEG = 0.002, 0.5


def read_csv(path):
    with open(path, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def main(fabdir):
    errs = []
    board = pcbnew.LoadBoard(PCB)
    origin = board.GetDesignSettings().GetAuxOrigin()
    fps = {}
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        pads = list(fp.Pads())
        fps[ref] = dict(
            fp=fp.GetFPID().GetLibItemName().wx_str(),
            smd=any(p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD for p in pads),
            dnp=fp.IsDNP(),
            x=pcbnew.ToMM(fp.GetPosition().x - origin.x),
            y=-pcbnew.ToMM(fp.GetPosition().y - origin.y),
            rot=fp.GetOrientationDegrees() % 360,
            side="Bottom" if fp.IsFlipped() else "Top",
        )
    parts = {r for r in fps if not r.startswith("H")}

    jlc = read_csv(os.path.join(fabdir, "bom-jlcpcb.csv"))
    manual = read_csv(os.path.join(fabdir, "bom-manual.csv"))
    cpl = read_csv(os.path.join(fabdir, "cpl-jlcpcb.csv"))

    seen = {}
    for name, rows in (("bom-jlcpcb", jlc), ("bom-manual", manual)):
        for row in rows:
            refs = [r for r in row["Designator"].split(",") if r]
            if int(row["Quantity"]) != len(refs):
                errs.append(f"{name}: quantidade {row['Quantity']} != {len(refs)} designadores em {row['Designator']}")
            for r in refs:
                if r in seen:
                    errs.append(f"{r} aparece em {seen[r]} e em {name}")
                seen[r] = name
                if r not in fps:
                    errs.append(f"{name}: {r} não existe na placa")
                    continue
                if row["Footprint"] != fps[r]["fp"]:
                    errs.append(f"{name}: {r} com footprint {row['Footprint']}, na placa é {fps[r]['fp']}")
                if name == "bom-jlcpcb":
                    if not fps[r]["smd"]:
                        errs.append(f"bom-jlcpcb: {r} não tem pad SMD")
                    if fps[r]["dnp"]:
                        errs.append(f"bom-jlcpcb: {r} está marcado DNP na placa")
                    if not re.fullmatch(r"C\d+", row["LCSC Part #"]):
                        errs.append(f"bom-jlcpcb: {r} sem código LCSC válido ({row['LCSC Part #']!r})")
    for r in sorted(parts - set(seen)):
        errs.append(f"{r} está na placa e em nenhuma BOM")
    jlc_refs = {r for r, n in seen.items() if n == "bom-jlcpcb"}
    smd_mounted = {r for r in parts if fps[r]["smd"] and not fps[r]["dnp"]}
    for r in sorted(smd_mounted - jlc_refs):
        errs.append(f"{r} é SMD montado e não está na bom-jlcpcb")

    corrs = g.load_corrections()
    cpl_refs = set()
    for row in cpl:
        r = row["Designator"]
        if r in cpl_refs:
            errs.append(f"cpl: {r} repetido")
        cpl_refs.add(r)
        if r not in fps:
            errs.append(f"cpl: {r} não existe na placa")
            continue
        f = fps[r]
        c = g.correct(corrs, f["fp"], f["x"], f["y"], f["rot"])
        if c is None:
            errs.append(f"cpl: footprint {f['fp']} ({r}) sem linha em cpl_correcoes.csv")
            continue
        x, y = float(row["Mid X"].removesuffix("mm")), float(row["Mid Y"].removesuffix("mm"))
        if abs(x - c[0]) > TOL_MM or abs(y - c[1]) > TOL_MM:
            errs.append(f"cpl: {r} em ({x}, {y}), esperado ({c[0]:.3f}, {c[1]:.3f})")
        d = (float(row["Rotation"]) - c[2]) % 360
        if min(d, 360 - d) > TOL_DEG:
            errs.append(f"cpl: {r} com rotação {row['Rotation']}, esperado {c[2]:.0f}")
        if row["Layer"] != f["side"]:
            errs.append(f"cpl: {r} na face {row['Layer']}, na placa {f['side']}")
    if cpl_refs != jlc_refs:
        errs.append(f"cpl x bom-jlcpcb: só na CPL {sorted(cpl_refs - jlc_refs)}, só na BOM {sorted(jlc_refs - cpl_refs)}")

    if errs:
        print("conferir_fab: FALHOU")
        for e in errs:
            print("  -", e)
        return 1
    print(f"conferir_fab: OK ({len(parts)} peças; {len(jlc_refs)} na BOM/CPL da JLCPCB, "
          f"{len(parts) - len(jlc_refs)} na bom-manual; {len(cpl)} linhas na CPL com correção)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HW, "fab")))

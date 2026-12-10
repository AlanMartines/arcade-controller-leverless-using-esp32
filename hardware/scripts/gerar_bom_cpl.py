#!/usr/bin/env python3
"""BOM e CPL no formato da JLCPCB, a partir das exportações do kicad-cli (chamado por export_fab.sh).

Uso: python3 gerar_bom_cpl.py <bom-kicad.csv> <pos.csv> <pasta de saída>

Escreve na pasta de saída:
  bom-jlcpcb.csv                  só SMD montado, com código LCSC
  cpl-jlcpcb.csv                  posições das peças da bom-jlcpcb, com a correção de rotação/centro
                                  de scripts/cpl_correcoes.csv (R2-P2.29)
  bom-manual.csv                  THT de solda manual, conectores opcionais e footprints não montados
  bom-manual-bornes-plugaveis.csv a mesma lista com bornes plugáveis de 3,5 mm no lugar dos de
                                  parafuso (R2-P3.15; mesma furação, nenhuma mudança na placa)
Toda peça da CPL precisa casar com uma linha da tabela de correções (mesmo que seja zero).
"""
import csv
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

# Descrição de cada valor (coluna Comment da JLCPCB)
DESC = {
    "330": "330R 1% 0603", "10k": "10k 1% 0603 (pull-up opcional)", "1nF": "1nF 50V X7R 0603 (filtro opcional)",
    "100nF": "100nF 50V X7R 0603", "5.1k": "5.1k 1% 0603 (CC do USB-C)", "0": "0R (jumper)",
    "100k": "100k 1% 0603 (referência do SRV05-4; aceita 0R)", "2.2": "2.2R 1% 0603 (amortece o bulk do VBUS)",
    "4.7uF": "4.7uF 25V X5R 0805 (bulk do VBUS)", "1M": "1M 1% 0805 (blindagem, opção RC)",
    "4.7nF_200V": "4.7nF >=200V 0805 (blindagem, opção RC)", "0_ou_PTC_500mA": "0R 0805 (ou PTC 500mA 0805)",
    "SMAJ5.0A": "TVS SMAJ5.0A unidirecional SMA (VBUS)",
    "SS14": "Schottky SS14 40V 1A SMA", "SRV05-4": "ESD SRV05-4 SOT-23-6", "USBLC6-2SC6": "ESD USBLC6-2SC6 SOT-23-6",
    "USB_C_HRO_TYPE-C-31-M-12": "USB-C 16P HRO TYPE-C-31-M-12",
    "Borne_2P_3.5mm": "Borne de parafuso 2 vias 3,5 mm (KF350-3.5-2P ou equivalente)",
    "DevKit_J1_Socket": "Barra fêmea 1x22 2,54 mm, 8,5 mm de altura",
    "DevKit_J3_Socket_2x22": "Barra fêmea 2x22 2,54 mm, 8,5 mm de altura",
    "EXP_I2C": "Barra de pinos macho 1x4 2,54 mm",
    "JLF_JST_NH_5P": "JST NH B5P-SHF-1AA (5 vias, entrada por cima)",
    "BROOK_2x10": "Barra de pinos macho 2x10 2,54 mm (chicote Brook de 20 vias)",
    "BROOK_JST_PH_4P": "JST PH S4B-PH-K-S (4 vias, entrada lateral; chicote Brook A2/L3/R3)",
    "LOCK_JST_PH_2P": "JST PH B2B-PH-K-S (2 vias; chave de trava)",
    "Jack_3.5mm": "Jack 3,5 mm de placa (Switronic ST-005-G ou equivalente; chave assistiva)",
}
# Códigos LCSC sugeridos para peças de solda manual sem LCSC no esquemático
MANUAL_LCSC = {"Borne_2P_3.5mm": "C474892", "JLF_JST_NH_5P": "C265087"}
# Variante de bornes plugáveis (R2-P3.15): header DEGSON 15EDGRC-3.5-02P + plugue 15EDGK-3.5-02P
PLUG_DESC = ("Borne plugável 2 vias 3,5 mm: header 15EDGRC-3.5-02P (ou MX15EDGRC-3.5-02P) + plugue "
             "15EDGK-3.5-02P; mesma furação do borne de parafuso, confira o furo no datasheet")
PLUG_LCSC = "C5188295"
SMD_LIBS = ("Resistor_SMD", "Capacitor_SMD", "Package_TO_SOT_SMD", "Diode_SMD", "Fuse")


def expand(refs):  # "R1-R3, R7" -> ["R1", "R2", "R3", "R7"]
    out = []
    for tok in re.split(r"[,\s]+", refs.strip()):
        m = re.fullmatch(r"([A-Z]+)(\d+)-[A-Z]+(\d+)", tok)
        out += [f"{m.group(1)}{i}" for i in range(int(m.group(2)), int(m.group(3)) + 1)] if m else [tok]
    return out


def key(r):
    m = re.fullmatch(r"([A-Z]+)(\d+)", r)
    return (m.group(1), int(m.group(2)))


def load_corrections(path=os.path.join(HERE, "cpl_correcoes.csv")):
    with open(path, encoding="utf-8") as f:
        return [(re.compile(r["regex"]), float(r["rotacao"]), float(r["dx_mm"]), float(r["dy_mm"]))
                for r in csv.DictReader(f)]


def correct(corrs, footprint, x, y, rot):
    """Aplica a primeira linha que casa com o nome do footprint. O deslocamento é no referencial do
    footprint (girado junto com ele), como no Fabrication-Toolkit. Devolve None se nada casar."""
    for rx, drot, dx, dy in corrs:
        if rx.search(footprint):
            a = math.radians(rot)
            # CPL: y para cima (origem no canto de baixo à esquerda)
            x2 = x + dx * math.cos(a) - dy * math.sin(a)
            y2 = y + dx * math.sin(a) + dy * math.cos(a)
            return x2, y2, (rot + drot) % 360
    return None


def is_smd(lib, fp):
    return lib in SMD_LIBS or fp.startswith("USB_C")


def main(bom_kicad, pos_csv, outdir):
    jlc, manual, smd_refs = [], [], set()
    with open(bom_kicad, encoding="utf-8") as f:
        for r in csv.DictReader(f):
            if r["Value"].startswith("MountingHole"):
                continue
            refs = sorted(expand(r["Reference"]), key=key)
            lib, fp = r["Footprint"].split(":")
            dnp = r["DNP"].strip() not in ("", "0")
            row = [DESC.get(r["Value"], r["Value"]), ",".join(refs), fp]
            if is_smd(lib, fp) and not dnp:
                jlc.append(row + [r["LCSC"], len(refs)])
                smd_refs.update(refs)
            else:
                lcsc = r["LCSC"] or MANUAL_LCSC.get(r["Value"], "")
                if not dnp:
                    why = "solda manual (THT)"
                elif is_smd(lib, fp):
                    why = "não montar (DNP, opcional)"
                else:
                    why = "opcional (THT, solda manual se quiser)"
                manual.append(row + [lcsc, len(refs), why])
    jlc.sort(key=lambda x: key(x[1].split(",")[0]))
    manual.sort(key=lambda x: (x[5], key(x[1].split(",")[0])))
    with open(os.path.join(outdir, "bom-jlcpcb.csv"), "w", newline="", encoding="utf-8") as g:
        w = csv.writer(g)
        w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #", "Quantity"])
        w.writerows(jlc)
    head = ["Comment", "Designator", "Footprint", "LCSC Part # (sugerido)", "Quantity", "Montagem"]
    with open(os.path.join(outdir, "bom-manual.csv"), "w", newline="", encoding="utf-8") as g:
        w = csv.writer(g)
        w.writerow(head)
        w.writerows(manual)
    with open(os.path.join(outdir, "bom-manual-bornes-plugaveis.csv"), "w", newline="", encoding="utf-8") as g:
        w = csv.writer(g)
        w.writerow(head)
        for row in manual:
            if row[0] == DESC["Borne_2P_3.5mm"]:
                row = [PLUG_DESC, row[1], row[2], PLUG_LCSC] + row[4:]
            w.writerow(row)

    corrs = load_corrections()
    missing = set()
    with open(pos_csv, encoding="utf-8") as f, \
            open(os.path.join(outdir, "cpl-jlcpcb.csv"), "w", newline="", encoding="utf-8") as g:
        w = csv.writer(g)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for r in csv.DictReader(f):
            if r["Ref"] not in smd_refs:
                continue
            c = correct(corrs, r["Package"], float(r["PosX"]), float(r["PosY"]), float(r["Rot"]))
            if c is None:
                missing.add(r["Package"])
                continue
            x, y, rot = c
            w.writerow([r["Ref"], f"{x:.3f}mm", f"{y:.3f}mm", "Top" if r["Side"] == "top" else "Bottom",
                        f"{rot:.0f}"])
    if missing:
        sys.exit(f"ERRO: footprints da CPL sem linha em scripts/cpl_correcoes.csv: {sorted(missing)}")
    print(f"BOM JLCPCB: {sum(x[4] for x in jlc)} peças SMD; manual/opcional/DNP: {sum(x[4] for x in manual)}")


if __name__ == "__main__":
    main(*sys.argv[1:4])

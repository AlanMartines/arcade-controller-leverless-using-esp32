#!/usr/bin/env bash
# Exportação para fabricação (JLCPCB) e revisão: Gerber/furação (zip), BOM, CPL, PDF, SVG, STEP, renders 3D.
set -euo pipefail
cd "$(dirname "$0")/.."
P=leverless_carrier
TMP=${TMPDIR:-/tmp}/leverless_fab; rm -rf "$TMP"; mkdir -p "$TMP/gerber"
mkdir -p fab renders
rm -f fab/* renders/*

kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask --use-drill-file-origin -o "$TMP/gerber/" $P.kicad_pcb
kicad-cli pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 \
  --drill-origin plot -o "$TMP/gerber/" $P.kicad_pcb
(cd "$TMP/gerber" && zip -q "$OLDPWD/fab/gerbers-$P.zip" ./*)

kicad-cli sch export bom --fields 'Reference,Value,Footprint,LCSC,${DNP}' --labels 'Reference,Value,Footprint,LCSC,DNP' \
  --group-by Value,Footprint,LCSC,'${DNP}' -o "$TMP/bom-kicad.csv" $P.kicad_sch
kicad-cli pcb export pos --format csv --units mm --side both --use-drill-file-origin --exclude-dnp \
  -o "$TMP/pos.csv" $P.kicad_pcb

python3 - "$TMP" <<'EOF'
import csv, re, sys
tmp = sys.argv[1]
# Descrição de cada valor (coluna Comment da JLCPCB)
desc = {
    "330": "330R 1% 0603", "10k": "10k 1% 0603 (pull-up opcional)", "1nF": "1nF 50V X7R 0603 (filtro opcional)",
    "100nF": "100nF 50V X7R 0603", "5.1k": "5.1k 1% 0603 (CC do USB-C)", "0": "0R 0603 (ponte D+/D-)",
    "SS14": "Schottky SS14 40V 1A SMA", "SRV05-4": "ESD SRV05-4 SOT-23-6", "USBLC6-2SC6": "ESD USBLC6-2SC6 SOT-23-6",
    "USB_C_HRO_TYPE-C-31-M-12": "USB-C 16P HRO TYPE-C-31-M-12",
    "Borne_2P_3.5mm": "Borne de parafuso 2 vias 3,5 mm (KF350-3.5-2P ou equivalente)",
    "DevKit_J1_Socket": "Barra fêmea 1x22 2,54 mm, 8,5 mm de altura",
    "DevKit_J3_Socket_2x22": "Barra fêmea 2x22 2,54 mm, 8,5 mm de altura",
    "EXP_I2C": "Barra de pinos macho 1x4 2,54 mm",
    "JLF_JST_NH_5P": "JST NH B5P-SHF-1AA (5 vias, entrada por cima)",
}
# Códigos LCSC sugeridos para as peças de solda manual (THT; a JLCPCB não monta por padrão)
manual_lcsc = {"Borne_2P_3.5mm": "C474892", "JLF_JST_NH_5P": "C265087"}
SMD = ("Resistor_SMD", "Capacitor_SMD", "Package_TO_SOT_SMD", "Diode_SMD")


def expand(refs):  # "R1-R3, R7" -> ["R1", "R2", "R3", "R7"]
    out = []
    for tok in re.split(r"[,\s]+", refs.strip()):
        m = re.fullmatch(r"([A-Z]+)(\d+)-[A-Z]+(\d+)", tok)
        out += [f"{m.group(1)}{i}" for i in range(int(m.group(2)), int(m.group(3)) + 1)] if m else [tok]
    return out


def key(r):
    m = re.fullmatch(r"([A-Z]+)(\d+)", r)
    return (m.group(1), int(m.group(2)))


jlc, manual, smd_refs = [], [], set()
with open(f"{tmp}/bom-kicad.csv") as f:
    for r in csv.DictReader(f):
        if r["Value"].startswith("MountingHole"):
            continue
        refs = sorted(expand(r["Reference"]), key=key)
        lib, fp = r["Footprint"].split(":")
        is_smd = lib in SMD or fp.startswith("USB_C")
        dnp = r["DNP"].strip() not in ("", "0")
        row = [desc.get(r["Value"], r["Value"]), ",".join(refs), fp]
        if is_smd and not dnp:
            jlc.append(row + [r["LCSC"], len(refs)])
            smd_refs.update(refs)
        else:
            lcsc = r["LCSC"] or manual_lcsc.get(r["Value"], "")
            why = "não montar (DNP, opcional)" if dnp else "solda manual (THT)"
            manual.append(row + [lcsc, len(refs), why])
jlc.sort(key=lambda x: key(x[1].split(",")[0]))
manual.sort(key=lambda x: (x[5], key(x[1].split(",")[0])))
with open("fab/bom-jlcpcb.csv", "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #", "Quantity"])
    w.writerows(jlc)
with open("fab/bom-manual.csv", "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part # (sugerido)", "Quantity", "Montagem"])
    w.writerows(manual)
with open(f"{tmp}/pos.csv") as f, open("fab/cpl-jlcpcb.csv", "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    for r in csv.DictReader(f):
        if r["Ref"] not in smd_refs:
            continue
        w.writerow([r["Ref"], f'{float(r["PosX"]):.3f}mm', f'{float(r["PosY"]):.3f}mm',
                    "Top" if r["Side"] == "top" else "Bottom", f'{float(r["Rot"]) % 360:.0f}'])
print(f"BOM JLCPCB: {sum(x[4] for x in jlc)} peças SMD; manual/DNP: {sum(x[4] for x in manual)}")
EOF

kicad-cli sch export pdf -o fab/$P-schematic.pdf $P.kicad_sch
kicad-cli pcb export pdf --layers F.Cu,F.SilkS,F.Mask,Edge.Cuts --mode-single -o fab/$P-pcb-top.pdf $P.kicad_pcb >/dev/null
kicad-cli pcb export pdf --layers B.Cu,B.SilkS,B.Mask,Edge.Cuts --mode-single --mirror -o fab/$P-pcb-bottom.pdf $P.kicad_pcb >/dev/null
kicad-cli pcb export svg --layers F.Cu,F.SilkS,F.Mask,Edge.Cuts --mode-single --fit-page-to-board \
  -o renders/pcb-top.svg $P.kicad_pcb
kicad-cli pcb export svg --layers B.Cu,B.SilkS,B.Mask,Edge.Cuts --mode-single --mirror --fit-page-to-board \
  -o renders/pcb-bottom.svg $P.kicad_pcb
kicad-cli pcb export step --subst-models --force -o fab/$P.step $P.kicad_pcb 2>&1 | tee "$TMP/step.log" | tail -2
if grep -qiE "could not|not found|cannot" "$TMP/step.log"; then echo "AVISO: modelo 3D faltando (veja $TMP/step.log)"; fi

R="kicad-cli pcb render --quality basic -w 1600 -h 1100"
$R --side top    -o renders/render-3d-top.png    $P.kicad_pcb
$R --side bottom -o renders/render-3d-bottom.png $P.kicad_pcb
kicad-cli pcb render --quality high -w 1600 -h 1100 --side top --rotate '-40,0,30' --perspective --zoom 0.9 -o renders/render-3d-iso.png $P.kicad_pcb
for s in top bottom; do
  convert -density 300 renders/pcb-$s.svg -background white -flatten renders/pcb-$s.png 2>/dev/null || true
done
echo "--- zip de Gerber:"; unzip -l fab/gerbers-$P.zip | tail -n +4 | head -n -2 | awk '{print $4}'

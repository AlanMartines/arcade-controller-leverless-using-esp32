#!/usr/bin/env bash
# Fabrication + review exports (JLCPCB): Gerbers/drill zip, BOM, CPL, schematic PDF, SVG, STEP, 3D renders.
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

kicad-cli sch export bom --fields 'Reference,Value,Footprint,${QUANTITY}' --labels 'Reference,Value,Footprint,Qty' \
  --group-by Value,Footprint --exclude-dnp -o "$TMP/bom-kicad.csv" $P.kicad_sch
kicad-cli pcb export pos --format csv --units mm --side both --use-drill-file-origin -o "$TMP/pos.csv" $P.kicad_pcb

python3 - "$TMP" <<'EOF'
import csv, sys
tmp = sys.argv[1]
# JLCPCB BOM: Comment,Designator,Footprint,LCSC Part #  (LCSC left blank: fill in when ordering assembly)
desc = {"JST_XH_2P": "JST XH B2B-XH-A 2-pin vertical 2.50mm",
        "DevKitC-1_J1_Socket": "Female header 1x22 2.54mm vertical",
        "DevKitC-1_J3_Socket": "Female header 1x22 2.54mm vertical",
        "EXP_I2C": "Male pin header 1x4 2.54mm vertical"}
import re
def expand(refs):  # "J10-J26, J1" -> ["J10", ..., "J26", "J1"]
    out = []
    for tok in re.split(r"[,\s]+", refs.strip()):
        m = re.fullmatch(r"([A-Z]+)(\d+)-[A-Z]+(\d+)", tok)
        out += [f"{m.group(1)}{i}" for i in range(int(m.group(2)), int(m.group(3)) + 1)] if m else [tok]
    return out
groups = {}
with open(f"{tmp}/bom-kicad.csv") as f:
    for r in csv.DictReader(f):
        if r["Value"].startswith("MountingHole"):
            continue
        key = (desc.get(r["Value"], r["Value"]), r["Footprint"].split(":")[-1])
        groups.setdefault(key, []).extend(expand(r["Reference"]))
with open("fab/bom-jlcpcb.csv", "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Comment", "Designator", "Footprint", "LCSC Part #", "Quantity"])
    for (comment, fp), refs in groups.items():
        refs.sort(key=lambda r: int(r[1:]))
        w.writerow([comment, ",".join(refs), fp, "", len(refs)])
with open(f"{tmp}/pos.csv") as f, open("fab/cpl-jlcpcb.csv", "w", newline="") as g:
    w = csv.writer(g)
    w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    for r in csv.DictReader(f):
        if r["Ref"].startswith("H"):
            continue
        w.writerow([r["Ref"], f'{float(r["PosX"]):.3f}mm', f'{float(r["PosY"]):.3f}mm',
                    "Top" if r["Side"] == "top" else "Bottom", f'{float(r["Rot"]):.0f}'])
EOF

kicad-cli sch export pdf -o fab/$P-schematic.pdf $P.kicad_sch
kicad-cli pcb export pdf --layers F.Cu,F.SilkS,F.Mask,Edge.Cuts --mode-single -o fab/$P-pcb-top.pdf $P.kicad_pcb >/dev/null
kicad-cli pcb export svg --layers F.Cu,F.SilkS,F.Mask,Edge.Cuts --mode-single --fit-page-to-board \
  -o renders/pcb-top.svg $P.kicad_pcb
kicad-cli pcb export svg --layers B.Cu,B.SilkS,B.Mask,Edge.Cuts --mode-single --mirror --fit-page-to-board \
  -o renders/pcb-bottom.svg $P.kicad_pcb
kicad-cli pcb export step --subst-models --force -o fab/$P.step $P.kicad_pcb 2>&1 | tee "$TMP/step.log" | tail -2

R="kicad-cli pcb render --quality basic -w 1600 -h 1100"
$R --side top    -o renders/render-3d-top.png    $P.kicad_pcb
$R --side bottom -o renders/render-3d-bottom.png $P.kicad_pcb
kicad-cli pcb render --quality high -w 1600 -h 1100 --side top --rotate '-40,0,30' --perspective --zoom 0.9 -o renders/render-3d-iso.png $P.kicad_pcb
for s in top bottom; do
  convert -density 300 renders/pcb-$s.svg -background white -flatten renders/pcb-$s.png 2>/dev/null || true
done
echo "--- gerber zip:"; unzip -l fab/gerbers-$P.zip | tail -n +4 | head -n -2 | awk '{print $4}'

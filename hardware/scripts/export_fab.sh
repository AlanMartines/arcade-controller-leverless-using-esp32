#!/usr/bin/env bash
# Exportação para fabricação (JLCPCB) e revisão: Gerber/furação (zip), BOM, CPL, PDF, SVG, STEP, renders 3D.
# Uso: scripts/export_fab.sh            pacote completo em fab/ e renders/
#      scripts/export_fab.sh --so-csv D  só BOM/CPL (e a conferência) na pasta D (usado por conferir_regeneracao.py)
set -euo pipefail
cd "$(dirname "$0")/.."
P=leverless_carrier
SO_CSV=0; OUT=fab
if [ "${1:-}" = "--so-csv" ]; then SO_CSV=1; OUT=${2:?pasta de saída}; mkdir -p "$OUT"; fi
TMP=$(mktemp -d "${TMPDIR:-/tmp}/leverless_fab.XXXXXX"); mkdir -p "$TMP/gerber"
trap 'rm -rf "$TMP"' EXIT
if [ "$SO_CSV" = 0 ]; then
  mkdir -p fab renders
  rm -f fab/* renders/*
fi

if [ "$SO_CSV" = 0 ]; then
kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask --use-drill-file-origin -o "$TMP/gerber/" $P.kicad_pcb
kicad-cli pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 \
  --drill-origin plot -o "$TMP/gerber/" $P.kicad_pcb
(cd "$TMP/gerber" && zip -q -X "$OLDPWD/fab/gerbers-$P.zip" ./*)
fi

kicad-cli sch export bom --fields 'Reference,Value,Footprint,LCSC,${DNP}' --labels 'Reference,Value,Footprint,LCSC,DNP' \
  --group-by Value,Footprint,LCSC,'${DNP}' -o "$TMP/bom-kicad.csv" $P.kicad_sch
kicad-cli pcb export pos --format csv --units mm --side both --use-drill-file-origin --exclude-dnp \
  -o "$TMP/pos.csv" $P.kicad_pcb >/dev/null

python3 scripts/gerar_bom_cpl.py "$TMP/bom-kicad.csv" "$TMP/pos.csv" "$OUT"
python3 scripts/conferir_fab.py "$OUT"
[ "$SO_CSV" = 1 ] && exit 0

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

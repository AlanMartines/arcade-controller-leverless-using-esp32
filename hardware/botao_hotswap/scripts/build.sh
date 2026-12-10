#!/usr/bin/env bash
# Botão hot-swap (R2-P3.16): footprints -> esquemático -> ERC -> netlist -> placa -> DRC -> pacote em fab/.
set -euo pipefail
cd "$(dirname "$0")/.."
P=botao_hotswap
TMP=$(mktemp -d "${TMPDIR:-/tmp}/botao_hotswap.XXXXXX"); trap 'rm -rf "$TMP"' EXIT
python3 scripts/gerar.py sch
kicad-cli sch erc --exit-code-violations --format json -o "$TMP/erc.json" $P.kicad_sch
kicad-cli sch export netlist --format kicadsexpr -o "$TMP/netlist.net" $P.kicad_sch
python3 scripts/gerar.py pcb "$TMP/netlist.net"
python3 scripts/gerar.py sch >/dev/null   # o SaveBoard reescreve o .kicad_pro: restaura
kicad-cli pcb drc --exit-code-violations --schematic-parity --severity-all --format json -o "$TMP/drc.json" $P.kicad_pcb
# pacote de fábrica (sem montagem: o soquete e as abas são soldados à mão)
mkdir -p fab "$TMP/gerber"; rm -f fab/*
kicad-cli pcb export gerbers --layers F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts \
  --subtract-soldermask --use-drill-file-origin -o "$TMP/gerber/" $P.kicad_pcb >/dev/null
kicad-cli pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 \
  --drill-origin plot -o "$TMP/gerber/" $P.kicad_pcb >/dev/null
(cd "$TMP/gerber" && zip -q -X "$OLDPWD/fab/gerbers-$P.zip" ./*)
kicad-cli sch export pdf -o fab/$P-schematic.pdf $P.kicad_sch >/dev/null
kicad-cli pcb export pdf --layers F.Cu,F.SilkS,F.Mask,Edge.Cuts --mode-single -o fab/$P-pcb-top.pdf $P.kicad_pcb >/dev/null
kicad-cli pcb export pdf --layers B.Cu,B.SilkS,B.Mask,Edge.Cuts --mode-single --mirror -o fab/$P-pcb-bottom.pdf $P.kicad_pcb >/dev/null
kicad-cli pcb export svg --layers F.Cu,B.Cu,F.SilkS,Edge.Cuts --mode-single --fit-page-to-board -o fab/$P-pcb.svg $P.kicad_pcb >/dev/null
cat > fab/bom.csv <<'CSV'
Peça,Quantidade,Referência,Código sugerido,Observação
Placa redonda 22 mm 1.2 mm 2 camadas (gerbers-botao_hotswap.zip),1,-,-,espessura 1.2 mm no pedido
Soquete hot-swap Kailh MX CPG151101S11,1,SW1,LCSC C2803348,solda por baixo
Aba macho 2.8 x 0.5 mm de placa (faston 110),2,J1 J2,Keystone 4903 ou TE 735187-2 (conferir),confira a fenda de 3.1 x 0.9 mm com o desenho da aba
Chave MX (qualquer),1,-,-,encaixa por cima sem solda
CSV
echo "ERC/DRC zerados; pacote em fab/:"; ls fab

#!/usr/bin/env bash
# Full rebuild: schematic -> ERC -> netlist -> board (placement, routing, pours) -> DRC.
set -euo pipefail
cd "$(dirname "$0")/.."
TMP=${TMPDIR:-/tmp}/leverless_build; mkdir -p "$TMP"
python3 scripts/gen_schematic.py
kicad-cli sch erc --exit-code-violations --format json -o "$TMP/erc.json" leverless_carrier.kicad_sch
kicad-cli sch export netlist --format kicadsexpr -o "$TMP/netlist.net" leverless_carrier.kicad_sch
python3 scripts/gen_board.py "$TMP/netlist.net"
# pcbnew.SaveBoard rewrites the project file with defaults: restore rules/net classes
python3 -c "import sys; sys.path.insert(0,'scripts'); import gen_schematic as g; g.write_project()"
kicad-cli pcb drc --exit-code-violations --schematic-parity --severity-all --format json -o "$TMP/drc.json" leverless_carrier.kicad_pcb

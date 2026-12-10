#!/usr/bin/env bash
# Reconstrução completa: footprints -> esquemático -> ERC -> netlist -> placa (posições, rotas, planos) -> DRC.
set -euo pipefail
cd "$(dirname "$0")/.."
# versão do KiCad (A-P2.40): os arquivos versionados são do 9.0.8 (a imagem kicad/kicad:9.0.8 do CI);
# outra versão muda o formato e as rotas. LEVERLESS_KICAD_QUALQUER=1 ignora (só para experimentar).
KVER=$(kicad-cli version 2>/dev/null | tr -d '\r' || true)
if [ "$KVER" != "9.0.8" ] && [ -z "${LEVERLESS_KICAD_QUALQUER:-}" ]; then
  echo "ERRO: kicad-cli ${KVER:-ausente}; este projeto é gerado e conferido com o 9.0.8" >&2; exit 1
fi
TMP=${LEVERLESS_BUILD_TMP:-$(mktemp -d "${TMPDIR:-/tmp}/leverless_build.XXXXXX")}; mkdir -p "$TMP"
echo "relatórios ERC/DRC em $TMP"
# o modelo 3D do JST NH só é refeito com o CadQuery (../.venv-cad); sem ele, fica o STEP versionado
PY_CAD=../.venv-cad/bin/python; [ -x "$PY_CAD" ] || PY_CAD=python3
"$PY_CAD" scripts/gen_footprints.py
python3 scripts/gen_schematic.py
kicad-cli sch erc --exit-code-violations --format json -o "$TMP/erc.json" leverless_carrier.kicad_sch
kicad-cli sch export netlist --format kicadsexpr -o "$TMP/netlist.net" leverless_carrier.kicad_sch
python3 scripts/gen_board.py "$TMP/netlist.net"
# pcbnew.SaveBoard reescreve o arquivo de projeto com os padrões: restaura regras e classes de rede
python3 -c "import sys; sys.path.insert(0,'scripts'); import gen_schematic as g; g.write_project()"
kicad-cli pcb drc --exit-code-violations --schematic-parity --severity-all --format json -o "$TMP/drc.json" leverless_carrier.kicad_pcb

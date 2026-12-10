#!/usr/bin/env bash
# Regera, na ordem certa, os arquivos que saem de scripts (A-P3.67):
#   1. firmware/test/vetores/protocolo4.json  (gerar_vetores4.py)
#   2. firmware/src/web_page.h e docs/configurar/{protocolo,textos,controle}.js
#      (gerar_pagina.py, a partir de firmware/web/)
#   3. firmware/arduino/ (gerar_sketch.py; DEPOIS da página, que ele copia)
# Não mexe no case (case/gerar_case.py, demorado), no hardware
# (hardware/scripts/build.sh) nem nos .bin do gravador (vêm da release).
# Depois rode firmware/tools/conferir_gerados.sh (ou conferir_tudo.sh).
#
# Uso: firmware/tools/gerar_tudo.sh
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../.." && pwd)
cd "$RAIZ"
PY=${PYTHON:-python3}

case "${1:-}" in
  -h|--help) sed -n '2,11p' "$AQUI/gerar_tudo.sh"; exit 0 ;;
  "") ;;
  *) echo "opção desconhecida: $1" >&2; exit 2 ;;
esac

echo "1/3 vetores do protocolo 4"
"$PY" firmware/test/vetores/gerar_vetores4.py firmware/test/vetores/protocolo4.json
echo "2/3 página embutida e docs/configurar"
"$PY" firmware/tools/gerar_pagina.py
echo "3/3 sketch da Arduino IDE"
"$PY" firmware/arduino/gerar_sketch.py
echo "ok: gerados em dia; confira com firmware/tools/conferir_gerados.sh"

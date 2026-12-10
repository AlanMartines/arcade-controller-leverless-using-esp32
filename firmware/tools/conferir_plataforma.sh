#!/usr/bin/env bash
# Conferências da plataforma do PlatformIO, as mesmas no CI e na release
# (A-P3.47: antes eram cópias no ci.yml e no release.yml, e já divergiam).
#
# Uso: firmware/tools/conferir_plataforma.sh [--pkg-list ARQ]
#   1. pacotes da plataforma ("pio pkg list -e esp32s3", só as linhas
#      "nome @ versão") iguais a firmware/tools/pacotes.snapshot.txt (R2-P1.21);
#   2. a TinyUSB do core continua com dcd_edpt_abort_xfer só FRACO (W): a
#      premissa de latência de docs/latencia.md (R2-P3.3) depende disso.
#      Falha se a biblioteca não for achada, se o símbolo virar forte (T) ou
#      se o símbolo fraco sumir.
#   --pkg-list ARQ  usa a saída já gravada do "pio pkg list" em vez de rodar o pio.
#
# Variáveis: PIO (comando do PlatformIO), PIO_PACOTES (pasta dos pacotes,
# padrão ~/.platformio/packages).
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/.." && pwd)
PIO=${PIO:-pio}
PACOTES=${PIO_PACOTES:-$HOME/.platformio/packages}
LISTA=""

while [ $# -gt 0 ]; do
  case "$1" in
    --pkg-list) LISTA=$(realpath -m "$2"); shift ;;
    -h|--help) sed -n '2,15p' "$0"; exit 0 ;;
    *) echo "opção desconhecida: $1" >&2; exit 2 ;;
  esac
  shift
done

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
falhas=0

# 1. pacotes x snapshot
if [ -z "$LISTA" ]; then
  LISTA="$TMP/pacotes.txt"
  ( cd "$FIRMWARE" && "$PIO" pkg list -e esp32s3 ) >"$LISTA"
fi
grep ' @ ' "$LISTA" >"$TMP/agora.txt" || true
grep ' @ ' "$FIRMWARE/tools/pacotes.snapshot.txt" >"$TMP/snapshot.txt"
if [ ! -s "$TMP/agora.txt" ]; then
  echo "::error::nenhuma linha 'nome @ versão' na lista de pacotes ($LISTA)"
  falhas=1
elif ! diff -u "$TMP/snapshot.txt" "$TMP/agora.txt"; then
  echo "::error::pacotes diferentes de firmware/tools/pacotes.snapshot.txt"
  falhas=1
else
  echo "ok: pacotes da plataforma iguais ao snapshot ($(wc -l <"$TMP/agora.txt") linhas)"
fi

# 2. TinyUSB: dcd_edpt_abort_xfer só fraco
lib=$(find "$PACOTES/framework-arduinoespressif32-esp32s3-libs" -name libarduino_tinyusb.a 2>/dev/null | head -n 1 || true)
if [ -z "$lib" ]; then
  echo "::error::libarduino_tinyusb.a não encontrada em $PACOTES/framework-arduinoespressif32-esp32s3-libs"
  falhas=1
else
  nm "$lib" 2>/dev/null >"$TMP/nm.txt" || { echo "::error::nm falhou em $lib"; falhas=1; }
  grep -w dcd_edpt_abort_xfer "$TMP/nm.txt" || true
  if grep -Eq ' T dcd_edpt_abort_xfer$' "$TMP/nm.txt"; then
    echo "::error::dcd_edpt_abort_xfer agora tem definição forte na TinyUSB do core: revise docs/latencia.md (R2-P3.3)"
    falhas=1
  elif ! grep -Eq ' W dcd_edpt_abort_xfer$' "$TMP/nm.txt"; then
    echo "::error::o símbolo fraco dcd_edpt_abort_xfer sumiu; confira a TinyUSB do core"
    falhas=1
  else
    echo "ok: dcd_edpt_abort_xfer continua fraco (W) na TinyUSB do core"
  fi
fi

exit "$falhas"

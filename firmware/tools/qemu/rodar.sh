#!/usr/bin/env bash
# Sobe o firmware real no QEMU da Espressif (-machine esp32s3) e confere o log
# da UART0 (R2-P2.24). Experimental: o QEMU não emula a USB OTG, e nada aqui
# substitui teste em hardware.
#
# Uso: firmware/tools/qemu/rodar.sh [--segundos N] [--esperar REGEX]... [--sem-build]
#   --segundos N     tempo máximo da emulação (padrão 20)
#   --esperar REGEX  linha que o log precisa ter (pode repetir). Padrão: o
#                    bootloader da ROM ("ESP-ROM:esp32s3") e a linha de boot do
#                    firmware ("leverless .*: .* modo=").
#   --sem-build      usa o build que já está em firmware/.pio/build/esp32s3
#
# Variáveis: QEMU_DIR (cache do QEMU; padrão ~/.cache/leverless-qemu),
# PIO, ESPTOOL. O QEMU é baixado da release fixa abaixo e conferido pelo
# SHA-256 antes de rodar. O log fica em firmware/.pio/qemu/uart.log.
#
# Sai com 0 se todas as linhas esperadas apareceram; 1 se não; 2 em erro de uso.
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/../.." && pwd)
QEMU_VERSAO=esp-develop-9.2.2-20261109
QEMU_ARQ=qemu-xtensa-softmmu-esp_develop_9.2.2_20261109-x86_64-linux-gnu.tar.xz
QEMU_SHA256=fbc3bffa9fa71192847969a627a584aabe2e86d85bed4902a096ff06c2b8a815
QEMU_URL="https://github.com/espressif/qemu/releases/download/${QEMU_VERSAO}/${QEMU_ARQ}"
QEMU_DIR=${QEMU_DIR:-"$HOME/.cache/leverless-qemu"}
SAIDA="$FIRMWARE/.pio/qemu"
SEGUNDOS=20
COMPILAR=1
ESPERADOS=()

while [ $# -gt 0 ]; do
  case "$1" in
    --segundos) SEGUNDOS="$2"; shift ;;
    --esperar) ESPERADOS+=("$2"); shift ;;
    --sem-build) COMPILAR=0 ;;
    -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
    *) echo "opção desconhecida: $1" >&2; exit 2 ;;
  esac
  shift
done
[[ "$SEGUNDOS" =~ ^[0-9]+$ ]] || { echo "erro: --segundos precisa de um número" >&2; exit 2; }
[ ${#ESPERADOS[@]} -gt 0 ] || ESPERADOS=("ESP-ROM:esp32s3" "leverless .*: .* modo=")

# 1. QEMU fixo, conferido pelo SHA-256
BIN="$QEMU_DIR/$QEMU_VERSAO/qemu/bin/qemu-system-xtensa"
if [ ! -x "$BIN" ]; then
  mkdir -p "$QEMU_DIR/$QEMU_VERSAO"
  curl -fsSL -o "$QEMU_DIR/$QEMU_ARQ" "$QEMU_URL"
  echo "$QEMU_SHA256  $QEMU_DIR/$QEMU_ARQ" | sha256sum -c -
  tar -xJf "$QEMU_DIR/$QEMU_ARQ" -C "$QEMU_DIR/$QEMU_VERSAO"
  rm -f "$QEMU_DIR/$QEMU_ARQ"
fi

# 2. Imagem de 8 MB (a flash da DevKitC-1 N8): partes nos offsets do build
mkdir -p "$SAIDA"
args=()
[ "$COMPILAR" = 1 ] || args+=(--sem-build)
"$FIRMWARE/tools/gerar_bin_web.sh" "${args[@]}" --dir "$SAIDA/partes" --manifest "$SAIDA/manifest.json" \
  --flash-args "$SAIDA/flash_args.txt" >/dev/null
if [ -n "${ESPTOOL:-}" ]; then
  read -r -a ESPTOOL_CMD <<<"$ESPTOOL"
elif command -v esptool >/dev/null 2>&1; then
  ESPTOOL_CMD=(esptool)
else
  ESPTOOL_CMD=(python3 -m esptool)
fi
( cd "$SAIDA/partes" && "${ESPTOOL_CMD[@]}" --chip esp32s3 merge-bin --output "$SAIDA/flash.bin" \
    --fill-flash-size 8MB $(tr '\n' ' ' <"$SAIDA/flash_args.txt") ) >/dev/null

# 3. Emulação com tempo limite; a UART0 vai para o arquivo
rm -f "$SAIDA/uart.log"
set +e
timeout --foreground "$SEGUNDOS" "$BIN" -nographic -machine esp32s3 \
  -drive "file=$SAIDA/flash.bin,if=mtd,format=raw" \
  -serial "file:$SAIDA/uart.log" -monitor none
codigo=$?
set -e
[ "$codigo" = 124 ] || echo "aviso: o QEMU saiu com código $codigo antes do tempo limite" >&2

# 4. Conferência
falta=0
for re in "${ESPERADOS[@]}"; do
  if grep -Eq -- "$re" "$SAIDA/uart.log"; then
    echo "ok: /$re/"
  else
    echo "FALTA: /$re/" >&2
    falta=1
  fi
done
echo "log: ${SAIDA#"$FIRMWARE/"}/uart.log ($(wc -l <"$SAIDA/uart.log") linhas)"
exit "$falta"

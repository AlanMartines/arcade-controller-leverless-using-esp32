#!/usr/bin/env bash
# Gera o binário unificado (bootloader + partições + boot_app0 + app) para o
# gravador web em docs/gravar/ e atualiza a versão do manifest.
#
# Uso: firmware/tools/gerar_bin_web.sh [--sem-build] [--saida ARQUIVO]
#   --sem-build   não roda "pio run" (usa o build que já está em .pio/build/esp32s3)
#   --saida       caminho do .bin (padrão: docs/gravar/firmware/leverless-esp32s3.bin)
#
# Variáveis opcionais: PIO (comando do PlatformIO), ESPTOOL (comando do esptool).
#
# Os offsets não ficam fixos aqui: vêm de "pio project metadata" (flash_images e
# application_offset), que é a mesma lista que o "pio run -t upload" grava.
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/.." && pwd)
RAIZ=$(cd "$FIRMWARE/.." && pwd)
AMBIENTE=esp32s3
SAIDA="$RAIZ/docs/gravar/firmware/leverless-esp32s3.bin"
MANIFEST="$RAIZ/docs/gravar/manifest.json"
VERSAO_ARQ="$FIRMWARE/VERSION"
COMPILAR=1

while [ $# -gt 0 ]; do
  case "$1" in
    --sem-build) COMPILAR=0 ;;
    --saida) SAIDA=$(realpath -m "$2"); shift ;;
    -h|--help) sed -n '2,12p' "$0"; exit 0 ;;
    *) echo "opção desconhecida: $1" >&2; exit 2 ;;
  esac
  shift
done

PIO=${PIO:-pio}
command -v "$PIO" >/dev/null 2>&1 || { echo "erro: PlatformIO ($PIO) não encontrado" >&2; exit 1; }

# esptool: variável ESPTOOL, PATH, ou o que vem com o PlatformIO.
if [ -n "${ESPTOOL:-}" ]; then
  read -r -a ESPTOOL_CMD <<<"$ESPTOOL"
elif command -v esptool >/dev/null 2>&1; then
  ESPTOOL_CMD=(esptool)
elif command -v esptool.py >/dev/null 2>&1; then
  ESPTOOL_CMD=(esptool.py)
elif [ -x "$HOME/.platformio/packages/tool-esptool/esptool" ]; then
  ESPTOOL_CMD=("$HOME/.platformio/packages/tool-esptool/esptool")
elif python3 -c "import esptool" >/dev/null 2>&1; then
  ESPTOOL_CMD=(python3 -m esptool)
else
  echo "erro: esptool não encontrado (pip install esptool, ou defina ESPTOOL)" >&2
  exit 1
fi

[ -f "$VERSAO_ARQ" ] || { echo "erro: falta $VERSAO_ARQ" >&2; exit 1; }
VERSAO=$(tr -d ' \t\r\n' <"$VERSAO_ARQ")
[[ "$VERSAO" =~ ^[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?$ ]] \
  || { echo "erro: VERSION inválida: '$VERSAO'" >&2; exit 1; }

cd "$FIRMWARE"
if [ "$COMPILAR" = 1 ]; then
  "$PIO" run -e "$AMBIENTE"
fi

# Lista "offset caminho" de cada imagem, na ordem do upload do PlatformIO.
TMPDIR_GBW=$(mktemp -d)
trap 'rm -rf "$TMPDIR_GBW"' EXIT
"$PIO" project metadata -e "$AMBIENTE" --json-output >"$TMPDIR_GBW/meta.json"
python3 - "$TMPDIR_GBW/meta.json" "$AMBIENTE" >"$TMPDIR_GBW/imagens.txt" <<'PY'
import json, pathlib, sys
meta = json.loads(pathlib.Path(sys.argv[1]).read_text())[sys.argv[2]]
extra = meta.get("extra") or {}
imagens = [(int(i["offset"], 16), i["path"]) for i in extra.get("flash_images", [])]
app = pathlib.Path(meta["prog_path"]).with_suffix(".bin")
imagens.append((int(extra.get("application_offset", "0x10000"), 16), str(app)))
if not any(o == 0 for o, _ in imagens):
    sys.exit("erro: nenhuma imagem no offset 0x0 (bootloader do ESP32-S3)")
for offset, caminho in sorted(imagens):
    print(f"0x{offset:x} {caminho}")
PY

ARGS=()
while read -r offset caminho; do
  [ -f "$caminho" ] || { echo "erro: falta $caminho (rode sem --sem-build)" >&2; exit 1; }
  echo "  $offset  ${caminho#"$RAIZ/"}"
  ARGS+=("$offset" "$caminho")
done <"$TMPDIR_GBW/imagens.txt"

# Aviso: a tabela de partições precisa caber na flash da placa (mínimo seguro: 4 MB).
python3 - "$FIRMWARE/.pio/build/$AMBIENTE/partitions.bin" <<'PY' || true
import struct, sys
dados = open(sys.argv[1], "rb").read()
fim = 0
for i in range(0, len(dados), 32):
    if dados[i:i + 2] != b"\xaa\x50":
        continue
    _, _, _, offset, tamanho = struct.unpack_from("<HBBII", dados, i)
    fim = max(fim, offset + tamanho)
mb = fim / (1024 * 1024)
print(f"  partições ocupam até {mb:.2f} MB da flash")
if fim > 4 * 1024 * 1024:
    print("  AVISO: a tabela de partições passa de 4 MB; não funciona em placas de 4 MB de flash")
PY

# esptool v5 usa "merge-bin" e opções com hífen; a v4 usa "merge_bin" e sublinhado.
if "${ESPTOOL_CMD[@]}" merge-bin --help >/dev/null 2>&1; then
  MERGE=(merge-bin --output)
  OPCOES=(--flash-mode keep --flash-freq keep --flash-size keep)
else
  MERGE=(merge_bin -o)
  OPCOES=(--flash_mode keep --flash_freq keep --flash_size keep)
fi

mkdir -p "$(dirname "$SAIDA")"
"${ESPTOOL_CMD[@]}" --chip esp32s3 "${MERGE[@]}" "$SAIDA" "${OPCOES[@]}" "${ARGS[@]}"

TAMANHO=$(stat -c %s "$SAIDA")
if [ "$TAMANHO" -gt $((4 * 1024 * 1024)) ]; then
  echo "erro: $SAIDA tem $TAMANHO bytes, mais que 4 MB" >&2
  exit 1
fi

if [ -f "$MANIFEST" ]; then
  python3 - "$MANIFEST" "$VERSAO" <<'PY'
import json, pathlib, sys
arq = pathlib.Path(sys.argv[1])
manifest = json.loads(arq.read_text())
manifest["version"] = sys.argv[2]
arq.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
PY
fi

echo "ok: ${SAIDA#"$RAIZ/"} ($TAMANHO bytes), versão $VERSAO"

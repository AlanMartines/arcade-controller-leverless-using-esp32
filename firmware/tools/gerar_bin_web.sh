#!/usr/bin/env bash
# Gera as partes do firmware (bootloader, partições, boot_app0 e aplicação) para
# o gravador web em docs/gravar/firmware/ e escreve docs/gravar/manifest.json com
# uma "part" por imagem, cada uma no seu offset.
#
# Por que partes separadas: um binário único gravado em 0x0 cobre também a NVS
# (0x9000–0xDFFF na tabela padrão) com 0xFF e apaga a configuração e a senha do
# Wi-Fi a cada atualização. Com as partes, a NVS nunca é escrita.
#
# Uso: firmware/tools/gerar_bin_web.sh [--sem-build] [--dir PASTA] [--manifest ARQ]
#                                      [--sem-manifest] [--merged ARQ] [--prefixo NOME]
#                                      [--flash-args ARQ]
#   --sem-build     não roda "pio run" (usa o build que já está em .pio/build/esp32s3)
#   --dir           pasta das partes (padrão: docs/gravar/firmware)
#   --manifest      manifest do ESP Web Tools (padrão: docs/gravar/manifest.json)
#   --sem-manifest  não escreve o manifest (para a release)
#   --merged        também gera o binário único (só para a release; APAGA a NVS)
#   --prefixo       prefixo dos nomes das partes (padrão: leverless-esp32s3)
#   --flash-args    escreve "offset arquivo" de cada parte, para o esptool:
#                   esptool --chip esp32s3 write-flash @ARQ (rodado na pasta das partes)
#
# Variáveis opcionais: PIO (comando do PlatformIO), ESPTOOL (comando do esptool).
#
# Os offsets não ficam fixos aqui: vêm de "pio project metadata" (flash_images e
# application_offset), que é a mesma lista que o "pio run -t upload" grava. A
# faixa da NVS vem da partitions.bin do próprio build; o script para com erro se
# alguma parte cair nela.
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/.." && pwd)
RAIZ=$(cd "$FIRMWARE/.." && pwd)
AMBIENTE=esp32s3
PASTA="$RAIZ/docs/gravar/firmware"
MANIFEST="$RAIZ/docs/gravar/manifest.json"
ESCREVER_MANIFEST=1
MERGED=""
FLASH_ARGS=""
PREFIXO=leverless-esp32s3
VERSAO_ARQ="$FIRMWARE/VERSION"
COMPILAR=1

while [ $# -gt 0 ]; do
  case "$1" in
    --sem-build) COMPILAR=0 ;;
    --dir) PASTA=$(realpath -m "$2"); shift ;;
    --manifest) MANIFEST=$(realpath -m "$2"); shift ;;
    --sem-manifest) ESCREVER_MANIFEST=0 ;;
    --merged) MERGED=$(realpath -m "$2"); shift ;;
    --prefixo) PREFIXO="$2"; shift ;;
    --flash-args) FLASH_ARGS=$(realpath -m "$2"); shift ;;
    -h|--help) sed -n '2,27p' "$0"; exit 0 ;;
    *) echo "opção desconhecida: $1" >&2; exit 2 ;;
  esac
  shift
done

[[ "$PREFIXO" =~ ^[A-Za-z0-9._-]+$ ]] || { echo "erro: prefixo inválido: '$PREFIXO'" >&2; exit 2; }

PIO=${PIO:-pio}
command -v "$PIO" >/dev/null 2>&1 || { echo "erro: PlatformIO ($PIO) não encontrado" >&2; exit 1; }

[ -f "$VERSAO_ARQ" ] || { echo "erro: falta $VERSAO_ARQ" >&2; exit 1; }
VERSAO=$(tr -d ' \t\r\n' <"$VERSAO_ARQ")
[[ "$VERSAO" =~ ^[0-9]+\.[0-9]+\.[0-9]+([-+][0-9A-Za-z.-]+)?$ ]] \
  || { echo "erro: VERSION inválida: '$VERSAO'" >&2; exit 1; }

cd "$FIRMWARE"
if [ "$COMPILAR" = 1 ]; then
  "$PIO" run -e "$AMBIENTE"
fi

TMPDIR_GBW=$(mktemp -d)
trap 'rm -rf "$TMPDIR_GBW"' EXIT
"$PIO" project metadata -e "$AMBIENTE" --json-output >"$TMPDIR_GBW/meta.json"

# Lista "offset caminho nome" de cada imagem, na ordem dos offsets, e confere a NVS.
python3 - "$TMPDIR_GBW/meta.json" "$AMBIENTE" "$FIRMWARE/.pio/build/$AMBIENTE/partitions.bin" \
  "$PREFIXO" >"$TMPDIR_GBW/imagens.txt" <<'PY'
import json, pathlib, struct, sys

meta = json.loads(pathlib.Path(sys.argv[1]).read_text())[sys.argv[2]]
tabela = pathlib.Path(sys.argv[3])
prefixo = sys.argv[4]
extra = meta.get("extra") or {}
imagens = [(int(i["offset"], 16), pathlib.Path(i["path"])) for i in extra.get("flash_images", [])]
app = pathlib.Path(meta["prog_path"]).with_suffix(".bin")
imagens.append((int(extra.get("application_offset", "0x10000"), 16), app))
imagens.sort()

if not any(o == 0 for o, _ in imagens):
    sys.exit("erro: nenhuma imagem no offset 0x0 (bootloader do ESP32-S3)")
for _, caminho in imagens:
    if not caminho.is_file():
        sys.exit(f"erro: falta {caminho} (rode sem --sem-build)")

# Faixa da NVS: lida da tabela de partições do build (tipo 1 = data, subtipo 2 = nvs).
# Sem a tabela, usa a faixa da tabela padrão do core (0x9000, 20 KB).
nvs = [(0x9000, 0xE000)]
if tabela.is_file():
    dados = tabela.read_bytes()
    achadas = []
    for i in range(0, len(dados) - 31, 32):
        if dados[i:i + 2] != b"\xaa\x50":
            continue
        _, tipo, subtipo, offset, tamanho = struct.unpack_from("<HBBII", dados, i)
        if tipo == 1 and subtipo == 2:
            achadas.append((offset, offset + tamanho))
    if achadas:
        nvs = achadas

def nome(offset, caminho):
    base = caminho.name
    if base == "bootloader.bin":
        return f"{prefixo}-bootloader.bin"
    if base == "partitions.bin":
        return f"{prefixo}-partitions.bin"
    if base == "boot_app0.bin":
        return f"{prefixo}-boot_app0.bin"
    if caminho == app:
        return f"{prefixo}-app.bin"
    return f"{prefixo}-0x{offset:x}-{base}"

erros = []
fim_anterior = 0
for offset, caminho in imagens:
    fim = offset + caminho.stat().st_size
    if offset < fim_anterior:
        erros.append(f"{caminho.name} em 0x{offset:x} sobrepõe a imagem anterior")
    fim_anterior = fim
    for ini_nvs, fim_nvs in nvs:
        if offset < fim_nvs and fim > ini_nvs:
            erros.append(f"{caminho.name} (0x{offset:x}–0x{fim - 1:x}) cai na NVS "
                         f"(0x{ini_nvs:x}–0x{fim_nvs - 1:x})")
if erros:
    sys.exit("erro: " + "; ".join(erros))

print("# nvs " + " ".join(f"0x{a:x}-0x{b - 1:x}" for a, b in nvs))
for offset, caminho in imagens:
    print(f"0x{offset:x} {caminho} {nome(offset, caminho)}")
PY

sed -n 's/^# nvs /  NVS (não é gravada): /p' "$TMPDIR_GBW/imagens.txt"
grep -v '^#' "$TMPDIR_GBW/imagens.txt" >"$TMPDIR_GBW/partes.txt"

# Aviso: a tabela de partições precisa caber na flash da placa (mínimo seguro: 4 MB).
python3 - "$FIRMWARE/.pio/build/$AMBIENTE/partitions.bin" <<'PY' || true
import struct, sys
dados = open(sys.argv[1], "rb").read()
fim = 0
for i in range(0, len(dados) - 31, 32):
    if dados[i:i + 2] != b"\xaa\x50":
        continue
    _, _, _, offset, tamanho = struct.unpack_from("<HBBII", dados, i)
    fim = max(fim, offset + tamanho)
mb = fim / (1024 * 1024)
print(f"  partições ocupam até {mb:.2f} MB da flash")
if fim > 4 * 1024 * 1024:
    print("  AVISO: a tabela de partições passa de 4 MB; não funciona em placas de 4 MB de flash")
PY

# Copia as partes. Arquivos antigos com o mesmo prefixo saem, para não sobrar
# binário de outra versão (ou o .bin único antigo) publicado no Pages.
mkdir -p "$PASTA"
find "$PASTA" -maxdepth 1 -type f -name "${PREFIXO}*.bin" -delete
ARGS=()
while read -r offset caminho destino; do
  cp "$caminho" "$PASTA/$destino"
  echo "  $offset  ${PASTA#"$RAIZ/"}/$destino"
  ARGS+=("$offset" "$caminho")
done <"$TMPDIR_GBW/partes.txt"

if [ -n "$FLASH_ARGS" ]; then
  mkdir -p "$(dirname "$FLASH_ARGS")"
  while read -r offset _ destino; do
    printf '%s %s\n' "$offset" "$destino"
  done <"$TMPDIR_GBW/partes.txt" >"$FLASH_ARGS"
  echo "  flash args: $FLASH_ARGS"
fi

if [ "$ESCREVER_MANIFEST" = 1 ]; then
  python3 - "$MANIFEST" "$VERSAO" "$PASTA" "$TMPDIR_GBW/partes.txt" <<'PY'
import json, os, pathlib, sys
arq = pathlib.Path(sys.argv[1])
versao = sys.argv[2]
pasta = pathlib.Path(sys.argv[3])
partes = []
for linha in pathlib.Path(sys.argv[4]).read_text().splitlines():
    offset, _, destino = linha.split(" ", 2)
    rel = os.path.relpath(pasta / destino, arq.parent).replace(os.sep, "/")
    partes.append({"path": rel, "offset": int(offset, 16)})
manifest = json.loads(arq.read_text()) if arq.is_file() else {"name": "Leverless ESP32-S3"}
manifest["version"] = versao
# Na primeira instalação o ESP Web Tools pergunta se apaga a flash; numa
# atualização, sem apagar, só as partes abaixo são escritas e a NVS fica.
manifest.setdefault("new_install_prompt_erase", True)
manifest.setdefault("new_install_improv_wait_time", 0)
manifest["builds"] = [{"chipFamily": "ESP32-S3", "parts": partes}]
arq.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n")
PY
  echo "  manifest: ${MANIFEST#"$RAIZ/"}"
fi

if [ -n "$MERGED" ]; then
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
  # esptool v5 usa "merge-bin" e opções com hífen; a v4 usa "merge_bin" e sublinhado.
  if "${ESPTOOL_CMD[@]}" merge-bin --help >/dev/null 2>&1; then
    MERGE=(merge-bin --output)
    OPCOES=(--flash-mode keep --flash-freq keep --flash-size keep)
  else
    MERGE=(merge_bin -o)
    OPCOES=(--flash_mode keep --flash_freq keep --flash_size keep)
  fi
  mkdir -p "$(dirname "$MERGED")"
  "${ESPTOOL_CMD[@]}" --chip esp32s3 "${MERGE[@]}" "$MERGED" "${OPCOES[@]}" "${ARGS[@]}"
  TAMANHO=$(stat -c %s "$MERGED")
  if [ "$TAMANHO" -gt $((4 * 1024 * 1024)) ]; then
    echo "erro: $MERGED tem $TAMANHO bytes, mais que 4 MB" >&2
    exit 1
  fi
  echo "  merged: $MERGED ($TAMANHO bytes; gravado em 0x0 APAGA a NVS)"
fi

echo "ok: partes em ${PASTA#"$RAIZ/"}, versão $VERSAO"

#!/usr/bin/env bash
# Atualiza uma biblioteca de terceiros copiada em docs/ (vendor) a partir do
# pacote publicado no npm, e regrava a entrada dela em docs/vendor.json
# (versão, integrity do .tgz e sha256 de cada arquivo).
#
# Uso: firmware/tools/atualizar_vendor.sh NOME [VERSAO]
#   NOME     esp-web-tools ou three (as entradas de docs/vendor.json)
#   VERSAO   versão exata do npm (padrão: a "latest" do registro)
#
# Depois: atualize a versão nos comentários do REUSE.toml e no
# THIRD_PARTY_NOTICES.txt, teste a página (gravador ou visualizador) e rode
# firmware/tools/conferir_vendor.py --rede. Precisa do npm (node 22).
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
NOME=${1:-}
VERSAO=${2:-latest}
[[ "$NOME" =~ ^(@[a-z0-9._-]+/)?[a-z0-9._-]+$ ]] || { echo "uso: $0 NOME [VERSAO]" >&2; exit 2; }
[[ "$VERSAO" =~ ^[0-9A-Za-z.+-]+$ ]] || { echo "erro: versão inválida: $VERSAO" >&2; exit 2; }
command -v npm >/dev/null 2>&1 || { echo "erro: npm não encontrado" >&2; exit 1; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
# --ignore-scripts: só baixa o .tgz; nada do pacote roda aqui.
TGZ=$(cd "$TMP" && npm pack --ignore-scripts --silent "$NOME@$VERSAO" | tail -n 1)
[ -f "$TMP/$TGZ" ] || { echo "erro: npm pack não gerou o .tgz" >&2; exit 1; }
python3 "$AQUI/conferir_vendor.py" --regravar "$NOME" --tgz "$TMP/$TGZ"
python3 "$AQUI/conferir_vendor.py"

#!/usr/bin/env bash
# Um comando para conferir localmente o que o CI confere (A-P3.67).
#
# Uso: firmware/tools/conferir_tudo.sh [--rapido]
#   1. firmware/tools/conferir_gerados.sh (versão, gerados, descritores,
#      pinos, vendor, protocolo do gravador, locks, versões fixadas, shell);
#   2. testes das páginas (cd firmware/web && npm test), se houver node;
#   3. reuse lint, se houver o reuse;
#   4. sem --rapido e com o PlatformIO: pio test -e native, native_asan e
#      native_cov + gcovr, e pio run -e esp32s3.
# O que faltar no computador é pulado com aviso (o CI roda tudo). Não roda o
# case, o KiCad, o fuzz, o arduino-cli nem o Playwright (veja CONTRIBUTING.md).
# Sai com 1 se alguma etapa que rodou falhar.
#
# Variáveis: PIO (comando do PlatformIO), REUSE (comando do reuse), PYTHON.
set -uo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../.." && pwd)
cd "$RAIZ" || exit 1
RAPIDO=0
case "${1:-}" in
  --rapido) RAPIDO=1 ;;
  -h|--help) sed -n '2,15p' "$AQUI/conferir_tudo.sh"; exit 0 ;;
  "") ;;
  *) echo "opção desconhecida: $1" >&2; exit 2 ;;
esac
PIO=${PIO:-pio}
REUSE=${REUSE:-reuse}

falhas=()
pulados=()
etapa() {
  local nome="$1"; shift
  echo "== $nome"
  "$@" || falhas+=("$nome")
}

etapa "gerados e versões" "$AQUI/conferir_gerados.sh"

if command -v node >/dev/null 2>&1; then
  etapa "páginas (npm test)" bash -c 'cd firmware/web && npm test --silent'
else
  pulados+=("páginas (sem node)")
fi

if command -v "$REUSE" >/dev/null 2>&1; then
  etapa "licenças (reuse lint)" "$REUSE" lint -q
else
  pulados+=("reuse lint (sem o reuse)")
fi

if [ "$RAPIDO" = 1 ]; then
  pulados+=("PlatformIO (--rapido)")
elif command -v "$PIO" >/dev/null 2>&1; then
  etapa "lógica (pio test -e native)" bash -c "cd firmware && '$PIO' test -e native"
  etapa "ASan/UBSan (pio test -e native_asan)" bash -c "cd firmware && '$PIO' test -e native_asan"
  etapa "cobertura (native_cov + gcovr)" bash -c "cd firmware && '$PIO' test -e native_cov && gcovr --print-summary"
  etapa "firmware (pio run -e esp32s3)" bash -c "cd firmware && '$PIO' run -e esp32s3"
else
  pulados+=("PlatformIO (sem o pio)")
fi

echo
[ "${#pulados[@]}" -gt 0 ] && printf 'pulado: %s\n' "${pulados[@]}"
if [ "${#falhas[@]}" -gt 0 ]; then
  printf 'FALHOU: %s\n' "${falhas[@]}"
  exit 1
fi
echo "ok: tudo o que rodou passou"

#!/usr/bin/env bash
# Compila e roda os alvos de fuzzing da lógica do firmware (libFuzzer + ASan + UBSan).
#
# Uso: firmware/tools/fuzz.sh [-t SEGUNDOS] [--so-compilar] [--listar] [--minimizar] [ALVO...]
#   -t SEGUNDOS    tempo de cada alvo (padrão: 60; variável FUZZ_SEGUNDOS)
#   --so-compilar  só compila (para conferir no CI de cada push)
#   --listar       só lista os alvos encontrados
#   --minimizar    no fim de cada alvo, reduz o corpus de trabalho com -merge=1
#                  (mesma cobertura, menos arquivos; é o que o fuzz.yml guarda no cache)
#   ALVO           nome do arquivo sem .cpp (padrão: todos)
#
# Alvos: cada firmware/test/fuzz/*.cpp que define LLVMFuzzerTestOneInput. Cada um
# é ligado com todas as fontes de firmware/lib/core/src/*.cpp (lógica pura, sem
# Arduino). Sementes opcionais em firmware/test/fuzz/corpus/<alvo>/ e dicionário
# opcional em firmware/test/fuzz/<alvo>.dict.
#
# Saída em firmware/.pio/fuzz/<alvo>/: binário, corpus de trabalho (que
# persiste entre execuções: o fuzz.yml o guarda no cache do Actions) e os casos
# que quebraram (crash-*, leak-*, timeout-*). Sai com código 1 se algum alvo
# não compilar ou achar um problema.
#
# Variáveis: CXX (padrão clang++; precisa do libFuzzer, que vem com o clang).
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/.." && pwd)
FONTES_FUZZ="$FIRMWARE/test/fuzz"
CORE="$FIRMWARE/lib/core/src"
SAIDA="$FIRMWARE/.pio/fuzz"
SEGUNDOS=${FUZZ_SEGUNDOS:-60}
SO_COMPILAR=0
LISTAR=0
MINIMIZAR=0
PEDIDOS=()

while [ $# -gt 0 ]; do
  case "$1" in
    -t) SEGUNDOS="$2"; shift ;;
    --so-compilar) SO_COMPILAR=1 ;;
    --listar) LISTAR=1 ;;
    --minimizar) MINIMIZAR=1 ;;
    -h|--help) sed -n '2,23p' "$0"; exit 0 ;;
    -*) echo "opção desconhecida: $1" >&2; exit 2 ;;
    *) PEDIDOS+=("${1%.cpp}") ;;
  esac
  shift
done
[[ "$SEGUNDOS" =~ ^[0-9]+$ ]] || { echo "erro: -t precisa de um número de segundos" >&2; exit 2; }

# Alvos encontrados (só os arquivos com LLVMFuzzerTestOneInput; o resto pode ser apoio).
ALVOS=()
if [ -d "$FONTES_FUZZ" ]; then
  while IFS= read -r arq; do
    if grep -q "LLVMFuzzerTestOneInput" "$arq"; then
      ALVOS+=("$(basename "$arq" .cpp)")
    fi
  done < <(find "$FONTES_FUZZ" -maxdepth 1 -type f -name '*.cpp' | sort)
fi

if [ ${#ALVOS[@]} -eq 0 ]; then
  echo "nenhum alvo de fuzzing em ${FONTES_FUZZ#"$FIRMWARE/"}/ (arquivos .cpp com LLVMFuzzerTestOneInput)"
  exit 0
fi
echo "alvos: ${ALVOS[*]}"
[ "$LISTAR" = 1 ] && exit 0

if [ ${#PEDIDOS[@]} -gt 0 ]; then
  for p in "${PEDIDOS[@]}"; do
    printf '%s\n' "${ALVOS[@]}" | grep -qx -- "$p" || { echo "erro: alvo desconhecido: $p" >&2; exit 2; }
  done
  ALVOS=("${PEDIDOS[@]}")
fi

CXX=${CXX:-clang++}
command -v "$CXX" >/dev/null 2>&1 || { echo "erro: $CXX não encontrado (o libFuzzer vem com o clang)" >&2; exit 1; }

mapfile -t FONTES_CORE < <(find "$CORE" -maxdepth 1 -type f -name '*.cpp' | sort)
# Arquivos de apoio em test/fuzz/ (sem LLVMFuzzerTestOneInput) entram em todos os alvos.
APOIO=()
while IFS= read -r arq; do
  grep -q "LLVMFuzzerTestOneInput" "$arq" || APOIO+=("$arq")
done < <(find "$FONTES_FUZZ" -maxdepth 1 -type f -name '*.cpp' | sort)

FLAGS=(-std=gnu++17 -g -O1 -fno-omit-frame-pointer
       "-fsanitize=fuzzer,address,undefined" -fno-sanitize-recover=undefined
       -DFUZZING=1 -I"$CORE" -I"$FONTES_FUZZ")

export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1:abort_on_error=1:symbolize=1}
export UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1:halt_on_error=1}

FALHAS=()
for alvo in "${ALVOS[@]}"; do
  dir="$SAIDA/$alvo"
  mkdir -p "$dir/corpus"
  echo "== $alvo: compilando"
  if ! "$CXX" "${FLAGS[@]}" "$FONTES_FUZZ/$alvo.cpp" "${APOIO[@]}" "${FONTES_CORE[@]}" -o "$dir/$alvo"; then
    FALHAS+=("$alvo (não compilou)")
    continue
  fi
  [ "$SO_COMPILAR" = 1 ] && continue

  opcoes=(-max_total_time="$SEGUNDOS" -print_final_stats=1 -artifact_prefix="$dir/")
  [ -f "$FONTES_FUZZ/$alvo.dict" ] && opcoes+=(-dict="$FONTES_FUZZ/$alvo.dict")
  corpus=("$dir/corpus")
  [ -d "$FONTES_FUZZ/corpus/$alvo" ] && corpus+=("$FONTES_FUZZ/corpus/$alvo")

  echo "== $alvo: rodando por ${SEGUNDOS}s ($(find "$dir/corpus" -type f | wc -l) casos no corpus de trabalho)"
  if ! "$dir/$alvo" "${opcoes[@]}" "${corpus[@]}"; then
    FALHAS+=("$alvo (veja $dir/)")
    continue
  fi
  if [ "$MINIMIZAR" = 1 ]; then
    # -merge=1: copia para corpus.min só os casos que trazem cobertura nova.
    rm -rf "$dir/corpus.min"
    mkdir -p "$dir/corpus.min"
    if "$dir/$alvo" -merge=1 -artifact_prefix="$dir/" "$dir/corpus.min" "${corpus[@]}" >"$dir/merge.log" 2>&1; then
      rm -rf "$dir/corpus"
      mv "$dir/corpus.min" "$dir/corpus"
      echo "== $alvo: corpus minimizado para $(find "$dir/corpus" -type f | wc -l) casos"
    else
      echo "aviso: $alvo: -merge=1 falhou (veja $dir/merge.log); corpus mantido" >&2
    fi
  fi
done

if [ ${#FALHAS[@]} -gt 0 ]; then
  printf 'falhou: %s\n' "${FALHAS[@]}" >&2
  exit 1
fi
echo "ok: ${ALVOS[*]}"

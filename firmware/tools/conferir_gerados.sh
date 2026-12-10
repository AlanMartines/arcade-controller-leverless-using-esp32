#!/usr/bin/env bash
# Conferências rápidas dos arquivos gerados e das versões, só com python3 e
# bash (sem PlatformIO, Node, KiCad nem CadQuery). É o job "gerados" do ci.yml e o
# primeiro passo do release.yml (A-P1.7, A-P3.47): a mesma lista nos dois.
#
# Uso: firmware/tools/conferir_gerados.sh
# Roda todas, mostra o resultado de cada uma e sai com 1 se alguma falhar.
# Para gerar de novo o que estiver desatualizado: firmware/tools/gerar_tudo.sh.
set -uo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
RAIZ=$(cd "$AQUI/../.." && pwd)
cd "$RAIZ" || exit 1
PY=${PYTHON:-python3}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

falhas=()
passo() {
  local nome="$1"; shift
  echo "::group::$nome"
  if "$@"; then
    echo "::endgroup::"
    echo "ok   $nome"
  else
    echo "::endgroup::"
    echo "::error::falhou: $nome"
    falhas+=("$nome")
  fi
}

vetores4() {
  "$PY" firmware/test/vetores/gerar_vetores4.py "$TMP/protocolo4.json" >/dev/null \
    && cmp "$TMP/protocolo4.json" firmware/test/vetores/protocolo4.json \
    || { echo "protocolo4.json desatualizado: python3 firmware/test/vetores/gerar_vetores4.py firmware/test/vetores/protocolo4.json"; return 1; }
}

sintaxe_shell() {
  local f r=0
  for f in firmware/tools/*.sh firmware/tools/*/*.sh hardware/scripts/*.sh; do
    [ -f "$f" ] || continue
    bash -n "$f" || { echo "sintaxe: $f"; r=1; }
  done
  return "$r"
}

passo "versão (VERSION, version.h, manifest, CHANGELOG; nada na NVS)" "$PY" firmware/tools/conferir_versao.py
passo "página embutida em dia (web_page.h e docs/configurar)" "$PY" firmware/tools/gerar_pagina.py --conferir
passo "sketch da Arduino IDE em dia" "$PY" firmware/arduino/gerar_sketch.py --conferir
passo "vetores do protocolo 4 em dia" vetores4
passo "descritores HID iguais ao snapshot" "$PY" firmware/tools/conferir_descritores.py
passo "pinos (pins.h, cópias Arduino, pinout.md, wiring.md)" "$PY" firmware/tools/conferir_pinos.py
passo "bibliotecas copiadas em docs/ x docs/vendor.json" "$PY" firmware/tools/conferir_vendor.py
passo "menu do OLED: docs/uso.md x menu.cpp" "$PY" firmware/tools/conferir_menu_doc.py
passo "configurador entende o firmware do gravador (protocolo)" "$PY" firmware/tools/conferir_protocolo.py
passo "locks Python com hash e .python-version" "$PY" firmware/tools/conferir_locks.py
passo "versões fixadas fora do Dependabot" "$PY" firmware/tools/conferir_versoes_fixas.py
passo "scripts de shell (sintaxe)" sintaxe_shell
# case (só biblioteca padrão, segundos; sem CadQuery): rodam aqui para não
# depender do filtro de caminhos do case-variantes.yml (revisão, achado 4)
passo "case: cotas da carrier v2 x hardware/leverless_carrier.kicad_pcb" "$PY" case/conferir_carrier_case.py
passo "case: case/saida bate com o gerador (hash da origem)" "$PY" case/conferir_saida.py
passo "case: tabelas de docs/case-variantes.md x relatórios" "$PY" case/tabelas_docs.py --conferir

if [ "${#falhas[@]}" -gt 0 ]; then
  echo
  echo "FALHARAM ${#falhas[@]}:"
  printf '  - %s\n' "${falhas[@]}"
  exit 1
fi
echo
echo "ok: todas as conferências dos gerados passaram"

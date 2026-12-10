#!/usr/bin/env bash
# Sobe a versão do firmware para X.Y.Z em todos os lugares que o
# conferir_versao.py confere.
#
# Uso: firmware/tools/subir_versao.sh X.Y.Z[-rc.N] [--data AAAA-MM-DD] [--com-bin]
#   - firmware/VERSION e firmware/lib/core/src/version.h (pré-release, como
#     2.2.0-rc.1, vai inteira no FW_VERSION_STRING; MAJOR/MINOR/PATCH são 2/2/0);
#   - a "version" de docs/gravar/manifest.json (os .bin vêm da release pelo
#     pages.yml; com --com-bin, as partes locais também são regeradas);
#   - o sketch da Arduino IDE (roda firmware/arduino/gerar_sketch.py);
#   - CHANGELOG.md: o conteúdo de [Não lançado] vira "## [X.Y.Z] - data" e
#     abre uma seção [Não lançado] vazia em cima;
#   - com --com-bin, roda firmware/tools/gerar_bin_web.sh (build + partes e
#     manifest do gravador web). Sem ele, rode o script antes do commit.
# Não faz commit nem tag. No fim roda o conferir_versao.py.
set -euo pipefail

AQUI=$(cd "$(dirname "$0")" && pwd)
FIRMWARE=$(cd "$AQUI/.." && pwd)
RAIZ=$(cd "$FIRMWARE/.." && pwd)

NOVA=""
DATA=$(date -u +%Y-%m-%d)
COM_BIN=0
while [ $# -gt 0 ]; do
  case "$1" in
    --data) DATA="$2"; shift ;;
    --com-bin) COM_BIN=1 ;;
    -h|--help) sed -n '2,16p' "$0"; exit 0 ;;
    -*) echo "opção desconhecida: $1" >&2; exit 2 ;;
    *) NOVA="$1" ;;
  esac
  shift
done

[[ "$NOVA" =~ ^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(-[0-9A-Za-z.-]+)?$ ]] \
  || { echo "uso: $0 X.Y.Z[-rc.N] [--data AAAA-MM-DD] [--com-bin]" >&2; exit 2; }
MAJ=${BASH_REMATCH[1]} MIN=${BASH_REMATCH[2]} PAT=${BASH_REMATCH[3]}
[[ "$DATA" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]] || { echo "erro: data inválida: $DATA" >&2; exit 2; }

ATUAL=$(tr -d ' \t\r\n' <"$FIRMWARE/VERSION")
if [ "$ATUAL" = "$NOVA" ]; then
  echo "erro: firmware/VERSION já é $NOVA" >&2
  exit 1
fi
# A nova versão tem de ser maior que a atual, pela precedência do SemVer
# (2.2.0-rc.1 < 2.2.0-rc.2 < 2.2.0); o "sort -V" erra a pré-release.
python3 - "$ATUAL" "$NOVA" <<'PY' || exit 1
import sys
def chave(v):
    nucleo, _, pre = v.partition("-")
    ids = [(0, int(x), "") if x.isdigit() else (1, 0, x) for x in pre.split(".")] if pre else []
    # sem pré-release vem depois de qualquer pré-release da mesma versão
    return tuple(int(x) for x in nucleo.split(".")), (1,) if not pre else (0, ids)
atual, nova = sys.argv[1:3]
try:
    maior = chave(nova) > chave(atual)
except ValueError:
    sys.exit(f"erro: não consegui comparar {atual} e {nova}")
if not maior:
    sys.exit(f"erro: {nova} não é maior que {atual}")
PY

python3 - "$RAIZ" "$NOVA" "$MAJ" "$MIN" "$PAT" "$DATA" <<'PY'
import pathlib, re, sys
raiz = pathlib.Path(sys.argv[1])
nova, maj, mnr, pat, data = sys.argv[2:7]

ch = raiz / "CHANGELOG.md"
texto = ch.read_text(encoding="utf-8")
if f"## [{nova}]" in texto:
    sys.exit(f"erro: CHANGELOG.md já tem a seção [{nova}]")
m = re.search(r"^## \[Não lançado\][^\n]*\n(.*?)(?=^## \[)", texto, re.S | re.M)
if not m:
    sys.exit("erro: CHANGELOG.md sem a seção ## [Não lançado] seguida de uma versão")
corpo = m.group(1).strip()
if not corpo:
    sys.exit("erro: a seção [Não lançado] está vazia; nada para lançar")

h = raiz / "firmware" / "lib" / "core" / "src" / "version.h"
ht = h.read_text(encoding="utf-8")
for campo, valor in (("MAJOR", maj), ("MINOR", mnr), ("PATCH", pat)):
    ht, n = re.subn(rf"(#define\s+FW_VERSION_{campo}\s+)\d+", rf"\g<1>{valor}", ht)
    if n != 1:
        sys.exit(f"erro: FW_VERSION_{campo} não encontrado em {h}")
ht, n = re.subn(r'(#define\s+FW_VERSION_STRING\s+)"[^"]*"', rf'\g<1>"{nova}"', ht)
if n != 1:
    sys.exit(f"erro: FW_VERSION_STRING não encontrado em {h}")

novo = (texto[:m.start()] + "## [Não lançado]\n\n" + f"## [{nova}] - {data}\n\n" + corpo + "\n\n"
        + texto[m.end():])
h.write_text(ht, encoding="utf-8")
(raiz / "firmware" / "VERSION").write_text(nova + "\n", encoding="utf-8")
ch.write_text(novo, encoding="utf-8")
man = raiz / "docs" / "gravar" / "manifest.json"
if man.is_file():
    import json
    dados = json.loads(man.read_text(encoding="utf-8"))
    dados["version"] = nova
    man.write_text(json.dumps(dados, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
print(f"  VERSION, version.h, manifest.json e CHANGELOG.md: {nova} ({data})")
PY

python3 "$FIRMWARE/arduino/gerar_sketch.py"

if [ "$COM_BIN" = 1 ]; then
  "$AQUI/gerar_bin_web.sh"
fi

if python3 "$AQUI/conferir_versao.py"; then
  echo "pronto: revise o diff, faça o commit e crie a tag v$NOVA"
else
  echo "falta: rode firmware/tools/gerar_bin_web.sh (manifest e partes do gravador web) e confira de novo" >&2
fi

#!/usr/bin/env python3
"""Confere se o configurador publicado entende o firmware que o gravador serve
(A-P1.2 e A-P3.45).

    python3 firmware/tools/conferir_protocolo.py [--manifest ARQ] [--pagina ARQ]
                                                 [--feature ARQ] [--conferir-git]
    python3 firmware/tools/conferir_protocolo.py --gravar-manifest

O manifest do gravador (docs/gravar/manifest.json) leva, além do que o ESP Web
Tools lê, o campo "protocolo": o kProtocol (firmware/lib/core/src/feature.h)
do build cujas partes ele cita. Quem escreve é o gerar_bin_web.sh (do
feature.h do build, ou --protocolo no modo --da-release do pages.yml).

Confere:
  1. o kProtocol do feature.h do código (ou --feature) é o PROTOCOLO da página:
     o configurador do mesmo commit fala o protocolo inteiro do firmware;
  2. se o manifest cita partes, ele tem "protocolo", e a página
     (docs/configurar/protocolo.js, ou --pagina) aceita esse protocolo:
     igual a PROTOCOLO (tudo) ou listado em PROTOCOLOS_SO_LEITURA (só
     leitura: estado, teste de botões e "Atualizar firmware"; aviso, não erro);
  3. com --conferir-git: o "protocolo" do manifest é o kProtocol do feature.h
     no commit que gravou por último o *-app.bin de docs/gravar/firmware/
     (precisa do histórico do git).

--so-servido pula o item 1. É o modo do pages.yml, que junta a página do
main com o firmware da última release: ali o que importa é a página entender
o protocolo servido, que pode ser mais velho que o do main.

--gravar-manifest escreve no manifest o "protocolo" tirado do git (item 3).
Serve para o manifest de .bin que já estavam no git antes deste campo existir.

Sai com código 1 e uma linha "erro:" por problema.
"""
import argparse
import json
import pathlib
import re
import subprocess
import sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
FEATURE = RAIZ / "firmware" / "lib" / "core" / "src" / "feature.h"
FEATURE_GIT = "firmware/lib/core/src/feature.h"
PAGINA = RAIZ / "docs" / "configurar" / "protocolo.js"
MANIFEST = RAIZ / "docs" / "gravar" / "manifest.json"


def ler_kprotocol(texto):
    m = re.search(r"constexpr\s+uint8_t\s+kProtocol\s*=\s*(\d+)\s*;", texto)
    return int(m.group(1)) if m else None


def ler_pagina(texto):
    """(PROTOCOLO, conjunto dos aceitos só para leitura) do protocolo.js."""
    m = re.search(r"\bPROTOCOLO\s*=\s*(\d+)\s*;", texto)
    if not m:
        return None, set()
    leitura = set()
    m2 = re.search(r"\bPROTOCOLOS_SO_LEITURA\s*=\s*(?:Object\.freeze\()?\[([^\]]*)\]", texto)
    if m2:
        leitura = {int(x) for x in re.findall(r"\d+", m2.group(1))}
    return int(m.group(1)), leitura


def partes_do_manifest(manifest, arq):
    partes = [p for b in manifest.get("builds", []) for p in b.get("parts", [])]
    return [(arq.parent / p.get("path", "")).resolve() for p in partes]


def git(*args):
    return subprocess.run(["git", "-C", str(RAIZ), *args], check=True, capture_output=True,
                          text=True).stdout


def protocolo_pelo_git(manifest, arq):
    """kProtocol do feature.h no commit que gravou por último o *-app.bin."""
    apps = [p for p in partes_do_manifest(manifest, arq) if p.name.endswith("-app.bin") and p.is_file()]
    if len(apps) != 1:
        raise RuntimeError("o manifest não cita exatamente um *-app.bin presente no disco")
    rel = apps[0].relative_to(RAIZ).as_posix()
    commit = git("log", "-1", "--format=%H", "--", rel).strip()
    if not commit:
        raise RuntimeError(f"{rel} não tem histórico no git (clone raso? use fetch-depth: 0)")
    try:
        texto = git("show", f"{commit}:{FEATURE_GIT}")
    except subprocess.CalledProcessError as e:
        raise RuntimeError(f"sem {FEATURE_GIT} no commit {commit[:9]}: {e.stderr.strip()}") from e
    p = ler_kprotocol(texto)
    if p is None:
        raise RuntimeError(f"kProtocol não encontrado em {FEATURE_GIT} no commit {commit[:9]}")
    return p, commit


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--manifest", type=pathlib.Path, default=MANIFEST)
    ap.add_argument("--pagina", type=pathlib.Path, default=PAGINA, help="protocolo.js do configurador")
    ap.add_argument("--feature", type=pathlib.Path, default=FEATURE, help="feature.h do firmware")
    ap.add_argument("--conferir-git", action="store_true",
                    help="confere o 'protocolo' do manifest contra o feature.h do commit do app.bin")
    ap.add_argument("--so-servido", action="store_true",
                    help="não compara o feature.h com a página; só confere o protocolo servido")
    ap.add_argument("--gravar-manifest", action="store_true",
                    help="escreve no manifest o 'protocolo' tirado do git e sai")
    args = ap.parse_args()
    arq = args.manifest.resolve()

    manifest = json.loads(arq.read_text(encoding="utf-8")) if arq.is_file() else None

    if args.gravar_manifest:
        if manifest is None:
            print(f"erro: falta {arq}", file=sys.stderr)
            return 1
        try:
            p, commit = protocolo_pelo_git(manifest, arq)
        except (RuntimeError, subprocess.CalledProcessError) as e:
            print(f"erro: {e}", file=sys.stderr)
            return 1
        manifest["protocolo"] = p
        arq.write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"ok: {arq.name}: protocolo {p} (feature.h do commit {commit[:9]})")
        return 0

    erros, avisos, ok = [], [], []
    pag_txt = args.pagina.read_text(encoding="utf-8") if args.pagina.is_file() else ""
    protocolo, so_leitura = ler_pagina(pag_txt)
    if protocolo is None:
        erros.append(f"{args.pagina}: PROTOCOLO não encontrado")

    fw = ler_kprotocol(args.feature.read_text(encoding="utf-8")) if args.feature.is_file() else None
    if args.so_servido:
        pass
    elif fw is None:
        erros.append(f"{args.feature}: kProtocol não encontrado")
    elif protocolo is not None:
        if fw != protocolo:
            erros.append(f"o firmware fala o protocolo {fw} e a página ({args.pagina.name}) o {protocolo}: "
                         "regere a página (firmware/tools/gerar_pagina.py) ou acerte o feature.h")
        else:
            ok.append(f"firmware e página no protocolo {fw}")

    if manifest is None:
        erros.append(f"falta {arq}")
    else:
        partes = partes_do_manifest(manifest, arq)
        presentes = [p for p in partes if p.is_file()]
        servido = manifest.get("protocolo")
        if not presentes:
            ok.append("nenhuma parte do gravador no disco (o pages.yml confere as da release)")
        elif not isinstance(servido, int) or isinstance(servido, bool):
            erros.append(f"{arq.name}: falta o campo inteiro \"protocolo\" (rode gerar_bin_web.sh, ou "
                         "conferir_protocolo.py --gravar-manifest para .bin que já estão no git)")
        elif protocolo is not None:
            if servido == protocolo:
                ok.append(f"o gravador serve o protocolo {servido}, que a página entende por inteiro")
            elif servido in so_leitura:
                avisos.append(f"o gravador serve um firmware de protocolo {servido}, que a página só lê "
                              f"(PROTOCOLOS_SO_LEITURA); a configuração completa precisa do protocolo "
                              f"{protocolo}: publique uma release nova (A-P1.2)")
            else:
                erros.append(f"o gravador serve um firmware de protocolo {servido} e a página só aceita "
                             f"{protocolo}" + (f" e, só para leitura, {sorted(so_leitura)}" if so_leitura else "")
                             + ": o usuário grava e o configurador recusa o controle (A-P1.2)")
        if args.conferir_git and presentes and isinstance(servido, int):
            try:
                p, commit = protocolo_pelo_git(manifest, arq)
            except (RuntimeError, subprocess.CalledProcessError) as e:
                erros.append(f"--conferir-git: {e}")
            else:
                if p != servido:
                    erros.append(f"{arq.name}: protocolo {servido}, mas o feature.h do commit {commit[:9]} "
                                 f"(o que gravou o app.bin) tem kProtocol = {p}")
                else:
                    ok.append(f"protocolo {p} confere com o feature.h do commit {commit[:9]}")

    for a in avisos:
        print(f"::warning::{a}")
    for o in ok:
        print(f"ok: {o}")
    for e in erros:
        print(f"erro: {e}")
    return 1 if erros else 0


if __name__ == "__main__":
    sys.exit(main())

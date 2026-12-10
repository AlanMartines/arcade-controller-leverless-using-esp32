#!/usr/bin/env python3
"""Gera o SBOM CycloneDX 1.6 (JSON) do firmware e das páginas, só com a biblioteca padrão.

    (cd firmware && pio pkg list -e esp32s3) > pacotes.txt
    python3 firmware/tools/gerar_sbom.py --pkg-list pacotes.txt \\
        --versions ~/.platformio/packages/framework-arduinoespressif32-esp32s3-libs/versions.txt \\
        --versao 2.2.0 --commit "$GITHUB_SHA" -o leverless-sbom.cdx.json

Fontes:
  --pkg-list  saída de "pio pkg list -e esp32s3": plataforma, framework,
              bibliotecas pré-compiladas, toolchain e esptool, com versão;
  --versions  versions.txt das bibliotecas pré-compiladas do core (esp-idf,
              arduino-esp32, tinyusb e os componentes do registro da Espressif,
              com commit). Os componentes listados vêm no pacote; nem todos
              acabam ligados ao binário (a propriedade "leverless:ligado" diz
              "talvez");
  --vendor    docs/vendor.json (esp-web-tools e three.js copiados nas páginas).

--exigir NOMES (separados por vírgula) falha se algum nome do versions.txt
(ex.: esp-idf,arduino,tinyusb) ou do vendor.json não virar componente. A
release usa para o SBOM atestado nunca sair sem o ESP-IDF e a TinyUSB, que o
corpo da release promete (A-P3.48).

O esp-idf-sbom precisa do project_description.json de um build do IDF, que o
build do PlatformIO/Arduino não gera; por isso este gerador próprio. A data do
SBOM vem de SOURCE_DATE_EPOCH (build reproduzível) ou da hora atual.
"""
import argparse
import base64
import datetime
import json
import os
import pathlib
import re
import sys
import urllib.parse
import uuid

RAIZ = pathlib.Path(__file__).resolve().parents[2]
NS = uuid.UUID("2f6c3c1e-6d0c-4b52-9a39-6b3a1f0c9e11")

# Licenças conhecidas (SPDX) e repositório de origem dos itens do versions.txt.
CONHECIDOS = {
    "esp-idf": ("Apache-2.0", "espressif/esp-idf"),
    "arduino": ("LGPL-2.1-or-later", "espressif/arduino-esp32"),
    "tinyusb": ("MIT", "hathach/tinyusb"),
    "lib-builder": ("Apache-2.0", "espressif/esp32-arduino-lib-builder"),
}
PIO_LICENCAS = {
    "framework-arduinoespressif32": "LGPL-2.1-or-later",
    "framework-arduinoespressif32-esp32s3-libs": "Apache-2.0 AND LGPL-2.1-or-later AND MIT",
    "tool-esptool": "GPL-2.0-or-later",
    "espressif32": "Apache-2.0",
}


def q(texto):
    """Versão codificada para o purl ("+" vira %2B)."""
    return urllib.parse.quote(texto, safe=".-_~")


def ref(*partes):
    return str(uuid.uuid5(NS, "/".join(partes)))


def ler_pkg_list(texto):
    """[(dono, nome, versão)] da árvore do "pio pkg list"."""
    out = []
    for linha in texto.splitlines():
        m = re.match(r"^\s*(?:[├└│─\s]*)?(Platform\s+)?([\w.-]+)\s+@\s+(\S+)(?:\s+\(required:\s+([^)]*)\))?",
                     linha)
        if not m:
            continue
        nome, versao, req = m.group(2), m.group(3), m.group(4) or ""
        dono = req.split("/")[0] if "/" in req else "platformio"
        out.append((dono, nome, versao))
    return out


def ler_versions(texto):
    """[(nome, versão ou ref, commit)] do versions.txt ("nome: versão [commit]")."""
    out = []
    for linha in texto.splitlines():
        if ":" not in linha:
            continue
        nome, _, resto = linha.partition(":")
        partes = resto.split()
        versao = partes[0] if partes else ""
        commit = partes[1] if len(partes) > 1 and re.fullmatch(r"[0-9a-f]{7,40}", partes[1]) else ""
        out.append((nome.strip(), versao, commit))
    return out


def comp_pio(dono, nome, versao):
    c = {
        "type": "framework" if nome.startswith("framework") else
                "platform" if nome == "espressif32" else "application",
        "bom-ref": ref("pio", dono, nome, versao),
        "group": dono,
        "name": nome,
        "version": versao,
        "purl": f"pkg:generic/{dono}/{nome}@{q(versao)}?repository_url=https://registry.platformio.org",
        "properties": [{"name": "leverless:origem", "value": "pio pkg list"}],
    }
    if nome in PIO_LICENCAS:
        c["licenses"] = [{"expression": PIO_LICENCAS[nome]}]
    if nome.startswith(("tool-", "toolchain-")):
        c["properties"].append({"name": "leverless:ligado", "value": "não (ferramenta de build)"})
    return c


def comp_versions(nome, versao, commit):
    if nome in CONHECIDOS:
        lic, repo = CONHECIDOS[nome]
        dono, proj = repo.split("/")
        ver_purl = commit or versao
        c = {"type": "library", "bom-ref": ref("idf", nome, versao, commit), "group": dono, "name": proj,
             "version": versao, "purl": f"pkg:github/{repo}@{q(ver_purl)}",
             "licenses": [{"expression": lic}],
             "properties": [{"name": "leverless:ligado", "value": "sim"}]}
        if commit:
            c["properties"].append({"name": "leverless:commit", "value": commit})
        if nome == "esp-idf" and re.fullmatch(r"v\d+\.\d+(\.\d+)?", versao):
            c["cpe"] = f"cpe:2.3:a:espressif:esp-idf:{versao[1:]}:*:*:*:*:*:*:*"
        return c
    dono, _, proj = nome.partition("__")
    if not proj:
        dono, proj = "desconhecido", nome
    c = {"type": "library", "bom-ref": ref("comp", nome, versao), "group": dono, "name": proj,
         "version": versao or "desconhecida",
         "properties": [{"name": "leverless:ligado", "value": "talvez (vem no pacote do core)"}]}
    if versao:
        c["purl"] = (f"pkg:generic/{dono}/{proj}@{q(versao)}"
                     "?repository_url=https://components.espressif.com")
    return c


def comp_vendor(p):
    alg = p["integrity"].split("-", 1)
    return {"type": "library", "bom-ref": ref("npm", p["nome"], p["versao"]), "name": p["nome"],
            "version": p["versao"], "purl": f"pkg:npm/{p['nome']}@{p['versao']}",
            "licenses": [{"expression": p["licenca"]}],
            "hashes": [{"alg": "SHA-512", "content": base64.b64decode(alg[1]).hex()}]
            if len(alg) == 2 and alg[0] == "sha512" else [],
            "properties": [{"name": "leverless:uso", "value": p.get("uso", "")},
                           {"name": "leverless:destino", "value": p["destino"]}]}


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pkg-list", type=pathlib.Path, required=True)
    ap.add_argument("--versions", type=pathlib.Path)
    ap.add_argument("--vendor", type=pathlib.Path, default=RAIZ / "docs" / "vendor.json")
    ap.add_argument("--versao", required=True, help="versão do firmware (sem o v)")
    ap.add_argument("--commit", default="")
    ap.add_argument("-o", "--saida", type=pathlib.Path, required=True)
    ap.add_argument("--exigir", default="",
                    help="nomes (vírgula) do versions.txt/vendor.json que têm de estar no SBOM")
    args = ap.parse_args()
    exigidos = [n.strip() for n in args.exigir.split(",") if n.strip()]
    if exigidos and not (args.versions and args.versions.is_file()):
        sys.exit(f"erro: --exigir {','.join(exigidos)} precisa do --versions (versions.txt do core)")

    pio = ler_pkg_list(args.pkg_list.read_text(encoding="utf-8"))
    if not pio:
        sys.exit("erro: nenhum pacote no --pkg-list (é a saída do 'pio pkg list'?)")
    componentes = [comp_pio(*p) for p in pio]
    achados = set()
    if args.versions:
        versions = ler_versions(args.versions.read_text(encoding="utf-8"))
        achados |= {n for n, _, _ in versions}
        componentes += [comp_versions(*v) for v in versions]
    if args.vendor and args.vendor.is_file():
        vendor = json.loads(args.vendor.read_text(encoding="utf-8"))["pacotes"]
        achados |= {p["nome"] for p in vendor}
        componentes += [comp_vendor(p) for p in vendor]
    faltam = [n for n in exigidos if n not in achados]
    if faltam:
        sys.exit(f"erro: o SBOM ficaria sem {', '.join(faltam)} (versions.txt: {args.versions}); "
                 "a plataforma mudou o formato ou o lugar do versions.txt?")

    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    quando = (datetime.datetime.fromtimestamp(int(epoch), datetime.timezone.utc) if epoch
              else datetime.datetime.now(datetime.timezone.utc))
    principal = ref("leverless", args.versao, args.commit)
    sbom = {
        "bomFormat": "CycloneDX",
        "specVersion": "1.6",
        "serialNumber": f"urn:uuid:{uuid.uuid5(NS, 'sbom/' + args.versao + '/' + args.commit)}",
        "version": 1,
        "metadata": {
            "timestamp": quando.strftime("%Y-%m-%dT%H:%M:%SZ"),
            "tools": {"components": [{"type": "application", "name": "gerar_sbom.py",
                                      "group": "leverless"}]},
            "component": {
                "type": "firmware", "bom-ref": principal, "name": "leverless-esp32s3",
                "version": args.versao,
                "purl": f"pkg:github/AlanMartines/arcade-controller-leverless-using-esp32@v{args.versao}",
                "licenses": [{"expression": "MIT AND LGPL-2.1-or-later AND Apache-2.0"}],
                "properties": [{"name": "leverless:commit", "value": args.commit}] if args.commit else [],
            },
        },
        "components": componentes,
        "dependencies": [{"ref": principal, "dependsOn": [c["bom-ref"] for c in componentes]}],
    }
    args.saida.write_text(json.dumps(sbom, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"ok: {args.saida} com {len(componentes)} componentes")
    return 0


if __name__ == "__main__":
    sys.exit(main())

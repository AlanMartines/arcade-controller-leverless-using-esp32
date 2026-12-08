#!/usr/bin/env python3
"""Compacta a página do modo configuração (firmware/web/) com gzip e grava
firmware/src/web_page.h, que vai dentro do firmware.

    python3 firmware/tools/gerar_pagina.py            # gera
    python3 firmware/tools/gerar_pagina.py --conferir # só confere (CI)

A saída é determinística (gzip sem data nem nome de arquivo): gerar duas
vezes dá o mesmo arquivo. Edite firmware/web/ e gere de novo; nunca edite
web_page.h à mão.
"""
import gzip
import pathlib
import sys

FW = pathlib.Path(__file__).resolve().parent.parent
WEB = FW / "web"
SAIDA = FW / "src" / "web_page.h"

# caminho servido, arquivo, tipo
ARQUIVOS = [
    ("/", "index.html", "text/html; charset=utf-8"),
    ("/app.js", "app.js", "text/javascript; charset=utf-8"),
    ("/estilo.css", "estilo.css", "text/css; charset=utf-8"),
]


def bytes_c(dados: bytes) -> str:
    linhas = []
    for i in range(0, len(dados), 20):
        linhas.append("    " + ", ".join(f"0x{b:02x}" for b in dados[i:i + 20]) + ",")
    return "\n".join(linhas)


def gerar() -> str:
    partes = [
        "// Página do modo configuração por Wi-Fi, compactada com gzip.",
        "// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de",
        "// firmware/web/: edite lá e gere de novo.",
        "#pragma once",
        "",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "",
        "struct WebAsset {",
        "  const char* path;",
        "  const char* type;",
        "  const uint8_t* data;",
        "  size_t len;",
        "};",
        "",
    ]
    itens = []
    total = 0
    for n, (caminho, nome, tipo) in enumerate(ARQUIVOS):
        original = (WEB / nome).read_bytes()
        comp = gzip.compress(original, compresslevel=9, mtime=0)
        total += len(comp)
        partes += [f"// {nome}: {len(original)} bytes, {len(comp)} compactado",
                   f"const uint8_t kWebAsset{n}[] = {{", bytes_c(comp), "};", ""]
        itens.append(f'    {{"{caminho}", "{tipo}", kWebAsset{n}, sizeof(kWebAsset{n})}},')
    partes += ["const WebAsset kWebAssets[] = {", *itens, "};", ""]
    print(f"página: {len(ARQUIVOS)} arquivos, {total} bytes compactados")
    return "\n".join(partes)


def main():
    texto = gerar()
    if "--conferir" in sys.argv:
        if not SAIDA.exists() or SAIDA.read_text() != texto:
            sys.exit(f"{SAIDA.relative_to(FW.parent)} está desatualizado: rode firmware/tools/gerar_pagina.py")
        print("ok: web_page.h em dia")
        return
    SAIDA.write_text(texto)
    print("gerado", SAIDA.relative_to(FW.parent))


if __name__ == "__main__":
    main()

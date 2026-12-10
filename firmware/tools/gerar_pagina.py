#!/usr/bin/env python3
"""Compacta a página do modo configuração (firmware/web/) com gzip e grava
firmware/src/web_page.h, que vai dentro do firmware. Também copia o módulo
comum do protocolo (firmware/web/protocolo.js, fonte única) para
docs/configurar/protocolo.js, usado pelo configurador WebHID do GitHub Pages.

    python3 firmware/tools/gerar_pagina.py            # gera
    python3 firmware/tools/gerar_pagina.py --conferir # só confere (CI)

A saída é determinística (gzip sem data nem nome de arquivo): gerar duas
vezes dá o mesmo arquivo. Edite firmware/web/ e gere de novo; nunca edite
web_page.h nem docs/configurar/protocolo.js à mão.

Antes de compactar, o JavaScript perde as linhas só de comentário e o recuo
(e o CSS, os comentários de linha inteira): menos bytes na flash. O original
legível fica em firmware/web/.
"""
import gzip
import pathlib
import sys

FW = pathlib.Path(__file__).resolve().parent.parent
WEB = FW / "web"
SAIDA = FW / "src" / "web_page.h"
COPIA = FW.parent / "docs" / "configurar" / "protocolo.js"
CABECALHO_COPIA = ("// ARQUIVO GERADO por firmware/tools/gerar_pagina.py a partir de\n"
                   "// firmware/web/protocolo.js: edite lá e gere de novo.\n")

# caminho servido, arquivo, tipo
ARQUIVOS = [
    ("/", "index.html", "text/html; charset=utf-8"),
    ("/app.js", "app.js", "text/javascript; charset=utf-8"),
    ("/estilo.css", "estilo.css", "text/css; charset=utf-8"),
    ("/protocolo.js", "protocolo.js", "text/javascript; charset=utf-8"),
]


def enxugar(nome: str, dados: bytes) -> bytes:
    """Tira linhas só de comentário e o recuo (JS) ou comentários de linha
    inteira (CSS). Conservador: não mexe em nada dentro de uma linha."""
    if nome.endswith(".js"):
        linhas = [l.strip() for l in dados.decode().splitlines()]
        linhas = [l for l in linhas if l and not l.startswith("//")]
    elif nome.endswith(".css"):
        linhas = [l.strip() for l in dados.decode().splitlines()]
        linhas = [l for l in linhas if l and not (l.startswith("/*") and l.endswith("*/"))]
    else:
        return dados
    return ("\n".join(linhas) + "\n").encode()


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
        comp = gzip.compress(enxugar(nome, original), compresslevel=9, mtime=0)
        total += len(comp)
        partes += [f"// {nome}: {len(original)} bytes, {len(comp)} compactado",
                   f"const uint8_t kWebAsset{n}[] = {{", bytes_c(comp), "};", ""]
        itens.append(f'    {{"{caminho}", "{tipo}", kWebAsset{n}, sizeof(kWebAsset{n})}},')
    partes += ["const WebAsset kWebAssets[] = {", *itens, "};", ""]
    print(f"página: {len(ARQUIVOS)} arquivos, {total} bytes compactados")
    return "\n".join(partes)


def main():
    texto = gerar()
    copia = CABECALHO_COPIA + (WEB / "protocolo.js").read_text()
    if "--conferir" in sys.argv:
        erros = []
        if not SAIDA.exists() or SAIDA.read_text() != texto:
            erros.append(str(SAIDA.relative_to(FW.parent)))
        if not COPIA.exists() or COPIA.read_text() != copia:
            erros.append(str(COPIA.relative_to(FW.parent)))
        if erros:
            sys.exit(f"desatualizado: {', '.join(erros)}; rode firmware/tools/gerar_pagina.py")
        print("ok: web_page.h e docs/configurar/protocolo.js em dia")
        return
    SAIDA.write_text(texto)
    COPIA.write_text(copia)
    print("gerado", SAIDA.relative_to(FW.parent), "e", COPIA.relative_to(FW.parent))


if __name__ == "__main__":
    main()

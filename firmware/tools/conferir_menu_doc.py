#!/usr/bin/env python3
"""Confere a tabela do menu do OLED em docs/uso.md contra o kLabels de
firmware/lib/core/src/menu.cpp (A-P3.53): mesmos itens, na mesma ordem,
numerados de 1 a N.

    python3 firmware/tools/conferir_menu_doc.py [RAIZ]

A tabela fica entre os marcadores <!-- menu-oled:inicio ... --> e
<!-- menu-oled:fim --> do uso.md; cada linha começa com "| N | `RÓTULO` |".
Mudou um item do menu? Acerte a tabela junto. Sai com código 1 se divergir.
(Adaptado do script do agente DOC, rodada 3.)
"""
import pathlib
import re
import sys

RAIZ = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).resolve().parents[2]


def main():
    cpp = (RAIZ / "firmware" / "lib" / "core" / "src" / "menu.cpp").read_text(encoding="utf-8")
    m = re.search(r"kLabels\[kItems\]\s*=\s*\{(.*?)\};", cpp, re.S)
    if not m:
        print("erro: kLabels[kItems] não encontrado em menu.cpp")
        return 1
    codigo = re.findall(r'"([^"]*)"', m.group(1))
    doc = (RAIZ / "docs" / "uso.md").read_text(encoding="utf-8")
    t = re.search(r"<!-- menu-oled:inicio.*?-->(.*?)<!-- menu-oled:fim -->", doc, re.S)
    if not t:
        print("erro: docs/uso.md sem os marcadores <!-- menu-oled:inicio --> e <!-- menu-oled:fim -->")
        return 1
    linhas = re.findall(r"^\|\s*(\d+)\s*\|\s*`([^`]+)`\s*\|", t.group(1), re.M)
    nums = [int(n) for n, _ in linhas]
    docs = [nome for _, nome in linhas]
    if docs != codigo or nums != list(range(1, len(docs) + 1)):
        print("erro: a tabela do menu em docs/uso.md difere do kLabels de menu.cpp")
        print("  menu.cpp:", codigo)
        print("  uso.md:  ", docs)
        return 1
    print(f"ok: {len(docs)} itens do menu do OLED na mesma ordem em menu.cpp e docs/uso.md")
    return 0


if __name__ == "__main__":
    sys.exit(main())

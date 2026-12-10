"""Extensão do Python-Markdown para o site de documentação (mkdocs.yml).

Os .md de docs/ apontam para arquivos do repositório fora da pasta
(``../case/gerar_case.py``, ``../hardware/README.md``, ``../CHANGELOG.md``).
No GitHub esses links funcionam; no site gerado a partir de docs/ eles
quebrariam. Esta extensão troca, só no HTML do site, todo link e imagem que
começa com ``../`` pelo endereço do arquivo no GitHub (ramo main):

- pasta (termina em ``/``)   -> https://github.com/<repo>/tree/main/<caminho>
- arquivo                    -> https://github.com/<repo>/blob/main/<caminho>
- imagem (``<img src>``)     -> https://github.com/<repo>/raw/main/<caminho>

Funciona igual no Zensical e no MkDocs (os dois usam o Python-Markdown) e
roda antes da conferência de links do MkDocs, então o ``--strict`` continua
valendo para os links entre as páginas de docs/.

Todas as páginas ficam na raiz de docs/, por isso ``../`` é sempre a raiz do
repositório. Uma página numa subpasta precisaria do caminho dela aqui.
"""

from __future__ import annotations

import posixpath
import xml.etree.ElementTree as ET

from markdown import Markdown
from markdown.extensions import Extension
from markdown.treeprocessors import Treeprocessor

REPO = "https://github.com/AlanMartines/arcade-controller-leverless-using-esp32"
RAMO = "main"


def para_github(url: str, imagem: bool = False) -> str | None:
    """Devolve o endereço no GitHub para um link ``../...``, ou None."""
    if not url.startswith("../"):
        return None
    caminho, _, ancora = url.partition("#")
    pasta = caminho.endswith("/")
    caminho = posixpath.normpath(caminho[3:])
    if caminho.startswith("..") or caminho in ("", "."):
        return None  # sai do repositório: deixa como está
    if imagem:
        tipo = "raw"
    elif pasta:
        tipo = "tree"
    else:
        tipo = "blob"
    final = f"{REPO}/{tipo}/{RAMO}/{caminho}"
    if pasta:
        final += "/"
    if ancora:
        final += "#" + ancora
    return final


class _Reescreve(Treeprocessor):
    def run(self, root: ET.Element) -> None:
        for el in root.iter():
            if el.tag == "a" and el.get("href"):
                novo = para_github(el.get("href", ""))
                if novo:
                    el.set("href", novo)
            elif el.tag == "img" and el.get("src"):
                novo = para_github(el.get("src", ""), imagem=True)
                if novo:
                    el.set("src", novo)


class LinksRepoExtension(Extension):
    def extendMarkdown(self, md: Markdown) -> None:  # noqa: N802 (API do Markdown)
        # Prioridade acima da do MkDocs (0), para rodar antes da conferência
        # de links dele.
        md.treeprocessors.register(_Reescreve(md), "links_repo", 5)


def makeExtension(**kwargs) -> LinksRepoExtension:  # noqa: N802 (API do Markdown)
    return LinksRepoExtension(**kwargs)

"""Origem de uma geração do case, sem CadQuery (A-P2.33).

Usado pelo gerar_case.py (grava o bloco "origem" no relatorio.json) e pelo
conferir_saida.py (confere a saída versionada sem gerar nada): hashes dos
arquivos que definem a geometria, a lista de variantes do --variantes (lida
do gerar_case.py sem importá-lo) e o nome e a linha de comando canônica de
cada variante.
"""
from __future__ import annotations

import ast
import hashlib
import pathlib

AQUI = pathlib.Path(__file__).resolve().parent
# Arquivos que definem a geometria e a saída. Mudou um deles, gere de novo.
# carrier_v2.py só conta nas gerações com --carrier-v2 (as cotas da placa não
# mudam o resto): uma mudança na placa pede só as variantes da carrier.
ARQUIVOS_DO_GERADOR = ("gerar_case.py", "detalhes_web.py", "glb_web.py", "origem.py")
ARQUIVO_CARRIER = "carrier_v2.py"


def hashes_do_gerador(aqui: pathlib.Path = AQUI, carrier: bool = False) -> dict:
    """sha256 de cada arquivo do gerador e dos layouts (juntos, em ordem)."""
    nomes = ARQUIVOS_DO_GERADOR + ((ARQUIVO_CARRIER,) if carrier else ())
    h = {n: hashlib.sha256((aqui / n).read_bytes()).hexdigest() for n in nomes}
    lay = hashlib.sha256()
    for arq in sorted((aqui / "layouts").glob("*.json")):
        lay.update(arq.name.encode() + b"\0" + arq.read_bytes() + b"\0")
    h["layouts"] = lay.hexdigest()
    return h


def ler_listas(gerador: pathlib.Path = AQUI / "gerar_case.py") -> tuple[tuple, tuple]:
    """(FLAGS_VARIANTE, VARIANTES_COMBINADAS) lidas do código, sem importar."""
    val = {}
    for n in ast.parse(gerador.read_text(encoding="utf-8")).body:
        if (isinstance(n, ast.Assign) and len(n.targets) == 1
                and getattr(n.targets[0], "id", "") in ("FLAGS_VARIANTE", "VARIANTES_COMBINADAS")):
            val[n.targets[0].id] = ast.literal_eval(n.value)
    return tuple(val["FLAGS_VARIANTE"]), tuple(tuple(c) for c in val["VARIANTES_COMBINADAS"])


def separar(tokens) -> tuple[list[str], str, int]:
    """Linha de comando já validada -> (flags, layout, jacks)."""
    flags, layout, jacks, it = [], "hitbox", 0, iter(tokens)
    for t in it:
        if t == "--layout":
            layout = next(it)
        elif t == "--jacks":
            jacks = int(next(it))
        else:
            flags.append(t)
    return flags, layout, jacks


def argumentos_canonicos(ordem, flags, layout="hitbox", jacks=0) -> list[str]:
    """Linha de comando da variante com as flags na ordem de FLAGS_VARIANTE."""
    a = [f for f in ordem if f in flags]
    if layout != "hitbox":
        a += ["--layout", layout]
    if jacks:
        a += ["--jacks", str(jacks)]
    return a


def nome_variante(ordem, flags, layout="hitbox", jacks=0) -> str:
    """Nome da pasta em saida/variantes/."""
    nome = "_".join(f.lstrip("-").replace("-", "_") for f in ordem if f in flags)
    if jacks:
        nome = f"jacks_{jacks}" + (f"_{nome}" if nome else "")
    if layout != "hitbox":
        nome = f"layout_{layout}" + (f"_{nome}" if nome else "")
    return nome


def variantes_esperadas(gerador: pathlib.Path = AQUI / "gerar_case.py") -> dict[str, list[str]]:
    """{nome da pasta: argumentos canônicos} de tudo que o --variantes gera."""
    ordem, combinadas = ler_listas(gerador)
    res = {}
    for toks in [(f,) for f in ordem] + list(combinadas):
        fl, lay, jk = separar(toks)
        res[nome_variante(ordem, fl, lay, jk)] = argumentos_canonicos(ordem, fl, lay, jk)
    return res

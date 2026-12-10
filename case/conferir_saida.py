#!/usr/bin/env python3
"""Confere que case/saida é a saída do gerador atual (A-P2.33, A-P2.34, A-P1.6).

Não gera nada nem importa o CadQuery: lê os relatorio.json e compara com os
arquivos de hoje. Falha se:
  - o bloco "origem" de algum relatório não tem os hashes atuais de
    gerar_case.py, detalhes_web.py, glb_web.py, origem.py e layouts/ (e de
    carrier_v2.py, nas variantes --carrier-v2): alguém mudou o gerador e não
    gerou de novo;
  - falta uma variante da lista do --variantes ou sobra uma pasta velha;
  - a linha de comando gravada não é a da variante;
  - uma peça listada em "pecas_impressao" não existe, ou há STL/3MF a mais;
  - uma variante não tem previa.png ou falta uma prévia listada.

    python3 case/conferir_saida.py            # tudo
    python3 case/conferir_saida.py --so-padrao
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI))
import origem  # noqa: E402

SAIDA = AQUI / "saida"


def _ler(arq: pathlib.Path) -> dict | None:
    try:
        return json.loads(arq.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


def conferir_origem(rel: dict, onde: str, args_esperados: list[str]) -> list[str]:
    o = rel.get("origem")
    if not isinstance(o, dict):
        return [f"{onde}: relatorio.json sem o bloco 'origem' (gere de novo)"]
    erros = []
    hashes = origem.hashes_do_gerador(AQUI, carrier="--carrier-v2" in args_esperados)
    velhos = sorted(k for k, v in hashes.items() if o.get("sha256", {}).get(k) != v)
    velhos += sorted(set(o.get("sha256", {})) - set(hashes))
    if velhos:
        erros.append(f"{onde}: gerado com outra versão de {', '.join(velhos)} (gere de novo)")
    if o.get("argumentos") != args_esperados:
        erros.append(f"{onde}: argumentos {o.get('argumentos')} != {args_esperados}")
    return erros


def conferir_pecas(rel: dict, pasta: pathlib.Path, onde: str, exts=(".stl", ".3mf")) -> list[str]:
    pecas = rel.get("pecas_impressao")
    if not isinstance(pecas, list):
        return [f"{onde}: relatorio.json sem 'pecas_impressao'"]
    erros = []
    if pasta == SAIDA:          # padrão: nomes sem extensão, cada um em STL e 3MF
        for n in pecas:
            erros += [f"{onde}: falta {n}{e}" for e in exts if not (pasta / f"{n}{e}").exists()]
    else:
        listados = set(pecas)
        presentes = {a.name for a in pasta.iterdir() if a.suffix in exts}
        erros += [f"{onde}: falta {n}" for n in sorted(listados - presentes)]
        erros += [f"{onde}: {n} não é desta geração" for n in sorted(presentes - listados)]
    return erros


def conferir(so_padrao=False) -> list[str]:
    erros = []
    rel = _ler(SAIDA / "relatorio.json")
    if rel is None:
        return ["saida/relatorio.json ausente ou inválido"]
    erros += conferir_origem(rel, "padrão", [])
    erros += conferir_pecas(rel, SAIDA, "padrão")
    if so_padrao:
        return erros
    esperadas = origem.variantes_esperadas(AQUI / "gerar_case.py")
    pasta_var = SAIDA / "variantes"
    presentes = {d.name for d in pasta_var.iterdir() if d.is_dir()} if pasta_var.is_dir() else set()
    erros += [f"falta a variante {n} (rode --variantes)" for n in sorted(set(esperadas) - presentes)]
    erros += [f"pasta velha variantes/{n} (não está na lista do --variantes)" for n in sorted(presentes - set(esperadas))]
    for nome in sorted(set(esperadas) & presentes):
        pasta = pasta_var / nome
        rel = _ler(pasta / "relatorio.json")
        if rel is None:
            erros.append(f"{nome}: relatorio.json ausente ou inválido")
            continue
        erros += conferir_origem(rel, nome, esperadas[nome])
        erros += conferir_pecas(rel, pasta, nome)
        if not (pasta / "previa.png").exists():
            erros.append(f"{nome}: sem previa.png")
        erros += [f"{nome}: falta {p}" for p in rel.get("previas", []) if not (pasta / p).exists()]
        sobras = {a.name for a in pasta.glob("previa*.png")} - set(rel.get("previas", []))
        erros += [f"{nome}: {p} não é desta geração" for p in sorted(sobras)]
    return erros


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Confere que case/saida é a saída do gerador atual.")
    ap.add_argument("--so-padrao", action="store_true", help="só o case padrão (saida/relatorio.json)")
    a = ap.parse_args(argv)
    erros = conferir(a.so_padrao)
    for e in erros:
        print("ERRO", e)
    if erros:
        print(f"{len(erros)} problema(s): gere de novo (cd case && ../.venv-cad/bin/python gerar_case.py "
              "[--variantes]) e faça o commit da saída.", file=sys.stderr)
        return 1
    print("ok: case/saida bate com o gerador atual")
    return 0


if __name__ == "__main__":
    sys.exit(main())

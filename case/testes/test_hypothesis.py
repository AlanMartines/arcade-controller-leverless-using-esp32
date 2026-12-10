"""Testes por propriedade do gerador do case (R2-P3.13).

O Hypothesis sorteia parâmetros e exige, de cada geração, malha válida
(sólido único e estanque) ou um erro claro (SystemExit com mensagem). Nunca
uma exceção qualquer do OpenCASCADE nem uma malha aberta.

Rodar (a partir da raiz do repositório, com o .venv-cad e os pacotes de
case/testes/requirements.txt):
    .venv-cad/bin/python -m pytest case/testes -q
Os testes lentos (tampo inteiro) só rodam com CASE_TESTES_LENTOS=1.
"""
from __future__ import annotations

import importlib
import json
import os
import pathlib
import sys
import tempfile

import pytest
from hypothesis import HealthCheck, given, settings
from hypothesis import strategies as st

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI.parent))

CONF = dict(deadline=None, derandomize=True, database=None,
            suppress_health_check=[HealthCheck.too_slow, HealthCheck.function_scoped_fixture])


def novo_gerador():
    """Módulo recarregado: o gerador guarda o estado em variáveis globais."""
    import gerar_case
    return importlib.reload(gerar_case)


def estanque(g, peca) -> bool:
    with tempfile.TemporaryDirectory() as d:
        arq = pathlib.Path(d) / "peca.stl"
        g.cq.exporters.export(peca, str(arq), tolerance=0.05, angularTolerance=0.1)
        res, falhas = g.checar_malhas([arq])
    return not falhas and len(peca.solids().vals()) == 1


def gerar_ou_erro_claro(funcao):
    """Executa; aceita SystemExit com mensagem, recusa qualquer outra exceção."""
    try:
        return funcao()
    except SystemExit as e:
        assert str(e).strip(), "SystemExit sem mensagem"
        return None


deslocamento = st.integers(min_value=-8, max_value=8).map(lambda k: k * 0.5)


@settings(max_examples=40, **CONF)
@given(st.dictionaries(st.sampled_from(["LEFT", "DOWN", "RIGHT", "UP", "B1", "B2", "B3", "B4", "R1", "R2",
                                        "L1", "L2", "S1", "S2", "A1", "L3", "R3"]),
                       st.tuples(deslocamento, deslocamento), max_size=6),
       st.sampled_from(["hitbox", "espelhado", "compacto", "mixbox", "polegar_duplo"]))
def test_layout_perturbado_da_falha_clara(desloc, base):
    """Layout com botões deslocados: a conferência em planta devolve uma
    lista de falhas (strings) ou para com mensagem; nunca quebra."""
    g = novo_gerador()
    lay = json.loads((g.LAYOUTS / f"{base}.json").read_text())
    for nome, (dx, dy) in desloc.items():
        x, y, t = lay["botoes"][nome]
        lay["botoes"][nome] = [x + dx, y + dy, t]
    with tempfile.TemporaryDirectory() as d:
        (pathlib.Path(d) / "teste.json").write_text(json.dumps(lay))
        g.LAYOUTS = pathlib.Path(d)
        falhas = gerar_ou_erro_claro(lambda: (g.aplicar_layout("teste"), g.verificar_layout_2d())[1])
    if falhas is not None:
        assert all(isinstance(f, str) and f for f in falhas)


@settings(max_examples=8, **CONF)
@given(st.sampled_from([24, 30]),
       st.floats(min_value=0.1, max_value=0.5).map(lambda v: round(v, 2)),
       st.floats(min_value=0.3, max_value=0.8).map(lambda v: round(v, 2)))
def test_tampao_estanque(t, folga, trava):
    g = novo_gerador()
    g.FOLGA_FURO_BOTAO, g.TAMPAO_TRAVA = folga, trava
    p = gerar_ou_erro_claro(lambda: g.gerar_tampao(t))
    assert p is not None and estanque(g, p)


@settings(max_examples=10, **CONF)
@given(st.floats(min_value=3.0, max_value=4.2).map(lambda v: round(v, 1)),
       st.floats(min_value=4.4, max_value=5.4).map(lambda v: round(v, 1)),
       st.floats(min_value=0.8, max_value=1.4).map(lambda v: round(v, 1)))
def test_pe_estanque(furo, cabeca, fenda):
    g = novo_gerador()
    g.PE_FURO, g.PE_CABECA, g.PE_FENDA = furo, (cabeca, 3.0, 2.4), fenda
    p = gerar_ou_erro_claro(lambda: g.gerar_pe(montado=False))
    assert p is not None and estanque(g, p)


@settings(max_examples=3, **CONF)
@given(st.tuples(*[st.floats(min_value=3.8, max_value=4.4).map(lambda v: round(v, 2))] * 3),
       st.tuples(*[st.floats(min_value=0.1, max_value=0.3).map(lambda v: round(v, 2))] * 3))
def test_teste_fixacao_estanque(insertos, folgas_cauda):
    g = novo_gerador()
    g.TESTE_INSERTO, g.TESTE_DOVETAIL_FOLGA = insertos, folgas_cauda
    res = gerar_ou_erro_claro(g.gerar_teste_fixacao)
    assert res is not None
    placa, macho = res
    assert estanque(g, placa) and estanque(g, macho)


@pytest.mark.skipif(os.environ.get("CASE_TESTES_LENTOS") != "1", reason="lento: CASE_TESTES_LENTOS=1")
@settings(max_examples=3, **CONF)
@given(st.floats(min_value=0.2, max_value=0.5).map(lambda v: round(v, 2)),
       st.sampled_from([5.0, 6.0, 7.0]),
       st.booleans())
def test_tampo_inteiro_estanque(folga_furo, nervura_alt, parafusos_baixo):
    g = novo_gerador()
    g.FOLGA_FURO_BOTAO, g.NERVURA_ALT = folga_furo, nervura_alt
    if parafusos_baixo:
        g.aplicar_parafusos_baixo()
    p = gerar_ou_erro_claro(g.gerar_tampo)
    assert p is not None and estanque(g, p)


def test_fatiar_le_gcode_e_compara():
    """O leitor do G-code do PrusaSlicer e a comparação com a referência."""
    import fatiar
    g = ("; filament used [mm] = 1000.0\n; filament used [g] = 123.45\n"
         "; estimated printing time (normal mode) = 1d 2h 3m 4s\n")
    v = fatiar.ler_gcode(g)
    assert v == {"tempo_s": 93784, "filamento_g": 123.45}
    assert fatiar.comparar({"a": v}, {"a": v}) == []
    assert fatiar.comparar({"a": {"tempo_s": 120, "filamento_g": 10}}, {"a": {"tempo_s": 100, "filamento_g": 10}})
    with pytest.raises(ValueError):
        fatiar.ler_gcode("; nada\n")

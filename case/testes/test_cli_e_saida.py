"""Testes rápidos do gerador do case, sem gerar geometria (segundos).

- linha de comando (A-P2.30): flag desconhecida, repetida ou fora da faixa
  para com erro, antes de qualquer CAD;
- recusas de combinação (A-P2.31, A-P3.59): cada par de flags ou é aceito ou
  recusado com mensagem, e tudo o que o --variantes gera é aceito;
- emenda das metades longe da chave de trava e dos jacks (A-P3.59);
- carrier v2 x case (A-P1.8): as cotas de case/carrier_v2.py batem com o
  hardware/leverless_carrier.kicad_pcb, e uma cota errada é pega;
- saída versionada (A-P2.33, A-P2.34, A-P1.6): case/saida é a do gerador
  atual, toda variante tem prévia e as peças listadas existem;
- tabelas de docs/case-variantes.md batem com os relatórios (A-P2.35);
- STEP sem a hora da exportação (A-P2.32).

Rodar: .venv-cad/bin/python -m pytest case/testes -q
"""
from __future__ import annotations

import importlib
import itertools
import pathlib
import sys

import pytest

AQUI = pathlib.Path(__file__).resolve().parent
CASE = AQUI.parent
sys.path.insert(0, str(CASE))


@pytest.fixture()
def g():
    """Gerador recarregado: ele guarda o estado em variáveis globais."""
    import gerar_case
    return importlib.reload(gerar_case)


# ---- linha de comando (A-P2.30) ---------------------------------------------

@pytest.mark.parametrize("args", [
    ["--acrilic"],                       # erro de digitação
    ["--acrilico", "--oled", "--xyz"],
    ["--jacks", "3", "--jacks", "4"],    # repetida
    ["--jacks", "9"], ["--jacks", "0"], ["--jacks", "dois"], ["--jacks"],
    ["--layout", "inexistente"], ["--layout"],
    ["--layout", "mixbox", "--layout", "compacto"],
    ["--so-web", "--oled"], ["--so-web", "--layout", "mixbox"],
    ["--variantes", "--oled"], ["--variantes", "--so-web"],
    ["--so-esquema", "--acrilico"],
    ["-j", "4"], ["--variantes", "-j", "0"],
    ["--carrier-v2", "--apoio-palma"],   # A-P2.31
    ["--alavanca", "--layout", "mixbox"],
])
def test_linha_de_comando_recusa(g, args, capsys):
    with pytest.raises(SystemExit) as e:
        g.ler_opcoes(args)
    assert e.value.code == 2
    assert "error:" in capsys.readouterr().err


@pytest.mark.parametrize("args, flags, layout, jacks", [
    ([], [], "hitbox", 0),
    (["--oled", "--acrilico"], ["--acrilico", "--oled"], "hitbox", 0),
    (["--layout", "mixbox", "--jacks", "3"], [], "mixbox", 3),
    (["--so-web", "--alavanca"], ["--alavanca"], "hitbox", 0),
])
def test_linha_de_comando_aceita(g, args, flags, layout, jacks):
    o = g.ler_opcoes(args)
    assert (o.flags, o.layout, o.jacks) == (flags, layout, jacks)


def test_jobs(g):
    assert g.ler_opcoes(["--variantes", "-j", "3"]).jobs == 3
    assert g.ler_opcoes(["--variantes"]).jobs == g.JOBS_PADRAO >= 1


def test_ajuda_lista_todas_as_flags(g, capsys):
    """--help é a fonte única das flags (A-P3.61): nenhuma fica de fora."""
    with pytest.raises(SystemExit):
        g.ler_opcoes(["--help"])
    ajuda = capsys.readouterr().out
    for f in (*g.FLAGS_VARIANTE, "--layout", "--jacks", "--variantes", "--jobs", "--so-web", "--so-esquema"):
        assert f in ajuda, f
    assert set(g.AJUDA_FLAGS) == set(g.FLAGS_VARIANTE)


def test_readme_do_case_cita_todas_as_flags(g):
    readme = (CASE / "README.md").read_text(encoding="utf-8")
    for f in (*g.FLAGS_VARIANTE, "--layout", "--jacks", "--variantes", "--so-web", "--so-esquema"):
        assert f"`{f}" in readme, f


# ---- recusas de combinação (A-P2.31, A-P3.59) ---------------------------------

def test_pares_de_flags_aceitos_ou_recusados_com_mensagem(g):
    for a, b in itertools.combinations(g.FLAGS_VARIANTE, 2):
        msg = g.recusa_combinacao([a, b])
        assert msg is None or (isinstance(msg, str) and (a in msg or b in msg)), (a, b, msg)


@pytest.mark.parametrize("flags", [
    ["--apoio-palma", "--carrier-v2"], ["--apoio-palma", "--carrier-v2", "--alavanca"],
    ["--apoio-palma", "--duas-metades"], ["--usb-painel", "--carrier-v2"], ["--tapete", "--alavanca"],
    ["--alavanca", "--duas-metades"], ["--alavanca", "--terminal-bandeira"], ["--alavanca", "--protecao-aux"],
    ["--alavanca", "--espacamento-31"], ["--alavanca", "--lados-inclinados"],
])
def test_recusas_conhecidas(g, flags):
    assert g.recusa_combinacao(flags)
    with pytest.raises(SystemExit):
        g.gerar_variante(flags)      # recusa antes de criar pasta ou geometria


def test_tudo_que_o_variantes_gera_e_aceito_e_tem_nome_unico(g):
    import origem
    nomes = {}
    for f in g.lista_variantes():
        o = g.ler_opcoes(list(f))
        nome = g.nome_variante(o.flags, o.layout, o.jacks)
        assert nome not in nomes, (f, nomes.get(nome))
        nomes[nome] = g.argumentos_canonicos(o.flags, o.layout, o.jacks)
    assert nomes == origem.variantes_esperadas(CASE / "gerar_case.py")


def test_emenda_da_base_desvia_da_chave_e_dos_jacks(g):
    """A-P3.59: com a chave posta exatamente onde a emenda cairia, o corte
    muda de lugar e fica a uma parede de distância do berço."""
    xc_livre = g.corte_base()
    g.aplicar_acessorios(chave=True)
    larg = g.CHAVE_CORPO[0] + g.CHAVE_FOLGA + 2 * g.CHAVE_BERCO_PAREDE + 2.0
    g.chave_trava_pos = lambda: (xc_livre + larg / 4, g.z_acessorios())
    x0, x1, _, _ = g.ret_chave()
    xc = g.corte_base()
    a, b = g.faixa_emenda(xc)
    assert b + g.PAREDE <= x0 or a - g.PAREDE >= x1, (xc, x0, x1)


# ---- carrier v2 x case (A-P1.8) ---------------------------------------------

def test_carrier_bate_com_o_kicad_pcb():
    import conferir_carrier_case as cc
    c = cc.conferir(cc.ler_pcb(cc.PCB_PADRAO))
    assert not c.falhas(), c.falhas()
    assert len(c.itens) > 60


def test_conferencia_pega_cota_errada(monkeypatch):
    import carrier_v2 as cv
    import conferir_carrier_case as cc
    pcb = cc.ler_pcb(cc.PCB_PADRAO)
    pinos = dict(cv.EXP_PINOS)
    pinos["SDA"], pinos["SCL"] = pinos["SCL"], pinos["SDA"]     # cruzar SDA e SCL
    monkeypatch.setattr(cv, "EXP_PINOS", pinos)
    monkeypatch.setattr(cv, "NH_CORPO", (3.4, 9.0, 4.9, 22.0))
    falhas = {i["item"] for i in cc.conferir(pcb).falhas()}
    assert {"EXP (J2): SDA", "EXP (J2): SCL", "JLF (J4): corpo"} <= falhas


def test_carrier_modela_os_conectores_opcionais(g):
    """Brook com o plugue, PH de 4 vias, trava e jacks entram na eletrônica
    e na altura da eletrônica (Z_TOPO_ELETRONICA)."""
    g.aplicar_carrier_v2()
    nomes = set(g.partes_opcionais_v2())
    assert {"brook", "brook_plugue", "ph4", "trava_e_plugue", "jacks_da_placa"} <= nomes
    assert g.Z_TOPO_ELETRONICA >= g.Z_PCB + g.ADAPT_T + g.BROOK_ALTURA_PLUGUE - 1e-9
    info = g.info_conectores_v2()["jacks_j30_j32"]
    assert info["acessivel_com_o_case_fechado"] == g.jacks_placa_na_frente()
    if g.jacks_placa_na_frente():
        assert g.verificar_abertura_jacks_placa() == []


# ---- saída versionada (A-P2.33, A-P2.34, A-P1.6) --------------------------------

def test_saida_versionada_e_a_do_gerador_atual():
    import conferir_saida
    erros = conferir_saida.conferir()
    assert not erros, "\n".join(erros[:20])


def test_padrao_lista_as_pecas_de_impressao():
    import json
    rel = json.loads((CASE / "saida" / "relatorio.json").read_text(encoding="utf-8"))
    assert {"tampo", "base", "teste_encaixe", "teste_fixacao", "teste_fixacao_macho", "tampao_24", "tampao_30",
            "pes_tpu", "guia_luz"} <= set(rel["pecas_impressao"])
    assert "montagem_visualizacao" not in rel["pecas_impressao"]


def test_tabelas_dos_docs_batem_com_os_relatorios():
    import tabelas_docs
    assert tabelas_docs.main(["--conferir"]) == 0


# ---- STEP determinístico (A-P2.32) ----------------------------------------------

def test_step_sem_hora_da_exportacao(g, tmp_path, monkeypatch):
    arq = tmp_path / "x.step"
    arq.write_text("HEADER;\nFILE_NAME('Open CASCADE Shape Model','2026-12-09T22:06:54',('Author'),(\n",
                   encoding="latin-1")
    monkeypatch.delenv("SOURCE_DATE_EPOCH", raising=False)
    g.fixar_data_step(arq)
    assert "'1980-01-01T00:00:00'" in arq.read_text(encoding="latin-1")
    monkeypatch.setenv("SOURCE_DATE_EPOCH", "1700000000")
    g.fixar_data_step(arq)
    assert "'2023-11-14T22:13:20'" in arq.read_text(encoding="latin-1")


def test_steps_versionados_com_a_mesma_data():
    """Todos os STEP de case/saida com a mesma data fixa (não a hora de cada exportação)."""
    import re
    datas = {re.search(r"FILE_NAME\('[^']*','([^']+)'", arq.read_text(encoding="latin-1")[:600])[1]
             for arq in (CASE / "saida").glob("*.step")}
    assert len(datas) == 1, datas

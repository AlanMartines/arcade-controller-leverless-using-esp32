#!/usr/bin/env python3
"""Gerador paramétrico do case do leverless (CadQuery).

Peças do case padrão (pasta saida/; a lista sai em "pecas_impressao" no
relatorio.json):
  - tampo        : placa com os 17 furos de botão (encaixe japonês 30/24 mm),
                   rebaixo das travas, grade de nervuras e aba de encaixe na base.
  - base         : caixa com ressaltos para insertos M3, suportes da placa de
                   expansão, abertura das portas USB-C da DevKit, moldura para
                   lastro e rebaixos dos pés.
  - guia_luz     : bastão de PETG natural que leva a luz do LED de status da
                   DevKit até um furo no tampo.
  - pes_tpu      : 4 pés de TPU 95A (peça separada, só STL e 3MF).
  - teste_encaixe: peça pequena para calibrar furo e rebaixo antes do tampo.
  - teste_fixacao (+ teste_fixacao_macho): insertos, furos-guia, ímãs, pé e
                   caudas de andorinha, para calibrar antes da base.
  - tampao_24, tampao_30: tampam furos de botão sem uso.
  - gabarito_arte: SVG 1:1 da arte do tampo (sangria e zona segura de 3 mm).
  - montagem     : só visualização (botões e eletrônica simplificados), GLB
                   do visualizador e docs/esquema_ligacao.svg.

Flags: a lista completa, com o que cada uma faz, sai de `gerar_case.py --help`
(montar_parser; o README do case tem a mesma tabela). As variantes saem em
saida/variantes/<nome>/ e podem ser combinadas; combinações sem sentido param
antes de gerar (recusa_combinacao). --variantes gera todas, em paralelo (-j N).
Massa estimada, centro de gravidade e a origem da geração (hashes do gerador)
saem no relatorio.json de cada geração; case/conferir_saida.py confere que a
saída versionada é a deste gerador.

Corrija sempre ESTE arquivo (e carrier_v2.py, layouts/), nunca os exportados.
Uso:  ../.venv-cad/bin/python gerar_case.py [flags]   (de dentro de case/)
"""

from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import itertools
import json
import math
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time

import cadquery as cq

import origem

AQUI = pathlib.Path(__file__).resolve().parent
SAIDA = AQUI / "saida"

# =============================================================================
# 1. Medidas de componentes — cada uma com a fonte (ver docs/pesquisa-case.md)
# =============================================================================

# Botões japoneses de encaixe (snap-in). Medidas em mm; "profundidade" é da
# face de cima do tampo até a ponta dos terminais. Fontes (docs/pesquisa-case.md,
# Parte 3): catálogo Sanwa (OFICIAL), desenhos Seimitsu (OFICIAL), desenho
# Qanba (OFICIAL). O case é dimensionado pelo maior valor de cada medida entre
# os modelos, para aceitar qualquer um deles sem retrabalho.
MODELOS_BOTAO = {
    30: {
        "Sanwa OBSF-30":     dict(aba=33.2, embolo=25.0, acima=6.5, corpo=29.5, profundidade=31.7),
        "Sanwa OBSC-30":     dict(aba=33.6, profundidade=31.6),
        "Seimitsu PS-14-G":  dict(aba=34.5, embolo=26.2, acima=5.2, corpo=29.8, profundidade=33.2),
        "Seimitsu PS-14-K":  dict(aba=33.0, profundidade=34.0),
        "Qanba Gravity KT":  dict(aba=33.6, profundidade=28.25),
    },
    24: {
        "Sanwa OBSF-24":     dict(aba=27.2, embolo=19.5, acima=5.8, corpo=23.5, profundidade=32.0),
        "Sanwa OBSC-24":     dict(aba=27.5),
        "Seimitsu PS-14-D":  dict(aba=26.7, embolo=20.0, acima=4.5, corpo=23.6, profundidade=32.5),
        "Qanba Gravity KT":  dict(aba=27.2, profundidade=26.46),
    },
}
# Furo nominal: 30 e 24 mm ± 0.1 (Sanwa e Seimitsu, OFICIAL).
FURO_NOMINAL = {30: 30.0, 24: 24.0}


def envelope(tamanho: int) -> dict:
    """Maior valor de cada medida entre os modelos do tamanho."""
    env = {"furo": FURO_NOMINAL[tamanho]}
    for medidas in MODELOS_BOTAO[tamanho].values():
        for k, v in medidas.items():
            env[k] = max(env.get(k, 0.0), v)
    return env


BOTAO = {t: envelope(t) for t in MODELOS_BOTAO}
# Faixa de chapa que a trava aceita: Seimitsu 1.2–3.0, Sanwa até 3.9 (OFICIAL).
# Comunidade (FDM) usa 2.0–3.0. Valor comum às duas marcas: 2.5 mm.
ESPESSURA_TRAVA = 2.5
ESPESSURA_TRAVA_COM_ACRILICO = 3.0      # arcade stick com acrílico: aba sobre o acrílico, trava pega tampo + acrílico
ESPESSURA_TRAVA_FAIXA = (2.0, 3.0)      # faixa comum Sanwa/Seimitsu (verificada)

# Placa de expansão de bornes "MRD076A — ESP32-S3 Terminal Adapter" (comprada
# pronta, sem solda: é a do case padrão). Sem desenho do fabricante: contorno
# e altura vêm das cotas do anúncio (SECUNDÁRIO); furos, barramentos e bornes
# foram medidos na foto do anúncio (ESTIMATIVA). Coordenadas locais: x ao
# longo do lado de 84.5 a partir da borda dos bornes "GND/5V" (lado das
# portas USB-C), y ao longo do lado de 73.7.
ADAPT_W, ADAPT_H, ADAPT_T = 84.5, 73.7, 1.6
ADAPT_ALTURA = 12.1                     # com os bornes (anúncio)
ADAPT_FURO = 1.9                        # do centro do furo às bordas (foto: 1.7–2.0 ± 0.3)
ADAPT_FUROS = [(ADAPT_FURO, ADAPT_FURO), (ADAPT_W - ADAPT_FURO, ADAPT_FURO),
               (ADAPT_FURO, ADAPT_H - ADAPT_FURO), (ADAPT_W - ADAPT_FURO, ADAPT_H - ADAPT_FURO)]
# Bornes de passo 3.5 (22 por lado; foto: 3.57 ± 0.08), corpo de ~6.5 mm de
# largura recuado ~7 mm da borda; altura 12 mm como o Phoenix MKDS 1/3-3,5
# (datasheet, SECUNDÁRIO), coerente com os 12.1 do anúncio.
ADAPT_BORNES_X = (3.1, 82.6)
ADAPT_BORNES_Y = [(7.0, 13.8), (ADAPT_H - 13.8, ADAPT_H - 7.0)]
FOLGA_FIOS_BORNES = 15.0                # fios saindo dos bornes para fora da placa
FURO_GUIA_M2 = 1.7                      # M2 auto-atarraxante em PETG, furo vertical (SECUNDÁRIO: fórum Bambu)

# DevKit ESP32-S3 (clone N8R2 do anúncio; pinout da DevKitC-1): placa 57.15 x
# 27.94, 63.39 com a antena, fileiras a 25.4 (desenho do anúncio, SECUNDÁRIO).
# Centrada na placa de expansão (ESTIMATIVA), portas USB-C para x local = 0.
DEVKIT_W, DEVKIT_L, DEVKIT_T = 27.94, 57.15, 1.6
DEVKIT_COMPR_ANTENA = 63.39
DEVKIT_X0_LOCAL = (ADAPT_W - DEVKIT_L) / 2          # borda USB da DevKit
DEVKIT_Y0_LOCAL = (ADAPT_H - DEVKIT_W) / 2
# Centro das portas a partir de uma borda lateral da DevKit: 8.0 e 19.9 ± 0.2
# (medido no desenho do anúncio, simétricas); faces ~0.87 mm além da borda.
USB_Y_DEVKIT = (8.0, 19.94)
USB_ALEM_BORDA = 0.87
# ESTIMATIVA / LACUNA: altura do barramento fêmea e da porta USB-C.
ALTURA_BARRAMENTO = 8.5
ALTURA_CENTRO_USB = 1.6                 # centro da porta acima da DevKit
ALTURA_COMPONENTES_DEVKIT = 3.5         # módulo, botões BOOT/RST (ESTIMATIVA)
CARRIER_V2 = False                      # --carrier-v2 troca a placa (aplicar_carrier_v2)
ADAPT_SV = +1                           # sentido de v no case: +1 = y (placa pronta), -1 = -y (carrier v2)

# OPCIONAL (--carrier-v2): placa de expansão própria, "carrier" v2 (hardware/,
# KiCad por código). As cotas ficam em carrier_v2.py (sem CadQuery), que o
# conferir_carrier_case.py compara com o hardware/leverless_carrier.kicad_pcb.
# Coordenadas locais (u, v) da placa vista de cima: origem no canto de cima à
# esquerda, u para a direita (0..120), v para baixo (0..88), USB-C na borda de
# baixo (v = 88). No case, a borda do USB-C fica junto da parede da FRENTE
# (u = x, v cresce para a frente): a placa não cabe debaixo dos botões sem que
# os conectores deles batam nela.
from carrier_v2 import (  # noqa: E402
    ALTURA_CENTRO_USB_C, BARRAS_U, BARRAS_V, BORNE_ALTURA, BORNE_CORPO_U, BORNES, BORNES_DIR, BORNES_ESQ,
    BROOK_ALTURA, BROOK_ALTURA_PLUGUE, BROOK_CORPO, CARRIER_FUROS, CARRIER_H, CARRIER_W, DEVKIT_U, DEVKIT_V,
    DEVKIT_V_ANTENA, DEVKITC1_ALEM_BORDA, EXP_ALTURA, EXP_PINOS, EXP_U, EXP_V, JACK_PLACA_ALTURA,
    JACK_PLACA_MEIA_LARG, JACK_PLACA_V, JACKS_PLACA, NH_ALTURA, NH_ALTURA_PLUGUE, NH_CORPO, NH_PASSO, NH_PINO1,
    JACK_PLACA_CAPA, JACK_PLACA_EIXO, PASSO_BORNE, PH4_ALTURA, PH4_CORPO, PH4_PLUGUE_ALEM, TRAVA_ALTURA, TRAVA_ALTURA_PLUGUE, TRAVA_CORPO, USB_C_ALEM_BORDA,
    USB_CORPO, USB_DEVKIT_ALEM, USB_DEVKIT_U, USB_U, altura_max_conectores, boca_jacks_placa_v, corpo_brook_plugue,
    jacks_placa_na_frente)
# FOLGA_FIOS_BORNES (15 mm) vale também aqui: fio e chave de fenda nas laterais (u = 0 e u = 120)
FURO_GUIA_M3 = 2.5                      # M3 auto-atarraxante para plástico em PETG (ESTIMATIVA: 2,5 é o usual)
# Com a carrier o case fica 49 mm mais fundo (a placa não cabe sob os botões e
# vai para a faixa da frente) e o lastro vai para a frente, à direita dela.
CARRIER_PROFUNDIDADE_EXTRA = 49.0
LASTRO_CAVIDADE_CARRIER = (120.0, 195.0, -160.0, -90.0)

# Inserto M3 de latão (SECUNDÁRIO): furo-guia 4.0, comprimento 5.7.
INSERTO_FURO, INSERTO_COMPR = 4.0, 5.7
PARAFUSO_FOLGA = 3.0 + 0.2              # padrão do projeto: nominal + 0.2
CABECA_PARAFUSO = 6.2                   # cabeça M3 abaulada (~5.7) + folga
REBAIXO_CABECA = 2.0                    # profundidade do rebaixo da cabeça no tampo

# Parafusos por baixo (--parafusos-por-baixo, R2-P1.15): a face de cima do
# tampo fica lisa, como no Hit Box comercial. Cada fixação vira um pilar do
# tampo (impresso junto, face de cima na mesa) que desce até um ressalto baixo
# da base; o inserto fica na ponta do pilar e o parafuso entra por baixo, num
# rebaixo do fundo. Escolhas de projeto, exceto a cabeça ISO 7380 (1,65 mm).
PILAR_D = 8.0                           # pilar do tampo (o inserto deixa 2 mm de parede, como no ressalto)
PILAR_FOLGA_PAREDE = 0.5                # do pilar à face interna da parede
PILAR_FOLGA_JUNTA = 0.4                 # entre a ponta do pilar e o ressalto: o tampo assenta na parede
RESSALTO_BAIXO_D = 10.0                 # ressalto da base sob o pilar (encosta na parede)
REBAIXO_CABECA_BAIXO = (6.5, 2.0)       # rebaixo da cabeça no fundo: Ø (cabeça ~5,7 + folga) x profundidade
PARAFUSO_BAIXO_COMPR = 12.0             # M3 x 12 cabeça abaulada (ISO 7380)
PARAFUSO_BAIXO_ENGATE = 5.0             # quanto do parafuso fica no inserto (alvo)
PARAFUSO_ENGATE_MIN = 4.0
PARAFUSOS_M3_COMUNS = (6, 8, 10, 12, 16, 20, 25, 30)    # comprimentos de prateleira (ISO 7380)
PARAFUSOS_BAIXO = False


def z_junta_pilar() -> float:
    """Topo do ressalto baixo da base: o parafuso de PARAFUSO_BAIXO_COMPR,
    assentado no rebaixo do fundo, entra PARAFUSO_BAIXO_ENGATE no inserto."""
    return -FUNDO + REBAIXO_CABECA_BAIXO[1] + PARAFUSO_BAIXO_COMPR - PARAFUSO_BAIXO_ENGATE - PILAR_FOLGA_JUNTA


def raio_ressalto_base() -> float:
    """Raio do ressalto da base (o alto, do padrão, ou o baixo, sob o pilar)."""
    return (RESSALTO_BAIXO_D if PARAFUSOS_BAIXO else RESSALTO_DIAM) / 2

# =============================================================================
# 2. Layout dos botões (mm, y para cima, origem no centro do LEFT)
# Formato Hitbox: 3 direções em linha (RIGHT mais baixo), mão direita em
# 2 fileiras escalonadas, UP para o polegar. Passos de ~29 mm entre botões de
# 24 mm, como nos projetos de referência (F500 e Flatbox, ver a pesquisa).
# =============================================================================
# As posições ficam em layouts/<nome>.json (escolha com --layout <nome>):
# hitbox (padrão; inclui o Vewlix e os auxiliares do arcade stick),
# espelhado (canhoto) e compacto. "botoes": nome -> [x, y, tamanho].
LAYOUTS = AQUI / "layouts"


def ler_layout(nome: str) -> dict:
    arq = LAYOUTS / f"{nome}.json"
    if not arq.exists():
        disp = sorted(a.stem for a in LAYOUTS.glob("*.json"))
        raise SystemExit(f"layout {nome!r} não existe (há: {', '.join(disp)})")
    return json.loads(arq.read_text())


LAYOUT_PADRAO = ler_layout("hitbox")
LAYOUT_NOME = "hitbox"
BOTOES = {n: (float(x), float(y), int(t)) for n, (x, y, t) in LAYOUT_PADRAO["botoes"].items()}

# =============================================================================
# 3. Parâmetros do case
# =============================================================================
MESA = (256.0, 256.0)          # Bambu A1/P1S/X1 (OFICIAL). Ajuste à sua impressora.
MARGEM_MESA = 3.0

PAREDE = 2.0                   # padrão do projeto
FUNDO = 2.4
RAIO_CANTO = 6.0
CHANFRO_TAMPO = 2.0            # borda de cima do tampo (45°, imprime sem suporte)
CHANFRO_BASE = 1.2             # borda de baixo da base
# --bisel-frente (R2-P2.30): os pulsos apoiam na borda da frente. Bisel de
# 6 mm (horizontal) x 2,8 mm (vertical), ~25°, na frente do tampo, sumindo
# nos primeiros BISEL_LATERAL mm das laterais, e quinas da frente com raio
# maior. O 45° de 6–10 mm do relatório não cabe num tampo de 4 mm sem
# engrossar a parede da frente: sobra 1,2 mm de borda sobre a parede.
CHANFRO_FRENTE = (6.0, 2.8)
BISEL_LATERAL = 40.0
RAIO_FRENTE = 12.0
BISEL_ATIVO = False
BISEL_DIST_BOTAO_MIN = 5.0     # do fim do bisel à aba de qualquer botão


def raios_canto() -> tuple[float, float]:
    """(raio das quinas da frente, raio das de trás) do contorno externo."""
    return (RAIO_FRENTE if BISEL_ATIVO else RAIO_CANTO), RAIO_CANTO
TAMPO = 4.0
# Espaço abaixo da ponta dos terminais para o conector e a curva do fio.
# Receptáculo para aba 2.8 x 0.5 (ex.: TE 170048-2, 17.3 mm): ~20 mm com
# terminal nu e curva apertada; use 25 se for terminal isolado reto.
FOLGA_TERMINAIS = 20.0
ALTURA_INTERNA = max(b["profundidade"] for b in BOTAO.values()) - TAMPO + FOLGA_TERMINAIS

# Terminal fêmea tipo bandeira (90°, variante --terminal-bandeira): o fio sai
# de lado, na altura da aba, e não precisa de espaço para curvar embaixo dela.
# Os botões Sanwa OBSF e Seimitsu PS-14 têm aba de 2,8 x 0,5 mm (.110";
# revendedores, SECUNDÁRIO): use bandeira para 2,8 mm, como o TE 141352-1
# (FASTON 110, sem isolamento, 22–18 AWG, 10,5 mm de comprimento; OFICIAL,
# te.com, mas "não disponível"). Para aba de 4,8 mm (.187"), o TE 1742087-1
# (FASTON 187, sem isolamento, 22–18 AWG, 11,3 mm; OFICIAL, também sem
# estoque na TE) ou bandeira genérica de 4,8 mm. O envelope abaixo usa o maior
# dos dois; altura da caixa de contato e quanto passa da ponta da aba não são
# publicados nas páginas da TE (ESTIMATIVA, medir no terminal comprado).
FOLGA_TERMINAIS_BANDEIRA = 12.0         # faixa pedida: 10–12 mm
TERMINAL_BANDEIRA = dict(
    comprimento=11.3,                   # da aba até a ponta do fio crimpado (TE 1742087-1; o 141352-1 tem 10,5)
    largura=6.5,                        # caixa de contato para aba de 4,8 mm (ESTIMATIVA)
    alem_da_ponta=2.0,                  # quanto a caixa passa da ponta da aba (ESTIMATIVA)
    altura_caixa=8.0,                   # caixa ao longo da aba (ESTIMATIVA; a aba tem ~6–8 mm)
    isolamento=2.8,                     # maior isolamento aceito (TE 1742087-1: 1,52–2,8 mm)
    raio_aba=7.0,                       # do centro do botão à aba mais afastada (ESTIMATIVA, microswitch)
)
FIOS_CAMADAS_SOB_TERMINAIS = 2          # fios de outros botões cruzando por baixo (escolha de projeto)
FURO_GUIA_PROF = 8.0                    # carrier v2: parafuso M3 x 8 auto-atarraxante (passa a placa de 1,6 mm)
# Placa pronta com o terminal bandeira: desce para suportes de 3 mm (com 12 mm
# de folga, o corpo do RIGHT passaria sobre a faixa dos bornes com os de 7 mm).
SUPORTE_PCB_ALT_BANDEIRA = 3.0
FURO_GUIA_M2_PROF = 6.0                 # parafuso M2 x 6 (passa a placa de 1,6 mm)
BANDEIRA_ATIVA = False
FOLGA_FURO_BOTAO = 0.3         # no diâmetro; calibrar com a peça de teste
REBAIXO_DIAM = {30: 37.0, 24: 30.0}  # ESTIMATIVA: livra as travas abertas (aba máx. + ~2.5)
FOLGA_ENCAIXE = 0.3            # entre a aba do tampo e a parede (0.3–0.5)
ABA_TAMPO_LARG, ABA_TAMPO_ALT = 2.0, 3.0
RESSALTO_DIAM = 8.0
SUPORTE_PCB_DIAM, SUPORTE_PCB_ALT = 7.0, 7.0
FOLGA_USB = 0.3                # face da porta USB até a face interna da parede
FOLGA_USB_C = 1.2              # carrier v2: face do USB-C até a face interna da parede; com 1,2 a
                               # DevKitC-1 (passa 1 mm da borda, portas ~0,87 além) não toca a parede
ABERTURA_USB = (13.0, 9.0)     # largura por porta x altura (passa o plugue)
FOLGA_COMPONENTES = 1.0

# --- Melhorias P3 (docs/pesquisa-melhorias.md). Valores marcados "escolha de
# projeto" não têm fonte: são parâmetros para ajustar, não medidas. ---

# Nervuras sob o tampo: grade de linhas retas, cortadas onde passam perto de
# um botão. O espaçamento entre linhas é escolhido dentro da faixa abaixo para
# deixar as nervuras o mais compridas possível (busca determinística).
NERVURA_ESP, NERVURA_ALT = 2.0, 6.0     # escolha de projeto (P3: 2 mm, ~6 mm)
NERVURA_PASSO = (50.0, 60.0)            # faixa de espaçamento (escolha de projeto, P3)
NERVURA_FOLGA_BOTAO = 0.5               # da nervura ao envelope do botão (folga 0.3–0.5)
NERVURA_COMPR_MIN = 10.0                # trechos menores são descartados (escolha de projeto)

# Lastro: moldura sobre o fundo (o fundo não é rebaixado nem furado), numa
# área livre sem botão em cima. Cavidade em coordenadas do case (x0, x1, y0, y1).
# R2-P3.21: até 3 molduras (a principal, à direita e na frente, e mais duas
# candidatas nas áreas livres do fundo), cada uma recortada para não ficar
# embaixo de botão, da placa, dos pés nem perto da antena; as que ficam com
# menos de LASTRO_LADO_MIN de lado são descartadas.
LASTRO_CAVIDADE = (100.0, 190.0, -115.0, -45.0)   # escolha de projeto (a principal)
LASTRO_CAVIDADES_EXTRA = [(-33.5, 24.0, 14.0, 70.0),     # canto de trás à esquerda (escolha de projeto)
                          (48.0, 100.0, -122.0, -82.0)]   # frente, sob o UP (escolha de projeto)
LASTRO_LADO_MIN = 30.0
LASTRO_ESP_MAX = 5.0                    # chapa de aço de 4–5 mm (R2-P3.21; era 3)
LASTRO_FOLGA = 0.5                      # por lado e acima da chapa

# Antena do módulo da DevKit × metal do case (R2-P3.22). A Espressif pede a
# antena longe de metal; o limite é escolha de projeto (configurável): o
# lastro (chapa de aço) a ANTENA_DIST_LASTRO ou mais; insertos, ímãs, jacks e
# a chave de trava (peças pequenas) a ANTENA_DIST_PEQUENOS ou mais (em planta).
ANTENA_DIST_LASTRO = 15.0
ANTENA_DIST_PEQUENOS = 10.0
ANTENA_PONTA = 6.24                     # trecho da antena além da placa da DevKit (63,39 − 57,15)

# Pés de TPU 95A (R2-P1.16): sapata + haste em cogumelo que passa por um furo
# do fundo e trava por dentro, num ressalto baixo (o pino antigo tinha só 0,7 mm
# úteis e soltava). A cabeça tem uma fenda para encolher ao entrar.
PE_FOLGA = 0.3                          # no diâmetro do furo
PE_SAPATA_DIAM, PE_SAPATA_ALT = 16.0, 3.6   # escolha de projeto; 0,6 fica no rebaixo, 3,0 abaixo do fundo
PE_REBAIXO = (16.6, 0.6)                # rebaixo raso da sapata (centra o pé; aceita pé adesivo de 10–16 mm)
PE_FURO = 3.6                           # furo no fundo (escolha de projeto; calibre no teste_fixacao)
PE_RESSALTO = (8.0, 1.6)                # ressalto por dentro, em volta do furo: Ø x altura
PE_CABECA = (4.8, 3.0, 2.4)             # cogumelo: Ø da base, Ø da ponta, altura
PE_FENDA = 1.2                          # fenda na cabeça (encolhe ao passar)
PE_RECUO = 14.0                         # do centro do pé às faces externas (cantos)
# Atrito (para o relatório): o Bumpon SJ5744 (PU, 3M) tem coeficiente cinético
# de 1,1 pelo fabricante; o 0,70–0,80 citado para o TPU 95A não tem método de
# teste publicado (não verificado).
ATRITO_REFERENCIA = {"PU adesivo (3M Bumpon SJ5744, fabricante)": 1.1}
# --tapete: tapete de TPU 85A de 1,2 mm com o contorno do fundo, preso pelos
# mesmos furos dos pés (mais área de contato para jogar no colo).
TAPETE_ESP = 1.2
TAPETE_RECUO = 0.5                      # além do chanfro do fundo
TAPETE_ATIVO = False


def pe_visivel() -> float:
    """Altura do pé (ou do tapete) abaixo do fundo."""
    return TAPETE_ESP if TAPETE_ATIVO else PE_SAPATA_ALT - PE_REBAIXO[1]

# Tampo de acrílico (variante): chapa de 2 mm por cima do tampo impresso, com
# furos que passam a aba dos botões (troca a arte sem tirar os botões), presa
# por 8 ímãs de 10 x 3 mm em alojamentos no tampo impresso.
ACRILICO_ESP = 2.0
FOLGA_ACRILICO = 0.2                    # no diâmetro dos furos e dos alojamentos
IMA_DIAM, IMA_ALT, IMA_QTD = 10.0, 3.0, 8
IMA_CONTRAPARTE_ESP = 1.0               # disco de aço colado sob o acrílico (escolha de projeto)
ACRILICO_PONTE_MIN = 0.8                # menor ponte de acrílico aceita entre furos (escolha de projeto)

# Conector USB-C de painel (variante): extensão com 2 parafusos M3 a 18 mm
# (SparkFun, SECUNDÁRIO). Abertura entre os parafusos, com parede de 2 mm
# até cada furo; altura igual à da abertura atual. Conferir no conector comprado.
PAINEL_USB_PARAFUSOS = 18.0
PAINEL_USB_Y = 15.0                     # posição na parede esquerda (escolha de projeto)
ABRACADEIRA_LARG, ABRACADEIRA_ESP = 4.0, 1.5    # túnel p/ abraçadeira (escolha de projeto)
ALIVIO_DIST = 14.0                      # parede interna -> centro do alívio (escolha de projeto)
ALIVIO_COMPR = 10.0                     # comprimento do túnel (escolha de projeto)

# Case em duas metades (variante), com encaixe cauda de andorinha.
DOVETAIL_PESCOCO, DOVETAIL_CABECA, DOVETAIL_COMPR = 8.0, 12.0, 6.0  # escolha de projeto
DOVETAIL_QTD = 3
FOLGA_DOVETAIL = 0.2                    # por lado (comunidade: 0.15–0.25 por lado)

# Espaçamento alternativo (variante): 30–31 mm entre centros.
PASSO_PADRAO = 29.0                     # LEFT–DOWN no layout padrão
PASSO_VARIANTE = 31.0

# Lados inclinados (variante): cada grupo de mão gira em torno do próprio
# centro, em sentidos opostos, para acompanhar o ângulo dos antebraços (como
# no Bishop Maestro). A esquerda gira no sentido horário e a direita no
# anti-horário. A faixa de 10–15° é estimativa da pesquisa (NÃO VERIFICADA);
# 12° é escolha de projeto. Depois do giro, cada grupo é deslocado o mínimo
# necessário para a folga entre abas não ficar menor que a do layout padrão e
# para livrar os suportes da placa (busca determinística em passos de 0,5 mm).
ANGULO_LADOS = 12.0
ANGULO_LADOS_FAIXA = (0.0, 15.0)
GRUPO_MAO_ESQ = ("LEFT", "DOWN", "RIGHT")
GRUPO_MAO_DIR = ("B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2")
DESLOC_LADOS_MAX, DESLOC_LADOS_PASSO = 8.0, 0.5
INCLINACAO = {}                         # preenchido por aplicar_inclinacao()

# Arcade stick (variante --alavanca): alavanca Sanwa JLF-TP-8YT à esquerda e
# 8 botões de 30 mm no layout Vewlix. As 4 direções vêm da alavanca (chicote
# de 5 fios nos mesmos bornes IO4–IO7); os botões de direção saem do tampo.
# Não há desenho oficial da Sanwa: os números da JLF vêm de revendedores e da
# comunidade (docs/case-variantes.md). Imprima o gabarito_alavanca antes.
ALAVANCA = tuple(LAYOUT_PADRAO["alavanca"]["centro"])   # centro da haste (escolha de projeto: cabe no contorno)
# Vewlix de 8 botões, relativo ao centro da alavanca (DXF aberto derivado do
# slagcoin, JasensCustoms/FightStickLayoutProject): passo de 36 mm, fileiras a
# 39 mm, 59 mm da alavanca ao 1º botão. Mesma ordem do leverless: fileira de
# cima B3 B4 R1 L1, de baixo B1 B2 R2 L2.
VEWLIX = {n: tuple(v) for n, v in LAYOUT_PADRAO["alavanca"]["vewlix"].items()}
# Select, Start, Home, L3 e R3 (24 mm) numa fileira atrás dos botões, longe
# da alavanca (escolha de projeto; não há padrão publicado).
AUX_ALAVANCA = {n: tuple(v) for n, v in LAYOUT_PADRAO["alavanca"]["auxiliares"].items()}
# Placa da JLF girada 90°: lado comprido (95) de frente para trás. Deitada,
# o canto dela cairia no furo do B1 do Vewlix. Use o giro das direções do
# firmware para acertar as direções.
JLF_PLACA = (54.0, 95.0, 1.6)           # x, y, espessura (desenho da placa: 54 x 95; chapa de 1,5–1,6)
# Rasgos dos cantos (7,8 x 5,2 mm), centrados na haste: 82,5 mm entre centros
# no lado comprido e 40 no curto (cotas do desenho da placa: 6,5 + 20 + 10 + 10).
JLF_FUROS = [(sx * 20.0, sy * 41.25) for sx in (-1, 1) for sy in (-1, 1)]
JLF_PARAFUSO = 4.0 + 0.2                # M4 (consenso de revendedores) + folga
JLF_ESCAREADO = 8.6                     # cabeça escareada M4 (ISO 10642: 8.96 máx.) com a folga
JLF_FURO_HASTE = 24.0                   # furo do tampo para a haste (slagcoin)
# Corpo abaixo da placa, pelos desenhos do vendedor: 65 mm no sentido do lado
# comprido da placa, 62 no do curto, e 34 mm da placa até a ponta do eixo
# (com 1,6 de sobra, porque a cota parte da face de cima). Girado como a placa.
JLF_CORPO = (62.0, 65.0, 34.0)
# Arruela de poeira: fica entre a placa e o painel e corre com a haste
# (vendidas com 31 mm, com capa no eixo, e 38 mm, sem capa; 1/16" de
# espessura). Como o tampo encosta na placa, ganha um rebaixo por baixo:
# 38 + 2 x 6 mm de curso (ESTIMATIVA do curso), 2 mm de fundo.
JLF_ARRUELA_REBAIXO = (50.0, 2.0)       # diâmetro, profundidade
JLF_PAINEL_MAX = 5.0                    # tampo acima da placa com a haste comum (manual; fontes divergem)
JLF_FOLGA = 0.5                         # em volta da placa e do corpo
JLF_BOLA, JLF_ALTURA_BOLA = 35.0, 69.0  # bola de 35 mm, topo a 69 mm da placa (34 de haste + 35)
Y0_ALAVANCA = LAYOUT_PADRAO["alavanca"]["y0"]                 # case mais fundo: a placa de expansão vai para a frente do corpo da alavanca
Y1_ALAVANCA = LAYOUT_PADRAO["alavanca"]["y1"]                 # e 6 mm mais para trás: a fileira auxiliar fica longe dos botões de 30 mm
FOLGA_ABAS_MIN = 1.0                    # entre abas de botões vizinhos
FOLGA_ABAS_MIN_VEWLIX = 0.9             # o Vewlix tem pares a 35.5 mm: 0.97 com a aba de 34.5 da Seimitsu
ALAVANCA_ATIVA = False

# Display OLED 0,96" SSD1306 128x64 I2C (variante --oled), preso por baixo do
# tampo com 4 parafusos M2, atrás de uma janela. Medidas do desenho do módulo
# (placa 27,5 x 27,8, vidro 26,7 x 19,26 a 4,5 mm da borda dos pinos, área
# visível 23,74 x 13,204 a 5,6 mm). Os pinos ficam do lado de trás (+y): o
# texto fica de pé para quem joga.
OLED_PCB = (27.5, 27.8, 1.6)            # x, y, espessura da placa
OLED_VA = (23.74, 13.204)               # área visível (centrada em x)
OLED_VA_DY = 27.8 / 2 - (5.6 + 13.204 / 2)      # centro da área visível acima do centro da placa
OLED_VIDRO = (26.7, 19.26)
OLED_VIDRO_DY = 27.8 / 2 - (4.5 + 19.26 / 2)    # centro do vidro em relação ao da placa
OLED_VIDRO_ALT = 2.0                    # ESTIMATIVA: vidro + fita acima da placa (pinos do tampo têm essa altura)
OLED_FUROS = [(sx * 11.75, sy * 11.9) for sx in (-1, 1) for sy in (-1, 1)]  # ESTIMATIVA 23,5 x 23,8 (o desenho não cota)
OLED_PINO_D, OLED_PILOTO = 3.4, 1.6     # pino no tampo e furo piloto para M2 auto-atarraxante
OLED_PILOTO_PROF = 2.0                  # quanto o piloto entra no tampo (sobra 2 mm de chapa)
OLED_ABAIXO = 20.0                      # pinos, conector e fios abaixo da placa
OLED_JANELA_FOLGA, OLED_JANELA_CHANFRO = 0.3, 1.5
OLED_FOLGA = 0.5
OLED_POSICAO = {False: tuple(LAYOUT_PADRAO["oled"]),              # leverless: canto de trás, à esquerda (livre entre parede, S1 e LEFT)
                True: tuple(LAYOUT_PADRAO["alavanca"]["oled"])}  # arcade stick: na frente, entre as mãos
OLED_ATIVO = False
ACRILICO_ATIVO = False                  # --acrilico (a alavanca desce a placa)
OLED_CENTRO = (0.0, 0.0)                # centro da placa do módulo (aplicar_oled)

# Contorno externo (y para cima)
X0, X1, Y0, Y1 = LAYOUT_PADRAO["contorno_mm"]
XI0, XI1, YI0, YI1 = X0 + PAREDE, X1 - PAREDE, Y0 + PAREDE, Y1 - PAREDE

# Placa pronta: lado das portas USB-C junto da parede esquerda, canto de baixo
# (origem local) em ADAPT_OY_PRONTA, livre dos botões. Carrier v2: borda do
# USB-C junto da parede da frente, faixa dos fios dos bornes dos dois lados;
# ADAPT_OX é o x da borda u = 0 e ADAPT_OY o y da borda de cima (v = 0).
FOLGA_ADAPT_PAREDE = 1.0
ADAPT_OY_PRONTA = -101.2
ADAPT_OX = ADAPT_OY = 0.0


def posicionar_placa():
    global ADAPT_OX, ADAPT_OY
    if CARRIER_V2:
        ADAPT_OX = XI0 + FOLGA_FIOS_BORNES + FOLGA_ADAPT_PAREDE
        ADAPT_OY = YI0 + FOLGA_USB_C + USB_C_ALEM_BORDA + ADAPT_H
    else:
        ADAPT_OX = XI0 + FOLGA_ADAPT_PAREDE
        # arcade stick: placa na frente do corpo da alavanca (+ 1: livra o canto arredondado)
        ADAPT_OY = YI0 + FOLGA_FIOS_BORNES + FOLGA_ADAPT_PAREDE + 1.0 if ALAVANCA_ATIVA else ADAPT_OY_PRONTA


def adapt_para_caso(u: float, v: float) -> tuple[float, float]:
    return ADAPT_OX + u, ADAPT_OY + ADAPT_SV * v


def ret_placa(faixa=True):
    """(x0, x1, y0, y1) da placa de expansão no case, com a faixa dos fios dos
    bornes. Placa pronta: as fileiras de bornes ficam nas bordas de baixo e de
    cima, e a faixa também. Carrier v2: faixa nas laterais e FOLGA_COMPONENTES
    atrás; na frente a faixa para 1 mm antes da borda da placa (o último borne
    termina a 3,7 mm dela) e não pega o arredondamento do canto da parede."""
    if not CARRIER_V2:
        f = FOLGA_FIOS_BORNES if faixa else 0.0
        return ADAPT_OX, ADAPT_OX + ADAPT_W, ADAPT_OY - f, ADAPT_OY + ADAPT_H + f
    fx = FOLGA_FIOS_BORNES if faixa else 0.0
    fy = FOLGA_COMPONENTES if faixa else 0.0
    return ADAPT_OX - fx, ADAPT_OX + ADAPT_W + fx, ADAPT_OY - ADAPT_H + fy, ADAPT_OY + fy


def recalcular_alturas():
    """Alturas que dependem de FOLGA_TERMINAIS e de SUPORTE_PCB_ALT."""
    global ALTURA_INTERNA, Z_TAMPO_BAIXO, Z_TOPO, Z_PCB, Z_DEVKIT, Z_USB, Z_TOPO_ELETRONICA
    ALTURA_INTERNA = max(b["profundidade"] for b in BOTAO.values()) - TAMPO + FOLGA_TERMINAIS
    Z_TAMPO_BAIXO = ALTURA_INTERNA
    Z_TOPO = ALTURA_INTERNA + TAMPO
    Z_PCB = SUPORTE_PCB_ALT
    Z_DEVKIT = Z_PCB + ADAPT_T + ALTURA_BARRAMENTO
    if CARRIER_V2:
        Z_USB = Z_PCB + ADAPT_T + ALTURA_CENTRO_USB_C
        # todos os conectores com o plugue, inclusive os opcionais da v2.1
        # (o Brook com o plugue do chicote é o mais alto, A-P1.8)
        topo_placa = Z_PCB + ADAPT_T + altura_max_conectores()
    else:
        Z_USB = Z_DEVKIT + DEVKIT_T + ALTURA_CENTRO_USB
        topo_placa = Z_PCB + ADAPT_ALTURA
    Z_TOPO_ELETRONICA = max(topo_placa, Z_DEVKIT + DEVKIT_T + ALTURA_COMPONENTES_DEVKIT)


recalcular_alturas()
posicionar_placa()


def caixa(x0, x1, y0, y1, z0, z1, raio=0.0):
    s = cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
    if raio > 0:
        s = s.edges("|Z").fillet(raio)
    return s


def caixa_raios(x0, x1, y0, y1, z0, z1, r_frente, r_tras):
    """Caixa com as arestas verticais arredondadas: raio r_frente nas duas
    quinas de y0 e r_tras nas de y1."""
    if abs(r_frente - r_tras) < 1e-9:
        return caixa(x0, x1, y0, y1, z0, z1, r_frente)
    s = cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
    s = s.edges("|Z").edges("<Y").fillet(r_frente)
    return s.edges("|Z").edges(">Y").fillet(r_tras)


def caixa_local(x0, x1, y0, y1, z0, z1):
    """Caixa em coordenadas locais da placa de expansão."""
    (a, b), (c, d) = adapt_para_caso(x0, y0), adapt_para_caso(x1, y1)
    return caixa(min(a, c), max(a, c), min(b, d), max(b, d), z0, z1)


def cilindro(x, y, z0, z1, d):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, y, z0))


def posicoes_ressaltos():
    """Cantos e meios das paredes, descartando os que colidem com algo.
    O ressalto invade 1 mm a parede: se só tangenciar (ou coincidir com o
    arredondamento do canto) a malha exportada sai com faces degeneradas."""
    # Com os parafusos por baixo, o pilar do tampo não encosta na parede
    # (PILAR_FOLGA_PAREDE); o ressalto baixo da base é que invade a parede.
    m = PILAR_D / 2 + PILAR_FOLGA_PAREDE if PARAFUSOS_BAIXO else RESSALTO_DIAM / 2 - 1.0
    r_frente = raios_canto()[0] - PAREDE
    if r_frente > RAIO_CANTO - PAREDE + 1e-9:
        # quina da frente com raio maior (--bisel-frente): o ressalto desliza
        # pela diagonal até ficar a m da curva
        k = (r_frente - m) / math.sqrt(2)
        cfe, cfd = (XI0 + r_frente - k, YI0 + r_frente - k), (XI1 - r_frente + k, YI0 + r_frente - k)
    else:
        cfe, cfd = (XI0 + m, YI0 + m), (XI1 - m, YI0 + m)
    cand = [
        (XI0 + m, YI1 - m), (XI1 - m, YI1 - m), cfd,
        ((XI0 + XI1) / 2, YI1 - m), ((XI0 + XI1) / 2, YI0 + m), (XI1 - m, (YI0 + YI1) / 2),
        cfe,
    ]
    if CARRIER_V2:
        cand += [(XI0 + m, (YI0 + YI1) / 2),
                 ((XI0 + XI1) / 2 + 60.0, YI0 + m)]     # frente, à direita da carrier
    if PARAFUSOS_BAIXO:
        # o rebaixo da cabeça (no fundo) não pode pegar o rebaixo dos pés:
        # o ressalto do canto desliza ao longo da parede lateral
        lim = REBAIXO_CABECA_BAIXO[0] / 2 + PE_REBAIXO[0] / 2 + 1.0
        novos = []
        for x, y in cand:
            sy = 1 if y < (YI0 + YI1) / 2 else -1
            while any(math.dist((x, y), p) < lim for p in posicoes_pes()):
                y += sy * 0.5
            novos.append((x, y))
        cand = novos
    cxmin, cxmax, cymin, cymax = ret_placa()
    ok = []
    for x, y in cand:
        perto_carrier = (cxmin - m - 1 < x < cxmax + m + 1) and (cymin - m - 1 < y < cymax + m + 1)
        perto_botao = any(math.dist((x, y), (bx, by)) < BOTAO[t]["aba"] / 2 + m + 1
                          for bx, by, t in BOTOES.values())
        if ALAVANCA_ATIVA:
            lx, ly = ALAVANCA
            dx = max(JLF_PLACA[0], JLF_CORPO[0]) / 2 + JLF_FOLGA + m + 1
            dy = max(JLF_PLACA[1], JLF_CORPO[1]) / 2 + JLF_FOLGA + m + 1
            perto_botao = perto_botao or (abs(x - lx) < dx and abs(y - ly) < dy)
        if OLED_ATIVO:
            ox, oy = OLED_CENTRO
            perto_botao = perto_botao or (abs(x - ox) < OLED_PCB[0] / 2 + OLED_FOLGA + m + 1
                                          and abs(y - oy) < OLED_PCB[1] / 2 + OLED_FOLGA + m + 1)
        if not (perto_carrier or perto_botao):
            # Ressalto com a borda na mesma linha y do centro de um botão (a
            # exatamente um raio): o OpenCASCADE erra a interseção com o
            # espaço dos fios desse botão (no arcade stick com acrílico, o B1
            # "batia" em 44 871 mm³ de base inexistente). Desloca 0,5 mm.
            r = RESSALTO_DIAM / 2
            if any(abs(abs(y - by) - r) < 0.05 for bx, by, _ in BOTOES.values()):
                y += 0.5 if y < (YI0 + YI1) / 2 + 1 else -0.5
            ok.append((x, y))
    return ok


RESSALTOS = posicoes_ressaltos()


def aplicar_espacamento(passo: float):
    """Variante: escala o layout para `passo` mm entre LEFT e DOWN (29 no
    padrão), a partir do LEFT. Com a carrier v2, a partir do ponto (x do
    LEFT, y do UP): o UP não desce sobre a placa, que fica na frente. O
    contorno do case não muda."""
    global BOTOES, RESSALTOS
    f = passo / PASSO_PADRAO
    ox, oy = BOTOES["LEFT"][0], (BOTOES["UP"][1] if CARRIER_V2 else BOTOES["LEFT"][1])
    BOTOES = {n: (ox + (x - ox) * f, oy + (y - oy) * f, t) for n, (x, y, t) in BOTOES.items()}
    RESSALTOS = posicoes_ressaltos()


def menor_folga_abas(botoes) -> float:
    return min(math.dist(p[:2], q[:2]) - (BOTAO[p[2]]["aba"] + BOTAO[q[2]]["aba"]) / 2
               for p, q in itertools.combinations(botoes.values(), 2))


def aplicar_inclinacao(angulo: float):
    """Variante: gira o grupo da mão esquerda `angulo` graus no sentido
    horário e o da direita no anti-horário, cada um em torno do próprio
    centro. Depois desloca cada grupo (primeiro o da esquerda) o mínimo
    possível para que: a folga entre abas fique pelo menos igual à do layout
    de antes do giro; todos os botões continuem longe das paredes; e o espaço
    dos fios sob cada botão não pegue um suporte da placa de expansão."""
    global BOTOES, RESSALTOS
    if not ANGULO_LADOS_FAIXA[0] <= angulo <= ANGULO_LADOS_FAIXA[1]:
        raise ValueError(f"ângulo {angulo} fora de {ANGULO_LADOS_FAIXA}")
    alvo = menor_folga_abas(BOTOES)
    suportes = [adapt_para_caso(*f) for f in ADAPT_FUROS]

    def girar(b, nomes, graus):
        cx = sum(b[n][0] for n in nomes) / len(nomes)
        cy = sum(b[n][1] for n in nomes) / len(nomes)
        c, s = math.cos(math.radians(graus)), math.sin(math.radians(graus))
        for n in nomes:
            x, y, t = b[n]
            b[n] = (cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c, t)

    def valido(b, nomes):
        for n in nomes:
            x, y, t = b[n]
            r = REBAIXO_DIAM[t] / 2 + 1
            if not (XI0 + r < x < XI1 - r and YI0 + r < y < YI1 - r):
                return False
            if any(math.dist((x, y), p) < BOTAO[t]["aba"] / 2 + SUPORTE_PCB_DIAM / 2 + 1 for p in suportes):
                return False
            for m, (u, v, tu) in b.items():
                if m != n and math.dist((x, y), (u, v)) - (BOTAO[t]["aba"] + BOTAO[tu]["aba"]) / 2 < alvo - 1e-9:
                    return False
        return True

    b = dict(BOTOES)
    girar(b, GRUPO_MAO_ESQ, -angulo)
    girar(b, GRUPO_MAO_DIR, angulo)
    n = int(DESLOC_LADOS_MAX / DESLOC_LADOS_PASSO)
    passos = [i * DESLOC_LADOS_PASSO for i in range(-n, n + 1)]
    ordem = sorted(itertools.product(passos, passos), key=lambda d: (math.hypot(*d), d))
    desloc = {}
    for lado, nomes in (("mao_esquerda", GRUPO_MAO_ESQ), ("mao_direita", GRUPO_MAO_DIR)):
        for dx, dy in ordem:
            c = dict(b)
            for nome in nomes:
                x, y, t = c[nome]
                c[nome] = (x + dx, y + dy, t)
            if valido(c, nomes):
                b, desloc[lado] = c, [dx, dy]
                break
        else:
            raise ValueError(f"{angulo}°: nenhum deslocamento de até {DESLOC_LADOS_MAX} mm serve para {lado}")
    BOTOES = b
    RESSALTOS = posicoes_ressaltos()
    INCLINACAO.update({"angulo_graus": angulo, "mao_esquerda": "horário", "mao_direita": "anti-horário",
                       "deslocamento_mm": desloc,
                       "folga_alvo_entre_abas_mm": round(alvo, 2),
                       "posicoes_mm": {k: [round(x, 2), round(y, 2)] for k, (x, y, _) in BOTOES.items()}})


def aplicar_alavanca():
    """Variante arcade stick: troca o layout (Vewlix + auxiliares), aumenta a
    profundidade do case e leva a placa de expansão para a frente, fora do
    corpo da alavanca. O resto do case segue igual."""
    global BOTOES, RESSALTOS, Y0, Y1, YI0, YI1, ADAPT_OY, ALAVANCA_ATIVA, FOLGA_ABAS_MIN
    lx, ly = ALAVANCA
    BOTOES = {n: (lx + x, ly + y, 30) for n, (x, y) in VEWLIX.items()}
    BOTOES.update({n: (x, y, 24) for n, (x, y) in AUX_ALAVANCA.items()})
    Y0, Y1 = Y0_ALAVANCA, Y1_ALAVANCA
    YI0, YI1 = Y0 + PAREDE, Y1 - PAREDE
    ALAVANCA_ATIVA = True
    posicionar_placa()
    FOLGA_ABAS_MIN = FOLGA_ABAS_MIN_VEWLIX
    RESSALTOS = posicoes_ressaltos()


def aplicar_acrilico():
    """Variante --acrilico: a placa da alavanca desce mais (tampo + acrílico)."""
    global ACRILICO_ATIVO
    ACRILICO_ATIVO = True


def aplicar_oled():
    """Variante --oled: posição do módulo conforme a versão (chame depois de
    aplicar_alavanca, aplicar_espacamento e aplicar_inclinacao)."""
    global OLED_ATIVO, OLED_CENTRO, RESSALTOS
    OLED_ATIVO = True
    OLED_CENTRO = OLED_POSICAO[ALAVANCA_ATIVA]
    RESSALTOS = posicoes_ressaltos()


# ---- layouts, terminal bandeira, proteção dos auxiliares ----------------------

def aplicar_layout(nome: str):
    """--layout <nome>: troca as posições dos botões, o contorno e a posição
    do display pelos do layouts/<nome>.json. Chame antes das outras variantes."""
    global BOTOES, RESSALTOS, LAYOUT_NOME, X0, X1, Y0, Y1, XI0, XI1, YI0, YI1, ADAPT_OX
    lay = ler_layout(nome)
    LAYOUT_NOME = nome
    BOTOES = {n: (float(x), float(y), int(t)) for n, (x, y, t) in lay["botoes"].items()}
    if set(BOTOES) != set(LAYOUT_PADRAO["botoes"]):
        raise SystemExit(f"layout {nome}: os botões têm de ser os mesmos 17 do hitbox")
    X0, X1, Y0, Y1 = lay.get("contorno_mm", LAYOUT_PADRAO["contorno_mm"])
    XI0, XI1, YI0, YI1 = X0 + PAREDE, X1 - PAREDE, Y0 + PAREDE, Y1 - PAREDE
    posicionar_placa()
    OLED_POSICAO[False] = tuple(lay.get("oled", LAYOUT_PADRAO["oled"]))
    RESSALTOS = posicoes_ressaltos()


def aplicar_terminal_bandeira():
    """--terminal-bandeira: FOLGA_TERMINAIS de 12 mm (o fio sai de lado).
    O case fica 8 mm mais baixo. A placa pronta desce para suportes de 3 mm;
    a carrier v2 (na frente, sem botão em cima) fica nos de 7 mm."""
    global FOLGA_TERMINAIS, BANDEIRA_ATIVA, SUPORTE_PCB_ALT
    FOLGA_TERMINAIS = FOLGA_TERMINAIS_BANDEIRA
    if not CARRIER_V2:
        SUPORTE_PCB_ALT = SUPORTE_PCB_ALT_BANDEIRA
    BANDEIRA_ATIVA = True
    recalcular_alturas()


def aplicar_carrier_v2():
    """--carrier-v2: troca a placa pronta pela carrier v2 do projeto
    (hardware/): 120 x 88 mm na faixa da frente, USB-C na parede da frente,
    suportes M3. O case fica CARRIER_PROFUNDIDADE_EXTRA mais fundo (o arcade
    stick não muda: aplicar_alavanca redefine o contorno). Chame depois de
    aplicar_layout e antes das outras variantes."""
    global CARRIER_V2, ADAPT_W, ADAPT_H, ADAPT_FUROS, ADAPT_SV, LASTRO_CAVIDADE
    global Y0, YI0, RESSALTOS
    CARRIER_V2 = True
    ADAPT_W, ADAPT_H, ADAPT_FUROS, ADAPT_SV = CARRIER_W, CARRIER_H, list(CARRIER_FUROS), -1
    LASTRO_CAVIDADE = LASTRO_CAVIDADE_CARRIER
    Y0 -= CARRIER_PROFUNDIDADE_EXTRA
    YI0 = Y0 + PAREDE
    recalcular_alturas()
    posicionar_placa()
    RESSALTOS = posicoes_ressaltos()


def aplicar_parafusos_baixo():
    """--parafusos-por-baixo: pilares no tampo, ressaltos baixos na base e
    parafusos M3 x 12 por baixo (face de cima lisa). Chame antes das outras."""
    global PARAFUSOS_BAIXO, RESSALTOS
    PARAFUSOS_BAIXO = True
    RESSALTOS = posicoes_ressaltos()


def aplicar_bisel():
    """--bisel-frente: bisel na frente do tampo e quinas da frente com raio maior."""
    global BISEL_ATIVO, RESSALTOS
    BISEL_ATIVO = True
    RESSALTOS = posicoes_ressaltos()


def aplicar_acessorios(tapete=False, chave=False, jacks=0, apoio=False):
    """--tapete, --chave-trava, --jacks N e --apoio-palma (chame por último:
    procuram lugar livre depois de tudo posicionado)."""
    global TAPETE_ATIVO, CHAVE_ATIVA, JACKS_N, APOIO_ATIVO
    TAPETE_ATIVO, CHAVE_ATIVA, JACKS_N, APOIO_ATIVO = tapete, chave, jacks, apoio
    if chave:
        chave_trava_pos()
    if jacks:
        jacks_pos()


def verificar_bandeira() -> tuple[dict, list]:
    """Terminais bandeira e fios cabem: (1) na vertical, a caixa do terminal
    abaixo da ponta da aba e as camadas de fio que passam por baixo cabem em
    FOLGA_TERMINAIS; (2) na horizontal, para cada botão existe uma direção
    (de 8, a cada 45°; gira-se o botão no furo para escolher) em que o
    terminal deitado não pega parede, ressalto, a placa de expansão com a
    faixa dos fios, a alavanca nem o display."""
    tb, falhas = TERMINAL_BANDEIRA, []
    vertical = tb["alem_da_ponta"] + FIOS_CAMADAS_SOB_TERMINAIS * tb["isolamento"]
    info = {"folga_terminais_mm": FOLGA_TERMINAIS, "faixa_pedida_mm": [10.0, 12.0],
            "terminal": {k: v for k, v in tb.items()},
            "ocupado_abaixo_da_ponta_mm": round(vertical, 2),
            "sobra_vertical_mm": round(FOLGA_TERMINAIS - vertical, 2),
            "suporte_da_placa_mm": SUPORTE_PCB_ALT}
    if not 10.0 <= FOLGA_TERMINAIS <= 12.0:
        falhas.append(f"FOLGA_TERMINAIS {FOLGA_TERMINAIS} fora de 10–12 mm")
    if vertical > FOLGA_TERMINAIS:
        falhas.append(f"terminal bandeira e fios ocupam {vertical:.1f} mm abaixo da ponta (> {FOLGA_TERMINAIS})")
    alcance = tb["raio_aba"] + tb["comprimento"]
    # obstáculos em planta que chegam à altura dos terminais: (tipo, dados, z_topo, z_baixo)
    zona = ret_placa()
    rets = [("placa e fios", zona, Z_TOPO_ELETRONICA + FOLGA_COMPONENTES, Z_PCB)]
    rets += [("alavanca/display/guia de luz", r, Z_TOPO, 0.0) for r in areas_sob_tampo()]
    for cx0, cx1, cy0, cy1 in cavidades_lastro():
        rets.append(("lastro", (cx0 - PAREDE, cx1 + PAREDE, cy0 - PAREDE, cy1 + PAREDE), LASTRO_ESP_MAX + LASTRO_FOLGA, 0.0))
    direcoes = {}
    for nome, (bx, by, t) in BOTOES.items():
        ponta = z_aba_botao(nome) - BOTAO[t]["profundidade"]
        z0, z1 = ponta - tb["alem_da_ponta"] - tb["isolamento"], ponta + tb["altura_caixa"]
        escolha = None
        for k in range(8):
            ang = math.radians(-90 + 45 * k)           # começa para a frente (−y)
            ux, uy = math.cos(ang), math.sin(ang)
            pts = [(bx + ux * d + (-uy) * w, by + uy * d + ux * w)
                   for d in [tb["raio_aba"] + i * (alcance - tb["raio_aba"]) / 8 for i in range(9)]
                   for w in (-tb["largura"] / 2, 0.0, tb["largura"] / 2)]
            ok = all(XI0 + 0.5 < x < XI1 - 0.5 and YI0 + 0.5 < y < YI1 - 0.5 for x, y in pts)
            ok = ok and all(math.dist(p, r) >= RESSALTO_DIAM / 2 + 0.5 for p in pts for r in RESSALTOS)
            for _, ret, zt_, zb_ in rets:
                if zb_ < z1 and z0 < zt_ and any(dist_retangulo(p, ret) < 0.5 for p in pts):
                    ok = False
            if ok:
                escolha = 45 * k
                break
        if escolha is None:
            falhas.append(f"terminal bandeira de {nome}: nenhuma direção livre")
        direcoes[nome] = escolha
    info["alcance_do_terminal_mm"] = round(alcance, 1)
    info["direcao_livre_graus"] = direcoes
    info["obs_direcao"] = "0 = para a frente, 90 = para a direita (sentido anti-horário visto de cima)"
    return info, falhas


def caixa_local_xy(x0, x1, y0, y1):
    (a, b), (c, d) = adapt_para_caso(x0, y0), adapt_para_caso(x1, y1)
    return min(a, c), max(a, c), min(b, d), max(b, d)


# Proteção dos auxiliares (variante --protecao-aux): peça impressa à parte
# com anel elevado em volta de S1, S2 e A1, contra aperto acidental (Select,
# Start e Home; o EVO e outros eventos punem pausa no meio da luta). L3 e R3
# ficam de fora: são botões de jogo. O tampo imprime de face para baixo, então
# o anel não pode sair dele: a peça tem uma arruela de 1 mm que fica presa sob
# a aba dos três botões; a trava pega 2 mm de tampo + 1 mm de arruela (3 mm,
# dentro da faixa Sanwa/Seimitsu). Escolhas de projeto, sem fonte.
PROTECAO_NOMES = ("S1", "S2", "A1")
PROTECAO_ARRUELA = 1.0
PROTECAO_FOLGA_ABA = 0.75               # radial, entre a aba e o anel
PROTECAO_PAREDE = 2.0
PROTECAO_ALT = 5.0                      # topo do anel acima do tampo
ESPESSURA_TRAVA_COM_PROTECAO = 3.0
PROTECAO_ATIVA = False


def aplicar_protecao_aux():
    global PROTECAO_ATIVA
    if ACRILICO_ATIVO:
        raise SystemExit("--protecao-aux não combina com --acrilico: os anéis vizinhos (32 mm entre centros) "
                         "se juntam e o acrílico precisaria de um recorte único em volta dos três")
    PROTECAO_ATIVA = True


def protegido(nome) -> bool:
    return PROTECAO_ATIVA and nome in PROTECAO_NOMES


def raios_protecao(t=24) -> tuple[float, float]:
    r_int = BOTAO[t]["aba"] / 2 + PROTECAO_FOLGA_ABA
    return r_int, r_int + PROTECAO_PAREDE


def gerar_protecao_aux():
    """Arruela + anel, uma peça só para os três (os anéis se encostam).
    Imprima com a arruela na mesa, sem suporte."""
    peca = None
    for n in PROTECAO_NOMES:
        bx, by, t = BOTOES[n]
        r_int, r_ext = raios_protecao(t)
        c = cilindro(bx, by, Z_TOPO, Z_TOPO + PROTECAO_ALT, 2 * r_ext)
        peca = c if peca is None else peca.union(c)
    for n in PROTECAO_NOMES:
        bx, by, t = BOTOES[n]
        r_int, _ = raios_protecao(t)
        peca = peca.cut(cilindro(bx, by, Z_TOPO + PROTECAO_ARRUELA, Z_TOPO + PROTECAO_ALT + 1, 2 * r_int))
        peca = peca.cut(cilindro(bx, by, Z_TOPO - 1, Z_TOPO + PROTECAO_ALT + 1, BOTAO[t]["furo"] + FOLGA_FURO_BOTAO))
    return peca


def verificar_protecao() -> tuple[dict, list]:
    falhas = []
    dist = []
    for n in PROTECAO_NOMES:
        bx, by, t = BOTOES[n]
        _, r_ext = raios_protecao(t)
        for m, (x, y, tu) in BOTOES.items():
            if m not in PROTECAO_NOMES:
                dist.append((math.dist((bx, by), (x, y)) - r_ext - BOTAO[tu]["aba"] / 2, n, m))
        for x, y in RESSALTOS:
            d = math.dist((bx, by), (x, y)) - r_ext - CABECA_PARAFUSO / 2
            if d < 1.0:
                falhas.append(f"anel de {n} cobre o parafuso em ({x:.1f}, {y:.1f})")
        for ret in areas_sob_tampo():
            if dist_retangulo((bx, by), ret) < r_ext + 1.0 and not ALAVANCA_ATIVA:
                falhas.append(f"anel de {n} sobre o display ou a guia de luz")
        if not (X0 + CHANFRO_TAMPO + r_ext + 1 < bx < X1 - CHANFRO_TAMPO - r_ext - 1
                and Y0 + CHANFRO_TAMPO + r_ext + 1 < by < Y1 - CHANFRO_TAMPO - r_ext - 1):
            falhas.append(f"anel de {n} sai da face de cima do tampo")
    pior = min(dist)
    if pior[0] < FOLGA_ABAS_MIN:
        falhas.append(f"anel de {pior[1]} a {pior[0]:.2f} mm da aba de {pior[2]}")
    embolo = {}
    for modelo, med in MODELOS_BOTAO[24].items():
        if "acima" in med:
            embolo[modelo] = round(PROTECAO_ARRUELA + med["acima"] - PROTECAO_ALT, 2)
    if min(embolo.values()) < 0:
        falhas.append("o êmbolo fica abaixo do anel em algum modelo")
    r_int, r_ext = raios_protecao()
    return {"botoes": list(PROTECAO_NOMES), "anel_interno_externo_mm": [2 * r_int, 2 * r_ext],
            "altura_acima_do_tampo_mm": PROTECAO_ALT, "arruela_sob_a_aba_mm": PROTECAO_ARRUELA,
            "chapa_impressa_sob_estes_mm": round(chapa_tampo(PROTECAO_NOMES[0]), 2),
            "menor_distancia_anel_a_outra_aba_mm": round(pior[0], 2), "par": [pior[1], pior[2]],
            "embolo_acima_do_anel_mm": embolo}, falhas


# ---- guia de luz do LED de status (P2.10) ------------------------------------
# LED RGB WS2812 da DevKit (GPIO48 no clone YD-ESP32-S3 e na DevKitC-1 v1.0;
# GPIO38 na v1.1). No clone YD-ESP32-S3 N16R8, o desenho cotado do anúncio
# põe o WS2812 (5050) na altura dos pinos 46/9 da fileira do 3V3: centro a
# ~19,5 mm da borda das USB-C e ~8,2 mm da lateral da fileira do 3V3 (J1)
# (SECUNDÁRIO, ±0,5 mm; antes a ESTIMATIVA era 25 mm, no meio da largura).
# O tubo é largo para tolerar uns 2 mm de erro. Meça a sua placa e ajuste
# LED_DEVKIT = (x a partir da borda das USB-C, y a partir da lateral do 3V3).
# Na placa pronta, a fileira do 3V3 (bornes IO) fica do lado de y local alto.
LED_DEVKIT = (19.5, 8.2)
LED_ALT = 1.0                           # WS2812 sobre a DevKit (ESTIMATIVA)
GUIA_LUZ_D = 5.0                        # bastão impresso em PETG natural/transparente (ou acrílico de 5 mm)
GUIA_LUZ_FOLGA = 0.3                    # no diâmetro
GUIA_LUZ_PAREDE = 1.6
GUIA_LUZ_CABECA = (7.0, 1.0)            # cabeça do bastão, embutida num rebaixo na face de cima
GUIA_LUZ_ACIMA_LED = 1.0                # ponta do bastão acima do LED
GUIA_TUBO_ACIMA_ELETRONICA = 3.0        # o tubo do tampo para acima da eletrônica; o bastão desce sozinho


def posicao_led():
    if CARRIER_V2:
        return adapt_para_caso(DEVKIT_U[0] + LED_DEVKIT[1], DEVKIT_V[1] - LED_DEVKIT[0])   # J1 (3V3) em u baixo
    return adapt_para_caso(DEVKIT_X0_LOCAL + LED_DEVKIT[0], DEVKIT_Y0_LOCAL + DEVKIT_W - LED_DEVKIT[1])


def ret_devkit():
    """(x0, x1, y0, y1) da DevKit no case."""
    if CARRIER_V2:
        return caixa_local_xy(*DEVKIT_U, *DEVKIT_V)
    return caixa_local_xy(DEVKIT_X0_LOCAL, DEVKIT_X0_LOCAL + DEVKIT_L, DEVKIT_Y0_LOCAL, DEVKIT_Y0_LOCAL + DEVKIT_W)


def z_led():
    return Z_DEVKIT + DEVKIT_T + LED_ALT


def z_tubo_guia():
    return Z_TOPO_ELETRONICA + GUIA_TUBO_ACIMA_ELETRONICA


def raio_tubo_guia():
    return (GUIA_LUZ_D + GUIA_LUZ_FOLGA) / 2 + GUIA_LUZ_PAREDE


def gerar_guia_luz(montada=True):
    """Bastão de luz: cabeça embutida no tampo, ponta GUIA_LUZ_ACIMA_LED
    acima do LED. Para imprimir: cabeça na mesa, 100 % de preenchimento."""
    x, y = posicao_led()
    zc = Z_TOPO - GUIA_LUZ_CABECA[1]
    b = cilindro(x, y, z_led() + GUIA_LUZ_ACIMA_LED, zc + 0.01, GUIA_LUZ_D).union(
        cilindro(x, y, zc, Z_TOPO, GUIA_LUZ_CABECA[0]))
    if montada:
        return b
    return b.rotate((x, y, 0), (x + 1, y, 0), 180).translate((-x, -y, Z_TOPO))


def comprimento_guia_luz():
    return round(Z_TOPO - (z_led() + GUIA_LUZ_ACIMA_LED), 1)


def caixa_oled(dx, dy, z0, z1, oy=0.0, folga=0.0):
    cx, cy = OLED_CENTRO
    return caixa(cx - dx / 2 - folga, cx + dx / 2 + folga, cy + oy - dy / 2 - folga, cy + oy + dy / 2 + folga, z0, z1)


def zona_oled():
    """Espaço do módulo sob o tampo: vidro, placa e o que sai por baixo."""
    z_pcb = Z_TAMPO_BAIXO - OLED_VIDRO_ALT
    vidro = caixa_oled(OLED_VIDRO[0], OLED_VIDRO[1], z_pcb, Z_TAMPO_BAIXO - 0.01, OLED_VIDRO_DY)
    placa = caixa_oled(OLED_PCB[0], OLED_PCB[1], z_pcb - OLED_PCB[2] - OLED_ABAIXO, z_pcb, 0.0, OLED_FOLGA)
    return vidro.union(placa)


def furos_oled(peca, z_topo, z_baixo, pinos=True):
    """Janela com chanfro na face de cima e os 4 pinos com furo piloto."""
    cx, cy = OLED_CENTRO
    w, h = OLED_VA[0] + 2 * OLED_JANELA_FOLGA, OLED_VA[1] + 2 * OLED_JANELA_FOLGA
    yv = cy + OLED_VA_DY
    peca = peca.cut(caixa(cx - w / 2, cx + w / 2, yv - h / 2, yv + h / 2, z_baixo - 1, z_topo + 1))
    c = OLED_JANELA_CHANFRO
    chanfro = cq.Solid.makeLoft([
        cq.Wire.makePolygon([cq.Vector(cx + sx * w / 2, yv + sy * h / 2, z_topo - c)
                             for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))], close=True),
        cq.Wire.makePolygon([cq.Vector(cx + sx * (w / 2 + c + 0.02), yv + sy * (h / 2 + c + 0.02), z_topo + 0.02)
                             for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))], close=True)])
    peca = peca.cut(cq.Workplane("XY").add(chanfro))
    for fx, fy in OLED_FUROS:
        x, y = cx + fx, cy + fy
        if pinos:
            peca = peca.union(cilindro(x, y, z_baixo - OLED_VIDRO_ALT, z_baixo + 0.5, OLED_PINO_D))
        peca = peca.cut(cilindro(x, y, z_baixo - OLED_VIDRO_ALT - 1, z_baixo + OLED_PILOTO_PROF, OLED_PILOTO))
    return peca


def gerar_oled_vis():
    """Módulo simplificado (placa e vidro), só para ver."""
    z_pcb = Z_TAMPO_BAIXO - OLED_VIDRO_ALT
    m = caixa_oled(OLED_PCB[0], OLED_PCB[1], z_pcb - OLED_PCB[2], z_pcb)
    return m.union(caixa_oled(OLED_VIDRO[0], OLED_VIDRO[1], z_pcb, Z_TAMPO_BAIXO - 0.3, OLED_VIDRO_DY))


def gerar_teste_oled():
    """Gabarito do display: pedaço do tampo, na espessura real, com a janela
    e os 4 pinos. Confira a furação e a posição da área visível."""
    cx, cy = OLED_CENTRO
    p = caixa(cx - 22, cx + 22, cy - 22, cy + 22, Z_TAMPO_BAIXO, Z_TOPO, 3)
    p = furos_oled(p, Z_TOPO, Z_TAMPO_BAIXO)
    return p.translate((-cx, -cy, -Z_TAMPO_BAIXO + OLED_VIDRO_ALT))


def rebaixo_alavanca(acrilico=None) -> float:
    """Quanto o tampo é rebaixado por baixo, na área da placa, para que o que
    fica acima da placa (tampo e acrílico) não passe de JLF_PAINEL_MAX."""
    if acrilico is None:
        acrilico = ACRILICO_ATIVO
    return max(0.0, TAMPO + (ACRILICO_ESP if acrilico else 0.0) - JLF_PAINEL_MAX)


def caixa_alavanca(dx, dy, z0, z1, folga=0.0):
    lx, ly = ALAVANCA
    return caixa(lx - dx / 2 - folga, lx + dx / 2 + folga, ly - dy / 2 - folga, ly + dy / 2 + folga, z0, z1)


def zona_alavanca(acrilico=None):
    """Espaço reservado para a alavanca sob o tampo: placa e corpo, com folga."""
    zp = Z_TAMPO_BAIXO - rebaixo_alavanca(acrilico)
    placa = caixa_alavanca(JLF_PLACA[0], JLF_PLACA[1], zp - JLF_PLACA[2], zp, JLF_FOLGA)
    zc = zp - JLF_PLACA[2]
    corpo = caixa_alavanca(JLF_CORPO[0], JLF_CORPO[1], zc - JLF_CORPO[2], zc, JLF_FOLGA)
    return placa.union(corpo)


def gerar_alavanca_vis(acrilico=None):
    """Alavanca simplificada (placa, corpo, haste e bola), só para ver."""
    lx, ly = ALAVANCA
    zp = Z_TAMPO_BAIXO - rebaixo_alavanca(acrilico)
    zc = zp - JLF_PLACA[2]
    a = caixa_alavanca(JLF_PLACA[0], JLF_PLACA[1], zc, zp)
    a = a.union(caixa_alavanca(JLF_CORPO[0] - 8, JLF_CORPO[1] - 8, zc - JLF_CORPO[2] + 3, zc))
    a = a.union(cilindro(lx, ly, zp, zp + JLF_ALTURA_BOLA - JLF_BOLA / 2, 10.0))
    bola = cq.Workplane("XY").sphere(JLF_BOLA / 2).translate((lx, ly, zp + JLF_ALTURA_BOLA - JLF_BOLA / 2))
    return a.union(bola)


def furos_alavanca(peca, z_topo, acrilico=None):
    """Furo da haste e 4 furos M4 escareados (cabeça embutida na face de cima)."""
    lx, ly = ALAVANCA
    peca = peca.cut(cilindro(lx, ly, -1000, z_topo + 1, JLF_FURO_HASTE))
    d, h = JLF_ARRUELA_REBAIXO  # rebaixo da arruela de poeira, na face de baixo
    z_baixo = z_topo - TAMPO + rebaixo_alavanca(acrilico)   # z_topo: face de cima do tampo
    peca = peca.cut(cilindro(lx, ly, z_baixo - 1, z_baixo + h, d))
    for fx, fy in JLF_FUROS:
        x, y = lx + fx, ly + fy
        peca = peca.cut(cilindro(x, y, -1000, z_topo + 1, JLF_PARAFUSO))
        h = (JLF_ESCAREADO - JLF_PARAFUSO) / 2  # cone de 90°
        cone = cq.Solid.makeCone(JLF_PARAFUSO / 2, JLF_ESCAREADO / 2, h + 0.01,
                                 cq.Vector(x, y, z_topo - h), cq.Vector(0, 0, 1))
        peca = peca.cut(cq.Workplane("XY").add(cone)).cut(cilindro(x, y, z_topo, z_topo + 1, JLF_ESCAREADO))
    return peca


# Altura de montagem: do topo do painel (tampo, ou acrílico) até a base da
# bola. slagcoin (mounting_layering): 23–24 mm para Sanwa e Seimitsu; o
# gerador avisa fora de 22–26 mm (não é falha: depende da haste comprada).
ALTURA_MONTAGEM_FAIXA = (22.0, 26.0)
ALTURA_MONTAGEM_ALVO = (23.0, 24.0)


def acima_da_placa(acrilico=None) -> float:
    if acrilico is None:
        acrilico = ACRILICO_ATIVO
    return TAMPO + (ACRILICO_ESP if acrilico else 0.0) - rebaixo_alavanca(acrilico)


def altura_montagem(acrilico=None) -> float:
    """Do topo do painel até a base da bola."""
    return JLF_ALTURA_BOLA - JLF_BOLA - acima_da_placa(acrilico)


# Alçapão no fundo (variante --alavanca): abre por baixo, sob a alavanca, para
# trocar o gate (restritor) da JLF sem tirar o tampo nem a alavanca. A JLF
# vem com a placa restritora GT-8F (inserto octogonal; aceita o GT-Y, Focus
# Attack, SECUNDÁRIO). A versão silenciosa de fábrica é a JLF-TPRG-8AYT-SK,
# que não aceita troca de inserto. Medidas do gate e da base da JLF não foram
# encontradas: a abertura é escolha de projeto (cabe a mão e o gate inteiro,
# menor que o corpo reservado de 62 x 65 mm). Tampa de 1,4 mm embutida num
# rebaixo, presa por 4 parafusos M3 x 6 de cabeça abaulada em insertos M3.
ALCAPAO_ABERTURA = (56.0, 56.0)
ALCAPAO_ABA = 9.0                       # largura do rebaixo em volta da abertura (onde ficam os insertos)
ALCAPAO_ESP = 1.4                       # espessura da tampa = profundidade do rebaixo
ALCAPAO_FOLGA = 0.3                     # por lado, entre a tampa e o rebaixo
ALCAPAO_RAIO = 4.0
ALCAPAO_CABECA_ALT = 1.7                # cabeça abaulada M3 (ISO 7380: 1,65), fica abaixo do fundo
# Centro do alçapão 3 mm atrás da haste: a placa de expansão pronta fica na
# frente da alavanca, e a faixa dos fios dela chegaria a 0 mm do rebaixo da
# tampa. A abertura de 56 mm continua cobrindo 25 mm na frente da haste.
ALCAPAO_DESLOC_Y = 3.0


def alcapao_centro():
    lx, ly = ALAVANCA
    return lx, ly + ALCAPAO_DESLOC_Y


def alcapao_rets():
    """(abertura, rebaixo) em coordenadas do case: (x0, x1, y0, y1)."""
    lx, ly = alcapao_centro()
    w, h = ALCAPAO_ABERTURA[0] / 2, ALCAPAO_ABERTURA[1] / 2
    a = ALCAPAO_ABA
    return (lx - w, lx + w, ly - h, ly + h), (lx - w - a, lx + w + a, ly - h - a, ly + h + a)


def alcapao_insertos():
    lx, ly = alcapao_centro()
    dx, dy = ALCAPAO_ABERTURA[0] / 2 + ALCAPAO_ABA / 2, ALCAPAO_ABERTURA[1] / 2 + ALCAPAO_ABA / 2
    return [(lx + sx * dx, ly + sy * dy) for sx in (-1, 1) for sy in (-1, 1)]


def alcapao_na_base(base):
    """Abertura, rebaixo da tampa e 4 ressaltos com inserto (colocado por baixo)."""
    (x0, x1, y0, y1), (r0, r1, s0, s1) = alcapao_rets()
    z_reb = -FUNDO + ALCAPAO_ESP
    topo = z_reb + INSERTO_COMPR + 1.0 + 1.0
    for x, y in alcapao_insertos():
        base = base.union(cilindro(x, y, -0.5, topo, RESSALTO_DIAM))
    base = base.cut(caixa(r0, r1, s0, s1, -FUNDO - 1, z_reb, ALCAPAO_RAIO + ALCAPAO_ABA))
    base = base.cut(caixa(x0, x1, y0, y1, -FUNDO - 1, 0.01, ALCAPAO_RAIO))
    for x, y in alcapao_insertos():
        base = base.cut(cilindro(x, y, z_reb - 0.01, z_reb + INSERTO_COMPR + 1.0, INSERTO_FURO))
    return base


def gerar_tampa_alcapao(montada=True):
    _, (r0, r1, s0, s1) = alcapao_rets()
    f = ALCAPAO_FOLGA
    t = caixa(r0 + f, r1 - f, s0 + f, s1 - f, -FUNDO, -FUNDO + ALCAPAO_ESP, ALCAPAO_RAIO + ALCAPAO_ABA - f)
    for x, y in alcapao_insertos():
        t = t.cut(cilindro(x, y, -FUNDO - 1, 1, PARAFUSO_FOLGA))
    if montada:
        return t
    lx, ly = alcapao_centro()
    return t.translate((-lx, -ly, FUNDO))


def verificar_alcapao(base, tampa) -> tuple[dict, list]:
    """O rebaixo da tampa e os ressaltos dos insertos ficam a PAREDE ou mais
    do lastro, dos pés, dos ressaltos do tampo, dos suportes da placa e das
    paredes; a tampa não pega a base; os ressaltos dos insertos ficam abaixo
    da alavanca e das nervuras do tampo; a cabeça dos parafusos fica acima da
    mesa (os pés são mais altos)."""
    falhas = []
    abertura, reb = alcapao_rets()
    r_ins = RESSALTO_DIAM / 2
    dist = {}
    dist["lastro"] = min(d_ret_ret(reb, (cx0 - PAREDE, cx1 + PAREDE, cy0 - PAREDE, cy1 + PAREDE))
                         for cx0, cx1, cy0, cy1 in cavidades_lastro())
    dist["pes"] = min(dist_retangulo(p, reb) - PE_REBAIXO[0] / 2 for p in posicoes_pes())
    dist["ressaltos_do_tampo"] = min((dist_retangulo(p, reb) - RESSALTO_DIAM / 2 for p in RESSALTOS), default=99.0)
    dist["suportes_da_placa"] = min(dist_retangulo(adapt_para_caso(*f), reb) - SUPORTE_PCB_DIAM / 2 for f in ADAPT_FUROS)
    dist["placa_e_fios"] = d_ret_ret(reb, ret_placa())
    dist["paredes"] = min(reb[0] - XI0, XI1 - reb[1], reb[2] - YI0, YI1 - reb[3])
    for k, v in dist.items():
        if v < PAREDE - 1e-6:
            falhas.append(f"alçapão a {v:.1f} mm de {k} (mínimo {PAREDE})")
    z_ins_topo = -FUNDO + ALCAPAO_ESP + INSERTO_COMPR + 2.0
    zona = zona_alavanca().val().BoundingBox().zmin
    z_nerv = Z_TAMPO_BAIXO - NERVURA_ALT
    if z_ins_topo >= zona:
        falhas.append("ressaltos do alçapão encostam no corpo da alavanca")
    if ALCAPAO_CABECA_ALT >= pe_visivel():
        falhas.append("cabeça dos parafusos do alçapão encosta na mesa")
    v = vol(tampa, base)
    if v > 0.01:
        falhas.append(f"tampa do alçapão interfere com a base ({v:.2f} mm³)")
    return {"abertura_mm": list(ALCAPAO_ABERTURA), "tampa_mm": [round(reb[1] - reb[0] - 2 * ALCAPAO_FOLGA, 1),
                                                              round(reb[3] - reb[2] - 2 * ALCAPAO_FOLGA, 1), ALCAPAO_ESP],
            "centro_mm": list(alcapao_centro()), "insertos_m3": len(alcapao_insertos()), "parafusos": "4 x M3 x 6 cabeça abaulada",
            "distancias_mm": {k: round(v, 1) for k, v in dist.items()},
            "topo_dos_ressaltos_mm": round(z_ins_topo, 1), "base_do_corpo_da_alavanca_mm": round(zona, 1),
            "nervuras_do_tampo_a_partir_de_mm": round(z_nerv, 1),
            "cabeca_do_parafuso_abaixo_do_fundo_mm": ALCAPAO_CABECA_ALT, "altura_da_sapata_mm": pe_visivel(),
            "tampa_x_base_mm3": round(v, 3)}, falhas


REGUA_LARG, REGUA_ESP = 10.0, 3.0


def gerar_teste_alavanca():
    """Gabarito da alavanca: pedaço do tampo com o furo da haste, os 4 furos
    M4 e o rebaixo, na espessura real. Imprima antes do tampo e confira com a
    sua JLF (furação, folga da placa e altura da bola)."""
    w, h = JLF_PLACA[0] + 16, JLF_PLACA[1] + 16
    lx, ly = ALAVANCA
    p = caixa(lx - w / 2, lx + w / 2, ly - h / 2, ly + h / 2, Z_TAMPO_BAIXO, Z_TOPO, 3)
    reb = rebaixo_alavanca()
    if reb > 0:
        p = p.cut(caixa_alavanca(JLF_PLACA[0], JLF_PLACA[1], Z_TAMPO_BAIXO - 1, Z_TAMPO_BAIXO + reb, JLF_FOLGA))
    p = furos_alavanca(p, Z_TOPO)
    # Régua de altura na borda (+x), de pé sobre a face de cima: marcas a cada
    # 5 mm (mais fundas a cada 10) e uma janela vazada na faixa de altura de
    # montagem (ALTURA_MONTAGEM_FAIXA, da face de cima até a base da bola).
    # Com o tampo de verdade (e o acrílico, se houver) a régua mede a partir
    # da face de cima. Imprima com a face de BAIXO na mesa (régua para cima).
    xr = lx + w / 2 - REGUA_ESP
    yr = ly
    alt = JLF_ALTURA_BOLA - acima_da_placa() + 5.0
    regua = caixa(xr, xr + REGUA_ESP, yr - REGUA_LARG / 2, yr + REGUA_LARG / 2, Z_TOPO - 0.5, Z_TOPO + alt)
    for k in range(1, int(alt // 5) + 1):
        prof = 3.0 if k % 2 == 0 else 1.5
        z = Z_TOPO + 5 * k
        regua = regua.cut(caixa(xr - 1, xr + REGUA_ESP + 1, yr - REGUA_LARG / 2 - 1, yr - REGUA_LARG / 2 + prof,
                                z - 0.4, z + 0.4))
    a0, a1 = ALTURA_MONTAGEM_FAIXA
    regua = regua.cut(caixa(xr - 1, xr + REGUA_ESP + 1, yr - 1.0, yr + REGUA_LARG / 2 - 2.0, Z_TOPO + a0, Z_TOPO + a1))
    p = p.union(regua)
    return p.translate((-lx, -ly, -Z_TAMPO_BAIXO))


def cilindro_x(x0, x1, y, z, d):
    """Cilindro deitado, ao longo de x."""
    return cq.Workplane("YZ").circle(d / 2).extrude(x1 - x0).translate((x0, y, z))


# ---- furos horizontais em gota (R2-P3.20) -------------------------------------
# Furo redondo numa parede vertical imprime com o teto caído. Em gota (ponta de
# 45° para cima) ele imprime sem suporte. Todo furo horizontal passa por
# furo_gota() ou é registrado com a forma; a verificação lista os redondos.
FUROS_HORIZONTAIS = {}


def registrar_furo_h(nome, forma, medida):
    FUROS_HORIZONTAIS[nome] = {"forma": forma, "medida_mm": medida}


def furo_gota(eixo, x, y, z, comprimento, d, nome=None):
    """Sólido do furo horizontal em gota, ao longo de +x (eixo 'x') ou de +y
    (eixo 'y'), começando em (x, y, z) (centro do círculo)."""
    r = d / 2
    k = r / math.sqrt(2)
    plano = "YZ" if eixo == "x" else "XZ"
    perfil = [(-k, k), (0.0, r * math.sqrt(2)), (k, k), (0.0, 0.0)]
    s = (cq.Workplane(plano).circle(r).extrude(comprimento)
         .union(cq.Workplane(plano).polyline(perfil).close().extrude(comprimento)))
    if eixo == "y":           # o plano XZ extruda para −y
        s = s.translate((0, comprimento, 0))
    if nome:
        registrar_furo_h(nome, "gota", round(d, 2))
    return s.translate((x, y, z))


# ---- acessórios na parede: chave de trava (R2-P2.11) e jacks P2 (R2-P2.49) ----
# Chave deslizante SS12D00 (SPDT, de PCB), deitada contra a face de dentro da
# parede de trás, com a alavanca saindo por um rasgo e o rótulo LOCK gravado
# por fora. Medidas de distribuidores (ESTIMATIVA: confira na chave comprada;
# a família SS-12 da C&K e a SS12 da NKK dão curso de 2 mm): corpo 8,6 x 3,6 x
# 3,5 mm, alavanca de 1,5 x 1,5 mm saindo 4 mm (G4). O firmware usa o IO21 com
# pull-up: comum (pino do meio) no GND, o pino do lado do rótulo no IO21.
CHAVE_CORPO = (8.6, 3.6, 3.5)           # ao longo da parede, na vertical, para dentro
CHAVE_ALAVANCA = (1.5, 1.5, 4.0)        # largura, altura, quanto sai do corpo (G4)
CHAVE_CURSO = 2.0
CHAVE_FOLGA = 0.3
CHAVE_BERCO_PAREDE = 1.6
CHAVE_PINOS = 4.0                       # pinos e solda atrás do corpo
CHAVE_ATIVA = False
# Jacks P2 (3,5 mm) de painel para chaves de contato seco (acessibilidade),
# em paralelo com os botões (ponta = fio do GPIO, manga = GND). Rosca M6
# (comum nos jacks de painel tipo PJ-392; ESTIMATIVA, confira) e corpo de
# até 11 mm de diâmetro e 18 mm atrás da parede (reservado).
JACK_FURO = 6.2
JACK_ZONA = (12.0, 18.0, 12.0)          # ao longo da parede, para dentro, na vertical
JACK_PASSO = 15.0
JACK_ORDEM = ("B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2")   # jack 1 -> B1, ...
JACKS_N = 0
USB_PAINEL_ATIVO = False


def z_acessorios() -> float:
    """Altura do centro da chave e dos jacks: abaixo da aba e das nervuras do tampo."""
    return Z_TAMPO_BAIXO - NERVURA_ALT - 1.0 - 8.0


def paredes_livres():
    """Paredes para os acessórios: (nome, eixo do comprimento, faixa ao longo
    dela, posição da face de dentro, sentido para dentro)."""
    rf, rt = raios_canto()
    return {
        "direita": ("y", (YI0 + rf + 2, YI1 - rt - 2), XI1, -1),
        "tras": ("x", (XI0 + rt + 2, XI1 - rt - 2), YI1, -1),
        "esquerda": ("y", (YI0 + rf + 2, YI1 - rt - 2), XI0, +1),
    }


def ret_parede(parede, s, larg, prof):
    eixo, _, face, sent = paredes_livres()[parede]
    a, b = sorted((face, face + sent * prof))
    if eixo == "y":
        return a, b, s - larg / 2, s + larg / 2
    return s - larg / 2, s + larg / 2, a, b


def obstaculos_parede():
    """Círculos e retângulos (em planta) que a chave e os jacks evitam."""
    circ = [(bx, by, BOTAO[t]["aba"] / 2 + 1.0) for bx, by, t in BOTOES.values()]
    circ += [(x, y, max(raio_ressalto_base(), PILAR_D / 2 if PARAFUSOS_BAIXO else 0) + 1.0) for x, y in RESSALTOS]
    rets = list(areas_sob_tampo()) + [ret_placa()]
    if USB_PAINEL_ATIVO:
        rets.append((XI0, XI0 + ALIVIO_DIST + 6, PAINEL_USB_Y - PAINEL_USB_PARAFUSOS / 2 - 4,
                     PAINEL_USB_Y + PAINEL_USB_PARAFUSOS / 2 + 4))
    if not CARRIER_V2:        # abertura das portas da DevKit na parede esquerda
        ys = [adapt_para_caso(0, DEVKIT_Y0_LOCAL + u)[1] for u in USB_Y_DEVKIT]
        rets.append((XI0, XI0 + 20, min(ys) - 10, max(ys) + 10))
    return circ, rets


def vaga_livre(ret, circ, rets, folga=1.0) -> bool:
    if any(dist_retangulo((x, y), ret) < r + folga for x, y, r in circ):
        return False
    return all(d_ret_ret(ret, r2) >= folga for r2 in rets)


def chave_trava_pos():
    """(x do centro, z) da chave na parede de trás: a primeira vaga livre a
    partir da esquerda."""
    larg = CHAVE_CORPO[0] + CHAVE_FOLGA + 2 * CHAVE_BERCO_PAREDE + 2.0
    prof = CHAVE_CORPO[2] + CHAVE_FOLGA + CHAVE_BERCO_PAREDE + CHAVE_PINOS + 2.0
    circ, rets = obstaculos_parede()
    _, (a, b), _, _ = paredes_livres()["tras"]
    s = a + larg / 2
    while s < b - larg / 2:
        if vaga_livre(ret_parede("tras", s, larg, prof), circ, rets):
            return s, z_acessorios()
        s += 0.5
    raise SystemExit("--chave-trava: não há lugar livre na parede de trás")


def ret_chave():
    xc, _ = chave_trava_pos()
    larg = CHAVE_CORPO[0] + CHAVE_FOLGA + 2 * CHAVE_BERCO_PAREDE + 2.0
    prof = CHAVE_CORPO[2] + CHAVE_FOLGA + CHAVE_BERCO_PAREDE + CHAVE_PINOS + 2.0
    return ret_parede("tras", xc, larg, prof)


def zona_chave():
    """Espaço da chave, dos pinos e dos fios atrás dela (não pode pegar nada)."""
    x0, x1, y0, y1 = ret_chave()
    _, zc = chave_trava_pos()
    return caixa(x0 + 1, x1 - 1, y0 + 1, YI1 - CHAVE_CORPO[2] - CHAVE_FOLGA - CHAVE_BERCO_PAREDE - 0.01,
                 zc - 6, zc + 8)


def chave_na_base(base):
    """Berço (paredes dos lados, fundo e costas com rasgo para os pinos,
    aberto em cima), rasgo da alavanca e rótulo LOCK gravado por fora."""
    xc, zc = chave_trava_pos()
    L, H, P = CHAVE_CORPO
    f, e = CHAVE_FOLGA, CHAVE_BERCO_PAREDE
    yi = YI1 - P - f                     # face de dentro do bolso
    berco = caixa(xc - L / 2 - f / 2 - e, xc + L / 2 + f / 2 + e, yi - e, YI1 + 0.5,
                  zc - H / 2 - f / 2 - e, zc + H / 2 + 2.0)
    base = base.union(berco)
    base = base.cut(caixa(xc - L / 2 - f / 2, xc + L / 2 + f / 2, yi, YI1 + 0.01,
                          zc - H / 2 - f / 2, zc + H / 2 + 3.0))
    base = base.cut(caixa(xc - 3.5, xc + 3.5, yi - e - 1, yi + 0.01, zc - 1.2, zc + H / 2 + 3.0))   # pinos
    w = CHAVE_ALAVANCA[0] + CHAVE_CURSO + 2 * f
    h = CHAVE_ALAVANCA[1] + 2 * f
    base = base.cut(caixa(xc - w / 2, xc + w / 2, YI1 - 0.5, Y1 + 1, zc - h / 2, zc + h / 2))
    registrar_furo_h("rasgo da chave de trava", "retangular (ponte curta)", [round(w, 2), round(h, 2)])
    # Rótulo do lado +x (visto de trás, à esquerda do rasgo): LOCK
    plano = cq.Plane(origin=(xc + w / 2 + 8.0, Y1, zc), xDir=(-1, 0, 0), normal=(0, 1, 0))
    txt = cq.Workplane(plano).text("LOCK", 4.0, -0.6, combine=False, halign="center", valign="center")
    return base.cut(txt)


def jacks_pos():
    """[(número, botão, parede, s, z)]: os jacks em vagas livres, na parede
    direita, depois na de trás e na esquerda, com JACK_PASSO entre eles."""
    if JACKS_N <= 0:
        return []
    circ, rets = obstaculos_parede()
    if CHAVE_ATIVA:
        rets.append(ret_chave())
    larg, prof, _ = JACK_ZONA
    res = []
    for parede in ("direita", "tras", "esquerda"):
        _, (a, b), _, _ = paredes_livres()[parede]
        s = a + larg / 2
        while s <= b - larg / 2 and len(res) < JACKS_N:
            r = ret_parede(parede, s, larg, prof)
            if vaga_livre(r, circ, rets):
                n = len(res) + 1
                res.append((n, JACK_ORDEM[n - 1], parede, s, z_acessorios()))
                rets.append(ret_parede(parede, s, JACK_PASSO - 0.01, prof))
                s += JACK_PASSO
            else:
                s += 0.5
    if len(res) < JACKS_N:
        raise SystemExit(f"--jacks {JACKS_N}: só couberam {len(res)} jacks nas paredes livres")
    return res


def zona_jacks():
    z = []
    for _, _, parede, s, zc in jacks_pos():
        x0, x1, y0, y1 = ret_parede(parede, s, JACK_ZONA[0], JACK_ZONA[1])
        eixo, _, face, sent = paredes_livres()[parede]
        # a zona começa 0,01 mm dentro da face interna (não pega a parede)
        if eixo == "y":
            x0, x1 = (x0, x1 - 0.01) if sent < 0 else (x0 + 0.01, x1)
        else:
            y0, y1 = (y0, y1 - 0.01)
        z.append(caixa(x0, x1, y0, y1, zc - JACK_ZONA[2] / 2, zc + JACK_ZONA[2] / 2))
    return uniao(z)


def jacks_na_base(base):
    for n, _, parede, s, zc in jacks_pos():
        eixo, _, face, sent = paredes_livres()[parede]
        if parede == "direita":
            furo = furo_gota("x", XI1 - 1, s, zc, PAREDE + 2, JACK_FURO, f"jack {n}")
            plano = cq.Plane(origin=(X1, s, zc + 7.0), xDir=(0, 1, 0), normal=(1, 0, 0))
        elif parede == "esquerda":
            furo = furo_gota("x", X0 - 1, s, zc, PAREDE + 2, JACK_FURO, f"jack {n}")
            plano = cq.Plane(origin=(X0, s, zc + 7.0), xDir=(0, -1, 0), normal=(-1, 0, 0))
        else:
            furo = furo_gota("y", s, YI1 - 1, zc, PAREDE + 2, JACK_FURO, f"jack {n}")
            plano = cq.Plane(origin=(s, Y1, zc + 7.0), xDir=(-1, 0, 0), normal=(0, 1, 0))
        base = base.cut(furo)
        base = base.cut(cq.Workplane(plano).text(str(n), 3.5, -0.6, combine=False, halign="center", valign="center"))
    return base


def zonas_parede_rets():
    r = [ret_chave()] if CHAVE_ATIVA else []
    r += [ret_parede(p, s, JACK_ZONA[0], JACK_ZONA[1]) for _, _, p, s, _ in jacks_pos()]
    return r


def tabela_jacks() -> list:
    if JACKS_N <= 0:
        return []
    gpio = ler_pinout()
    return [{"jack": n, "botao": b, "gpio": gpio[b], "parede": p, "posicao_mm": round(s, 1),
             "altura_do_centro_mm": round(z, 1)} for n, b, p, s, z in jacks_pos()]


# ---- apoio de palma (R2-P2.32) ---------------------------------------------------
# Peça separada, na frente do case, em duas metades (cada uma cabe na mesa),
# com a face de cima na altura do tampo e caindo APOIO_QUEDA_GRAUS para quem
# joga. Presa ao case por ímãs de 10 x 3 mm (2 por metade, em alojamentos na
# parede da frente da base e nas costas do apoio) e com os mesmos pés de TPU.
# Imprima de cabeça para baixo (face de cima na mesa), sem suporte. Escolhas
# de projeto (sem fonte), exceto os ímãs (os mesmos do --acrilico).
APOIO_PROF = 80.0
APOIO_QUEDA_GRAUS = 2.5
APOIO_FOLGA = 0.5                       # entre o apoio e a parede da frente
APOIO_TOPO, APOIO_PAREDE = 3.0, 2.0
APOIO_NERVURA_PASSO = 40.0
APOIO_IMA_FOLGA = 0.2                   # no diâmetro e na profundidade
APOIO_ATIVO = False


def apoio_metades():
    """[(x0, x1)] das duas metades (folga de 0,5 mm entre elas)."""
    xm = (X0 + X1) / 2
    return [(X0, xm - 0.25), (xm + 0.25, X1)]


def z_apoio_baixo() -> float:
    """O apoio usa os pés de TPU (3 mm): com o tapete, sobe para ficar no nível."""
    return -FUNDO - pe_visivel() + (PE_SAPATA_ALT - PE_REBAIXO[1])


def z_ima_apoio() -> float:
    return max(LASTRO_ESP_MAX + LASTRO_FOLGA + 8.5, 14.0)


def imas_apoio_pos():
    """x dos ímãs na parede da frente: 2 por metade, perto de 1/4 e 3/4 de cada
    uma, deslizando até uma vaga livre (ressaltos, placa e fios, USB-C)."""
    circ = [(x, y, raio_ressalto_base() + 1.0) for x, y in RESSALTOS]
    rets = [ret_placa()]
    if CARRIER_V2:
        xu = adapt_para_caso(USB_U, 0)[0]
        rets.append((xu - ABERTURA_USB[0] / 2 - 2, xu + ABERTURA_USB[0] / 2 + 2, Y0 - 1, YI0 + 10))
    rf = raios_canto()[0]
    res = []
    for a, b in apoio_metades():
        for alvo in (a + (b - a) / 4, a + 3 * (b - a) / 4):
            for i in range(400):
                x = alvo + (i + 1) // 2 * 0.5 * (1 if i % 2 else -1)
                if not (max(a, XI0 + rf) + 10 < x < min(b, XI1 - rf) - 10):
                    continue
                ret = (x - 7, x + 7, YI0, YI0 + IMA_ALT + APOIO_IMA_FOLGA + 2.0)
                if vaga_livre(ret, circ, rets) and all(abs(x - q) > 20 for q in res):
                    res.append(round(x, 1))
                    break
            else:
                raise SystemExit("--apoio-palma: sem lugar para os ímãs na parede da frente")
    return res


def imas_apoio_na_base(base):
    zm = z_ima_apoio()
    prof = IMA_ALT + APOIO_IMA_FOLGA
    for x in imas_apoio_pos():
        base = base.union(caixa(x - 7, x + 7, YI0 - 0.5, Y0 + prof + 2.0, zm - 7, zm + 7))
        base = base.cut(furo_gota("y", x, Y0 - 1, zm, prof + 1, IMA_DIAM + APOIO_IMA_FOLGA, "ímã do apoio de palma"))
    return base


def gerar_apoio_palma():
    """[(nome, peça montada)] das duas metades."""
    yb = Y0 - APOIO_FOLGA
    yf = yb - APOIO_PROF
    queda = APOIO_PROF * math.tan(math.radians(APOIO_QUEDA_GRAUS))
    zb = z_apoio_baixo()

    def ztopo(y):
        return Z_TOPO - (yb - y) / APOIO_PROF * queda
    rf, _ = raios_canto()
    pecas = []
    zm = z_ima_apoio()
    prof = IMA_ALT + APOIO_IMA_FOLGA
    imas = imas_apoio_pos()
    for k, (a, b) in enumerate(apoio_metades()):
        perfil = [(yf, zb), (yb, zb), (yb, Z_TOPO), (yf, ztopo(yf))]
        corpo = cq.Workplane("YZ").polyline(perfil).close().extrude(b - a).translate((a, 0, 0))
        corpo = corpo.edges("|Z").fillet(4.0)
        P, T = APOIO_PAREDE, APOIO_TOPO
        oco = [(yf + P, zb - 1), (yb - P, zb - 1), (yb - P, ztopo(yb - P) - T), (yf + P, ztopo(yf + P) - T)]
        miolo = cq.Workplane("YZ").polyline(oco).close().extrude(b - a - 2 * P).translate((a + P, 0, 0))
        reforco = [caixa(x - 1, x + 1, yf, yb, zb, Z_TOPO + 1)
                   for x in [a + APOIO_NERVURA_PASSO * i for i in range(1, int((b - a) / APOIO_NERVURA_PASSO) + 1)]
                   if a + P + 5 < x < b - P - 5]
        pes = [(a + 12, yf + 12), (b - 12, yf + 12), (a + 12, yb - 12), (b - 12, yb - 12)]
        reforco += [caixa(x - 10, x + 10, y - 10, y + 10, zb, Z_TOPO + 1) for x, y in pes]
        reforco += [caixa(x - 7, x + 7, yb - prof - 2.0 - P, yb, zm - 7, zm + 7) for x in imas if a < x < b]
        miolo = miolo.cut(uniao(reforco))
        corpo = corpo.cut(miolo)
        for x, y in pes:        # pés de TPU iguais aos do case
            z1 = zb + PE_REBAIXO[1]
            corpo = corpo.cut(cilindro(x, y, zb - 1, z1, PE_REBAIXO[0]))
            corpo = corpo.cut(cilindro(x, y, zb - 1, z1 + comprimento_furo_pe(), PE_FURO))
            corpo = corpo.cut(cilindro(x, y, z1 + comprimento_furo_pe() - 0.01, z1 + comprimento_furo_pe() + 3.5, 7.0))
        for x in imas:
            if a < x < b:
                corpo = corpo.cut(furo_gota("y", x, yb - prof, zm, prof + 1, IMA_DIAM + APOIO_IMA_FOLGA))
        pecas.append((("apoio_palma_esq", "apoio_palma_dir")[k], corpo))
    return pecas


def pes_apoio_montados():
    yb = Y0 - APOIO_FOLGA
    yf = yb - APOIO_PROF
    pes = None
    for a, b in apoio_metades():
        for x, y in [(a + 12, yf + 12), (b - 12, yf + 12), (a + 12, yb - 12), (b - 12, yb - 12)]:
            z = z_apoio_baixo() + PE_REBAIXO[1]
            p = cilindro(x, y, z - PE_SAPATA_ALT, z, PE_SAPATA_DIAM).union(gerar_haste_pe(x, y, z))
            pes = p if pes is None else pes.union(p)
    return pes


def envelope_raio(t: int) -> float:
    """Raio do que o botão ocupa logo abaixo do tampo: rebaixo, travas
    (no máximo a aba) e corpo — o maior dos três."""
    return max(REBAIXO_DIAM[t], BOTAO[t]["aba"], BOTAO[t]["corpo"]) / 2


# ---- nervuras ----------------------------------------------------------------

def obstaculos_nervura():
    obs = [(bx, by, envelope_raio(t) + NERVURA_FOLGA_BOTAO) for bx, by, t in BOTOES.values()]
    obs += [(x, y, RESSALTO_DIAM / 2 + FOLGA_ENCAIXE + NERVURA_FOLGA_BOTAO) for x, y in RESSALTOS]
    # tubo da guia de luz: a nervura não pode passar tangente a ele
    obs.append((*posicao_led(), raio_tubo_guia() + NERVURA_FOLGA_BOTAO))
    return obs


def trechos_livres(c, a, b, obs, vertical):
    """Trechos de uma nervura de largura NERVURA_ESP sobre a linha y = c
    (ou x = c, se vertical), de a até b, que não entram em nenhum círculo."""
    bloq = []
    for ox, oy, r in obs:
        u, v = (oy, ox) if vertical else (ox, oy)
        d = max(0.0, abs(c - v) - NERVURA_ESP / 2)
        if d < r:
            h = math.sqrt(r * r - d * d)
            bloq.append((u - h, u + h))
    trechos, cur = [], a
    for u0, u1 in sorted(bloq):
        if u0 > cur:
            trechos.append((cur, min(u0, b)))
        cur = max(cur, u1)
    if cur < b:
        trechos.append((cur, b))
    return [(u0, u1) for u0, u1 in trechos if u1 - u0 >= NERVURA_COMPR_MIN]


def linhas_nervura() -> dict:
    """Escolhe passo (na faixa NERVURA_PASSO, de 0.5 em 0.5) e deslocamento
    da grade que dão o maior comprimento total de nervura, em cada direção.
    A distância da aba do tampo à primeira/última linha também fica <= passo."""
    m = FOLGA_ENCAIXE + ABA_TAMPO_LARG
    obs = obstaculos_nervura()
    res = {}
    for vertical in (False, True):
        lo, hi = (XI0 + m, XI1 - m) if vertical else (YI0 + m, YI1 - m)
        a, b = (YI0 + m, YI1 - m) if vertical else (XI0 + m, XI1 - m)
        melhor = None
        for i in range(int(round((NERVURA_PASSO[1] - NERVURA_PASSO[0]) * 2)) + 1):
            passo = NERVURA_PASSO[0] + 0.5 * i
            for k in range(int(passo * 2) + 1):
                off = lo + 0.5 * k
                if off - lo < NERVURA_COMPR_MIN:
                    continue
                linhas = []
                c = off
                while c < hi - NERVURA_COMPR_MIN:
                    linhas.append(c)
                    c += passo
                if not linhas or hi - linhas[-1] > passo:
                    continue
                trechos = [(c, trechos_livres(c, a, b, obs, vertical)) for c in linhas]
                total = sum(u1 - u0 for _, t in trechos for u0, u1 in t)
                if melhor is None or total > melhor[0] + 1e-6:
                    melhor = (total, passo, trechos)
        res["verticais" if vertical else "horizontais"] = melhor
    return res


# ---- lastro, pés ---------------------------------------------------------------

def ret_antena():
    """(x0, x1, y0, y1) da antena do módulo da DevKit no case (em planta)."""
    if CARRIER_V2:
        um = sum(DEVKIT_U) / 2
        return caixa_local_xy(um - 9, um + 9, DEVKIT_V_ANTENA, DEVKIT_V_ANTENA + ANTENA_PONTA)
    x0 = DEVKIT_X0_LOCAL + DEVKIT_COMPR_ANTENA
    y0 = DEVKIT_Y0_LOCAL + (DEVKIT_W - 18) / 2
    return caixa_local_xy(x0 - 2 * ANTENA_PONTA, x0, y0, y0 + 18)


def d_ret_ret(a, b) -> float:
    """Distância entre dois retângulos (x0, x1, y0, y1); 0 se se tocam."""
    dx = max(b[0] - a[1], 0, a[0] - b[1])
    dy = max(b[2] - a[3], 0, a[2] - b[3])
    return math.hypot(dx, dy)


def _recortar_cavidade(cav, obs, rets, ja):
    """Recorta a cavidade (x0, x1, y0, y1) para a moldura (PAREDE em volta)
    não pegar os círculos `obs` (x, y, r), os retângulos `rets` (com
    LASTRO_FOLGA) nem as molduras já escolhidas `ja`. Recorta pelo lado que
    deixa a maior área; determinístico. None se ficar pequena demais."""
    x0, x1, y0, y1 = cav
    m = 2 * PAREDE      # a moldura não encosta na parede (layouts com contorno menor)
    x0, x1, y0, y1 = max(x0, XI0 + m), min(x1, XI1 - m), max(y0, YI0 + m), min(y1, YI1 - m)
    p = PAREDE
    rets = list(rets) + [(a - p - 1, b + p + 1, c - p - 1, d + p + 1) for a, b, c, d in ja]
    for _ in range(80):
        if x1 - x0 < LASTRO_LADO_MIN or y1 - y0 < LASTRO_LADO_MIN:
            return None
        conflito = None
        for ox, oy, r in obs:
            qx = min(max(ox, x0 - p), x1 + p)
            qy = min(max(oy, y0 - p), y1 + p)
            if math.dist((qx, qy), (ox, oy)) < r:
                conflito = (ox - r, ox + r, oy - r, oy + r)
                break
        if conflito is None:
            for rt in rets:
                if d_ret_ret((x0 - p, x1 + p, y0 - p, y1 + p), rt) < LASTRO_FOLGA:
                    conflito = (rt[0] - LASTRO_FOLGA, rt[1] + LASTRO_FOLGA, rt[2] - LASTRO_FOLGA, rt[3] + LASTRO_FOLGA)
                    break
        if conflito is None:
            return x0, x1, y0, y1
        a, b, c, d = conflito
        opcoes = [(x0, min(x1, a - p), y0, y1), (max(x0, b + p), x1, y0, y1),
                  (x0, x1, y0, min(y1, c - p)), (x0, x1, max(y0, d + p), y1)]
        x0, x1, y0, y1 = max(opcoes, key=lambda c_: max(c_[1] - c_[0], 0) * max(c_[3] - c_[2], 0))
    raise SystemExit("cavidade do lastro não converge: ajuste LASTRO_CAVIDADE")


def cavidades_lastro() -> list:
    """Molduras de lastro: a principal (LASTRO_CAVIDADE) e as extras que
    couberem, longe de botão (espaço dos fios), ressalto, placa e fios, pés,
    alçapão e antena (ANTENA_DIST_LASTRO)."""
    obs = [(bx, by, BOTAO[t]["aba"] / 2 + 1.0) for bx, by, t in BOTOES.values()]
    obs += [(x, y, raio_ressalto_base() + 1.0) for x, y in RESSALTOS]
    obs += [(x, y, max(PE_RESSALTO[0], REBAIXO_CABECA_BAIXO[0]) / 2 + 0.5) for x, y in posicoes_pes()]
    rets = [ret_placa()]
    ax0, ax1, ay0, ay1 = ret_antena()
    da = ANTENA_DIST_LASTRO
    rets.append((ax0 - da + LASTRO_FOLGA, ax1 + da - LASTRO_FOLGA, ay0 - da + LASTRO_FOLGA, ay1 + da - LASTRO_FOLGA))
    if ALAVANCA_ATIVA:
        _, reb = alcapao_rets()
        rets.append((reb[0] - PAREDE, reb[1] + PAREDE, reb[2] - PAREDE, reb[3] + PAREDE))
    escolhidas = []
    principal = LASTRO_CAVIDADE
    for k, cav in enumerate([principal] + LASTRO_CAVIDADES_EXTRA):
        c = _recortar_cavidade(cav, obs, rets, escolhidas)
        if c is not None:
            escolhidas.append(c)
        elif k == 0:
            raise SystemExit("cavidade principal do lastro pequena demais: ajuste LASTRO_CAVIDADE")
    return escolhidas


def cavidade_lastro():
    """A moldura principal (a de antes da rodada 2)."""
    return cavidades_lastro()[0]


PE_RECUO_MIN = 10.0                     # o pé não chega mais perto das faces externas
_CACHE_PES = {}


def posicoes_pes():
    """Centros dos pés, nos cantos. Com o bisel da frente (quinas da frente com
    raio maior), os da frente vão para o centro do arco. O ressalto e a
    cabeça do pé ficam por dentro, sobre o fundo: se um canto cai sob o espaço
    dos fios de um botão, o pé desliza para dentro o mínimo possível (busca
    determinística em passos de 0,5 mm)."""
    chave = (X0, X1, Y0, Y1, BISEL_ATIVO, tuple(sorted(BOTOES.items())))
    if chave in _CACHE_PES:
        return _CACHE_PES[chave]
    r = PE_RECUO
    rf = max(r, raios_canto()[0] + 1.0) if BISEL_ATIVO else r
    cantos = [(X0 + rf, Y0 + rf, 1, 1), (X1 - rf, Y0 + rf, -1, 1), (X0 + r, Y1 - r, 1, -1), (X1 - r, Y1 - r, -1, -1)]
    lim = {n: BOTAO[t]["aba"] / 2 + max(PE_RESSALTO[0], PE_CABECA[0]) / 2 + 0.5 for n, (_, _, t) in BOTOES.items()}
    passos = sorted(((i * 0.5, j * 0.5) for i in range(-8, 61) for j in range(-8, 61)),
                    key=lambda d: (math.hypot(*d), d))
    res = []
    for x, y, sx, sy in cantos:
        for dx, dy in passos:
            px, py = x + sx * dx, y + sy * dy
            if min(px - X0, X1 - px, py - Y0, Y1 - py) < PE_RECUO_MIN:
                continue
            if all(math.dist((px, py), (bx, by)) >= lim[n] for n, (bx, by, _) in BOTOES.items()):
                res.append((px, py))
                break
        else:
            raise SystemExit("não há lugar livre para um pé perto do canto")
    _CACHE_PES[chave] = res
    return res


def comprimento_furo_pe() -> float:
    """Do fundo do rebaixo da sapata ao topo do ressalto de dentro."""
    return FUNDO - PE_REBAIXO[1] + PE_RESSALTO[1]


def gerar_haste_pe(x=0.0, y=0.0, z=0.0, extra=0.0):
    """Haste em cogumelo, de z (face de cima da sapata ou do tapete) para
    cima: atravessa o furo do fundo e o ressalto e trava por dentro. extra:
    comprimento a mais (o tapete não entra no rebaixo da sapata)."""
    L = comprimento_furo_pe() + 0.1 + extra
    d_haste = PE_FURO - PE_FOLGA
    db, dp, hc = PE_CABECA
    h = cilindro(x, y, z, z + L + 0.01, d_haste)
    cone = cq.Solid.makeCone(db / 2, dp / 2, hc, cq.Vector(x, y, z + L), cq.Vector(0, 0, 1))
    h = h.union(cq.Workplane("XY").add(cone))
    # fenda: as duas metades da cabeça se aproximam ao passar pelo furo
    return h.cut(caixa(x - db, x + db, y - PE_FENDA / 2, y + PE_FENDA / 2, z + L - 1.5, z + L + hc + 1))


def gerar_pe(x=0.0, y=0.0, montado=False):
    """Pé de TPU: sapata + haste em cogumelo. Para imprimir, sapata na mesa e
    haste para cima; montado, a sapata fica no rebaixo do fundo e a haste
    sobe pelo furo (mesma orientação)."""
    z = -FUNDO + PE_REBAIXO[1] if montado else PE_SAPATA_ALT
    return cilindro(x, y, z - PE_SAPATA_ALT, z, PE_SAPATA_DIAM).union(gerar_haste_pe(x, y, z))


def gerar_pes_impressao():
    d = PE_SAPATA_DIAM + 5.0
    pes = None
    for i, j in itertools.product((0, 1), (0, 1)):
        p = gerar_pe(i * d, j * d)
        pes = p if pes is None else pes.union(p)
    return pes


def contorno_fundo(recuo=0.0):
    """Contorno do fundo (x0, x1, y0, y1, raio da frente, raio de trás), recuado."""
    rf, rt = raios_canto()
    return X0 + recuo, X1 - recuo, Y0 + recuo, Y1 - recuo, max(rf - recuo, 0.5), max(rt - recuo, 0.5)


def furos_tapete():
    """Furos do tapete: cabeças dos parafusos por baixo (abrir o case sem
    tirar o tapete)."""
    if PARAFUSOS_BAIXO:
        return [(x, y, REBAIXO_CABECA_BAIXO[0] + 2.0) for x, y in RESSALTOS]
    return []


def gerar_tapete(montado=True):
    """Tapete de TPU 85A com o contorno do fundo e as 4 hastes dos pés."""
    x0, x1, y0, y1, rf, rt = contorno_fundo(CHANFRO_BASE + TAPETE_RECUO)
    z0 = -FUNDO - TAPETE_ESP
    t = caixa_raios(x0, x1, y0, y1, z0, -FUNDO, rf, rt)
    for x, y, d in furos_tapete():
        t = t.cut(cilindro(x, y, z0 - 1, 1, d))
    for x, y in posicoes_pes():
        t = t.union(gerar_haste_pe(x, y, -FUNDO, PE_REBAIXO[1]))
    if montado:
        return t
    return t.translate((0, 0, -z0))


def pes_montados():
    if TAPETE_ATIVO:
        return gerar_tapete()
    pes = None
    for x, y in posicoes_pes():
        p = gerar_pe(x, y, montado=True)
        pes = p if pes is None else pes.union(p)
    return pes


def apoio_na_mesa(cg_xy) -> dict:
    """Área de contato com a mesa e distância do centro de gravidade aos pés
    e à borda do polígono de apoio (margem contra tombar)."""
    pes = posicoes_pes()
    if TAPETE_ATIVO:
        x0, x1, y0, y1, rf, rt = contorno_fundo(CHANFRO_BASE + TAPETE_RECUO)
        area = (x1 - x0) * (y1 - y0) - (4 - math.pi) * (rf ** 2 + rt ** 2) / 2
        area -= sum(math.pi * d * d / 4 for _, _, d in furos_tapete())
        poligono = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
        material = f"TPU 85A, tapete de {TAPETE_ESP:g} mm"
    else:
        area = 4 * math.pi * PE_SAPATA_DIAM ** 2 / 4
        poligono = [pes[0], pes[1], pes[3], pes[2]]
        material = "TPU 95A, 4 pés (ou PU adesivo nos rebaixos)"
    cx, cy = cg_xy

    def d_seg(p, a, b):
        ax, ay = a; bx, by = b
        t = max(0.0, min(1.0, ((p[0] - ax) * (bx - ax) + (p[1] - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)))
        return math.dist(p, (ax + t * (bx - ax), ay + t * (by - ay)))
    margem = min(d_seg((cx, cy), poligono[i], poligono[(i + 1) % 4]) for i in range(4))
    return {"material": material, "area_de_contato_mm2": round(area),
            "pes_mm": [[round(x, 1), round(y, 1)] for x, y in pes],
            "distancia_do_cg_a_cada_pe_mm": [round(math.dist((cx, cy), p), 1) for p in pes],
            "margem_do_cg_ate_a_borda_do_apoio_mm": round(margem, 1),
            "atrito_referencia": ATRITO_REFERENCIA,
            "obs": "CG com o lastro máximo; o atrito do TPU 95A citado (0,70–0,80) não tem método de teste publicado"}


# ---- USB-C de painel ---------------------------------------------------------

def abertura_painel():
    larg = PAINEL_USB_PARAFUSOS - PARAFUSO_FOLGA - 2 * PAREDE
    return larg, ABERTURA_USB[1]


FOLGA_ABRACADEIRA = 0.4                 # no túnel da abraçadeira (0.3–0.5)


def gerar_alivio():
    """Coluna no fundo com túnel para a abraçadeira, logo atrás do conector:
    o cabo apoia no topo e a abraçadeira passa pelo túnel."""
    xc, y = XI0 + ALIVIO_DIST, PAINEL_USB_Y
    tl, te = ABRACADEIRA_LARG + FOLGA_ABRACADEIRA, ABRACADEIRA_ESP + FOLGA_ABRACADEIRA
    h = Z_USB - abertura_painel()[1] / 2
    meio = tl / 2 + PAREDE
    col = caixa(xc - meio, xc + meio, y - ALIVIO_COMPR / 2, y + ALIVIO_COMPR / 2, -0.5, h)
    registrar_furo_h("túnel da abraçadeira", "retangular (ponte curta)", [round(tl, 1), round(te, 1)])
    return col.cut(caixa(xc - tl / 2, xc + tl / 2, y - ALIVIO_COMPR, y + ALIVIO_COMPR,
                         h - PAREDE - te, h - PAREDE))


# ---- acrílico ------------------------------------------------------------------

def aba_sobre_acrilico() -> bool:
    """Arcade stick com acrílico: no Vewlix não sobra ponte entre furos do
    tamanho da aba, então o acrílico tem o furo do botão, a aba apoia nele e a
    trava pega tampo + acrílico (como nos sticks comerciais)."""
    return ALAVANCA_ATIVA and ACRILICO_ATIVO


def contorno_acrilico(padrao=False):
    """Contorno do acrílico: recuado o bastante para deixar as cabeças dos
    parafusos do tampo de fora (abre o case sem tirar o acrílico). No arcade
    stick o acrílico cobre os parafusos (cabeça embutida no rebaixo) e vai até
    o chanfro: a fileira de cima fica perto da borda. padrao=True: contorno
    normal (o anel dos ímãs usa sempre ele, longe das paredes)."""
    recuo = max(PAREDE + RESSALTO_DIAM / 2 - 1.0 + CABECA_PARAFUSO / 2 + FOLGA_ACRILICO, CHANFRO_TAMPO)
    if aba_sobre_acrilico() and not padrao:
        recuo = CHANFRO_TAMPO
    return X0 + recuo, X1 - recuo, Y0 + recuo, Y1 - recuo


def chapa_tampo(nome=None) -> float:
    """Chapa impressa que sobra sobre o rebaixo das travas (nos botões com a
    proteção, a arruela dela completa a chapa)."""
    if protegido(nome):
        return ESPESSURA_TRAVA_COM_PROTECAO - PROTECAO_ARRUELA
    return ESPESSURA_TRAVA_COM_ACRILICO - ACRILICO_ESP if aba_sobre_acrilico() else ESPESSURA_TRAVA


def z_aba() -> float:
    """Altura onde a aba dos botões apoia."""
    return Z_TOPO + (ACRILICO_ESP if aba_sobre_acrilico() else 0.0)


def z_aba_botao(nome) -> float:
    return z_aba() + (PROTECAO_ARRUELA if protegido(nome) else 0.0)


def furo_acrilico(t: int) -> float:
    if aba_sobre_acrilico():
        return BOTAO[t]["furo"] + FOLGA_FURO_BOTAO
    return BOTAO[t]["aba"] + FOLGA_ACRILICO


def furos_acrilico() -> dict:
    """nome -> (x, y, diâmetro) de cada furo do acrílico: os botões e, no
    arcade stick, a haste (os parafusos da alavanca ficam embaixo dele)."""
    f = {n: (bx, by, furo_acrilico(t)) for n, (bx, by, t) in BOTOES.items()}
    if ALAVANCA_ATIVA:
        f["alavanca"] = (*ALAVANCA, JLF_FURO_HASTE + FOLGA_ACRILICO)
    return f


def areas_sob_tampo() -> list:
    """Retângulos (x0, x1, y0, y1) encostados por baixo do tampo: placa da
    alavanca e módulo do display. Bossas e emendas ficam longe deles."""
    r = []
    if ALAVANCA_ATIVA:
        lx, ly = ALAVANCA
        w = max(JLF_CORPO[0], JLF_PLACA[0]) / 2 + JLF_FOLGA
        h = max(JLF_CORPO[1], JLF_PLACA[1]) / 2 + JLF_FOLGA
        r.append((lx - w, lx + w, ly - h, ly + h))
    if OLED_ATIVO:
        cx, cy = OLED_CENTRO
        w, h = OLED_PCB[0] / 2 + OLED_FOLGA, OLED_PCB[1] / 2 + OLED_FOLGA
        r.append((cx - w, cx + w, cy - h, cy + h))
    x, y = posicao_led()        # tubo da guia de luz
    rt = raio_tubo_guia()
    r.append((x - rt, x + rt, y - rt, y + rt))
    return r


def dist_retangulo(p, ret) -> float:
    """Distância de um ponto a um retângulo (0 dentro dele)."""
    x0, x1, y0, y1 = ret
    return math.hypot(max(x0 - p[0], 0, p[0] - x1), max(y0 - p[1], 0, p[1] - y1))


def alojamento_ima():
    """(diâmetro, profundidade) do alojamento no tampo impresso e raio da
    bossa por baixo, que mantém PAREDE de fundo."""
    d = IMA_DIAM + FOLGA_ACRILICO
    prof = IMA_ALT + IMA_CONTRAPARTE_ESP + FOLGA_ACRILICO
    return d, prof, d / 2 + PAREDE


def posicoes_imas():
    """8 posições num anel dentro do acrílico: 4 cantos e 4 meios de lado,
    cada uma deslizada pelo anel até o ponto livre mais próximo (longe dos
    rebaixos dos botões, dos parafusos e dos outros ímãs)."""
    ax0, ax1, ay0, ay1 = contorno_acrilico(padrao=True)
    d_aloj, _, r_bossa = alojamento_ima()
    r_aloj = d_aloj / 2
    k = r_aloj + PAREDE
    x0, x1, y0, y1 = ax0 + k, ax1 - k, ay0 + k, ay1 - k
    W, H = x1 - x0, y1 - y0
    P = 2 * (W + H)

    def ponto(s):
        s %= P
        for comp, f in ((W, lambda s: (x0 + s, y0)), (H, lambda s: (x1, y0 + s)),
                        (W, lambda s: (x1 - s, y1)), (H, lambda s: (x0, y1 - s))):
            if s <= comp:
                return f(s)
            s -= comp
        return x0, y0

    def livre(p, escolhidos):
        for bx, by, t in BOTOES.values():
            lim = max(REBAIXO_DIAM[t] / 2 + r_aloj + PAREDE, envelope_raio(t) + r_bossa + NERVURA_FOLGA_BOTAO)
            if math.dist(p, (bx, by)) < lim:
                return False
        if any(dist_retangulo(p, ret) < r_bossa + PAREDE for ret in areas_sob_tampo()):
            return False
        for rx, ry in RESSALTOS:
            lim = max(CABECA_PARAFUSO / 2 + r_aloj + PAREDE, RESSALTO_DIAM / 2 + FOLGA_ENCAIXE + r_bossa)
            if math.dist(p, (rx, ry)) < lim:
                return False
        return all(math.dist(p, q) >= 2 * r_bossa + PAREDE for q in escolhidos)

    alvos = [0, W / 2, W, W + H / 2, W + H, 1.5 * W + H, 2 * W + H, 2 * W + 1.5 * H]
    escolhidos = []
    for s0 in alvos[:IMA_QTD]:
        for i in range(int(2 * P)):      # 0, +0.5, -0.5, +1, -1 ...
            ds = (i + 1) // 2 * 0.5 * (1 if i % 2 else -1)
            p = ponto(s0 + ds)
            if livre(p, escolhidos):
                escolhidos.append((round(p[0], 2), round(p[1], 2)))
                break
    return escolhidos


def gerar_acrilico():
    """Chapa de acrílico (só para conferência e visualização)."""
    ax0, ax1, ay0, ay1 = contorno_acrilico()
    placa = caixa(ax0, ax1, ay0, ay1, Z_TOPO, Z_TOPO + ACRILICO_ESP, RAIO_CANTO)
    for x, y, d in furos_acrilico().values():
        placa = placa.cut(cilindro(x, y, Z_TOPO - 1, Z_TOPO + ACRILICO_ESP + 1, d))
    return placa


# ---- peças principais --------------------------------------------------------

# =============================================================================
# 4. Peças
# =============================================================================


def gerar_base(usb_painel=False):
    rf, rt = raios_canto()
    base = caixa_raios(X0, X1, Y0, Y1, -FUNDO, ALTURA_INTERNA, rf, rt).faces("<Z").chamfer(CHANFRO_BASE)
    base = base.cut(caixa_raios(XI0, XI1, YI0, YI1, 0, ALTURA_INTERNA + 1, rf - PAREDE, rt - PAREDE))
    # Ressaltos unidos de uma vez: unir um a um, alternando com os furos, fez o
    # OpenCASCADE encher o interior da base no arcade stick com acrílico.
    if PARAFUSOS_BAIXO:
        # ressalto baixo sob o pilar do tampo; parafuso entra por baixo, num rebaixo do fundo
        zj = z_junta_pilar()
        base = base.union(uniao(cilindro(x, y, -0.5, zj, RESSALTO_BAIXO_D) for x, y in RESSALTOS))
        base = base.cut(uniao(cilindro(x, y, -FUNDO - 1, zj + 1, PARAFUSO_FOLGA) for x, y in RESSALTOS))
        base = base.cut(uniao(cilindro(x, y, -FUNDO - 1, -FUNDO + REBAIXO_CABECA_BAIXO[1], REBAIXO_CABECA_BAIXO[0])
                              for x, y in RESSALTOS))
    else:
        base = base.union(uniao(cilindro(x, y, 0, ALTURA_INTERNA, RESSALTO_DIAM) for x, y in RESSALTOS))
        base = base.cut(uniao(cilindro(x, y, ALTURA_INTERNA - INSERTO_COMPR - 1, ALTURA_INTERNA + 1, INSERTO_FURO)
                              for x, y in RESSALTOS))
    if CARRIER_V2:   # M3 x 8 auto-atarraxante
        z_guia, furo = max(-FUNDO + 1.0, SUPORTE_PCB_ALT + ADAPT_T - FURO_GUIA_PROF - 0.5), FURO_GUIA_M3
    else:            # M2 x 6 auto-atarraxante
        z_guia, furo = max(-FUNDO + 1.0, min(1.0, SUPORTE_PCB_ALT + ADAPT_T - FURO_GUIA_M2_PROF)), FURO_GUIA_M2
    for xl, yl in ADAPT_FUROS:
        x, y = adapt_para_caso(xl, yl)
        base = base.union(cilindro(x, y, 0, SUPORTE_PCB_ALT, SUPORTE_PCB_DIAM))
        base = base.cut(cilindro(x, y, z_guia, SUPORTE_PCB_ALT + 1, furo))
    if usb_painel:
        # Conector de painel na parede esquerda: abertura + 2 furos M3, e a
        # coluna do alívio de tensão logo atrás. A parede das portas fica fechada.
        larg, alt = abertura_painel()
        y = PAINEL_USB_Y
        base = base.cut(caixa(X0 - 1, XI0 + 1, y - larg / 2, y + larg / 2, Z_USB - alt / 2, Z_USB + alt / 2))
        registrar_furo_h("abertura do USB de painel", "retangular (ponte)", [round(larg, 1), alt])
        for s in (-1, 1):
            base = base.cut(furo_gota("x", X0 - 1, y + s * PAINEL_USB_PARAFUSOS / 2, Z_USB, PAREDE + 2,
                                      PARAFUSO_FOLGA, f"parafuso M3 do USB de painel ({'+' if s > 0 else '-'})"))
        base = base.union(gerar_alivio())
    elif CARRIER_V2:
        # Abertura do USB-C da carrier na parede da frente
        xu = adapt_para_caso(USB_U, 0)[0]
        larg, alt = ABERTURA_USB
        base = base.cut(caixa(xu - larg / 2, xu + larg / 2, Y0 - 1, YI0 + 1, Z_USB - alt / 2, Z_USB + alt / 2))
        registrar_furo_h("abertura do USB-C da carrier", "retangular (ponte)", [larg, alt])
        if jacks_placa_na_frente():
            # Jacks J30–J32 na borda do USB-C: uma abertura só na parede da
            # frente (a capa do plugue passa; o passo de 9 mm não deixa ponte
            # entre furos redondos)
            x0j, x1j, z0j, z1j = abertura_jacks_placa()
            base = base.cut(caixa(x0j, x1j, Y0 - 1, YI0 + 1, z0j, z1j))
            registrar_furo_h("abertura dos jacks da carrier", "retangular (ponte)",
                             [round(x1j - x0j, 1), round(z1j - z0j, 1)])
    else:
        # Abertura única para as duas portas USB-C da DevKit (UART e USB), na parede esquerda
        ys = [adapt_para_caso(0, DEVKIT_Y0_LOCAL + u)[1] for u in USB_Y_DEVKIT]
        larg, alt = ABERTURA_USB
        base = base.cut(caixa(X0 - 1, XI0 + 1, min(ys) - larg / 2, max(ys) + larg / 2,
                              Z_USB - alt / 2, Z_USB + alt / 2))
        registrar_furo_h("abertura das portas USB-C", "retangular (ponte)", [round(max(ys) - min(ys) + larg, 1), alt])
    # Molduras do lastro sobre o fundo (o fundo continua inteiro)
    h = LASTRO_ESP_MAX + LASTRO_FOLGA
    for cx0, cx1, cy0, cy1 in cavidades_lastro():
        moldura = caixa(cx0 - PAREDE, cx1 + PAREDE, cy0 - PAREDE, cy1 + PAREDE, -0.5, h)
        base = base.union(moldura.cut(caixa(cx0, cx1, cy0, cy1, 0, h + 1)))
    # Pés: rebaixo raso da sapata, furo da haste e ressalto por dentro
    pes = posicoes_pes()
    base = base.union(uniao(cilindro(x, y, -0.5, PE_RESSALTO[1], PE_RESSALTO[0]) for x, y in pes))
    base = base.cut(uniao(cilindro(x, y, -FUNDO - 1, -FUNDO + PE_REBAIXO[1], PE_REBAIXO[0]) for x, y in pes))
    base = base.cut(uniao(cilindro(x, y, -FUNDO - 1, PE_RESSALTO[1] + 1, PE_FURO) for x, y in pes))
    if ALAVANCA_ATIVA:
        base = alcapao_na_base(base)
    if CHAVE_ATIVA:
        base = chave_na_base(base)
    if JACKS_N > 0:
        base = jacks_na_base(base)
    if APOIO_ATIVO:
        base = imas_apoio_na_base(base)
    return base


def gerar_nervuras(z0n):
    e = NERVURA_ESP
    nerv = None
    lin = linhas_nervura()
    for chave in ("horizontais", "verticais"):
        for c, trechos in lin[chave][2]:
            for u0, u1 in trechos:
                n = (caixa(u0, u1, c - e / 2, c + e / 2, z0n, Z_TAMPO_BAIXO) if chave == "horizontais"
                     else caixa(c - e / 2, c + e / 2, u0, u1, z0n, Z_TAMPO_BAIXO))
                nerv = n if nerv is None else nerv.union(n)
    return nerv


def gerar_pilares():
    """Pilares do tampo (--parafusos-por-baixo), da ponta até dentro da chapa."""
    z0 = z_junta_pilar() + PILAR_FOLGA_JUNTA
    return uniao(cilindro(x, y, z0, Z_TAMPO_BAIXO + 0.5, PILAR_D) for x, y in RESSALTOS)


def cunha_bisel():
    """Volume tirado do tampo pelo bisel da frente: cunha ao longo da frente
    e, nas laterais, uma cunha que diminui até o chanfro normal em
    BISEL_LATERAL mm."""
    h, v = CHANFRO_FRENTE
    c = CHANFRO_TAMPO
    e = 1.0
    perfil = [(Y0 - e, Z_TOPO - v - v / h * e), (Y0 + h, Z_TOPO), (Y0 + h, Z_TOPO + 1), (Y0 - e, Z_TOPO + 1)]
    frente = cq.Workplane("YZ").polyline(perfil).close().extrude(X1 - X0 + 2).translate((X0 - 1, 0, 0))

    def lado(x_borda, s):
        def quad(hh, vv, y):
            pts = [(x_borda - s * e, Z_TOPO - vv - vv / hh * e), (x_borda + s * hh, Z_TOPO),
                   (x_borda + s * hh, Z_TOPO + 1), (x_borda - s * e, Z_TOPO + 1)]
            return cq.Wire.makePolygon([cq.Vector(px, y, pz) for px, pz in pts], close=True)
        sol = cq.Solid.makeLoft([quad(h, v, Y0 - e), quad(c, c, Y0 + BISEL_LATERAL)])
        return cq.Workplane("XY").add(sol)
    return frente.union(lado(X0, +1)).union(lado(X1, -1))


def gerar_tampo(acrilico=False):
    if acrilico != ACRILICO_ATIVO:
        raise SystemExit("gerar_tampo(acrilico=True) pede aplicar_acrilico() antes")
    rf, rt = raios_canto()
    tampo = caixa_raios(X0, X1, Y0, Y1, Z_TAMPO_BAIXO, Z_TOPO, rf, rt).faces(">Z").chamfer(CHANFRO_TAMPO)
    if BISEL_ATIVO:
        tampo = tampo.cut(cunha_bisel())
    # Aba que encaixa por dentro das paredes
    g = FOLGA_ENCAIXE
    ra_f, ra_t = rf - PAREDE - g, rt - PAREDE - g
    aba = caixa_raios(XI0 + g, XI1 - g, YI0 + g, YI1 - g, Z_TAMPO_BAIXO - ABA_TAMPO_ALT, Z_TAMPO_BAIXO, ra_f, ra_t)
    w = ABA_TAMPO_LARG
    aba = aba.cut(caixa_raios(XI0 + g + w, XI1 - g - w, YI0 + g + w, YI1 - g - w,
                              Z_TAMPO_BAIXO - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO + 1, max(ra_f - w, 0.5), max(ra_t - w, 0.5)))
    # Grade de nervuras, já cortada fora do envelope dos botões e dos ressaltos
    z0n = Z_TAMPO_BAIXO - NERVURA_ALT
    livre = None
    for bx, by, t in BOTOES.values():
        c = cilindro(bx, by, z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, REBAIXO_DIAM[t] + 1.0)
        livre = c if livre is None else livre.union(c)
    if not PARAFUSOS_BAIXO:     # o ressalto alto da base sobe até o tampo
        for x, y in RESSALTOS:
            livre = livre.union(cilindro(x, y, z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, RESSALTO_DIAM + 2 * g + 1))
    nervuras = gerar_nervuras(z0n)
    if ALAVANCA_ATIVA:
        # placa da alavanca encosta no tampo: nada de aba nem nervura ali
        z_a = z0n - ABA_TAMPO_ALT - 1
        area = caixa_alavanca(JLF_PLACA[0], JLF_PLACA[1], z_a, Z_TAMPO_BAIXO, JLF_FOLGA + 1.0).union(
            caixa_alavanca(JLF_CORPO[0], JLF_CORPO[1], z_a, Z_TAMPO_BAIXO, JLF_FOLGA + 1.0))
        livre = livre.union(area)
        nervuras = nervuras.cut(area)
    if OLED_ATIVO:
        # o módulo encosta no tampo: nada de aba nem nervura ali
        area = caixa_oled(OLED_PCB[0], OLED_PCB[1], z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, 0.0, OLED_FOLGA + 1.0)
        livre = livre.union(area)
        nervuras = nervuras.cut(area)
    tampo = tampo.union(aba.cut(livre)).union(nervuras)
    if PARAFUSOS_BAIXO:
        tampo = tampo.union(gerar_pilares())
    # Tubo da guia de luz do LED de status, até GUIA_TUBO_ACIMA_ELETRONICA acima da eletrônica
    xl, yl = posicao_led()
    tampo = tampo.union(cilindro(xl, yl, z_tubo_guia(), Z_TAMPO_BAIXO + 0.5, 2 * raio_tubo_guia()))
    d_ima, prof_ima, r_bossa = alojamento_ima()
    imas = posicoes_imas() if acrilico else []
    for x, y in imas:
        tampo = tampo.union(cilindro(x, y, Z_TOPO - prof_ima - PAREDE, Z_TAMPO_BAIXO + 0.5, 2 * r_bossa))
    # Furos dos botões e rebaixo das travas (deixa chapa_tampo() de chapa)
    for nome, (bx, by, t) in BOTOES.items():
        tampo = tampo.cut(cilindro(bx, by, z0n - 1, Z_TOPO + 1, BOTAO[t]["furo"] + FOLGA_FURO_BOTAO))
        tampo = tampo.cut(cilindro(bx, by, z0n - 1, Z_TOPO - chapa_tampo(nome), REBAIXO_DIAM[t]))
    if PARAFUSOS_BAIXO:         # inserto na ponta de cada pilar (face de cima lisa)
        z_ins = z_junta_pilar() + PILAR_FOLGA_JUNTA
        for x, y in RESSALTOS:
            tampo = tampo.cut(cilindro(x, y, z_ins - 1, z_ins + INSERTO_COMPR + 1, INSERTO_FURO))
    else:
        for x, y in RESSALTOS:
            tampo = tampo.cut(cilindro(x, y, z0n - 1, Z_TOPO + 1, PARAFUSO_FOLGA))
            tampo = tampo.cut(cilindro(x, y, Z_TOPO - REBAIXO_CABECA, Z_TOPO + 1, CABECA_PARAFUSO))
    # Alojamentos dos ímãs (abertos na face de cima)
    for x, y in imas:
        tampo = tampo.cut(cilindro(x, y, Z_TOPO - prof_ima, Z_TOPO + 1, d_ima))
    if ALAVANCA_ATIVA:
        reb = rebaixo_alavanca(acrilico)
        if reb > 0:
            tampo = tampo.cut(caixa_alavanca(JLF_PLACA[0], JLF_PLACA[1], z0n - 1, Z_TAMPO_BAIXO + reb, JLF_FOLGA))
        tampo = furos_alavanca(tampo, Z_TOPO, acrilico)
    if OLED_ATIVO:
        tampo = furos_oled(tampo, Z_TOPO, Z_TAMPO_BAIXO)
    tampo = tampo.cut(cilindro(xl, yl, z_tubo_guia() - 1, Z_TOPO + 1, GUIA_LUZ_D + GUIA_LUZ_FOLGA))
    tampo = tampo.cut(cilindro(xl, yl, Z_TOPO - GUIA_LUZ_CABECA[1], Z_TOPO + 1, GUIA_LUZ_CABECA[0] + 2 * GUIA_LUZ_FOLGA))
    return tampo


def gerar_teste_encaixe():
    """Calibra furo e chapa antes de imprimir o tampo. Fileira de cima: furos
    de 24 mm com 3 folgas (24.1 / 24.3 / 24.5) e chapa de 2.5. Fileira de
    baixo: 24.3 com chapa de 2.0 e 3.0, e o furo de 30 (30.3, chapa 2.5).
    Placa lisa, sem ressalto. Imprima com a face de cima na mesa."""
    # (tamanho, x, y, furo, chapa)
    furos = [(24, 0.0, 22.0, 24.1, 2.5), (24, 32.0, 22.0, 24.3, 2.5), (24, 64.0, 22.0, 24.5, 2.5),
             (24, 0.0, -22.0, 24.3, 2.0), (24, 32.0, -22.0, 24.3, 3.0), (30, 70.0, -22.0, 30.3, 2.5)]
    p = caixa(-20, 92, -48, 46, 0, TAMPO, 3)
    for t, x, y, furo, chapa in furos:
        p = p.cut(cilindro(x, y, -1, TAMPO + 1, furo))
        p = p.cut(cilindro(x, y, -1, TAMPO - chapa, REBAIXO_DIAM[t]))
    # Furo / chapa em relevo na face de baixo, espelhado para ler por baixo
    for t, x, y, furo, chapa in furos:
        ty = 40.5 if y > 0 else -42.5
        plano = cq.Plane(origin=(x, ty, 0), xDir=(-1, 0, 0), normal=(0, 0, -1))
        p = p.union(cq.Workplane(plano).text(f"{furo:.1f}/{chapa:.1f}", 3.2, 0.6,
                                             halign="center", valign="center"))
    return p


# Peça de teste de fixação (R2-P1.17): calibra, antes de imprimir base e
# tampo, o furo do inserto, os furos-guia M2 e M3, o alojamento do ímã, a
# folga da cauda de andorinha e o furo do pé de TPU. Cada furo tem a medida
# gravada em relevo ao lado. Chapa na espessura do fundo (FUNDO), face de
# baixo na mesa. O macho da cauda é uma peça à parte (teste_fixacao_macho).
TESTE_INSERTO = (4.0, 4.1, 4.2)
TESTE_GUIA_M2 = (1.6, 1.7, 1.8)
TESTE_GUIA_M3 = (2.4, 2.5, 2.6)
TESTE_IMA_FOLGA = (0.1, 0.2, 0.3)
TESTE_DOVETAIL_FOLGA = (0.15, 0.2, 0.25)


def _rotulo(p, x, y, z, txt, tam=3.0):
    return p.union(cq.Workplane(cq.Plane(origin=(x, y, z), xDir=(1, 0, 0), normal=(0, 0, 1)))
                   .text(txt, tam, 0.6, halign="center", valign="center"))


def gerar_teste_fixacao():
    """(placa, macho da cauda de andorinha), prontos para imprimir."""
    e = FUNDO
    X_DIR = 104.0                           # borda com as fêmeas da cauda
    p = caixa(-10, X_DIR, -12, 64, 0, e, 3)
    alt = INSERTO_COMPR + 1.0 + 1.5         # ressalto: inserto + 1 mm + 1,5 de fundo
    # fileira 1: insertos M3 (ressaltos de Ø8, como os do case)
    for i, d in enumerate(TESTE_INSERTO):
        x = 14.0 * i
        p = p.union(cilindro(x, 0, e - 0.01, e + alt, RESSALTO_DIAM))
        p = p.cut(cilindro(x, 0, e + alt - INSERTO_COMPR - 1.0, e + alt + 1, d))
        p = _rotulo(p, x, -8.0, e, f"{d:.1f}")
    # furo passante M3 com o rebaixo da cabeça por baixo (--parafusos-por-baixo)
    x = 44.0
    p = p.union(cilindro(x, 0, e - 0.01, e + 4.0, RESSALTO_BAIXO_D))
    p = p.cut(cilindro(x, 0, -1, e + 5, PARAFUSO_FOLGA))
    p = p.cut(cilindro(x, 0, -1, REBAIXO_CABECA_BAIXO[1], REBAIXO_CABECA_BAIXO[0]))
    p = _rotulo(p, x, -8.0, e, "M3")
    # fileira 2: furos-guia M2 (8 mm de fundo) e M3 (10 mm)
    for i, d in enumerate(TESTE_GUIA_M2):
        x = 12.0 * i
        p = p.union(cilindro(x, 22, e - 0.01, e + 8.0, SUPORTE_PCB_DIAM))
        p = p.cut(cilindro(x, 22, e + 0.5, e + 9, d))
        p = _rotulo(p, x, 14.5, e, f"{d:.1f}")
    for i, d in enumerate(TESTE_GUIA_M3):
        x = 42.0 + 13.0 * i
        p = p.union(cilindro(x, 22, e - 0.01, e + 10.0, RESSALTO_DIAM))
        p = p.cut(cilindro(x, 22, e + 0.5, e + 11, d))
        p = _rotulo(p, x, 14.0, e, f"{d:.1f}")
    # fileira 3: alojamentos do ímã de 10 x 3 (fundo de 2 mm, como no tampo)
    prof = IMA_ALT + IMA_CONTRAPARTE_ESP + FOLGA_ACRILICO
    for i, f in enumerate(TESTE_IMA_FOLGA):
        x = 17.0 * i
        p = p.union(cilindro(x, 44, e - 0.01, e + prof - 0.4, IMA_DIAM + 4.0))
        p = p.cut(cilindro(x, 44, e - 0.4, e + prof, IMA_DIAM + f))     # fundo de 2,0 mm
        p = _rotulo(p, x, 57.5, e, f"+{f:.1f}")
    # furo do pé de TPU, igual ao do fundo (rebaixo da sapata, furo e ressalto)
    x, y = 62.0, 44.0
    p = p.union(cilindro(x, y, e - 0.01, e + PE_RESSALTO[1], PE_RESSALTO[0]))
    p = p.cut(cilindro(x, y, -1, PE_REBAIXO[1], PE_REBAIXO[0]))
    p = p.cut(cilindro(x, y, -1, e + PE_RESSALTO[1] + 1, PE_FURO))
    p = _rotulo(p, x, 57.5, e, f"pe {PE_FURO:.1f}")
    # cauda de andorinha: 3 fêmeas na borda direita, com as 3 folgas
    for i, f in enumerate(TESTE_DOVETAIL_FOLGA):
        y = 6.0 + 22.0 * i
        cauda = trapezio(0, 0, f).extrude(e + 2).translate((0, 0, -1)).rotate((0, 0, 0), (0, 0, 1), 180)
        p = p.cut(cauda.translate((X_DIR, y, 0)))
        p = _rotulo(p, X_DIR - 14.0, y, e, f"{f:.2f}", 2.6)
    macho = caixa(-16, 0.5, -9, 9, 0, e, 2).union(trapezio(0, 0).extrude(e))
    macho = _rotulo(macho, -8, 0, e, "macho", 2.6)
    return p, macho


# Tampão (R2-P2.31): fecha um furo de botão sem uso (layouts com menos
# botões ou botão retirado). Disco na face de cima, tubo que passa a chapa e
# um ressalto com fendas que trava por baixo, como a trava dos botões.
# Escolhas de projeto; imprima com o disco na mesa, em PETG.
TAMPAO_DISCO_ALT = 1.5
TAMPAO_PAREDE = 1.6
TAMPAO_TRAVA = 0.5                      # quanto o ressalto passa do furo (raio)


def gerar_tampao(t: int):
    furo = BOTAO[t]["furo"] + FOLGA_FURO_BOTAO
    r_o = furo / 2 - 0.15
    disco = min(BOTAO[t]["aba"], REBAIXO_DIAM[t]) - 0.5
    h0 = TAMPAO_DISCO_ALT
    h1 = h0 + ESPESSURA_TRAVA + 0.1     # fim do tubo, logo abaixo da chapa
    p = cilindro(0, 0, 0, h0, disco).union(cilindro(0, 0, h0 - 0.01, h1 + 1.6, 2 * r_o))
    cone = cq.Solid.makeCone(r_o + TAMPAO_TRAVA, r_o - 0.2, 1.6, cq.Vector(0, 0, h1), cq.Vector(0, 0, 1))
    p = p.union(cq.Workplane("XY").add(cone))
    p = p.cut(cilindro(0, 0, h0 - 0.5, h1 + 3, 2 * (r_o - TAMPAO_PAREDE)))
    for ang in (0, 90):
        p = p.cut(caixa(-r_o - 2, r_o + 2, -1.0, 1.0, h0 + 0.8, h1 + 3).rotate((0, 0, 0), (0, 0, 1), ang))
    return p


def info_tampao() -> dict:
    return {str(t): {"disco_mm": round(min(BOTAO[t]["aba"], REBAIXO_DIAM[t]) - 0.5, 2),
                     "tubo_mm": round(BOTAO[t]["furo"] + FOLGA_FURO_BOTAO - 0.3, 2),
                     "trava_alem_do_furo_mm": TAMPAO_TRAVA,
                     "trava_cabe_no_rebaixo": BOTAO[t]["furo"] / 2 + FOLGA_FURO_BOTAO / 2 + TAMPAO_TRAVA < REBAIXO_DIAM[t] / 2}
            for t in (24, 30)}


GRUPOS_BOTOES = {
    "direcionais": ("LEFT", "DOWN", "RIGHT", "UP"),
    "ataque": ("B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2"),
    "auxiliares": ("S1", "S2", "A1", "L3", "R3"),
}


def gerar_botoes(nomes=None):
    """Botões simplificados (aba, êmbolo, corpo) só para visualização."""
    botoes = None
    for nome, (bx, by, t) in BOTOES.items():
        if nomes is not None and nome not in nomes:
            continue
        d = BOTAO[t]
        z = z_aba_botao(nome)
        b = cilindro(bx, by, z, z + d["acima"] - 2.6, d["aba"])
        b = b.union(cilindro(bx, by, z, z + d["acima"], d["embolo"]))
        b = b.union(cilindro(bx, by, z - d["profundidade"] + 6, z, d["corpo"]))
        botoes = b if botoes is None else botoes.union(b)
    return botoes


def caixa_uv(u0, u1, v0, v1, z0, z1):
    """Caixa em coordenadas (u, v) da carrier."""
    return caixa_local(u0, u1, v0, v1, z0, z1)


def partes_eletronica() -> dict:
    """Placa de expansão e DevKit em peças separadas (cores do GLB e verificações)."""
    return partes_eletronica_v2() if CARRIER_V2 else partes_eletronica_pronta()


def partes_eletronica_pronta() -> dict:
    """Placa pronta e DevKit em peças separadas."""
    zp = Z_PCB + ADAPT_T
    x0, y0 = DEVKIT_X0_LOCAL, DEVKIT_Y0_LOCAL
    zt = Z_DEVKIT + DEVKIT_T
    p = {}
    p["placa_expansao"] = caixa_local(0, ADAPT_W, 0, ADAPT_H, Z_PCB, zp)
    p["bornes"] = uniao(caixa_local(*ADAPT_BORNES_X, b0, b1, zp, Z_PCB + ADAPT_ALTURA) for b0, b1 in ADAPT_BORNES_Y)
    p["barramentos"] = uniao(caixa_local(x0 + 0.6, x0 + 0.6 + 55.9, yr - 1.27, yr + 1.27, zp, Z_DEVKIT)
                             for yr in (y0 + (DEVKIT_W - 25.4) / 2, y0 + (DEVKIT_W + 25.4) / 2))
    p["devkit"] = caixa_local(x0, x0 + DEVKIT_L, y0, y0 + DEVKIT_W, Z_DEVKIT, zt)
    p["modulo_wroom"] = caixa_local(x0 + DEVKIT_L - 25.5, x0 + DEVKIT_COMPR_ANTENA,
                                    y0 + (DEVKIT_W - 18) / 2, y0 + (DEVKIT_W + 18) / 2, zt, zt + 3.1)
    p["portas_usb"] = uniao(caixa_local(x0 - USB_ALEM_BORDA, x0 + 7.3, y0 + u - 4.5, y0 + u + 4.5,
                                        zt, zt + 2 * ALTURA_CENTRO_USB) for u in USB_Y_DEVKIT)
    return p


def partes_eletronica_v2() -> dict:
    """Carrier v2 e DevKit em peças separadas (para as cores do GLB e para
    as verificações): placa, bornes, conector da JLF com o plugue, barra do
    OLED, USB-C da carrier, barras fêmea, DevKit e módulo."""
    zp = Z_PCB + ADAPT_T
    zt = Z_DEVKIT + DEVKIT_T
    p = {}
    p["placa_expansao"] = caixa_uv(0, ADAPT_W, 0, ADAPT_H, Z_PCB, zp)
    p["bornes"] = uniao(caixa_uv(*BORNE_CORPO_U[lado], min(v1, v2) - 1.75, max(v1, v2) + 1.75, zp, zp + BORNE_ALTURA)
                        for _, (u, v1, v2, lado) in BORNES.items())
    u0, u1, v0, v1 = NH_CORPO
    p["conector_jlf"] = caixa_uv(u0, u1, v0, v1, zp, zp + NH_ALTURA_PLUGUE)
    p["barra_oled"] = caixa_uv(EXP_U - 1.27, EXP_U + 1.27, min(EXP_V) - 1.27, max(EXP_V) + 1.27, zp, zp + EXP_ALTURA)
    w, l, h = USB_CORPO
    p["usb_c"] = caixa_uv(USB_U - w / 2, USB_U + w / 2, ADAPT_H + USB_C_ALEM_BORDA - l, ADAPT_H + USB_C_ALEM_BORDA,
                          zp, zp + h)
    p["barramentos"] = uniao(caixa_uv(u - 1.27, u + 1.27, BARRAS_V[0] - 1.27, BARRAS_V[1] + 1.27, zp, Z_DEVKIT)
                             for u in BARRAS_U)
    p["devkit"] = caixa_uv(*DEVKIT_U, *DEVKIT_V, Z_DEVKIT, zt)
    um = sum(DEVKIT_U) / 2
    p["modulo_wroom"] = caixa_uv(um - 9, um + 9, DEVKIT_V_ANTENA, DEVKIT_V_ANTENA + 25.5, zt, zt + 3.1)
    p["portas_usb"] = uniao(caixa_uv(DEVKIT_U[0] + u - 4.5, DEVKIT_U[0] + u + 4.5, DEVKIT_V[1] - 7.3,
                                     DEVKIT_V[1] + USB_DEVKIT_ALEM, zt, zt + 3.2) for u in USB_DEVKIT_U)
    p.update(partes_opcionais_v2())
    return p


def partes_opcionais_v2() -> dict:
    """Conectores opcionais da v2.1 (A-P1.8), cada um com o plugue encaixado:
    Brook 2x10 (J6), PH de 4 vias com entrada lateral para a borda v = 0
    (J8), PH da chave de trava (J7) e os jacks P2 J30–J32. Entram nas
    verificações como se estivessem montados (o pior caso)."""
    zp = Z_PCB + ADAPT_T
    p = {"brook": caixa_uv(*BROOK_CORPO, zp, zp + BROOK_ALTURA)}
    p["brook_plugue"] = caixa_uv(*corpo_brook_plugue(), zp + BROOK_ALTURA, zp + BROOK_ALTURA_PLUGUE)
    p["ph4"] = caixa_uv(*PH4_CORPO, zp, zp + PH4_ALTURA)
    p["trava_e_plugue"] = caixa_uv(*TRAVA_CORPO, zp, zp + TRAVA_ALTURA_PLUGUE)
    p["jacks_da_placa"] = uniao(caixa_uv(u - JACK_PLACA_MEIA_LARG, u + JACK_PLACA_MEIA_LARG, *JACK_PLACA_V,
                                         zp, zp + JACK_PLACA_ALTURA) for _, u in JACKS_PLACA.values())
    return p


def ph4_plugue():
    """Plugue e curva do fio do PH de 4 vias (J8): saem da boca, na borda
    v = 0 da placa, para dentro do case. Fica fora de partes_eletronica: o J8
    é opcional e o plugue cai sob o UP (vira aviso, não falha)."""
    zp = Z_PCB + ADAPT_T
    u0, u1, v0, _ = PH4_CORPO
    return caixa_uv(u0, u1, v0 - PH4_PLUGUE_ALEM, v0, zp, zp + PH4_ALTURA)


def abertura_jacks_placa() -> tuple[float, float, float, float]:
    """(x0, x1, z0, z1) da abertura dos jacks J30–J32 na parede da frente."""
    us = [u for _, u in JACKS_PLACA.values()]
    m = max(JACK_PLACA_MEIA_LARG, JACK_PLACA_CAPA / 2) + 0.5
    x0, x1 = adapt_para_caso(min(us) - m, 0)[0], adapt_para_caso(max(us) + m, 0)[0]
    z = Z_PCB + ADAPT_T + JACK_PLACA_EIXO
    h = JACK_PLACA_CAPA / 2 + 0.5
    return x0, x1, z - h, z + h


def info_conectores_v2() -> dict:
    """Relatório dos conectores opcionais da carrier no case (A-P1.8)."""
    zp = Z_PCB + ADAPT_T
    y_boca = adapt_para_caso(0, boca_jacks_placa_v())[1]
    frente = jacks_placa_na_frente()
    jacks = {ref: {"botao": b, "x_mm": round(adapt_para_caso(u, 0)[0], 1)} for ref, (b, u) in JACKS_PLACA.items()}
    return {
        "brook_j6_topo_do_plugue_mm": round(zp + BROOK_ALTURA_PLUGUE, 1),
        "ph4_j8_boca": "virada para dentro do case (borda de trás da placa)",
        "trava_j7_topo_do_plugue_mm": round(zp + TRAVA_ALTURA_PLUGUE, 1),
        "jacks_j30_j32": {
            "jacks": jacks,
            "boca_y_mm": round(y_boca, 1),
            "boca_ate_a_parede_de_tras_mm": round(YI1 - y_boca, 1),
            "boca_ate_a_parede_da_frente_mm": round(y_boca - YI0, 1),
            "acessivel_com_o_case_fechado": frente,
            "abertura_na_parede_da_frente_mm": ([round(v, 1) for v in abertura_jacks_placa()] if frente else None),
            "boca_ate_a_face_externa_mm": round(y_boca - Y0, 1) if frente else None,
            "obs": ("boca na parede da frente, numa abertura só para os três (capa do plugue até "
                    f"{JACK_PLACA_CAPA:g} mm; eixo a {JACK_PLACA_EIXO:g} mm da placa, ESTIMATIVA)".replace(".", ",") if frente else
                    "a boca fica virada para dentro do case: deixe J30–J32 sem montar e use --jacks N "
                    "(jacks de painel na parede, ligados aos bornes)")},
        "topo_da_eletronica_mm": round(Z_TOPO_ELETRONICA, 1),
    }


def gerar_visualizacao():
    """Botões e eletrônica, só para ver o conjunto."""
    botoes = gerar_botoes()
    if ALAVANCA_ATIVA:
        botoes = botoes.union(gerar_alavanca_vis())
    eletronica = None
    for peca in partes_eletronica().values():
        eletronica = peca if eletronica is None else eletronica.union(peca)
    return botoes, eletronica


# ---- case em duas metades (cauda de andorinha) ------------------------------

def trapezio(xc, yc, folga=0.0):
    """Cauda de andorinha no plano XY: pescoço na emenda (x = xc), cabeça
    DOVETAIL_COMPR à direita. Estende 1 mm para a esquerda para fundir."""
    p, c, L = DOVETAIL_PESCOCO / 2, DOVETAIL_CABECA / 2, DOVETAIL_COMPR
    pts = [(xc - 1, yc - p), (xc, yc - p), (xc + L, yc - c), (xc + L, yc + c), (xc, yc + p), (xc - 1, yc + p)]
    w = cq.Workplane("XY").polyline(pts).close()
    if folga:
        w = w.offset2D(folga, "intersection")
    return w


def faixa_emenda(xc):
    """Intervalo em x ocupado pela emenda e pelas caudas (com folga)."""
    return xc - 1 - FOLGA_DOVETAIL, xc + DOVETAIL_COMPR + FOLGA_DOVETAIL


def escolher_corte(intervalos, x_min, x_max, so_linha=False):
    """x da emenda: a faixa da emenda (ou só a linha, se so_linha; as caudas
    são posicionadas depois, longe dos obstáculos) fica a PAREDE de qualquer
    intervalo ocupado; entre os possíveis, o que deixa a maior metade menor."""
    melhor = None
    for i in range(int((x_max - x_min) * 2) + 1):
        xc = x_min + 0.5 * i
        a, b = (xc, xc) if so_linha else faixa_emenda(xc)
        if any(a - PAREDE < i1 and b + PAREDE > i0 for i0, i1 in intervalos):
            continue
        maior = max(faixa_emenda(xc)[1] - X0, X1 - xc)
        if melhor is None or maior < melhor[0] - 1e-9:
            melhor = (maior, xc)
    if melhor is None:
        raise SystemExit("não há lugar para a emenda das metades")
    return melhor[1]


def corte_tampo():
    """A emenda do tampo não pode cruzar furo de botão nem de parafuso, nem a
    área da alavanca e do display."""
    iv = [(x0, x1) for x0, x1, _, _ in areas_sob_tampo()]
    iv += [(bx - (BOTAO[t]["furo"] + FOLGA_FURO_BOTAO) / 2, bx + (BOTAO[t]["furo"] + FOLGA_FURO_BOTAO) / 2)
          for bx, by, t in BOTOES.values()]
    rp = (PILAR_D if PARAFUSOS_BAIXO else CABECA_PARAFUSO) / 2
    iv += [(x - rp, x + rp) for x, _ in RESSALTOS]
    return escolher_corte(iv, X0 + 30, X1 - 30, so_linha=True)


def corte_base(usb_painel=False):
    """A emenda da base não pode cruzar ressalto, suporte, pé, lastro, alívio,
    chave de trava nem jack."""
    iv = [(x - raio_ressalto_base(), x + raio_ressalto_base()) for x, _ in RESSALTOS]
    iv += [(adapt_para_caso(xl, 0)[0] - SUPORTE_PCB_DIAM / 2, adapt_para_caso(xl, 0)[0] + SUPORTE_PCB_DIAM / 2)
           for xl, _ in ADAPT_FUROS]
    if CARRIER_V2:
        xu = adapt_para_caso(USB_U, 0)[0]
        iv.append((xu - ABERTURA_USB[0] / 2, xu + ABERTURA_USB[0] / 2))
    iv += [(x - PE_REBAIXO[0] / 2, x + PE_REBAIXO[0] / 2) for x, _ in posicoes_pes()]
    for cx0, cx1, _, _ in cavidades_lastro():
        iv.append((cx0 - PAREDE, cx1 + PAREDE))
    if usb_painel:
        iv.append((XI0, XI0 + ALIVIO_DIST + ABRACADEIRA_LARG / 2 + PAREDE + 1))
    # A-P3.59: berço da chave de trava e jacks nas paredes (a emenda cruza as
    # paredes da frente e de trás)
    iv += [(x0, x1) for x0, x1, _, _ in zonas_parede_rets()]
    return escolher_corte(iv, X0 + 30, X1 - 30)


def ys_caudas(xc, obstaculos, retangulos=()):
    """Uma cauda por faixa de y, no ponto mais longe dos obstáculos (x, y, r)
    e dos retângulos (x0, x1, y0, y1)."""
    m = FOLGA_ENCAIXE + ABA_TAMPO_LARG + DOVETAIL_CABECA / 2 + PAREDE
    lo, hi = YI0 + m, YI1 - m
    a, b = faixa_emenda(xc)
    faixa = (hi - lo) / DOVETAIL_QTD
    ys = []
    for k in range(DOVETAIL_QTD):
        melhor, centro = None, lo + (k + 0.5) * faixa
        for i in range(int(faixa * 2) + 1):
            y = lo + k * faixa + 0.5 * i
            h = DOVETAIL_CABECA / 2 + FOLGA_DOVETAIL
            folga = min((math.dist((min(max(ox, a), b), min(max(oy, y - h), y + h)), (ox, oy)) - r
                         for ox, oy, r in obstaculos), default=99.0)
            for rx0, rx1, ry0, ry1 in retangulos:   # distância entre a cauda e o retângulo
                dx = max(rx0 - b, 0, a - rx1)
                dy = max(ry0 - (y + h), 0, (y - h) - ry1)
                folga = min(folga, math.hypot(dx, dy))
            nota = (min(folga, 5 * PAREDE), -abs(y - centro))   # longe dos obstáculos, perto do centro
            if melhor is None or nota > melhor[2]:
                melhor = (folga, y, nota)
        if melhor[0] < PAREDE:
            raise SystemExit(f"sem lugar para a cauda de andorinha {k + 1} (folga {melhor[0]:.1f} mm)")
        ys.append(round(melhor[1], 1))
    return ys


def dividir(peca, xc, ys, z0, z1):
    """Esquerda: tudo com x < xc mais as caudas; direita: x > xc menos os
    encaixes (cauda + FOLGA_DOVETAIL por lado). z0..z1: espessura das caudas."""
    bb = peca.val().BoundingBox()
    lim = (bb.ymin - 1, bb.ymax + 1, bb.zmin - 1, bb.zmax + 1)
    esq = peca.intersect(caixa(bb.xmin - 1, xc, *lim))
    dir_ = peca.intersect(caixa(xc, bb.xmax + 1, *lim))
    for y in ys:
        esq = esq.union(peca.intersect(trapezio(xc, y).extrude(z1 - z0).translate((0, 0, z0))))
        dir_ = dir_.cut(trapezio(xc, y, FOLGA_DOVETAIL).extrude(z1 - z0 + 2).translate((0, 0, z0 - 1)))
    return esq, dir_


def dividir_case(base, tampo, usb_painel=False, acrilico=False):
    xt, xb = corte_tampo(), corte_base(usb_painel)
    obs_t = [(bx, by, REBAIXO_DIAM[t] / 2) for bx, by, t in BOTOES.values()]
    obs_t += [(x, y, (PILAR_D if PARAFUSOS_BAIXO else CABECA_PARAFUSO) / 2) for x, y in RESSALTOS]
    obs_t += [(x, y, alojamento_ima()[2]) for x, y in (posicoes_imas() if acrilico else [])]
    ys_t = ys_caudas(xt, obs_t, areas_sob_tampo())
    ys_b = ys_caudas(xb, [])
    # Caudas do tampo: só na chapa (Z_TAMPO_BAIXO..Z_TOPO); da base: só no fundo.
    te, td = dividir(tampo, xt, ys_t, Z_TAMPO_BAIXO, Z_TOPO + 1)
    be, bd = dividir(base, xb, ys_b, -FUNDO - 1, 0)
    info = {"emenda_tampo_x_mm": xt, "caudas_tampo_y_mm": ys_t,
            "emenda_base_x_mm": xb, "caudas_base_y_mm": ys_b}
    return {"base_esq": be, "base_dir": bd, "tampo_esq": te, "tampo_dir": td}, info


# ---- gabarito do acrílico (DXF e SVG) ---------------------------------------

def exportar_gabarito_acrilico(pasta: pathlib.Path) -> dict:
    """DXF (camadas CORTE e MARCACAO_IMAS) e SVG, em mm, com a origem no
    canto inferior esquerdo do acrílico. Saída determinística."""
    import ezdxf

    ax0, ax1, ay0, ay1 = contorno_acrilico()
    r = RAIO_CANTO
    W, H = ax1 - ax0, ay1 - ay0
    furos = [(x - ax0, y - ay0, d / 2) for x, y, d in furos_acrilico().values()]
    imas = [(x - ax0, y - ay0, IMA_DIAM / 2) for x, y in posicoes_imas()]
    janela = None   # área visível do display: o acrílico fica inteiro; marca para recortar a arte
    if OLED_ATIVO:
        cx, cy = OLED_CENTRO[0] - ax0, OLED_CENTRO[1] + OLED_VA_DY - ay0
        w, h = OLED_VA[0] / 2 + OLED_JANELA_FOLGA, OLED_VA[1] / 2 + OLED_JANELA_FOLGA
        janela = (cx - w, cy - h, cx + w, cy + h)

    ezdxf.options.write_fixed_meta_data_for_testing = True
    doc = ezdxf.new("R2010", setup=False)
    doc.units = ezdxf.units.MM
    doc.layers.add("CORTE", color=1)
    doc.layers.add("MARCACAO_IMAS", color=5)
    if janela:
        doc.layers.add("MARCACAO_DISPLAY", color=3)
    msp = doc.modelspace()
    b = math.tan(math.radians(90) / 4)
    pts = [(r, 0, 0), (W - r, 0, b), (W, r, 0), (W, H - r, b), (W - r, H, 0), (r, H, b), (0, H - r, 0), (0, r, b)]
    msp.add_lwpolyline(pts, format="xyb", close=True, dxfattribs={"layer": "CORTE"})
    for x, y, rr in furos:
        msp.add_circle((round(x, 3), round(y, 3)), round(rr, 3), dxfattribs={"layer": "CORTE"})
    for x, y, rr in imas:
        msp.add_circle((round(x, 3), round(y, 3)), round(rr, 3), dxfattribs={"layer": "MARCACAO_IMAS"})
    if janela:
        x0, y0, x1, y1 = (round(v, 3) for v in janela)
        msp.add_lwpolyline([(x0, y0), (x1, y0), (x1, y1), (x0, y1)], close=True,
                           dxfattribs={"layer": "MARCACAO_DISPLAY"})
    doc.saveas(pasta / "gabarito_acrilico.dxf")

    m = 5.0
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W + 2 * m:.1f}mm" height="{H + 2 * m:.1f}mm" '
           f'viewBox="{-m:.1f} {-m:.1f} {W + 2 * m:.1f} {H + 2 * m:.1f}">',
           f'<!-- Acrilico {ACRILICO_ESP} mm, escala 1:1 em mm. Vermelho = corte; azul = posicao dos imas '
           f'(nao cortar)' + ('; verde = area visivel do display (recorte na arte, nao no acrilico)' if janela else '')
           + '. Gerado por case/gerar_case.py -->',
           f'<rect x="0" y="0" width="{W:.3f}" height="{H:.3f}" rx="{r}" fill="none" stroke="#ff0000" stroke-width="0.1"/>']
    for x, y, rr in furos:   # SVG tem y para baixo
        out.append(f'<circle cx="{x:.3f}" cy="{H - y:.3f}" r="{rr:.3f}" fill="none" stroke="#ff0000" stroke-width="0.1"/>')
    for x, y, rr in imas:
        out.append(f'<circle cx="{x:.3f}" cy="{H - y:.3f}" r="{rr:.3f}" fill="none" stroke="#0000ff" '
                   f'stroke-width="0.1" stroke-dasharray="1 1"/>')
    if janela:
        x0, y0, x1, y1 = janela
        out.append(f'<rect x="{x0:.3f}" y="{H - y1:.3f}" width="{x1 - x0:.3f}" height="{y1 - y0:.3f}" '
                   f'fill="none" stroke="#00a000" stroke-width="0.1" stroke-dasharray="2 1"/>')
    out.append("</svg>")
    (pasta / "gabarito_acrilico.svg").write_text("\n".join(out) + "\n")
    furos_mm = {f"{t} mm": round(furo_acrilico(t), 2) for t in sorted({t for _, _, t in BOTOES.values()})}
    if ALAVANCA_ATIVA:
        furos_mm["haste da alavanca"] = round(furos_acrilico()["alavanca"][2], 2)
    return {"contorno_mm": [round(W, 2), round(H, 2)], "raio_canto_mm": r,
            "furos": furos_mm,
            **({"janela_display_mm": [round(v, 2) for v in janela]} if janela else {}),
            "imas_no_acrilico_mm": [[round(x, 2), round(y, 2)] for x, y, _ in imas]}


# =============================================================================
# 5. Verificações (param o script com erro se algo falhar)
# =============================================================================


def vol(a, b):
    """Volume da interseção de duas peças (0 se não se tocam)."""
    try:
        return a.intersect(b).val().Volume()
    except Exception:
        return 0.0


def uniao(pecas):
    tot = None
    for p in pecas:
        tot = p if tot is None else tot.union(p)
    return tot


def envelope_sob_chapa():
    """O que cada botão ocupa abaixo da chapa da trava: diâmetro da aba
    (limite das travas abertas) ou do corpo, o maior, até abaixo das nervuras."""
    z0 = Z_TAMPO_BAIXO - NERVURA_ALT - 5
    return uniao(cilindro(bx, by, z0, Z_TOPO - chapa_tampo(n), max(BOTAO[t]["aba"], BOTAO[t]["corpo"]))
                 for n, (bx, by, t) in BOTOES.items())


def envelope_fios():
    """Coluna sob cada botão, da altura dos conectores (FOLGA_TERMINAIS abaixo
    da ponta dos terminais) até o tampo: tem que ficar livre na base."""
    return uniao(cilindro(bx, by, max(0.0, z_aba_botao(n) - BOTAO[t]["profundidade"] - FOLGA_TERMINAIS),
                          Z_TAMPO_BAIXO, BOTAO[t]["aba"])
                 for n, (bx, by, t) in BOTOES.items())


def dist_contorno(p, x0, x1, y0, y1, rf, rt) -> float:
    """Distância de um ponto (dentro) ao contorno arredondado (raio rf nas
    quinas de y0, rt nas de y1)."""
    x, y = p
    d = min(x - x0, x1 - x, y - y0, y1 - y)
    for cx, cy, r in ((x0 + rf, y0 + rf, rf), (x1 - rf, y0 + rf, rf), (x0 + rt, y1 - rt, rt), (x1 - rt, y1 - rt, rt)):
        if (x - cx) * (cx - (x0 + x1) / 2) >= 0 and (y - cy) * (cy - (y0 + y1) / 2) >= 0:
            d = min(d, r - math.dist(p, (cx, cy)))
    return d


def verificar_antena() -> tuple[dict, list]:
    """R2-P3.22: distância (em planta) da antena do módulo ao metal do case."""
    ant = ret_antena()
    falhas, dist = [], {}
    cavs = cavidades_lastro()
    dist["lastro"] = min(d_ret_ret(ant, c) for c in cavs)
    if dist["lastro"] < ANTENA_DIST_LASTRO - 1e-6:
        falhas.append(f"lastro a {dist['lastro']:.1f} mm da antena (mínimo {ANTENA_DIST_LASTRO:g})")
    peq = {"insertos": [(x, y, INSERTO_FURO / 2) for x, y in RESSALTOS]}
    if ALAVANCA_ATIVA:
        peq["insertos"] += [(x, y, INSERTO_FURO / 2) for x, y in alcapao_insertos()]
    if ACRILICO_ATIVO:
        peq["imas"] = [(x, y, IMA_DIAM / 2) for x, y in posicoes_imas()]
    if JACKS_N > 0:
        peq["jacks"] = [(*_pos_parede(p, s_), JACK_FURO / 2) for _, _, p, s_, _ in jacks_pos()]
    if CHAVE_ATIVA:
        peq["chave_de_trava"] = [(chave_trava_pos()[0], YI1 - 2, 5.0)]
    for k, lista in peq.items():
        if lista:
            dist[k] = min(dist_retangulo((x, y), ant) - r for x, y, r in lista)
            if dist[k] < ANTENA_DIST_PEQUENOS - 1e-6:
                falhas.append(f"{k} a {dist[k]:.1f} mm da antena (mínimo {ANTENA_DIST_PEQUENOS:g})")
    return {"antena_mm": [round(v, 1) for v in ant], "limite_lastro_mm": ANTENA_DIST_LASTRO,
            "limite_pecas_pequenas_mm": ANTENA_DIST_PEQUENOS,
            "distancias_mm": {k: round(v, 1) for k, v in dist.items()},
            "obs": "em planta (conservador); meça o RSSI com o case fechado (roteiro em case/README.md)"}, falhas


def _pos_parede(parede, s_):
    eixo, _, face, _ = paredes_livres()[parede]
    return (face, s_) if eixo == "y" else (s_, face)


def verificar_parafusos_baixo(tampo, base, eletronica) -> tuple[dict, list]:
    falhas = []
    zj = z_junta_pilar()
    z_cabeca = -FUNDO + REBAIXO_CABECA_BAIXO[1]
    ponta = z_cabeca + PARAFUSO_BAIXO_COMPR
    z_ins = zj + PILAR_FOLGA_JUNTA
    engate = ponta - z_ins
    if PARAFUSO_BAIXO_COMPR not in PARAFUSOS_M3_COMUNS:
        falhas.append(f"parafuso M3 x {PARAFUSO_BAIXO_COMPR:g} não é de tamanho comum")
    if not PARAFUSO_ENGATE_MIN <= engate <= INSERTO_COMPR:
        falhas.append(f"engate do parafuso no inserto de {engate:.1f} mm fora de {PARAFUSO_ENGATE_MIN}–{INSERTO_COMPR}")
    if ponta > z_ins + INSERTO_COMPR + 1.0:
        falhas.append("ponta do parafuso passa do furo do inserto")
    pilares = gerar_pilares()
    rx0, rx1, ry0, ry1 = ret_placa()
    zona_placa = caixa(rx0, rx1, ry0, ry1, Z_PCB, Z_TOPO_ELETRONICA + FOLGA_COMPONENTES)
    chk = {"pilares_x_espaco_dos_botoes": vol(pilares, envelope_fios().union(envelope_sob_chapa())),
           "pilares_x_zona_placa_e_fios": vol(pilares, zona_placa),
           "pilares_x_eletronica": vol(pilares, eletronica),
           "pilares_x_base": vol(pilares, base)}
    if OLED_ATIVO:
        chk["pilares_x_oled"] = vol(pilares, zona_oled())
    if ALAVANCA_ATIVA:
        chk["pilares_x_alavanca"] = vol(pilares, zona_alavanca())
    falhas += [f"interferência {k}: {v:.2f} mm³" for k, v in chk.items() if v > 0.01]
    d_pes = min((math.dist(r, p) - REBAIXO_CABECA_BAIXO[0] / 2 - PE_REBAIXO[0] / 2
                 for r in RESSALTOS for p in posicoes_pes()), default=99.0)
    if d_pes < 1.0:
        falhas.append(f"rebaixo da cabeça a {d_pes:.1f} mm do rebaixo de um pé")
    d_lastro = min((dist_retangulo(r, c) - RESSALTO_BAIXO_D / 2 for r in RESSALTOS for c in cavidades_lastro()),
                   default=99.0)
    if d_lastro < PAREDE:
        falhas.append(f"ressalto baixo a {d_lastro:.1f} mm de uma cavidade de lastro")
    return {"parafusos": f"{len(RESSALTOS)} x M3 x {PARAFUSO_BAIXO_COMPR:g} cabeça abaulada (ISO 7380), por baixo",
            "insertos_na_ponta_dos_pilares": len(RESSALTOS), "pilar_mm": [PILAR_D, round(Z_TAMPO_BAIXO - z_ins, 1)],
            "ressalto_da_base_mm": [RESSALTO_BAIXO_D, round(zj, 1)],
            "rebaixo_da_cabeca_mm": list(REBAIXO_CABECA_BAIXO),
            "engate_no_inserto_mm": round(engate, 2), "folga_pilar_ressalto_mm": PILAR_FOLGA_JUNTA,
            "distancia_rebaixo_cabeca_aos_pes_mm": round(d_pes, 1),
            "distancia_ressalto_ao_lastro_mm": round(d_lastro, 1),
            "interferencias_mm3": {k: round(v, 3) for k, v in chk.items()}}, falhas


def verificar_acessorios(tampo, base, botoes, eletronica) -> tuple[dict, list]:
    falhas, info = [], {}
    rx0, rx1, ry0, ry1 = ret_placa()
    zona_placa = caixa(rx0, rx1, ry0, ry1, Z_PCB, Z_TOPO_ELETRONICA + FOLGA_COMPONENTES)
    espaco = envelope_fios().union(envelope_sob_chapa())
    zonas = {}
    if CHAVE_ATIVA:
        zonas["chave"] = zona_chave()
        xc, zc = chave_trava_pos()
        info["chave_de_trava"] = {"modelo": "SS12D00 (SPDT) ou equivalente", "parede": "tras",
                                  "x_mm": round(xc, 1), "z_centro_mm": round(zc, 1),
                                  "rasgo_mm": [round(CHAVE_ALAVANCA[0] + CHAVE_CURSO + 2 * CHAVE_FOLGA, 2),
                                               round(CHAVE_ALAVANCA[1] + 2 * CHAVE_FOLGA, 2)],
                                  "rotulo": "LOCK (gravado por fora, do lado +x)", "gpio": 21,
                                  "ligacao": "comum no GND; pino do lado do rótulo no IO21 (pull-up interno)"}
    if JACKS_N > 0:
        zonas["jacks"] = zona_jacks()
        info["jacks"] = {"furo_mm": JACK_FURO, "forma": "gota", "corpo_reservado_mm": list(JACK_ZONA),
                         "tabela": tabela_jacks(),
                         "ligacao": "ponta (tip) no fio do GPIO do botão, manga (sleeve) no GND: em paralelo com o botão"}
    chk = {}
    for k, z in zonas.items():
        chk[f"{k}_x_tampo"] = vol(z, tampo)
        chk[f"{k}_x_base"] = vol(z, base)
        chk[f"{k}_x_botoes"] = vol(z, botoes)
        chk[f"{k}_x_eletronica"] = vol(z, eletronica)
        chk[f"{k}_x_zona_placa_e_fios"] = vol(z, zona_placa)
        chk[f"{k}_x_espaco_dos_botoes"] = vol(z, espaco)
        if OLED_ATIVO:
            chk[f"{k}_x_oled"] = vol(z, zona_oled())
        if ALAVANCA_ATIVA:
            chk[f"{k}_x_alavanca"] = vol(z, zona_alavanca())
    if len(zonas) == 2:
        chk["chave_x_jacks"] = vol(zonas["chave"], zonas["jacks"])
    info["interferencias_mm3"] = {k: round(v, 3) for k, v in chk.items()}
    falhas += [f"interferência {k}: {v:.2f} mm³" for k, v in chk.items() if v > 0.01]
    return info, falhas


def verificar_bisel() -> tuple[dict, list]:
    h, v = CHANFRO_FRENTE
    fim = Y0 + h
    pior = min(((by - BOTAO[t]["aba"] / 2) - fim, n) for n, (bx, by, t) in BOTOES.items())
    falhas = []
    if pior[0] < BISEL_DIST_BOTAO_MIN:
        falhas.append(f"bisel a {pior[0]:.1f} mm da aba de {pior[1]} (mínimo {BISEL_DIST_BOTAO_MIN:g})")
    if TAMPO - v < 1.0:
        falhas.append("bisel deixa menos de 1 mm de borda no tampo")
    return {"chanfro_mm": [h, v], "angulo_graus": round(math.degrees(math.atan2(v, h)), 1),
            "borda_que_sobra_mm": round(TAMPO - v, 2), "lateral_mm": BISEL_LATERAL,
            "raio_das_quinas_da_frente_mm": RAIO_FRENTE,
            "distancia_ao_botao_mais_proximo_mm": round(pior[0], 1), "botao": pior[1]}, falhas


def verificar_layout_2d() -> list:
    """Conferência rápida, só em planta, do layout em uso (para testes e para
    quem cria um layout novo): folga entre abas, distância às paredes, corpo
    dos botões fora da placa e dos fios, e se cabem os pés, os ressaltos e o
    lastro. Devolve a lista de falhas (vazia = ok); erros de geometria saem
    como SystemExit com mensagem."""
    falhas = []
    f = menor_folga_abas(BOTOES)
    if f < FOLGA_ABAS_MIN:
        falhas.append(f"folga entre abas de {f:.2f} mm (mínimo {FOLGA_ABAS_MIN})")
    for nome, (x, y, t) in BOTOES.items():
        r = REBAIXO_DIAM[t] / 2 + 1
        if not (XI0 + r < x < XI1 - r and YI0 + r < y < YI1 - r):
            falhas.append(f"{nome} perto demais da parede")
        if dist_retangulo((x, y), ret_placa()) < BOTAO[t]["corpo"] / 2 and \
                Z_TOPO - BOTAO[t]["profundidade"] < Z_TOPO_ELETRONICA + FOLGA_COMPONENTES:
            falhas.append(f"corpo de {nome} sobre a placa de expansão e os fios")
    posicoes_pes()
    if len(posicoes_ressaltos()) < 4:
        falhas.append("menos de 4 parafusos no tampo")
    cavidades_lastro()
    return falhas


def verificar_abertura_jacks_placa() -> list:
    """Abertura dos jacks da carrier na parede da frente: longe da abertura
    do USB-C, dos ressaltos, dos pés e das quinas arredondadas."""
    falhas = []
    x0, x1, z0, z1 = abertura_jacks_placa()
    xu = adapt_para_caso(USB_U, 0)[0]
    d_usb = min(abs(xu - ABERTURA_USB[0] / 2 - x1), abs(x0 - (xu + ABERTURA_USB[0] / 2)))
    if x0 < xu + ABERTURA_USB[0] / 2 and x1 > xu - ABERTURA_USB[0] / 2 or d_usb < PAREDE:
        falhas.append(f"abertura dos jacks da carrier a {d_usb:.1f} mm da do USB-C (mínimo {PAREDE:g})")
    for x, y in RESSALTOS:
        r = raio_ressalto_base() + PAREDE
        if y - r < YI0 and x0 - r < x < x1 + r:
            falhas.append(f"abertura dos jacks da carrier corta o ressalto em ({x:.1f}; {y:.1f})")
    rf, _ = raios_canto()
    if x0 < XI0 + rf or x1 > XI1 - rf:
        falhas.append("abertura dos jacks da carrier na quina arredondada da parede da frente")
    if z0 < 0.5 or z1 > ALTURA_INTERNA - 2:
        falhas.append(f"abertura dos jacks da carrier fora da parede (z de {z0:.1f} a {z1:.1f})")
    return falhas


def folgas_eletronica_tampo(tampo):
    """A-P3.58: distância vertical entre o tampo SEM o tubo da guia de luz
    (nervuras, pilares, aba) e cada parte da eletrônica, medida só sobre a
    planta de cada parte; o tubo da guia é medido à parte, sobre a DevKit.
    Devolve ({"menor", "parte", "por_parte"}, folga do tubo)."""
    xl, yl = posicao_led()
    tubo = cilindro(xl, yl, z_tubo_guia() - 1, Z_TAMPO_BAIXO + 0.01, 2 * raio_tubo_guia() + 0.02)
    rx0, rx1, ry0, ry1 = ret_placa(faixa=False)
    m = 25.0                                      # conectores e plugues que passam da borda
    sobre = tampo.cut(tubo).intersect(caixa(rx0 - m, rx1 + m, ry0 - m, ry1 + m, -FUNDO - 1, Z_TAMPO_BAIXO + 0.01))
    por_parte = {}
    for nome, peca in partes_eletronica().items():
        if peca is None:
            continue
        bb = peca.val().BoundingBox()
        pedaco = sobre.intersect(caixa(bb.xmin, bb.xmax, bb.ymin, bb.ymax, -FUNDO - 1, Z_TAMPO_BAIXO + 0.01))
        z_min = pedaco.val().BoundingBox().zmin if pedaco.solids().size() else Z_TAMPO_BAIXO
        por_parte[nome] = round(z_min - bb.zmax, 1)
    parte = min(por_parte, key=por_parte.get)
    r = raio_tubo_guia()
    ret_tubo = (xl - r, xl + r, yl - r, yl + r)
    topo_sob_tubo = max(p.val().BoundingBox().zmax for p in partes_eletronica().values()
                        if p is not None and d_ret_ret(ret_tubo, _ret_xy(p)) <= 0)
    if d_ret_ret(ret_tubo, ret_devkit()) <= 0:   # componentes da DevKit não modelados (ESTIMATIVA)
        topo_sob_tubo = max(topo_sob_tubo, Z_DEVKIT + DEVKIT_T + ALTURA_COMPONENTES_DEVKIT)
    return ({"menor": por_parte[parte], "parte": parte, "por_parte": por_parte},
            round(z_tubo_guia() - topo_sob_tubo, 1))


def _ret_xy(peca):
    bb = peca.val().BoundingBox()
    return bb.xmin, bb.xmax, bb.ymin, bb.ymax


def verificar(base, tampo, botoes, eletronica, extras=None, usb_painel=False, metades=False):
    extras = extras or {}
    relatorio, falhas = {}, []

    # Espaçamento: abas oficiais não podem se tocar (folga mínima 1 mm)
    pior = min(
        (math.dist(p[:2], q[:2]) - (BOTAO[p[2]]["aba"] + BOTAO[q[2]]["aba"]) / 2, a, b)
        for (a, p), (b, q) in itertools.combinations(BOTOES.items(), 2)
    )
    relatorio["menor_folga_entre_abas_mm"] = round(pior[0], 2)
    relatorio["par_mais_proximo"] = pior[1:]
    if pior[0] < FOLGA_ABAS_MIN:
        falhas.append(f"abas de {pior[1]} e {pior[2]} a {pior[0]:.2f} mm")
    if "LEFT" in BOTOES and "DOWN" in BOTOES:
        relatorio["passo_left_down_mm"] = round(math.dist(BOTOES["LEFT"][:2], BOTOES["DOWN"][:2]), 2)

    # Botões dentro do tampo, longe da parede
    for nome, (x, y, t) in BOTOES.items():
        r = REBAIXO_DIAM[t] / 2 + 1
        if not (XI0 + r < x < XI1 - r and YI0 + r < y < YI1 - r):
            falhas.append(f"{nome} perto demais da parede")

    # Cabe na mesa
    for nome, peca in (("base", base), ("tampo", tampo)):
        bb = peca.val().BoundingBox()
        relatorio[f"{nome}_mm"] = [round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1)]
        if (bb.xlen > MESA[0] - MARGEM_MESA or bb.ylen > MESA[1] - MARGEM_MESA) and not metades:
            falhas.append(f"{nome} não cabe na mesa {MESA}: use --duas-metades")

    # Chapa da trava e reforço do tampo
    chapa = round(z_aba() - Z_TOPO + chapa_tampo(), 2)   # o que a trava abraça (tampo, e o acrílico se a aba apoia nele)
    relatorio["tampo"] = {"espessura_mm": TAMPO, "chapa_na_trava_mm": chapa,
                          "profundidade_do_rebaixo_mm": round(TAMPO - chapa_tampo(), 2)}
    if PROTECAO_ATIVA:
        n = PROTECAO_NOMES[0]
        chapa_p = round(z_aba_botao(n) - Z_TOPO + chapa_tampo(n), 2)
        relatorio["tampo"]["chapa_na_trava_com_protecao_mm"] = chapa_p
        if not ESPESSURA_TRAVA_FAIXA[0] <= chapa_p <= ESPESSURA_TRAVA_FAIXA[1]:
            falhas.append(f"chapa da trava com a proteção {chapa_p} fora de {ESPESSURA_TRAVA_FAIXA}")
    if aba_sobre_acrilico():
        relatorio["tampo"]["aba_apoia_no_acrilico"] = True
        relatorio["tampo"]["chapa_impressa_na_trava_mm"] = round(chapa_tampo(), 2)
    if not ESPESSURA_TRAVA_FAIXA[0] <= chapa <= ESPESSURA_TRAVA_FAIXA[1]:
        falhas.append(f"chapa da trava {chapa} fora de {ESPESSURA_TRAVA_FAIXA}")
    lin = linhas_nervura()
    nerv = {}
    for chave in ("horizontais", "verticais"):
        total, passo, trechos = lin[chave]
        nerv[chave] = {"passo_mm": passo, "linhas_mm": [round(c, 1) for c, _ in trechos],
                       "comprimento_mm": round(total, 1),
                       "trechos": sum(len(t) for _, t in trechos)}
        if not NERVURA_PASSO[0] <= passo <= NERVURA_PASSO[1]:
            falhas.append(f"passo das nervuras {chave} {passo} fora de {NERVURA_PASSO}")
        if sum(1 for _, t in trechos if t) < 2:
            falhas.append(f"menos de 2 linhas de nervura {chave} com trechos úteis")
    nerv["largura_mm"], nerv["altura_mm"] = NERVURA_ESP, NERVURA_ALT
    relatorio["nervuras"] = nerv

    # Interferências 3D (volume da interseção)
    rx0, rx1, ry0, ry1 = ret_placa()
    zona_placa = caixa(rx0, rx1, ry0, ry1, Z_PCB, Z_TOPO_ELETRONICA + FOLGA_COMPONENTES)
    corpos = uniao(cilindro(bx, by, z_aba_botao(n) - BOTAO[t]["profundidade"], Z_TOPO + 1, BOTAO[t]["corpo"])
                   for n, (bx, by, t) in BOTOES.items())
    checagens = {
        "botoes_x_zona_placa_e_fios": vol(botoes, zona_placa),
        "botoes_x_base": vol(botoes, base),
        "botoes_x_tampo": vol(botoes, tampo),
        "botoes_x_eletronica": vol(botoes, eletronica),
        "eletronica_x_base": vol(eletronica, base),
        "eletronica_x_tampo": vol(eletronica, tampo),
        "tampo_x_base": vol(tampo, base),
        "base_x_zona_placa_e_fios": vol(base, zona_placa),
        "corpo_e_terminais_x_tampo": vol(corpos, tampo),
        "envelope_travas_e_corpo_x_tampo": vol(envelope_sob_chapa(), tampo),
        "espaco_dos_fios_sob_botoes_x_base": vol(envelope_fios(), base),
    }
    if CARRIER_V2:
        # nenhum botão em cima da carrier: os bornes dela ficam nas laterais e
        # o conector e a curva do fio descem até o fundo
        checagens["espaco_dos_fios_sob_botoes_x_zona_placa_e_fios"] = vol(envelope_fios(), zona_placa)
        # conectores opcionais da v2.1 fora do espaço dos botões (A-P1.8)
        checagens["eletronica_x_espaco_dos_botoes"] = vol(eletronica, envelope_fios().union(envelope_sob_chapa()))
        checagens["plugue_do_j8_x_base"] = vol(ph4_plugue(), base)
        checagens["plugue_do_j8_x_tampo"] = vol(ph4_plugue(), tampo)
    if "pes" in extras:
        checagens["pes_x_base"] = vol(extras["pes"], base)
        checagens["pes_x_espaco_dos_botoes"] = vol(extras["pes"], envelope_fios())
    # Guia de luz: o bastão não pega a eletrônica nem o tampo; o tubo não
    # entra no espaço dos botões
    guia = gerar_guia_luz()
    xl, yl = posicao_led()
    tubo = cilindro(xl, yl, z_tubo_guia(), Z_TAMPO_BAIXO, 2 * raio_tubo_guia())
    checagens["guia_de_luz_x_eletronica"] = vol(guia, eletronica)
    checagens["guia_de_luz_x_tampo"] = vol(guia, tampo)
    checagens["guia_de_luz_x_botoes"] = vol(guia.union(tubo), botoes)
    checagens["tubo_da_guia_x_espaco_dos_botoes"] = vol(tubo, envelope_fios().union(envelope_sob_chapa()))
    if "protecao" in extras:
        checagens["protecao_x_tampo"] = vol(extras["protecao"], tampo)
        checagens["protecao_x_botoes"] = vol(extras["protecao"], botoes)
    if "tampa_alcapao" in extras:
        checagens["tampa_alcapao_x_base"] = vol(extras["tampa_alcapao"], base)
        if "pes" in extras:
            checagens["tampa_alcapao_x_pes"] = vol(extras["tampa_alcapao"], extras["pes"])
    if ALAVANCA_ATIVA:
        za = zona_alavanca()
        checagens.update({
            "alavanca_x_base": vol(za, base),
            "alavanca_x_tampo": vol(za, tampo),
            "alavanca_x_zona_placa_e_fios": vol(za, zona_placa),
            "alavanca_x_espaco_dos_botoes": vol(za, envelope_fios().union(envelope_sob_chapa())),
            "alavanca_x_eletronica": vol(za, eletronica),
        })
    if OLED_ATIVO:
        zo = zona_oled()
        checagens.update({
            "oled_x_base": vol(zo, base),
            "oled_x_tampo": vol(zo, tampo),
            "oled_x_zona_placa_e_fios": vol(zo, zona_placa),
            "oled_x_espaco_dos_botoes": vol(zo, envelope_fios().union(envelope_sob_chapa())),
            "oled_x_eletronica": vol(zo, eletronica),
            "oled_x_botoes": vol(zo, botoes),
        })
        if ALAVANCA_ATIVA:
            checagens["oled_x_alavanca"] = vol(zo, zona_alavanca())
    if "acrilico" in extras:
        checagens["acrilico_x_botoes"] = vol(extras["acrilico"], botoes)
        checagens["acrilico_x_tampo"] = vol(extras["acrilico"], tampo)
    relatorio["interferencias_mm3"] = {k: round(v, 3) for k, v in checagens.items()}
    falhas += [f"interferência {k}: {v:.2f} mm³" for k, v in checagens.items() if v > 0.01]

    # Folga sob os terminais dos botões e acima da eletrônica
    fundo_terminais = min(z_aba_botao(n) - BOTAO[t]["profundidade"] for n, (*_, t) in BOTOES.items())
    relatorio["folga_terminais_ao_fundo_mm"] = round(fundo_terminais, 1)
    folga, guia_f = folgas_eletronica_tampo(tampo)
    relatorio["folga_eletronica_ao_tampo_mm"] = folga
    relatorio["folga_eletronica_ao_tubo_da_guia_mm"] = guia_f
    if fundo_terminais < FOLGA_TERMINAIS - 0.01:
        falhas.append("pouco espaço para os conectores sob os botões")
    if folga["menor"] < FOLGA_COMPONENTES:
        falhas.append(f"eletrônica a {folga['menor']} mm do tampo ({folga['parte']}; mínimo {FOLGA_COMPONENTES:g})")
    if guia_f < GUIA_TUBO_ACIMA_ELETRONICA - 0.01:
        falhas.append(f"tubo da guia de luz a {guia_f} mm da eletrônica (mínimo {GUIA_TUBO_ACIMA_ELETRONICA:g})")
    if CARRIER_V2:
        relatorio["conectores_da_carrier"] = info_conectores_v2()
        avisos = relatorio.setdefault("avisos", [])
        if jacks_placa_na_frente():
            falhas += verificar_abertura_jacks_placa()
        else:
            avisos.append("carrier v2: os jacks J30–J32 da placa ficam com a boca virada para dentro do case; "
                          "deixe-os sem montar e use --jacks N (jacks de painel ligados aos bornes)")
        v_j8 = vol(ph4_plugue(), envelope_fios().union(envelope_sob_chapa()))
        relatorio["conectores_da_carrier"]["plugue_do_j8_no_espaco_dos_botoes_mm3"] = round(v_j8, 1)
        if v_j8 > 0.01:
            sob = [n for n, (bx, by, t) in BOTOES.items()
                   if vol(ph4_plugue(), cilindro(bx, by, 0.0, Z_TAMPO_BAIXO, BOTAO[t]["aba"])) > 0.01]
            relatorio["conectores_da_carrier"]["plugue_do_j8_sob_os_botoes"] = sob
            avisos.append(f"carrier v2: o plugue do J8 (PH de 4 vias, entrada lateral para dentro do case) ocupa "
                          f"{v_j8:.0f} mm³ do espaço dos fios sob {', '.join(sob)}; se montar o J8, passe esses "
                          "fios ao lado do plugue (ou deixe o J8 sem montar: L3 e R3 também têm borne)")
    relatorio["placa_de_expansao"] = {
        "modelo": "carrier v2 do projeto (hardware/)" if CARRIER_V2 else "placa de bornes pronta (MRD076A)",
        "placa_mm": [ADAPT_W, ADAPT_H, ADAPT_T],
        "canto_no_case_mm": [round(v, 1) for v in ret_placa(faixa=False)],
        "parafusos": "4 x M3 x 8 auto-atarraxante" if CARRIER_V2 else "4 x M2 x 6 auto-atarraxante",
        "altura_dos_suportes_mm": SUPORTE_PCB_ALT}
    if CARRIER_V2:
        xu, usb_face = adapt_para_caso(USB_U, ADAPT_H + USB_C_ALEM_BORDA)
        relatorio["usb_c_da_placa"] = {"parede": "frente", "x_mm": round(xu, 1),
                                       "boca_ate_face_externa_mm": round(usb_face - Y0, 1),
                                       "z_centro_mm": round(Z_USB, 1)}
        # DevKitC-1 (fileira interna): a placa passa da borda e as portas dela
        # chegam perto da parede da frente (porta estimada igual à da YD).
        d_c1 = USB_C_ALEM_BORDA + FOLGA_USB_C - DEVKITC1_ALEM_BORDA - USB_DEVKIT_ALEM
        relatorio["usb_c_da_placa"]["portas_da_devkitc1_ate_parede_mm"] = round(d_c1, 2)
        if d_c1 < 0.2:
            falhas.append(f"portas da DevKitC-1 a {d_c1:.2f} mm da parede da frente (mínimo 0,2)")
    else:
        usb_face = adapt_para_caso(DEVKIT_X0_LOCAL - USB_ALEM_BORDA, 0)[0]
        relatorio["portas_usb_ate_face_externa_mm"] = round(usb_face - X0, 1)

    # Lastro e pés
    cavs = cavidades_lastro()
    cx0, cx1, cy0, cy1 = cavs[0]
    relatorio["lastro"] = {"cavidade_mm": [round(cx0, 1), round(cx1, 1), round(cy0, 1), round(cy1, 1)],
                           "chapa_maxima_mm": [round(cx1 - cx0 - 2 * LASTRO_FOLGA, 1),
                                               round(cy1 - cy0 - 2 * LASTRO_FOLGA, 1), LASTRO_ESP_MAX],
                           "molduras": [{"cavidade_mm": [round(v, 1) for v in c],
                                         "chapa_maxima_mm": [round(c[1] - c[0] - 2 * LASTRO_FOLGA, 1),
                                                             round(c[3] - c[2] - 2 * LASTRO_FOLGA, 1), LASTRO_ESP_MAX]}
                                        for c in cavs],
                           "altura_moldura_mm": LASTRO_ESP_MAX + LASTRO_FOLGA,
                           "fundo_sob_o_lastro_mm": FUNDO,
                           "obs": "chapa de aço (ou esferas de aço coladas com epóxi) em cada moldura"}
    for c in cavs:
        if c[1] - c[0] < LASTRO_LADO_MIN or c[3] - c[2] < LASTRO_LADO_MIN:
            falhas.append(f"cavidade do lastro pequena demais (< {LASTRO_LADO_MIN:g} mm)")
    relatorio["pes"] = {"posicoes_mm": [[round(x, 1), round(y, 1)] for x, y in posicoes_pes()],
                        "tipo": "tapete de TPU 85A" if TAPETE_ATIVO else "pés de TPU 95A com haste em cogumelo",
                        "sapata_mm": [PE_SAPATA_DIAM, PE_SAPATA_ALT], "abaixo_do_fundo_mm": pe_visivel(),
                        "rebaixo_da_sapata_mm": list(PE_REBAIXO), "furo_no_fundo_mm": PE_FURO,
                        "haste_mm": [round(PE_FURO - PE_FOLGA, 2), round(comprimento_furo_pe() + 0.1, 2)],
                        "cabeca_cogumelo_mm": list(PE_CABECA), "fenda_mm": PE_FENDA,
                        "ressalto_por_dentro_mm": list(PE_RESSALTO),
                        "trava_por_lado_mm": round((PE_CABECA[0] - PE_FURO) / 2, 2)}
    if PE_CABECA[0] - PE_FENDA > PE_FURO + 0.3:
        falhas.append("cabeça do pé não passa pelo furo nem com a fenda fechada")
    if PE_CABECA[0] <= PE_FURO:
        falhas.append("cabeça do pé não trava (menor que o furo)")
    x0f, x1f, y0f, y1f, rff, rtf = contorno_fundo(CHANFRO_BASE)
    for x, y in posicoes_pes():
        if dist_contorno((x, y), x0f, x1f, y0f, y1f, rff, rtf) < PE_SAPATA_DIAM / 2:
            falhas.append("pé sai do fundo")

    if usb_painel:
        larg, alt = abertura_painel()
        relatorio["usb_painel"] = {
            "y_mm": PAINEL_USB_Y, "z_centro_mm": round(Z_USB, 1), "abertura_mm": [round(larg, 1), alt],
            "parafusos_m3_mm": PAINEL_USB_PARAFUSOS, "furo_parafuso_mm": PARAFUSO_FOLGA,
            "tunel_abracadeira_mm": [ABRACADEIRA_LARG + FOLGA_ABRACADEIRA, ABRACADEIRA_ESP + FOLGA_ABRACADEIRA],
            "parede_interna_ate_porta_da_devkit_mm": round(adapt_para_caso(DEVKIT_X0_LOCAL - USB_ALEM_BORDA, 0)[0] - XI0, 1)}
        if larg < 5:
            falhas.append("abertura do conector de painel estreita demais")

    if "acrilico" in extras:
        ax0, ax1, ay0, ay1 = contorno_acrilico()
        fa = furos_acrilico()
        ponte = min((math.dist(p[:2], q[:2]) - (p[2] + q[2]) / 2, a, b)
                    for (a, p), (b, q) in itertools.combinations(fa.items(), 2))
        borda = min(min(x - ax0, ax1 - x, y - ay0, ay1 - y) - d / 2 for x, y, d in fa.values())
        imas = posicoes_imas()
        d_ima, prof_ima, r_bossa = alojamento_ima()
        relatorio["acrilico"] = {
            "espessura_mm": ACRILICO_ESP, "contorno_mm": [round(ax1 - ax0, 1), round(ay1 - ay0, 1)],
            "menor_ponte_entre_furos_mm": round(ponte[0], 2), "par": ponte[1:],
            "menor_borda_mm": round(borda, 2), "imas": len(imas),
            "alojamento_ima_mm": [d_ima, round(prof_ima, 2)],
            "fundo_do_alojamento_mm": PAREDE,
            "posicoes_imas_mm": [list(p) for p in imas],
            "altura_total_com_acrilico_mm": round(FUNDO + ALTURA_INTERNA + TAMPO + ACRILICO_ESP, 1)}
        if len(imas) != IMA_QTD:
            falhas.append(f"só {len(imas)} de {IMA_QTD} ímãs couberam")
        if ponte[0] < ACRILICO_PONTE_MIN:
            falhas.append(f"ponte de acrílico de {ponte[0]:.2f} mm entre {ponte[1]} e {ponte[2]}")
        if borda < PAREDE:
            falhas.append("furo do acrílico perto demais da borda")

    # Guia de luz do LED de status
    xl, yl = posicao_led()
    dev = ret_devkit()
    relatorio["guia_de_luz"] = {
        "led_na_devkit_mm": [round(LED_DEVKIT[0], 2), round(LED_DEVKIT[1], 2)],
        "posicao_no_case_mm": [round(xl, 1), round(yl, 1)],
        "bastao_mm": [GUIA_LUZ_D, comprimento_guia_luz()], "cabeca_mm": list(GUIA_LUZ_CABECA),
        "furo_no_tampo_mm": round(GUIA_LUZ_D + GUIA_LUZ_FOLGA, 2),
        "ponta_acima_do_led_mm": GUIA_LUZ_ACIMA_LED,
        "tubo_ate_mm": round(z_tubo_guia(), 1), "led_mm": round(z_led(), 1)}
    if dist_retangulo((xl, yl), dev) > 0:
        falhas.append("guia de luz fora da DevKit")

    if BANDEIRA_ATIVA:
        relatorio["terminal_bandeira"], f = verificar_bandeira()
        falhas += f
    if PROTECAO_ATIVA:
        relatorio["protecao_aux"], f = verificar_protecao()
        falhas += f
    if ALAVANCA_ATIVA:
        am = round(altura_montagem(), 1)
        relatorio["altura_montagem_mm"] = am
        relatorio["altura_montagem_faixa_mm"] = list(ALTURA_MONTAGEM_FAIXA)
        if not ALTURA_MONTAGEM_FAIXA[0] <= am <= ALTURA_MONTAGEM_FAIXA[1]:
            relatorio.setdefault("avisos", []).append(
                f"altura de montagem (painel até a base da bola) de {am} mm, fora de {ALTURA_MONTAGEM_FAIXA[0]:g}–"
                f"{ALTURA_MONTAGEM_FAIXA[1]:g} mm (slagcoin: 23–24). Confira com a régua do gabarito_alavanca; "
                "para baixar a bola use uma haste mais curta (ou mais chapa acima da placa, até JLF_PAINEL_MAX)")
        if "tampa_alcapao" in extras:
            relatorio["alcapao"], f = verificar_alcapao(base, extras["tampa_alcapao"])
            falhas += f

    relatorio["ressaltos"] = [[round(x, 1), round(y, 1)] for x, y in RESSALTOS]
    relatorio["altura_total_mm"] = round(FUNDO + ALTURA_INTERNA + TAMPO, 1)
    relatorio["altura_total_com_pes_mm"] = round(FUNDO + ALTURA_INTERNA + TAMPO + pe_visivel(), 1)
    relatorio["furos_horizontais"] = dict(sorted(FUROS_HORIZONTAIS.items()))
    redondos = [n for n, f in FUROS_HORIZONTAIS.items() if f["forma"] == "redondo"]
    if redondos:
        falhas.append(f"furos horizontais redondos (use furo_gota): {redondos}")
    relatorio["antena"], f = verificar_antena()
    falhas += f
    if PARAFUSOS_BAIXO:
        relatorio["parafusos_por_baixo"], f = verificar_parafusos_baixo(tampo, base, eletronica)
        falhas += f
    if CHAVE_ATIVA or JACKS_N > 0:
        relatorio["acessorios_na_parede"], f = verificar_acessorios(tampo, base, botoes, eletronica)
        falhas += f
    if BISEL_ATIVO:
        relatorio["bisel_frente"], f = verificar_bisel()
        falhas += f
    relatorio["centro_usb_acima_do_fundo_mm"] = round(Z_USB, 1)
    return relatorio, falhas


# ---- massa e centro de gravidade (estimativa) ----------------------------------
# Densidades: PETG 1,27 g/cm³ (datasheets M.G. Chemicals e Push Plastic;
# outros fabricantes dão 1,23–1,25), TPU 95A 1,21, acrílico 1,19, aço 7,85,
# ímã NdFeB 7,5. HIPÓTESE de impressão (a mesma das recomendações): casca de
# 1,6 mm (4 perímetros de 0,4 mm; topo e fundo com 8 camadas de 0,2 mm) e 25 %
# de preenchimento; pés de TPU e guia de luz a 100 %. Massas de terceiros:
# Sanwa OBSF-30 ~10 g e OBSF-24 ~7,4 g (Focus Attack/Newegg, SECUNDÁRIO);
# JLF-TP-8YT de 159 a 280 g conforme a loja (usa 200 g); o resto é
# ESTIMATIVA. Referência: Hit Box Beast Box, 1,7 kg (hitboxarcade.com; o
# 1,7 kg atribuído ao Hit Box Ultra não foi confirmado pelo fabricante).
DENSIDADE = {"PETG": 1.27, "TPU": 1.21, "acrilico": 1.19, "aco": 7.85, "ima": 7.5}
CASCA_MM, PREENCHIMENTO = 1.6, 0.25
MASSA_G = {"botao_30": 10.0, "botao_24": 7.4, "alavanca_jlf": 200.0, "devkit": 10.0,
           "placa_expansao_com_bornes": 45.0,
           # carrier v2: FR-4 120 x 88 x 1,6 (~31 g) + 17 bornes, barras e conectores
           "carrier_v2_com_bornes": 55.0, "fios": 25.0, "oled": 5.0, "inserto_m3": 0.4,
           "parafuso_m3": 0.6, "parafuso_m3x12": 0.9, "parafuso_m2_placa": 0.3, "parafuso_m3x8_placa": 0.7,
           "parafuso_m4_alavanca": 1.8}
REFERENCIA_MASSA = {"Hit Box Beast Box (hitboxarcade.com)": 1700}


def massa_impressa(peca, material="PETG", cheio=False) -> float:
    """Gramas de uma peça impressa: casca sólida + preenchimento."""
    v = peca.val().Volume() / 1000.0
    if cheio:
        return DENSIDADE[material] * v
    a = peca.val().Area() / 100.0
    casca = min(v, a * CASCA_MM / 10.0)
    return DENSIDADE[material] * (casca + PREENCHIMENTO * (v - casca))


def centro(peca):
    c = cq.Shape.centerOfMass(peca.val())
    return c.x, c.y, c.z


def estimar_massa(pecas: dict, n_parafusos_tampo: int) -> dict:
    """pecas: nome -> (peça, material, cheio). Soma com os componentes
    comprados (posição aproximada de cada um) e calcula o centro de
    gravidade, com e sem a chapa de lastro máxima."""
    itens = []    # (nome, gramas, (x, y, z))
    for nome, (p, mat, cheio) in pecas.items():
        if p is not None:
            itens.append((nome, massa_impressa(p, mat, cheio), centro(p)))
    for n, (bx, by, t) in BOTOES.items():
        itens.append((f"botao_{n}", MASSA_G[f"botao_{t}"], (bx, by, z_aba_botao(n) - BOTAO[t]["profundidade"] / 2)))
    if ALAVANCA_ATIVA:
        lx, ly = ALAVANCA
        itens.append(("alavanca_jlf", MASSA_G["alavanca_jlf"], (lx, ly, Z_TAMPO_BAIXO - JLF_CORPO[2] / 2)))
        itens.append(("parafusos_m4_alavanca", 4 * MASSA_G["parafuso_m4_alavanca"], (lx, ly, Z_TOPO)))
    cx, cy = adapt_para_caso(ADAPT_W / 2, ADAPT_H / 2)
    placa, paraf = (("carrier_v2_com_bornes", "parafuso_m3x8_placa") if CARRIER_V2
                    else ("placa_expansao_com_bornes", "parafuso_m2_placa"))
    itens.append((placa, MASSA_G[placa], (cx, cy, Z_PCB + 4)))
    itens.append(("devkit", MASSA_G["devkit"], (cx, cy, Z_DEVKIT)))
    itens.append(("parafusos_da_placa", 4 * MASSA_G[paraf], (cx, cy, Z_PCB)))
    itens.append(("fios", MASSA_G["fios"], (cx, cy + 40, Z_TAMPO_BAIXO / 2)))
    if OLED_ATIVO:
        itens.append(("oled", MASSA_G["oled"], (*OLED_CENTRO, Z_TAMPO_BAIXO - 5)))
    n_ins = n_parafusos_tampo + (4 if ALAVANCA_ATIVA else 0)
    itens.append(("insertos_m3", n_ins * MASSA_G["inserto_m3"], ((X0 + X1) / 2, (Y0 + Y1) / 2, Z_TAMPO_BAIXO)))
    g_par = MASSA_G["parafuso_m3x12"] if PARAFUSOS_BAIXO else MASSA_G["parafuso_m3"]
    z_fix = 6.0 if PARAFUSOS_BAIXO else Z_TAMPO_BAIXO
    itens.append(("parafusos_m3", n_ins * g_par, ((X0 + X1) / 2, (Y0 + Y1) / 2, z_fix)))
    if ACRILICO_ATIVO:
        ima = DENSIDADE["ima"] * math.pi * (IMA_DIAM / 20) ** 2 * IMA_ALT / 10
        itens.append(("imas", IMA_QTD * ima, ((X0 + X1) / 2, (Y0 + Y1) / 2, Z_TOPO)))
    lastro = []
    for k, (cx0, cx1, cy0, cy1) in enumerate(cavidades_lastro()):
        w, h = cx1 - cx0 - 2 * LASTRO_FOLGA, cy1 - cy0 - 2 * LASTRO_FOLGA
        lastro.append((f"lastro_aco_maximo_{k + 1}", DENSIDADE["aco"] * w * h * LASTRO_ESP_MAX / 1000,
                       ((cx0 + cx1) / 2, (cy0 + cy1) / 2, LASTRO_ESP_MAX / 2)))

    def cg(lista):
        m = sum(g for _, g, _ in lista)
        return m, [round(sum(g * c[i] for _, g, c in lista) / m, 1) for i in range(3)]
    m0, c0 = cg(itens)
    m1, c1 = cg(itens + lastro)
    meio = [round((X0 + X1) / 2, 1), round((Y0 + Y1) / 2, 1)]
    return {
        "hipotese_impressao": {"material": "PETG 1,27 g/cm³", "casca_mm": CASCA_MM,
                               "preenchimento": PREENCHIMENTO, "pes": "TPU 95A a 100 %"},
        "itens_g": {n: round(g, 1) for n, g, _ in itens + lastro},
        "total_sem_lastro_g": round(m0), "total_com_lastro_g": round(m1),
        "centro_de_gravidade_sem_lastro_mm": c0, "centro_de_gravidade_com_lastro_mm": c1,
        "centro_do_contorno_mm": meio,
        "referencia_g": REFERENCIA_MASSA,
        "obs": "estimativa: peças impressas pelo volume do modelo; componentes comprados pelas massas de "
               "MASSA_G (botões e alavanca de revendedores, o resto estimado). z a partir da face de cima do fundo.",
    }


# ---- gabarito da arte do tampo (SVG 1:1) ----------------------------------------
ARTE_SANGRIA, ARTE_ZONA_SEGURA = 3.0, 3.0


def _ret_svg(x, y, w, h, r_cima, r_baixo, attrs) -> str:
    """Retângulo arredondado do SVG; com raios diferentes, vira um path."""
    if abs(r_cima - r_baixo) < 1e-9:
        return f'<rect x="{x:.3f}" y="{y:.3f}" width="{w:.3f}" height="{h:.3f}" rx="{r_cima:.3f}" {attrs}/>'
    a, b = r_cima, r_baixo
    d = (f"M{x + a:.3f},{y:.3f} H{x + w - a:.3f} A{a:.3f},{a:.3f} 0 0 1 {x + w:.3f},{y + a:.3f} "
         f"V{y + h - b:.3f} A{b:.3f},{b:.3f} 0 0 1 {x + w - b:.3f},{y + h:.3f} H{x + b:.3f} "
         f"A{b:.3f},{b:.3f} 0 0 1 {x:.3f},{y + h - b:.3f} V{y + a:.3f} A{a:.3f},{a:.3f} 0 0 1 {x + a:.3f},{y:.3f} Z")
    return f'<path d="{d}" {attrs}/>'


def exportar_gabarito_arte(pasta: pathlib.Path) -> dict:
    """SVG 1:1 em mm da arte do tampo: linha de corte, sangria (+3 mm),
    zona segura (−3 mm), furos e janela do display. Sem acrílico, a arte vai
    na face de cima, dentro do chanfro; com acrílico, vai embaixo dele e tem o
    contorno do acrílico. Origem no canto inferior esquerdo da linha de corte."""
    acr = ACRILICO_ATIVO
    if acr:
        x0, x1, y0, y1 = contorno_acrilico()
        r = RAIO_CANTO
    else:
        x0, x1, y0, y1 = X0 + CHANFRO_TAMPO, X1 - CHANFRO_TAMPO, Y0 + CHANFRO_TAMPO, Y1 - CHANFRO_TAMPO
        r = RAIO_CANTO - CHANFRO_TAMPO
    rb = r                   # raio das quinas da frente (embaixo no SVG)
    if BISEL_ATIVO and not acr:      # a arte começa onde o bisel da frente termina
        y0 = Y0 + CHANFRO_FRENTE[0]
        rb = max(RAIO_FRENTE - CHANFRO_FRENTE[0], 0.5)
    W, H = x1 - x0, y1 - y0
    furos = [(bx, by, BOTAO[t]["furo"] + FOLGA_FURO_BOTAO, n) for n, (bx, by, t) in BOTOES.items()]
    xl, yl = posicao_led()
    furos.append((xl, yl, GUIA_LUZ_CABECA[0] + 2 * GUIA_LUZ_FOLGA, "LED"))
    if not acr and not PARAFUSOS_BAIXO:
        furos += [(x, y, CABECA_PARAFUSO, "parafuso") for x, y in RESSALTOS]
    if ALAVANCA_ATIVA:
        lx, ly = ALAVANCA
        furos.append((lx, ly, JLF_FURO_HASTE, "alavanca"))
        if not acr:
            furos += [(lx + fx, ly + fy, JLF_ESCAREADO, "parafuso M4") for fx, fy in JLF_FUROS]
    if acr:
        furos += [(x, y, IMA_DIAM + FOLGA_ACRILICO, "ima") for x, y in posicoes_imas()]
    janela = None
    if OLED_ATIVO:
        cx, cy = OLED_CENTRO[0], OLED_CENTRO[1] + OLED_VA_DY
        w, h = OLED_VA[0] / 2 + OLED_JANELA_FOLGA, OLED_VA[1] / 2 + OLED_JANELA_FOLGA
        janela = (cx - w, cy - h, cx + w, cy + h)
    # Verificação: todo furo dentro da linha de corte
    # Furos de botão, LED, haste, ímã e display têm de ficar inteiros dentro da
    # linha de corte; as cabeças dos parafusos perto da parede viram entalhe na borda.
    fora = [n for x, y, d, n in furos if not n.startswith("parafuso") and min(x - x0, x1 - x, y - y0, y1 - y) < d / 2]
    entalhes = sum(1 for x, y, d, n in furos if n.startswith("parafuso") and min(x - x0, x1 - x, y - y0, y1 - y) < d / 2)
    s, z = ARTE_SANGRIA, ARTE_ZONA_SEGURA
    m = s + 10.0

    def X(x):
        return x - x0

    def Y(y):
        return y1 - y
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W + 2 * m:.1f}mm" height="{H + 2 * m:.1f}mm" '
           f'viewBox="{-m:.1f} {-m:.1f} {W + 2 * m:.1f} {H + 2 * m:.1f}" font-family="Helvetica, Arial, sans-serif">',
           f'<!-- Gabarito da arte do tampo ({"sob o acrilico" if acr else "na face de cima"}), escala 1:1 em mm. '
           f'Preto = linha de corte e furos; vermelho tracejado = sangria de {s:g} mm (a arte vai ate ela); '
           f'azul tracejado = zona segura de {z:g} mm (texto e detalhes dentro dela)'
           + ('; verde = janela do display (recortar na arte)' if janela else '') + '. Gerado por case/gerar_case.py -->',
           _ret_svg(-s, -s, W + 2 * s, H + 2 * s, r + s, rb + s,
                    'fill="none" stroke="#e00000" stroke-width="0.25" stroke-dasharray="3 1.5"'),
           _ret_svg(0, 0, W, H, r, rb, 'fill="none" stroke="#000" stroke-width="0.25"'),
           _ret_svg(z, z, W - 2 * z, H - 2 * z, max(r - z, 0.5), max(rb - z, 0.5),
                    'fill="none" stroke="#0050d0" stroke-width="0.25" stroke-dasharray="2 1.5"')]
    for x, y, d, n in furos:
        out.append(f'<circle cx="{X(x):.3f}" cy="{Y(y):.3f}" r="{d / 2:.3f}" fill="none" stroke="#000" stroke-width="0.25"/>')
        if n in BOTOES:
            out.append(f'<text x="{X(x):.3f}" y="{Y(y) + 1.4:.3f}" font-size="4" text-anchor="middle" fill="#999">{n}</text>')
    if janela:
        a, b, c, d = janela
        out.append(f'<rect x="{X(a):.3f}" y="{Y(d):.3f}" width="{c - a:.3f}" height="{d - b:.3f}" fill="none" '
                   f'stroke="#00a000" stroke-width="0.25"/>')
    out.append(f'<text x="0" y="{H + s + 6:.1f}" font-size="4" fill="#555">{W:.1f} x {H:.1f} mm (linha de corte); '
               f'sangria {s:g} mm; zona segura {z:g} mm; furos dos botoes {BOTAO[24]["furo"] + FOLGA_FURO_BOTAO:.1f} / '
               f'{BOTAO[30]["furo"] + FOLGA_FURO_BOTAO:.1f} mm; LED = guia de luz. Imprima a 100 %.</text>')
    out.append("</svg>")
    (pasta / "gabarito_arte.svg").write_text("\n".join(out) + "\n")
    return {"arquivo": "gabarito_arte.svg", "posicao": "sob o acrílico" if acr else "face de cima do tampo",
            "linha_de_corte_mm": [round(W, 2), round(H, 2)], "raio_canto_mm": round(r, 2),
            "sangria_mm": s, "zona_segura_mm": z, "furos": len(furos),
            "janela_display": bool(janela), "parafusos_que_viram_entalhe_na_borda": entalhes,
            "furos_fora_da_linha_de_corte": fora}


def verificar_apoio(apoio, base, pes) -> tuple[dict, list]:
    """Apoio de palma: cada metade cabe na mesa, não toca a base nem os pés,
    face de cima no nível do tampo, ímãs alinhados com os da base."""
    falhas, info = [], {"metades": {}}
    for n, p in apoio:
        bb = p.val().BoundingBox()
        info["metades"][n] = [round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1)]
        if bb.xlen > MESA[0] - MARGEM_MESA or bb.ylen > MESA[1] - MARGEM_MESA:
            falhas.append(f"{n} não cabe na mesa {MESA}")
        for k, v in (("base", vol(p, base)), ("pes", vol(p, pes))):
            info.setdefault("interferencias_mm3", {})[f"{n}_x_{k}"] = round(v, 3)
            if v > 0.01:
                falhas.append(f"interferência {n} x {k}: {v:.2f} mm³")
        if len(p.solids().vals()) != 1:
            falhas.append(f"{n} não é um sólido só")
    queda = APOIO_PROF * math.tan(math.radians(APOIO_QUEDA_GRAUS))
    info.update({"profundidade_mm": APOIO_PROF, "queda_graus": APOIO_QUEDA_GRAUS,
                 "topo_atras_mm": round(Z_TOPO, 1), "topo_na_frente_mm": round(Z_TOPO - queda, 1),
                 "nivel_do_tampo_mm": round(Z_TOPO, 1), "folga_ao_case_mm": APOIO_FOLGA,
                 "imas_10x3": 2 * len(imas_apoio_pos()), "imas_x_mm": imas_apoio_pos(),
                 "ima_z_mm": round(z_ima_apoio(), 1),
                 "pes": 8, "massa_g": round(sum(massa_impressa(p) for _, p in apoio))})
    return info, falhas


def verificar_metades(base, tampo, partes: dict, info: dict):
    """Metades sem sobreposição, cada uma num sólido só, cabendo na mesa, e a
    soma dos volumes igual ao original menos as folgas dos encaixes."""
    falhas = []
    for nome, inteira in (("base", base), ("tampo", tampo)):
        esq, dir_ = partes[f"{nome}_esq"], partes[f"{nome}_dir"]
        sobrepoe = vol(esq, dir_)
        v0, v1, v2 = inteira.val().Volume(), esq.val().Volume(), dir_.val().Volume()
        perda = v0 - v1 - v2
        info[f"{nome}_sobreposicao_mm3"] = round(sobrepoe, 3)
        info[f"{nome}_volume_perdido_nas_folgas_mm3"] = round(perda, 1)
        if sobrepoe > 0.01:
            falhas.append(f"metades da {nome} se sobrepõem ({sobrepoe:.2f} mm³)")
        if not 0 <= perda < 0.02 * v0:
            falhas.append(f"volume das metades da {nome} não fecha ({perda:.1f} mm³)")
        for lado, p in (("esq", esq), ("dir", dir_)):
            n = len(p.solids().vals())
            bb = p.val().BoundingBox()
            info[f"{nome}_{lado}_mm"] = [round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1)]
            if n != 1:
                falhas.append(f"{nome}_{lado} tem {n} sólidos")
            if bb.xlen > MESA[0] - MARGEM_MESA or bb.ylen > MESA[1] - MARGEM_MESA:
                falhas.append(f"{nome}_{lado} não cabe na mesa {MESA}")
    info["mesa_minima_mm"] = round(max(max(v[0], v[1]) for k, v in info.items()
                                       if k.endswith("_esq_mm") or k.endswith("_dir_mm")) + MARGEM_MESA, 1)
    return falhas


def ler_3mf(arq):
    """Lê o 3MF direto do XML (o leitor do trimesh pede o networkx)."""
    import zipfile
    import xml.etree.ElementTree as ET

    import numpy as np
    import trimesh

    with zipfile.ZipFile(arq) as z:
        nome = next(n for n in z.namelist() if n.lower().endswith(".model"))
        raiz = ET.fromstring(z.read(nome))
    vs, fs, base = [], [], 0
    for malha in raiz.iter():
        if not malha.tag.endswith("}mesh"):
            continue
        v = [(float(e.get("x")), float(e.get("y")), float(e.get("z")))
             for e in malha.iter() if e.tag.endswith("}vertex")]
        f = [(int(e.get("v1")), int(e.get("v2")), int(e.get("v3")))
             for e in malha.iter() if e.tag.endswith("}triangle")]
        vs.append(np.array(v)); fs.append(np.array(f) + base); base += len(v)
    return trimesh.Trimesh(np.vstack(vs), np.vstack(fs), process=True)


def checar_malhas(arquivos) -> tuple[dict, list]:
    """Cada STL/3MF exportado tem que ser uma malha fechada (estanque),
    com orientação consistente e volume positivo."""
    import trimesh

    res, falhas = {}, []
    for arq in arquivos:
        m = ler_3mf(arq) if arq.suffix == ".3mf" else trimesh.load(arq, force="mesh")
        ok = bool(m.is_watertight and m.is_winding_consistent and m.volume > 0)
        res[arq.name] = "estanque" if ok else "ABERTA"
        if not ok:
            falhas.append(f"malha não estanque: {arq.name}")
    return res, falhas


# =============================================================================
# 6. Exportação
# =============================================================================


def exportar_3mf(arq_stl: pathlib.Path, arq: pathlib.Path):
    """3MF escrito a partir da malha do STL, com vértices compartilhados.
    O exportador 3MF do CadQuery grava vértices por face, que no texto da
    peça de teste não coincidem (bordas abertas), e grava a data de criação;
    este sai fechado e idêntico a cada execução."""
    import zipfile

    import trimesh

    m = trimesh.load(arq_stl, force="mesh")
    vs = "".join(f'<vertex x="{x:.6f}" y="{y:.6f}" z="{z:.6f}"/>' for x, y, z in m.vertices)
    ts = "".join(f'<triangle v1="{a}" v2="{b}" v3="{c}"/>' for a, b, c in m.faces)
    modelo = ('<?xml version="1.0" encoding="UTF-8"?>\n<model unit="millimeter" xml:lang="en-US" '
              'xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">'
              '<metadata name="Application">gerar_case.py</metadata><resources>'
              f'<object id="1" name="{arq.stem}" type="model"><mesh><vertices>{vs}</vertices>'
              f'<triangles>{ts}</triangles></mesh></object></resources><build><item objectid="1"/></build></model>')
    tipos = ('<?xml version="1.0" encoding="UTF-8"?>\n<Types xmlns="http://schemas.openxmlformats.org/package/2006/'
             'content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.'
             'relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.'
             '3dmanufacturing-3dmodel+xml"/></Types>')
    rels = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/'
            'package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel0" '
            'Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>')
    with zipfile.ZipFile(arq, "w", zipfile.ZIP_DEFLATED) as z:
        for nome, texto in (("[Content_Types].xml", tipos), ("_rels/.rels", rels), ("3D/3dmodel.model", modelo)):
            info = zipfile.ZipInfo(nome, date_time=(1980, 1, 1, 0, 0, 0))
            info.compress_type = zipfile.ZIP_DEFLATED
            z.writestr(info, texto)


def exportar(nome, peca, tol=0.05, exts=("step", "stl", "3mf"), pasta=None) -> list:
    """Exporta e devolve os arquivos de malha (para a checagem de estanqueidade)."""
    pasta = pasta or SAIDA
    malhas = []
    stl = pasta / f"{nome}.stl"
    for ext in exts:
        arq = pasta / f"{nome}.{ext}"
        if ext == "step":
            cq.exporters.export(peca, str(arq))
            fixar_data_step(arq)
        elif ext == "stl":
            cq.exporters.export(peca, str(arq), tolerance=tol, angularTolerance=0.1)
            malhas.append(arq)
        else:
            if not stl.exists() or "stl" not in exts:
                cq.exporters.export(peca, str(stl), tolerance=tol, angularTolerance=0.1)
            exportar_3mf(stl, arq)
            malhas.append(arq)
    return malhas


def renderizar(nome, partes, elev, azim, tamanho=(1100, 800), ss=2, pasta=None):
    """PNG sombreado sem placa de vídeo: rasterizador com z-buffer em numpy.
    partes = [(peça, cor_rgb)]; elev/azim em graus (câmera ortográfica)."""
    import numpy as np
    from PIL import Image

    e, a = math.radians(elev), math.radians(azim)
    d = np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])
    cima = np.array([0.0, 1.0, 0.0]) if abs(d[2]) > 0.99 else np.array([0.0, 0.0, 1.0])
    dir_ = np.cross(cima, d); dir_ /= np.linalg.norm(dir_)
    up = np.cross(d, dir_)
    luz = d + 0.6 * up + 0.3 * dir_; luz /= np.linalg.norm(luz)

    tris, cores = [], []
    for peca, cor in partes:
        verts, t = peca.val().tessellate(0.15, 0.2)
        v = np.array([(q.x, q.y, q.z) for q in verts])
        tri = v[np.array(t)]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
        k = 0.30 + 0.70 * np.abs(n @ luz)
        tris.append(tri); cores.append(np.outer(k, cor))
    tri = np.vstack(tris); cor = np.vstack(cores)

    proj = np.stack([tri @ dir_, tri @ up, tri @ d], axis=-1)
    W, H = tamanho[0] * ss, tamanho[1] * ss
    lo = proj[..., :2].reshape(-1, 2).min(0); hi = proj[..., :2].reshape(-1, 2).max(0)
    esc = 0.92 * min(W / (hi[0] - lo[0]), H / (hi[1] - lo[1]))
    cen = (lo + hi) / 2
    px = (proj[..., 0] - cen[0]) * esc + W / 2
    py = H / 2 - (proj[..., 1] - cen[1]) * esc
    pz = proj[..., 2]

    zbuf = np.full((H, W), -np.inf)
    fundo = np.linspace(0.97, 0.84, H)[:, None, None] * np.array([1.0, 1.0, 1.02])
    img = np.broadcast_to(fundo, (H, W, 3)).copy()
    for i in range(len(tri)):
        x, y, z = px[i], py[i], pz[i]
        x0, x1 = max(int(x.min()), 0), min(int(x.max()) + 1, W - 1)
        y0, y1 = max(int(y.min()), 0), min(int(y.max()) + 1, H - 1)
        if x1 < x0 or y1 < y0:
            continue
        den = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
        if abs(den) < 1e-9:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        w0 = ((y[1] - y[2]) * (gx - x[2]) + (x[2] - x[1]) * (gy - y[2])) / den
        w1 = ((y[2] - y[0]) * (gx - x[2]) + (x[0] - x[2]) * (gy - y[2])) / den
        w2 = 1 - w0 - w1
        dentro = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
        if not dentro.any():
            continue
        zz = w0 * z[0] + w1 * z[1] + w2 * z[2]
        sub = zbuf[y0:y1 + 1, x0:x1 + 1]
        m = dentro & (zz > sub)
        sub[m] = zz[m]
        img[y0:y1 + 1, x0:x1 + 1][m] = cor[i]
    im = Image.fromarray((np.clip(img, 0, 1) * 255).astype("uint8"))
    im.resize(tamanho, Image.LANCZOS).save((pasta or SAIDA) / f"{nome}.png")



# =============================================================================
# 7. Esquema de ligação (SVG), visto de cima com o tampo transparente
# =============================================================================

COR_GRUPO = {"direcionais": "#2b6cb0", "ataque": "#c53030", "auxiliares": "#b7791f"}


DIRECOES = ("UP", "DOWN", "LEFT", "RIGHT")


def ler_pinout(nomes=None) -> dict[str, int]:
    """Botão -> GPIO, lido da tabela de docs/pinout.md (fonte da verdade).
    `nomes`: quais ler (padrão: os botões do case)."""
    nomes = BOTOES if nomes is None else nomes
    import re
    texto = (AQUI.parent / "docs" / "pinout.md").read_text()
    gpio = {}
    for linha in texto.splitlines():
        cel = [c.strip() for c in linha.strip().strip("|").split("|")]
        if len(cel) >= 4 and cel[0] in nomes and re.fullmatch(r"\d+", cel[3]):
            gpio[cel[0]] = int(cel[3])
    faltam = set(nomes) - set(gpio)
    if faltam:
        raise SystemExit(f"pinout.md sem GPIO para: {sorted(faltam)}")
    return gpio


def ler_pinos_devkit(nomes=None) -> dict[str, str]:
    """Botão -> pino da DevKit ("J1-4", "J3-5"...), da 5ª coluna de docs/pinout.md."""
    nomes = BOTOES if nomes is None else nomes
    import re
    texto = (AQUI.parent / "docs" / "pinout.md").read_text()
    pinos = {}
    for linha in texto.splitlines():
        cel = [c.strip() for c in linha.strip().strip("|").split("|")]
        if len(cel) >= 5 and cel[0] in nomes and re.fullmatch(r"J\d+-\d+", cel[4]):
            pinos[cel[0]] = cel[4]
    return pinos


def svg_grupo_botao(l: dict, pino: str, conteudo: list, detalhe: str) -> list:
    """Botão do esquema como grupo interativo (R2-P2.43): id "botao-<NOME>",
    class "botao", data-botao/-gpio/-pino/-borne e um <title> com tudo; o
    configurador acende o grupo e mostra o título ao clicar."""
    titulo = f'{l["botao"]}: GPIO{l["gpio"]}, pino {pino} da DevKit, borne {l["borne"]} ({detalhe})'
    return ([f'<g id="botao-{l["botao"]}" class="botao" data-botao="{l["botao"]}" data-gpio="{l["gpio"]}" '
             f'data-pino="{pino}" data-borne="{l["borne"]}" data-grupo="{l["grupo"]}">',
             f'<title>{titulo}</title>'] + conteudo + ["</g>"])


def svg_botao(P, l) -> list:
    bx, by, t = BOTOES[l["botao"]]
    x_, y_ = P(bx, by)
    r = BOTAO[t]["aba"] / 2 * 3.2
    return [f'<circle cx="{x_:.1f}" cy="{y_:.1f}" r="{r:.1f}" fill="#ffffff" '
            f'stroke="{COR_GRUPO[l["grupo"]]}" stroke-width="3"/>',
            f'<text x="{x_:.1f}" y="{y_ - 2:.1f}" font-size="14" font-weight="bold" '
            f'text-anchor="middle" fill="#1a202c">{l["botao"]}</text>',
            f'<text x="{x_:.1f}" y="{y_ + 13:.1f}" font-size="11" text-anchor="middle" '
            f'fill="{COR_GRUPO[l["grupo"]]}">IO{l["gpio"]}</text>']


def svg_cabecalho(W, H, titulo: str) -> list:
    return [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W:.0f} {H:.0f}" '
            f'font-family="Helvetica, Arial, sans-serif" role="img" aria-labelledby="esquema-titulo">',
            f'<title id="esquema-titulo">{titulo}</title>',
            f'<rect width="{W:.0f}" height="{H:.0f}" fill="#ffffff"/>']


# ---- carrier v2 (--carrier-v2) ------------------------------------------------

def xy_pino_borne(nome: str, pino: int) -> tuple[float, float]:
    """Centro do pino 1 (sinal) ou 2 (GND) do borne do botão, no case."""
    u, v1, v2, _ = BORNES[nome]
    return adapt_para_caso(u, v1 if pino == 1 else v2)


def entrada_borne(nome: str, pino: int) -> tuple[float, float, float, int]:
    """(x, y, z, sentido em x) da entrada do fio no borne: na face do corpo
    virada para a borda da placa (sentido -1 = para a esquerda)."""
    u, v1, v2, lado = BORNES[nome]
    uf = BORNE_CORPO_U[lado][0 if lado < 0 else 1]
    x, y = adapt_para_caso(uf, v1 if pino == 1 else v2)
    return x, y, Z_PCB + ADAPT_T + 3.2, lado


def tabela_ligacao_v2() -> list[dict]:
    gpio = ler_pinout()
    grupo = {n: g for g, nomes in GRUPOS_BOTOES.items() for n in nomes}
    linhas = []
    for nome in BOTOES:
        _, _, _, lado = BORNES[nome]
        coluna = BORNES_ESQ if lado < 0 else BORNES_DIR
        linhas.append(dict(botao=nome, gpio=gpio[nome], borne=nome,
                           fileira="esquerda" if lado < 0 else "direita",
                           posicao=list(coluna).index(nome) + 1, grupo=grupo[nome]))
    return linhas


def gerar_esquema_svg_v2(destino: pathlib.Path):
    esc, mg, mg_esq = 3.2, 30.0, 60.0
    W = (X1 - X0) * esc + mg + mg_esq
    H = (Y1 - Y0) * esc + 2 * mg + 120

    def P(x, y):
        return (x - X0) * esc + mg_esq, (Y1 - y) * esc + mg

    def rect(x0, y0, x1, y1, **kw):
        (a, b), (c, d) = P(x0, y1), P(x1, y0)
        attrs = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
        return f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" {attrs}/>'

    def ruv(u0, u1, v0, v1, **kw):
        (a, b), (c, d) = adapt_para_caso(u0, v0), adapt_para_caso(u1, v1)
        return rect(min(a, c), min(b, d), max(a, c), max(b, d), **kw)

    out = svg_cabecalho(W, H, "Esquema de ligação com a placa de expansão v2: cada botão no seu borne de 2 vias")
    out.append(rect(X0, Y0, X1, Y1, rx=RAIO_CANTO * esc, fill="#f4f5f7", stroke="#4a5568", stroke_width=2))
    a, b = P(X0, Y1 - 3)
    out.append(f'<text x="{a + 8:.0f}" y="{b + 16:.0f}" font-size="13" fill="#4a5568">'
               f'Vista de cima, tampo transparente — frente do controle embaixo</text>')
    # carrier, DevKit, conectores
    out.append(ruv(0, ADAPT_W, 0, ADAPT_H, rx=3 * esc, fill="#1f2328", stroke="#000"))
    out.append(ruv(*DEVKIT_U, *DEVKIT_V, rx=3, fill="#2d3748", stroke="#718096"))
    um = sum(DEVKIT_U) / 2
    out.append(ruv(um - 9, um + 9, DEVKIT_V_ANTENA, DEVKIT_V_ANTENA + 25.5, fill="#a0aec0", stroke="#4a5568"))
    cx, cy = P(*adapt_para_caso(um, 62))
    out.append(f'<text transform="translate({cx + 4:.0f},{cy:.0f}) rotate(-90)" font-size="12" fill="#e2e8f0" '
               f'text-anchor="middle">DevKit ESP32-S3</text>')
    out.append(ruv(*NH_CORPO, fill="#e2e8f0", stroke="#4a5568"))
    cx, cy = P(*adapt_para_caso(12.5, 13))
    out.append(f'<text x="{cx:.0f}" y="{cy + 4:.0f}" font-size="10" fill="#e2e8f0">JLF</text>')
    w, l, _ = USB_CORPO
    out.append(ruv(USB_U - w / 2, USB_U + w / 2, ADAPT_H + USB_C_ALEM_BORDA - l, ADAPT_H + USB_C_ALEM_BORDA,
                   fill="#cbd5e0", stroke="#2d3748"))
    xu = adapt_para_caso(USB_U, 0)[0]
    out.append(rect(xu - ABERTURA_USB[0] / 2, Y0 - 1, xu + ABERTURA_USB[0] / 2, YI0, fill="#dd6b20"))
    px, py = P(xu, Y0)
    out.append(f'<text x="{px:.0f}" y="{py + 16:.0f}" font-size="12" text-anchor="middle" fill="#c05621">'
               f'abertura USB-C (da placa)</text>')
    # fios: cada botão vai ao seu borne (pino 1 = sinal, pino 2 = GND)
    linhas = tabela_ligacao_v2()
    for l in linhas:
        bx, by, _ = BOTOES[l["botao"]]
        for pino, cor, larg in ((2, "#1a202c", 1.4), (1, COR_GRUPO[l["grupo"]], 2.0)):
            tx, ty = xy_pino_borne(l["botao"], pino)
            (x1_, y1_), (x2_, y2_) = P(tx, ty), P(bx, by)
            dash = ' stroke-dasharray="5 3"' if pino == 2 else ""
            out.append(f'<line id="fio-{l["botao"]}-{"sinal" if pino == 1 else "gnd"}" class="fio" '
                       f'data-botao="{l["botao"]}" x1="{x1_:.1f}" y1="{y1_:.1f}" x2="{x2_:.1f}" y2="{y2_:.1f}" '
                       f'stroke="{cor}" stroke-width="{larg}" opacity="0.8"{dash}/>')
    # bornes com o nome do botão
    for nome, (u, v1, v2, lado) in BORNES.items():
        for pino, v in ((1, v1), (2, v2)):
            x_, y_ = P(*adapt_para_caso(u, v))
            out.append(f'<rect x="{x_ - 5:.1f}" y="{y_ - 5:.1f}" width="10" height="10" rx="2" '
                       f'fill="{"#38a169" if pino == 1 else "#2f855a"}" stroke="#fff" stroke-width="1"/>')
        x_, y_ = P(*adapt_para_caso(u, (v1 + v2) / 2))
        dx = 12 if lado < 0 else -12
        out.append(f'<text x="{x_ + dx:.1f}" y="{y_ + 3.5:.1f}" font-size="9.5" fill="#e2e8f0" '
                   f'text-anchor="{"start" if lado < 0 else "end"}">{nome}</text>')
    # botões
    pinos = ler_pinos_devkit()
    for l in linhas:
        out += svg_grupo_botao(l, pinos.get(l["botao"], "?"), svg_botao(P, l),
                               f'borne de 2 vias da fileira {l["fileira"]}, {l["posicao"]}º; pino 1 = sinal, pino 2 = GND')
    # legenda
    ly = (Y1 - Y0) * esc + 2 * mg + 12
    itens = [("#2b6cb0", "direcionais", False), ("#c53030", "ataque", False),
             ("#b7791f", "auxiliares", False), ("#1a202c", "GND (pino 2 do mesmo borne)", True)]
    x_ = mg_esq
    for cor, txt, trac in itens:
        dash = ' stroke-dasharray="5 3"' if trac else ""
        out.append(f'<line x1="{x_:.0f}" y1="{ly:.0f}" x2="{x_ + 34:.0f}" y2="{ly:.0f}" stroke="{cor}" '
                   f'stroke-width="3"{dash}/>')
        out.append(f'<text x="{x_ + 42:.0f}" y="{ly + 4:.0f}" font-size="13" fill="#1a202c">{txt}</text>')
        x_ += 42 + 8 * len(txt) + 30
    notas = ["Placa de expansão v2 (hardware/): um borne de 2 vias por botão, com o nome do botão na serigrafia.",
             "Pino 1 = sinal, pino 2 = GND. Cada botão leva os dois fios ao seu borne (sem cadeia de GND).",
             "A alavanca (versão arcade stick) entra no conector JST NH \"JLF\", no canto da placa.",
             "Em escala (gerado por case/gerar_case.py a partir das cotas de hardware/README.md)."]
    for k, txt in enumerate(notas):
        out.append(f'<text x="{mg_esq:.0f}" y="{ly + 28 + 18 * k:.0f}" font-size="12.5" fill="#4a5568">{txt}</text>')
    out.append("</svg>")
    destino.write_text("\n".join(out) + "\n")


# ---- placa pronta (padrão) ----------------------------------------------------

# Bornes da placa de expansão, da borda das portas USB-C para a da antena.
# Fileira "IO": lida na foto do anúncio. Fileira "TX/RX": DEDUZIDA da pinagem
# da DevKit (J3), não aparece na foto — conferir na placa.
BORNES_IO = ["GND", "5V", "IO14", "IO13", "IO12", "IO11", "IO10", "IO9", "IO46", "IO3", "IO8",
             "IO18", "IO17", "IO16", "IO15", "IO7", "IO6", "IO5", "IO4", "RST", "3.3V", "3.3V"]
BORNES_TXRX = ["GND", "GND", "IO19", "IO20", "IO21", "IO47", "IO48", "IO45", "IO0", "IO35", "IO36",
               "IO37", "IO38", "IO39", "IO40", "IO41", "IO42", "IO2", "IO1", "RX", "TX", "GND"]


FILEIRAS_BORNES = (("IO", BORNES_IO, sum(ADAPT_BORNES_Y[1]) / 2),
                   ("TX/RX", BORNES_TXRX, sum(ADAPT_BORNES_Y[0]) / 2))


def xy_borne(fileira: str, i: int) -> tuple[float, float]:
    """Centro do i-ésimo borne (0 = lado das portas USB-C) da fileira, no case."""
    lista, yl = {f: (l, y) for f, l, y in FILEIRAS_BORNES}[fileira]
    xl = ADAPT_W / 2 + (i - (len(lista) - 1) / 2) * PASSO_BORNE
    return adapt_para_caso(xl, yl)


def posicao_borne(rotulo: str) -> tuple[str, int, float, float]:
    """(fileira, número a partir do lado USB, x, y no case) da 1ª ocorrência."""
    for fileira, lista, _ in FILEIRAS_BORNES:
        if rotulo in lista:
            i = lista.index(rotulo)
            return (fileira, i + 1, *xy_borne(fileira, i))
    raise KeyError(rotulo)


def tabela_ligacao_pronta() -> list[dict]:
    gpio = ler_pinout()
    grupo = {n: g for g, nomes in GRUPOS_BOTOES.items() for n in nomes}
    linhas = []
    for nome in BOTOES:
        fileira, num, _, _ = posicao_borne(f"IO{gpio[nome]}")
        linhas.append(dict(botao=nome, gpio=gpio[nome], borne=f"IO{gpio[nome]}",
                           fileira=fileira, posicao=num, grupo=grupo[nome]))
    return linhas


# Fio de GND em cadeia: sai do GND da fileira IO e passa pelos botões em
# zigue-zague, fileira por fileira (uma ordem possível, fios curtos).
CADEIA_GND = ["LEFT", "DOWN", "RIGHT", "UP", "B1", "B3", "B2", "B4", "R2", "R1", "L2", "L1",
              "R3", "L3", "A1", "S2", "S1"]


def cadeia_gnd() -> list[str]:
    cadeia = [n for n in CADEIA_GND if n in BOTOES]  # com alavanca, sem as direções
    assert sorted(cadeia) == sorted(BOTOES), "CADEIA_GND precisa ter todos os botões"
    return cadeia


def gerar_esquema_svg_pronta(destino: pathlib.Path):
    esc, mg, mg_esq = 3.2, 30.0, 60.0
    W = (X1 - X0) * esc + mg + mg_esq
    H = (Y1 - Y0) * esc + 2 * mg + 120

    def P(x, y):
        return (x - X0) * esc + mg_esq, (Y1 - y) * esc + mg

    def rect(x0, y0, x1, y1, **kw):
        (a, b), (c, d) = P(x0, y1), P(x1, y0)
        attrs = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
        return f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" {attrs}/>'

    out = svg_cabecalho(W, H, "Esquema de ligação com a placa de bornes pronta: cada botão no borne do GPIO e GND em cadeia")
    # case
    out.append(rect(X0, Y0, X1, Y1, rx=RAIO_CANTO * esc, fill="#f4f5f7", stroke="#4a5568", stroke_width=2))
    a, b = P(X0, Y0 + 3)
    out.append(f'<text x="{a + 8:.0f}" y="{b - 6:.0f}" font-size="13" fill="#4a5568">'
               f'Vista de cima, tampo transparente — frente do controle embaixo</text>')
    # placa de expansão, DevKit e portas USB
    (ax0, ay0), (ax1, ay1) = adapt_para_caso(0, 0), adapt_para_caso(ADAPT_W, ADAPT_H)
    out.append(rect(ax0, ay0, ax1, ay1, rx=4, fill="#1f2328", stroke="#000"))
    (dx0, dy0) = adapt_para_caso(DEVKIT_X0_LOCAL, DEVKIT_Y0_LOCAL)
    (dx1, dy1) = adapt_para_caso(DEVKIT_X0_LOCAL + DEVKIT_L, DEVKIT_Y0_LOCAL + DEVKIT_W)
    out.append(rect(dx0, dy0, dx1, dy1, rx=3, fill="#2d3748", stroke="#718096"))
    (mx, my) = adapt_para_caso(DEVKIT_X0_LOCAL + DEVKIT_L - 25.5, DEVKIT_Y0_LOCAL + (DEVKIT_W - 18) / 2)
    out.append(rect(mx, my, dx1 + DEVKIT_COMPR_ANTENA - DEVKIT_L, my + 18, fill="#a0aec0", stroke="#4a5568"))
    cx, cy = P((dx0 + dx1) / 2 + 4, (dy0 + dy1) / 2)
    out.append(f'<text x="{cx:.0f}" y="{cy + 4:.0f}" font-size="12" fill="#e2e8f0" text-anchor="middle">'
               f'DevKit ESP32-S3</text>')
    for u in USB_Y_DEVKIT:
        ux, uy = adapt_para_caso(DEVKIT_X0_LOCAL, DEVKIT_Y0_LOCAL + u)
        out.append(rect(ux - USB_ALEM_BORDA, uy - 4.5, ux + 7.3, uy + 4.5, fill="#cbd5e0", stroke="#2d3748"))
    # abertura das portas na parede esquerda
    ys = [adapt_para_caso(0, DEVKIT_Y0_LOCAL + u)[1] for u in USB_Y_DEVKIT]
    larg = ABERTURA_USB[0]
    out.append(rect(X0 - 1, min(ys) - larg / 2, XI0, max(ys) + larg / 2, fill="#dd6b20"))
    px, py = P(X0, (min(ys) + max(ys)) / 2)
    out.append(f'<text transform="translate({px - 10:.0f},{py:.0f}) rotate(-90)" font-size="12" '
               f'text-anchor="middle" fill="#c05621">abertura USB-C</text>')
    # fio de GND em cadeia (por baixo dos fios de sinal)
    _, _, gx, gy = posicao_borne("GND")
    pts = [(gx, gy)] + [BOTOES[n][:2] for n in cadeia_gnd()]
    caminho = " ".join(f"{P(x, y)[0]:.1f},{P(x, y)[1]:.1f}" for x, y in pts)
    out.append(f'<polyline points="{caminho}" fill="none" stroke="#1a202c" stroke-width="2.2" '
               f'stroke-dasharray="7 4" opacity="0.75"/>')
    # fios de sinal
    usados = {"GND"}
    linhas = tabela_ligacao_pronta()
    for l in linhas:
        _, _, tx, ty = posicao_borne(l["borne"])
        bx, by, _ = BOTOES[l["botao"]]
        (x1_, y1_), (x2_, y2_) = P(tx, ty), P(bx, by)
        out.append(f'<line id="fio-{l["botao"]}" class="fio" data-botao="{l["botao"]}" '
                   f'x1="{x1_:.1f}" y1="{y1_:.1f}" x2="{x2_:.1f}" y2="{y2_:.1f}" '
                   f'stroke="{COR_GRUPO[l["grupo"]]}" stroke-width="2" opacity="0.85"/>')
        usados.add(l["borne"])
    # bornes com rótulo
    for fileira, lista, _ in FILEIRAS_BORNES:
        for i, rot in enumerate(lista):
            x_, y_ = P(*xy_borne(fileira, i))
            ativo = rot in usados and (rot != "GND" or (fileira == "IO" and i == 0))
            cor = "#38a169" if ativo else "#2f855a"
            ident = f' id="borne-{rot}"' if ativo and rot != "GND" else ""
            out.append(f'<rect{ident} x="{x_ - 5:.1f}" y="{y_ - 5:.1f}" width="10" height="10" rx="2" fill="{cor}" '
                       f'stroke="{"#fff" if ativo else "#22543d"}" stroke-width="{1.5 if ativo else 0.6}"/>')
            dy = -9 if fileira == "IO" else 9
            out.append(f'<text transform="translate({x_ + 3:.1f},{y_ + dy:.1f}) rotate(-90)" '
                       f'font-size="8.5" text-anchor="{"start" if dy < 0 else "end"}" '
                       f'fill="{"#e2e8f0" if not ativo else "#ffffff"}" '
                       f'font-weight="{"bold" if ativo else "normal"}">{rot}</text>')
    # botões
    pinos = ler_pinos_devkit()
    for l in linhas:
        out += svg_grupo_botao(l, pinos.get(l["botao"], "?"), svg_botao(P, l),
                               f'fileira {l["fileira"]}, {l["posicao"]}º borne a partir das USB-C; o outro terminal no GND em cadeia')
    # legenda
    ly = (Y1 - Y0) * esc + 2 * mg + 12
    itens = [("#2b6cb0", "direcionais", False), ("#c53030", "ataque", False),
             ("#b7791f", "auxiliares", False), ("#1a202c", "GND em cadeia (uma ordem possível)", True)]
    x_ = mg_esq
    for cor, txt, trac in itens:
        dash = ' stroke-dasharray="7 4"' if trac else ""
        out.append(f'<line x1="{x_:.0f}" y1="{ly:.0f}" x2="{x_ + 34:.0f}" y2="{ly:.0f}" stroke="{cor}" '
                   f'stroke-width="3"{dash}/>')
        out.append(f'<text x="{x_ + 42:.0f}" y="{ly + 4:.0f}" font-size="13" fill="#1a202c">{txt}</text>')
        x_ += 42 + 8 * len(txt) + 30
    notas = ["Cada botão: um terminal no borne do GPIO, o outro no fio de GND em cadeia.",
             "Bornes com contorno branco = usados. A fileira de baixo (TX/RX) foi deduzida da",
             "pinagem da DevKit: confira os nomes impressos na sua placa antes de ligar.",
             "Em escala (gerado por case/gerar_case.py); medidas da placa de expansão estimadas pela foto."]
    for k, txt in enumerate(notas):
        out.append(f'<text x="{mg_esq:.0f}" y="{ly + 28 + 18 * k:.0f}" font-size="12.5" fill="#4a5568">{txt}</text>')
    out.append("</svg>")
    destino.write_text("\n".join(out) + "\n")


def tabela_ligacao() -> list[dict]:
    return tabela_ligacao_v2() if CARRIER_V2 else tabela_ligacao_pronta()


def gerar_esquema_svg(destino: pathlib.Path):
    """Esquema da placa em uso: a pronta (padrão) ou a carrier v2."""
    (gerar_esquema_svg_v2 if CARRIER_V2 else gerar_esquema_svg_pronta)(destino)


# =============================================================================
# 8. Modelo para a web (GLB colorido + cópia .glb.gz para o visualizador)
# =============================================================================
VISUALIZADOR = AQUI.parent / "docs" / "visualizador"


def com_pes(base, pes):
    """Base e pés num só objeto (sem fundir), para a visualização."""
    return cq.Workplane(obj=cq.Compound.makeCompound([base.val(), *pes.vals()]))


def exportar_web(base, tampo, pes):
    from glb_web import exportar_glb

    grafite, cinza = (0.16, 0.17, 0.19), (0.30, 0.32, 0.36)
    cores_grupo = {"direcionais": (0.93, 0.93, 0.92), "ataque": (0.80, 0.12, 0.12),
                   "auxiliares": (0.95, 0.70, 0.10)}
    # Os pés vão junto da base: o visualizador separa as camadas pelo nome.
    partes = [("base", com_pes(base, pes), grafite, 0.0, 0.7), ("tampo", tampo, cinza, 0.0, 0.55)]
    # Botões, fios e eletrônica detalhados (só visual): ver detalhes_web.py.
    import detalhes_web
    partes += detalhes_web.partes_web(sys.modules[__name__], cores_grupo)
    if ALAVANCA_ATIVA:
        glb, gz = SAIDA / "variantes" / "alavanca" / "montagem_web.glb", VISUALIZADOR / "arcade_stick.glb.gz"
    else:
        glb, gz = SAIDA / "montagem_web.glb", VISUALIZADOR / "leverless.glb.gz"
    # A-P3.68: constantes que o visualizador usa vão no próprio GLB
    # (gltf.scene.userData), em vez de cópias à mão no app.js.
    extras = {"visualizador": {"fio_fixo_m": round(detalhes_web.FIO_FIXO_Z / 1000, 6),
                               "fio_sobe_m": round(detalhes_web.FIO_SOBE_Z / 1000, 6),
                               "fonte": "case/detalhes_web.py (FIO_FIXO_Z, FIO_SOBE_Z)"}}
    resumo = exportar_glb(partes, glb, gz, extras)
    print("GLB web:", sum(resumo.values()), "triângulos,",
          round(glb.stat().st_size / 1e6, 2), "MB,", round(gz.stat().st_size / 1e6, 2), "MB comprimido")


CINZA, CLARO, VERM, VERDE = (0.30, 0.32, 0.36), (0.88, 0.89, 0.91), (0.85, 0.18, 0.18), (0.15, 0.55, 0.30)
GRAFITE, BRANCO, AMARELO = (0.17, 0.18, 0.20), (0.93, 0.93, 0.92), (0.95, 0.72, 0.12)
TPU, ACRILICO_COR = (0.08, 0.08, 0.09), (0.70, 0.82, 0.92)


def botoes_coloridos():
    """Botões por grupo (e a alavanca, no arcade stick), para as prévias."""
    cena = [(gerar_botoes(GRUPOS_BOTOES[g]), cor)
            for g, cor in (("direcionais", BRANCO), ("ataque", VERM), ("auxiliares", AMARELO))]
    if ALAVANCA_ATIVA:
        cena.append((gerar_alavanca_vis(), VERM))
    return [(p, cor) for p, cor in cena if p is not None]


def concluir(relatorio, falhas, pasta):
    (pasta / "relatorio.json").write_text(json.dumps(relatorio, indent=2, ensure_ascii=False) + "\n")
    print(json.dumps(relatorio, indent=2, ensure_ascii=False))
    if falhas:
        print("FALHAS:\n  " + "\n  ".join(falhas))
        sys.exit(1)
    print(f"ok: todas as verificações passaram ({pasta.relative_to(AQUI)})")


FLAGS_VARIANTE = ("--acrilico", "--usb-painel", "--duas-metades", "--espacamento-31", "--lados-inclinados",
                  "--alavanca", "--oled", "--terminal-bandeira", "--protecao-aux", "--carrier-v2",
                  "--parafusos-por-baixo", "--tapete", "--chave-trava", "--bisel-frente", "--apoio-palma")
# Além de cada flag sozinha, o --variantes gera estas combinações e os layouts.
VARIANTES_COMBINADAS = (
    ("--acrilico", "--oled"), ("--duas-metades", "--oled"),
    ("--alavanca", "--oled"), ("--alavanca", "--acrilico", "--oled"),
    ("--alavanca", "--usb-painel", "--oled"),
    ("--protecao-aux", "--terminal-bandeira", "--oled"),
    ("--alavanca", "--carrier-v2"),
    ("--layout", "espelhado"), ("--layout", "compacto"), ("--layout", "espelhado", "--oled"),
    ("--layout", "mixbox"), ("--layout", "polegar_duplo"), ("--layout", "mixbox", "--oled"),
    ("--jacks", "4"), ("--jacks", "8", "--chave-trava"),
    ("--parafusos-por-baixo", "--oled"), ("--parafusos-por-baixo", "--alavanca", "--oled"),
    ("--parafusos-por-baixo", "--acrilico"), ("--parafusos-por-baixo", "--duas-metades"),
    ("--parafusos-por-baixo", "--carrier-v2"), ("--parafusos-por-baixo", "--terminal-bandeira"),
    ("--bisel-frente", "--apoio-palma"), ("--alavanca", "--chave-trava", "--oled"),
    # A-P3.59: a emenda das metades com a chave na parede de trás, e a carrier
    # com os jacks de painel (o caminho para quem usa chaves assistivas com ela)
    ("--duas-metades", "--chave-trava"), ("--carrier-v2", "--chave-trava", "--jacks", "8"),
)
AJUDA_FLAGS = {
    "--acrilico": "tampo com alojamentos de ímã + gabarito DXF/SVG do acrílico",
    "--usb-painel": "conector USB-C de painel com alívio de tensão (não combina com --carrier-v2)",
    "--duas-metades": "base e tampo em duas metades com encaixe cauda de andorinha",
    "--espacamento-31": "31 mm entre centros (em vez de 29)",
    "--lados-inclinados": "grupo da mão esquerda girado no sentido horário e o da direita no anti-horário",
    "--alavanca": "arcade stick: Sanwa JLF + 8 botões de 30 mm no Vewlix, alçapão no fundo",
    "--oled": "janela e fixação do display OLED 0,96\" (SSD1306) por baixo do tampo",
    "--terminal-bandeira": "terminal fêmea tipo bandeira (90°): case 8 mm mais baixo",
    "--protecao-aux": "peça com anel elevado em S1, S2 e A1 contra aperto acidental",
    "--carrier-v2": "placa de expansão do projeto (hardware/) no lugar da placa de bornes pronta",
    "--parafusos-por-baixo": "face de cima lisa: M3 x 12 entram pelo fundo em pilares do tampo",
    "--tapete": "tapete antiderrapante de TPU 85A com o contorno do fundo, no lugar dos pés",
    "--chave-trava": "furo e berço da chave deslizante SS12D00 na parede de trás (LOCK)",
    "--bisel-frente": "chanfro e quinas de raio maior na borda da frente do tampo",
    "--apoio-palma": "apoio de palma em duas metades, preso por ímãs na parede da frente",
}


def layouts_disponiveis() -> list[str]:
    return sorted(a.stem for a in LAYOUTS.glob("*.json"))


def recusa_combinacao(flags, layout="hitbox", jacks=0) -> str | None:
    """Mensagem de recusa de uma combinação sem sentido (ou None). Só lê
    constantes: roda antes de qualquer geometria (A-P3.59)."""
    tem = set(flags).__contains__
    acr, usb, esp, met, inc = (tem(f) for f in ("--acrilico", "--usb-painel", "--espacamento-31", "--duas-metades",
                                                 "--lados-inclinados"))
    alv, band, prot, v2 = (tem(f) for f in ("--alavanca", "--terminal-bandeira", "--protecao-aux", "--carrier-v2"))
    tap, apo = tem("--tapete"), tem("--apoio-palma")
    if tap and alv:
        return (f"--tapete não combina com --alavanca: a cabeça dos parafusos do alçapão fica "
                f"{ALCAPAO_CABECA_ALT:g} mm abaixo do fundo, mais que o tapete de {TAPETE_ESP:g} mm")
    if apo and met:
        return ("--apoio-palma não combina com --duas-metades: o apoio já sai em duas metades e "
                "os ímãs dele ficam na parede da frente, cortada pela emenda")
    if apo and v2:
        # A-P2.31: o apoio é um bloco cheio diante da parede da frente, onde
        # fica o USB-C da carrier; sem canal de cabo, ele tapa a porta.
        return ("--apoio-palma não combina com --carrier-v2: o USB-C da carrier sai pela parede da frente, "
                "e o apoio de palma fica encostado nela e taparia a porta (não há canal para o cabo)")
    if usb and v2:
        # O USB-C da carrier fica a FOLGA_USB_C da parede da frente: não há
        # espaço para o plugue de uma extensão por dentro, e o conector já
        # está na parede.
        return (f"--usb-painel não combina com --carrier-v2: o USB-C da carrier fica a {FOLGA_USB_C:g} mm "
                "da parede da frente, sem lugar para o plugue da extensão por dentro; o cabo do PC "
                "entra direto pela abertura da frente")
    if alv and (esp or inc):
        return "--alavanca não combina com --espacamento-31 nem --lados-inclinados (o Vewlix é fixo)"
    if alv and met:
        return ("--alavanca não combina com --duas-metades: o arcade stick já cabe na mesa de 256 mm "
                "e a alavanca e o Vewlix não deixam linha livre para a emenda")
    if alv and band:
        precisa = JLF_PLACA[2] + JLF_CORPO[2] + JLF_FOLGA + ALCAPAO_ESP - FUNDO + INSERTO_COMPR + 2.0 + 0.5
        return (f"--alavanca não combina com --terminal-bandeira: o corpo da JLF ({JLF_CORPO[2]:g} mm abaixo "
                f"da placa) e os insertos do alçapão pedem {precisa:.1f} mm por dentro, e com o terminal "
                f"bandeira sobram {max(b['profundidade'] for b in BOTAO.values()) - TAMPO + FOLGA_TERMINAIS_BANDEIRA:.1f}")
    if alv and prot:
        return ("--alavanca não combina com --protecao-aux: a fileira dos auxiliares do arcade stick fica "
                "perto demais da borda de trás, e o anel sairia da face de cima do tampo")
    if layout != "hitbox" and (alv or esp or inc):
        return ("--layout só vale para o leverless e não combina com --alavanca, --espacamento-31 nem "
                "--lados-inclinados (que partem do hitbox)")
    if jacks and not 1 <= jacks <= len(JACK_ORDEM):
        return f"--jacks {jacks}: aceita de 1 a {len(JACK_ORDEM)}"
    return None


def nome_variante(flags, layout="hitbox", jacks=0) -> str:
    """Nome da pasta em saida/variantes/ (a ordem é a de FLAGS_VARIANTE)."""
    return origem.nome_variante(FLAGS_VARIANTE, flags, layout, jacks)


class _UmaVez(argparse.Action):
    """Opção com valor que não pode aparecer duas vezes (--jacks 3 --jacks 9)."""
    def __call__(self, parser, ns, values, option_string=None):
        vistos = ns.__dict__.setdefault("_vistos", set())
        if self.dest in vistos:
            parser.error(f"{option_string} apareceu duas vezes")
        vistos.add(self.dest)
        setattr(ns, self.dest, values)


def _numero_jacks(txt: str) -> int:
    try:
        n = int(txt)
    except ValueError:
        raise argparse.ArgumentTypeError(f"pede um número de 1 a {len(JACK_ORDEM)}, não {txt!r}") from None
    if not 1 <= n <= len(JACK_ORDEM):
        raise argparse.ArgumentTypeError(f"aceita de 1 a {len(JACK_ORDEM)}, não {n}")
    return n


def _jobs(txt: str) -> int:
    try:
        n = int(txt)
    except ValueError:
        raise argparse.ArgumentTypeError(f"pede um número inteiro, não {txt!r}") from None
    if n < 1:
        raise argparse.ArgumentTypeError("pede 1 ou mais")
    return n


JOBS_PADRAO = max(1, min(4, (os.cpu_count() or 2) // 2))


def montar_parser() -> argparse.ArgumentParser:
    """Fonte única das flags (A-P3.61): `gerar_case.py --help`."""
    ap = argparse.ArgumentParser(
        prog="gerar_case.py", allow_abbrev=False, add_help=False,
        description="Gerador paramétrico do case do leverless (CadQuery). Sem flags, gera o case padrão em "
                    "saida/ (peças, prévias, relatório, docs/esquema_ligacao.svg e o GLB do visualizador). "
                    "Com flags de variante, gera só as peças que a variante muda, em saida/variantes/<nome>/.",
        epilog="As flags de variante podem ser combinadas (ex.: --duas-metades --acrilico --oled); combinações "
               "sem sentido param com erro antes de gerar. Detalhes em docs/case-variantes.md.")
    ap.add_argument("-h", "--help", action="help", help="mostra esta ajuda e sai")
    var = ap.add_argument_group("variantes (combináveis)")
    for f in FLAGS_VARIANTE:
        var.add_argument(f, action="store_true", help=AJUDA_FLAGS[f])
    var.add_argument("--layout", action=_UmaVez, default="hitbox", choices=layouts_disponiveis(),
                     help="posições dos botões de layouts/<nome>.json (padrão: hitbox)")
    var.add_argument("--jacks", action=_UmaVez, default=0, type=_numero_jacks, metavar="N",
                     help=f"de 1 a {len(JACK_ORDEM)} jacks P2 para chaves de acessibilidade, nas paredes")
    modo = ap.add_argument_group("modos (não combinam com as variantes, exceto --so-web --alavanca)")
    modo.add_argument("--variantes", action="store_true",
                      help="gera cada flag sozinha, as combinações de VARIANTES_COMBINADAS e os layouts")
    modo.add_argument("-j", "--jobs", type=_jobs, default=None, metavar="N",
                      help=f"com --variantes: quantas gerações ao mesmo tempo (padrão: {JOBS_PADRAO})")
    modo.add_argument("--so-web", action="store_true",
                      help="só o GLB do visualizador (com --alavanca, o do arcade stick)")
    modo.add_argument("--so-esquema", action="store_true", help="só o docs/esquema_ligacao.svg")
    return ap


def ler_opcoes(args) -> argparse.Namespace:
    """Lê e confere a linha de comando: flag desconhecida, repetida ou
    combinação sem sentido param aqui, antes de qualquer geometria (A-P2.30)."""
    ap = montar_parser()
    o = ap.parse_args(args)
    o.flags = [f for f in FLAGS_VARIANTE if getattr(o, f.lstrip("-").replace("-", "_"))]
    variante = bool(o.flags or o.jacks or o.layout != "hitbox")
    modos = [m for m in ("variantes", "so_web", "so_esquema") if getattr(o, m)]
    if len(modos) > 1:
        ap.error("use só um de --variantes, --so-web e --so-esquema")
    if o.variantes and variante:
        ap.error("--variantes gera todas as variantes: não junte com flags de variante")
    if o.jobs is not None and not o.variantes:
        ap.error("-j/--jobs só vale com --variantes")
    if o.so_web and (set(o.flags) - {"--alavanca"} or o.jacks or o.layout != "hitbox"):
        ap.error("--so-web só aceita --alavanca (o modelo do site do arcade stick)")
    if o.so_esquema and variante:
        ap.error("--so-esquema não aceita flags de variante")
    if not (o.so_web or o.variantes):
        msg = recusa_combinacao(o.flags, o.layout, o.jacks)
        if msg:
            ap.error(msg)
    o.jobs = o.jobs or JOBS_PADRAO
    return o


def ler_args(args):
    """(flags de variante, nome do layout, número de jacks)."""
    o = ler_opcoes(args)
    return o.flags, o.layout, o.jacks


def gerar_variante(flags, layout="hitbox", jacks=0):
    """Gera só as peças que a variante muda, em saida/variantes/<nome>/.
    STL e 3MF (sem STEP); o STEP sai de novo rodando o gerador. A pasta é
    apagada antes: nada de arquivo velho de outra geração (A-P2.33)."""
    global USB_PAINEL_ATIVO
    msg = recusa_combinacao(flags, layout, jacks)
    if msg:
        raise SystemExit(msg)
    nome = nome_variante(flags, layout, jacks)
    pasta = SAIDA / "variantes" / nome
    acr, usb = "--acrilico" in flags, "--usb-painel" in flags
    esp, met = "--espacamento-31" in flags, "--duas-metades" in flags
    inc = "--lados-inclinados" in flags
    alv, oled = "--alavanca" in flags, "--oled" in flags
    band, prot = "--terminal-bandeira" in flags, "--protecao-aux" in flags
    v2 = "--carrier-v2" in flags
    pbx, tap, chv = "--parafusos-por-baixo" in flags, "--tapete" in flags, "--chave-trava" in flags
    bis, apo = "--bisel-frente" in flags, "--apoio-palma" in flags
    if layout != "hitbox":
        aplicar_layout(layout)
    if bis:
        aplicar_bisel()
    if pbx:
        aplicar_parafusos_baixo()
    if v2:
        aplicar_carrier_v2()
    if acr:
        aplicar_acrilico()
    if band:
        aplicar_terminal_bandeira()
    if prot:
        aplicar_protecao_aux()
    if alv:
        aplicar_alavanca()
    if esp:
        aplicar_espacamento(PASSO_VARIANTE)
    if inc:
        aplicar_inclinacao(ANGULO_LADOS)
    if oled:
        aplicar_oled()
    USB_PAINEL_ATIVO = usb
    aplicar_acessorios(tap, chv, jacks, apo)
    if pasta.exists():
        shutil.rmtree(pasta)
    pasta.mkdir(parents=True)
    print(f"variante {nome}: gerando peças...")
    base, tampo = gerar_base(usb), gerar_tampo(acr)
    botoes, eletronica = gerar_visualizacao()
    pes = pes_montados()
    extras = {"pes": pes}
    if acr:
        extras["acrilico"] = gerar_acrilico()
    if prot:
        extras["protecao"] = gerar_protecao_aux()
    if alv:
        extras["tampa_alcapao"] = gerar_tampa_alcapao()
    apoio = gerar_apoio_palma() if apo else []
    relatorio, falhas = verificar(base, tampo, botoes, eletronica, extras, usb_painel=usb, metades=met)
    if apo:
        relatorio["apoio_palma"], f = verificar_apoio(apoio, base, pes)
        falhas += f
    if jacks:
        relatorio["jacks"] = tabela_jacks()
    relatorio["variante"] = nome
    relatorio["layout"] = LAYOUT_NOME
    if v2:
        gerar_esquema_svg(pasta / "esquema_ligacao.svg")
    if inc:
        relatorio["lados_inclinados"] = INCLINACAO
    if alv:
        relatorio["alavanca"] = {
            "centro_mm": list(ALAVANCA), "placa_mm": list(JLF_PLACA),
            "furos_entre_centros_mm": [2 * JLF_FUROS[-1][0], 2 * JLF_FUROS[-1][1]],
            "furo_haste_mm": JLF_FURO_HASTE, "rebaixo_tampo_mm": round(rebaixo_alavanca(), 2),
            "rebaixo_arruela_mm": list(JLF_ARRUELA_REBAIXO),
            "corpo_reservado_mm": list(JLF_CORPO),
            "topo_da_bola_acima_do_tampo_mm": round(JLF_ALTURA_BOLA - (TAMPO - rebaixo_alavanca()), 1),
            "topo_da_bola_acima_do_acrilico_mm": (round(JLF_ALTURA_BOLA - (TAMPO + ACRILICO_ESP - rebaixo_alavanca()), 1)
                                                  if acr else None),
            "profundidade_case_mm": round(Y1 - Y0, 1),
        }
    if oled:
        relatorio["oled"] = {
            "centro_da_placa_mm": list(OLED_CENTRO), "placa_mm": list(OLED_PCB),
            "janela_mm": [round(OLED_VA[0] + 2 * OLED_JANELA_FOLGA, 2), round(OLED_VA[1] + 2 * OLED_JANELA_FOLGA, 2)],
            "furos_entre_centros_mm": [2 * OLED_FUROS[-1][0], 2 * OLED_FUROS[-1][1]],
            "altura_dos_pinos_mm": OLED_VIDRO_ALT, "espaco_abaixo_mm": OLED_ABAIXO,
        }
    malhas = []
    if met:
        partes, info = dividir_case(base, tampo, usb, acr)
        falhas += verificar_metades(base, tampo, partes, info)
        relatorio["duas_metades"] = info
        for n, p in partes.items():
            malhas += exportar(n, p, exts=("stl", "3mf"), pasta=pasta)
    else:
        # com a alavanca ou o display, os ressaltos podem mudar de lugar: a base vai junto
        muda_base = (usb or esp or inc or alv or oled or band or v2 or pbx or chv or jacks or bis or apo
                     or layout != "hitbox")
        if muda_base:
            malhas += exportar("base", base, exts=("stl", "3mf"), pasta=pasta)
        if acr or esp or inc or alv or oled or band or prot or v2 or pbx or bis or layout != "hitbox":
            malhas += exportar("tampo", tampo, exts=("stl", "3mf"), pasta=pasta)
    if tap:
        malhas += exportar("tapete_tpu", gerar_tapete(montado=False), exts=("stl", "3mf"), pasta=pasta)
    for n_ap, p_ap in apoio:
        # de cabeça para baixo, com a face de cima (inclinada) deitada na mesa
        p_imp = p_ap.rotate((0, 0, 0), (1, 0, 0), 180 - APOIO_QUEDA_GRAUS)
        p_imp = p_imp.translate((0, 0, -p_imp.val().BoundingBox().zmin))
        malhas += exportar(n_ap, p_imp, exts=("stl", "3mf"), pasta=pasta)
    if oled:
        malhas += exportar("gabarito_oled", gerar_teste_oled(), exts=("stl", "3mf"), pasta=pasta)
    if alv:
        malhas += exportar("gabarito_alavanca", gerar_teste_alavanca(), exts=("stl", "3mf"), pasta=pasta)
        malhas += exportar("tampa_alcapao", gerar_tampa_alcapao(montada=False), exts=("stl", "3mf"), pasta=pasta)
    if prot:
        malhas += exportar("protecao_aux", extras["protecao"].translate((0, 0, -Z_TOPO)), exts=("stl", "3mf"), pasta=pasta)
    if band:
        malhas += exportar("guia_luz", gerar_guia_luz(montada=False), exts=("stl", "3mf"), pasta=pasta)
    if acr:
        relatorio["gabarito_acrilico"] = exportar_gabarito_acrilico(pasta)
    relatorio["gabarito_arte"] = exportar_gabarito_arte(pasta)
    if relatorio["gabarito_arte"]["furos_fora_da_linha_de_corte"]:
        falhas.append(f"furos fora da arte: {relatorio['gabarito_arte']['furos_fora_da_linha_de_corte']}")
    relatorio["massa"] = estimar_massa({
        "base": (base, "PETG", False), "tampo": (tampo, "PETG", False), "pes_tpu": (pes, "TPU", True),
        "guia_de_luz": (gerar_guia_luz(), "PETG", True),
        "acrilico": (extras.get("acrilico"), "acrilico", True),
        "protecao_aux": (extras.get("protecao"), "PETG", False),
        "tampa_alcapao": (extras.get("tampa_alcapao"), "PETG", False)}, len(RESSALTOS))
    relatorio["apoio_na_mesa"] = apoio_na_mesa(relatorio["massa"]["centro_de_gravidade_com_lastro_mm"][:2])
    relatorio["malhas"], f = checar_malhas(malhas)
    falhas += f

    print("renderizando prévias...")
    # A-P2.34: toda variante tem a previa.png (a montagem) e ganha uma prévia
    # a mais por aspecto que muda (aditivas, não uma cascata em que a primeira
    # flag vence).
    oled_vis = [(gerar_oled_vis(), (0.12, 0.30, 0.70))] if oled else []
    cena_extra = [(extras["protecao"], AMARELO)] if prot else []
    if met:
        sep = 12.0
        partes_r = [(partes["base_esq"], GRAFITE), (partes["base_dir"].translate((sep, 0, 0)), CINZA),
                    (partes["tampo_esq"].translate((0, 0, 40)), CLARO),
                    (partes["tampo_dir"].translate((sep, 0, 40)), (0.70, 0.72, 0.76))]
        renderizar("previa", partes_r, 40, -60, pasta=pasta)
    elif acr:
        renderizar("previa", [(tampo, CINZA), (extras["acrilico"], ACRILICO_COR)] + botoes_coloridos(),
                   40, -60, pasta=pasta)
    else:
        cena = [(base, GRAFITE), (pes, TPU), (tampo, CINZA)] + botoes_coloridos() + cena_extra + oled_vis
        cena += [(p_ap, CINZA) for _, p_ap in apoio]
        renderizar("previa", cena, 35, -60, pasta=pasta)
    if (alv or oled or band or prot or inc or layout != "hitbox") and not met:
        renderizar("previa_tampo_cima", [(tampo, CLARO)] + cena_extra, 90, -90, pasta=pasta)
    if acr or oled or pbx:
        renderizar("previa_tampo_baixo", [(tampo, CLARO)] + oled_vis, -60, -60, pasta=pasta)
    if alv:
        renderizar("previa_fundo", [(base, CINZA), (pes, TPU), (extras["tampa_alcapao"], AMARELO)],
                   -60, -60, pasta=pasta)
        renderizar("previa_gabarito_alavanca", [(gerar_teste_alavanca(), CLARO)], 30, -30, (700, 600), pasta=pasta)
    elif pbx or tap:
        renderizar("previa_fundo", [(base, CINZA), (pes, TPU)], -60, -60, pasta=pasta)
    if usb:
        renderizar("previa_usb_painel", [(base, CINZA), (eletronica, VERDE)], 30, -150, pasta=pasta)
    if v2:
        renderizar("previa_placa", [(base, CINZA), (eletronica, VERDE)], 55, -55, pasta=pasta)
    if chv or jacks:
        renderizar("previa_paredes", [(base, GRAFITE), (tampo, CINZA)], 20, 40, pasta=pasta)
    if tap:
        renderizar("previa_tapete", [(gerar_tapete(montado=False), TPU)], 45, -60, (900, 700), pasta=pasta)
    relatorio["pecas_impressao"] = sorted(a.name for a in pasta.iterdir() if a.suffix in (".stl", ".3mf"))
    relatorio["previas"] = sorted(a.name for a in pasta.glob("previa*.png"))
    if nome == "alavanca":
        # O GLB do arcade stick (visualizador) mora nesta pasta: refeito junto,
        # com o display, como o --so-web --alavanca (A-P2.33).
        aplicar_oled()
        exportar_web(gerar_base(), gerar_tampo(), pes_montados())
    relatorio["origem"] = origem_da_geracao(argumentos_canonicos(flags, layout, jacks))
    concluir(relatorio, falhas, pasta)


def fixar_data_step(arq: pathlib.Path):
    """O OpenCASCADE grava a hora da exportação no FILE_NAME do STEP: troca
    por SOURCE_DATE_EPOCH (ou 1980-01-01), para o arquivo só mudar quando a
    geometria muda (A-P2.32)."""
    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "315532800"))
    data = time.strftime("%Y-%m-%dT%H:%M:%S", time.gmtime(epoch))
    txt = arq.read_text(encoding="latin-1")
    txt = re.sub(r"(FILE_NAME\('[^']*',')\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(')", rf"\g<1>{data}\g<2>", txt, count=1)
    arq.write_text(txt, encoding="latin-1")


def origem_da_geracao(argumentos) -> dict:
    """De onde saiu esta pasta: os argumentos, os hashes do gerador e a
    versão do CadQuery. O conferir_saida.py compara com os arquivos atuais."""
    return {"argumentos": list(argumentos), "sha256": origem.hashes_do_gerador(AQUI, carrier=CARRIER_V2),
            "cadquery": cq.__version__}


def argumentos_canonicos(flags, layout="hitbox", jacks=0) -> list[str]:
    """Linha de comando da variante na ordem de FLAGS_VARIANTE."""
    return origem.argumentos_canonicos(FLAGS_VARIANTE, flags, layout, jacks)


def lista_variantes() -> list[tuple[str, ...]]:
    """O que o --variantes gera: cada flag sozinha, as combinações e os layouts."""
    return [(f,) for f in FLAGS_VARIANTE] + [tuple(c) for c in VARIANTES_COMBINADAS]


def gerar_todas(jobs: int) -> int:
    """--variantes: uma geração por processo (o gerador guarda o estado em
    globais), jobs ao mesmo tempo; junta todas as falhas em vez de parar na
    primeira (A-P3.60). Apaga as pastas de variantes que não estão na lista."""
    lista = lista_variantes()
    nomes = {}
    for f in lista:
        o = ler_opcoes(list(f))
        nomes[f] = nome_variante(o.flags, o.layout, o.jacks)
    pasta_var = SAIDA / "variantes"
    pasta_var.mkdir(parents=True, exist_ok=True)
    for d in sorted(pasta_var.iterdir()):
        if d.is_dir() and d.name not in nomes.values():
            print(f"apagando a pasta velha variantes/{d.name} (não está mais na lista)")
            shutil.rmtree(d)
    script = str(pathlib.Path(__file__).resolve())
    print(f"--variantes: {len(lista)} gerações, {jobs} por vez")
    t0 = time.monotonic()

    def rodar(f):
        t = time.monotonic()
        r = subprocess.run([sys.executable, script, *f], cwd=AQUI, capture_output=True, text=True)
        return f, r, time.monotonic() - t

    falhas = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as ex:
        for k, fut in enumerate(concurrent.futures.as_completed([ex.submit(rodar, f) for f in lista]), 1):
            f, r, dt = fut.result()
            estado = "ok" if r.returncode == 0 else f"FALHOU (código {r.returncode})"
            print(f"[{k}/{len(lista)}] {nomes[f]} ({' '.join(f)}): {estado} em {dt:.0f} s", flush=True)
            if r.returncode:
                falhas.append((f, r))
                cauda = (r.stdout + r.stderr).strip().splitlines()[-25:]
                print("    " + "\n    ".join(cauda), flush=True)
    print(f"--variantes: {len(lista) - len(falhas)} de {len(lista)} ok em {(time.monotonic() - t0) / 60:.1f} min")
    if falhas:
        print("FALHARAM: " + "; ".join(" ".join(f) for f, _ in falhas))
        return 1
    return 0


PECAS_PADRAO_NAO_IMPRIMIR = ("montagem_visualizacao",)


def main(argv=None):
    o = ler_opcoes(sys.argv[1:] if argv is None else argv)
    SAIDA.mkdir(exist_ok=True)
    if o.variantes:
        sys.exit(gerar_todas(o.jobs))
    if o.so_web:
        # Os modelos do site mostram o display opcional.
        if o.alavanca:
            aplicar_alavanca()
        aplicar_oled()
        exportar_web(gerar_base(), gerar_tampo(), pes_montados())
        return
    if o.flags or o.jacks or o.layout != "hitbox":
        gerar_variante(o.flags, o.layout, o.jacks)
        return
    gerar_esquema_svg(AQUI.parent / "docs" / "esquema_ligacao.svg")
    if o.so_esquema:
        print("esquema gerado em docs/esquema_ligacao.svg")
        return
    print("gerando peças...")
    base, tampo, teste = gerar_base(), gerar_tampo(), gerar_teste_encaixe()
    pes, pes_imp = pes_montados(), gerar_pes_impressao()
    botoes, eletronica = gerar_visualizacao()
    guia = gerar_guia_luz()

    relatorio, falhas = verificar(base, tampo, botoes, eletronica, {"pes": pes})

    malhas = exportar("base", base)
    malhas += exportar("tampo", tampo)
    malhas += exportar("teste_encaixe", teste)
    teste_fix, macho = gerar_teste_fixacao()
    malhas += exportar("teste_fixacao", teste_fix)
    malhas += exportar("teste_fixacao_macho", macho, exts=("stl", "3mf"))
    for t in (24, 30):
        malhas += exportar(f"tampao_{t}", gerar_tampao(t), exts=("stl", "3mf"))
    relatorio["tampao"] = info_tampao()
    relatorio["teste_fixacao"] = {"insertos_mm": list(TESTE_INSERTO), "guia_m2_mm": list(TESTE_GUIA_M2),
                                  "guia_m3_mm": list(TESTE_GUIA_M3), "folga_do_ima_mm": list(TESTE_IMA_FOLGA),
                                  "folga_da_cauda_mm": list(TESTE_DOVETAIL_FOLGA), "furo_do_pe_mm": PE_FURO,
                                  "furo_m3_com_rebaixo_da_cabeca_mm": [PARAFUSO_FOLGA, *REBAIXO_CABECA_BAIXO]}
    malhas += exportar("pes_tpu", pes_imp, exts=("stl", "3mf"))
    malhas += exportar("guia_luz", gerar_guia_luz(montada=False), exts=("stl", "3mf"))
    relatorio["gabarito_arte"] = exportar_gabarito_arte(SAIDA)
    if relatorio["gabarito_arte"]["furos_fora_da_linha_de_corte"]:
        falhas.append(f"furos fora da arte: {relatorio['gabarito_arte']['furos_fora_da_linha_de_corte']}")
    relatorio["massa"] = estimar_massa({"base": (base, "PETG", False), "tampo": (tampo, "PETG", False),
                                        "pes_tpu": (pes, "TPU", True), "guia_de_luz": (guia, "PETG", True)},
                                       len(RESSALTOS))
    relatorio["apoio_na_mesa"] = apoio_na_mesa(relatorio["massa"]["centro_de_gravidade_com_lastro_mm"][:2])
    montagem = (cq.Assembly(name="leverless")
                .add(base, name="base", color=cq.Color(0.20, 0.22, 0.26))
                .add(pes, name="pes_tpu", color=cq.Color(0.08, 0.08, 0.09))
                .add(tampo, name="tampo", color=cq.Color(0.85, 0.86, 0.88))
                .add(guia, name="guia_luz", color=cq.Color(0.80, 0.90, 0.95))
                .add(botoes, name="botoes", color=cq.Color(0.85, 0.15, 0.15))
                .add(eletronica, name="eletronica", color=cq.Color(0.10, 0.45, 0.25)))
    montagem.save(str(SAIDA / "montagem.step"))
    fixar_data_step(SAIDA / "montagem.step")
    montagem.save(str(SAIDA / "montagem.glb"), "GLTF")
    vis = base.union(pes).union(tampo).union(guia).union(botoes).union(eletronica)
    cq.exporters.export(vis, str(SAIDA / "montagem_visualizacao.stl"), tolerance=0.1, angularTolerance=0.2)
    relatorio["malhas"], f = checar_malhas(malhas)
    falhas += f

    print("renderizando prévias...")
    grupos = botoes_coloridos()
    renderizar("previa_montagem", [(base, GRAFITE), (pes, TPU), (tampo, CINZA)] + grupos, 35, -60)
    renderizar("previa_montagem_frente", [(base, GRAFITE), (pes, TPU), (tampo, CINZA)] + grupos, 22, -100)
    renderizar("previa_tampo_cima", [(tampo, CLARO)], 90, -90)
    renderizar("previa_tampo_baixo", [(tampo, CLARO)], -60, -60)
    renderizar("previa_base", [(base, CINZA), (eletronica, VERDE)], 55, -55)
    renderizar("previa_teste_encaixe", [(teste, CLARO)], -45, -60, (900, 450))
    renderizar("previa_pes_tpu", [(pes_imp, (0.25, 0.25, 0.27))], 45, -60, (600, 450))
    renderizar("previa_teste_fixacao", [(teste_fix, CLARO), (macho.translate((0, -30, 0)), AMARELO)], 50, -70, (900, 600))
    renderizar("previa_tampao", [(gerar_tampao(24), CLARO), (gerar_tampao(30).translate((40, 0, 0)), CLARO)],
               30, -60, (700, 400))
    # A-P1.6: a lista do que se imprime sai daqui (a release copia por ela)
    relatorio["pecas_impressao"] = sorted({m.stem for m in malhas} - set(PECAS_PADRAO_NAO_IMPRIMIR))
    relatorio["origem"] = origem_da_geracao([])
    # O modelo do site mostra o display opcional (como gerar_case.py --so-web).
    aplicar_oled()
    exportar_web(gerar_base(), gerar_tampo(), pes)
    concluir(relatorio, falhas, SAIDA)


if __name__ == "__main__":
    main()

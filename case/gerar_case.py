#!/usr/bin/env python3
"""Gerador paramétrico do case do leverless (CadQuery).

Peças geradas (pasta saida/):
  - tampo        : placa com os 17 furos de botão (encaixe japonês 30/24 mm),
                   rebaixo das travas, nervuras e aba de encaixe na base.
  - base         : caixa com ressaltos para insertos M3, suportes da PCB
                   placa de expansão e abertura das portas USB-C da DevKit.
  - teste_encaixe: peça pequena para calibrar furo e rebaixo antes do tampo.
  - montagem     : só visualização (botões e eletrônica simplificados).

Corrija sempre ESTE arquivo, nunca os arquivos exportados.
Uso:  ../.venv-cad/bin/python gerar_case.py
"""

from __future__ import annotations

import itertools
import json
import math
import pathlib
import sys

import cadquery as cq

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

# Placa de expansão de bornes "MRD076A — ESP32-S3 Terminal Adapter" (comprada
# pronta, no lugar da PCB própria). Sem desenho do fabricante: contorno e
# altura vêm das cotas do anúncio (SECUNDÁRIO); furos, barramentos e bornes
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

# Inserto M3 de latão (SECUNDÁRIO): furo-guia 4.0, comprimento 5.7.
INSERTO_FURO, INSERTO_COMPR = 4.0, 5.7
PARAFUSO_FOLGA = 3.0 + 0.2              # padrão do projeto: nominal + 0.2
CABECA_PARAFUSO = 6.2                   # cabeça M3 abaulada (~5.7) + folga

# =============================================================================
# 2. Layout dos botões (mm, y para cima, origem no centro do LEFT)
# Formato Hitbox: 3 direções em linha (RIGHT mais baixo), mão direita em
# 2 fileiras escalonadas, UP para o polegar. Passos de ~29 mm entre botões de
# 24 mm, como nos projetos de referência (F500 e Flatbox, ver a pesquisa).
# =============================================================================
BOTOES = {
    # nome: (x, y, tamanho)
    "LEFT": (0.0, 0.0, 24), "DOWN": (29.0, 0.0, 24), "RIGHT": (55.5, -11.5, 24),
    "B3": (90.5, 0.0, 24), "B4": (117.0, 11.5, 24), "R1": (146.0, 11.5, 24), "L1": (175.0, 11.5, 24),
    "B1": (85.0, -31.0, 24), "B2": (111.5, -19.5, 24), "R2": (140.5, -19.5, 24), "L2": (169.5, -19.5, 24),
    "UP": (73.0, -64.5, 30),
    # auxiliares no topo, afastados dos botões de jogo
    "S1": (40.0, 48.0, 24), "S2": (72.0, 48.0, 24), "A1": (104.0, 48.0, 24),
    "L3": (136.0, 48.0, 24), "R3": (168.0, 48.0, 24),
}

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
TAMPO = 4.0
# Espaço abaixo da ponta dos terminais para o conector e a curva do fio.
# Receptáculo para aba 2.8 x 0.5 (ex.: TE 170048-2, 17.3 mm): ~20 mm com
# terminal nu e curva apertada; use 25 se for terminal isolado reto.
FOLGA_TERMINAIS = 20.0
ALTURA_INTERNA = max(b["profundidade"] for b in BOTAO.values()) - TAMPO + FOLGA_TERMINAIS
FOLGA_FURO_BOTAO = 0.3         # no diâmetro; calibrar com a peça de teste
REBAIXO_DIAM = {30: 37.0, 24: 30.0}  # ESTIMATIVA: livra as travas abertas (aba máx. + ~2.5)
FOLGA_ENCAIXE = 0.3            # entre a aba do tampo e a parede (0.3–0.5)
ABA_TAMPO_LARG, ABA_TAMPO_ALT = 2.0, 3.0
NERVURA_ESP, NERVURA_ALT = 2.0, 5.0
RESSALTO_DIAM = 8.0
SUPORTE_PCB_DIAM, SUPORTE_PCB_ALT = 7.0, 7.0
FOLGA_USB = 0.3                # face da porta USB até a face interna da parede
ABERTURA_USB = (13.0, 9.0)     # largura por porta x altura (passa o plugue)
PE_DIAM, PE_PROF = 12.0, 1.0   # rebaixo para pé de borracha de 10–12 mm
FOLGA_COMPONENTES = 1.0

# Contorno externo (y para cima)
X0, X1 = -37.5, 210.5
Y0, Y1 = -126.0, 74.0
XI0, XI1, YI0, YI1 = X0 + PAREDE, X1 - PAREDE, Y0 + PAREDE, Y1 - PAREDE

# Placa de expansão com o lado das portas USB-C junto da parede esquerda.
FOLGA_ADAPT_PAREDE = 1.0
ADAPT_OX = XI0 + FOLGA_ADAPT_PAREDE
ADAPT_OY = -101.2                       # canto inferior da placa; livre dos botões


def adapt_para_caso(xl: float, yl: float) -> tuple[float, float]:
    return ADAPT_OX + xl, ADAPT_OY + yl


Z_TAMPO_BAIXO = ALTURA_INTERNA
Z_TOPO = ALTURA_INTERNA + TAMPO
Z_PCB = SUPORTE_PCB_ALT
Z_DEVKIT = Z_PCB + ADAPT_T + ALTURA_BARRAMENTO
Z_USB = Z_DEVKIT + DEVKIT_T + ALTURA_CENTRO_USB
Z_TOPO_ELETRONICA = max(Z_PCB + ADAPT_ALTURA, Z_DEVKIT + DEVKIT_T + ALTURA_COMPONENTES_DEVKIT)


def caixa(x0, x1, y0, y1, z0, z1, raio=0.0):
    s = cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
    if raio > 0:
        s = s.edges("|Z").fillet(raio)
    return s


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
    m = RESSALTO_DIAM / 2 - 1.0
    cand = [
        (XI0 + m, YI1 - m), (XI1 - m, YI1 - m), (XI1 - m, YI0 + m),
        ((XI0 + XI1) / 2, YI1 - m), ((XI0 + XI1) / 2, YI0 + m), (XI1 - m, (YI0 + YI1) / 2),
        (XI0 + m, YI0 + m),
    ]
    cx = [adapt_para_caso(*p) for p in [(0, -FOLGA_FIOS_BORNES), (ADAPT_W, ADAPT_H + FOLGA_FIOS_BORNES)]]
    cxmin, cxmax = sorted(p[0] for p in cx)
    cymin, cymax = sorted(p[1] for p in cx)
    ok = []
    for x, y in cand:
        perto_carrier = (cxmin - m - 1 < x < cxmax + m + 1) and (cymin - m - 1 < y < cymax + m + 1)
        perto_botao = any(math.dist((x, y), (bx, by)) < BOTAO[t]["aba"] / 2 + m + 1
                          for bx, by, t in BOTOES.values())
        if not (perto_carrier or perto_botao):
            ok.append((x, y))
    return ok


RESSALTOS = posicoes_ressaltos()

# =============================================================================
# 4. Peças
# =============================================================================


def gerar_base():
    base = caixa(X0, X1, Y0, Y1, -FUNDO, ALTURA_INTERNA, RAIO_CANTO).faces("<Z").chamfer(CHANFRO_BASE)
    base = base.cut(caixa(XI0, XI1, YI0, YI1, 0, ALTURA_INTERNA + 1, RAIO_CANTO - PAREDE))
    for x, y in RESSALTOS:
        base = base.union(cilindro(x, y, 0, ALTURA_INTERNA, RESSALTO_DIAM))
        base = base.cut(cilindro(x, y, ALTURA_INTERNA - INSERTO_COMPR - 1, ALTURA_INTERNA + 1, INSERTO_FURO))
    for xl, yl in ADAPT_FUROS:
        x, y = adapt_para_caso(xl, yl)
        base = base.union(cilindro(x, y, 0, SUPORTE_PCB_ALT, SUPORTE_PCB_DIAM))
        base = base.cut(cilindro(x, y, 1.0, SUPORTE_PCB_ALT + 1, FURO_GUIA_M2))
    # Abertura única para as duas portas USB-C (UART e USB)
    ys = [adapt_para_caso(0, DEVKIT_Y0_LOCAL + u)[1] for u in USB_Y_DEVKIT]
    larg, alt = ABERTURA_USB
    base = base.cut(caixa(X0 - 1, XI0 + 1, min(ys) - larg / 2, max(ys) + larg / 2,
                          Z_USB - alt / 2, Z_USB + alt / 2))
    for x, y in [(X0 + 15, Y0 + 15), (X1 - 15, Y0 + 15), (X0 + 15, Y1 - 15), (X1 - 15, Y1 - 15)]:
        base = base.cut(cilindro(x, y, -FUNDO - 1, -FUNDO + PE_PROF, PE_DIAM))
    return base


def gerar_tampo():
    tampo = caixa(X0, X1, Y0, Y1, Z_TAMPO_BAIXO, Z_TOPO, RAIO_CANTO).faces(">Z").chamfer(CHANFRO_TAMPO)
    # Aba que encaixa por dentro das paredes
    g = FOLGA_ENCAIXE
    r_aba = RAIO_CANTO - PAREDE - g
    aba = caixa(XI0 + g, XI1 - g, YI0 + g, YI1 - g, Z_TAMPO_BAIXO - ABA_TAMPO_ALT, Z_TAMPO_BAIXO, r_aba)
    w = ABA_TAMPO_LARG
    aba = aba.cut(caixa(XI0 + g + w, XI1 - g - w, YI0 + g + w, YI1 - g - w,
                        Z_TAMPO_BAIXO - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO + 1, max(r_aba - w, 0.5)))
    # Nervuras em faixas livres entre fileiras e colunas
    z0n = Z_TAMPO_BAIXO - NERVURA_ALT
    nerv = None
    for y in (30.0, -46.0, -100.0):
        n = caixa(XI0 + g + w, XI1 - g - w, y - NERVURA_ESP / 2, y + NERVURA_ESP / 2, z0n, Z_TAMPO_BAIXO)
        nerv = n if nerv is None else nerv.union(n)
    for x in (-24.0, 72.0, 160.0, 197.0):
        nerv = nerv.union(caixa(x - NERVURA_ESP / 2, x + NERVURA_ESP / 2, YI0 + g + w, YI1 - g - w,
                                z0n, Z_TAMPO_BAIXO))
    livre = None
    for bx, by, t in BOTOES.values():
        c = cilindro(bx, by, z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, REBAIXO_DIAM[t] + 1.0)
        livre = c if livre is None else livre.union(c)
    for x, y in RESSALTOS:
        livre = livre.union(cilindro(x, y, z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, RESSALTO_DIAM + 2 * g + 1))
    tampo = tampo.union(aba.cut(livre)).union(nerv.cut(livre))
    # Furos dos botões e rebaixo das travas (deixa ESPESSURA_TRAVA de chapa)
    for bx, by, t in BOTOES.values():
        tampo = tampo.cut(cilindro(bx, by, z0n - 1, Z_TOPO + 1, BOTAO[t]["furo"] + FOLGA_FURO_BOTAO))
        tampo = tampo.cut(cilindro(bx, by, z0n - 1, Z_TOPO - ESPESSURA_TRAVA, REBAIXO_DIAM[t]))
    for x, y in RESSALTOS:
        tampo = tampo.cut(cilindro(x, y, z0n - 1, Z_TOPO + 1, PARAFUSO_FOLGA))
        tampo = tampo.cut(cilindro(x, y, Z_TOPO - 2.0, Z_TOPO + 1, CABECA_PARAFUSO))
    return tampo


def gerar_teste_encaixe():
    """Calibra furo e chapa antes de imprimir o tampo. Fileira de cima: furos
    de 24 mm com 3 folgas (24.1 / 24.3 / 24.5) e chapa de 2.5. Fileira de
    baixo: 24.3 com chapa de 2.0 e 3.0, e o furo de 30 (30.3, chapa 2.5).
    Mais um ressalto com inserto M3. Imprima com a face de cima na mesa."""
    # (tamanho, x, y, furo, chapa)
    furos = [(24, 0.0, 22.0, 24.1, 2.5), (24, 32.0, 22.0, 24.3, 2.5), (24, 64.0, 22.0, 24.5, 2.5),
             (24, 0.0, -22.0, 24.3, 2.0), (24, 32.0, -22.0, 24.3, 3.0), (30, 70.0, -22.0, 30.3, 2.5)]
    p = caixa(-20, 92, -48, 46, 0, TAMPO, 3)
    for t, x, y, furo, chapa in furos:
        p = p.cut(cilindro(x, y, -1, TAMPO + 1, furo))
        p = p.cut(cilindro(x, y, -1, TAMPO - chapa, REBAIXO_DIAM[t]))
    # Ressalto com inserto M3, pendurado como os da base
    p = p.union(cilindro(84, 38, -8, 0, RESSALTO_DIAM))
    p = p.cut(cilindro(84, 38, -9, -8 + INSERTO_COMPR + 1, INSERTO_FURO))
    # Furo / chapa em relevo na face de baixo, espelhado para ler por baixo
    for t, x, y, furo, chapa in furos:
        ty = 40.5 if y > 0 else -42.5
        plano = cq.Plane(origin=(x, ty, 0), xDir=(-1, 0, 0), normal=(0, 0, -1))
        p = p.union(cq.Workplane(plano).text(f"{furo:.1f}/{chapa:.1f}", 3.2, 0.6,
                                             halign="center", valign="center"))
    return p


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
        b = cilindro(bx, by, Z_TOPO, Z_TOPO + d["acima"] - 2.6, d["aba"])
        b = b.union(cilindro(bx, by, Z_TOPO, Z_TOPO + d["acima"], d["embolo"]))
        b = b.union(cilindro(bx, by, Z_TOPO - d["profundidade"] + 6, Z_TOPO, d["corpo"]))
        botoes = b if botoes is None else botoes.union(b)
    return botoes


def partes_eletronica() -> dict:
    """Placa de expansão e DevKit em peças separadas (para as cores do GLB)."""
    zp = Z_PCB + ADAPT_T
    x0, y0 = DEVKIT_X0_LOCAL, DEVKIT_Y0_LOCAL
    zt = Z_DEVKIT + DEVKIT_T
    p = {}
    p["placa_expansao"] = caixa_local(0, ADAPT_W, 0, ADAPT_H, Z_PCB, zp)
    bornes = None
    for b0, b1 in ADAPT_BORNES_Y:
        c = caixa_local(*ADAPT_BORNES_X, b0, b1, zp, Z_PCB + ADAPT_ALTURA)
        bornes = c if bornes is None else bornes.union(c)
    p["bornes"] = bornes
    barr = None
    for yr in (y0 + (DEVKIT_W - 25.4) / 2, y0 + (DEVKIT_W + 25.4) / 2):
        c = caixa_local(x0 + 0.6, x0 + 0.6 + 55.9, yr - 1.27, yr + 1.27, zp, Z_DEVKIT)
        barr = c if barr is None else barr.union(c)
    p["barramentos"] = barr
    p["devkit"] = caixa_local(x0, x0 + DEVKIT_L, y0, y0 + DEVKIT_W, Z_DEVKIT, zt)
    p["modulo_wroom"] = caixa_local(x0 + DEVKIT_L - 25.5, x0 + DEVKIT_COMPR_ANTENA,
                                    y0 + (DEVKIT_W - 18) / 2, y0 + (DEVKIT_W + 18) / 2, zt, zt + 3.1)
    usb = None
    for u in USB_Y_DEVKIT:
        c = caixa_local(x0 - USB_ALEM_BORDA, x0 + 7.3, y0 + u - 4.5, y0 + u + 4.5,
                        zt, zt + 2 * ALTURA_CENTRO_USB)
        usb = c if usb is None else usb.union(c)
    p["portas_usb"] = usb
    return p


def gerar_visualizacao():
    """Botões e eletrônica, só para ver o conjunto."""
    botoes = gerar_botoes()
    eletronica = None
    for peca in partes_eletronica().values():
        eletronica = peca if eletronica is None else eletronica.union(peca)
    return botoes, eletronica


# =============================================================================
# 5. Verificações (param o script com erro se algo falhar)
# =============================================================================


def verificar(base, tampo, botoes, eletronica):
    relatorio, falhas = {}, []

    # Espaçamento: abas oficiais não podem se tocar (folga mínima 1 mm)
    pior = min(
        (math.dist(p[:2], q[:2]) - (BOTAO[p[2]]["aba"] + BOTAO[q[2]]["aba"]) / 2, a, b)
        for (a, p), (b, q) in itertools.combinations(BOTOES.items(), 2)
    )
    relatorio["menor_folga_entre_abas_mm"] = round(pior[0], 2)
    relatorio["par_mais_proximo"] = pior[1:]
    if pior[0] < 1.0:
        falhas.append(f"abas de {pior[1]} e {pior[2]} a {pior[0]:.2f} mm")

    # Botões dentro do tampo, longe da parede
    for nome, (x, y, t) in BOTOES.items():
        r = REBAIXO_DIAM[t] / 2 + 1
        if not (XI0 + r < x < XI1 - r and YI0 + r < y < YI1 - r):
            falhas.append(f"{nome} perto demais da parede")

    # Cabe na mesa
    for nome, peca in (("base", base), ("tampo", tampo)):
        bb = peca.val().BoundingBox()
        relatorio[f"{nome}_mm"] = [round(bb.xlen, 1), round(bb.ylen, 1), round(bb.zlen, 1)]
        if bb.xlen > MESA[0] - MARGEM_MESA or bb.ylen > MESA[1] - MARGEM_MESA:
            falhas.append(f"{nome} não cabe na mesa {MESA}")

    # Interferências 3D (volume da interseção)
    def vol(a, b):
        try:
            return a.intersect(b).val().Volume()
        except Exception:
            return 0.0

    zona_placa = caixa_local(0, ADAPT_W, -FOLGA_FIOS_BORNES, ADAPT_H + FOLGA_FIOS_BORNES,
                             Z_PCB, Z_TOPO_ELETRONICA + FOLGA_COMPONENTES)
    checagens = {
        "botoes_x_zona_placa_e_fios": vol(botoes, zona_placa),
        "botoes_x_base": vol(botoes, base),
        "botoes_x_eletronica": vol(botoes, eletronica),
        "eletronica_x_base": vol(eletronica, base),
        "eletronica_x_tampo": vol(eletronica, tampo),
    }
    relatorio["interferencias_mm3"] = {k: round(v, 3) for k, v in checagens.items()}
    falhas += [f"interferência {k}: {v:.2f} mm³" for k, v in checagens.items() if v > 0.01]

    # Folga sob os terminais dos botões e acima da eletrônica
    fundo_terminais = min(Z_TOPO - BOTAO[t]["profundidade"] for *_, t in BOTOES.values())
    relatorio["folga_terminais_ao_fundo_mm"] = round(fundo_terminais, 1)
    relatorio["folga_eletronica_ao_tampo_mm"] = round(Z_TAMPO_BAIXO - NERVURA_ALT - Z_TOPO_ELETRONICA, 1)
    if fundo_terminais < FOLGA_TERMINAIS - 0.01:
        falhas.append("pouco espaço para os conectores sob os botões")
    if relatorio["folga_eletronica_ao_tampo_mm"] < FOLGA_COMPONENTES:
        falhas.append("eletrônica encosta nas nervuras do tampo")
    usb_face = adapt_para_caso(DEVKIT_X0_LOCAL - USB_ALEM_BORDA, 0)[0]
    relatorio["portas_usb_ate_face_externa_mm"] = round(usb_face - X0, 1)

    relatorio["ressaltos"] = [[round(x, 1), round(y, 1)] for x, y in RESSALTOS]
    relatorio["altura_total_mm"] = round(FUNDO + ALTURA_INTERNA + TAMPO, 1)
    relatorio["centro_usb_acima_do_fundo_mm"] = round(Z_USB, 1)
    return relatorio, falhas


# =============================================================================
# 6. Exportação
# =============================================================================


def exportar(nome, peca, tol=0.05):
    for ext in ("step", "stl", "3mf"):
        cq.exporters.export(peca, str(SAIDA / f"{nome}.{ext}"), tolerance=tol, angularTolerance=0.1) \
            if ext != "step" else cq.exporters.export(peca, str(SAIDA / f"{nome}.{ext}"))


def renderizar(nome, partes, elev, azim, tamanho=(1100, 800), ss=2):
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
    im.resize(tamanho, Image.LANCZOS).save(SAIDA / f"{nome}.png")



# =============================================================================
# 7. Esquema de ligação (SVG), visto de cima com o tampo transparente
# =============================================================================

# Bornes da placa de expansão, da borda das portas USB-C para a da antena.
# Fileira "IO": lida na foto do anúncio. Fileira "TX/RX": DEDUZIDA da pinagem
# da DevKit (J3), não aparece na foto — conferir na placa.
BORNES_IO = ["GND", "5V", "IO14", "IO13", "IO12", "IO11", "IO10", "IO9", "IO46", "IO3", "IO8",
             "IO18", "IO17", "IO16", "IO15", "IO7", "IO6", "IO5", "IO4", "RST", "3.3V", "3.3V"]
BORNES_TXRX = ["GND", "GND", "IO19", "IO20", "IO21", "IO47", "IO48", "IO45", "IO0", "IO35", "IO36",
               "IO37", "IO38", "IO39", "IO40", "IO41", "IO42", "IO2", "IO1", "RX", "TX", "GND"]
PASSO_BORNE = 3.5
COR_GRUPO = {"direcionais": "#2b6cb0", "ataque": "#c53030", "auxiliares": "#b7791f"}


def ler_pinout() -> dict[str, int]:
    """Botão -> GPIO, lido da tabela de docs/pinout.md (fonte da verdade)."""
    import re
    texto = (AQUI.parent / "docs" / "pinout.md").read_text()
    gpio = {}
    for linha in texto.splitlines():
        cel = [c.strip() for c in linha.strip().strip("|").split("|")]
        if len(cel) >= 4 and cel[0] in BOTOES and re.fullmatch(r"\d+", cel[3]):
            gpio[cel[0]] = int(cel[3])
    faltam = set(BOTOES) - set(gpio)
    if faltam:
        raise SystemExit(f"pinout.md sem GPIO para: {sorted(faltam)}")
    return gpio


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


def tabela_ligacao() -> list[dict]:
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
    assert sorted(CADEIA_GND) == sorted(BOTOES), "CADEIA_GND precisa ter todos os botões"
    return CADEIA_GND


def gerar_esquema_svg(destino: pathlib.Path):
    esc, mg, mg_esq = 3.2, 30.0, 60.0
    W = (X1 - X0) * esc + mg + mg_esq
    H = (Y1 - Y0) * esc + 2 * mg + 120

    def P(x, y):
        return (x - X0) * esc + mg_esq, (Y1 - y) * esc + mg

    def rect(x0, y0, x1, y1, **kw):
        (a, b), (c, d) = P(x0, y1), P(x1, y0)
        attrs = " ".join(f'{k.replace("_", "-")}="{v}"' for k, v in kw.items())
        return f'<rect x="{a:.1f}" y="{b:.1f}" width="{c - a:.1f}" height="{d - b:.1f}" {attrs}/>'

    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W:.0f} {H:.0f}" '
           f'font-family="Helvetica, Arial, sans-serif">',
           f'<rect width="{W:.0f}" height="{H:.0f}" fill="#ffffff"/>']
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
    linhas = tabela_ligacao()
    for l in linhas:
        _, _, tx, ty = posicao_borne(l["borne"])
        bx, by, _ = BOTOES[l["botao"]]
        (x1_, y1_), (x2_, y2_) = P(tx, ty), P(bx, by)
        out.append(f'<line x1="{x1_:.1f}" y1="{y1_:.1f}" x2="{x2_:.1f}" y2="{y2_:.1f}" '
                   f'stroke="{COR_GRUPO[l["grupo"]]}" stroke-width="2" opacity="0.85"/>')
        usados.add(l["borne"])
    # bornes com rótulo
    for fileira, lista, _ in FILEIRAS_BORNES:
        for i, rot in enumerate(lista):
            x_, y_ = P(*xy_borne(fileira, i))
            ativo = rot in usados and (rot != "GND" or (fileira == "IO" and i == 0))
            cor = "#38a169" if ativo else "#2f855a"
            out.append(f'<rect x="{x_ - 5:.1f}" y="{y_ - 5:.1f}" width="10" height="10" rx="2" fill="{cor}" '
                       f'stroke="{"#fff" if ativo else "#22543d"}" stroke-width="{1.5 if ativo else 0.6}"/>')
            dy = -9 if fileira == "IO" else 9
            out.append(f'<text transform="translate({x_ + 3:.1f},{y_ + dy:.1f}) rotate(-90)" '
                       f'font-size="8.5" text-anchor="{"start" if dy < 0 else "end"}" '
                       f'fill="{"#e2e8f0" if not ativo else "#ffffff"}" '
                       f'font-weight="{"bold" if ativo else "normal"}">{rot}</text>')
    # botões
    for l in linhas:
        bx, by, t = BOTOES[l["botao"]]
        x_, y_ = P(bx, by)
        r = BOTAO[t]["aba"] / 2 * esc
        out.append(f'<circle cx="{x_:.1f}" cy="{y_:.1f}" r="{r:.1f}" fill="#ffffff" '
                   f'stroke="{COR_GRUPO[l["grupo"]]}" stroke-width="3"/>')
        out.append(f'<text x="{x_:.1f}" y="{y_ - 2:.1f}" font-size="14" font-weight="bold" '
                   f'text-anchor="middle" fill="#1a202c">{l["botao"]}</text>')
        out.append(f'<text x="{x_:.1f}" y="{y_ + 13:.1f}" font-size="11" text-anchor="middle" '
                   f'fill="{COR_GRUPO[l["grupo"]]}">IO{l["gpio"]}</text>')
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


# =============================================================================
# 8. Modelo para a web (GLB colorido + cópia .glb.gz para o visualizador)
# =============================================================================
VISUALIZADOR = AQUI.parent / "docs" / "visualizador"


def exportar_web(base, tampo):
    from glb_web import exportar_glb

    grafite, cinza = (0.16, 0.17, 0.19), (0.30, 0.32, 0.36)
    cores_grupo = {"direcionais": (0.93, 0.93, 0.92), "ataque": (0.80, 0.12, 0.12),
                   "auxiliares": (0.95, 0.70, 0.10)}
    partes = [("base", base, grafite, 0.0, 0.7), ("tampo", tampo, cinza, 0.0, 0.55)]
    for grupo, nomes in GRUPOS_BOTOES.items():
        partes.append((f"botoes_{grupo}", gerar_botoes(nomes), cores_grupo[grupo], 0.0, 0.35))
    cores_el = {"placa_expansao": ((0.08, 0.08, 0.09), 0.0, 0.6),
                "bornes": ((0.10, 0.55, 0.25), 0.0, 0.5),
                "barramentos": ((0.05, 0.05, 0.05), 0.0, 0.6),
                "devkit": ((0.10, 0.13, 0.22), 0.0, 0.5),
                "modulo_wroom": ((0.75, 0.76, 0.78), 0.8, 0.35),
                "portas_usb": ((0.80, 0.80, 0.82), 0.9, 0.3)}
    for nome, peca in partes_eletronica().items():
        cor, metal, rug = cores_el[nome]
        partes.append((nome, peca, cor, metal, rug))
    resumo = exportar_glb(partes, SAIDA / "montagem_web.glb", VISUALIZADOR / "leverless.glb.gz")
    print("GLB web:", sum(resumo.values()), "triângulos,",
          round((SAIDA / "montagem_web.glb").stat().st_size / 1e6, 2), "MB,",
          round((VISUALIZADOR / "leverless.glb.gz").stat().st_size / 1e6, 2), "MB comprimido")


def main():
    SAIDA.mkdir(exist_ok=True)
    if "--so-web" in sys.argv:
        exportar_web(gerar_base(), gerar_tampo())
        return
    gerar_esquema_svg(AQUI.parent / "docs" / "esquema_ligacao.svg")
    if "--so-esquema" in sys.argv:
        print("esquema gerado em docs/esquema_ligacao.svg")
        return
    print("gerando peças...")
    base, tampo, teste = gerar_base(), gerar_tampo(), gerar_teste_encaixe()
    botoes, eletronica = gerar_visualizacao()

    relatorio, falhas = verificar(base, tampo, botoes, eletronica)

    exportar("base", base)
    exportar("tampo", tampo)
    exportar("teste_encaixe", teste)
    montagem = (cq.Assembly(name="leverless")
                .add(base, name="base", color=cq.Color(0.20, 0.22, 0.26))
                .add(tampo, name="tampo", color=cq.Color(0.85, 0.86, 0.88))
                .add(botoes, name="botoes", color=cq.Color(0.85, 0.15, 0.15))
                .add(eletronica, name="eletronica", color=cq.Color(0.10, 0.45, 0.25)))
    montagem.save(str(SAIDA / "montagem.step"))
    montagem.save(str(SAIDA / "montagem.glb"), "GLTF")
    vis = base.union(tampo).union(botoes).union(eletronica)
    cq.exporters.export(vis, str(SAIDA / "montagem_visualizacao.stl"), tolerance=0.1, angularTolerance=0.2)

    exportar_web(base, tampo)
    print("renderizando prévias...")
    cinza, claro, verm, verde = (0.30, 0.32, 0.36), (0.88, 0.89, 0.91), (0.85, 0.18, 0.18), (0.15, 0.55, 0.30)
    grafite, branco, amarelo = (0.17, 0.18, 0.20), (0.93, 0.93, 0.92), (0.95, 0.72, 0.12)
    grupos = [(gerar_botoes(GRUPOS_BOTOES["direcionais"]), branco),
              (gerar_botoes(GRUPOS_BOTOES["ataque"]), verm),
              (gerar_botoes(GRUPOS_BOTOES["auxiliares"]), amarelo)]
    renderizar("previa_montagem", [(base, grafite), (tampo, cinza)] + grupos, 35, -60)
    renderizar("previa_montagem_frente", [(base, grafite), (tampo, cinza)] + grupos, 22, -100)
    renderizar("previa_tampo_cima", [(tampo, claro)], 90, -90)
    renderizar("previa_tampo_baixo", [(tampo, claro)], -60, -60)
    renderizar("previa_base", [(base, cinza), (eletronica, verde)], 55, -55)
    renderizar("previa_teste_encaixe", [(teste, claro)], -45, -60, (900, 450))

    (SAIDA / "relatorio.json").write_text(json.dumps(relatorio, indent=2, ensure_ascii=False) + "\n")
    print(json.dumps(relatorio, indent=2, ensure_ascii=False))
    if falhas:
        print("FALHAS:\n  " + "\n  ".join(falhas))
        sys.exit(1)
    print("ok: todas as verificações passaram")


if __name__ == "__main__":
    main()

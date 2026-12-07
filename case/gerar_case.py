#!/usr/bin/env python3
"""Gerador paramétrico do case do leverless (CadQuery).

Peças geradas (pasta saida/):
  - tampo        : placa com os 17 furos de botão (encaixe japonês 30/24 mm),
                   rebaixo das travas, nervuras e aba de encaixe na base.
  - base         : caixa com ressaltos para insertos M3, suportes da PCB
                   carrier e abertura das portas USB-C da DevKitC-1.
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

# Botões japoneses de encaixe. OFICIAL: desenhos Seimitsu PS-14-G / PS-14-D
# (https://seimitsu.co.jp/button/). Sanwa OBSF usa o mesmo furo (SECUNDÁRIO).
BOTAO = {
    30: dict(furo=30.0, aba=34.5, embolo=26.2, acima=5.2, corpo=29.8, profundidade=33.2),
    24: dict(furo=24.0, aba=26.7, embolo=20.0, acima=4.5, corpo=23.6, profundidade=32.5),
}
# Faixa de chapa que a trava aceita: Seimitsu 1.2–3.0 (OFICIAL), Sanwa 2–3.9
# (SECUNDÁRIO). Valor comum às duas marcas: 2.5 mm.
ESPESSURA_TRAVA = 2.5

# PCB carrier (hardware/leverless_carrier.kicad_pcb): 100 x 75 mm, furos M3 a
# 4 mm dos cantos. Coordenadas locais do KiCad (x para a direita, y para baixo).
CARRIER_W, CARRIER_H, CARRIER_T = 100.0, 75.0, 1.6
CARRIER_FUROS = [(4.0, 4.0), (96.0, 4.0), (4.0, 71.0), (96.0, 71.0)]
# DevKitC-1 v1.1 (DXF oficial Espressif): 25.4 x 62.865 mm; borda USB 1 mm
# além da carrier (y local = 76.0); portas com centro em x = 6.0 ("UART") e
# 19.4 ("USB") a partir da borda esquerda da DevKit, faces ~0.87 mm além da borda.
DEVKIT_W, DEVKIT_L, DEVKIT_T = 25.4, 62.865, 1.6
DEVKIT_X0_LOCAL = 38.57 - 1.27          # J1 (x = 38.57) fica a 1.27 da borda
DEVKIT_BORDA_USB_LOCAL = 68.04 + 7.96   # pino 22 a 7.96 mm da borda USB
USB_X_DEVKIT = (6.0, 19.4)
USB_ALEM_BORDA = 0.87
# ESTIMATIVA / LACUNA: altura do barramento fêmea (8.5 provisório) e da
# porta USB-C. Medir com paquímetro e ajustar aqui.
ALTURA_BARRAMENTO = 8.5
ALTURA_CENTRO_USB = 1.6                 # centro da porta acima da DevKit
# JST-XH B2B-XH-A: 9.8 mm montado (OFICIAL, datasheet JST); + plugue e fio.
ALTURA_JST_COM_PLUGUE = 18.0            # ESTIMATIVA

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
ALTURA_INTERNA = 42.0          # do fundo ao lado de baixo do tampo
TAMPO = 4.0
FOLGA_FURO_BOTAO = 0.3         # no diâmetro; calibrar com a peça de teste
REBAIXO_DIAM = {30: 36.0, 24: 28.5}  # ESTIMATIVA: livra as travas abertas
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

# Carrier girada para a borda USB ficar virada para a parede esquerda:
# caso_x = ox - y_local, caso_y = oy - x_local.
CARRIER_OX = XI0 + DEVKIT_BORDA_USB_LOCAL + USB_ALEM_BORDA + FOLGA_USB
CARRIER_OY = -14.35


def carrier_para_caso(xl: float, yl: float) -> tuple[float, float]:
    return CARRIER_OX - yl, CARRIER_OY - xl


Z_TAMPO_BAIXO = ALTURA_INTERNA
Z_TOPO = ALTURA_INTERNA + TAMPO
Z_PCB = SUPORTE_PCB_ALT
Z_DEVKIT = Z_PCB + CARRIER_T + ALTURA_BARRAMENTO
Z_USB = Z_DEVKIT + DEVKIT_T + ALTURA_CENTRO_USB


def caixa(x0, x1, y0, y1, z0, z1, raio=0.0):
    s = cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))
    if raio > 0:
        s = s.edges("|Z").fillet(raio)
    return s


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
    cx = [carrier_para_caso(*p) for p in [(0, 0), (CARRIER_W, CARRIER_H)]]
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
    base = caixa(X0, X1, Y0, Y1, -FUNDO, ALTURA_INTERNA, RAIO_CANTO)
    base = base.cut(caixa(XI0, XI1, YI0, YI1, 0, ALTURA_INTERNA + 1, RAIO_CANTO - PAREDE))
    for x, y in RESSALTOS:
        base = base.union(cilindro(x, y, 0, ALTURA_INTERNA, RESSALTO_DIAM))
        base = base.cut(cilindro(x, y, ALTURA_INTERNA - INSERTO_COMPR - 1, ALTURA_INTERNA + 1, INSERTO_FURO))
    for xl, yl in CARRIER_FUROS:
        x, y = carrier_para_caso(xl, yl)
        base = base.union(cilindro(x, y, 0, SUPORTE_PCB_ALT, SUPORTE_PCB_DIAM))
        base = base.cut(cilindro(x, y, SUPORTE_PCB_ALT - INSERTO_COMPR - 1, SUPORTE_PCB_ALT + 1, INSERTO_FURO))
    # Abertura única para as duas portas USB-C (UART e USB)
    ys = [carrier_para_caso(DEVKIT_X0_LOCAL + u, 0)[1] for u in USB_X_DEVKIT]
    larg, alt = ABERTURA_USB
    base = base.cut(caixa(X0 - 1, XI0 + 1, min(ys) - larg / 2, max(ys) + larg / 2,
                          Z_USB - alt / 2, Z_USB + alt / 2))
    for x, y in [(X0 + 15, Y0 + 15), (X1 - 15, Y0 + 15), (X0 + 15, Y1 - 15), (X1 - 15, Y1 - 15)]:
        base = base.cut(cilindro(x, y, -FUNDO - 1, -FUNDO + PE_PROF, PE_DIAM))
    return base


def gerar_tampo():
    tampo = caixa(X0, X1, Y0, Y1, Z_TAMPO_BAIXO, Z_TOPO, RAIO_CANTO)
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
        c = cilindro(bx, by, z0n - ABA_TAMPO_ALT - 1, Z_TAMPO_BAIXO, REBAIXO_DIAM[t] + 2)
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
    """Um furo de 30 e dois de 24 mm, com chapa de 2.0 / 2.5 / 3.0 mm na trava,
    mais um furo de inserto M3. Imprima com a face de cima na mesa."""
    # Tudo o que sai da chapa fica na face de baixo, como no tampo real, para a
    # face de cima ir lisa na mesa da impressora.
    pecas = [(30, 0.0, 2.5), (24, 40.0, 2.0), (24, 72.0, 3.0)]
    p = caixa(-22, 90, -27, 27, 0, TAMPO, 3)
    for t, x, chapa in pecas:
        p = p.cut(cilindro(x, 0, -1, TAMPO + 1, BOTAO[t]["furo"] + FOLGA_FURO_BOTAO))
        p = p.cut(cilindro(x, 0, -1, TAMPO - chapa, REBAIXO_DIAM[t]))
    # Ressalto com inserto M3, pendurado como os da base
    p = p.union(cilindro(-14, 18, -8, 0, RESSALTO_DIAM))
    p = p.cut(cilindro(-14, 18, -9, -8 + INSERTO_COMPR + 1, INSERTO_FURO))
    # Espessura de chapa de cada furo em relevo na face de baixo, espelhada
    # para ser lida olhando a peça por baixo
    for t, x, chapa in pecas:
        plano = cq.Plane(origin=(x, -23.5, 0), xDir=(-1, 0, 0), normal=(0, 0, -1))
        p = p.union(cq.Workplane(plano).text(f"{chapa:.1f}", 4, 0.6, halign="center", valign="center"))
    return p


def gerar_visualizacao():
    """Botões (forma do desenho Seimitsu) e eletrônica, só para ver o conjunto."""
    botoes = None
    for bx, by, t in BOTOES.values():
        d = BOTAO[t]
        b = cilindro(bx, by, Z_TOPO, Z_TOPO + d["acima"] - 2.6, d["aba"])
        b = b.union(cilindro(bx, by, Z_TOPO, Z_TOPO + d["acima"], d["embolo"]))
        b = b.union(cilindro(bx, by, Z_TOPO - d["profundidade"] + 6, Z_TOPO, d["corpo"]))
        botoes = b if botoes is None else botoes.union(b)
    (ax, ay), (bx_, by_) = carrier_para_caso(0, 0), carrier_para_caso(CARRIER_W, CARRIER_H)
    pcb = caixa(min(ax, bx_), max(ax, bx_), min(ay, by_), max(ay, by_), Z_PCB, Z_PCB + CARRIER_T)
    (dx0, dy0) = carrier_para_caso(DEVKIT_X0_LOCAL, DEVKIT_BORDA_USB_LOCAL)
    (dx1, dy1) = carrier_para_caso(DEVKIT_X0_LOCAL + DEVKIT_W, DEVKIT_BORDA_USB_LOCAL - DEVKIT_L)
    devkit = caixa(min(dx0, dx1), max(dx0, dx1), min(dy0, dy1), max(dy0, dy1), Z_DEVKIT, Z_DEVKIT + DEVKIT_T)
    soquetes = None
    for xl in (38.57, 61.43):
        (sx0, sy0), (sx1, sy1) = carrier_para_caso(xl - 1.27, 13.43), carrier_para_caso(xl + 1.27, 69.31)
        s = caixa(min(sx0, sx1), max(sx0, sx1), min(sy0, sy1), max(sy0, sy1), Z_PCB + CARRIER_T, Z_DEVKIT)
        soquetes = s if soquetes is None else soquetes.union(s)
    return botoes, pcb.union(soquetes).union(devkit)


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

    (ax, ay), (bx_, by_) = carrier_para_caso(0, 0), carrier_para_caso(CARRIER_W, CARRIER_H)
    zona_carrier = caixa(min(ax, bx_), max(ax, bx_), min(ay, by_), max(ay, by_),
                         Z_PCB, Z_PCB + CARRIER_T + ALTURA_JST_COM_PLUGUE)
    checagens = {
        "botoes_x_zona_jst_carrier": vol(botoes, zona_carrier),
        "botoes_x_base": vol(botoes, base),
        "botoes_x_eletronica": vol(botoes, eletronica),
        "eletronica_x_base": vol(eletronica, base),
        "eletronica_x_tampo": vol(eletronica, tampo),
    }
    relatorio["interferencias_mm3"] = {k: round(v, 3) for k, v in checagens.items()}
    falhas += [f"interferência {k}: {v:.2f} mm³" for k, v in checagens.items() if v > 0.01]

    # Folga sob os terminais dos botões e acima do plugue JST
    fundo_terminais = min(Z_TOPO - BOTAO[t]["profundidade"] for *_, t in BOTOES.values())
    relatorio["folga_terminais_ao_fundo_mm"] = round(fundo_terminais, 1)
    relatorio["folga_jst_ao_tampo_mm"] = round(Z_TAMPO_BAIXO - NERVURA_ALT - (Z_PCB + CARRIER_T + ALTURA_JST_COM_PLUGUE), 1)
    if fundo_terminais < 8:
        falhas.append("pouco espaço para os conectores sob os botões")
    if relatorio["folga_jst_ao_tampo_mm"] < FOLGA_COMPONENTES:
        falhas.append("plugues JST encostam nas nervuras do tampo")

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

    zbuf = np.full((H, W), -np.inf); img = np.ones((H, W, 3))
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


def main():
    SAIDA.mkdir(exist_ok=True)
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

    print("renderizando prévias...")
    cinza, claro, verm, verde = (0.30, 0.32, 0.36), (0.88, 0.89, 0.91), (0.85, 0.18, 0.18), (0.15, 0.55, 0.30)
    renderizar("previa_montagem", [(base, cinza), (tampo, claro), (botoes, verm)], 35, -60)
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

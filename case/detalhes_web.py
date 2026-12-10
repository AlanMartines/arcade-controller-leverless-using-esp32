"""Detalhes só visuais para o modelo web (docs/visualizador/).

Monta, com malhas trimesh diretas (bem mais rápidas que o CadQuery para peças
pequenas e fios), uma réplica ilustrativa da montagem:
  - botões: êmbolo, aro, corpo com travas, microswitch, abas e terminais
    fêmea crimpados (com o termorretrátil da cor do fio);
  - fios: um por botão, do terminal de sinal até o borne do GPIO dele (tabela
    de docs/pinout.md), e a cadeia de GND em preto (CADEIA_GND);
  - placa de expansão: cada borne com parafuso e furo de entrada do fio;
  - com --carrier-v2, a carrier do projeto (dois fios por botão até o borne
    dele, JST NH da alavanca, barra EXP do display, USB-C da placa);
  - DevKit: módulo WROOM com blindagem e antena, portas USB-C, BOOT/RST,
    LED, chips e pontas dos pinos.

As posições e os tamanhos principais vêm das mesmas constantes do case
(gerar_case.py). Os detalhes pequenos (chips, LED, microswitch, terminais) são
ILUSTRATIVOS: servem para ver como a montagem fica, não para fabricar.

Coordenadas em mm, Z para cima (como no CAD); glb_web.py converte para glTF.

Fios no modo "Abrir" do visualizador: cada vértice sobe junto com os botões
conforme a sua altura. Abaixo de FIO_FIXO_Z fica parado (preso nos bornes);
acima de FIO_SOBE_Z sobe inteiro (preso nos botões); entre os dois, estica.
O app.js usa os mesmos valores. Para o fio não deformar, a faixa entre os dois
só pode ser cruzada num trecho VERTICAL (os anéis do tubo ficam horizontais e
sobem por igual): tubo() confere isso e para com erro se não for assim.
"""
from __future__ import annotations

import math

import numpy as np
import trimesh

FIO_FIXO_Z = 13.3          # acima de tudo o que fica preso na placa (entrada do borne + raio)
FIO_SOBE_Z = 13.9          # abaixo de tudo o que fica preso nos botões
RAIO_FIO = 0.75            # fio AWG 22–24 com isolação (~1.5 mm)

# Cores sRGB 0–1 dos fios de sinal (ordem do pinout) e do GND.
CORES_FIOS = {
    "vermelho": (0.80, 0.10, 0.10), "laranja": (0.95, 0.45, 0.08),
    "amarelo": (0.95, 0.80, 0.10), "verde": (0.12, 0.60, 0.22),
    "azul": (0.12, 0.35, 0.85), "roxo": (0.50, 0.20, 0.70),
    "branco": (0.92, 0.92, 0.90), "cinza": (0.55, 0.56, 0.58),
    "marrom": (0.45, 0.26, 0.12), "rosa": (0.95, 0.45, 0.65),
}
COR_GND = (0.05, 0.05, 0.05)

METAL = ((0.80, 0.81, 0.83), 0.9, 0.3)
LATAO = ((0.80, 0.66, 0.36), 0.9, 0.35)
OURO = ((0.85, 0.68, 0.25), 1.0, 0.3)
ESCURO = ((0.04, 0.04, 0.05), 0.0, 0.8)
PLASTICO_PRETO = ((0.07, 0.07, 0.08), 0.0, 0.55)


# ------------------------------------------------------------ primitivas ----

def caixa(x0, x1, y0, y1, z0, z1) -> trimesh.Trimesh:
    m = trimesh.creation.box(extents=(x1 - x0, y1 - y0, z1 - z0))
    m.apply_translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
    m.unmerge_vertices()  # arestas vivas: cada face com as próprias normais
    return m


def cilindro(r0, r1, z0, z1, n=32) -> trimesh.Trimesh:
    """Tronco de cone no eixo Z (r0 embaixo, r1 em cima), lados suaves e
    tampas com vértices próprios (aresta viva)."""
    a = np.linspace(0, 2 * np.pi, n, endpoint=False)
    c, s = np.cos(a), np.sin(a)
    vb = np.c_[r0 * c, r0 * s, np.full(n, z0)]
    vt = np.c_[r1 * c, r1 * s, np.full(n, z1)]
    v = np.vstack([vb, vt, vb, vt, [[0, 0, z0], [0, 0, z1]]])
    i = np.arange(n)
    j = (i + 1) % n
    lado = np.r_[np.c_[i, j, n + j], np.c_[i, n + j, n + i]]
    cb, ct = 4 * n, 4 * n + 1
    baixo = np.c_[np.full(n, cb), 2 * n + j, 2 * n + i]
    cima = np.c_[np.full(n, ct), 3 * n + i, 3 * n + j]
    return trimesh.Trimesh(v, np.r_[lado, baixo, cima], process=False)


def cil(x, y, z0, z1, r, n=32, r_topo=None) -> trimesh.Trimesh:
    m = cilindro(r, r if r_topo is None else r_topo, z0, z1, n)
    m.apply_translation((x, y, 0))
    return m


def cil_x(x0, x1, y, z, r, n=24) -> trimesh.Trimesh:
    """Cilindro deitado no eixo X."""
    m = cilindro(r, r, 0, x1 - x0, n)
    m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, (0, 1, 0)))
    m.apply_translation((x0, y, z))
    return m


def suavizar(pontos, voltas=4):
    """Chaikin: arredonda as quinas mantendo as pontas."""
    p = np.asarray(pontos, dtype=float)
    for _ in range(voltas):
        q = [p[0]]
        for a, b in zip(p[:-1], p[1:]):
            q += [0.75 * a + 0.25 * b, 0.25 * a + 0.75 * b]
        q.append(p[-1])
        p = np.array(q)
    return p


def reamostrar(p, passo=1.2):
    seg = np.linalg.norm(np.diff(p, axis=0), axis=1)
    s = np.r_[0, np.cumsum(seg)]
    n = max(2, int(math.ceil(s[-1] / passo)) + 1)
    t = np.linspace(0, s[-1], n)
    return np.c_[[np.interp(t, s, p[:, k]) for k in range(3)]].T


def tubo(pontos, r=RAIO_FIO, n=12) -> trimesh.Trimesh:
    """Tubo (fio) ao longo de uma polilinha, com transporte paralelo do
    referencial (sem torção) e tampas nas pontas."""
    p = reamostrar(suavizar(pontos))
    tg = np.gradient(p, axis=0)
    tg /= np.linalg.norm(tg, axis=1)[:, None]
    # Na faixa de esticar (com a margem do raio), só trechos verticais.
    faixa = (p[:, 2] > FIO_FIXO_Z - r - 0.05) & (p[:, 2] < FIO_SOBE_Z + r + 0.05)
    tortos = faixa & (np.abs(tg[:, 2]) < 0.995)
    if tortos.any():
        raise ValueError(f"fio cruza a faixa de esticar fora de um trecho vertical perto de {p[tortos][0].round(1)}")
    ref = np.array([0, 0, 1.0]) if abs(tg[0][2]) < 0.9 else np.array([1.0, 0, 0])
    nrm = np.cross(tg[0], ref)
    nrm /= np.linalg.norm(nrm)
    a = np.linspace(0, 2 * np.pi, n, endpoint=False)
    aneis = []
    for k in range(len(p)):
        if k:
            nrm = nrm - tg[k] * np.dot(nrm, tg[k])
            nrm /= np.linalg.norm(nrm)
        bn = np.cross(tg[k], nrm)
        aneis.append(p[k] + r * (np.outer(np.cos(a), nrm) + np.outer(np.sin(a), bn)))
    v = np.vstack(aneis)
    m = len(p)
    f = []
    for k in range(m - 1):
        for i in range(n):
            j = (i + 1) % n
            a0, a1, b0, b1 = k * n + i, k * n + j, (k + 1) * n + i, (k + 1) * n + j
            f += [(a0, a1, b1), (a0, b1, b0)]
    # tampas com vértices próprios
    v0 = len(v)
    v = np.vstack([v, aneis[0], aneis[-1], [p[0], p[-1]]])
    c0, c1 = v0 + 2 * n, v0 + 2 * n + 1
    for i in range(n):
        j = (i + 1) % n
        f.append((c0, v0 + j, v0 + i))
        f.append((c1, v0 + n + i, v0 + n + j))
    return trimesh.Trimesh(v, np.array(f), process=False)


def juntar(malhas):
    return trimesh.util.concatenate([m for m in malhas if m is not None])


# ---------------------------------------------------------------- botões ----

def _botao(g, bx, by, t):
    """Peças de um botão, por material."""
    d = g.BOTAO[t]
    z_topo, z_ponta = g.Z_TOPO, g.Z_TOPO - d["profundidade"]
    alt_aro = d["acima"] - 2.6
    r_emb = d["embolo"] / 2
    pecas = {
        # aro sobre o tampo e êmbolo com a borda chanfrada
        "cor": [cil(bx, by, z_topo, z_topo + alt_aro, d["aba"] / 2, 48, d["aba"] / 2 - 0.6),
                cil(bx, by, z_topo, z_topo + d["acima"] - 0.6, r_emb, 48),
                cil(bx, by, z_topo + d["acima"] - 0.6, z_topo + d["acima"], r_emb, 48, r_emb - 0.6)],
        # corpo embaixo do tampo, com as duas travas de encaixe
        "corpo": [cil(bx, by, z_ponta + 13, g.Z_TAMPO_BAIXO, d["corpo"] / 2, 40)],
        "micro": [caixa(bx - 6.3, bx + 6.3, by - 3.3, by + 3.3, z_ponta + 6.5, z_ponta + 14.5)],
        "abas": [], "terminais": [],
    }
    rc = d["corpo"] / 2
    for s in (-1, 1):  # travas: saem 1.2 mm do corpo
        xa, xb = bx + s * (rc - 0.6), bx + s * (rc + 1.2)
        pecas["corpo"].append(caixa(min(xa, xb), max(xa, xb), by - 1.6, by + 1.6,
                                    g.Z_TAMPO_BAIXO - 5, g.Z_TAMPO_BAIXO - 0.2))
    for s in (-1, 1):  # aba de 2.8 x 0.5 e terminal fêmea crimpado
        xa = bx + s * 3.0
        pecas["abas"].append(caixa(xa - 0.25, xa + 0.25, by - 1.4, by + 1.4, z_ponta, z_ponta + 6.5))
        pecas["terminais"] += [caixa(xa - 0.8, xa + 0.8, by - 1.8, by + 1.8, z_ponta - 2, z_ponta + 4),
                               cil(xa, by, z_ponta - 4, z_ponta - 2, 1.0, 16)]
    return pecas


def ponto_aba(g, nome, lado):
    """Ponto onde o fio sai do terminal (lado +1 = sinal, -1 = GND)."""
    bx, by, t = g.BOTOES[nome]
    z_ponta = g.Z_TOPO - g.BOTAO[t]["profundidade"]
    return np.array([bx + lado * 3.0, by, z_ponta - 5.0])


def luva(g, nome, lado):
    """Termorretrátil sobre o terminal (vai junto com o fio, mesma cor)."""
    x, y, z = ponto_aba(g, nome, lado)
    return cil(x, y, z, z + 4.0, 1.25, 16)


# ----------------------------------------------------------------- fios ----

def _entrada_borne(g, rotulo):
    """(x, y_face, sentido para fora, z) da entrada do fio no borne.
    `rotulo`: nome do borne (1ª ocorrência) ou (fileira, índice)."""
    if isinstance(rotulo, tuple):
        fileira, (xb, yb) = rotulo[0], g.xy_borne(*rotulo)
    else:
        fileira, _, xb, yb = g.posicao_borne(rotulo)
    meia = (g.ADAPT_BORNES_Y[0][1] - g.ADAPT_BORNES_Y[0][0]) / 2
    fora = 1 if fileira == "IO" else -1     # fileira IO abre para +y, TX/RX para -y
    return xb, yb + fora * meia, fora, g.Z_PCB + g.ADAPT_T + 3.2


def rota_ate_borne(g, inicio, rotulo, k):
    """Desce do botão até o chicote, corre perto do fundo e entra de lado
    no borne. `k` separa os fios em alturas e faixas um pouco diferentes."""
    xb, yf, fora, ze = _entrada_borne(g, rotulo)
    zh = 7.6 + (k % 5) * 0.8                      # chicote entre 7.6 e 10.8 mm
    x0, y0, z0 = inicio
    # Ponto extra logo acima da curva: o arredondamento fica embaixo da faixa
    # de esticar e a descida do botão segue reta (vertical) até ali.
    desce = [inicio, (x0, y0, zh + 1.0)]
    if fora > 0:
        faixa = yf + 7 + (k % 7) * 1.6
        pts = desce + [(x0, y0, zh), (x0, faixa, zh), (xb, faixa, zh)]
    else:  # fileira TX/RX: contorna a placa por baixo (lado -y)
        _, yb0 = g.adapt_para_caso(0, 0)
        faixa = yb0 - 8 - (k % 3) * 1.6
        xs = g.adapt_para_caso(g.ADAPT_W, 0)[0] + 6 + (k % 3) * 1.6
        pts = desce + [(x0, y0, zh), (xs, y0, zh), (xs, faixa, zh), (xb, faixa, zh)]
    pts += [(xb, yf + fora * 3.0, ze), (xb, yf - fora * 1.5, ze)]
    return pts


def fios(g):
    """{cor: malha} com todos os fios."""
    gpio = g.ler_pinout()
    nomes_cor = list(CORES_FIOS)
    por_cor = {}
    for k, nome in enumerate(sorted(gpio, key=lambda n: gpio[n])):
        cor = nomes_cor[k % len(nomes_cor)]
        ini = ponto_aba(g, nome, +1)
        por_cor.setdefault(cor, []).extend(
            [tubo(rota_ate_borne(g, ini, f"IO{gpio[nome]}", k)), luva(g, nome, +1)])
    gnd = []
    cadeia = g.cadeia_gnd()
    for a, b in zip(cadeia[:-1], cadeia[1:]):
        pa, pb = ponto_aba(g, a, -1), ponto_aba(g, b, -1)
        meio = (pa + pb) / 2
        meio[2] = max(FIO_SOBE_Z + RAIO_FIO + 0.15, min(pa[2], pb[2]) - 1.2)  # pequena barriga
        gnd.append(tubo([pa, meio, pb]))
    for nome in cadeia:
        gnd.append(luva(g, nome, -1))
    gnd.append(tubo(rota_ate_borne(g, ponto_aba(g, cadeia[-1], -1), "GND", 0)))
    por_cor["gnd"] = gnd
    return {c: juntar(m) for c, m in por_cor.items()}


# --------------------------------------------------------------- alavanca ----

# Chicote de 5 fios da JLF, na ordem do conector, como no desenho do
# vendedor: função, cor do fio e borne. As cores mudam entre fabricantes.
CHICOTE_JLF = [("UP", "vermelho", None), ("DOWN", "laranja", None), ("RIGHT", "amarelo", None),
               ("LEFT", "verde", None), ("GND", "preto", ("TX/RX", 0))]
CORES_CHICOTE = {"preto": COR_GND, "verde": CORES_FIOS["verde"], "amarelo": CORES_FIOS["amarelo"],
                 "laranja": CORES_FIOS["laranja"], "vermelho": CORES_FIOS["vermelho"]}
PASSO_CONECTOR = 2.5


def _conector_jlf(g):
    """Centro (x, y, z de baixo) do conector de 5 pinos, na placa de circuito
    da alavanca, do lado da frente (mais perto da placa de expansão)."""
    lx, ly = g.ALAVANCA
    zc = g.Z_TAMPO_BAIXO - g.JLF_PLACA[2] - g.JLF_CORPO[2] + 9.0
    return lx + 12.0, ly - g.JLF_CORPO[1] / 2 + 6.0, zc


def alavanca(g):
    """{nome: (malha, cor, metálico, rugosidade)}: alavanca ilustrativa (placa
    de montagem, carcaça, placa de circuito com microswitches, conector,
    haste, bola, arruela de poeira e parafusos). Medidas principais do case;
    o resto é ilustrativo."""
    lx, ly = g.ALAVANCA
    zp = g.Z_TAMPO_BAIXO - g.rebaixo_alavanca()          # face de cima da placa
    pw, pl, pt = g.JLF_PLACA
    cw, cl, cd = g.JLF_CORPO
    zb = zp - pt - cd + 2.0                               # fundo da carcaça (sem a ponta do eixo)
    p = {k: [] for k in ("placa", "carcaca", "circuito", "micro", "conector", "pinos",
                         "haste", "bola", "arruela", "parafusos")}
    p["placa"].append(caixa(lx - pw / 2, lx + pw / 2, ly - pl / 2, ly + pl / 2, zp - pt, zp))
    # carcaça: bloco central redondo + base quadrada
    p["carcaca"] += [cil(lx, ly, zb + 8, zp - pt, 24.0, 48),
                     caixa(lx - 26, lx + 26, ly - 26, ly + 26, zb + 6, zb + 12)]
    # placa de circuito embaixo, com 4 microswitches em cruz
    p["circuito"].append(caixa(lx - cw / 2 + 2, lx + cw / 2 - 2, ly - cl / 2 + 2, ly + cl / 2 - 2, zb + 4.4, zb + 6))
    for dx, dy in ((0, 1), (0, -1), (1, 0), (-1, 0)):
        x, y = lx + dx * 19, ly + dy * 19
        a, b = (6.5, 3.2) if dx == 0 else (3.2, 6.5)
        p["micro"].append(caixa(x - a, x + a, y - b, y + b, zb + 6, zb + 12.5))
    xc, yc, zc = _conector_jlf(g)
    p["conector"].append(caixa(xc - 7.5, xc + 7.5, yc - 3, yc + 3, zc, zc + 6))
    for i in range(5):
        x = xc + (i - 2) * PASSO_CONECTOR
        p["pinos"].append(caixa(x - 0.35, x + 0.35, yc - 0.35, yc + 0.35, zc + 6, zc + 8))
    # haste, eixo embaixo e bola (70 mm da placa ao topo da bola)
    z_bola = zp + g.JLF_ALTURA_BOLA - g.JLF_BOLA / 2
    p["haste"] += [cil(lx, ly, zp, z_bola, 4.0, 32), cil(lx, ly, zp - pt - cd, zb + 8, 3.0, 24),
                   cil(lx, ly, zp, g.Z_TOPO + 3.0, 6.0, 40)]            # capa do eixo
    bola = trimesh.creation.icosphere(subdivisions=4, radius=g.JLF_BOLA / 2)
    bola.apply_translation((lx, ly, z_bola))
    p["bola"].append(bola)
    p["arruela"].append(cil(lx, ly, zp + 0.1, zp + 1.6, 19.0, 64))   # arruela de 38 mm
    for fx, fy in g.JLF_FUROS:  # M4 escareado em cima, porca embaixo
        x, y = lx + fx, ly + fy
        p["parafusos"] += [cil(x, y, g.Z_TOPO - 1.9, g.Z_TOPO + 0.05, 2.0, 24, 4.3),
                           cil(x, y, zp - pt - 3.2, zp - pt, 3.9, 6), cil(x, y, zp - pt - 5, zp - pt - 3.2, 2.0, 16)]
    cores = {
        "placa": METAL, "carcaca": ((0.12, 0.12, 0.13), 0.0, 0.6), "circuito": ((0.10, 0.40, 0.20), 0.0, 0.5),
        "micro": ((0.08, 0.08, 0.09), 0.0, 0.5), "conector": ((0.92, 0.92, 0.88), 0.0, 0.5), "pinos": OURO,
        "haste": METAL, "bola": ((0.80, 0.10, 0.10), 0.0, 0.25), "arruela": ((0.05, 0.05, 0.06), 0.0, 0.4),
        "parafusos": METAL,
    }
    return {n: (juntar(ms), *cores[n]) for n, ms in p.items() if ms}


def fios_alavanca(g):
    """{cor: malha}: chicote da alavanca, do conector até os bornes."""
    gpio = g.ler_pinout(g.DIRECOES)
    xc, yc, zc = _conector_jlf(g)
    saida = {}
    for i, (funcao, cor, borne) in enumerate(CHICOTE_JLF):
        x = xc + (i - 2) * PASSO_CONECTOR
        # sai do conector para baixo e vai ao borne (o fio desce reto)
        rotulo = borne if borne else f"IO{gpio[funcao]}"
        saida[cor] = juntar([tubo(rota_ate_borne(g, (x, yc, zc), rotulo, 20 + i)),
                             cil(x, yc, zc - 3.0, zc, 1.25, 16)])
    return saida



# ------------------------------------------------- DevKit YD-ESP32-S3 ----
#
# Desenho detalhado da DevKit (clone YD-ESP32-S3 N16R8, a do anúncio): cotas
# do desenho do fabricante (placa 27,94 x 57,15, fileiras a 25,4, 22 pinos a
# 2,54 com 53,34 entre o 1º e o último) e posições dos componentes lidas nas
# fotos e no desenho cotado do anúncio (SECUNDÁRIO, ±0,5 mm). Coordenadas da
# placa: a = distância da borda das USB-C (0) para o módulo (57,15); b =
# distância da lateral da fileira do 3V3 (J1) para a do GND/TX/RX.
# Só ilustra o modelo web; o LED RGB usa LED_DEVKIT, o mesmo da guia de luz.

DK_PASSO, DK_MARGEM = 2.54, (57.15 - 21 * 2.54) / 2      # 1,905 da borda ao pino


def dk_a_pino(n):
    """a do pino n (1 = junto do módulo, 22 = junto das USB-C)."""
    return 57.15 - DK_MARGEM - (n - 1) * DK_PASSO


# Componentes (a0, a1, b0, b1, altura, grupo): ver a figura cotada do anúncio
DK_SMD = [
    # regulador AMS1117 (SOT-223): corpo, aba larga (lado do J3) e 3 terminais (lado do J1)
    (27.3, 31.6, 6.6, 10.6, 1.6, "componentes"),
    (27.9, 31.0, 10.6, 12.6, 0.15, "terminais"),
    # capacitores grandes (1206) acima e abaixo do regulador
    (33.9, 35.5, 7.0, 11.4, 1.4, "capacitores"),
    (23.6, 25.2, 7.0, 11.4, 1.4, "capacitores"),
    # ponte USB-serial CH343P (QFN)
    (14.0, 17.2, 18.2, 21.4, 0.8, "componentes"),
    # transistores do reset automático (SOT-23)
    (23.5, 24.9, 16.6, 19.4, 1.0, "componentes"),
    (23.5, 24.9, 20.8, 23.6, 1.0, "componentes"),
    # 3 diodos de proteção do 5 V (SOD-123)
    (12.2, 15.8, 6.3, 8.0, 1.1, "componentes"),
    (12.2, 15.8, 9.3, 11.0, 1.1, "componentes"),
    (12.2, 15.8, 12.3, 14.0, 1.1, "componentes"),
    # jumper IN-OUT (ponte de solda)
    (13.0, 14.6, 3.4, 4.6, 0.1, "pads"),
]
# LEDs pequenos de alimentação e TX/RX (0805), ao lado do RGB
DK_LEDS_SINAL = [(18.4, 20.6, bb - 0.6, bb + 0.6) for bb in (16.6, 19.0, 21.8)]
# Passivos 0603 (ilustrativos, perto de onde aparecem nas fotos)
DK_PASSIVOS = [(36.2, 37.0, 8.0, 9.6), (32.0, 32.8, 15.4, 17.0), (28.0, 28.8, 15.4, 17.0),
               (22.5, 23.3, 10.8, 12.4), (22.5, 23.3, 13.0, 14.6), (16.0, 16.8, 13.4, 15.0),
               (16.0, 16.8, 15.2, 16.8), (12.0, 12.8, 18.4, 20.0), (12.0, 12.8, 20.6, 22.2),
               (10.6, 11.4, 16.0, 17.6), (25.6, 26.4, 16.6, 18.2), (25.6, 26.4, 21.4, 23.0)]
DK_BOTOES = {"RST": 34.1, "BOOT": 29.0}    # a do centro; b = 19,0 (lado do J3)
DK_BOTAO_B = 19.0


def _devkit_yd(g, p, para_caso, zt):
    """Acrescenta a DevKit detalhada em p. para_caso(a, b) -> (x, y) no case;
    zt = face de cima da placa da DevKit."""
    def bx(a0, a1, b0, b1, z0, z1):
        (x0, y0), (x1, y1) = para_caso(a0, b0), para_caso(a1, b1)
        return caixa(min(x0, x1), max(x0, x1), min(y0, y1), max(y0, y1), z0, z1)

    def ci(a, b, z0, z1, r, n=20, r_topo=None):
        x, y = para_caso(a, b)
        return cil(x, y, z0, z1, r, n, r_topo)

    zd = zt - g.DEVKIT_T
    L, W = g.DEVKIT_L, g.DEVKIT_W
    p["devkit"].append(bx(0, L, 0, W, zd, zt))

    # Pads dos 44 furos (anel dourado; o 1º de cada fileira é quadrado) e furo
    for b in ((W - 25.4) / 2, (W + 25.4) / 2):
        for n in range(1, 23):
            a = dk_a_pino(n)
            if n == 1:
                p["pads"].append(bx(a - 0.85, a + 0.85, b - 0.85, b + 0.85, zt, zt + 0.04))
            else:
                p["pads"].append(ci(a, b, zt, zt + 0.04, 0.85, 20))
            p["furos"].append(ci(a, b, zt + 0.04, zt + 0.05, 0.5, 12))

    # Módulo ESP32-S3-WROOM-1 (18 x 25,5 x 3,1): placa, blindagem, antena e
    # castelados (14 de cada lado e 12 embaixo, passo 1,27)
    am1 = g.DEVKIT_COMPR_ANTENA
    am0 = am1 - 25.5
    bm0, bm1 = (W - 18) / 2, (W + 18) / 2
    p["modulo_pcb"].append(bx(am0, am1, bm0, bm1, zt, zt + 0.8))
    p["modulo_blindagem"].append(bx(am0 + 0.9, am0 + 18.2, bm0 + 0.7, bm1 - 0.7, zt + 0.8, zt + 3.1))
    p["modulo_blindagem"].append(bx(am0 + 0.6, am0 + 18.5, bm0 + 0.4, bm1 - 0.4, zt + 0.8, zt + 1.0))
    for k in range(6):  # antena de trilha em zigue-zague, além da blindagem
        aa = am0 + 19.4 + k * 0.95
        p["antena"].append(bx(aa, aa + 0.4, bm0 + 2.0, bm1 - 2.0, zt + 0.8, zt + 0.84))
    p["antena"].append(bx(am0 + 19.4, am0 + 24.6, bm1 - 2.4, bm1 - 2.0, zt + 0.8, zt + 0.84))
    for k in range(14):
        aa = am0 + 1.0 + k * 1.27
        for b0, b1 in ((bm0 - 0.05, bm0 + 0.5), (bm1 - 0.5, bm1 + 0.05)):
            p["pads"].append(bx(aa - 0.45, aa + 0.45, b0, b1, zt, zt + 0.82))
    for k in range(12):
        bb = W / 2 + (k - 5.5) * 1.27
        p["pads"].append(bx(am0 - 0.05, am0 + 0.5, bb - 0.45, bb + 0.45, zt, zt + 0.82))

    # USB-C (8,94 x 7,3 x 3,2): carcaça arredondada, abertura escura e língua
    r = 1.6
    (xo, yo), (xu, yu) = para_caso(0, 0), para_caso(1, 0)
    a_em_y = abs(yu - yo) > abs(xu - xo)      # o eixo a da placa corre em y no case?
    for b in g.USB_Y_DEVKIT:
        a0, a1 = -g.USB_ALEM_BORDA, 7.3
        (x0, y0), (x1, y1) = para_caso(a0, b - 4.47), para_caso(a1, b + 4.47)
        zc = zt + g.ALTURA_CENTRO_USB
        if a_em_y:   # USB-C saindo ao longo de y (carrier v2): cilindros das bordas em y
            ya, yb = min(y0, y1), max(y0, y1)
            xa, xb = min(x0, x1), max(x0, x1)
            p["portas_usb"].append(caixa(xa + r, xb - r, ya, yb, zc - r, zc + r))
            for xc in (xa + r, xb - r):
                m = trimesh.creation.cylinder(radius=r, height=yb - ya, sections=24)
                m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, (1, 0, 0)))
                m.apply_translation((xc, (ya + yb) / 2, zc))
                p["portas_usb"].append(m)
        else:
            xa, xb = min(x0, x1), max(x0, x1)
            ya, yb = min(y0, y1), max(y0, y1)
            p["portas_usb"] += [caixa(xa, xb, ya + r, yb - r, zc - r, zc + r),
                                cil_x(xa, xb, ya + r, zc, r), cil_x(xa, xb, yb - r, zc, r)]
        p["furos"].append(bx(a0 - 0.02, a0 + 0.3, b - 3.6, b + 3.6, zc - 0.9, zc + 0.9))
        p["componentes"].append(bx(a0 + 0.3, a0 + 4.0, b - 2.6, b + 2.6, zc - 0.3, zc + 0.3))
        p["terminais"].append(bx(a1, a1 + 0.8, b - 3.2, b + 3.2, zt, zt + 0.1))   # terminais SMD

    # Botões RST e BOOT (SMD 4 x 3 com 4 terminais) e atuador redondo
    for a in DK_BOTOES.values():
        b = DK_BOTAO_B
        p["componentes"].append(bx(a - 1.6, a + 1.6, b - 2.0, b + 2.0, zt, zt + 1.4))
        p["terminais"].append(bx(a - 1.0, a + 1.0, b - 2.0, b + 2.0, zt + 1.4, zt + 1.5))
        for aa in (a - 1.1, a + 1.1):
            for bb in (b - 2.6, b + 2.6):
                p["terminais"].append(bx(aa - 0.4, aa + 0.4, bb - 0.6, bb + 0.6, zt, zt + 0.2))
        p["botao_atuador"].append(ci(a, b, zt + 1.5, zt + 2.0, 0.85, 20))

    # SMD: regulador, capacitores, CH343P, transistores, diodos, jumper
    for a0, a1, b0, b1, h, grupo in DK_SMD:
        p[grupo].append(bx(a0, a1, b0, b1, zt, zt + h))
    for k in range(3):  # 3 terminais do AMS1117, do lado do J1
        aa = 27.15 + 0.85 + k * 2.3
        p["terminais"].append(bx(aa - 0.35, aa + 0.35, 4.9, 6.6, zt, zt + 0.15))
    for a0, a1, b0, b1, h, grupo in DK_SMD:
        if grupo == "capacitores":  # terminais metálicos nas pontas
            p["terminais"] += [bx(a0, a1, b0, b0 + 0.5, zt, zt + h + 0.02), bx(a0, a1, b1 - 0.5, b1, zt, zt + h + 0.02)]
        if grupo == "componentes" and h == 1.0:  # SOT-23: 3 terminais
            for bb in (b0 + 0.45, b1 - 0.45):
                p["terminais"].append(bx(a1, a1 + 0.5, bb - 0.2, bb + 0.2, zt, zt + 0.15))
            p["terminais"].append(bx(a0 - 0.5, a0, (b0 + b1) / 2 - 0.2, (b0 + b1) / 2 + 0.2, zt, zt + 0.15))
        if grupo == "componentes" and h == 1.1:  # SOD-123: faixa do catodo
            p["pads"].append(bx(a1 - 0.6, a1 - 0.3, b0, b1, zt + h, zt + h + 0.01))
    for a0, a1, b0, b1 in DK_LEDS_SINAL:
        p["leds_sinal"].append(bx(a0, a1, b0, b1, zt, zt + 0.8))
    for a0, a1, b0, b1 in DK_PASSIVOS:
        p["passivos"].append(bx(a0, a1, b0, b1, zt, zt + 0.45))

    # LED RGB WS2812 (5050): corpo branco e janela redonda
    ar, br = g.LED_DEVKIT      # centro do WS2812: o mesmo ponto da guia de luz do tampo
    p["led"].append(bx(ar - 2.5, ar + 2.5, br - 2.5, br + 2.5, zt, zt + 1.5))
    p["led_janela"].append(ci(ar, br, zt + 1.5, zt + 1.55, 1.9, 24))


CORES_DEVKIT = {
    "devkit": ((0.08, 0.08, 0.10), 0.0, 0.5), "modulo_pcb": ((0.10, 0.10, 0.12), 0.0, 0.5),
    "modulo_blindagem": ((0.78, 0.79, 0.81), 0.85, 0.35), "antena": OURO, "portas_usb": METAL,
    "componentes": PLASTICO_PRETO, "led": ((0.96, 0.96, 0.94), 0.0, 0.3),
    "led_janela": ((0.85, 0.85, 0.80), 0.0, 0.15), "leds_sinal": ((0.92, 0.92, 0.90), 0.0, 0.2),
    "pads": OURO, "terminais": METAL, "botao_atuador": ((0.12, 0.12, 0.13), 0.0, 0.6),
    "capacitores": ((0.55, 0.42, 0.28), 0.0, 0.5), "passivos": ((0.45, 0.36, 0.25), 0.0, 0.5),
}
GRUPOS_DEVKIT = tuple(CORES_DEVKIT)


# -------------------------------------------------- placa de expansão ----

def _local(g, x0, x1, y0, y1, z0, z1):
    (a, b), (c, d) = g.adapt_para_caso(x0, y0), g.adapt_para_caso(x1, y1)
    return caixa(min(a, c), max(a, c), min(b, d), max(b, d), z0, z1)


def eletronica(g):
    """{nome: (malha, cor, metálico, rugosidade)}."""
    zp = g.Z_PCB + g.ADAPT_T
    p = {k: [] for k in ("placa_expansao", "bornes", "bornes_parafusos", "furos", "barramentos",
                         "pinos", "parafusos_placa", *GRUPOS_DEVKIT)}
    p["placa_expansao"].append(_local(g, 0, g.ADAPT_W, 0, g.ADAPT_H, g.Z_PCB, zp))
    for xl, yl in g.ADAPT_FUROS:  # parafusos M2 prendendo a placa
        x, y = g.adapt_para_caso(xl, yl)
        p["parafusos_placa"] += [cil(x, y, zp, zp + 1.3, 1.9, 24, 1.6)]
        p["furos"].append(caixa(x - 1.3, x + 1.3, y - 0.25, y + 0.25, zp + 1.3, zp + 1.35))

    # Bornes: um bloco por posição, parafuso em cima e furo do fio na face
    passo = g.PASSO_BORNE
    z_alto = g.Z_PCB + g.ADAPT_ALTURA
    for fileira, lista, _ in g.FILEIRAS_BORNES:
        for i, _ in enumerate(lista):
            x, yc = g.xy_borne(fileira, i)
            y0, y1 = yc - 3.4, yc + 3.4
            fora = 1 if fileira == "IO" else -1
            yi0, yi1 = (y0, y1 - 2.6) if fora > 0 else (y0 + 2.6, y1)  # degrau do lado de fora
            p["bornes"] += [caixa(x - passo / 2 + 0.12, x + passo / 2 - 0.12, y0, y1, zp, zp + 7.6),
                            caixa(x - passo / 2 + 0.12, x + passo / 2 - 0.12, yi0, yi1, zp + 7.6, z_alto)]
            ym = (yi0 + yi1) / 2
            p["furos"].append(cil(x, ym, z_alto - 0.6, z_alto + 0.02, 1.35, 20))
            p["bornes_parafusos"] += [cil(x, ym, z_alto - 1.0, z_alto - 0.25, 1.15, 20)]
            p["furos"].append(caixa(x - 0.9, x + 0.9, ym - 0.18, ym + 0.18, z_alto - 0.27, z_alto - 0.2))
            yf = y1 if fora > 0 else y0
            ze = zp + 3.2
            p["furos"].append(caixa(x - 1.1, x + 1.1, min(yf, yf + fora * 0.05), max(yf, yf + fora * 0.05),
                                    ze - 1.1, ze + 1.1))

    # Barramentos fêmea onde a DevKit encaixa
    x0, y0 = g.DEVKIT_X0_LOCAL, g.DEVKIT_Y0_LOCAL
    for yr in (y0 + (g.DEVKIT_W - 25.4) / 2, y0 + (g.DEVKIT_W + 25.4) / 2):
        p["barramentos"].append(_local(g, x0 + 0.6, x0 + 0.6 + 55.9, yr - 1.27, yr + 1.27, zp, g.Z_DEVKIT))
        for n in range(22):  # pontas dos pinos aparecendo em cima da DevKit
            xl = x0 + 0.6 + 1.27 + n * 2.54
            p["pinos"].append(_local(g, xl - 0.32, xl + 0.32, yr - 0.32, yr + 0.32,
                                     g.Z_DEVKIT + g.DEVKIT_T, g.Z_DEVKIT + g.DEVKIT_T + 0.9))

    # DevKit (desenho detalhado em _devkit_yd)
    # fileira do 3V3 (bornes IO) do lado de y alto; a do TX/RX, do lado de y baixo
    _devkit_yd(g, p, lambda a, b: g.adapt_para_caso(x0 + a, y0 + g.DEVKIT_W - b), g.Z_DEVKIT + g.DEVKIT_T)

    cores = {
        "placa_expansao": ((0.06, 0.06, 0.07), 0.0, 0.6), "bornes": ((0.10, 0.55, 0.25), 0.0, 0.45),
        "bornes_parafusos": METAL, "furos": ESCURO, "barramentos": PLASTICO_PRETO,
        "devkit": ((0.08, 0.08, 0.10), 0.0, 0.5), "modulo_pcb": ((0.10, 0.14, 0.24), 0.0, 0.5),
        "modulo_blindagem": ((0.78, 0.79, 0.81), 0.85, 0.35), "antena": OURO, "portas_usb": METAL,
        "componentes": PLASTICO_PRETO, "led": ((0.96, 0.96, 0.94), 0.0, 0.3), "pinos": OURO,
        "parafusos_placa": METAL,
    }
    cores.update(CORES_DEVKIT)
    return {n: (juntar(ms), *cores[n]) for n, ms in p.items() if ms}


# -------------------------------------------------------------- conjunto ----

# ------------------------------------------------------------------- OLED ----

# Pinos do módulo (vistos pela frente, da esquerda para a direita), cor do fio
# e borne: GND, VCC (3,3 V), SCL e SDA. Alguns módulos trocam GND e VCC:
# confira a serigrafia.
PINOS_OLED = [("GND", "preto", ("TX/RX", 21)), ("VCC", "vermelho", ("IO", 20)),
              ("SCL", "amarelo", "IO42"), ("SDA", "azul", "IO41")]


def _pinos_oled(g):
    """[(x, y, z da ponta)] dos 4 pinos, que saem por baixo da placa."""
    cx, cy = g.OLED_CENTRO
    z_pcb = g.Z_TAMPO_BAIXO - g.OLED_VIDRO_ALT - g.OLED_PCB[2]
    yp = cy + g.OLED_PCB[1] / 2 - 2.2
    return [(cx + (i - 1.5) * 2.54, yp, z_pcb - 8.5) for i in range(4)]


def oled(g):
    """{nome: (malha, cor, metálico, rugosidade)}: módulo ilustrativo."""
    cx, cy = g.OLED_CENTRO
    zv = g.Z_TAMPO_BAIXO - g.OLED_VIDRO_ALT
    zp = zv - g.OLED_PCB[2]
    pw, ph, _ = g.OLED_PCB
    p = {k: [] for k in ("placa", "vidro", "tela", "pinos", "barra", "parafusos")}
    p["placa"].append(caixa(cx - pw / 2, cx + pw / 2, cy - ph / 2, cy + ph / 2, zp, zv))
    vy = cy + g.OLED_VIDRO_DY
    p["vidro"].append(caixa(cx - g.OLED_VIDRO[0] / 2, cx + g.OLED_VIDRO[0] / 2,
                            vy - g.OLED_VIDRO[1] / 2, vy + g.OLED_VIDRO[1] / 2, zv, g.Z_TAMPO_BAIXO - 0.3))
    # "tela": algumas linhas acesas na área visível, como o menu
    ay = cy + g.OLED_VA_DY
    for k in range(5):
        y = ay + g.OLED_VA[1] / 2 - 1.3 - k * 2.6
        larg = (18.0, 12.0, 15.0, 10.0, 16.0)[k]
        x0 = cx - g.OLED_VA[0] / 2 + 0.8
        p["tela"].append(caixa(x0, x0 + larg, y - 0.6, y + 0.6, g.Z_TAMPO_BAIXO - 0.29, g.Z_TAMPO_BAIXO - 0.25))
    for x, y, z in _pinos_oled(g):
        p["pinos"].append(caixa(x - 0.32, x + 0.32, y - 0.32, y + 0.32, z, zv + 1.0))
        p["barra"].append(caixa(x - 1.27, x + 1.27, y - 1.27, y + 1.27, zp - 2.5, zp))
    for fx, fy in g.OLED_FUROS:
        p["parafusos"].append(cil(cx + fx, cy + fy, zp - 1.4, zp, 1.9, 16))
    cores = {"placa": ((0.10, 0.22, 0.55), 0.0, 0.5), "vidro": ((0.03, 0.03, 0.04), 0.1, 0.15),
             "tela": ((0.55, 0.85, 1.00), 0.0, 0.3), "pinos": OURO, "barra": PLASTICO_PRETO,
             "parafusos": METAL}
    return {n: (juntar(ms), *cores[n]) for n, ms in p.items() if ms}


def fios_oled(g):
    """{cor: malha}: 4 fios dos pinos do display até os bornes."""
    saida = {}
    for i, ((_, cor, borne), (x, y, z)) in enumerate(zip(PINOS_OLED, _pinos_oled(g))):
        saida[cor] = juntar([tubo(rota_ate_borne(g, (x, y, z), borne, 30 + i)),
                             cil(x, y, z - 1.0, z + 4.0, 1.25, 16)])
    return saida


# ------------------------------------------------ carrier v2 (--carrier-v2) ----
# A placa opcional do projeto (hardware/): dois fios por botão até o borne de
# 2 vias dele, chicote da JLF no JST NH, display na barra EXP.

def rota_ate_borne_v2(g, inicio, nome, pino, k):
    """Desce do botão até o chicote (entre 7.6 e 10.8 mm), contorna a placa
    de expansão pelo lado do borne (na faixa dos fios) e entra de lado no
    borne do botão. `pino` 1 = sinal, 2 = GND; `k` separa os fios."""
    xe, ye, ze, lado = g.entrada_borne(nome, pino)
    zh = 7.6 + (k % 5) * 0.8
    x0, y0, z0 = inicio
    x_placa = g.ADAPT_OX if lado < 0 else g.ADAPT_OX + g.ADAPT_W
    xs = x_placa + lado * (4.0 + (k % 9) * 1.2)
    # Ponto extra logo acima da curva: o arredondamento fica embaixo da faixa
    # de esticar e a descida do botão segue reta (vertical) até ali.
    return [inicio, (x0, y0, zh + 1.0), (x0, y0, zh), (xs, y0, zh), (xs, ye, zh),
            (xe + lado * 3.0, ye, ze), (xe - lado * 1.5, ye, ze)]


def fios_v2(g):
    """{cor: malha} com todos os fios: cada botão leva o sinal (lado +x do
    microswitch) ao pino 1 e o GND (lado -x) ao pino 2 do seu borne."""
    gpio = g.ler_pinout()
    nomes_cor = list(CORES_FIOS)
    por_cor = {}
    gnd = []
    for k, nome in enumerate(sorted(gpio, key=lambda n: gpio[n])):
        cor = nomes_cor[k % len(nomes_cor)]
        por_cor.setdefault(cor, []).extend(
            [tubo(rota_ate_borne_v2(g, ponto_aba(g, nome, +1), nome, 1, 2 * k)), luva(g, nome, +1)])
        gnd += [tubo(rota_ate_borne_v2(g, ponto_aba(g, nome, -1), nome, 2, 2 * k + 1)), luva(g, nome, -1)]
    por_cor["gnd"] = gnd
    return {c: juntar(m) for c, m in por_cor.items()}


# Chicote de 5 fios da JLF até o conector JST NH da placa (J4), na ordem do
# conector da placa: GND, Baixo, Cima, Direita, Esquerda (Arcade Otaku Wiki;
# há fontes divergentes: confira com o multímetro). As cores mudam entre
# fabricantes.
CHICOTE_JLF_V2 = [("GND", "preto"), ("DOWN", "laranja"), ("UP", "vermelho"),
               ("RIGHT", "amarelo"), ("LEFT", "verde")]
def fios_alavanca_v2(g):
    """{cor: malha}: chicote da alavanca, do conector dela até o plugue do
    JST NH da placa (entra pela face de fora do plugue, a 11 mm)."""
    xc, yc, zc = _conector_jlf(g)
    zh = 11.0                                   # acima da placa, abaixo da faixa de esticar
    u0 = g.NH_CORPO[0]
    saida = {}
    for i, (_, cor) in enumerate(CHICOTE_JLF_V2):
        x = xc + (i - 2) * PASSO_CONECTOR
        xn, yn = g.adapt_para_caso(u0, g.NH_PINO1[1] + i * g.NH_PASSO)
        xs = g.adapt_para_caso(0.6 + i * 0.5, 0)[0]
        pts = [(x, yc, zc), (x, yc, zh + 1.0), (x, yc, zh), (xs, yc, zh), (xs, yn, zh), (xn - 1.0, yn, zh), (xn + 0.8, yn, zh)]
        saida[cor] = juntar([tubo(pts), cil(x, yc, zc - 3.0, zc, 1.25, 16)])
    return saida


def eletronica_v2(g):
    """{nome: (malha, cor, metálico, rugosidade)}: carrier v2 e DevKit."""
    zp = g.Z_PCB + g.ADAPT_T
    p = {k: [] for k in ("placa_expansao", "bornes", "bornes_parafusos", "furos", "barramentos",
                         "pinos", "parafusos_placa", "conectores", *GRUPOS_DEVKIT)}
    p["placa_expansao"].append(_local(g, 0, g.ADAPT_W, 0, g.ADAPT_H, g.Z_PCB, zp))
    for u, v in g.ADAPT_FUROS:  # parafusos M3 prendendo a placa
        x, y = g.adapt_para_caso(u, v)
        p["parafusos_placa"] += [cil(x, y, zp, zp + 1.7, 2.8, 24, 2.4)]
        p["furos"].append(caixa(x - 1.6, x + 1.6, y - 0.3, y + 0.3, zp + 1.7, zp + 1.75))

    # Bornes de 2 vias: corpo, parafuso em cima e furo do fio na face de fora
    z_alto = zp + g.BORNE_ALTURA
    for nome, (u, v1, v2, lado) in g.BORNES.items():
        ua, ub = g.BORNE_CORPO_U[lado]
        va, vb = min(v1, v2) - 1.75, max(v1, v2) + 1.75
        uf, ui = (ua, ub) if lado < 0 else (ub, ua)            # face de fora / de dentro
        degrau = ui + 2.6 if lado < 0 else ui - 2.6   # degrau do lado de dentro
        p["bornes"] += [_local(g, ua, ub, va + 0.1, vb - 0.1, zp, zp + 6.8),
                        _local(g, min(uf, degrau), max(uf, degrau), va + 0.1, vb - 0.1, zp + 6.8, z_alto)]
        um = (uf + degrau) / 2
        for v in (v1, v2):
            x, y = g.adapt_para_caso(um, v)
            p["furos"].append(cil(x, y, z_alto - 0.6, z_alto + 0.02, 1.35, 20))
            p["bornes_parafusos"].append(cil(x, y, z_alto - 1.0, z_alto - 0.25, 1.15, 20))
            p["furos"].append(caixa(x - 0.18, x + 0.18, y - 0.9, y + 0.9, z_alto - 0.27, z_alto - 0.2))
            xf, yf = g.adapt_para_caso(uf, v)
            ze = zp + 3.2
            p["furos"].append(caixa(min(xf, xf + lado * 0.05), max(xf, xf + lado * 0.05), yf - 1.1, yf + 1.1,
                                    ze - 1.1, ze + 1.1))

    # Conector JST NH da alavanca (com o plugue), barra do OLED, USB-C da placa
    u0, u1, v0, v1 = g.NH_CORPO
    p["conectores"] += [_local(g, u0, u1, v0, v1, zp, zp + g.NH_ALTURA),
                        _local(g, u0 + 0.4, u1 - 0.4, v0 + 0.4, v1 - 0.4, zp + g.NH_ALTURA, zp + g.NH_ALTURA_PLUGUE)]
    for vv in g.EXP_V:
        p["barramentos"].append(_local(g, g.EXP_U - 1.27, g.EXP_U + 1.27, vv - 1.27, vv + 1.27, zp, zp + 2.5))
        x, y = g.adapt_para_caso(g.EXP_U, vv)
        p["pinos"].append(caixa(x - 0.32, x + 0.32, y - 0.32, y + 0.32, zp + 2.5, zp + g.EXP_ALTURA))
    w, l, h = g.USB_CORPO
    vf = g.ADAPT_H + g.USB_C_ALEM_BORDA
    xa, xb = g.adapt_para_caso(g.USB_U - w / 2, 0)[0], g.adapt_para_caso(g.USB_U + w / 2, 0)[0]
    ya, yb = g.adapt_para_caso(0, vf)[1], g.adapt_para_caso(0, vf - l)[1]
    r = h / 2
    p["portas_usb"] += [caixa(xa + r, xb - r, ya, yb, zp, zp + h)]
    for xc in (xa + r, xb - r):
        m = trimesh.creation.cylinder(radius=r, height=l, sections=24)
        m.apply_transform(trimesh.transformations.rotation_matrix(math.pi / 2, (1, 0, 0)))
        m.apply_translation((xc, (ya + yb) / 2, zp + r))
        p["portas_usb"].append(m)
    p["furos"].append(caixa(xa + 0.9, xb - 0.9, ya - 0.02, ya + 0.3, zp + 0.8, zp + h - 0.8))
    for k in range(5):  # proteções SRV05-4 e resistores (ilustrativo)
        p["componentes"].append(_local(g, 20 + 14 * k, 23 + 14 * k, 8, 11, zp, zp + 1.1))

    # Barras fêmea (J1 1x22 e J3 2x22) onde a DevKit encaixa
    for u in g.BARRAS_U:
        p["barramentos"].append(_local(g, u - 1.27, u + 1.27, g.BARRAS_V[0] - 1.27, g.BARRAS_V[1] + 1.27, zp, g.Z_DEVKIT))
    for u in (g.BARRAS_U[0], g.BARRAS_U[2]):  # pontas dos pinos da YD aparecendo em cima
        for n in range(22):
            v = g.BARRAS_V[0] + n * 2.54
            x, y = g.adapt_para_caso(u, v)
            p["pinos"].append(caixa(x - 0.32, x + 0.32, y - 0.32, y + 0.32,
                                    g.Z_DEVKIT + g.DEVKIT_T, g.Z_DEVKIT + g.DEVKIT_T + 0.9))

    # DevKit (YD-ESP32-S3): USB-C dela para a frente, módulo para trás
    ua, ub = g.DEVKIT_U
    vb = g.DEVKIT_V[1]
    _devkit_yd(g, p, lambda a, b: g.adapt_para_caso(ua + b, vb - a), g.Z_DEVKIT + g.DEVKIT_T)

    cores = {
        "placa_expansao": ((0.06, 0.06, 0.07), 0.0, 0.6), "bornes": ((0.10, 0.45, 0.75), 0.0, 0.45),
        "bornes_parafusos": METAL, "furos": ESCURO, "barramentos": PLASTICO_PRETO,
        "devkit": ((0.08, 0.08, 0.10), 0.0, 0.5), "modulo_pcb": ((0.10, 0.14, 0.24), 0.0, 0.5),
        "modulo_blindagem": ((0.78, 0.79, 0.81), 0.85, 0.35), "antena": OURO, "portas_usb": METAL,
        "componentes": PLASTICO_PRETO, "led": ((0.96, 0.96, 0.94), 0.0, 0.3), "pinos": OURO,
        "parafusos_placa": METAL, "conectores": ((0.92, 0.92, 0.88), 0.0, 0.5),
    }
    cores.update(CORES_DEVKIT)
    return {n: (juntar(ms), *cores[n]) for n, ms in p.items() if ms}


# Pinos do módulo (vistos pela frente, da esquerda para a direita), cor do fio
# e borne: GND, VCC (3,3 V), SCL e SDA. Alguns módulos trocam GND e VCC:
# confira a serigrafia.
# Pinos do módulo (vistos pela frente, da esquerda para a direita), cor do fio
# e pino da barra EXP da placa (índice em EXP_V: 3V3, GND, SDA, SCL). Alguns
# módulos trocam GND e VCC: confira a serigrafia.
PINOS_OLED_V2 = [("GND", "preto", 1), ("VCC", "vermelho", 0), ("SCL", "amarelo", 3), ("SDA", "azul", 2)]


def fios_oled_v2(g):
    """{cor: malha}: 4 fios dos pinos do display até a barra EXP da placa,
    acima da eletrônica (o display é preso no tampo: o fio sobe com ele)."""
    saida = {}
    zp = g.Z_PCB + g.ADAPT_T
    z_alto = g.Z_TOPO_ELETRONICA + 3.0
    xl = g.adapt_para_caso(-8.0, 0)[0]        # passa à esquerda da placa e dos botões
    for i, ((_, cor, idx), (x, y, z)) in enumerate(zip(PINOS_OLED_V2, _pinos_oled(g))):
        xe, ye = g.adapt_para_caso(g.EXP_U, g.EXP_V[idx])
        zt = zp + g.EXP_ALTURA + 2.6
        zh = z_alto + i * 0.9
        if g.ALAVANCA_ATIVA:
            pts = [(x, y, z), (x, y, zh), (xe, y, zh), (xe, ye, zh)]
        else:
            pts = [(x, y, z), (x, y, zh), (xl - i * 1.2, y, zh), (xl - i * 1.2, ye, zh), (xe, ye, zh)]
        pts.append((xe, ye, zt))
        saida[cor] = juntar([tubo(pts), cil(x, y, z - 1.0, z + 4.0, 1.25, 16),
                             caixa(xe - 1.27, xe + 1.27, ye - 1.27, ye + 1.27, zt - 9.0, zt)])
    return saida


def partes_web(g, cores_grupo):
    """Lista de (nome, malha, cor, metálico, rugosidade) para o GLB.
    Nomes: botoes_* -> camada Botões; fios_* -> camada Fios; o resto ->
    Eletrônica (ver docs/visualizador/app.js)."""
    saida = []
    acum = {"micro": [], "abas": [], "terminais": []}
    for grupo, nomes in g.GRUPOS_BOTOES.items():
        nomes = [n for n in nomes if n in g.BOTOES]  # com alavanca, sem as direções
        if not nomes:
            continue
        cor_m, corpo_m = [], []
        for nome in nomes:
            bx, by, t = g.BOTOES[nome]
            pecas = _botao(g, bx, by, t)
            cor_m += pecas["cor"]
            corpo_m += pecas["corpo"]
            for k in acum:
                acum[k] += pecas[k]
        c = cores_grupo[grupo]
        saida.append((f"botoes_{grupo}", juntar(cor_m), c, 0.0, 0.35))
        saida.append((f"botoes_corpo_{grupo}", juntar(corpo_m), tuple(0.7 * v for v in c), 0.0, 0.5))
    saida += [("botoes_microswitch", juntar(acum["micro"]), (0.08, 0.08, 0.09), 0.0, 0.5),
              ("botoes_abas", juntar(acum["abas"]), *LATAO),
              ("botoes_terminais", juntar(acum["terminais"]), *METAL)]
    for cor, malha in (fios_v2 if g.CARRIER_V2 else fios)(g).items():
        rgb = COR_GND if cor == "gnd" else CORES_FIOS[cor]
        saida.append((f"fios_{cor}", malha, rgb, 0.0, 0.45))
    for nome, (malha, cor, metal, rug) in (eletronica_v2 if g.CARRIER_V2 else eletronica)(g).items():
        saida.append((nome, malha, cor, metal, rug))
    if g.ALAVANCA_ATIVA:
        # alavanca_* -> camada Alavanca (sobe com o tampo no "Abrir");
        # fios_alavanca_* -> camada Fios, mas a ponta de cima sobe com o tampo
        for nome, (malha, cor, metal, rug) in alavanca(g).items():
            saida.append((f"alavanca_{nome}", malha, cor, metal, rug))
        for cor, malha in (fios_alavanca_v2 if g.CARRIER_V2 else fios_alavanca)(g).items():
            saida.append((f"fios_alavanca_{cor}", malha, CORES_CHICOTE[cor], 0.0, 0.45))
    if g.OLED_ATIVO:
        # oled_* -> camada Eletrônica, mas sobe com o tampo (preso nele);
        # fios_oled_* -> camada Fios, ponta de cima sobe com o tampo
        for nome, (malha, cor, metal, rug) in oled(g).items():
            saida.append((f"oled_{nome}", malha, cor, metal, rug))
        for cor, malha in (fios_oled_v2 if g.CARRIER_V2 else fios_oled)(g).items():
            rgb = COR_GND if cor == "preto" else CORES_FIOS[cor]
            saida.append((f"fios_oled_{cor}", malha, rgb, 0.0, 0.45))
    return saida

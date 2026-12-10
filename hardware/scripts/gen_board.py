#!/usr/bin/env python3
"""Monta leverless_carrier.kicad_pcb (v2.2) a partir da netlist do esquemático (API pcbnew).

Uso: python3 gen_board.py <netlist.net>
  (netlist de: kicad-cli sch export netlist --format kicadsexpr)

Placa: 2 camadas, 120 x 88 mm, GND nas duas faces, 4 furos M3.
Geometria das DevKits (sempre confira a sua placa):
  - ESP32-S3-DevKitC-1 v1.1, desenho oficial DXF_ESP32-S3-DevKitC-1_V1.1_20220429: placa de
    25,40 x 62,865 mm, pinos em x = 1,27 / 24,13 mm (fileiras a 22,86 mm), pino 22 (lado das USB) a
    7,96 mm e pino 1 a 61,30 mm da borda das USB.
  - YD-ESP32-S3 (VCC-GND Studio), footprint convertido do arquivo Altium do fabricante
    (github.com/shkuznetsov/YD-ESP32-S3): placa de 28 x 57 mm + 6 mm da antena do módulo, pinos em
    x = 1,30 / 26,70 mm (fileiras a 25,40 mm), pino 1 a 1,91 mm da borda de cima, pino 22 a 1,75 mm
    da borda das USB, mesma ordem de pinos da DevKitC-1.
O J1 é comum às duas; o J3 é um soquete 2x22: pinos pares a 22,86 mm (DevKitC-1), ímpares a 25,4 mm (YD).
Roteamento: roteador A* em grade (scripts/router.py) e trechos fixos à mão no conector USB-C
(dados, VBUS até o TVS, blindagem com trilhas de 1 mm). No fim, conferir_layout() mede as distâncias
que a v2.2 promete (TVS e 0 R da blindagem junto do J5, jacks junto do U7, trava junto do U5) e para
com erro se alguma passar do limite.
"""
import math
import os
import re
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from router import Router  # noqa: E402
import gen_schematic as gs  # noqa: E402

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROJ = gs.PROJ
FPDIR = "/usr/share/kicad/footprints"
TITLE = gs.TITLE

W, H = 120.0, 88.0          # tamanho da placa (mm)
OX, OY = 100.0, 100.0       # origem da placa na folha
CORNER_R = 3.0
HOLES = [(13.0, 5.0), (107.0, 5.0), (13.0, 83.0), (107.0, 83.0)]

# DevKitC-1: a ponta das USB passa 1 mm da borda de baixo, como na v1
DK_W, DK_L, DK_OVERHANG = 25.4, 62.865, 1.0
J1_X = W / 2 - 12.7                          # fileira comum (J1)
J3E_X, J3O_X = J1_X + 22.86, J1_X + 25.4     # J3: pares (DevKitC-1) e ímpares (YD)
DK_EDGE = H + DK_OVERHANG                    # borda das USB da DevKitC-1
PIN1_Y = DK_EDGE - 61.30                     # pino 1 (lado da antena)
DK_TOP = DK_EDGE - DK_L
DK_X0 = J1_X - 1.27
YD_X0, YD_W = J1_X - 1.30, 28.0
YD_TOP = PIN1_Y - 1.91                       # borda de cima da placa da YD (a antena passa 6 mm)
YD_BOTTOM = YD_TOP + 57.0
PITCH = 2.54

GRID = 0.254
GX0 = J1_X % GRID
GY0 = PIN1_Y % GRID

# Bornes: coluna da esquerda (JLF em cima) e da direita, passo de 8 mm
TB_LEFT_X, TB_RIGHT_X = 5.8, W - 5.8
TB_LEFT_Y0, TB_RIGHT_Y0, TB_PITCH = 24.0, 9.5, 32 * 0.254   # 8,128 mm (courtyard de 8,0 mm)
JLF_POS = (5.5, 8.0)                         # pino 1; pinos para baixo
SRV_LEFT_X, SRV_RIGHT_X = 19.6, 101.5
RS_LEFT_X, RS_RIGHT_X = 24.0, 96.5
RP_LEFT_X, RP_RIGHT_X = 28.5, 92.0
RC_DY = 1.4                                  # pull-up acima da raia, 1 nF abaixo
EXP_POS = (J3O_X + 4.8, PIN1_Y + 6 * PITCH + 5.08 - 0.0)   # pino 1 (3V3); pinos para cima

# USB-C (abertura para a borda de baixo) e o que fica em volta
USB_X = 84.0
USB_Y = H - 2.6
U6_POS = (USB_X, 74.0)
ANT_KEEPOUT = (J1_X + 1.93, YD_TOP - 6.0 - 1.0, J1_X + 20.9, DK_TOP + 8.5)

# v2.1 (rodada 2): conectores opcionais
BROOK_POS = (69.6, 7.5)                      # pino 1 do header Brook 2x10 (em cima, no centro; ponta da direita)
PH4_POS = (87.5, 8.5)                        # pino 1 do JST PH de 4 vias (A2/L3/R3/GND)
# v2.2: trava ao lado do U5 (o SRV05-4 que a protege) e jacks na borda do USB-C (a da frente do case),
# com o U7 ao lado (A-P1.8, A-P2.38)
LOCK_POS = (83.0, 15.0)                      # pino 1 do JST PH de 2 vias da chave de trava
JACK_X0, JACK_PITCH, JACK_Y = 22.5, 9.0, 83.1  # jacks 3,5 mm: corpo até y = 87,9, bico 2,6 mm para fora
JACK_ESD_POS = (33.0, 70.5)                  # U7 (SRV05-4 dos jacks); 100 nF e 100 k acima
TEST_POS = (77.53, 53.08)                    # pino 1 da barra 1x6 de pads de acesso (A-P3.64); pinos para baixo
D2_POS = (91.3, 81.05)                       # TVS do VBUS à direita do J5 (A-P2.37); 1 (catodo) em cima
L2_RC_X = 100.0                              # pull-up/1 nF (DNP) do L2 à direita do R12, para caber o D2
# Limites conferidos no fim (mm)
MAX_TVS_MM, MAX_SHIELD_R_MM, MIN_SHIELD_W_MM = 6.0, 3.5, 0.8
MAX_JACK_ESD_MM, MAX_LOCK_ESD_MM = 20.0, 25.0

MAX_ROUTE_ATTEMPTS = 8

# larguras
W_SIG, W_3V3, W_PWR = 0.25, 0.4, 0.6


def mm(v):
    return pcbnew.FromMM(v)


def P(x, y):
    return pcbnew.VECTOR2I(mm(OX + x), mm(OY + y))


def snap(v, o):
    return o + round((v - o) / GRID) * GRID


def sx(v):
    return snap(v, GX0)


def sy(v):
    return snap(v, GY0)


def parse_netlist(path):
    txt = open(path).read()
    comps = {}
    for m in re.finditer(r'\(comp \(ref "([^"]+)"\)(.*?)\(tstamps "([^"]+)"\)', txt, re.S):
        body = m.group(2)
        val = re.search(r'\(value "([^"]*)"\)', body).group(1)
        fp = re.search(r'\(footprint "([^"]*)"\)', body).group(1)
        btn = re.search(r'\(field \(name "Button"\) "([^"]*)"\)', body)
        dnp = re.search(r'\(property \(name "dnp"\)', body) is not None
        comps[m.group(1)] = dict(value=val, fp=fp, uuid=m.group(3), button=btn.group(1) if btn else None, dnp=dnp)
    nets = {}
    for m in re.finditer(r'\(net \(code "\d+"\) \(name "([^"]+)"\)(.*?)\)\)\s*(?=\(net|\)\s*\)\s*$)', txt, re.S):
        for n in re.finditer(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)', m.group(2)):
            nets[(n.group(1), n.group(2))] = m.group(1)
    return comps, nets


def add_text(board, text, x, y, size=1.0, layer=pcbnew.F_SilkS, thick=0.15, just=0, angle=0, mirror=False):
    if layer in (pcbnew.F_SilkS, pcbnew.B_SilkS):   # mínimo da JLCPCB: 1 mm de altura, traço de 0,15 mm
        size, thick = max(size, 1.0), max(thick, 0.15)
    t = pcbnew.PCB_TEXT(board)
    t.SetText(text)
    t.SetPosition(P(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(thick))
    t.SetHorizJustify({0: pcbnew.GR_TEXT_H_ALIGN_CENTER, -1: pcbnew.GR_TEXT_H_ALIGN_LEFT,
                       1: pcbnew.GR_TEXT_H_ALIGN_RIGHT}[just])
    if angle:
        t.SetTextAngleDegrees(angle)
    if mirror:
        t.SetMirrored(True)
    board.Add(t)
    return t


def add_line(board, x1, y1, x2, y2, layer, w):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(P(x1, y1))
    s.SetEnd(P(x2, y2))
    s.SetLayer(layer)
    s.SetWidth(mm(w))
    board.Add(s)


def add_rect(board, x1, y1, x2, y2, layer, w):
    add_line(board, x1, y1, x2, y1, layer, w)
    add_line(board, x2, y1, x2, y2, layer, w)
    add_line(board, x2, y2, x1, y2, layer, w)
    add_line(board, x1, y2, x1, y1, layer, w)


def add_arc(board, sx_, sy_, mx, my, ex, ey, layer, w):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetArcGeometry(P(sx_, sy_), P(mx, my), P(ex, ey))
    s.SetLayer(layer)
    s.SetWidth(mm(w))
    board.Add(s)


def outline(board):
    r = CORNER_R
    e = pcbnew.Edge_Cuts
    add_line(board, r, 0, W - r, 0, e, 0.1)
    add_line(board, W, r, W, H - r, e, 0.1)
    add_line(board, W - r, H, r, H, e, 0.1)
    add_line(board, 0, H - r, 0, r, e, 0.1)
    k = r * (1 - 0.70710678)
    add_arc(board, W - r, 0, W - k, k, W, r, e, 0.1)
    add_arc(board, W, H - r, W - k, H - k, W - r, H, e, 0.1)
    add_arc(board, r, H, k, H - k, 0, H - r, e, 0.1)
    add_arc(board, 0, r, k, k, r, 0, e, 0.1)


def load_fp(libid):
    lib, name = libid.split(":")
    path = os.path.join(HW, PROJ + ".pretty") if lib == PROJ else os.path.join(FPDIR, lib + ".pretty")
    fp = pcbnew.FootprintLoad(path, name)
    assert fp, libid
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


# ---------------------------------------------------------------- posicionamento
def placement():
    """{ref: (x, y, rotação em graus)} em mm, origem no canto de cima à esquerda."""
    pos = {}
    lanes = {}
    for i, name in enumerate(gs.LEFT_SIDE):
        lanes[name] = ("L", sy(TB_LEFT_Y0 + i * TB_PITCH))
    for i, name in enumerate(gs.RIGHT_SIDE):
        lanes[name] = ("R", sy(TB_RIGHT_Y0 + i * TB_PITCH))
    for k, name in enumerate(gs.BUTTON_ORDER):
        side, y = lanes[name]
        if name == "L2":      # v2.2: o D2 ocupa a coluna do pull-up/1 nF do L2 (os dois são DNP)
            pos[f"J{10 + k}"] = (TB_RIGHT_X, y, 90)
            pos[f"R{1 + k}"] = (sx(RS_RIGHT_X), y, 180)
            pos[f"R{21 + k}"] = (sx(L2_RC_X), sy(y - RC_DY), 180)
            pos[f"C{1 + k}"] = (sx(L2_RC_X), sy(y + RC_DY), 180)
        elif side == "L":
            pos[f"J{10 + k}"] = (TB_LEFT_X, y, -90)
            pos[f"R{1 + k}"] = (sx(RS_LEFT_X), y, 0)               # 1 = borne, 2 = GPIO
            pos[f"R{21 + k}"] = (sx(RP_LEFT_X), sy(y - RC_DY), 0)  # 1 = GPIO, 2 = 3V3
            pos[f"C{1 + k}"] = (sx(RP_LEFT_X), sy(y + RC_DY), 0)   # 1 = GPIO, 2 = GND
        else:
            pos[f"J{10 + k}"] = (TB_RIGHT_X, y, 90)
            pos[f"R{1 + k}"] = (sx(RS_RIGHT_X), y, 180)
            pos[f"R{21 + k}"] = (sx(RP_RIGHT_X), sy(y - RC_DY), 180)
            pos[f"C{1 + k}"] = (sx(RP_RIGHT_X), sy(y + RC_DY), 180)
    for gi, (ref, chans) in enumerate(gs.ESD_GROUPS):
        side = lanes[chans[0]][0]
        yc = sum(lanes[c][1] for c in chans) / len(chans)
        x = SRV_LEFT_X if side == "L" else SRV_RIGHT_X
        pos[ref] = (sx(x), sy(yc), 0)
        pos[f"C{21 + gi}"] = (sx(x), sy(yc - 3.4), 0)    # 1 = 3V3 (esquerda), 2 = GND
    pos["J1"] = (J1_X, PIN1_Y, 0)
    pos["J3"] = (J3O_X, PIN1_Y, 0)
    pos["J2"] = (sx(EXP_POS[0]), PIN1_Y + 8 * PITCH, 180)
    pos["J4"] = (JLF_POS[0], JLF_POS[1], -90)
    pos["J5"] = (USB_X, USB_Y, 0)
    pos["U6"] = (U6_POS[0], U6_POS[1], -90)
    pos["R40"] = (USB_X - 4.2, USB_Y - 7.4, 90)      # CC1: 1 embaixo, 2 (GND) em cima
    pos["R41"] = (USB_X + 3.6, USB_Y - 7.4, 90)      # CC2
    pos["R42"] = (sx(77.5), PIN1_Y + 18 * PITCH, 180)  # D+: 1 = lado USB-C (direita)
    pos["R43"] = (sx(77.5), PIN1_Y + 19 * PITCH, 180)  # D-
    pos["C20"] = (88.5, 71.0, 90)                    # desacoplamento do pino 5 do U6: 1 (VBUS) embaixo
    pos["D1"] = (88.5, 64.5, -90)                    # 1 (catodo, +5V) em cima, 2 (anodo, VBUS) embaixo
    for i, (hx, hy) in enumerate(HOLES, 1):
        pos[f"H{i}"] = (hx, hy, 0)
    # ---- rodada 2 (v2.1)
    for gi, (ref, chans) in enumerate(gs.ESD_GROUPS):     # 100 k da referência do SRV05-4, acima do 100 nF
        x, y, _ = pos[ref]
        pos[f"R{50 + gi}"] = (x, sy(y - 5.1), 0)          # 1 = ESD_REF (esquerda), 2 = 3V3
    pos["J6"] = BROOK_POS + (-90,)                        # pinos para -x; ímpares em cima, pares embaixo
    pos["J8"] = PH4_POS + (180,)                          # entrada lateral virada para a borda de cima
    pos["J7"] = LOCK_POS + (0,)
    pos["R44"] = (LOCK_POS[0] - 4.5, LOCK_POS[1], 180)    # 1 = LOCK_EXT (direita, junto do J7), 2 = LOCK
    pos["D2"] = D2_POS + (-90,)                           # TVS: 1 (catodo, VBUS) em cima
    pos["C30"] = (85.2, 57.8, 90)
    pos["R45"] = (85.2, 61.3, 90)
    pos["F1"] = (85.2, 66.5, 90)
    for ref, y in (("C31", 81.6), ("R48", 83.9), ("R49", 86.1)):   # blindagem: 1 = USB_SHIELD (direita)
        pos[ref] = (SHIELD_X, y, 180)
    for i, (ref, _) in enumerate(gs.JACKS):
        pos[ref] = (JACK_X0 + i * JACK_PITCH, JACK_Y, 90)   # boca do jack na borda de baixo (y = 88)
    ux, uy = JACK_ESD_POS
    pos[gs.JACK_ESD[0]] = (sx(ux), sy(uy), 0)
    pos["C26"] = (sx(ux), sy(uy - 3.4), 0)
    pos["R55"] = (sx(ux), sy(uy - 5.1), 0)
    pos["J9"] = TEST_POS + (0,)
    return pos, lanes


SHIELD_X = 76.8                              # coluna do R48 (0 R), R49 e C31 (DNP) à esquerda do J5
SHIELD_W = 1.0                               # largura das trilhas da blindagem (A-P2.36)
GND_SHIELD_VIAS = [(74.75, 82.3), (74.75, 83.9), (74.75, 85.5)]


def shield_and_tvs():
    """Trechos fixos da v2.2, em coordenadas da placa: (trilhas, vias).

    Blindagem (A-P2.36): os 4 pads S1 do J5 unidos por trilhas de 1 mm (F.Cu do lado esquerdo e um anel
    em B.Cu por baixo do conector), o pad 1 do R48/R49/C31 numa barra de 1 mm a ~2,5 mm do S1 e o pad 2
    numa barra de GND com 3 vias. TVS (A-P2.37): do via central do VBUS (o que sobe ao USBLC6), em B.Cu,
    até um via ao lado do pad 1 do D2."""
    sl, sr = USB_X - 4.32, USB_X + 4.32                   # pads S1 (x), da frente e de trás
    yf, yb = USB_Y - 3.13, USB_Y + 1.05
    p1, p2 = SHIELD_X + 0.912, SHIELD_X - 0.912           # pads 1 e 2 do 0805 girado 180
    tr = [("USB_SHIELD", 0, [(sl, yf), (sl, yb)], SHIELD_W),
          ("USB_SHIELD", 0, [(p1, 83.9), (sl, 83.9)], SHIELD_W),
          ("USB_SHIELD", 0, [(p1, 81.6), (p1, 86.1)], SHIELD_W),
          ("USB_SHIELD", 1, [(sl, yf), (sl, yb), (sr, yb), (sr, yf)], SHIELD_W),
          ("GND", 0, [(p2, 81.6), (p2, 86.1)], SHIELD_W)]
    vias = []
    for (vx, vy) in GND_SHIELD_VIAS:
        tr.append(("GND", 0, [(p2, vy), (vx, vy)], 0.8))
        vias.append(("GND", vx, vy))
    # VBUS -> D2: B.Cu do via central (USB_X, USB_Y - 7.0) para a direita, via, F.Cu até o pad 1
    dx, dy = D2_POS
    vx, vy = dx - 1.4, USB_Y - 7.0
    tr.append(("VBUS", 1, [(USB_X, vy), (vx, vy)], W_PWR))
    tr.append(("VBUS", 0, [(vx, vy), (dx, vy)], W_PWR))
    vias.append(("VBUS", vx, vy))
    return tr, vias


# Trechos fixos do USB-C, em coordenadas locais do J5 (abertura para +y)
def usb_fanout():
    tr = []   # (rede, camada, [(x, y), ...], largura)
    vias = []  # (rede, x, y)
    # GND: A1/B12 e B1/A12 sobem até um via cada (a blindagem tem rede própria, USB_SHIELD)
    tr.append(("GND", 0, [(-3.25, -4.045), (-3.25, -5.5)], 0.3))
    tr.append(("GND", 0, [(3.25, -4.045), (3.25, -5.5)], 0.3))
    vias += [("GND", -3.25, -5.5), ("GND", 3.25, -5.5)]
    # VBUS: dois grupos de pads ligados por baixo (B.Cu) e um via no meio até o pino 5 do USBLC6
    tr.append(("VBUS", 0, [(-2.45, -4.045), (-2.45, -5.4)], 0.5))
    tr.append(("VBUS", 0, [(2.45, -4.045), (2.45, -5.4)], 0.5))
    vias += [("VBUS", -2.45, -5.4), ("VBUS", 2.45, -5.4), ("VBUS", 0.0, -7.0)]
    tr.append(("VBUS", 1, [(-2.45, -5.4), (2.45, -5.4)], 0.5))
    tr.append(("VBUS", 1, [(0.0, -5.4), (0.0, -7.0)], 0.5))
    tr.append(("VBUS", 0, [(0.0, -7.0), (0.0, -10.2625)], 0.3))
    # D-: A7 junta com B7 por cima (sob o corpo do conector), desce por B7 até o pino 4 do USBLC6
    tr.append(("USB_C_DN", 0, [(0.25, -4.045), (0.25, -2.9), (-0.75, -2.9), (-0.75, -4.045)], 0.25))
    tr.append(("USB_C_DN", 0, [(-0.75, -4.045), (-0.75, -8.4), (-0.95, -8.6), (-0.95, -10.2625)], 0.25))
    # D+: A6 junta com B6 por baixo, desce por B6 até o pino 6 do USBLC6
    tr.append(("USB_C_DP", 0, [(-0.25, -4.045), (-0.25, -5.3), (0.75, -5.3)], 0.25))
    tr.append(("USB_C_DP", 0, [(0.75, -4.045), (0.75, -8.4), (0.95, -8.6), (0.95, -10.2625)], 0.25))
    # USBLC6 (girado -90): pino 4 -> 3 (I/O2) e 6 -> 1 (I/O1), retos por baixo do corpo
    tr.append(("USB_C_DN", 0, [(-0.95, -10.2625), (-0.95, -12.5375)], 0.25))
    tr.append(("USB_C_DP", 0, [(0.95, -10.2625), (0.95, -12.5375)], 0.25))
    # CC: tocos até onde o roteador assume
    tr.append(("USB_CC1", 0, [(-1.25, -4.045), (-1.25, -6.4), (-1.9, -7.05)], 0.25))
    tr.append(("USB_CC2", 0, [(1.75, -4.045), (1.75, -6.4), (2.4, -7.05)], 0.25))
    starts = {"USB_CC1": (-1.9, -7.05), "USB_CC2": (2.4, -7.05), "VBUS": (2.45, -5.4)}
    g = lambda p: (USB_X + p[0], USB_Y + p[1])  # noqa: E731
    tr = [(n, L, [g(p) for p in pts], w) for (n, L, pts, w) in tr]
    vias = [(n,) + g((x, y)) for (n, x, y) in vias]
    starts = {n: g(p) for n, p in starts.items()}
    return tr, vias, starts


# pads cobertos pelos trechos fixos (o roteador não liga de novo)
HAND_PADS = {("J5", p) for p in ("A1", "A12", "B1", "B12", "A4", "A9", "B4", "B9", "A5", "B5",
                                  "A6", "A7", "B6", "B7", "S1")} | {("U6", "4"), ("U6", "5"), ("U6", "6")} \
    | {(r, n) for r in ("R48", "R49", "C31") for n in ("1", "2")} | {("D2", "1")}


def main(netlist):
    comps, pinnets = parse_netlist(netlist)
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    ds = board.GetDesignSettings()
    ds.m_TrackMinWidth = mm(0.25)
    ds.m_MinClearance = mm(0.2)
    ds.m_ViasMinSize = mm(0.6)
    ds.m_MinThroughDrill = mm(0.3)
    ds.m_CopperEdgeClearance = mm(0.3)
    ds.SetAuxOrigin(P(0, H))      # origem de furação/posição = canto de baixo à esquerda (CPL da JLCPCB)
    ds.SetGridOrigin(P(0, H))
    tb = board.GetTitleBlock()
    tb.SetTitle(TITLE)
    tb.SetRevision(gs.REV)
    tb.SetDate(gs.DATE)
    tb.SetComment(0, f"Carrier ESP32-S3-DevKitC-1 / YD-ESP32-S3, 2 camadas, {W:.0f} x {H:.0f} mm")
    tb.SetComment(1, "Gerado por hardware/scripts/gen_board.py")

    netinfo = {}
    for name in sorted(set(pinnets.values())):
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni

    outline(board)
    pos, lanes = placement()

    fps = {}
    for ref, c in sorted(comps.items()):
        fp = load_fp(c["fp"])
        fp.SetReference(ref)
        fp.SetValue(c["value"])
        fp.SetPath(pcbnew.KIID_PATH("/" + c["uuid"]))
        x, y, rot = pos[ref]
        fp.SetPosition(P(x, y))
        if rot:
            fp.SetOrientationDegrees(rot)
        if c["dnp"]:
            fp.SetDNP(True)
            fp.SetExcludedFromPosFiles(True)
        board.Add(fp)
        fps[ref] = fp
        for pad in fp.Pads():
            n = pinnets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(netinfo[n])
        r = fp.Reference()
        r.SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
        r.SetTextThickness(mm(0.12))
        # referências na camada de fabricação (serigrafia limpa: só nomes úteis para a montagem)
        if not ref.startswith("H"):
            r.SetLayer(pcbnew.F_Fab)
            r.SetPosition(P(x, y))
            r.SetTextAngleDegrees(0)
        else:
            r.SetVisible(False)
        fp.Value().SetVisible(False)

    # ------------------------------------------------------------ serigrafia
    def padxy(ref, num):
        for pad in fps[ref].Pads():
            if pad.GetNumber() == num:
                c = pad.GetPosition()
                return pcbnew.ToMM(c.x) - OX, pcbnew.ToMM(c.y) - OY
        raise KeyError((ref, num))

    for k, name in enumerate(gs.BUTTON_ORDER):
        side, y = lanes[name]
        gpio = comps[f"J{10 + k}"]["button"].split()[1].strip("()").replace("GPIO", "IO")
        if side == "L":
            add_text(board, f"{name} {gpio}", 10.2, y + 1.75, size=0.9, thick=0.15, just=-1)
        else:
            add_text(board, f"{name} {gpio}", W - 10.2, y - 2.0, size=0.9, thick=0.15, just=1)
    add_text(board, "1 = sinal  2 = GND", 2.0, 79.5, size=0.8, thick=0.12, just=-1)
    add_text(board, "1 = sinal  2 = GND", W - 2.0, 86.2, size=0.8, thick=0.12, just=1)
    # JLF
    jx, jy = JLF_POS
    add_text(board, "JLF", jx, jy - 5.0, size=1.0, thick=0.15)
    for i, t in enumerate(["GND", "BAIXO", "CIMA", "DIR", "ESQ"]):
        add_text(board, t, jx + 4.2, jy + i * 2.5, size=0.8, thick=0.12, just=-1)
    # EXP: rótulos na ordem dos pinos do gerador (pino 1 embaixo), A-P2.39
    ex, ey, _ = pos["J2"]
    for i, n in enumerate(gs.EXP_PINS):
        add_text(board, gs.EXP_SILK[n], ex + 1.9, ey - i * PITCH, size=0.8, thick=0.12, just=-1)
    add_text(board, "EXP", ex + 1.9, ey - 3 * PITCH - 2.2, size=0.9, thick=0.15, just=-1)
    # DevKit
    cx = J1_X + 12.7
    add_text(board, TITLE, 60.0, 2.6, size=1.0, thick=0.15)
    add_text(board, "antena para cima", cx, 40.0, size=0.9, thick=0.14)
    add_text(board, "C1 = DevKitC-1", cx, 46.0, size=0.8, thick=0.12)
    add_text(board, "YD = YD-ESP32-S3", cx, 48.0, size=0.8, thick=0.12)
    add_text(board, "J1", J1_X, PIN1_Y - 2.6, size=0.9, thick=0.14)
    add_text(board, "C1", J3E_X, PIN1_Y - 2.6, size=0.8, thick=0.12)
    add_text(board, "YD", J3O_X + 0.3, PIN1_Y - 2.6, size=0.8, thick=0.12)
    add_text(board, "USB-C", 66.0, H - 2.0, size=1.0, thick=0.15)
    # v2.1: conectores opcionais
    bx, by = BROOK_POS
    add_text(board, "BROOK 2x10 (1-2 = NC)", bx - 11.4, by + 5.3, size=1.0, thick=0.15)
    add_text(board, "1", bx + 2.0, by, size=1.0, thick=0.15)
    px, py = PH4_POS
    add_text(board, "GND R3 L3 A2", px - 3.0, py + 3.5, size=1.0, thick=0.15)
    lx, ly = LOCK_POS
    lock_gpio = gs.parse_extras()["kLockSwitch"]["gpio"]      # A-P2.41: mesmo GPIO do esquemático
    add_text(board, f"LOCK IO{lock_gpio} (1=sinal)", lx + 1.0, ly + 5.6, size=1.0, thick=0.15)
    for i, (ref, name) in enumerate(gs.JACKS):
        add_text(board, name, JACK_X0 + i * JACK_PITCH, JACK_Y - 2.5, size=1.0, thick=0.15)   # entre os furos
    # pads de acesso (A-P3.64)
    tx, ty = TEST_POS
    for i, (_, net) in enumerate(gs.TEST_PADS):
        add_text(board, net, tx + 1.9, ty + i * PITCH, size=1.0, thick=0.15, just=-1)
    add_text(board, "TESTE", tx + 1.9, ty - 2.5, size=1.0, thick=0.15, just=-1)
    # contornos das DevKits na camada de fabricação
    f = pcbnew.F_Fab
    add_rect(board, DK_X0, DK_TOP, DK_X0 + DK_W, DK_EDGE, f, 0.1)
    add_rect(board, YD_X0, YD_TOP, YD_X0 + YD_W, YD_BOTTOM, f, 0.1)
    add_rect(board, YD_X0 + 4.0, YD_TOP - 6.0, YD_X0 + 24.0, YD_TOP, f, 0.1)
    add_text(board, "DevKitC-1", cx, DK_TOP + 1.5, size=1.0, layer=f, thick=0.15)
    add_text(board, "YD-ESP32-S3", cx, YD_TOP - 3.0, size=1.0, layer=f, thick=0.15)
    # face de baixo: sob a antena não há cobre (os jacks da v2.2 ocupam a borda de baixo)
    add_text(board, TITLE, W / 2, 22.0, size=1.5, thick=0.25, layer=pcbnew.B_SilkS, mirror=True)

    # ------------------------------------------------------------ área sem cobre sob a antena
    ka = pcbnew.ZONE(board)
    ka.SetIsRuleArea(True)
    ka.SetDoNotAllowTracks(True)
    ka.SetDoNotAllowVias(True)
    ka.SetDoNotAllowCopperPour(True)
    ka.SetDoNotAllowPads(False)
    ka.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    ls.AddLayer(pcbnew.F_Cu)
    ls.AddLayer(pcbnew.B_Cu)
    ka.SetLayerSet(ls)
    ka.SetZoneName("ANTENNA_KEEPOUT")
    o = ka.Outline()
    o.NewOutline()
    x1, y1, x2, y2 = ANT_KEEPOUT
    for (x, y) in ((x1, y1), (x2, y1), (x2, y2), (x1, y2)):
        o.Append(mm(OX + x), mm(OY + y))
    board.Add(ka)

    # ------------------------------------------------------------ obstáculos do roteador
    rt = Router(W, H, GRID, GX0, GY0, edge_clear=0.6)
    for (hx, hy) in HOLES:
        rt.add_circle(hx, hy, 1.6 + 0.4, None, both=True)
    rt.add_rect(*ANT_KEEPOUT, None)
    for d in board.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() == pcbnew.F_SilkS:
            bb = d.GetBoundingBox()
            rt.add_novia_rect(pcbnew.ToMM(bb.GetX()) - OX - 0.1, pcbnew.ToMM(bb.GetY()) - OY - 0.1,
                              pcbnew.ToMM(bb.GetRight()) - OX + 0.1, pcbnew.ToMM(bb.GetBottom()) - OY + 0.1)
    pads_by_net = {}
    for ref, fp in fps.items():
        for pad in fp.Pads():
            if pad.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                c = pad.GetPosition()
                rt.add_circle(pcbnew.ToMM(c.x) - OX, pcbnew.ToMM(c.y) - OY,
                              pcbnew.ToMM(pad.GetDrillSize().x) / 2 + 0.05, None)
                continue
            c = pad.GetPosition()
            x, y = pcbnew.ToMM(c.x) - OX, pcbnew.ToMM(c.y) - OY
            bb = pad.GetBoundingBox()
            hx = pcbnew.ToMM(bb.GetWidth()) / 2
            hy = pcbnew.ToMM(bb.GetHeight()) / 2
            shape = pad.GetShape(pcbnew.F_Cu)
            if shape == pcbnew.PAD_SHAPE_CIRCLE:
                rr = hx
            elif shape == pcbnew.PAD_SHAPE_OVAL:
                rr = min(hx, hy)
            else:
                rr = 0.0
            net = pad.GetNetname() or None
            rt.add_pad(x, y, hx, hy, rr, net)
            if net:
                pads_by_net.setdefault(net, []).append((ref, pad.GetNumber(), x, y,
                                                         pad.GetAttribute() == pcbnew.PAD_ATTRIB_SMD))

    track_ends = {}   # (rede, face, x, y) -> [(trilha, outra ponta)], para as trocas de face em pad THT

    def rnd(q):
        return (round(q[0], 3), round(q[1], 3))

    def add_track(net, layer, a, b, w):
        t = pcbnew.PCB_TRACK(board)
        track_ends.setdefault((net, layer) + rnd(a), []).append((t, rnd(b)))
        track_ends.setdefault((net, layer) + rnd(b), []).append((t, rnd(a)))
        t.SetStart(P(*a))
        t.SetEnd(P(*b))
        t.SetWidth(mm(w))
        t.SetLayer(pcbnew.F_Cu if layer == 0 else pcbnew.B_Cu)
        t.SetNet(netinfo[net])
        board.Add(t)

    via_at = set()
    via_list = []
    pad_merges = []

    def add_via(net, x, y):
        key = (round(x, 3), round(y, 3))
        if key in via_at:   # duas ligações da mesma rede podem trocar de face no mesmo ponto
            return
        # outro via da mesma rede muito perto (furos a < 0,254 mm, regra da JLCPCB): liga nele pelas duas faces
        for (vx, vy, vnet) in via_list:
            if vnet == net and math.hypot(vx - x, vy - y) < 0.9:
                for layer in (0, 1):
                    add_track(net, layer, (x, y), (vx, vy), W_SIG)
                return
        # pad THT da mesma rede muito perto (furo a furo, regra da JLCPCB): troca de face no próprio pad.
        # As trilhas até o pad só entram no fim, nas faces que chegam a este ponto (pad_merges).
        for (_, _, px, py, smd) in pads_by_net.get(net, []):
            if not smd and math.hypot(px - x, py - y) < 1.3:
                pad_merges.append((net, x, y, px, py))
                return
        via_list.append((x, y, net))
        via_at.add(key)
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(P(x, y))
        v.SetViaType(pcbnew.VIATYPE_THROUGH)
        v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        v.SetWidth(mm(0.6))
        v.SetDrill(mm(0.3))
        v.SetNet(netinfo[net])
        board.Add(v)

    # ------------------------------------------------------------ trechos fixos do USB-C
    htr, hvias, usb_starts = usb_fanout()
    s_tr, s_vias = shield_and_tvs()
    htr, hvias = htr + s_tr, hvias + s_vias
    for (net, L, pts, w) in htr:
        for a, b in zip(pts, pts[1:]):
            add_track(net, L, a, b, w)
            rt.add_seg(L, a[0], a[1], b[0], b[1], w / 2, net)
    for (net, x, y) in hvias:
        add_via(net, x, y)
        rt.add_circle(x, y, 0.3, net, both=True)
    # GND da barra de teste (pino 1) direto do pino 1 (GND) do EXP, logo acima (A-P3.64)
    a, b = padxy("J2", "1"), padxy("J9", "1")
    add_track("GND", 0, a, b, 0.5)
    rt.add_seg(0, a[0], a[1], b[0], b[1], 0.25, "GND")

    # ------------------------------------------------------------ via de GND ao lado de cada pad SMD de GND
    gnd_vias = 0
    for (ref, num, x, y, smd) in pads_by_net.get("GND", []):
        if not smd or (ref, num) in HAND_PADS:
            continue
        cx_, cy_ = pcbnew.ToMM(fps[ref].GetPosition().x) - OX, pcbnew.ToMM(fps[ref].GetPosition().y) - OY
        ux, uy = x - cx_, y - cy_
        n = math.hypot(ux, uy) or 1.0
        ux, uy = ux / n, uy / n
        base = math.atan2(uy, ux)
        placed = False
        for dist in (1.25, 1.5, 1.8, 2.2):
            for da in (0, 30, -30, 60, -60, 90, -90, 120, -120, 150, -150, 180):
                a = base + math.radians(da)
                vx, vy = x + dist * math.cos(a), y + dist * math.sin(a)
                if not rt.via_ok("GND", vx, vy, extra=0.05):
                    continue
                if not rt.seg_ok("GND", 0, x, y, vx, vy, 0.15):
                    continue
                x1, y1, x2, y2 = ANT_KEEPOUT
                if x1 - 0.5 < vx < x2 + 0.5 and y1 - 0.5 < vy < y2 + 0.5:
                    continue
                add_via("GND", vx, vy)
                add_track("GND", 0, (x, y), (vx, vy), 0.3)
                rt.add_circle(vx, vy, 0.3, "GND", both=True)
                rt.add_seg(0, x, y, vx, vy, 0.15, "GND")
                gnd_vias += 1
                placed = True
                break
            if placed:
                break
        if not placed:
            print("SEM VIA DE GND:", ref, num)
    print("vias de GND dos SMD:", gnd_vias)
    gnd_via_pts = [(vx, vy) for (vx, vy, vnet) in via_list if vnet == "GND"]

    # ------------------------------------------------------------ redes a rotear (árvore geradora mínima)
    def terminals(net):
        pts = [(x, y, smd) for (r, n, x, y, smd) in pads_by_net.get(net, []) if (r, n) not in HAND_PADS]
        if net in usb_starts:
            pts.append(usb_starts[net] + (True,))
        return pts

    def mst(pts):
        if len(pts) < 2:
            return []
        inside, edges = {0}, []
        while len(inside) < len(pts):
            best = None
            for i in inside:
                for j in range(len(pts)):
                    if j in inside:
                        continue
                    d = math.hypot(pts[i][0] - pts[j][0], pts[i][1] - pts[j][1])
                    if best is None or d < best[0]:
                        best = (d, i, j)
            d, i, j = best
            inside.add(j)
            edges.append((d, pts[i], pts[j]))
        return edges

    def width(net):
        if net in ("+5V", "VBUS", "VBUS_F"):
            return W_PWR
        if net == "+3V3":
            return W_3V3
        return W_SIG

    groups = [
        [n for n in pinnets.values() if n.startswith("USB_")],
        [n for n in pinnets.values() if n.startswith("BTN_") and n.endswith("_EXT")],
        [n for n in pinnets.values() if n.startswith("BTN_") and not n.endswith("_EXT")],
        ["I2C_SDA", "I2C_SCL"],
        ["VBUS", "VBUS_F", "+5V"],
        ["+3V3"],
    ]
    done = {n for g in groups for n in g} | {"GND"}
    groups.append(sorted({n for n in pinnets.values() if n not in done}))   # LOCK, ESD_REF_*, VBUS_RC...
    jobs = []
    for prio, g in enumerate(groups):
        for net in sorted(set(g)):
            for (d, a, b) in mst(terminals(net)):
                # parte de um THT quando houver (o roteador sempre sai pela face de cima)
                if b[2] and not a[2]:
                    a, b = b, a
                jobs.append((prio, d, net, a, b))
    # GND da barra de teste e do EXP (pino 1 dos dois, ligados à mão): uma rota própria, antes de tudo,
    # até o via de GND mais perto; sem ela, as rotas do I2C e da trava fecham uma ilha em volta
    tx, ty = padxy("J9", "1")
    gv = min(gnd_via_pts, key=lambda v: math.hypot(v[0] - tx, v[1] - ty))
    jobs.append((-1, math.hypot(gv[0] - tx, gv[1] - ty), "GND", (tx, ty, False), (gv[0], gv[1], False)))
    jobs.sort(key=lambda j: (j[0], j[1]))
    # Roteamento em sequência; se alguma ligação falhar, recomeça do zero com as que falharam na frente
    # (as ligações longas que cruzam a placa, como as do header Brook, precisam passar antes das curtas).
    base_obs, first = list(rt.obs), []
    for attempt in range(1, MAX_ROUTE_ATTEMPTS + 1):
        rt.obs, rt.nvias, rt.length = list(base_obs), 0, 0.0
        order = [j for j in jobs if j[2:] in first] + [j for j in jobs if j[2:] not in first]
        failed, result = [], []
        for (_, _, net, a, b) in order:
            segs = rt.route(net, a[:2], b[:2], width(net), b_top=b[2])
            if segs is None:
                failed.append((net, a, b))
            else:
                result.append((net, segs))
        print(f"roteamento, tentativa {attempt}: {len(failed)} falha(s)")
        if not failed:
            break
        first = failed + [f for f in first if f not in failed]
    for net, segs in result:
        for s_ in segs:
            if s_[0] == "via":
                add_via(net, s_[1], s_[2])
            else:
                _, layer, x1, y1, x2, y2 = s_
                add_track(net, layer, (x1, y1), (x2, y2), width(net))
    for (net, x, y, px, py) in pad_merges:
        for layer in (0, 1):
            ends = track_ends.get((net, layer) + rnd((x, y)), [])
            if any(o != rnd((px, py)) for _, o in ends):
                add_track(net, layer, (x, y), (px, py), W_SIG)
            else:   # nesta face só havia o toco entre o pad e o ponto: sai (ficaria solto)
                for t, _ in ends:
                    if t.GetParent():
                        board.Remove(t)
    if failed:
        print("ROTEAMENTO FALHOU:", [(n, a[:2], b[:2]) for (n, a, b) in failed])
    print("roteador:", rt.stats(), "ligações:", len(jobs))
    layout_errs = conferir_layout(board, padxy)

    # ------------------------------------------------------------ costura de GND
    courtyards = []
    for ref, fp in fps.items():
        if ref.startswith("H"):
            continue
        bbs = [g.GetBoundingBox() for g in fp.GraphicalItems() if g.GetLayer() == pcbnew.F_CrtYd]
        if not bbs:
            continue
        courtyards.append((min(pcbnew.ToMM(b.GetX()) for b in bbs) - OX, min(pcbnew.ToMM(b.GetY()) for b in bbs) - OY,
                           max(pcbnew.ToMM(b.GetRight()) for b in bbs) - OX,
                           max(pcbnew.ToMM(b.GetBottom()) for b in bbs) - OY))
    textboxes = []
    for d in board.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            bb = d.GetBoundingBox()
            textboxes.append((pcbnew.ToMM(bb.GetX()) - OX, pcbnew.ToMM(bb.GetY()) - OY,
                              pcbnew.ToMM(bb.GetRight()) - OX, pcbnew.ToMM(bb.GetBottom()) - OY))
    nst = 0
    step = 6.35
    yy = 2.54
    while yy < H:
        xx = 2.54
        while xx < W:
            x, y = sx(xx), sy(yy)
            ok = 2.0 < x < W - 2.0 and 2.0 < y < H - 2.0
            ok = ok and all((x - hx) ** 2 + (y - hy) ** 2 > 4.5 ** 2 for hx, hy in HOLES)
            ok = ok and not any(c[0] - 0.4 < x < c[2] + 0.4 and c[1] - 0.4 < y < c[3] + 0.4 for c in courtyards)
            ok = ok and not any(c[0] - 0.8 < x < c[2] + 0.8 and c[1] - 0.8 < y < c[3] + 0.8 for c in textboxes)
            x1, y1, x2, y2 = ANT_KEEPOUT
            ok = ok and not (x1 - 1 < x < x2 + 1 and y1 - 1 < y < y2 + 1)
            if ok and rt.via_ok("__stitch__", x, y, extra=0.15):
                add_via("GND", x, y)
                rt.add_circle(x, y, 0.3, "GND", both=True)
                nst += 1
            xx += step
        yy += step
    print("vias de costura:", nst)

    # ------------------------------------------------------------ planos de GND nas duas faces
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(netinfo["GND"])
        z.SetZoneName("GND_" + ("F" if layer == pcbnew.F_Cu else "B"))
        z.SetLocalClearance(mm(0.3))
        z.SetMinThickness(mm(0.25))
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        z.SetAssignedPriority(0)
        o = z.Outline()
        o.NewOutline()
        for (x, y) in ((0, 0), (W, 0), (W, H), (0, H)):
            o.Append(mm(OX + x), mm(OY + y))
        board.Add(z)
    out = os.path.join(HW, PROJ + ".kicad_pcb")
    board.SetFileName(out)
    pcbnew.SaveBoard(out, board)
    # encher os planos numa placa recém-carregada (encher um BOARD() montado na memória derruba o pcbnew 9)
    board = pcbnew.LoadBoard(out)
    board.BuildConnectivity()
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    pcbnew.SaveBoard(out, board)
    print("salvo", out, "falhas:", len(failed))
    for e in layout_errs:
        print("ERRO DE LAYOUT:", e)
    return 1 if failed or layout_errs else 0


def conferir_layout(board, padxy):
    """Distâncias e larguras que a v2.2 promete (A-P2.36, A-P2.37, A-P2.38). Devolve a lista de erros e
    imprime o relatório conector -> SRV05-4 de cada conector opcional."""
    errs = []
    fps = {fp.GetReference(): fp for fp in board.GetFootprints()}

    def pads(ref, num=None):
        return [(pcbnew.ToMM(p.GetPosition().x) - OX, pcbnew.ToMM(p.GetPosition().y) - OY, p.GetNetname())
                for p in fps[ref].Pads() if num is None or p.GetNumber() == num]

    def dist(a, b):
        return min(math.hypot(x1 - x2, y1 - y2) for (x1, y1, *_) in a for (x2, y2, *_) in b)

    d = dist(pads("D2", "1"), [p for n in ("A4", "A9", "B4", "B9") for p in pads("J5", n)])
    print(f"layout: D2 (TVS, catodo) a {d:.1f} mm dos pads de VBUS do J5 (limite {MAX_TVS_MM})")
    if d > MAX_TVS_MM:
        errs.append(f"D2 a {d:.1f} mm do VBUS do J5 (> {MAX_TVS_MM})")
    d = dist(pads("R48", "1"), pads("J5", "S1"))
    print(f"layout: R48 (blindagem) a {d:.1f} mm do pad S1 mais próximo (limite {MAX_SHIELD_R_MM})")
    if d > MAX_SHIELD_R_MM:
        errs.append(f"R48 a {d:.1f} mm da blindagem (> {MAX_SHIELD_R_MM})")
    ws = [pcbnew.ToMM(t.GetWidth()) for t in board.GetTracks()
          if t.GetNetname() == "USB_SHIELD" and t.GetClass() == "PCB_TRACK"]
    if not ws or min(ws) < MIN_SHIELD_W_MM:
        errs.append(f"blindagem com trilha de {min(ws or [0]):.2f} mm (< {MIN_SHIELD_W_MM})")
    else:
        print(f"layout: blindagem com {len(ws)} trilhas, a mais fina de {min(ws):.2f} mm")
    # conector opcional -> SRV05-4 mais próximo na mesma rede (pad de sinal)
    srvs = [r for r in fps if re.fullmatch(r"U[1-5]", r) or r == gs.JACK_ESD[0]]
    srv_pads = [p for r in srvs for p in pads(r) if p[2] not in ("GND", "") and not p[2].startswith("ESD_REF")]
    limits = {r: MAX_JACK_ESD_MM for r, _ in gs.JACKS} | {"J7": MAX_LOCK_ESD_MM}
    for ref in [r for r, _ in gs.JACKS] + ["J7", "J8", "J6", "J4"]:
        worst = 0.0
        for (x, y, net) in pads(ref):
            if not net.endswith("_EXT"):
                continue
            same = [p for p in srv_pads if p[2] == net]
            worst = max(worst, dist([(x, y)], same))
        lim = limits.get(ref)
        print(f"layout: {ref} -> SRV05-4 mais perto da mesma rede: pior pino a {worst:.1f} mm"
              + (f" (limite {lim})" if lim else " (só relatório)"))
        if lim and worst > lim:
            errs.append(f"{ref} a {worst:.1f} mm do SRV05-4 (> {lim})")
    return errs


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))

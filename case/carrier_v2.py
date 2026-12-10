"""Cotas da carrier v2 (hardware/) usadas pelo case, sem CadQuery.

Módulo só de dados: o gerar_case.py importa daqui (variante --carrier-v2) e o
conferir_carrier_case.py compara cada cota com o hardware/leverless_carrier.kicad_pcb.
Assim uma mudança na placa que não chegue ao case faz a conferência falhar
(A-P1.8). Corrija as cotas AQUI; a fonte da verdade é o .kicad_pcb.

Coordenadas locais (u, v) da placa vista de cima, em mm: origem no canto de
cima à esquerda (lado da antena e do conector da JLF), u para a direita
(0..120), v para baixo (0..88), USB-C na borda de baixo (v = 88). No .kicad_pcb
a origem da placa está em (100, 100) da folha. No case, a borda do USB-C fica
junto da parede da FRENTE: v cresce para a frente e a borda v = 0 fica virada
para DENTRO do case (para os botões).

"Corpo" é o retângulo (u0, u1, v0, v1) em planta. Cada cota diz com que camada
do footprint ela é conferida (Fab = desenho do corpo; CrtYd = área reservada).
As alturas não estão no .kicad_pcb: saem do modelo 3D do KiCad ou são
ESTIMATIVA (marcadas), e o conferidor só confere a posição em planta.
"""
from __future__ import annotations

# Origem da placa na folha do KiCad (hardware/scripts/gen_board.py: OX, OY)
ORIGEM_KICAD = (100.0, 100.0)

CARRIER_W, CARRIER_H = 120.0, 88.0
CARRIER_FUROS = ((13.0, 5.0), (107.0, 5.0), (13.0, 83.0), (107.0, 83.0))   # M3, furo de 3,2 sem cobre (H1..H4)

# Bornes de parafuso de 2 vias, passo 3,5 (KF350-3.5-2P): pino 1 = sinal,
# pino 2 = GND, um borne por botão. nome: (u dos pinos, v do pino 1, v do
# pino 2, lado da entrada do fio: -1 = borda u = 0, +1 = borda u = 120).
BORNES_ESQ = dict(zip(("UP", "DOWN", "LEFT", "RIGHT", "S1", "S2", "A1"),
                      (23.89, 32.02, 40.15, 48.27, 56.40, 64.53, 72.66)))
BORNES_DIR = dict(zip(("L3", "R3", "B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2"),
                      (9.41, 17.54, 25.67, 33.80, 41.92, 50.05, 58.18, 66.31, 74.44, 82.56)))
PASSO_BORNE = 3.5
BORNES = {**{n: (5.8, v, v + PASSO_BORNE, -1) for n, v in BORNES_ESQ.items()},
          **{n: (114.2, v, v - PASSO_BORNE, +1) for n, v in BORNES_DIR.items()}}
BORNE_CORPO_U = {-1: (1.3, 8.9), +1: (111.1, 118.7)}      # Fab
BORNE_ALTURA = 9.2                      # modelo do KiCad (confira o borne comprado)

# Conector JST NH de 5 vias da JLF (J4): pino 1 (GND) em (5,5; 8,0), pinos a
# cada 2,5 em v; 9,2 mm, 14,9 com o plugue (entrada por cima).
NH_CORPO = (3.4, 9.0, 4.9, 21.1)        # Fab
NH_PINO1, NH_PASSO = (5.5, 8.0), 2.5
NH_ALTURA, NH_ALTURA_PLUGUE = 9.2, 14.9

# Barra macho 1x4 do OLED (EXP, J2), 8,5 mm acima da placa. v de cada sinal
# (a ordem física sai daqui; o conferidor lê as redes dos pinos no .kicad_pcb).
# v2.2: GND, 3V3, SCL, SDA, a mesma ordem do módulo das fotos (A-P2.39).
EXP_U = 77.53
EXP_PINOS = {"GND": 48.02, "3V3": 45.48, "SCL": 42.94, "SDA": 40.40}   # v2.2: ordem do módulo OLED (A-P2.39)
EXP_V = tuple(EXP_PINOS[s] for s in ("3V3", "GND", "SDA", "SCL"))   # 3V3, GND, SDA, SCL
EXP_ALTURA = 8.5

# USB-C da carrier (J5, HRO TYPE-C-31-M-12): centro em u = 84; a frente passa
# 1,05 mm da borda v = 88; corpo 8,94 x 7,3 x 3,26; boca a 1,63 mm da placa.
USB_U, USB_C_ALEM_BORDA, USB_CORPO = 84.0, 1.05, (8.94, 7.3, 3.26)
ALTURA_CENTRO_USB_C = 1.63              # centro da boca acima da face de cima da carrier

# DevKit encaixada na carrier por barras fêmea: YD-ESP32-S3 (fileira externa)
# de u 46,0 a 74,0, v de 25,8 a 82,8 (antena do módulo até v = 19,8); a
# DevKitC-1 (fileira interna) vai de u 46,03 a 71,43 e passa 1 mm da borda.
# As USB-C da DevKit ficam do lado de v = 82,8 e não são usadas para o PC.
DEVKIT_U, DEVKIT_V = (46.0, 74.0), (25.8, 82.8)
DEVKIT_V_ANTENA = 19.8
BARRAS_U = (47.30, 70.16, 72.70)        # J1; J3 interna (DevKitC-1) e externa (YD)
BARRAS_V = (27.70, 81.04)               # pinos 1 e 22
# Portas USB-C da YD: centros a 8,0 e 19,94 mm de uma lateral (desenho do
# anúncio, ± 0,2), 0,87 mm além da borda.
USB_DEVKIT_U = (8.0, 19.94)
USB_DEVKIT_ALEM = 0.87
DEVKITC1_ALEM_BORDA = 1.0               # DevKitC-1: a placa passa 1 mm da borda v = 88 (notas do HW)

# ---- conectores opcionais da v2.1 (A-P1.8) ------------------------------------
# Header Brook 2x10 (J6): pino 1 em (69,60; 7,50), fileira ímpar em v = 7,50 e
# par em v = 10,04; barra macho de 8,5 mm. O plugue do chicote (IDC 2x10) sobe
# ~9 mm além da barra (hardware/README.md, não medido) e é mais largo que a
# barra: envelope de 30,5 x 9 mm (ESTIMATIVA do IDC de 20 vias), centrado.
BROOK_PINO1 = (69.60, 7.50)
BROOK_CORPO = (44.9, 71.4, 5.7, 11.9)   # CrtYd
BROOK_ALTURA = 8.5
BROOK_ALTURA_PLUGUE = 17.5              # 8,5 da barra + ~9 do plugue (ESTIMATIVA)
BROOK_PLUGUE = (30.5, 9.0)              # IDC 2x10 em planta (ESTIMATIVA)

# JST PH de 4 vias, entrada lateral (J8: A2, L3, R3, GND): pinos em v = 8,5 e
# u = 87,5 / 85,5 / 83,5 / 81,5; a boca fica virada para a borda v = 0 (para
# dentro do case). Corpo de 4,8 mm (S4B-PH-K, ESTIMATIVA); o plugue e a curva do
# fio ocupam ~10 mm além da boca (ESTIMATIVA).
PH4_PINO1 = (87.5, 8.5)
PH4_PASSO = -2.0                        # pinos 2..4 com u menor
PH4_CORPO = (79.0, 90.0, 1.7, 10.4)     # CrtYd
PH4_ALTURA = 4.8
PH4_PLUGUE_ALEM = 10.0                  # do lado de v menor (boca), com o fio

# JST PH de 2 vias da chave de trava (J7), entrada por cima: pino 1 (sinal) em
# (83,0; 15,0) e pino 2 (GND) em (85,0; 15,0) (v2.2: junto do U5). 6 mm de
# corpo e ~11 com o plugue e a curva do fio (ESTIMATIVA).
TRAVA_PINO1 = (83.0, 15.0)
TRAVA_CORPO = (80.55, 87.45, 12.8, 18.3)  # CrtYd
TRAVA_ALTURA, TRAVA_ALTURA_PLUGUE = 6.0, 11.0

# Jacks P2 de 3,5 mm para chaves de acessibilidade (J30, J31, J32 = B1, B2,
# B3; Switronic ST-005-G): eixo em u = 22,5 / 31,5 / 40,5, ±4,35 mm em u.
# JACK_PLACA_V é o corpo em v (CrtYd); a boca fica na ponta que passa da
# borda. Na v2.1 a boca ficava na borda v = 0, virada para DENTRO do case (não
# dava para plugar a chave com o case fechado); na v2.2 ela está na borda do
# USB-C (v = 88), e o case abre a parede da frente para os três
# (jacks_placa_na_frente). Se a placa voltar a pôr a boca para dentro, o
# gerador avisa e manda usar --jacks N. Altura e eixo do plugue: ESTIMATIVA (o KiCad
# não traz o modelo 3D do ST-005-G); confira no jack comprado.
JACKS_PLACA = {"J30": ("B1", 22.5), "J31": ("B2", 31.5), "J32": ("B3", 40.5)}
JACK_PLACA_MEIA_LARG = 4.35
JACK_PLACA_V = (75.15, 90.6)            # CrtYd; v2.2: boca na borda do USB-C (o bico passa 2,6 mm da borda e entra na abertura da parede)
JACK_PLACA_ALTURA = 6.0
JACK_PLACA_EIXO = 2.5                   # eixo do plugue acima da face de cima da placa (ESTIMATIVA)
JACK_PLACA_CAPA = 8.0                   # capa do plugue P2 que entra na abertura da parede (ESTIMATIVA)


def jacks_placa_na_frente() -> bool:
    """True se a boca dos jacks fica na borda do USB-C (parede da frente do case)."""
    return JACK_PLACA_V[1] > CARRIER_H - 0.5


def boca_jacks_placa_v() -> float:
    return JACK_PLACA_V[1] if jacks_placa_na_frente() else JACK_PLACA_V[0]


def corpo_brook_plugue() -> tuple[float, float, float, float]:
    """Envelope do plugue do Brook (u0, u1, v0, v1), centrado na barra."""
    uc = (BROOK_CORPO[0] + BROOK_CORPO[1]) / 2
    vc = (BROOK_CORPO[2] + BROOK_CORPO[3]) / 2
    w, h = BROOK_PLUGUE
    return uc - w / 2, uc + w / 2, vc - h / 2, vc + h / 2


def altura_max_conectores() -> float:
    """Maior altura (acima da face de cima da carrier) de tudo que fica na
    placa, com os plugues encaixados."""
    return max(BORNE_ALTURA, NH_ALTURA_PLUGUE, EXP_ALTURA, BROOK_ALTURA_PLUGUE, PH4_ALTURA,
               TRAVA_ALTURA_PLUGUE, JACK_PLACA_ALTURA)

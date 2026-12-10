"""Cada botão gera um evento no evdev, sem fantasma (bancada HIL; modo HID)."""
import time

from bancada import BIT, abrir_evdev
from uhid import EV_ABS, EV_KEY

ATAQUES = ["B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"]


def test_um_evento_por_botao(modo_hid, apertador):
    ev = abrir_evdev(modo_hid)
    try:
        ev.ler(0.5)
        codigos = {}
        for nome in ATAQUES:
            apertador.apertar(BIT[nome])
            apertado = [e for e in ev.ler(0.3) if e[0] == EV_KEY]
            apertador.soltar()
            solto = [e for e in ev.ler(0.3) if e[0] == EV_KEY]
            assert len(apertado) == 1 and apertado[0][2] == 1, f"{nome}: {apertado}"
            assert solto == [(EV_KEY, apertado[0][1], 0)], f"{nome}: ao soltar {solto}"
            assert apertado[0][1] not in codigos.values(), f"{nome}: código repetido"
            codigos[nome] = apertado[0][1]
    finally:
        ev.fechar()


def test_socd_neutro_esquerda_direita(modo_hid, apertador):
    """Perfil padrão (SOCD Neutro): esquerda + direita = hat X no centro."""
    ev = abrir_evdev(modo_hid)
    try:
        ev.ler(0.5)
        apertador.apertar(BIT["LEFT"])
        time.sleep(0.1)
        apertador.apertar(BIT["LEFT"] | BIT["RIGHT"])
        eventos = ev.ler(0.3)
        apertador.soltar()
        x = [v for t, c, v in eventos if t == EV_ABS and c == 0x10]
        assert x and x[-1] == 0, f"esperado HAT0X = 0 com esquerda + direita, veio {eventos}"
    finally:
        ev.fechar()

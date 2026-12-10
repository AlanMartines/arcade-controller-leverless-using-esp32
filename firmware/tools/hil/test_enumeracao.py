"""Enumeração por modo USB e reconexão (bancada HIL; nunca rodado em hardware pelo projeto)."""
import time

import pytest

from bancada import BIT, MODOS, dispositivo_usb, drivers
from conftest import entrar_no_modo

DRIVER = {"HID": "usbhid", "XInput": "xpad", "Switch": "usbhid", "Teclado": "usbhid"}


@pytest.mark.parametrize("modo", list(MODOS))
def test_vid_pid_e_driver(modo, hub, apertador):
    d = entrar_no_modo(hub, apertador, modo)
    assert DRIVER[modo] in drivers(d), f"{modo}: drivers {drivers(d)}"


def test_reconexao_com_botao_segurado(hub, apertador):
    """Religar com B4 segurado (não é combo): o controle sobe e o botão aparece."""
    entrar_no_modo(hub, apertador, "HID")
    apertador.apertar(BIT["B4"])
    hub.religar()
    time.sleep(2.0)
    d = dispositivo_usb(MODOS["HID"]["vid"], MODOS["HID"]["pid"])
    apertador.soltar()
    assert d, "não enumerou com um botão segurado"

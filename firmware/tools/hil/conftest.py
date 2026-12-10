"""Fixtures da bancada HIL. Sem HIL_APERTADOR no ambiente, tudo é pulado."""
import os
import time

import pytest

from bancada import MODOS, Apertador, Hub, dispositivo_usb


def pytest_collection_modifyitems(config, items):
    if not os.environ.get("HIL_APERTADOR"):
        pular = pytest.mark.skip(reason="sem bancada HIL (defina HIL_APERTADOR; veja README.md)")
        for item in items:
            item.add_marker(pular)


@pytest.fixture(scope="session")
def apertador():
    a = Apertador(os.environ["HIL_APERTADOR"])
    yield a
    a.fechar()


@pytest.fixture(scope="session")
def hub():
    local, porta = os.environ.get("HIL_HUB"), os.environ.get("HIL_HUB_PORTA")
    if not (local and porta):
        pytest.skip("sem HIL_HUB/HIL_HUB_PORTA: testes de reconexão pulados")
    return Hub(local, porta)


def entrar_no_modo(hub, apertador, modo):
    """Religa o controle segurando o combo de boot do modo por 2 s (> 1,5 s exigidos)."""
    from bancada import BIT
    apertador.apertar(BIT[MODOS[modo]["combo"]])
    hub.religar()
    time.sleep(2.0)
    apertador.soltar()
    d = dispositivo_usb(MODOS[modo]["vid"], MODOS[modo]["pid"])
    assert d, f"o controle não enumerou como {modo}"
    return d


@pytest.fixture
def modo_hid(hub, apertador):
    return entrar_no_modo(hub, apertador, "HID")

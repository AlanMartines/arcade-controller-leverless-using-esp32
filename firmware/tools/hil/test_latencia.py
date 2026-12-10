"""Latência comando -> evento evdev, n >= 1000 (bancada HIL; modo HID).

Inclui a serial do Pico e o agendamento do Linux: serve para comparar versões
do firmware na mesma bancada, não como latência absoluta (essa é a do
docs/latencia.md, medida pelo firmware e pelo pino IO47).
"""
import json
import os
import pathlib
import select
import struct
import time

from bancada import BIT, abrir_evdev
from uhid import EV_KEY

_EVENTO = struct.Struct("llHHi")


def proxima_tecla(ev, prazo=0.5):
    """Hora (monotonic) do próximo EV_KEY, sem esperar o lote terminar."""
    fim = time.monotonic() + prazo
    while (resto := fim - time.monotonic()) > 0:
        if not select.select([ev.fd], [], [], resto)[0]:
            break
        dados = os.read(ev.fd, _EVENTO.size * 64)
        for i in range(0, len(dados) - _EVENTO.size + 1, _EVENTO.size):
            if _EVENTO.unpack_from(dados, i)[2] == EV_KEY:
                return time.monotonic()
    return None


BASE = pathlib.Path(os.environ.get("HIL_LATENCIA_BASE", pathlib.Path(__file__).with_name("latencia_base.json")))


def test_latencia_p99(modo_hid, apertador):
    n = int(os.environ.get("HIL_LATENCIA_N", "1000"))
    ev = abrir_evdev(modo_hid)
    amostras = []
    try:
        ev.ler(0.5)
        for i in range(n):
            mascara = BIT["B1"] if i % 2 == 0 else 0
            t0 = time.monotonic()
            apertador.apertar(mascara)
            t1 = proxima_tecla(ev)
            assert t1, f"amostra {i}: sem evento em 500 ms"
            amostras.append((t1 - t0) * 1000)
            ev.ler(0.01)  # descarta o resto do lote (SYN etc.)
    finally:
        apertador.soltar()
        ev.fechar()
    amostras.sort()
    p50 = amostras[len(amostras) // 2]
    p99 = amostras[int(len(amostras) * 0.99) - 1]
    print(f"latência (ms): n={n} p50={p50:.2f} p99={p99:.2f} máx={amostras[-1]:.2f}")
    if BASE.is_file():
        base = json.loads(BASE.read_text())["p99_ms"]
        assert p99 <= base * 1.2, f"p99 {p99:.2f} ms piorou mais de 20 % sobre a base {base:.2f} ms"

"""Peças da bancada HIL: apertador (RP2040 pela serial), hub (uhubctl) e o
controle visto pelo Linux (sysfs + evdev). Só a biblioteca padrão.

Nada disto foi rodado em hardware pelo projeto; veja README.md.
"""
import glob
import os
import subprocess
import sys
import termios
import time

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "hid_kernel"))
from uhid import Evdev  # noqa: E402  (mesmo leitor de evdev do teste do kernel)

# Bits de firmware/lib/core/src/buttons.h
BOTOES = ["UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2",
          "S1", "S2", "L3", "R3", "A1"]
BIT = {nome: 1 << i for i, nome in enumerate(BOTOES)}

# VID/PID por modo (src/usb_saida.cpp). Confira depois de trocar o PID (R2-P1.2).
MODOS = {
    "HID": {"combo": "B3", "vid": 0x303A, "pid": 0x1001},
    "XInput": {"combo": "B2", "vid": 0x045E, "pid": 0x028E},
    "Switch": {"combo": "B1", "vid": 0x0F0D, "pid": 0x0092},
    "Teclado": {"combo": "R2", "vid": 0x303A, "pid": 0x1001},
}


class Apertador:
    """RP2040 com apertador/main.py: "M <hex>" aperta a máscara."""

    def __init__(self, porta):
        self.fd = os.open(porta, os.O_RDWR | os.O_NOCTTY)
        attrs = termios.tcgetattr(self.fd)
        attrs[0] = 0                                   # iflag
        attrs[1] = 0                                   # oflag
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0                                   # lflag: modo cru
        attrs[4] = attrs[5] = termios.B115200
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 10                   # 1 s
        termios.tcsetattr(self.fd, termios.TCSANOW, attrs)
        termios.tcflush(self.fd, termios.TCIOFLUSH)
        resp = self.comando("V")
        if "apertador" not in resp:
            raise RuntimeError(f"{porta} não respondeu como apertador: {resp!r}")

    def comando(self, linha):
        os.write(self.fd, (linha + "\n").encode())
        buf = b""
        fim = time.monotonic() + 2
        while time.monotonic() < fim:
            parte = os.read(self.fd, 64)
            buf += parte
            if b"\n" in buf:
                linhas = [x.strip() for x in buf.decode(errors="replace").splitlines() if x.strip()]
                # o REPL do MicroPython ecoa a linha enviada; a resposta é a última
                if linhas and linhas[-1].startswith(("ok", "erro")):
                    return linhas[-1]
        raise TimeoutError(f"apertador sem resposta para {linha!r}")

    def apertar(self, mascara):
        resp = self.comando(f"M {mascara:x}")
        if not resp.startswith("ok"):
            raise RuntimeError(resp)

    def soltar(self):
        self.apertar(0)

    def fechar(self):
        try:
            self.soltar()
        finally:
            os.close(self.fd)


class Hub:
    """Uma porta de hub controlada pelo uhubctl."""

    def __init__(self, local, porta):
        self.local, self.porta = local, porta

    def _uhubctl(self, acao):
        subprocess.run(["uhubctl", "-l", self.local, "-p", str(self.porta), "-a", acao],
                       check=True, stdout=subprocess.DEVNULL)

    def religar(self, desligado=1.0):
        self._uhubctl("off")
        time.sleep(desligado)
        self._uhubctl("on")


def dispositivo_usb(vid, pid, prazo=10.0):
    """Caminho em /sys/bus/usb/devices do primeiro dispositivo com VID/PID."""
    fim = time.monotonic() + prazo
    while time.monotonic() < fim:
        for d in glob.glob("/sys/bus/usb/devices/*"):
            try:
                with open(f"{d}/idVendor") as f:
                    v = int(f.read(), 16)
                with open(f"{d}/idProduct") as f:
                    p = int(f.read(), 16)
            except (OSError, ValueError):
                continue
            if (v, p) == (vid, pid):
                return d
        time.sleep(0.1)
    return None


def drivers(dispositivo):
    """Nomes dos drivers ligados às interfaces do dispositivo (usbhid, xpad...)."""
    out = set()
    for link in glob.glob(f"{dispositivo}/*:*/driver"):
        out.add(os.path.basename(os.readlink(link)))
    return out


def nos_evdev(dispositivo, prazo=5.0):
    fim = time.monotonic() + prazo
    while time.monotonic() < fim:
        nos = sorted(f"/dev/input/{os.path.basename(p)}"
                     for p in glob.glob(f"{dispositivo}/**/input/input*/event*", recursive=True))
        if nos:
            return nos
        time.sleep(0.1)
    return []


def abrir_evdev(dispositivo):
    nos = nos_evdev(dispositivo)
    if not nos:
        raise RuntimeError(f"{dispositivo}: nenhum /dev/input/eventN")
    return Evdev(nos[0])

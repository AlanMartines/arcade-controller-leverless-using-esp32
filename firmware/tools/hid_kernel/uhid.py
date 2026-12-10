"""Dispositivo HID virtual pelo /dev/uhid e leitura do evdev, só com a biblioteca padrão.

Usado pelos testes de conformidade (test_hid_kernel.py): o kernel recebe o
descritor do firmware como se fosse um controle USB de verdade, escolhe o
driver (hid-generic, na maioria dos casos), cria o /dev/input/eventN e
transforma cada relatório injetado em eventos BTN_*/ABS_*/KEY_*.

Estruturas: include/uapi/linux/uhid.h e include/uapi/linux/input.h.
"""
import fcntl
import glob
import os
import select
import struct
import time

# --- uhid ---------------------------------------------------------------
UHID_DESTROY = 1
UHID_CREATE2 = 11
UHID_INPUT2 = 12
UHID_DATA_MAX = 4096
BUS_USB = 0x03
# struct uhid_create2_req: name[128] phys[64] uniq[64] rd_size u16 bus u16
# vendor u32 product u32 version u32 country u32 rd_data[4096]
_CREATE2 = struct.Struct(f"<I128s64s64sHHIIII{UHID_DATA_MAX}s")
# struct uhid_event é "packed": type u32 + a maior união (create2_req)
EVENTO_TAMANHO = _CREATE2.size
_INPUT2 = struct.Struct(f"<IH{UHID_DATA_MAX}s")
_DESTROY = struct.Struct("<I")

# --- evdev --------------------------------------------------------------
EV_SYN, EV_KEY, EV_ABS, EV_MSC = 0x00, 0x01, 0x03, 0x04
EV_MAX, KEY_MAX, ABS_MAX = 0x1F, 0x2FF, 0x3F
_EVENTO = struct.Struct("llHHi")  # struct input_event (timeval, type, code, value)
_ABSINFO = struct.Struct("6i")    # value, minimum, maximum, fuzz, flat, resolution

ABS = {"X": 0x00, "Y": 0x01, "Z": 0x02, "RX": 0x03, "RY": 0x04, "RZ": 0x05,
       "HAT0X": 0x10, "HAT0Y": 0x11}


def _ioc(direcao, tipo, numero, tamanho):
    return (direcao << 30) | (tamanho << 16) | (ord(tipo) << 8) | numero


def _eviocgbit(ev, tamanho):
    return _ioc(2, "E", 0x20 + ev, tamanho)


def _eviocgabs(eixo):
    return _ioc(2, "E", 0x40 + eixo, _ABSINFO.size)


EVIOCGRAB = _ioc(1, "E", 0x90, 4)


def uhid_disponivel():
    """Motivo para pular ("" = dá para usar)."""
    if not os.path.exists("/dev/uhid"):
        return "/dev/uhid não existe (modprobe uhid; no runner: linux-modules-extra)"
    if not os.access("/dev/uhid", os.R_OK | os.W_OK):
        return "sem permissão de leitura e escrita em /dev/uhid (rode como root)"
    return ""


class Evdev:
    """Um /dev/input/eventN aberto: capacidades e eventos."""

    def __init__(self, caminho):
        self.caminho = caminho
        self.fd = os.open(caminho, os.O_RDONLY | os.O_NONBLOCK)
        # Exclusivo: as teclas do modo Teclado não chegam ao console nem a outros
        # leitores da máquina que roda o teste.
        fcntl.ioctl(self.fd, EVIOCGRAB, 1)

    def fechar(self):
        os.close(self.fd)

    def _bits(self, ev, maximo):
        buf = bytearray(maximo // 8 + 1)
        fcntl.ioctl(self.fd, _eviocgbit(ev, len(buf)), buf)
        return {i for i in range(maximo + 1) if buf[i // 8] >> (i % 8) & 1}

    def tipos(self):
        return self._bits(0, EV_MAX)

    def teclas(self):
        return self._bits(EV_KEY, KEY_MAX)

    def eixos(self):
        return self._bits(EV_ABS, ABS_MAX)

    def faixa(self, eixo):
        buf = bytearray(_ABSINFO.size)
        fcntl.ioctl(self.fd, _eviocgabs(eixo), buf)
        _, minimo, maximo, *_ = _ABSINFO.unpack(buf)
        return minimo, maximo

    def ler(self, espera=0.3):
        """Eventos (tipo, código, valor) até `espera` s sem nada novo; sem EV_SYN e EV_MSC."""
        eventos = []
        limite = time.monotonic() + espera
        while True:
            resto = limite - time.monotonic()
            if resto <= 0:
                break
            prontos, _, _ = select.select([self.fd], [], [], resto)
            if not prontos:
                break
            try:
                dados = os.read(self.fd, _EVENTO.size * 64)
            except BlockingIOError:
                continue
            for i in range(0, len(dados) - _EVENTO.size + 1, _EVENTO.size):
                _, _, tipo, codigo, valor = _EVENTO.unpack_from(dados, i)
                if tipo not in (EV_SYN, EV_MSC):
                    eventos.append((tipo, codigo, valor))
            limite = time.monotonic() + 0.05  # chegou algo: espera só o resto do lote
        return eventos


class DispositivoUhid:
    """Cria o dispositivo no kernel; `with` garante o UHID_DESTROY."""

    def __init__(self, nome, descritor, vid, pid, versao=0x0100):
        if len(descritor) > UHID_DATA_MAX:
            raise ValueError("descritor maior que 4096 bytes")
        self.nome = nome
        self.fd = os.open("/dev/uhid", os.O_RDWR | os.O_CLOEXEC)
        req = _CREATE2.pack(UHID_CREATE2, nome.encode()[:127], b"leverless/uhid", b"",
                            len(descritor), BUS_USB, vid, pid, versao, 0, bytes(descritor))
        os.write(self.fd, req.ljust(EVENTO_TAMANHO, b"\0"))
        self.nos = self._esperar_nos()

    def _esperar_nos(self, prazo=5.0):
        """Caminhos /dev/input/eventN cujo nome começa com o nome do dispositivo."""
        fim = time.monotonic() + prazo
        while time.monotonic() < fim:
            achados = []
            for nome_arq in glob.glob("/sys/class/input/event*/device/name"):
                try:
                    with open(nome_arq, encoding="utf-8", errors="replace") as f:
                        nome = f.read().strip()
                except OSError:
                    continue
                if nome.startswith(self.nome):
                    evento = nome_arq.split("/")[4]
                    caminho = f"/dev/input/{evento}"
                    if os.path.exists(caminho):
                        achados.append(caminho)
            if achados:
                time.sleep(0.2)  # o kernel pode criar mais de um nó (uma coleção por nó)
                return sorted(set(achados))
            time.sleep(0.05)
        return []

    def enviar(self, relatorio):
        req = _INPUT2.pack(UHID_INPUT2, len(relatorio), bytes(relatorio))
        os.write(self.fd, req.ljust(EVENTO_TAMANHO, b"\0"))

    def fechar(self):
        try:
            os.write(self.fd, _DESTROY.pack(UHID_DESTROY).ljust(EVENTO_TAMANHO, b"\0"))
        finally:
            os.close(self.fd)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.fechar()

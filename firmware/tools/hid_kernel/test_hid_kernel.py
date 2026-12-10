"""Conformidade HID no kernel Linux (uhid + evdev), R2-P1.10.

    sudo python3 -m pytest -v firmware/tools/hid_kernel

O CI confere os bytes dos descritores (conferir_descritores.py); este teste
confere o que o kernel faz com eles. Para cada modo com descritor HID próprio
(HID/DInput, HID/Android, Switch e Teclado):

1. cria um dispositivo virtual em /dev/uhid com o descritor de
   firmware/include/descritores.h e o VID/PID do firmware;
2. confere as capacidades do /dev/input/eventN (eixos e faixas, hat -1..1,
   número de botões);
3. injeta os relatórios que o próprio lib/core monta para cada botão
   (gerar_relatorios.cpp, compilado na hora) e confere que cada botão gera
   exatamente um evento de tecla/botão, sem fantasmas, que dois botões nunca
   caem no mesmo código e que o hat e as diagonais saem certos.

O XInput não passa pelo hid (driver xpad, interface de fabricante): fica para
a bancada HIL (firmware/tools/hil). Sem /dev/uhid ou sem permissão, os testes
são pulados, não reprovados. Com HID_KERNEL_OBRIGATORIO=1 (o CI usa), a falta
de uhid ou de compilador REPROVA cada teste (A-P2.25): um pytest com tudo
pulado sai com 0, e o check ficaria verde sem testar nada.
"""
import json
import os
import pathlib
import re
import shutil
import subprocess

import pytest

from uhid import ABS, EV_ABS, EV_KEY, DispositivoUhid, Evdev, uhid_disponivel

FW = pathlib.Path(__file__).resolve().parents[2]
CORE = FW / "lib" / "core" / "src"
DESCRITORES = FW / "include" / "descritores.h"
USB_SAIDA_H = FW / "src" / "usb_saida.h"

OBRIGATORIO = os.environ.get("HID_KERNEL_OBRIGATORIO") == "1"
_SEM_UHID = uhid_disponivel()


def pular_ou_falhar(motivo):
    """Pula (uso local) ou reprova (HID_KERNEL_OBRIGATORIO=1, no CI)."""
    if OBRIGATORIO:
        pytest.fail(f"HID_KERNEL_OBRIGATORIO=1 e {motivo}", pytrace=False)
    pytest.skip(motivo)


@pytest.fixture(autouse=True)
def _uhid():
    if _SEM_UHID:
        pular_ou_falhar(_SEM_UHID)

# Códigos do Linux (include/uapi/linux/input-event-codes.h).
BTN = {"SOUTH": 0x130, "EAST": 0x131, "C": 0x132, "NORTH": 0x133, "WEST": 0x134, "Z": 0x135,
       "TL": 0x136, "TR": 0x137, "TL2": 0x138, "TR2": 0x139, "SELECT": 0x13A, "START": 0x13B,
       "MODE": 0x13C, "THUMBL": 0x13D, "THUMBR": 0x13E}
# Layout "Android" do report.h: a promessa é exatamente esta tabela.
ANDROID = {"B1": "SOUTH", "B2": "EAST", "B3": "NORTH", "B4": "WEST", "L1": "TL", "R1": "TR",
           "L2": "TL2", "R2": "TR2", "S1": "SELECT", "S2": "START", "A1": "MODE",
           "L3": "THUMBL", "R3": "THUMBR"}
# Uso HID do teclado -> KEY_* do Linux (hid_keyboard[] de drivers/hid/hid-input.c).
_LETRAS = [30, 48, 46, 32, 18, 33, 34, 35, 23, 36, 37, 38, 50, 49, 24, 25, 16, 19, 31, 20, 22, 47,
           17, 45, 21, 44]
TECLAS = {0x04 + i: k for i, k in enumerate(_LETRAS)}
TECLAS.update({0x1E + i: 2 + i for i in range(10)})
TECLAS.update({0x28: 28, 0x29: 1, 0x2A: 14, 0x2B: 15, 0x2C: 57, 0x4F: 106, 0x50: 105, 0x51: 108,
               0x52: 103, 0x2D: 12, 0x2E: 13, 0xE0: 29, 0xE1: 42, 0xE2: 56, 0xE3: 125, 0xE4: 97, 0xE5: 54, 0xE6: 100,
               0xE7: 126})
# Direções do hat (HAT0X, HAT0Y): cima = Y negativo.
HAT = {"NEUTRO": (0, 0), "UP": (0, -1), "DOWN": (0, 1), "LEFT": (-1, 0), "RIGHT": (1, 0),
       "UP+RIGHT": (1, -1), "DOWN+RIGHT": (1, 1), "DOWN+LEFT": (-1, 1), "UP+LEFT": (-1, -1)}
DIRECOES = {"UP", "DOWN", "LEFT", "RIGHT", "UP+RIGHT", "DOWN+RIGHT", "DOWN+LEFT", "UP+LEFT"}


def ler_descritores():
    texto = re.sub(r"//[^\n]*", "", DESCRITORES.read_text(encoding="utf-8"))
    out = {}
    for m in re.finditer(r"inline\s+constexpr\s+uint8_t\s+(k\w+)\[\]\s*=\s*\{([^}]*)\};", texto):
        out[m.group(1)] = bytes(int(x, 16) for x in m.group(2).replace("\n", "").split(",") if x.strip())
    return out


def vid_pid_hid():
    try:
        texto = USB_SAIDA_H.read_text(encoding="utf-8")
        vid = int(re.search(r"kVidHid\s*=\s*(0x[0-9A-Fa-f]+)", texto).group(1), 16)
        pid = int(re.search(r"kPidHid\s*=\s*(0x[0-9A-Fa-f]+)", texto).group(1), 16)
        return vid, pid
    except (OSError, AttributeError):
        return 0x303A, 0x1001


@pytest.fixture(scope="session")
def relatorios(tmp_path_factory):
    cxx = os.environ.get("CXX") or shutil.which("g++") or shutil.which("clang++")
    if not cxx:
        pular_ou_falhar("sem compilador C++ (g++ ou clang++)")
    saida = tmp_path_factory.mktemp("hid") / "gerar_relatorios"
    fontes = sorted(str(p) for p in CORE.glob("*.cpp"))
    subprocess.run([cxx, "-std=gnu++17", "-O1", f"-I{CORE}",
                    str(pathlib.Path(__file__).with_name("gerar_relatorios.cpp")), *fontes,
                    "-o", str(saida)], check=True)
    dados = json.loads(subprocess.run([str(saida)], check=True, capture_output=True, text=True).stdout)
    return {modo: {i["nome"]: bytes.fromhex(i["bytes"]) for i in itens} for modo, itens in dados.items()}


@pytest.fixture(scope="session")
def descritores():
    return ler_descritores()


def abrir(nome, descritor, vid, pid):
    disp = DispositivoUhid(nome, descritor, vid, pid)
    if not disp.nos:
        disp.fechar()
        pytest.fail(f"o kernel não criou nenhum /dev/input/eventN para '{nome}' (driver recusou o descritor?)")
    return disp


def apertar_e_soltar(disp, ev, prefixo, neutro, rel):
    """Eventos ao apertar (rel) e ao voltar ao neutro."""
    disp.enviar(prefixo + rel)
    apertado = ev.ler()
    disp.enviar(prefixo + neutro)
    solto = ev.ler()
    return apertado, solto


def conferir_botoes(disp, ev, prefixo, rels, nomes, esperado=None):
    """Cada botão: uma tecla em 1 e de volta em 0, nada mais; códigos distintos."""
    neutro = rels["NEUTRO"]
    disp.enviar(prefixo + neutro)
    ev.ler()
    codigos = {}
    for nome in nomes:
        apertado, solto = apertar_e_soltar(disp, ev, prefixo, neutro, rels[nome])
        teclas = [(c, v) for t, c, v in apertado if t == EV_KEY]
        outros = [e for e in apertado if e[0] != EV_KEY]
        assert len(teclas) == 1 and teclas[0][1] == 1, f"{nome}: esperado 1 tecla apertada, veio {apertado}"
        assert not outros, f"{nome}: eventos a mais (fantasma): {outros}"
        codigo = teclas[0][0]
        assert [(EV_KEY, codigo, 0)] == solto, f"{nome}: ao soltar veio {solto}"
        assert codigo not in codigos.values(), f"{nome} e {[n for n, c in codigos.items() if c == codigo]} " \
                                               f"caem no mesmo código 0x{codigo:x}"
        codigos[nome] = codigo
        if esperado and nome in esperado:
            assert codigo == esperado[nome], f"{nome}: código 0x{codigo:x}, esperado 0x{esperado[nome]:x}"
    return codigos


def conferir_hat(disp, ev, prefixo, rels):
    neutro = rels["NEUTRO"]
    disp.enviar(prefixo + neutro)
    ev.ler()
    for nome in sorted(DIRECOES):
        disp.enviar(prefixo + rels[nome])
        eventos = ev.ler()
        assert all(t == EV_ABS for t, _, _ in eventos), f"{nome}: direção gerou tecla: {eventos}"
        estado = {ABS["HAT0X"]: 0, ABS["HAT0Y"]: 0}
        for _, c, v in eventos:
            estado[c] = v
        assert set(estado) == {ABS["HAT0X"], ABS["HAT0Y"]}, f"{nome}: eixos inesperados {eventos}"
        assert (estado[ABS["HAT0X"]], estado[ABS["HAT0Y"]]) == HAT[nome], f"{nome}: hat {estado}"
        disp.enviar(prefixo + neutro)
        volta = {c: v for t, c, v in ev.ler()}
        assert all(v == 0 for v in volta.values()), f"{nome}: o hat não voltou ao centro: {volta}"


BOTOES_FISICOS = ["B1", "B2", "B3", "B4", "L1", "R1", "L2", "R2", "S1", "S2", "L3", "R3", "A1"]


@pytest.mark.parametrize("layout", ["hid_dinput", "hid_android"])
def test_modo_hid(layout, relatorios, descritores):
    vid, pid = vid_pid_hid()
    with abrir(f"Leverless teste {layout}", descritores["kHidReportDesc"], vid, pid) as disp:
        ev = Evdev(disp.nos[0])
        try:
            eixos = ev.eixos()
            for nome in ("X", "Y", "Z", "RZ", "RX", "RY"):
                assert ABS[nome] in eixos, f"falta ABS_{nome}"
                assert ev.faixa(ABS[nome]) == (-127, 127), f"ABS_{nome}: faixa {ev.faixa(ABS[nome])}"
            for nome in ("HAT0X", "HAT0Y"):
                assert ABS[nome] in eixos, f"falta ABS_{nome}"
                assert ev.faixa(ABS[nome]) == (-1, 1), f"ABS_{nome}: faixa {ev.faixa(ABS[nome])}"
            assert len(ev.teclas()) == 32, f"esperado 32 botões, o kernel viu {len(ev.teclas())}"
            rels = relatorios[layout]
            prefixo = b"\x01"  # Report ID 1
            esperado = {k: BTN[v] for k, v in ANDROID.items()} if layout == "hid_android" else None
            conferir_botoes(disp, ev, prefixo, rels, BOTOES_FISICOS, esperado)
            conferir_hat(disp, ev, prefixo, rels)
        finally:
            ev.fechar()


def test_modo_switch(relatorios, descritores):
    with abrir("Leverless teste switch", descritores["kSwitchReportDesc"], 0x0F0D, 0x0092) as disp:
        ev = Evdev(disp.nos[0])
        try:
            eixos = ev.eixos()
            for nome in ("HAT0X", "HAT0Y"):
                assert ABS[nome] in eixos, f"falta ABS_{nome}"
                assert ev.faixa(ABS[nome]) == (-1, 1), f"ABS_{nome}: faixa {ev.faixa(ABS[nome])}"
            for nome in ("X", "Y"):
                assert ABS[nome] in eixos, f"falta ABS_{nome}"
            assert len(ev.teclas()) >= 14, f"o kernel viu só {len(ev.teclas())} botões"
            rels = relatorios["switch"]
            conferir_botoes(disp, ev, b"", rels, BOTOES_FISICOS + ["CAPTURE"])
            conferir_hat(disp, ev, b"", rels)
        finally:
            ev.fechar()


def test_modo_teclado(relatorios, descritores):
    vid, pid = vid_pid_hid()
    with abrir("Leverless teste teclado", descritores["kKeyboardReportDesc"], vid, pid) as disp:
        ev = Evdev(disp.nos[0])
        try:
            rels = relatorios["teclado"]
            todos = ["UP", "DOWN", "LEFT", "RIGHT"] + BOTOES_FISICOS
            # Tecla esperada: o uso HID que o próprio relatório carrega (modificador ou 1ª tecla).
            esperado = {}
            for nome in todos:
                r = rels[nome]
                mods = [0xE0 + i for i in range(8) if r[0] >> i & 1]
                usos = mods + [u for u in r[2:] if u]
                assert len(usos) == 1, f"{nome}: o relatório carrega {len(usos)} teclas: {r.hex()}"
                if usos[0] in TECLAS:
                    esperado[nome] = TECLAS[usos[0]]
            teclas = ev.teclas()
            for nome, codigo in esperado.items():
                assert codigo in teclas, f"{nome}: o kernel não anuncia a tecla {codigo}"
            conferir_botoes(disp, ev, b"", rels, todos, esperado)
        finally:
            ev.fechar()

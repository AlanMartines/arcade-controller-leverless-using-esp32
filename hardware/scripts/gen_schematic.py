#!/usr/bin/env python3
"""Gera o projeto KiCad 9 e o esquemático da placa de expansão (carrier) v2 do Leverless ESP32-S3.

Fonte do mapa botão -> GPIO -> pino da DevKit: ../../docs/pinout.md (lido aqui, só leitura).
O mapa é conferido contra as tabelas oficiais da ESP32-S3-DevKitC-1 v1.1 (OFFICIAL_J1/OFFICIAL_J3).
A YD-ESP32-S3 (VCC-GND Studio) usa a mesma ordem de pinos, com as fileiras a 25,4 mm
(footprint convertido do arquivo Altium do fabricante: github.com/shkuznetsov/YD-ESP32-S3).

Escreve (em hardware/):
  leverless_carrier.kicad_pro, leverless_carrier.kicad_sch, sym-lib-table, fp-lib-table
"""
import json
import os
import re
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
REPO = os.path.dirname(HW)
PROJ = "leverless_carrier"
TITLE = "Leverless ESP32-S3 Carrier v2.1"
REV = "2.1"
DATE = "2026-12-09"
SYMDIR = "/usr/share/kicad/symbols"
NS = uuid.UUID("6c1f6a52-5b0e-4f0e-9d7c-1e2a3b4c5d6e")

# Guia da ESP32-S3-DevKitC-1 v1.1, tabelas "Header Block" (nº -> nome)
OFFICIAL_J1 = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46",
               "9", "10", "11", "12", "13", "14", "5V", "G"]
OFFICIAL_J3 = ["G", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35", "0",
               "45", "48", "47", "21", "20", "19", "G", "G"]

BUTTON_ORDER = ["UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2",
                "S1", "S2", "A1", "L3", "R3"]

# Canais por lado da placa (de cima para baixo) e arranjo SRV05-4 de cada grupo
LEFT_SIDE = ["UP", "DOWN", "LEFT", "RIGHT", "S1", "S2", "A1"]
RIGHT_SIDE = ["L3", "R3", "B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2"]
ESD_GROUPS = [("U1", ["UP", "DOWN", "LEFT", "RIGHT"]), ("U2", ["S1", "S2", "A1"]),
              ("U3", ["B1", "B2", "B3", "B4"]), ("U4", ["R1", "R2", "L1", "L2"]), ("U5", ["L3", "R3"])]
SRV_IO_PINS = ["1", "3", "4", "6"]   # IO1..IO4 do SRV05-4 (5 = VP/VCC, 2 = VN/GND)

# Alavanca Sanwa JLF, conector JST NH de 5 vias (pino 1 = GND, depois Baixo, Cima, Direita,
# Esquerda: ordem do Arcade Otaku Wiki "SANWA JLF Pinout"; confira com multímetro, há fontes
# que divergem; o firmware tem orientação/remapeamento por perfil).
JLF_PINS = {"1": "GND", "2": "DOWN", "3": "UP", "4": "RIGHT", "5": "LEFT"}

R_SERIES = "330"
R_PULLUP = "10k"
C_FILTER = "1nF"

FP_R = "Resistor_SMD:R_0603_1608Metric"
FP_C = "Capacitor_SMD:C_0603_1608Metric"
FP_SOT6 = "Package_TO_SOT_SMD:SOT-23-6"
FP_TB = "TerminalBlock_Phoenix:TerminalBlock_Phoenix_PT-1,5-2-3.5-H_1x02_P3.50mm_Horizontal"
FP_NH = f"{PROJ}:JST_NH_B5P-SHF-1AA_1x05_P2.50mm_Vertical"
FP_USBC = f"{PROJ}:USB_C_Receptacle_HRO_TYPE-C-31-M-12_Borda"
FP_R0805 = "Resistor_SMD:R_0805_2012Metric"
FP_C0805 = "Capacitor_SMD:C_0805_2012Metric"
FP_BROOK = "Connector_PinHeader_2.54mm:PinHeader_2x10_P2.54mm_Vertical"
FP_PH4 = "Connector_JST:JST_PH_S4B-PH-K_1x04_P2.00mm_Horizontal"
FP_PH2 = "Connector_JST:JST_PH_B2B-PH-K_1x02_P2.00mm_Vertical"
FP_JACK = "Connector_Audio:Jack_3.5mm_Switronic_ST-005-G_horizontal"

# Header "Brook" de 20 vias (2x10, 2,54 mm), na numeração do footprint da placa oficial GP2040-CE
# "RP2040 Basic Breakout Board" v5.3E (OpenStickCommunity/Hardware, arquivo EasyEDA "PCB - RP2040
# Baisc Breakout Board v5.3E.json", conector H1 = PZ254V-12-20P, LCSC C492427). Lá os pinos 1 e 2 são
# VCC (+5V): aqui ficam SEM ligação (o padrão Brook manda não usar o VCC). Nomes Brook: 1P = B3,
# 2P = B4, 3P = R1, 4P = L1, 1K = B1, 2K = B2, 3K = R2, 4K = L2.
BROOK_PINS = {"1": None, "2": None, "3": "GND", "4": "GND", "5": "L2", "6": "R2", "7": "B2", "8": "B1",
              "9": "GND", "10": "L1", "11": "R1", "12": "B4", "13": "B3", "14": "S2", "15": "A1", "16": "S1",
              "17": "LEFT", "18": "RIGHT", "19": "DOWN", "20": "UP"}
# JST PH de 4 vias do chicote Brook (mesma placa: CN12 = S4B-PH-K-S, LCSC C157926): 1 = A2, 2 = L3,
# 3 = R3, 4 = GND. Não há A2 neste controle: o pino 1 fica sem ligação.
PH4_PINS = {"1": None, "2": "L3", "3": "R3", "4": "GND"}
# Jacks de 3,5 mm para chaves assistivas (contato seco: ponta = sinal, corpo = GND), opcionais
JACKS = [("J30", "B1"), ("J31", "B2"), ("J32", "B3")]   # J10..J26 são os bornes


def uid(name):
    return str(uuid.uuid5(NS, name))


def parse_pinout():
    """Lista de dicts {name, gpio, hdr, pin} a partir de docs/pinout.md (só leitura)."""
    rows = {}
    with open(os.path.join(REPO, "docs", "pinout.md"), encoding="utf-8") as f:
        for line in f:
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) != 5:
                continue
            m = re.fullmatch(r"(J[13])-(\d+)", cells[4])
            if not m or not cells[3].isdigit():
                continue
            rows[cells[0]] = dict(name=cells[0], gpio=int(cells[3]), hdr=m.group(1), pin=int(m.group(2)))
    missing = [b for b in BUTTON_ORDER if b not in rows]
    assert not missing, f"botões faltando em pinout.md: {missing}"
    out = {}
    for b in BUTTON_ORDER:
        r = rows[b]
        table = OFFICIAL_J1 if r["hdr"] == "J1" else OFFICIAL_J3
        official = table[r["pin"] - 1]
        assert official == str(r["gpio"]), (
            f"pinout.md diz {b}=GPIO{r['gpio']} em {r['hdr']}-{r['pin']}, a Espressif diz {official}")
        out[b] = r
    return out


def connectivity():
    """Retorna (parts, nets) com nets[(ref, pino)] = nome da rede."""
    buttons = parse_pinout()
    nets = {}
    parts = []

    def part(ref, sym, value, fp, **kw):
        d = dict(ref=ref, sym=sym, value=value, fp=fp, dnp=False)
        d.update(kw)
        parts.append(d)
        return d

    def dk(hdr, n, net):
        """Pino n da DevKit: J1 é 1x22; J3 é 2x22 (ímpar = fileira a 25,4 mm, par = a 22,86 mm)."""
        if hdr == "J1":
            nets[("J1", str(n))] = net
        else:
            nets[("J3", str(2 * n - 1))] = net
            nets[("J3", str(2 * n))] = net

    # ---- DevKit: alimentação, I2C e USB nativa
    for i, n in enumerate(OFFICIAL_J1, 1):
        if n == "3V3":
            dk("J1", i, "+3V3")
        elif n == "G":
            dk("J1", i, "GND")
        elif n == "5V":
            dk("J1", i, "+5V")
    for i, n in enumerate(OFFICIAL_J3, 1):
        if n == "G":
            dk("J3", i, "GND")
    assert OFFICIAL_J3[6] == "41" and OFFICIAL_J3[5] == "42"
    assert OFFICIAL_J3[18] == "20" and OFFICIAL_J3[19] == "19"
    dk("J3", 7, "I2C_SDA")   # GPIO41
    dk("J3", 6, "I2C_SCL")   # GPIO42
    dk("J3", 19, "USB_DP")   # GPIO20 = USB D+
    dk("J3", 20, "USB_DN")   # GPIO19 = USB D-
    part("J1", "Connector_Generic:Conn_01x22", "DevKit_J1_Socket",
         "Connector_PinSocket_2.54mm:PinSocket_1x22_P2.54mm_Vertical")
    part("J3", "Connector_Generic:Conn_02x22_Odd_Even", "DevKit_J3_Socket_2x22",
         "Connector_PinSocket_2.54mm:PinSocket_2x22_P2.54mm_Vertical")

    # ---- EXP (OLED I2C)
    for k, n in enumerate(["+3V3", "GND", "I2C_SDA", "I2C_SCL"], 1):
        nets[("J2", str(k))] = n
    part("J2", "Connector_Generic:Conn_01x04", "EXP_I2C",
         "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical")

    # ---- canais de botão: borne -> ESD -> R série -> GPIO (+ pull-up e 1 nF opcionais)
    for k, name in enumerate(BUTTON_ORDER):
        b = buttons[name]
        ext, sig = f"BTN_{name}_EXT", f"BTN_{name}"
        dk(b["hdr"], b["pin"], sig)
        tb = f"J{10 + k}"
        nets[(tb, "1")] = ext
        nets[(tb, "2")] = "GND"
        part(tb, "Connector_Generic:Conn_01x02", "Borne_2P_3.5mm", FP_TB,
             button=name, gpio=b["gpio"])
        rs, rp, cf = f"R{1 + k}", f"R{21 + k}", f"C{1 + k}"
        nets[(rs, "1")], nets[(rs, "2")] = ext, sig
        nets[(rp, "1")], nets[(rp, "2")] = sig, "+3V3"
        nets[(cf, "1")], nets[(cf, "2")] = sig, "GND"
        part(rs, "Device:R", R_SERIES, FP_R, lcsc="C23138", chan=name)
        part(rp, "Device:R", R_PULLUP, FP_R, dnp=True, lcsc="C25804", chan=name)
        part(cf, "Device:C", C_FILTER, FP_C, dnp=True, lcsc="C1588", chan=name)

    # ---- ESD: SRV05-4; pino 5 (referência) no 3V3 por 100 k (R2-P2.27), com 100 nF local no pino 5.
    # Sem o resistor, um surto positivo despejaria corrente direto no trilho de 3V3 do ESP32-S3 e do OLED.
    # Com ele, a referência flutua (até ~6 V num surto) e os 330 R em série limitam a ~7 mA a corrente
    # que sobra para os diodos do GPIO. O footprint aceita 0 R para voltar à ligação direta.
    for gi, (ref, chans) in enumerate(ESD_GROUPS):
        for pin, name in zip(SRV_IO_PINS, chans):
            nets[(ref, pin)] = f"BTN_{name}_EXT"
        refnet = f"ESD_REF_{ref}"
        nets[(ref, "5")] = refnet
        nets[(ref, "2")] = "GND"
        part(ref, "Power_Protection:SRV05-4", "SRV05-4", FP_SOT6, lcsc="C2687126", chans=chans)
        cref = f"C{21 + gi}"
        nets[(cref, "1")], nets[(cref, "2")] = refnet, "GND"
        part(cref, "Device:C", "100nF", FP_C, lcsc="C14663", near=ref)
        rref = f"R{50 + gi}"
        nets[(rref, "1")], nets[(rref, "2")] = refnet, "+3V3"
        part(rref, "Device:R", "100k", FP_R, lcsc="C25803", near=ref)
    # o canal livre do U5 protege a chave de trava (R2-P2.11)
    nets[("U5", SRV_IO_PINS[2])] = "LOCK_EXT"

    # ---- alavanca JLF (JST NH 5 vias), em paralelo com os bornes dos direcionais (lado protegido)
    for pin, n in JLF_PINS.items():
        nets[("J4", pin)] = "GND" if n == "GND" else f"BTN_{n}_EXT"
    part("J4", "Connector_Generic:Conn_01x05", "JLF_JST_NH_5P", FP_NH)

    # ---- chave física de trava (R2-P2.11): JST PH 2 vias -> SRV05-4 (U5) -> 330 R -> GPIO21 (J3-18)
    assert OFFICIAL_J3[17] == "21"
    nets[("J7", "1")], nets[("J7", "2")] = "LOCK_EXT", "GND"
    part("J7", "Connector_Generic:Conn_01x02", "LOCK_JST_PH_2P", FP_PH2, dnp=True, lcsc="C131337")
    nets[("R44", "1")], nets[("R44", "2")] = "LOCK_EXT", "LOCK"
    part("R44", "Device:R", R_SERIES, FP_R, lcsc="C23138")
    dk("J3", 18, "LOCK")

    # ---- chicotes Brook (R2-P2.28): 2x10 e JST PH 4 vias em paralelo com os bornes (lado protegido)
    for pin, n in BROOK_PINS.items():
        if n:
            nets[("J6", pin)] = "GND" if n == "GND" else f"BTN_{n}_EXT"
    part("J6", "Connector_Generic:Conn_02x10_Odd_Even", "BROOK_2x10", FP_BROOK, dnp=True, lcsc="C492427")
    for pin, n in PH4_PINS.items():
        if n:
            nets[("J8", pin)] = "GND" if n == "GND" else f"BTN_{n}_EXT"
    part("J8", "Connector_Generic:Conn_01x04", "BROOK_JST_PH_4P", FP_PH4, dnp=True, lcsc="C157926")

    # ---- entradas assistivas (R2-P2.49): jack 3,5 mm, ponta no canal do botão, corpo no GND (anel livre)
    for ref, name in JACKS:
        nets[(ref, "T")], nets[(ref, "S")] = f"BTN_{name}_EXT", "GND"
        part(ref, "Connector_Audio:AudioJack3", "Jack_3.5mm", FP_JACK, dnp=True, jack=name)

    # ---- USB-C na carrier -> USBLC6-2SC6 -> 0 ohm -> GPIO19/20 da DevKit; VBUS -> Schottky -> 5V
    for p in ("A1", "A12", "B1", "B12"):
        nets[("J5", p)] = "GND"
    # blindagem (R2-P3.19): 0 R montado para o GND; 1 M e 4,7 nF/200 V em paralelo, não montados
    nets[("J5", "S1")] = "USB_SHIELD"
    for ref, val, fp, lcsc, dnp in (("R48", "0", FP_R0805, "C17477", False), ("R49", "1M", FP_R0805, "C17514", True),
                                    ("C31", "4.7nF_200V", FP_C0805, "", True)):
        nets[(ref, "1")], nets[(ref, "2")] = "USB_SHIELD", "GND"
        part(ref, "Device:C" if ref.startswith("C") else "Device:R", val, fp, lcsc=lcsc, dnp=dnp)
    for p in ("A4", "A9", "B4", "B9"):
        nets[("J5", p)] = "VBUS"
    nets[("J5", "A5")], nets[("J5", "B5")] = "USB_CC1", "USB_CC2"
    nets[("J5", "A6")] = nets[("J5", "B6")] = "USB_C_DP"
    nets[("J5", "A7")] = nets[("J5", "B7")] = "USB_C_DN"
    part("J5", "Connector:USB_C_Receptacle_USB2.0_16P", "USB_C_HRO_TYPE-C-31-M-12", FP_USBC, lcsc="C165948")
    for p, n in {"1": "USB_C_DP", "6": "USB_C_DP", "3": "USB_C_DN", "4": "USB_C_DN",
                 "5": "VBUS", "2": "GND"}.items():
        nets[("U6", p)] = n
    part("U6", "Power_Protection:USBLC6-2SC6", "USBLC6-2SC6", FP_SOT6, lcsc="C7519")
    nets[("R40", "1")], nets[("R40", "2")] = "USB_CC1", "GND"
    nets[("R41", "1")], nets[("R41", "2")] = "USB_CC2", "GND"
    part("R40", "Device:R", "5.1k", FP_R, lcsc="C23186")
    part("R41", "Device:R", "5.1k", FP_R, lcsc="C23186")
    nets[("R42", "1")], nets[("R42", "2")] = "USB_C_DP", "USB_DP"
    nets[("R43", "1")], nets[("R43", "2")] = "USB_C_DN", "USB_DN"
    part("R42", "Device:R", "0", FP_R, lcsc="C21189")
    part("R43", "Device:R", "0", FP_R, lcsc="C21189")
    nets[("C20", "1")], nets[("C20", "2")] = "VBUS", "GND"
    part("C20", "Device:C", "100nF", FP_C, lcsc="C14663")
    # VBUS (R2-P2.26): TVS unidirecional no conector; F1 = 0 R (ou PTC de 500 mA); 4,7 uF com 2,2 R em
    # série depois dele (bulk amortecido, < 10 uF no total)
    nets[("D2", "1")], nets[("D2", "2")] = "VBUS", "GND"    # 1 = catodo
    part("D2", "Device:D_Zener", "SMAJ5.0A", "Diode_SMD:D_SMA", lcsc="C113952")
    nets[("F1", "1")], nets[("F1", "2")] = "VBUS", "VBUS_F"
    part("F1", "Device:Fuse", "0_ou_PTC_500mA", "Fuse:Fuse_0805_2012Metric", lcsc="C17477")
    nets[("R45", "1")], nets[("R45", "2")] = "VBUS_F", "VBUS_RC"
    part("R45", "Device:R", "2.2", FP_R, lcsc="C20686")
    nets[("C30", "1")], nets[("C30", "2")] = "VBUS_RC", "GND"
    part("C30", "Device:C", "4.7uF", FP_C0805, lcsc="C1779")
    nets[("D1", "1")], nets[("D1", "2")] = "+5V", "VBUS_F"   # 1 = catodo, 2 = anodo
    part("D1", "Device:D_Schottky", "SS14", "Diode_SMD:D_SMA", lcsc="C2480")

    for i in range(1, 5):
        part(f"H{i}", "Mechanical:MountingHole", "MountingHole_M3", "MountingHole:MountingHole_3.2mm_M3")
    refs = [p["ref"] for p in parts]
    assert len(refs) == len(set(refs)), sorted(r for r in refs if refs.count(r) > 1)
    return parts, nets


# ---------------------------------------------------------------- S-expression
def extract_block(text, start):
    depth, i, instr = 0, start, False
    while True:
        c = text[i]
        if instr:
            if c == "\\":
                i += 1
            elif c == '"':
                instr = False
        elif c == '"':
            instr = True
        elif c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
        i += 1


_LIBCACHE = {}


def _raw_symbol(lib, name):
    if lib not in _LIBCACHE:
        _LIBCACHE[lib] = open(os.path.join(SYMDIR, lib + ".kicad_sym"), encoding="utf-8").read()
    text = _LIBCACHE[lib]
    start = text.index(f'\t(symbol "{name}"\n')
    return extract_block(text, start + 1)


def lib_symbol(libid):
    """Bloco do símbolo (achatado se usar extends) e pinos {número: (x, y, ângulo)}."""
    lib, name = libid.split(":")
    block = _raw_symbol(lib, name)
    m = re.search(r'\(extends "([^"]+)"\)', block)
    if m:
        parent = m.group(1)
        pblock = _raw_symbol(lib, parent)
        # propriedades do filho + unidades gráficas/pinos do pai
        props = re.findall(r'\n\t\t\(property .*?\n\t\t\)', block, re.S)
        body = pblock
        body = re.sub(r'\n\t\t\(property .*?\n\t\t\)', '', body, flags=re.S)
        body = body.replace(f'(symbol "{parent}_', f'(symbol "{name}_')
        head, rest = body.split("\n", 1)
        block = head.replace(f'(symbol "{parent}"', f'(symbol "{name}"') + "".join(props) + "\n" + rest
    pins = {}
    for pm in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) (\d+)\)\s*\(length ([\d.]+)\)'
                          r'.*?\(number "([^"]+)"', block, re.S):
        pins[pm.group(5)] = (float(pm.group(1)), float(pm.group(2)), int(pm.group(3)))
    block = block.replace(f'(symbol "{name}"', f'(symbol "{libid}"', 1)
    return block, pins


def fmt(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


EFF = '(effects (font (size 1.27 1.27)))'
EFF_HIDE = '(effects (font (size 1.27 1.27)) (hide yes))'
STUB = 5.08
# ângulo do pino -> direção do toco (no desenho, y cresce para baixo) e ângulo do rótulo
STUB_DIR = {0: (-1, 0, 180), 180: (1, 0, 0), 90: (0, 1, 270), 270: (0, -1, 90)}


def sch_place(parts):
    """Posição de cada símbolo numa folha A2 (grade de 1,27 mm)."""
    place = {}
    by = {p["ref"]: p for p in parts}
    # linhas por canal: borne, R série, pull-up, 1 nF
    for k, name in enumerate(BUTTON_ORDER):
        y = 38.1 + k * 20.32
        place[f"J{10 + k}"] = (50.8, y)
        place[f"R{1 + k}"] = (101.6, y)
        place[f"R{21 + k}"] = (127.0, y)
        place[f"C{1 + k}"] = (152.4, y)
    for gi, (ref, _) in enumerate(ESD_GROUPS):
        place[ref] = (228.6, 50.8 + gi * 50.8)
        place[f"C{21 + gi}"] = (279.4, 50.8 + gi * 50.8)
    place["J1"] = (355.6, 101.6)
    place["J3"] = (457.2, 101.6)
    place["J2"] = (355.6, 190.5)
    place["J4"] = (355.6, 228.6)
    place["J5"] = (393.7, 317.5)
    place["U6"] = (469.9, 304.8)
    place["R40"] = (431.8, 381.0)
    place["R41"] = (444.5, 381.0)
    place["R42"] = (508.0, 292.1)
    place["R43"] = (533.4, 292.1)
    place["C20"] = (508.0, 342.9)
    place["D1"] = (533.4, 368.3)
    for i in range(1, 5):
        place[f"H{i}"] = (254.0 + (i - 1) * 20.32, 393.7)
    for gi in range(len(ESD_GROUPS)):
        place[f"R{50 + gi}"] = (304.8, 50.8 + gi * 50.8)
    for i, (ref, _) in enumerate(JACKS):
        place[ref] = (215.9 + i * 38.1, 317.5)
    place["J6"] = (546.1, 101.6)
    place["J8"] = (546.1, 165.1)
    place["J7"] = (546.1, 203.2)
    place["R44"] = (571.5, 228.6)
    place["D2"] = (482.6, 342.9)
    place["F1"] = (558.8, 279.4)
    place["R45"] = (558.8, 317.5)
    place["C30"] = (558.8, 355.6)
    place["R48"] = (342.9, 381.0)
    place["R49"] = (355.6, 381.0)
    place["C31"] = (368.3, 381.0)
    missing = [r for r in by if r not in place]
    assert not missing, missing
    return place


def build_schematic(parts, nets):
    root = uid("root-sheet")
    syms = {}
    for p in parts:
        if p["sym"] not in syms:
            syms[p["sym"]] = lib_symbol(p["sym"])
    place = sch_place(parts)
    out = []
    out.append('(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0")')
    out.append(f'  (uuid "{root}") (paper "A2")')
    out.append(f'  (title_block (title "{TITLE}") (date "{DATE}") (rev "{REV}")'
               ' (comment 1 "Carrier para ESP32-S3-DevKitC-1 (fileiras a 22,86 mm) e YD-ESP32-S3 (25,4 mm)")'
               ' (comment 2 "Mapa de pinos: docs/pinout.md. Botões ativos em nível baixo (pull-up interno)")'
               ' (comment 3 "Gerado por hardware/scripts/gen_schematic.py - não edite à mão"))')
    out.append("  (lib_symbols")
    for libid, (block, _) in syms.items():
        out.append(block)
    out.append("  )")

    items = []
    points = {}   # (x, y) -> dono, para detectar pontas coincidentes por engano
    for p in parts:
        ref = p["ref"]
        sx, sy = place[ref]
        block, pins = syms[p["sym"]]
        su = uid("sym-" + ref)
        inbom = "no" if ref.startswith("H") else "yes"
        dnp = "yes" if p["dnp"] else "no"
        lines = [f'  (symbol (lib_id "{p["sym"]}") (at {fmt(sx)} {fmt(sy)} 0) (unit 1)'
                 f' (exclude_from_sim no) (in_bom {inbom}) (on_board yes) (dnp {dnp})'
                 f' (fields_autoplaced yes) (uuid "{su}")']
        top = max([py for (_, py, _) in pins.values()] + [0])
        lines.append(f'    (property "Reference" "{ref}" (at {fmt(sx + 2.54)} {fmt(sy - top - 7.62)} 0) {EFF})')
        lines.append(f'    (property "Value" "{p["value"]}" (at {fmt(sx + 2.54)} {fmt(sy - top - 5.08)} 0) {EFF})')
        lines.append(f'    (property "Footprint" "{p["fp"]}" (at {fmt(sx)} {fmt(sy)} 0) {EFF_HIDE})')
        lines.append(f'    (property "Datasheet" "~" (at {fmt(sx)} {fmt(sy)} 0) {EFF_HIDE})')
        lines.append(f'    (property "LCSC" "{p.get("lcsc", "")}" (at {fmt(sx)} {fmt(sy)} 0) {EFF_HIDE})')
        if "button" in p:
            lines.append(f'    (property "Button" "{p["button"]} (GPIO{p["gpio"]})" '
                         f'(at {fmt(sx + 2.54)} {fmt(sy + 5.08)} 0) (effects (font (size 1.27 1.27)) (justify left)))')
        for n in pins:
            lines.append(f'    (pin "{n}" (uuid "{uid(f"pin-{ref}-{n}")}"))')
        lines.append(f'    (instances (project "{PROJ}" (path "/{root}" (reference "{ref}") (unit 1))))')
        lines.append("  )")
        items.append("\n".join(lines))
        done = {}
        for n, (px, py, ang) in pins.items():
            x, y = round(sx + px, 4), round(sy - py, 4)
            net = nets.get((ref, n))
            if (x, y) in done:   # pinos empilhados (USB-C): mesma rede obrigatória
                assert done[(x, y)] == net, (ref, n, net, done[(x, y)])
                continue
            done[(x, y)] = net
            if net is None:
                items.append(f'  (no_connect (at {fmt(x)} {fmt(y)}) (uuid "{uid(f"nc-{ref}-{n}")}"))')
                continue
            dx, dy, lang = STUB_DIR[ang]
            x2, y2 = round(x + dx * STUB, 4), round(y + dy * STUB, 4)
            for q in ((x, y), (x2, y2)):
                assert q not in points, f"ponto repetido {q}: {ref}.{n} e {points[q]}"
                points[q] = f"{ref}.{n}"
            just = {0: "left", 180: "right", 90: "left", 270: "right"}[lang]
            items.append(f'  (wire (pts (xy {fmt(x)} {fmt(y)}) (xy {fmt(x2)} {fmt(y2)})) '
                         f'(stroke (width 0) (type default)) (uuid "{uid(f"w-{ref}-{n}")}"))')
            items.append(f'  (global_label "{net}" (shape passive) (at {fmt(x2)} {fmt(y2)} {lang})'
                         f' (fields_autoplaced yes) (effects (font (size 1.27 1.27)) (justify {just}))'
                         f' (uuid "{uid(f"gl-{ref}-{n}")}")'
                         f' (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {fmt(x2)} {fmt(y2)} 0)'
                         f' {EFF_HIDE}))')
    out.extend(items)
    notes = [
        (25.4, 15.24, "Canal de botão: borne (1 = sinal, 2 = GND) -> SRV05-4 (VCC no 3V3) -> R série 330 R -> GPIO."),
        (25.4, 19.05, "Pull-up 10k e 1 nF: footprints NÃO montados (DNP). O firmware usa o pull-up interno."),
        (25.4, 22.86, "SRV05-4: pino 5 no 3V3 por 100 k (aceita 0 R), 100 nF no pino 5. Canal livre do U5 = trava (LOCK)."),
        (190.5, 304.8, "Jacks 3,5 mm opcionais (chaves assistivas): ponta = canal do botão, corpo = GND. Ver docs/acessibilidade.md."),
        (520.7, 76.2, "BROOK 2x10 (opcional, numeração da placa GP2040-CE Basic): 1 e 2 = VCC no padrão, SEM ligação aqui."),
        (520.7, 80.01, "JST PH 4 vias (opcional): 1 = A2 (sem ligação), 2 = L3, 3 = R3, 4 = GND."),
        (520.7, 190.5, "LOCK: chave de trava (opcional), fechada para o GND = travado. GPIO21 (J3-18), pull-up interno."),
        (330.2, 30.48, "J1 + J3: DevKitC-1 (fileiras a 22,86 mm, J3 pinos pares) ou YD-ESP32-S3 (25,4 mm, J3 ímpares)."),
        (330.2, 34.29, "Números = pinos da DevKit (pino 1 no lado da antena). J3 2x22: pino n da DevKit = 2n-1 e 2n."),
        (330.2, 215.9, "JLF: JST NH B5P-SHF-1AA. 1 = GND, 2 = Baixo, 3 = Cima, 4 = Direita, 5 = Esquerda (conferir)."),
        (381.0, 273.05, "USB-C da carrier -> USBLC6-2SC6 -> 0 R (DNP-able) -> GPIO20/19 (D+/D-) pelos pinos J3-19/20."),
        (381.0, 276.86, "VBUS -> SS14 -> 5V da DevKit (J1-21): impede retorno se a USB da própria DevKit também for ligada."),
        (381.0, 280.67, "Não ligue a USB nativa da DevKit e a USB-C da carrier ao mesmo tempo (as duas vão no mesmo par D+/D-)."),
        (381.0, 284.48, "VBUS: TVS SMAJ5.0A no conector; F1 = 0 R (ou PTC 500 mA); 4,7 uF + 2,2 R depois dele (bulk amortecido)."),
        (330.2, 368.3, "Blindagem do USB-C: 0 R (R48) para o GND; 1 M (R49) e 4,7 nF/200 V (C31) não montados, para a opção RC."),
    ]
    for (x, y, t) in notes:
        out.append(f'  (text "{t}" (exclude_from_sim no) (at {fmt(x)} {fmt(y)} 0)'
                   f' (effects (font (size 1.524 1.524)) (justify left)) (uuid "{uid("note-" + t)}"))')
    out.append('  (sheet_instances (path "/" (page "1")))')
    out.append("  (embedded_fonts no)")
    out.append(")")
    with open(os.path.join(HW, PROJ + ".kicad_sch"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


SYM_LIBS = ("Connector_Generic", "Connector", "Connector_Audio", "Device", "Power_Protection", "Mechanical")
FP_LIBS = ("Connector_PinSocket_2.54mm", "Connector_PinHeader_2.54mm", "Connector_USB", "Connector_JST",
           "Connector_Audio", "TerminalBlock_Phoenix", "Resistor_SMD", "Capacitor_SMD", "Package_TO_SOT_SMD",
           "Diode_SMD", "Fuse", "MountingHole")


def write_tables():
    with open(os.path.join(HW, "sym-lib-table"), "w") as f:
        f.write('(sym_lib_table\n  (version 7)\n')
        for lib in SYM_LIBS:
            f.write(f'  (lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_SYMBOL_DIR}}/{lib}.kicad_sym")'
                    f'(options "")(descr ""))\n')
        f.write(")\n")
    with open(os.path.join(HW, "fp-lib-table"), "w") as f:
        f.write('(fp_lib_table\n  (version 7)\n')
        for lib in FP_LIBS:
            f.write(f'  (lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_FOOTPRINT_DIR}}/{lib}.pretty")'
                    f'(options "")(descr ""))\n')
        f.write(f'  (lib (name "{PROJ}")(type "KiCad")(uri "${{KIPRJMOD}}/{PROJ}.pretty")'
                f'(options "")(descr "Footprints gerados por scripts/gen_footprints.py"))\n')
        f.write(")\n")


def write_project():
    nc = lambda name, w: {  # noqa: E731
        "name": name, "clearance": 0.2, "track_width": w, "via_diameter": 0.6, "via_drill": 0.3,
        "microvia_diameter": 0.3, "microvia_drill": 0.1, "diff_pair_width": 0.2, "diff_pair_gap": 0.25,
        "diff_pair_via_gap": 0.25, "wire_width": 6, "bus_width": 12, "line_style": 0, "schematic_color":
        "rgba(0, 0, 0, 0.000)", "pcb_color": "rgba(0, 0, 0, 0.000)", "priority": 2147483647 if name == "Default" else 0}
    pro = {
        "board": {
            "design_settings": {
                "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2, "silk_line_width": 0.12,
                             "silk_text_size_h": 1.0, "silk_text_size_v": 1.0, "silk_text_thickness": 0.15},
                "rules": {"min_clearance": 0.2, "min_track_width": 0.25, "min_via_diameter": 0.6,
                          "min_via_annular_width": 0.13, "min_through_hole_diameter": 0.3,
                          "min_copper_edge_clearance": 0.3, "min_hole_clearance": 0.25, "min_hole_to_hole": 0.25,
                          "min_silk_clearance": 0.0, "min_text_height": 0.8, "min_text_thickness": 0.08,
                          "solder_mask_to_copper_clearance": 0.0, "min_connection": 0.0,
                          "min_microvia_diameter": 0.2, "min_microvia_drill": 0.1,
                          "min_resolved_spokes": 1, "max_error": 0.005, "use_height_for_length_calcs": True},
                "track_widths": [0.0, 0.25, 0.4, 0.6],
                "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3}],
                "rule_severities": {"lib_footprint_mismatch": "warning", "lib_footprint_issues": "warning"},
            },
        },
        "net_settings": {
            "classes": [nc("Default", 0.25), nc("Power", 0.6)],
            "meta": {"version": 4},
            "netclass_patterns": [{"netclass": "Power", "pattern": p} for p in ("+3V3", "+5V", "VBUS", "VBUS_F", "GND")],
        },
        "meta": {"filename": PROJ + ".kicad_pro", "version": 3},
        "pcbnew": {"page_layout_descr_file": ""},
        "schematic": {"page_layout_descr_file": ""},
        "text_variables": {},
    }
    with open(os.path.join(HW, PROJ + ".kicad_pro"), "w") as f:
        json.dump(pro, f, indent=2)
    write_dru(HW, PROJ)


def write_dru(destdir, proj):
    """Regras da JLCPCB (R2-P2.25): o kicad-cli lê <projeto>.kicad_dru junto do .kicad_pro."""
    with open(os.path.join(HERE, "jlcpcb-2l-1oz.kicad_dru"), encoding="utf-8") as f:
        rules = f.read()
    with open(os.path.join(destdir, proj + ".kicad_dru"), "w", encoding="utf-8") as f:
        f.write(rules)


if __name__ == "__main__":
    parts, nets = connectivity()
    write_tables()
    write_project()
    build_schematic(parts, nets)
    print(f"esquemático: {len(parts)} peças, {len(set(nets.values()))} redes")

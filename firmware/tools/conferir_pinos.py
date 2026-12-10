#!/usr/bin/env python3
"""Confere os pinos dos botões em todos os lugares onde aparecem (CI).

    python3 firmware/tools/conferir_pinos.py                      # código e docs
    python3 firmware/tools/conferir_pinos.py --netlist ARQ.net    # + netlist da carrier
    python3 firmware/tools/conferir_pinos.py --kicad              # gera a netlist com o kicad-cli

Fonte de verdade: firmware/include/pins.h (kMap e as constantes `constexpr int kX = N;`).
Confere, sem dependências além da biblioteca padrão:

1. As cópias da Arduino IDE (firmware/arduino/leverless/pins.h e o sketch de
   arquivo único) têm o mesmo kMap e as mesmas constantes.
2. docs/pinout.md (tabela "Botão | Função | Layout | GPIO | Pino na DevKitC-1")
   tem o mesmo GPIO por botão e o pino da DevKit bate com a tabela oficial da
   Espressif (OFFICIAL_J1/J3 de hardware/scripts/gen_schematic.py).
3. docs/wiring.md (tabela "Botão | GPIO | Borne | ...") tem o mesmo GPIO e o
   borne `IO<gpio>`.
4. Nenhum botão em pino de strapping ou da USB (0, 3, 45, 46, 19, 20), da
   flash/PSRAM (26–37), da UART0 (43, 44) ou no kLatencyPin; nenhum GPIO
   repetido entre botões e extras ligados (constante >= 0).
5. Todo GPIO ligado existe no módulo ESP32-S3-MINI-1 e não é o IO26 (nas
   variantes com PSRAM quad, o IO26 é o CS da PSRAM): a placa única com MINI-1
   (R2-P3.17) não pode precisar de troca de pino.
6. Com --netlist/--kicad: cada rede BTN_<botão> da carrier chega ao pino certo
   da DevKit (J1-n; no J3 de 2x22, os pinos 2n-1 e 2n das duas fileiras) e a
   nenhum outro pino da DevKit. O mesmo para os extras (A-P2.41): LOCK =
   kLockSwitch, I2C_SDA = kOledSda, I2C_SCL = kOledScl e IO<kLatencyPin>, que
   também tem de chegar na barra J9; e o EXP (J2) na ordem 1 GND, 2 +3V3,
   3 I2C_SCL, 4 I2C_SDA.

Sai com código 1 e uma linha "erro:" por problema.
"""
import argparse
import pathlib
import re
import subprocess
import sys
import tempfile

RAIZ = pathlib.Path(__file__).resolve().parents[2]
PINS_H = RAIZ / "firmware" / "include" / "pins.h"
COPIAS = [
    RAIZ / "firmware" / "arduino" / "leverless" / "pins.h",
    RAIZ / "firmware" / "arduino" / "leverless_unico" / "leverless_unico.ino",
]
PINOUT = RAIZ / "docs" / "pinout.md"
WIRING = RAIZ / "docs" / "wiring.md"
GEN_SCH = RAIZ / "hardware" / "scripts" / "gen_schematic.py"
ESQUEMATICO = RAIZ / "hardware" / "leverless_carrier.kicad_sch"

# Pinos que um botão não pode usar, com o motivo.
PROIBIDOS = {
    0: "strapping (modo de boot)", 3: "strapping (JTAG)", 45: "strapping (tensão da flash)",
    46: "strapping (modo de boot)", 19: "USB D-", 20: "USB D+", 43: "UART0 TX (log)",
    44: "UART0 RX",
}
PROIBIDOS.update({g: "flash/PSRAM" for g in range(26, 38)})
# GPIOs que saem no ESP32-S3-MINI-1/MINI-1U (datasheet v1.x, tabela de pinos).
MINI1 = set(range(0, 22)) | {26} | set(range(33, 49))
# Extras que podem coincidir de propósito (o mesmo pino sugerido para dois
# recursos opcionais que não ligam juntos) não entram aqui: só valores >= 0.
EXTRAS_SEM_GPIO = {"kCount"}

# Cópia mínima das tabelas oficiais, usada se gen_schematic.py não puder ser lido.
OFICIAL_J1_PADRAO = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46",
                     "9", "10", "11", "12", "13", "14", "5V", "G"]
OFICIAL_J3_PADRAO = ["G", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35", "0",
                     "45", "48", "47", "21", "20", "19", "G", "G"]


def rel(caminho):
    try:
        return caminho.relative_to(RAIZ)
    except ValueError:
        return caminho


def ler_pins(texto):
    """(kMap {botão: gpio}, constantes {nome: valor}) de um pins.h (ou do sketch único)."""
    sem_coment = re.sub(r"//[^\n]*", "", texto)
    sem_coment = re.sub(r"/\*.*?\*/", "", sem_coment, flags=re.S)
    m = re.search(r"kMap\[\]\s*=\s*\{(.*?)\};", sem_coment, re.S)
    mapa = {}
    if m:
        for g, b in re.findall(r"\{\s*(\d+)\s*,\s*btn::(\w+)\s*\}", m.group(1)):
            if b in mapa:
                raise ValueError(f"botão {b} aparece duas vezes no kMap")
            mapa[b] = int(g)
    # Só as constantes do namespace pins (no sketch único há outras: kMaxButtons...).
    trecho = sem_coment
    ns = re.search(r"namespace\s+pins\s*\{(.*?)\}\s*//\s*namespace\s+pins", texto, re.S)
    if ns:
        trecho = re.sub(r"//[^\n]*", "", ns.group(1))
    consts = {n: int(v) for n, v in re.findall(r"constexpr\s+int\s+(k\w+)\s*=\s*(-?\d+)\s*;", trecho)}
    return mapa, consts


def tabelas_oficiais():
    """OFFICIAL_J1/J3 lidos do gen_schematic.py sem importá-lo (não roda código do HW)."""
    try:
        texto = GEN_SCH.read_text(encoding="utf-8")
    except OSError:
        return OFICIAL_J1_PADRAO, OFICIAL_J3_PADRAO
    out = []
    for nome in ("OFFICIAL_J1", "OFFICIAL_J3"):
        m = re.search(rf"{nome}\s*=\s*\[(.*?)\]", texto, re.S)
        out.append(re.findall(r'"([^"]*)"', m.group(1)) if m else None)
    j1 = out[0] or OFICIAL_J1_PADRAO
    j3 = out[1] or OFICIAL_J3_PADRAO
    return j1, j3


def ler_tabela_pinout(texto):
    """{botão: (gpio, 'J1'|'J3', n)} da tabela de 5 colunas do pinout.md."""
    linhas = {}
    for linha in texto.splitlines():
        cel = [c.strip() for c in linha.strip().strip("|").split("|")]
        if len(cel) != 5 or not cel[3].isdigit():
            continue
        m = re.fullmatch(r"(J[13])-(\d+)", cel[4])
        if m:
            linhas[cel[0]] = (int(cel[3]), m.group(1), int(m.group(2)))
    return linhas


def ler_tabela_wiring(texto):
    """{botão: (gpio, borne)} da tabela "Botão | GPIO | Borne | ..." do wiring.md."""
    linhas = {}
    for linha in texto.splitlines():
        cel = [c.strip() for c in linha.strip().strip("|").split("|")]
        if len(cel) < 3 or not cel[1].isdigit():
            continue
        borne = cel[2].strip("`")
        if re.fullmatch(r"IO\d+", borne):
            linhas[cel[0]] = (int(cel[1]), borne)
    return linhas


def conferir_codigo(mapa, consts, erros):
    if not mapa:
        erros.append(f"{rel(PINS_H)}: kMap vazio ou não encontrado")
        return
    latencia = consts.get("kLatencyPin", -1)
    usados = {}
    for botao, gpio in mapa.items():
        if gpio in PROIBIDOS:
            erros.append(f"pins.h: {botao} no GPIO{gpio}, que é {PROIBIDOS[gpio]}")
        if gpio == latencia:
            erros.append(f"pins.h: {botao} no GPIO{gpio}, que é o kLatencyPin")
        if gpio >= 32:
            erros.append(f"pins.h: {botao} no GPIO{gpio}; os botões precisam ficar abaixo de 32 (GPIO_IN_REG)")
        usados.setdefault(gpio, []).append(botao)
    for nome, valor in consts.items():
        if nome in EXTRAS_SEM_GPIO or valor < 0:
            continue
        usados.setdefault(valor, []).append(nome)
    for gpio, nomes in sorted(usados.items()):
        if len(nomes) > 1:
            erros.append(f"pins.h: GPIO{gpio} usado por {', '.join(nomes)}")
        if gpio not in MINI1:
            erros.append(f"pins.h: GPIO{gpio} ({', '.join(nomes)}) não sai no ESP32-S3-MINI-1")
        elif gpio == 26:
            erros.append(f"pins.h: GPIO26 ({', '.join(nomes)}) é o CS da PSRAM nos MINI-1 com PSRAM quad")


def conferir_copias(mapa, consts, erros):
    for copia in COPIAS:
        if not copia.is_file():
            continue
        try:
            m2, c2 = ler_pins(copia.read_text(encoding="utf-8"))
        except ValueError as e:
            erros.append(f"{rel(copia)}: {e}")
            continue
        if m2 != mapa:
            dif = sorted(b for b in set(mapa) | set(m2) if mapa.get(b) != m2.get(b))
            erros.append(f"{rel(copia)}: kMap diferente de firmware/include/pins.h em {', '.join(dif)} "
                         "(rode firmware/arduino/gerar_sketch.py)")
        for nome, valor in consts.items():
            if nome in c2 and c2[nome] != valor:
                erros.append(f"{rel(copia)}: {nome} = {c2[nome]}, mas pins.h diz {valor}")
            elif nome not in c2:
                erros.append(f"{rel(copia)}: falta {nome} (rode firmware/arduino/gerar_sketch.py)")


def conferir_pinout(mapa, erros):
    if not PINOUT.is_file():
        erros.append(f"falta {rel(PINOUT)}")
        return
    tabela = ler_tabela_pinout(PINOUT.read_text(encoding="utf-8"))
    j1, j3 = tabelas_oficiais()
    for botao, gpio in mapa.items():
        if botao not in tabela:
            erros.append(f"docs/pinout.md: falta a linha de {botao}")
            continue
        g_doc, hdr, n = tabela[botao]
        if g_doc != gpio:
            erros.append(f"docs/pinout.md: {botao} = GPIO{g_doc}, mas pins.h diz GPIO{gpio}")
        oficial = (j1 if hdr == "J1" else j3)
        if not 1 <= n <= len(oficial):
            erros.append(f"docs/pinout.md: {botao} em {hdr}-{n}, que não existe")
        elif oficial[n - 1] != str(gpio):
            erros.append(f"docs/pinout.md: {botao} em {hdr}-{n}, que é '{oficial[n - 1]}' na DevKitC-1 "
                         f"(a Espressif), não GPIO{gpio}")
    for botao in sorted(set(tabela) - set(mapa)):
        erros.append(f"docs/pinout.md: {botao} não existe no kMap de pins.h")
    return tabela


def conferir_wiring(mapa, erros):
    if not WIRING.is_file():
        erros.append(f"falta {rel(WIRING)}")
        return
    tabela = ler_tabela_wiring(WIRING.read_text(encoding="utf-8"))
    for botao, gpio in mapa.items():
        if botao not in tabela:
            erros.append(f"docs/wiring.md: falta a linha de {botao} na tabela de ligação")
            continue
        g_doc, borne = tabela[botao]
        if g_doc != gpio:
            erros.append(f"docs/wiring.md: {botao} = GPIO{g_doc}, mas pins.h diz GPIO{gpio}")
        if borne != f"IO{gpio}":
            erros.append(f"docs/wiring.md: {botao} no borne {borne}, mas o GPIO é {gpio}")


def ler_netlist(texto):
    """{nome da rede: [(ref, pino), ...]} de uma netlist kicadsexpr."""
    redes = {}
    for bloco in re.split(r"\(net \(code ", texto)[1:]:
        m = re.search(r'\(name "([^"]*)"\)', bloco)
        if not m:
            continue
        nos = re.findall(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)', bloco)
        redes[m.group(1)] = nos
    return redes


def pinos_devkit(hdr, n):
    return {("J1", str(n))} if hdr == "J1" else {("J3", str(2 * n - 1)), ("J3", str(2 * n))}


# Extras da carrier (A-P2.41): rede -> constante do pins.h. O gerador do
# esquemático lê os GPIOs da tabela "Extras opcionais" do docs/pinout.md; aqui
# a netlist pronta é conferida contra o pins.h. A rede do pino de latência se
# chama IO<n> (sai no J9, a barra de pads de acesso).
EXTRAS_REDE = {"LOCK": "kLockSwitch", "I2C_SDA": "kOledSda", "I2C_SCL": "kOledScl"}
# Ordem do EXP (J2) na v2.2: a mesma do módulo OLED (A-P2.39).
J2_ORDEM = {"1": "GND", "2": "+3V3", "3": "I2C_SCL", "4": "I2C_SDA"}


def _onde_devkit():
    j1, j3 = tabelas_oficiais()
    onde = {}
    for hdr, tabela in (("J1", j1), ("J3", j3)):
        for i, nome in enumerate(tabela, 1):
            if nome.isdigit():
                onde[int(nome)] = (hdr, i)
    return onde


def _conferir_rede(redes, onde, rede, gpio, quem, erros):
    """A rede existe e liga no pino da DevKit desse GPIO (e em nenhum outro)."""
    if rede not in redes:
        erros.append(f"netlist: falta a rede {rede}")
        return False
    if gpio not in onde:
        erros.append(f"netlist: GPIO{gpio} ({quem}) não sai nos conectores da DevKitC-1")
        return False
    esperado = pinos_devkit(*onde[gpio])
    achado = {(r, p) for r, p in redes[rede] if r in ("J1", "J3")}
    if achado != esperado:
        fmt = lambda s: ", ".join(f"{r}-{p}" for r, p in sorted(s)) or "nenhum"  # noqa: E731
        erros.append(f"netlist: {rede} liga em {fmt(achado)} da DevKit; esperado {fmt(esperado)} "
                     f"(GPIO{gpio}, {quem})")
        return False
    return True


def conferir_netlist(mapa, texto, erros, consts=None):
    redes = ler_netlist(texto)
    if not redes:
        erros.append("netlist: nenhuma rede encontrada (formato kicadsexpr?)")
        return
    onde = _onde_devkit()
    for botao, gpio in mapa.items():
        _conferir_rede(redes, onde, f"BTN_{botao}", gpio, botao, erros)
    if consts is None:
        return
    # Extras (A-P2.41): trava, I2C do OLED e o pino de latência no J9.
    for rede, nome in EXTRAS_REDE.items():
        gpio = consts.get(nome)
        if gpio is None:
            erros.append(f"pins.h: falta {nome} (rede {rede} da carrier)")
        elif gpio >= 0:
            _conferir_rede(redes, onde, rede, gpio, nome, erros)
    lat = consts.get("kLatencyPin", -1)
    if lat >= 0:
        rede = f"IO{lat}"
        if _conferir_rede(redes, onde, rede, lat, "kLatencyPin", erros) \
                and not any(r == "J9" for r, _ in redes[rede]):
            erros.append(f"netlist: {rede} (kLatencyPin) não chega na barra de acesso J9")
    j2 = {p: n for n, nos in redes.items() for r, p in nos if r == "J2"}
    if j2 != J2_ORDEM:
        fmt = lambda d: ", ".join(f"{p}={d[p]}" for p in sorted(d))  # noqa: E731
        erros.append(f"netlist: EXP (J2) com {fmt(j2) or 'nada'}; esperado {fmt(J2_ORDEM)} (ordem do módulo OLED)")


def gerar_netlist():
    saida = pathlib.Path(tempfile.mkdtemp()) / "carrier.net"
    subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr",
                    "-o", str(saida), str(ESQUEMATICO)], check=True, stdout=subprocess.DEVNULL)
    return saida


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    g = ap.add_mutually_exclusive_group()
    g.add_argument("--netlist", type=pathlib.Path, help="netlist kicadsexpr da carrier")
    g.add_argument("--kicad", action="store_true", help="gera a netlist com o kicad-cli")
    args = ap.parse_args()

    erros = []
    try:
        mapa, consts = ler_pins(PINS_H.read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        print(f"erro: {rel(PINS_H)}: {e}", file=sys.stderr)
        return 1
    conferir_codigo(mapa, consts, erros)
    conferir_copias(mapa, consts, erros)
    conferir_pinout(mapa, erros)
    conferir_wiring(mapa, erros)
    rede = ""
    if args.netlist or args.kicad:
        caminho = args.netlist or gerar_netlist()
        conferir_netlist(mapa, caminho.read_text(encoding="utf-8"), erros, consts)
        rede = ", netlist (botões, LOCK, I2C, latência no J9, ordem do J2)"

    for e in erros:
        print(f"erro: {e}", file=sys.stderr)
    if erros:
        return 1
    extras = ", ".join(f"{n}={v}" for n, v in sorted(consts.items()))
    print(f"ok: {len(mapa)} botões iguais em pins.h, cópias Arduino, pinout.md, wiring.md{rede}; "
          f"nenhum em strapping/USB/flash/kLatencyPin; todos no MINI-1 ({extras})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

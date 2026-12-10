#!/usr/bin/env python3
"""Confere as cotas da carrier v2 usadas pelo case contra o .kicad_pcb (A-P1.8).

Lê hardware/leverless_carrier.kicad_pcb como texto (não precisa do KiCad nem
do CadQuery) e compara com case/carrier_v2.py: contorno, furos, pinos e redes
dos bornes, conector da JLF, EXP do OLED, USB-C, barras da DevKit e os
conectores opcionais da v2.1 (Brook, PH de 4 vias, trava e jacks). Sai com
código 1 se alguma cota divergir mais que a tolerância ou se faltar um
footprint. Rodar depois de mudar a placa ou o case:

    python3 case/conferir_carrier_case.py [--pcb caminho.kicad_pcb] [--json]

Se falhar: corrija case/carrier_v2.py (a fonte da verdade é a placa), gere a
variante --carrier-v2 de novo e confira as verificações dela.
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import re
import sys

AQUI = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(AQUI))
import carrier_v2 as cv  # noqa: E402

PCB_PADRAO = AQUI.parent / "hardware" / "leverless_carrier.kicad_pcb"
TOL_PINO = 0.02        # posição de pino (mm): os pinos são cotas exatas da placa
TOL_CORPO = 0.15       # corpo em planta (mm)


def _blocos_footprint(texto: str):
    inicios = [m.start() for m in re.finditer(r'\n\t\(footprint "', texto)]
    for i, a in enumerate(inicios):
        yield texto[a: inicios[i + 1] if i + 1 < len(inicios) else len(texto)]


def _transformar(at, p):
    """Ponto do footprint para a placa (KiCad: y para baixo, ângulo anti-horário na tela)."""
    x, y, ang = at
    t = math.radians(ang)
    return (x + p[0] * math.cos(t) + p[1] * math.sin(t) - cv.ORIGEM_KICAD[0],
            y - p[0] * math.sin(t) + p[1] * math.cos(t) - cv.ORIGEM_KICAD[1])


def ler_pcb(caminho: pathlib.Path) -> dict:
    """{ref: {"pads": [(numero, u, v, rede)], "Fab": ret, "CrtYd": ret}} e o contorno."""
    texto = caminho.read_text(encoding="utf-8")
    fps = {}
    for b in _blocos_footprint(texto):
        ref = re.search(r'\(property "Reference" "([^"]+)"', b)
        at = re.search(r'\n\t\t\(at ([-\d.]+) ([-\d.]+)(?: ([-\d.]+))?\)', b)
        if not ref or not at:
            continue
        at = (float(at[1]), float(at[2]), float(at[3] or 0))
        fp = {"pads": []}
        for camada in ("Fab", "CrtYd"):
            pts = []
            for g in re.finditer(r'\((?:fp_line|fp_rect|fp_poly|fp_circle|fp_arc)(.*?)\n\t\t\)', b, re.S):
                if f'(layer "F.{camada}")' in g[1]:
                    pts += [_transformar(at, (float(a), float(c)))
                            for a, c in re.findall(r'\((?:start|end|xy|mid|center) ([-\d.]+) ([-\d.]+)\)', g[1])]
            if pts:
                fp[camada] = (min(p[0] for p in pts), max(p[0] for p in pts),
                              min(p[1] for p in pts), max(p[1] for p in pts))
        for p in re.finditer(r'\(pad "([^"]*)" \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+)(.*?)\n\t\t\)', b, re.S):
            u, v = _transformar(at, (float(p[2]), float(p[3])))
            rede = re.search(r'\(net \d+ "([^"]+)"\)', p[4])
            fp["pads"].append((p[1], u, v, rede[1] if rede else ""))
        fps[ref[1]] = fp
    contorno = []
    for g in re.finditer(r'\(gr_(?:line|arc|rect)(.*?)\n\t\)', texto, re.S):
        if '"Edge.Cuts"' in g[1]:
            contorno += [(float(a) - cv.ORIGEM_KICAD[0], float(c) - cv.ORIGEM_KICAD[1])
                         for a, c in re.findall(r'\((?:start|end|mid) ([-\d.]+) ([-\d.]+)\)', g[1])]
    return {"footprints": fps, "contorno": contorno}


class Conferencia:
    def __init__(self, pcb: dict):
        self.fps = pcb["footprints"]
        self.contorno = pcb["contorno"]
        self.itens: list[dict] = []

    def _anotar(self, item, case, placa, tol):
        if placa is None:
            ok, dif = False, None
        else:
            dif = max(abs(a - b) for a, b in zip(case, placa))
            ok = dif <= tol
        self.itens.append({"item": item, "case": [round(v, 3) for v in case],
                           "placa": None if placa is None else [round(v, 3) for v in placa],
                           "diferenca_mm": None if dif is None else round(dif, 3), "ok": ok})

    def pad(self, ref, numero=None, rede=None):
        fp = self.fps.get(ref)
        if fp is None:
            return None
        for n, u, v, r in fp["pads"]:
            if (numero is None or n == numero) and (rede is None or r == rede):
                return u, v
        return None

    def pino(self, item, ref, uv, numero=None, rede=None):
        self._anotar(item, uv, self.pad(ref, numero, rede), TOL_PINO)

    def corpo(self, item, ref, ret, camada):
        fp = self.fps.get(ref)
        self._anotar(item, ret, None if fp is None else fp.get(camada), TOL_CORPO)

    def falhas(self):
        return [i for i in self.itens if not i["ok"]]


def conferir(pcb: dict) -> Conferencia:
    c = Conferencia(pcb)
    pts = c.contorno
    c._anotar("contorno da placa (u0, u1, v0, v1)", (0.0, cv.CARRIER_W, 0.0, cv.CARRIER_H),
              (min(p[0] for p in pts), max(p[0] for p in pts), min(p[1] for p in pts), max(p[1] for p in pts))
              if pts else None, TOL_PINO)
    for i, uv in enumerate(cv.CARRIER_FUROS, 1):
        c.pino(f"furo M3 H{i}", f"H{i}", uv)

    # Bornes: o pino 1 de cada um tem a rede BTN_<nome>_EXT; o pino 2, GND.
    for nome, (u, v1, v2, lado) in cv.BORNES.items():
        ref = _ref_borne(c, nome)
        c.pino(f"borne {nome}: pino 1 (sinal)", ref, (u, v1), numero="1")
        c.pino(f"borne {nome}: pino 2 (GND)", ref, (u, v2), numero="2")
        c.corpo(f"borne {nome}: corpo", ref,
                (*cv.BORNE_CORPO_U[lado], min(v1, v2) - cv.PASSO_BORNE / 2, max(v1, v2) + cv.PASSO_BORNE / 2), "Fab")

    # Conector JST NH da JLF (J4): pino 1 = GND, depois DOWN, UP, RIGHT, LEFT
    c.pino("JLF (J4): pino 1 (GND)", "J4", cv.NH_PINO1, numero="1", rede="GND")
    for k, rede in enumerate(("BTN_DOWN_EXT", "BTN_UP_EXT", "BTN_RIGHT_EXT", "BTN_LEFT_EXT"), 2):
        c.pino(f"JLF (J4): pino {k}", "J4", (cv.NH_PINO1[0], cv.NH_PINO1[1] + (k - 1) * cv.NH_PASSO),
               numero=str(k), rede=rede)
    c.corpo("JLF (J4): corpo", "J4", cv.NH_CORPO, "Fab")

    # EXP do OLED (J2): a posição de cada sinal pela rede do pino
    for sinal, rede in (("3V3", "+3V3"), ("GND", "GND"), ("SDA", "I2C_SDA"), ("SCL", "I2C_SCL")):
        c.pino(f"EXP (J2): {sinal}", "J2", (cv.EXP_U, cv.EXP_PINOS[sinal]), rede=rede)

    # USB-C (J5): centro em u e a frente do corpo além da borda
    fp = c.fps.get("J5")
    fab = fp.get("Fab") if fp else None
    c._anotar("USB-C (J5): centro em u e frente do corpo (v)", (cv.USB_U, cv.CARRIER_H + cv.USB_C_ALEM_BORDA),
              None if fab is None else ((fab[0] + fab[1]) / 2, fab[3]), TOL_CORPO)
    c._anotar("USB-C (J5): largura do corpo", (cv.USB_CORPO[0],), None if fab is None else (fab[1] - fab[0],), TOL_CORPO)

    # Barras da DevKit: J1 (pinos 1 e 22), J3 interna (pares) e externa (ímpares)
    c.pino("DevKit J1: pino 1", "J1", (cv.BARRAS_U[0], cv.BARRAS_V[0]), numero="1")
    c.pino("DevKit J1: pino 22", "J1", (cv.BARRAS_U[0], cv.BARRAS_V[1]), numero="22")
    c.pino("DevKit J3 interna (DevKitC-1): pino 2", "J3", (cv.BARRAS_U[1], cv.BARRAS_V[0]), numero="2")
    c.pino("DevKit J3 externa (YD): pino 1", "J3", (cv.BARRAS_U[2], cv.BARRAS_V[0]), numero="1")
    c.pino("DevKit J3 externa (YD): pino 43", "J3", (cv.BARRAS_U[2], cv.BARRAS_V[1]), numero="43")

    # Opcionais da v2.1
    c.pino("Brook (J6): pino 1", "J6", cv.BROOK_PINO1, numero="1")
    c.corpo("Brook (J6): corpo", "J6", cv.BROOK_CORPO, "CrtYd")
    c.pino("PH 4 vias (J8): pino 1", "J8", cv.PH4_PINO1, numero="1")
    c.pino("PH 4 vias (J8): pino 4 (GND)", "J8", (cv.PH4_PINO1[0] + 3 * cv.PH4_PASSO, cv.PH4_PINO1[1]),
           numero="4", rede="GND")
    c.corpo("PH 4 vias (J8): corpo", "J8", cv.PH4_CORPO, "CrtYd")
    c.pino("trava (J7): pino 1 (sinal)", "J7", cv.TRAVA_PINO1, numero="1", rede="LOCK_EXT")
    c.corpo("trava (J7): corpo", "J7", cv.TRAVA_CORPO, "CrtYd")
    for ref, (botao, u) in cv.JACKS_PLACA.items():
        ret = (u - cv.JACK_PLACA_MEIA_LARG, u + cv.JACK_PLACA_MEIA_LARG, *cv.JACK_PLACA_V)
        c.corpo(f"jack {ref} ({botao}): corpo", ref, ret, "CrtYd")
        c._anotar(f"jack {ref}: ponta ligada a BTN_{botao}_EXT", (1.0,),
                  (1.0,) if c.pad(ref, "T", f"BTN_{botao}_EXT") else None, 0)
    return c


def _ref_borne(c: Conferencia, nome: str) -> str | None:
    """Referência do borne cujo pino 1 está na rede BTN_<nome>_EXT (não o J4, o J6 nem os jacks)."""
    for ref, fp in c.fps.items():
        if any(n == "1" and r == f"BTN_{nome}_EXT" for n, _, _, r in fp["pads"]) and \
                any(n == "2" and r == "GND" for n, _, _, r in fp["pads"]) and len(fp["pads"]) == 2:
            return ref
    return None


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--pcb", type=pathlib.Path, default=PCB_PADRAO, help="arquivo .kicad_pcb (padrão: o da carrier)")
    ap.add_argument("--json", action="store_true", help="imprime o resultado em JSON")
    a = ap.parse_args(argv)
    c = conferir(ler_pcb(a.pcb))
    falhas = c.falhas()
    if a.json:
        print(json.dumps({"itens": c.itens, "falhas": len(falhas)}, indent=2, ensure_ascii=False))
    else:
        for i in c.itens:
            marca = "ok " if i["ok"] else "ERRO"
            print(f"{marca} {i['item']}: case {i['case']} / placa {i['placa']}")
        print(f"{len(c.itens) - len(falhas)} de {len(c.itens)} cotas conferem com {a.pcb.name}")
    if falhas:
        print("Corrija case/carrier_v2.py (a placa é a fonte da verdade) e gere a variante --carrier-v2 de novo.",
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""Footprints do projeto que o KiCad 9 não traz: JST NH (2,5 mm), usado pela alavanca Sanwa JLF.

Fonte: catálogo JST "NH CONNECTOR" (eNH.pdf, https://www.jst-mfg.com/product/pdf/eng/eNH.pdf):
  - header de entrada por cima B5P-SHF-1AA (5 vias), casa com o housing H5P-SHF-AA do chicote da JLF;
  - passo 2,5 mm (±0,05, sem acumular), furo φ0,9 +0,1/0 mm (usamos 1,0 mm);
  - corpo: dimensão A = 10,0 mm entre o pino 1 e o 5, 3,1 mm além de cada pino das pontas
    (16,2 mm no total); 5,6 mm de profundidade, com o pino a 2,1 mm de uma face e 3,5 mm da outra;
  - altura: 6 + 3,2 mm acima da placa (poste), 3,4 mm de terminal abaixo; 14,9 mm com o housing encaixado.

Escreve leverless_carrier.pretty/*.kicad_mod e, se o CadQuery estiver disponível
(case/.venv-cad/bin/python scripts/gen_footprints.py), o modelo 3D em leverless_carrier.3dshapes/.
"""
import os
import sys
import uuid

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROJ = "leverless_carrier"
NS = uuid.UUID("0b7c3f1e-2a44-4d1b-8a51-6a0f7e4c2d10")

NH_PITCH = 2.5
NH_N = 5
NH_END = 3.1          # do pino da ponta até a face lateral
NH_FRONT = 2.1        # do eixo dos pinos até a face de trás (lado do pino a 2,1 mm)
NH_BACK = 3.5         # do eixo dos pinos até a face da trava (3,5 mm)
NH_H_BODY = 3.2
NH_H_TOTAL = 9.2      # 6 + 3,2
NH_TAIL = 3.4
NH_NAME = "JST_NH_B5P-SHF-1AA_1x05_P2.50mm_Vertical"


def u(s):
    return str(uuid.uuid5(NS, s))


def export_step(model, path):
    """Exporta o STEP com data fixa no cabeçalho, para a regeneração não mudar o arquivo à toa."""
    import re
    import cadquery as cq
    cq.exporters.export(model, path)
    with open(path, encoding="utf-8") as f:
        t = f.read()
    t = re.sub(r"(FILE_NAME\('[^']*',)'[^']*'", r"\1'2026-12-09T00:00:00'", t, count=1)
    with open(path, "w", encoding="utf-8") as f:
        f.write(t)


def nh_footprint():
    a = NH_PITCH * (NH_N - 1)
    x1, x2 = -NH_END, a + NH_END
    y1, y2 = -NH_BACK, NH_FRONT
    L = []
    L.append(f'(footprint "{NH_NAME}"\n  (version 20241229)\n  (generator "gen_footprints.py")\n  (layer "F.Cu")')
    L.append('  (descr "JST NH series header, B5P-SHF-1AA, 5 vias, passo 2,5 mm, entrada por cima '
             '(catálogo JST eNH.pdf). Gerado por hardware/scripts/gen_footprints.py")')
    L.append('  (tags "connector JST NH top entry Sanwa JLF")')
    L.append(f'  (property "Reference" "REF**" (at {a / 2} {y1 - 1.3} 0) (layer "F.SilkS") (uuid "{u("ref")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Value" "{NH_NAME}" (at {a / 2} {y2 + 1.5} 0) (layer "F.Fab") (uuid "{u("val")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Footprint" "" (at 0 0 0) (layer "F.Fab") (hide yes) (uuid "{u("fp")}")'
             ' (effects (font (size 1.27 1.27))))')
    L.append(f'  (property "Datasheet" "https://www.jst-mfg.com/product/pdf/eng/eNH.pdf" (at 0 0 0) (layer "F.Fab")'
             f' (hide yes) (uuid "{u("ds")}") (effects (font (size 1.27 1.27))))')
    L.append('  (attr through_hole)')

    def line(xa, ya, xb, yb, layer, w, tag):
        L.append(f'  (fp_line (start {xa:.3f} {ya:.3f}) (end {xb:.3f} {yb:.3f}) (stroke (width {w}) (type solid))'
                 f' (layer "{layer}") (uuid "{u(tag)}"))')

    def rect(xa, ya, xb, yb, layer, w, tag):
        line(xa, ya, xb, ya, layer, w, tag + "a")
        line(xb, ya, xb, yb, layer, w, tag + "b")
        line(xb, yb, xa, yb, layer, w, tag + "c")
        line(xa, yb, xa, ya, layer, w, tag + "d")

    rect(x1, y1, x2, y2, "F.Fab", 0.1, "fab")
    line(x1, y1 + 1.0, x1 + 1.0, y1, "F.Fab", 0.1, "fabpin1")
    s = 0.11
    rect(x1 - s, y1 - s, x2 + s, y2 + s, "F.SilkS", 0.12, "silk")
    # marca do pino 1 do lado de fora do corpo
    line(x1 - 0.6, y2 + 0.6, x1 - 0.6, y1 - 0.6, "F.SilkS", 0.12, "silkpin1")
    c = 0.5
    rect(x1 - c, y1 - c, x2 + c, y2 + c, "F.CrtYd", 0.05, "crt")
    L.append(f'  (fp_text user "${{REFERENCE}}" (at {a / 2} {(y1 + y2) / 2} 0) (layer "F.Fab") (uuid "{u("reft")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    for i in range(NH_N):
        shape = "roundrect" if i == 0 else "oval"
        rr = " (roundrect_rratio 0.147)" if i == 0 else ""
        L.append(f'  (pad "{i + 1}" thru_hole {shape} (at {i * NH_PITCH:.2f} 0) (size 1.7 2.0) (drill 1.0)'
                 f' (layers "*.Cu" "*.Mask"){rr} (remove_unused_layers no) (uuid "{u(f"pad{i}")}"))')
    L.append(f'  (model "${{KIPRJMOD}}/{PROJ}.3dshapes/{NH_NAME}.step" (offset (xyz 0 0 0)) (scale (xyz 1 1 1))'
             ' (rotate (xyz 0 0 0)))')
    L.append(')')
    d = os.path.join(HW, PROJ + ".pretty")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, NH_NAME + ".kicad_mod"), "w", encoding="utf-8") as f:
        f.write("\n".join(L) + "\n")


def nh_model():
    """Caixa simples com as medidas do catálogo (o eixo y do STEP é o contrário do footprint)."""
    try:
        import cadquery as cq
    except ImportError:
        print("CadQuery indisponível: mantendo o STEP já versionado do JST NH")
        return
    a = NH_PITCH * (NH_N - 1)
    L, D = a + 2 * NH_END, NH_FRONT + NH_BACK
    cx, cy = a / 2, -(NH_FRONT - NH_BACK) / 2     # centro do corpo em coordenadas do STEP
    body = cq.Workplane("XY").box(L, D, NH_H_BODY, centered=(True, True, False)).translate((cx, cy, 0))
    # parede da trava no lado dos 3,5 mm (y > 0 no STEP), até a altura total
    wall = cq.Workplane("XY").box(L, 1.0, NH_H_TOTAL, centered=(True, True, False)).translate(
        (cx, NH_BACK - 0.5, 0))
    m = body.union(wall)
    for i in range(NH_N):
        post = cq.Workplane("XY").box(0.64, 0.64, NH_H_TOTAL - 0.4 + NH_TAIL,
                                      centered=(True, True, False)).translate((i * NH_PITCH, 0, -NH_TAIL))
        m = m.union(post)
    d = os.path.join(HW, PROJ + ".3dshapes")
    os.makedirs(d, exist_ok=True)
    export_step(m, os.path.join(d, NH_NAME + ".step"))


USBC_SRC = "/usr/share/kicad/footprints/Connector_USB.pretty/USB_C_Receptacle_HRO_TYPE-C-31-M-12.kicad_mod"
USBC_NAME = "USB_C_Receptacle_HRO_TYPE-C-31-M-12_Borda"


def usbc_footprint():
    """Cópia do footprint oficial do HRO TYPE-C-31-M-12 sem a serigrafia da frente, que na carrier
    fica para fora da borda (o conector passa 1 mm da borda para o plugue encaixar inteiro)."""
    import re
    t = open(USBC_SRC, encoding="utf-8").read()
    t = t.replace('(footprint "USB_C_Receptacle_HRO_TYPE-C-31-M-12"', f'(footprint "{USBC_NAME}"', 1)

    def keep(m):
        blk = m.group(0)
        if '(layer "F.SilkS")' not in blk:
            return blk
        ys = [float(v) for v in re.findall(r'\((?:start|end) [-\d.]+ ([-\d.]+)\)', blk)]
        return "" if min(ys) > 1.0 else blk
    t = re.sub(r'\n\t\(fp_line\n.*?\n\t\)', keep, t, flags=re.S)
    # a biblioteca do KiCad 9 não traz o STEP deste conector: usa a caixa gerada em usbc_model()
    t = re.sub(r'\(model "[^"]+"', f'(model "${{KIPRJMOD}}/{PROJ}.3dshapes/{USBC_NAME}.step"', t)
    with open(os.path.join(HW, PROJ + ".pretty", USBC_NAME + ".kicad_mod"), "w", encoding="utf-8") as f:
        f.write(t)


def usbc_model():
    """Caixa do receptáculo (8,94 x 7,30 x 3,26 mm, desenho do HRO TYPE-C-31-M-12), boca para a borda."""
    try:
        import cadquery as cq
    except ImportError:
        print("CadQuery indisponível: mantendo o STEP já versionado do USB-C")
        return
    m = (cq.Workplane("XZ").center(0, 1.63).rect(8.94, 3.26).extrude(7.3).translate((0, 3.65, 0))
         .edges("|Y").fillet(1.2))
    m = m.cut(cq.Workplane("XZ").center(0, 1.63).rect(8.34, 2.56).extrude(6.5).translate((0, -3.65 + 6.5, 0))
              .edges("|Y").fillet(0.9))
    d = os.path.join(HW, PROJ + ".3dshapes")
    os.makedirs(d, exist_ok=True)
    export_step(m, os.path.join(d, USBC_NAME + ".step"))


if __name__ == "__main__":
    nh_footprint()
    usbc_footprint()
    if "--sem-3d" not in sys.argv:
        nh_model()
        usbc_model()
    print("footprints gerados")

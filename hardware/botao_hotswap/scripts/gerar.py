#!/usr/bin/env python3
"""Placa por botão com soquete hot-swap MX e duas abas de 2,8 x 0,5 mm (R2-P3.16).

Projeto separado da carrier, gerado só por código (KiCad 9, sem interface gráfica):
  python3 scripts/gerar.py sch           -> footprints, projeto, esquemático (com regras da JLCPCB)
  python3 scripts/gerar.py pcb <netlist> -> botao_hotswap.kicad_pcb
(use scripts/build.sh, que roda tudo e confere ERC/DRC)

Placa redonda de 22 mm, 1,2 mm de espessura, 2 camadas. Chave MX por cima; soquete Kailh
CPG151101S11 (LCSC C2803348) soldado por baixo; duas abas macho de 2,8 x 0,5 mm (tipo "faston 110",
ex.: Keystone 4903 ou TE 735187-2) saindo por baixo, para os terminais de 2,8 mm do chicote.
As abas de 0,8 mm de espessura (de 4,8 mm, "187") NÃO servem: abrem demais o terminal de 2,8 mm.

Medidas do soquete (furos de 3,0 mm em (-3,81; -2,54) e (2,54; -5,08), pads 2,55 x 2,5 mm em
(-7,085; -2,54) e (5,842; -5,08)): as mesmas dos footprints abertos de teclado (ai03/keebio) para o
Kailh MX hot-swap. A fenda da aba (3,1 x 0,9 mm, metalizada) é genérica: confira com o desenho da aba
comprada antes de pedir a placa. Nada aqui foi testado em hardware.
"""
import json
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
PRJDIR = os.path.dirname(HERE)
HWDIR = os.path.dirname(PRJDIR)
sys.path.insert(0, os.path.join(HWDIR, "scripts"))
import gen_schematic as gs  # noqa: E402  (funções de S-expression e as regras da JLCPCB)

PROJ = "botao_hotswap"
TITLE = "Leverless - botão hot-swap MX v1.0"
REV = "1.0"
DATE = "2026-12-09"                  # data própria (a da carrier muda sem mexer nesta placa)
NS = uuid.UUID("3f0c9b0e-7c1d-4b55-9a3e-5d2f8e61a7b4")
DIAM, THICK = 22.0, 1.2
OX, OY = 100.0, 100.0          # centro da placa na folha
FP_SOCKET = "Kailh_MX_Hotswap_CPG151101S11"
FP_TAB = "Aba_2.8x0.5mm_Fenda"
TABS = {"J1": ("SINAL", 0.0, 8.8, 0), "J2": ("GND", 8.8, 1.0, 90)}   # fora do corpo da chave (14 x 14 mm)


def u(s):
    return str(uuid.uuid5(NS, s))


# ------------------------------------------------------------------ footprints
def fp_socket():
    L = [f'(footprint "{FP_SOCKET}"', '  (version 20241229)', '  (generator "gerar.py")', '  (layer "F.Cu")',
         '  (descr "Chave MX com soquete hot-swap Kailh CPG151101S11 por baixo (LCSC C2803348). Furos e pads '
         'dos footprints abertos de teclado (ai03/keebio). Gerado por hardware/botao_hotswap/scripts/gerar.py")',
         '  (tags "Cherry MX Kailh hotswap")']
    L.append(f'  (property "Reference" "REF**" (at 0 -8.6 0) (layer "F.Fab") (uuid "{u("s-ref")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Value" "{FP_SOCKET}" (at 0 8.6 0) (layer "F.Fab") (uuid "{u("s-val")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Footprint" "" (at 0 0 0) (layer "F.Fab") (hide yes) (uuid "{u("s-fp")}")'
             ' (effects (font (size 1.27 1.27))))')
    L.append(f'  (property "Datasheet" "https://www.lcsc.com/product-detail/C2803348.html" (at 0 0 0) (layer "F.Fab")'
             f' (hide yes) (uuid "{u("s-ds")}") (effects (font (size 1.27 1.27))))')
    L.append('  (attr smd)')

    def rect(x1, y1, x2, y2, layer, w, tag):
        L.append(f'  (fp_rect (start {x1} {y1}) (end {x2} {y2}) (stroke (width {w}) (type solid)) (fill no)'
                 f' (layer "{layer}") (uuid "{u(tag)}"))')
    rect(-7.0, -7.0, 7.0, 7.0, "F.Fab", 0.1, "s-fab")          # corpo da chave (14 x 14 mm)
    rect(-7.5, -7.5, 7.5, 7.5, "F.CrtYd", 0.05, "s-crt")
    rect(-8.7, -7.6, 7.4, -0.9, "B.CrtYd", 0.05, "s-bcrt")     # soquete + pads
    rect(-6.0, -7.4, 4.9, -1.2, "B.Fab", 0.1, "s-bfab")
    for n, (x, y, d) in enumerate([(0, 0, 4.0), (-5.08, 0, 1.75), (5.08, 0, 1.75), (-3.81, -2.54, 3.0),
                                   (2.54, -5.08, 3.0)]):
        L.append(f'  (pad "" np_thru_hole circle (at {x} {y}) (size {d} {d}) (drill {d}) (layers "*.Cu" "*.Mask")'
                 f' (uuid "{u(f"s-h{n}")}"))')
    for num, (x, y) in (("1", (-7.085, -2.54)), ("2", (5.842, -5.08))):
        L.append(f'  (pad "{num}" smd roundrect (at {x} {y}) (size 2.55 2.5) (layers "B.Cu" "B.Paste" "B.Mask")'
                 f' (roundrect_rratio 0.1) (uuid "{u("s-p" + num)}"))')
    L.append(')')
    return "\n".join(L) + "\n"


def fp_tab():
    L = [f'(footprint "{FP_TAB}"', '  (version 20241229)', '  (generator "gerar.py")', '  (layer "F.Cu")',
         '  (descr "Aba macho de 2,8 x 0,5 mm (faston 110) de placa: fenda metalizada de 3,1 x 0,9 mm, genérica; '
         'confira com o desenho da aba. Gerado por hardware/botao_hotswap/scripts/gerar.py")',
         '  (tags "faston tab 2.8mm 110")']
    L.append(f'  (property "Reference" "REF**" (at 0 -2.2 0) (layer "F.Fab") (uuid "{u("t-ref")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Value" "{FP_TAB}" (at 0 2.2 0) (layer "F.Fab") (uuid "{u("t-val")}")'
             ' (effects (font (size 1 1) (thickness 0.15))))')
    L.append(f'  (property "Footprint" "" (at 0 0 0) (layer "F.Fab") (hide yes) (uuid "{u("t-fp")}")'
             ' (effects (font (size 1.27 1.27))))')
    L.append(f'  (property "Datasheet" "" (at 0 0 0) (layer "F.Fab") (hide yes) (uuid "{u("t-ds")}")'
             ' (effects (font (size 1.27 1.27))))')
    L.append('  (attr through_hole)')
    for layer, (hx, hy), w, tag in (("F.Fab", (1.4, 0.25), 0.1, "t-fab"), ("F.CrtYd", (2.3, 1.2), 0.05, "t-crt"),
                                    ("B.CrtYd", (2.3, 1.2), 0.05, "t-bcrt")):
        L.append(f'  (fp_rect (start {-hx} {-hy}) (end {hx} {hy}) (stroke (width {w}) (type solid)) (fill no)'
                 f' (layer "{layer}") (uuid "{u(tag)}"))')
    L.append(f'  (pad "1" thru_hole oval (at 0 0) (size 4.0 1.9) (drill oval 3.1 0.9) (layers "*.Cu" "*.Mask")'
             f' (remove_unused_layers no) (uuid "{u("t-p1")}"))')
    L.append(')')
    return "\n".join(L) + "\n"


def write_footprints():
    d = os.path.join(PRJDIR, PROJ + ".pretty")
    os.makedirs(d, exist_ok=True)
    for name, text in ((FP_SOCKET, fp_socket()), (FP_TAB, fp_tab())):
        with open(os.path.join(d, name + ".kicad_mod"), "w", encoding="utf-8") as f:
            f.write(text)


# ------------------------------------------------------------------ esquemático e projeto
PARTS = [  # ref, símbolo, valor, footprint, LCSC, {pino: rede}, posição
    ("SW1", "Switch:SW_Push", "MX_hotswap", f"{PROJ}:{FP_SOCKET}", "C2803348", {"1": "SINAL", "2": "GND"},
     (101.6, 76.2)),
    ("J1", "Connector_Generic:Conn_01x01", "Aba_2.8mm_SINAL", f"{PROJ}:{FP_TAB}", "", {"1": "SINAL"}, (76.2, 101.6)),
    ("J2", "Connector_Generic:Conn_01x01", "Aba_2.8mm_GND", f"{PROJ}:{FP_TAB}", "", {"1": "GND"}, (127.0, 101.6)),
]


def write_schematic():
    root = u("root")
    syms = {}
    for p in PARTS:
        syms.setdefault(p[1], gs.lib_symbol(p[1]))
    fmt = gs.fmt
    out = ['(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0")',
           f'  (uuid "{root}") (paper "A4")',
           f'  (title_block (title "{TITLE}") (date "{DATE}") (rev "{REV}")'
           ' (comment 1 "Chave MX + soquete Kailh por baixo + 2 abas de 2,8 x 0,5 mm (SINAL e GND)")'
           ' (comment 2 "Gerado por hardware/botao_hotswap/scripts/gerar.py - não edite à mão"))',
           "  (lib_symbols"]
    out += [b for (b, _) in syms.values()]
    out.append("  )")
    for ref, sym, val, fp, lcsc, nets, (sx, sy) in PARTS:
        _, pins = syms[sym]
        out.append(f'  (symbol (lib_id "{sym}") (at {fmt(sx)} {fmt(sy)} 0) (unit 1) (exclude_from_sim no)'
                   f' (in_bom yes) (on_board yes) (dnp no) (fields_autoplaced yes) (uuid "{u("sym-" + ref)}")')
        out.append(f'    (property "Reference" "{ref}" (at {fmt(sx)} {fmt(sy - 7.62)} 0) {gs.EFF})')
        out.append(f'    (property "Value" "{val}" (at {fmt(sx)} {fmt(sy - 5.08)} 0) {gs.EFF})')
        out.append(f'    (property "Footprint" "{fp}" (at {fmt(sx)} {fmt(sy)} 0) {gs.EFF_HIDE})')
        out.append(f'    (property "Datasheet" "~" (at {fmt(sx)} {fmt(sy)} 0) {gs.EFF_HIDE})')
        out.append(f'    (property "LCSC" "{lcsc}" (at {fmt(sx)} {fmt(sy)} 0) {gs.EFF_HIDE})')
        for n in pins:
            out.append(f'    (pin "{n}" (uuid "{u(f"pin-{ref}-{n}")}"))')
        out.append(f'    (instances (project "{PROJ}" (path "/{root}" (reference "{ref}") (unit 1))))')
        out.append("  )")
        for n, (px, py, ang) in pins.items():
            x, y = round(sx + px, 4), round(sy - py, 4)
            dx, dy, lang = gs.STUB_DIR[ang]
            x2, y2 = round(x + dx * gs.STUB, 4), round(y + dy * gs.STUB, 4)
            just = {0: "left", 180: "right", 90: "left", 270: "right"}[lang]
            out.append(f'  (wire (pts (xy {fmt(x)} {fmt(y)}) (xy {fmt(x2)} {fmt(y2)})) (stroke (width 0) (type default))'
                       f' (uuid "{u(f"w-{ref}-{n}")}"))')
            out.append(f'  (global_label "{nets[n]}" (shape passive) (at {fmt(x2)} {fmt(y2)} {lang})'
                       f' (fields_autoplaced yes) (effects (font (size 1.27 1.27)) (justify {just}))'
                       f' (uuid "{u(f"gl-{ref}-{n}")}") (property "Intersheetrefs" "${{INTERSHEET_REFS}}"'
                       f' (at {fmt(x2)} {fmt(y2)} 0) {gs.EFF_HIDE}))')
    out.append(f'  (text "Placa redonda de {DIAM:g} mm, {THICK:g} mm de espessura. Abas por baixo: SINAL vai ao borne'
               f' do botão na carrier (pino 1), GND ao pino 2." (exclude_from_sim no) (at 50.8 127 0)'
               f' (effects (font (size 1.524 1.524)) (justify left)) (uuid "{u("note1")}"))')
    out.append('  (sheet_instances (path "/" (page "1")))')
    out.append("  (embedded_fonts no)")
    out.append(")")
    with open(os.path.join(PRJDIR, PROJ + ".kicad_sch"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")


def write_project():
    pro = {
        "board": {"design_settings": {
            "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.25, "silk_line_width": 0.15,
                         "silk_text_size_h": 1.0, "silk_text_size_v": 1.0, "silk_text_thickness": 0.15},
            "rules": {"min_clearance": 0.2, "min_track_width": 0.25, "min_via_diameter": 0.6,
                      "min_through_hole_diameter": 0.3, "min_copper_edge_clearance": 0.3, "min_hole_clearance": 0.25,
                      "min_hole_to_hole": 0.25, "min_silk_clearance": 0.0, "min_text_height": 0.8,
                      "min_text_thickness": 0.08, "solder_mask_to_copper_clearance": 0.0, "min_connection": 0.0,
                      "max_error": 0.005},
            "rule_severities": {"lib_footprint_mismatch": "warning", "lib_footprint_issues": "warning"}}},
        "meta": {"filename": PROJ + ".kicad_pro", "version": 3},
        "pcbnew": {"page_layout_descr_file": ""}, "schematic": {"page_layout_descr_file": ""},
        "text_variables": {},
    }
    with open(os.path.join(PRJDIR, PROJ + ".kicad_pro"), "w") as f:
        json.dump(pro, f, indent=2)
    gs.write_dru(PRJDIR, PROJ)
    with open(os.path.join(PRJDIR, "sym-lib-table"), "w") as f:
        f.write('(sym_lib_table\n  (version 7)\n')
        for lib in ("Switch", "Connector_Generic"):
            f.write(f'  (lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_SYMBOL_DIR}}/{lib}.kicad_sym")'
                    f'(options "")(descr ""))\n')
        f.write(")\n")
    with open(os.path.join(PRJDIR, "fp-lib-table"), "w") as f:
        f.write('(fp_lib_table\n  (version 7)\n')
        f.write(f'  (lib (name "{PROJ}")(type "KiCad")(uri "${{KIPRJMOD}}/{PROJ}.pretty")'
                f'(options "")(descr "Footprints gerados por scripts/gerar.py"))\n')
        f.write(")\n")


# ------------------------------------------------------------------ placa
def build_board(netlist):
    import pcbnew
    sys.path.insert(0, os.path.join(HWDIR, "scripts"))
    import gen_board as gb

    def P(x, y):
        return pcbnew.VECTOR2I(pcbnew.FromMM(OX + x), pcbnew.FromMM(OY + y))

    comps, pinnets = gb.parse_netlist(netlist)
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    ds = board.GetDesignSettings()
    ds.SetBoardThickness(pcbnew.FromMM(THICK))
    ds.SetAuxOrigin(P(0, 0))
    ds.SetGridOrigin(P(0, 0))
    tb = board.GetTitleBlock()
    tb.SetTitle(TITLE)
    tb.SetRevision(REV)
    tb.SetDate(DATE)
    tb.SetComment(0, f"Placa redonda de {DIAM:g} mm, {THICK:g} mm, 2 camadas")
    tb.SetComment(1, "Gerado por hardware/botao_hotswap/scripts/gerar.py")
    nets = {}
    for name in sorted(set(pinnets.values())):
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        nets[name] = ni
    c = pcbnew.PCB_SHAPE(board)
    c.SetShape(pcbnew.SHAPE_T_CIRCLE)
    c.SetCenter(P(0, 0))
    c.SetEnd(P(DIAM / 2, 0))
    c.SetLayer(pcbnew.Edge_Cuts)
    c.SetWidth(pcbnew.FromMM(0.1))
    board.Add(c)
    pos = {"SW1": (0.0, 0.0)}
    pos.update({ref: (x, y) for ref, (_, x, y, _r) in TABS.items()})
    for ref, cinfo in sorted(comps.items()):
        lib, name = cinfo["fp"].split(":")
        fp = pcbnew.FootprintLoad(os.path.join(PRJDIR, PROJ + ".pretty"), name)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        fp.SetReference(ref)
        fp.SetValue(cinfo["value"])
        fp.SetPath(pcbnew.KIID_PATH("/" + cinfo["uuid"]))
        fp.SetPosition(P(*pos[ref]))
        if ref in TABS and TABS[ref][3]:
            fp.SetOrientationDegrees(TABS[ref][3])
        fp.Reference().SetLayer(pcbnew.F_Fab)
        fp.Value().SetVisible(False)
        board.Add(fp)
        for pad in fp.Pads():
            n = pinnets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(nets[n])

    def track(net, pts, w=0.5):
        for a, b in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(board)
            t.SetStart(P(*a))
            t.SetEnd(P(*b))
            t.SetWidth(pcbnew.FromMM(w))
            t.SetLayer(pcbnew.B_Cu)
            t.SetNet(nets[net])
            board.Add(t)
    # trilhas por baixo (lado do soquete), contornando os furos da chave
    track("SINAL", [(-7.085, -2.54), (-7.085, 3.0), (-3.0, 7.5), TABS["J1"][1:3]])
    track("GND", [(5.842, -5.08), TABS["J2"][1:3]])
    for layer, mirror in ((pcbnew.F_SilkS, False), (pcbnew.B_SilkS, True)):
        gb.add_text(board, "SINAL", 0.0, 6.6, size=1.0, layer=layer, thick=0.15, mirror=mirror)
        gb.add_text(board, "GND", 6.9, 1.0, size=1.0, layer=layer, thick=0.15, mirror=mirror, angle=90)
    gb.add_text(board, "MX v1.0", 0.0, -8.9, size=1.0, thick=0.15)
    out = os.path.join(PRJDIR, PROJ + ".kicad_pcb")
    board.SetFileName(out)
    pcbnew.SaveBoard(out, board)
    print("salvo", out)


if __name__ == "__main__":
    if sys.argv[1:2] == ["sch"]:
        write_footprints()
        write_project()
        write_schematic()
        print("esquemático:", len(PARTS), "peças")
    elif sys.argv[1:2] == ["pcb"]:
        build_board(sys.argv[2])
    else:
        sys.exit(__doc__)

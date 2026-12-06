#!/usr/bin/env python3
"""Generate the KiCad 9 project + schematic for the Leverless ESP32-S3 Carrier.

Source of truth for the button -> GPIO -> DevKitC-1 header pin map: ../../docs/pinout.md
(parsed at run time). The map is cross-checked against Espressif's official
ESP32-S3-DevKitC-1 v1.1 header tables (OFFICIAL_J1 / OFFICIAL_J3 below).

Writes (in hardware/):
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
TITLE = "Leverless ESP32-S3 Carrier v1.0"
REV = "1.0"
SYMDIR = "/usr/share/kicad/symbols"
NS = uuid.UUID("6c1f6a52-5b0e-4f0e-9d7c-1e2a3b4c5d6e")

# Espressif ESP32-S3-DevKitC-1 v1.1 user guide, "Header Block" tables (No. -> name)
OFFICIAL_J1 = ["3V3", "3V3", "RST", "4", "5", "6", "7", "15", "16", "17", "18", "8", "3", "46",
               "9", "10", "11", "12", "13", "14", "5V", "G"]
OFFICIAL_J3 = ["G", "TX", "RX", "1", "2", "42", "41", "40", "39", "38", "37", "36", "35", "0",
               "45", "48", "47", "21", "20", "19", "G", "G"]

BUTTON_ORDER = ["UP", "DOWN", "LEFT", "RIGHT", "B1", "B2", "B3", "B4", "R1", "R2", "L1", "L2",
                "S1", "S2", "A1", "L3", "R3"]


def uid(name):
    return str(uuid.uuid5(NS, name))


def parse_pinout():
    """Return list of dicts {name, gpio, hdr, pin} from docs/pinout.md (read-only)."""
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
    assert not missing, f"buttons missing in pinout.md: {missing}"
    out = []
    for b in BUTTON_ORDER:
        r = rows[b]
        table = OFFICIAL_J1 if r["hdr"] == "J1" else OFFICIAL_J3
        official = table[r["pin"] - 1]
        assert official == str(r["gpio"]), (
            f"pinout.md says {b}=GPIO{r['gpio']} on {r['hdr']}-{r['pin']}, Espressif says {official}")
        out.append(r)
    return out


def connectivity():
    """Return (parts, nets) where nets[(ref, pin)] = net name."""
    buttons = parse_pinout()
    nets = {}
    # DevKitC-1 sockets
    for i, n in enumerate(OFFICIAL_J1, 1):
        if n == "3V3":
            nets[("J1", i)] = "+3V3"
        elif n == "G":
            nets[("J1", i)] = "GND"
    for i, n in enumerate(OFFICIAL_J3, 1):
        if n == "G":
            nets[("J3", i)] = "GND"
    assert OFFICIAL_J3[6] == "41" and OFFICIAL_J3[5] == "42"
    nets[("J3", 7)] = "I2C_SDA"   # GPIO41
    nets[("J3", 6)] = "I2C_SCL"   # GPIO42
    # EXP header: 3V3, GND, GPIO41 (SDA), GPIO42 (SCL)
    nets[("J2", 1)] = "+3V3"
    nets[("J2", 2)] = "GND"
    nets[("J2", 3)] = "I2C_SDA"
    nets[("J2", 4)] = "I2C_SCL"
    parts = [
        dict(ref="J1", sym="Connector_Generic:Conn_01x22", value="DevKitC-1_J1_Socket",
             fp="Connector_PinSocket_2.54mm:PinSocket_1x22_P2.54mm_Vertical", npins=22),
        dict(ref="J3", sym="Connector_Generic:Conn_01x22", value="DevKitC-1_J3_Socket",
             fp="Connector_PinSocket_2.54mm:PinSocket_1x22_P2.54mm_Vertical", npins=22),
        dict(ref="J2", sym="Connector_Generic:Conn_01x04", value="EXP_I2C",
             fp="Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical", npins=4),
    ]
    for k, b in enumerate(buttons):
        ref = f"J{10 + k}"
        net = f"BTN_{b['name']}"
        assert ("J1" if b["hdr"] == "J1" else "J3", b["pin"]) not in nets
        nets[(b["hdr"], b["pin"])] = net
        nets[(ref, 1)] = net
        nets[(ref, 2)] = "GND"
        parts.append(dict(ref=ref, sym="Connector_Generic:Conn_01x02", value="JST_XH_2P",
                          fp="Connector_JST:JST_XH_B2B-XH-A_1x02_P2.50mm_Vertical", npins=2,
                          button=b["name"], gpio=b["gpio"]))
    for i in range(1, 5):
        parts.append(dict(ref=f"H{i}", sym="Mechanical:MountingHole", value="MountingHole_M3",
                          fp="MountingHole:MountingHole_3.2mm_M3", npins=0))
    return parts, nets


# ---------------------------------------------------------------- S-expression helpers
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


def lib_symbol(libid):
    lib, name = libid.split(":")
    text = open(os.path.join(SYMDIR, lib + ".kicad_sym"), encoding="utf-8").read()
    start = text.index(f'\t(symbol "{name}"\n')
    block = extract_block(text, start + 1)
    pins = {}
    for m in re.finditer(r'\(pin \w+ \w+\s*\(at ([-\d.]+) ([-\d.]+) (\d+)\)\s*\(length ([\d.]+)\)'
                         r'.*?\(number "([^"]+)"', block, re.S):
        pins[int(m.group(5))] = (float(m.group(1)), float(m.group(2)), int(m.group(3)))
    block = block.replace(f'(symbol "{name}"', f'(symbol "{libid}"', 1)
    return block, pins


def fmt(v):
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


EFF = '(effects (font (size 1.27 1.27)))'
EFF_HIDE = '(effects (font (size 1.27 1.27)) (hide yes))'


def build_schematic(parts, nets):
    root = uid("root-sheet")
    syms = {}
    for p in parts:
        if p["sym"] not in syms:
            syms[p["sym"]] = lib_symbol(p["sym"])
    out = []
    out.append(f'(kicad_sch (version 20250114) (generator "eeschema") (generator_version "9.0")')
    out.append(f'  (uuid "{root}") (paper "A3")')
    out.append(f'  (title_block (title "{TITLE}") (date "2026-12-06") (rev "{REV}")'
               f' (comment 1 "Carrier for ESP32-S3-DevKitC-1 v1.1 (2x 1x22 female sockets, rows 22.86 mm apart)")'
               f' (comment 2 "Pin map: docs/pinout.md. Buttons active-low, internal pull-ups (no resistors)")'
               f' (comment 3 "Generated by hardware/scripts/gen_schematic.py - do not edit by hand"))')
    out.append("  (lib_symbols")
    for libid, (block, _) in syms.items():
        out.append(block)
    out.append("  )")

    # placement on an A3 sheet (all on the 1.27 mm grid)
    place = {"J1": (76.2, 101.6), "J3": (165.1, 101.6), "J2": (165.1, 190.5)}
    btn_parts = [p for p in parts if p["ref"].startswith("J") and p["npins"] == 2]
    for k, p in enumerate(btn_parts):
        col, row = divmod(k, 9)
        place[p["ref"]] = (254.0 + col * 76.2, 50.8 + row * 22.86)
    for i in range(1, 5):
        place[f"H{i}"] = (127.0 + (i - 1) * 20.32, 254.0)

    items = []
    for p in parts:
        ref = p["ref"]
        sx, sy = place[ref]
        block, pins = syms[p["sym"]]
        su = uid("sym-" + ref)
        lines = [f'  (symbol (lib_id "{p["sym"]}") (at {fmt(sx)} {fmt(sy)} 0) (unit 1)'
                 f' (exclude_from_sim no) (in_bom {"no" if ref.startswith("H") else "yes"})'
                 f' (on_board yes) (dnp no) (fields_autoplaced yes) (uuid "{su}")']
        top = max([py for (_, py, _) in pins.values()] + [0])
        lines.append(f'    (property "Reference" "{ref}" (at {fmt(sx)} {fmt(sy - top - 5.08)} 0) {EFF})')
        lines.append(f'    (property "Value" "{p["value"]}" (at {fmt(sx)} {fmt(sy - top - 2.54)} 0) {EFF})')
        lines.append(f'    (property "Footprint" "{p["fp"]}" (at {fmt(sx)} {fmt(sy)} 0) {EFF_HIDE})')
        lines.append(f'    (property "Datasheet" "~" (at {fmt(sx)} {fmt(sy)} 0) {EFF_HIDE})')
        if "button" in p:
            lines.append(f'    (property "Button" "{p["button"]} (GPIO{p["gpio"]})" '
                         f'(at {fmt(sx + 2.54)} {fmt(sy + 5.08)} 0) (effects (font (size 1.27 1.27)) (justify left)))')
        for n in sorted(pins):
            lines.append(f'    (pin "{n}" (uuid "{uid(f"pin-{ref}-{n}")}"))')
        lines.append(f'    (instances (project "{PROJ}" (path "/{root}" (reference "{ref}") (unit 1))))')
        lines.append("  )")
        items.append("\n".join(lines))
        # pins: stub + global label, or no_connect
        for n, (px, py, ang) in sorted(pins.items()):
            assert ang == 0
            x, y = sx + px, sy - py
            net = nets.get((ref, n))
            if net is None:
                items.append(f'  (no_connect (at {fmt(x)} {fmt(y)}) (uuid "{uid(f"nc-{ref}-{n}")}"))')
                continue
            x2 = x - 5.08
            items.append(f'  (wire (pts (xy {fmt(x)} {fmt(y)}) (xy {fmt(x2)} {fmt(y)})) '
                         f'(stroke (width 0) (type default)) (uuid "{uid(f"w-{ref}-{n}")}"))')
            items.append(f'  (global_label "{net}" (shape passive) (at {fmt(x2)} {fmt(y)} 180)'
                         f' (fields_autoplaced yes) (effects (font (size 1.27 1.27)) (justify right))'
                         f' (uuid "{uid(f"gl-{ref}-{n}")}")'
                         f' (property "Intersheetrefs" "${{INTERSHEET_REFS}}" (at {fmt(x2)} {fmt(y)} 0)'
                         f' {EFF_HIDE}))')
    out.extend(items)
    notes = [
        (40.64, 30.48, "ESP32-S3-DevKitC-1 v1.1 plugs into J1 + J3 (female 1x22, 2.54 mm). Rows 22.86 mm apart."),
        (40.64, 35.56, "J1/J3 pin numbers = DevKitC-1 header numbers (pin 1 at antenna end; USB-C at pin 22 end)."),
        (40.64, 40.64, "Buttons: JST-XH 2P, pin 1 = GPIO (active low, internal pull-up), pin 2 = GND."),
        (127.0, 182.88, "EXP: future I2C OLED. 1=3V3 2=GND 3=SDA(GPIO41) 4=SCL(GPIO42)"),
    ]
    for (x, y, t) in notes:
        out.append(f'  (text "{t}" (exclude_from_sim no) (at {fmt(x)} {fmt(y)} 0)'
                   f' (effects (font (size 1.524 1.524)) (justify left)) (uuid "{uid("note-" + t)}"))')
    out.append('  (sheet_instances (path "/" (page "1")))')
    out.append("  (embedded_fonts no)")
    out.append(")")
    with open(os.path.join(HW, PROJ + ".kicad_sch"), "w") as f:
        f.write("\n".join(out) + "\n")


def write_tables():
    with open(os.path.join(HW, "sym-lib-table"), "w") as f:
        f.write('(sym_lib_table\n  (version 7)\n')
        for lib in ("Connector_Generic", "Mechanical"):
            f.write(f'  (lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_SYMBOL_DIR}}/{lib}.kicad_sym")'
                    f'(options "")(descr ""))\n')
        f.write(")\n")
    with open(os.path.join(HW, "fp-lib-table"), "w") as f:
        f.write('(fp_lib_table\n  (version 7)\n')
        for lib in ("Connector_PinSocket_2.54mm", "Connector_PinHeader_2.54mm", "Connector_JST", "MountingHole"):
            f.write(f'  (lib (name "{lib}")(type "KiCad")(uri "${{KICAD9_FOOTPRINT_DIR}}/{lib}.pretty")'
                    f'(options "")(descr ""))\n')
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
                "track_widths": [0.0, 0.25, 0.6],
                "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3}],
                "rule_severities": {"lib_footprint_mismatch": "warning", "lib_footprint_issues": "warning"},
            },
        },
        "net_settings": {
            "classes": [nc("Default", 0.25), nc("Power", 0.6)],
            "meta": {"version": 4},
            "netclass_patterns": [{"netclass": "Power", "pattern": "+3V3"},
                                  {"netclass": "Power", "pattern": "GND"}],
        },
        "meta": {"filename": PROJ + ".kicad_pro", "version": 3},
        "pcbnew": {"page_layout_descr_file": ""},
        "schematic": {"page_layout_descr_file": ""},
        "text_variables": {},
    }
    with open(os.path.join(HW, PROJ + ".kicad_pro"), "w") as f:
        json.dump(pro, f, indent=2)


if __name__ == "__main__":
    parts, nets = connectivity()
    write_tables()
    write_project()
    build_schematic(parts, nets)
    print(f"schematic: {len(parts)} parts, {len(set(nets.values()))} nets")

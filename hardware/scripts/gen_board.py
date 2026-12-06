#!/usr/bin/env python3
"""Build leverless_carrier.kicad_pcb from the schematic netlist (pcbnew API).

Usage: python3 gen_board.py <netlist.net>
  (netlist from: kicad-cli sch export netlist --format kicadsexpr)

Board: 2 layers, 100 x 75 mm, GND pour on both layers, 4x M3 holes.
ESP32-S3-DevKitC-1 v1.1 header geometry from Espressif's dimension drawing
DXF_ESP32-S3-DevKitC-1_V1.1_20220429: PCB 25.40 x 62.865 mm, header pins at x = 1.27 / 24.13 mm
(rows 22.86 mm apart), pin 22 (USB end) 7.96 mm and pin 1 61.30 mm from the USB-end edge.
Signals are routed by a small grid A* router (scripts/router.py) - no autorouter needed.
"""
import os
import re
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from router import Router  # noqa: E402

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PROJ = "leverless_carrier"
FPDIR = "/usr/share/kicad/footprints"
TITLE = "Leverless ESP32-S3 Carrier v1.0"

W, H = 100.0, 75.0          # board size (mm)
OX, OY = 100.0, 100.0       # board origin on the sheet
CORNER_R = 3.0
HOLES = [(4.0, 4.0), (96.0, 4.0), (4.0, 71.0), (96.0, 71.0)]

# DevKitC-1 placement: USB end overhangs the bottom edge by 1 mm so the USB-C plugs clear the carrier
DK_W, DK_L, DK_OVERHANG = 25.4, 62.865, 1.0
DK_X0 = W / 2 - DK_W / 2                     # devkit left edge (local x)
DK_EDGE = H + DK_OVERHANG                    # devkit USB-end edge (local y)
J1_X, J3_X = DK_X0 + 1.27, DK_X0 + 24.13
PIN1_Y = DK_EDGE - 61.30                     # J1-1 / J3-1 (antenna end)
DK_TOP = DK_EDGE - DK_L

GRID = 0.254
GX0 = J1_X % GRID
GY0 = PIN1_Y % GRID


def snap(v, o):
    return o + round((v - o) / GRID) * GRID


# Button connector placement: pad 1 position (local mm). Groups: directional (left top),
# meta S1/S2/A1 (left bottom), action B1-B4/R1/R2/L1/L2 (right), L3/R3 + EXP (right top).
L1C, L2C = 13.75, 27.75
R1C, R2C, R3C = 68.75, 78.75, 88.75
BTN_POS = {
    "UP": (L1C, 20), "DOWN": (L2C, 20), "LEFT": (L1C, 32), "RIGHT": (L2C, 32),
    "S1": (L1C, 46), "S2": (L2C, 46), "A1": (L1C, 58),
    "L3": (R1C, 18), "R3": (R2C, 18),
    "B3": (R1C, 31), "B4": (R2C, 31), "R1": (R3C, 31),
    "B1": (R1C, 43), "B2": (R2C, 43), "R2": (R3C, 43),
    "L1": (R1C, 55), "L2": (R2C, 55),
}
EXP_POS = (89.0, 15.5)    # pin 1, header vertical (pins go +y)
ANT_KEEPOUT = (DK_X0 + 3.2, DK_TOP - 2.0, DK_X0 + DK_W - 3.2, DK_TOP + 8.5)


def mm(v):
    return pcbnew.FromMM(v)


def P(x, y):
    return pcbnew.VECTOR2I(mm(OX + x), mm(OY + y))


def parse_netlist(path):
    txt = open(path).read()
    comps = {}
    for m in re.finditer(r'\(comp \(ref "([^"]+)"\)(.*?)\(tstamps "([^"]+)"\)', txt, re.S):
        body = m.group(2)
        val = re.search(r'\(value "([^"]*)"\)', body).group(1)
        fp = re.search(r'\(footprint "([^"]*)"\)', body).group(1)
        btn = re.search(r'\(field \(name "Button"\) "([^"]*)"\)', body)
        comps[m.group(1)] = dict(value=val, fp=fp, uuid=m.group(3), button=btn.group(1) if btn else None)
    nets = {}
    for m in re.finditer(r'\(net \(code "\d+"\) \(name "([^"]+)"\)(.*?)\)\)\s*(?=\(net|\)\s*\)\s*$)', txt, re.S):
        for n in re.finditer(r'\(node \(ref "([^"]+)"\) \(pin "([^"]+)"\)', m.group(2)):
            nets[(n.group(1), n.group(2))] = m.group(1)
    return comps, nets


def add_text(board, text, x, y, size=1.0, layer=pcbnew.F_SilkS, thick=0.15, just=0, angle=0, mirror=False):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(text)
    t.SetPosition(P(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(thick))
    t.SetHorizJustify({0: pcbnew.GR_TEXT_H_ALIGN_CENTER, -1: pcbnew.GR_TEXT_H_ALIGN_LEFT,
                       1: pcbnew.GR_TEXT_H_ALIGN_RIGHT}[just])
    if angle:
        t.SetTextAngleDegrees(angle)
    if mirror:
        t.SetMirrored(True)
    board.Add(t)
    return t


def add_line(board, x1, y1, x2, y2, layer, w):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(P(x1, y1))
    s.SetEnd(P(x2, y2))
    s.SetLayer(layer)
    s.SetWidth(mm(w))
    board.Add(s)


def add_arc(board, sx, sy, mx, my, ex, ey, layer, w):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_ARC)
    s.SetArcGeometry(P(sx, sy), P(mx, my), P(ex, ey))
    s.SetLayer(layer)
    s.SetWidth(mm(w))
    board.Add(s)


def outline(board):
    r = CORNER_R
    e = pcbnew.Edge_Cuts
    add_line(board, r, 0, W - r, 0, e, 0.1)
    add_line(board, W, r, W, H - r, e, 0.1)
    add_line(board, W - r, H, r, H, e, 0.1)
    add_line(board, 0, H - r, 0, r, e, 0.1)
    k = r * (1 - 0.70710678)
    add_arc(board, W - r, 0, W - k, k, W, r, e, 0.1)
    add_arc(board, W, H - r, W - k, H - k, W - r, H, e, 0.1)
    add_arc(board, r, H, k, H - k, 0, H - r, e, 0.1)
    add_arc(board, 0, r, k, k, r, 0, e, 0.1)


def load_fp(libid):
    lib, name = libid.split(":")
    fp = pcbnew.FootprintLoad(os.path.join(FPDIR, lib + ".pretty"), name)
    assert fp, libid
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


def main(netlist):
    comps, pinnets = parse_netlist(netlist)
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    ds = board.GetDesignSettings()
    ds.m_TrackMinWidth = mm(0.25)
    ds.m_MinClearance = mm(0.2)
    ds.m_ViasMinSize = mm(0.6)
    ds.m_MinThroughDrill = mm(0.3)
    ds.m_CopperEdgeClearance = mm(0.3)
    ds.SetAuxOrigin(P(0, H))      # drill/place origin = bottom-left board corner (JLCPCB CPL)
    ds.SetGridOrigin(P(0, H))
    tb = board.GetTitleBlock()
    tb.SetTitle(TITLE)
    tb.SetRevision("1.0")
    tb.SetDate("2026-12-06")
    tb.SetComment(0, "ESP32-S3-DevKitC-1 v1.1 carrier, 2 layers, 100 x 75 mm")
    tb.SetComment(1, "Generated by hardware/scripts/gen_board.py")

    netinfo = {}
    for name in sorted(set(pinnets.values())):
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni

    outline(board)

    # ------------------------------------------------------------ footprints
    pos = {"J1": (J1_X, PIN1_Y), "J3": (J3_X, PIN1_Y), "J2": (snap(EXP_POS[0], GX0), snap(EXP_POS[1], GY0))}
    for i, (hx, hy) in enumerate(HOLES, 1):
        pos[f"H{i}"] = (hx, hy)
    labels = []
    for ref, c in comps.items():
        if c["button"]:
            name = c["button"].split()[0]
            x, y = BTN_POS[name]
            pos[ref] = (snap(x, GX0), snap(y, GY0))
            labels.append((ref, c["button"]))
    fps = {}
    for ref, c in sorted(comps.items()):
        fp = load_fp(c["fp"])
        fp.SetReference(ref)
        fp.SetValue(c["value"])
        fp.SetPath(pcbnew.KIID_PATH("/" + c["uuid"]))
        x, y = pos[ref]
        fp.SetPosition(P(x, y))
        board.Add(fp)
        fps[ref] = fp
        for pad in fp.Pads():
            n = pinnets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(netinfo[n])
        if c["button"]:
            # silk shows the button name; designator goes to the fab layer
            fp.Reference().SetLayer(pcbnew.F_Fab)
            fp.Reference().SetPosition(P(x + 1.25, y + 2.0))
            fp.Reference().SetTextSize(pcbnew.VECTOR2I(mm(0.8), mm(0.8)))
            fp.Reference().SetTextThickness(mm(0.12))
        if ref in ("J1", "J3"):
            fp.Reference().SetPosition(P(x, y - 2.9))
        if ref.startswith("H"):
            fp.Reference().SetVisible(False)
        if ref == "J2":
            fp.Reference().SetVisible(False)
            fp.Value().SetVisible(False)

    # button labels (name + GPIO), centred above each connector
    for ref, txt in labels:
        x, y = pos[ref]
        name, gpio = txt.split()
        add_text(board, f"{name} {gpio.strip('()').replace('GPIO', 'IO')}", x + 1.25, y - 4.05, size=1.0, thick=0.16)

    # EXP labels
    ex, ey = pos["J2"]
    add_text(board, "EXP", ex, ey - 3.0, size=1.0, thick=0.16)
    for i, t in enumerate(["3V3", "GND", "SDA", "SCL"]):
        add_text(board, t, ex + 1.9, ey + i * 2.54, size=0.8, thick=0.12, just=-1)

    # board title and DevKit placement aids
    add_text(board, TITLE, W / 2, 5.0, size=1.5, thick=0.25)
    cx = W / 2
    add_text(board, "ESP32-S3-DevKitC-1", cx, 40.0, size=1.0, thick=0.15)
    add_text(board, "v1.1, antenna up", cx, 42.5, size=0.9, thick=0.14)
    add_text(board, "USB-C ports", cx, 66.0, size=1.0, thick=0.15)
    add_text(board, "this edge", cx, 68.0, size=1.0, thick=0.15)
    for dx in (-3, 3):  # arrows towards the USB edge
        add_line(board, cx + dx, 69.5, cx + dx, 72.5, pcbnew.F_SilkS, 0.2)
        add_line(board, cx + dx, 72.5, cx + dx - 0.8, 71.6, pcbnew.F_SilkS, 0.2)
        add_line(board, cx + dx, 72.5, cx + dx + 0.8, 71.6, pcbnew.F_SilkS, 0.2)
    add_text(board, "DIRECTIONS", (L1C + L2C) / 2 + 1.25, 10.5, size=1.0, thick=0.15)
    add_text(board, "SYSTEM", (L1C + L2C) / 2 + 1.25, 39.0, size=1.0, thick=0.15)
    add_text(board, "ACTION", (R1C + R3C) / 2 + 1.25, 24.0, size=1.0, thick=0.15)
    add_text(board, "pin 1 = signal, pin 2 = GND", (L1C + L2C) / 2 + 1.25, 66.5, size=0.8, thick=0.12)
    add_text(board, "pin 1 = signal, pin 2 = GND", (R1C + R3C) / 2 + 1.25, 63.0, size=0.8, thick=0.12)
    # DevKit outline on F.Fab (USB end past the edge, informative only)
    f = pcbnew.F_Fab
    add_line(board, DK_X0, DK_TOP, DK_X0 + DK_W, DK_TOP, f, 0.1)
    add_line(board, DK_X0 + DK_W, DK_TOP, DK_X0 + DK_W, DK_EDGE, f, 0.1)
    add_line(board, DK_X0 + DK_W, DK_EDGE, DK_X0, DK_EDGE, f, 0.1)
    add_line(board, DK_X0, DK_EDGE, DK_X0, DK_TOP, f, 0.1)
    add_text(board, "DevKitC-1 outline", cx, DK_TOP + 1.5, size=1.0, layer=f, thick=0.15)
    # back side
    add_text(board, TITLE, W / 2, H - 4.0, size=1.5, thick=0.25, layer=pcbnew.B_SilkS, mirror=True)

    # ------------------------------------------------------------ antenna keepout (rule area)
    ka = pcbnew.ZONE(board)
    ka.SetIsRuleArea(True)
    ka.SetDoNotAllowTracks(True)
    ka.SetDoNotAllowVias(True)
    ka.SetDoNotAllowCopperPour(True)
    ka.SetDoNotAllowPads(False)
    ka.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    ls.AddLayer(pcbnew.F_Cu)
    ls.AddLayer(pcbnew.B_Cu)
    ka.SetLayerSet(ls)
    ka.SetZoneName("ANTENNA_KEEPOUT")
    o = ka.Outline()
    o.NewOutline()
    x1, y1, x2, y2 = ANT_KEEPOUT
    for (x, y) in ((x1, y1), (x2, y1), (x2, y2), (x1, y2)):
        o.Append(mm(OX + x), mm(OY + y))
    board.Add(ka)

    # ------------------------------------------------------------ routing
    rt = Router(W, H, GRID, GX0, GY0, edge_clear=0.6)
    for (hx, hy) in HOLES:
        rt.add_circle(hx, hy, 1.6 + 0.4, None, both=True)
    rt.add_rect(*ANT_KEEPOUT, None)
    pads_by_net = {}
    for ref, fp in fps.items():
        for pad in fp.Pads():
            c = pad.GetPosition()
            x, y = pcbnew.ToMM(c.x) - OX, pcbnew.ToMM(c.y) - OY
            sz = pad.GetSize(pcbnew.F_Cu)
            sx, sy = pcbnew.ToMM(sz.x), pcbnew.ToMM(sz.y)
            shape = pad.GetShape(pcbnew.F_Cu)
            net = pad.GetNetname() or None
            if shape == pcbnew.PAD_SHAPE_CIRCLE:
                rr = sx / 2
            elif shape == pcbnew.PAD_SHAPE_OVAL:
                rr = min(sx, sy) / 2
            else:
                rr = 0.0
            if pad.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                continue
            rt.add_pad(x, y, sx / 2, sy / 2, rr, net)
            if net:
                pads_by_net.setdefault(net, []).append((ref, pad.GetNumber(), x, y))

    def padxy(ref, num):
        for (r, n, x, y) in sum(pads_by_net.values(), []):
            if r == ref and n == num:
                return (x, y)
        raise KeyError((ref, num))

    jobs = [("+3V3", "J1", "2", "J1", "1", 0.6), ("+3V3", "J1", "1", "J2", "1", 0.6)]
    jobs += [("I2C_SDA", "J3", "7", "J2", "3", 0.25), ("I2C_SCL", "J3", "6", "J2", "4", 0.25)]
    sig = sorted((n for n in pads_by_net if n.startswith("BTN_")),
                 key=lambda n: abs(pads_by_net[n][0][2] - pads_by_net[n][1][2]))
    for n in sig:
        (r1, n1, *_), (r2, n2, *_) = pads_by_net[n]
        if r2 in ("J1", "J3"):
            r1, n1, r2, n2 = r2, n2, r1, n1
        jobs.append((n, r1, n1, r2, n2, 0.25))
    failed = []
    for (net, r1, n1, r2, n2, w) in jobs:
        a, b = padxy(r1, n1), padxy(r2, n2)
        segs = rt.route(net, a, b, w)
        if segs is None:
            failed.append(net)
            continue
        for s in segs:
            if s[0] == "via":
                _, x, y = s
                v = pcbnew.PCB_VIA(board)
                v.SetPosition(P(x, y))
                v.SetViaType(pcbnew.VIATYPE_THROUGH)
                v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
                v.SetWidth(mm(0.6))
                v.SetDrill(mm(0.3))
                v.SetNet(netinfo[net])
                board.Add(v)
            else:
                _, layer, x1, y1, x2, y2 = s
                t = pcbnew.PCB_TRACK(board)
                t.SetStart(P(x1, y1))
                t.SetEnd(P(x2, y2))
                t.SetWidth(mm(w))
                t.SetLayer(pcbnew.F_Cu if layer == 0 else pcbnew.B_Cu)
                t.SetNet(netinfo[net])
                board.Add(t)
    if failed:
        print("ROUTING FAILED:", failed)
    print("router stats:", rt.stats())

    # ------------------------------------------------------------ GND stitching vias
    courtyards = []
    for ref, fp in fps.items():
        if ref.startswith("H"):
            continue
        bbs = [g.GetBoundingBox() for g in fp.GraphicalItems() if g.GetLayer() == pcbnew.F_CrtYd]
        courtyards.append((min(pcbnew.ToMM(b.GetX()) for b in bbs) - OX, min(pcbnew.ToMM(b.GetY()) for b in bbs) - OY,
                           max(pcbnew.ToMM(b.GetRight()) for b in bbs) - OX,
                           max(pcbnew.ToMM(b.GetBottom()) for b in bbs) - OY))
    textboxes = []
    for d in board.GetDrawings():
        if d.GetClass() == "PCB_TEXT" and d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            bb = d.GetBoundingBox()
            textboxes.append((pcbnew.ToMM(bb.GetX()) - OX, pcbnew.ToMM(bb.GetY()) - OY,
                              pcbnew.ToMM(bb.GetRight()) - OX, pcbnew.ToMM(bb.GetBottom()) - OY))
    nst = 0
    step = 7.62
    yy = 2.54
    while yy < H:
        xx = 2.54
        while xx < W:
            x, y = snap(xx, GX0), snap(yy, GY0)
            ok = 2.0 < x < W - 2.0 and 2.0 < y < H - 2.0
            ok = ok and all((x - hx) ** 2 + (y - hy) ** 2 > 4.5 ** 2 for hx, hy in HOLES)
            ok = ok and not any(c[0] - 0.4 < x < c[2] + 0.4 and c[1] - 0.4 < y < c[3] + 0.4 for c in courtyards)
            ok = ok and not any(c[0] - 0.8 < x < c[2] + 0.8 and c[1] - 0.8 < y < c[3] + 0.8 for c in textboxes)
            x1, y1, x2, y2 = ANT_KEEPOUT
            ok = ok and not (x1 - 1 < x < x2 + 1 and y1 - 1 < y < y2 + 1)
            if ok and rt.via_ok("__stitch__", x, y, extra=0.15):
                v = pcbnew.PCB_VIA(board)
                v.SetPosition(P(x, y))
                v.SetViaType(pcbnew.VIATYPE_THROUGH)
                v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
                v.SetWidth(mm(0.6))
                v.SetDrill(mm(0.3))
                v.SetNet(netinfo["GND"])
                board.Add(v)
                rt.add_circle(x, y, 0.3, "GND", both=True)
                nst += 1
            xx += step
        yy += step
    print("stitching vias:", nst)

    # ------------------------------------------------------------ GND pours, both layers
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(netinfo["GND"])
        z.SetZoneName("GND_" + ("F" if layer == pcbnew.F_Cu else "B"))
        z.SetLocalClearance(mm(0.3))
        z.SetMinThickness(mm(0.25))
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        z.SetAssignedPriority(0)
        o = z.Outline()
        o.NewOutline()
        for (x, y) in ((0, 0), (W, 0), (W, H), (0, H)):
            o.Append(mm(OX + x), mm(OY + y))
        board.Add(z)
    out = os.path.join(HW, PROJ + ".kicad_pcb")
    board.SetFileName(out)
    pcbnew.SaveBoard(out, board)
    # fill the pours on a freshly loaded board (filling a BOARD() built in memory crashes pcbnew 9)
    board = pcbnew.LoadBoard(out)
    board.BuildConnectivity()
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    pcbnew.SaveBoard(out, board)
    print("saved", out, "failed:", failed)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))

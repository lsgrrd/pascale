"""Builds the board from design.py with KiCad's pcbnew: placement, routing, GND pours, silkscreen."""
import json
import pathlib
import subprocess
import uuid

import pcbnew

import design as D
from router import Router, VIA_D
from sexpr import find, find_all, parse

ROOT = pathlib.Path(__file__).resolve().parents[1]
FPLIB = pathlib.Path("/app/extensions/Library/footprints")  # KiCad flatpak
F, B = pcbnew.F_Cu, pcbnew.B_Cu


def mm(v):
    return pcbnew.FromMM(float(v))


def pt(x, y):
    return pcbnew.VECTOR2I(mm(x), mm(y))


def uid(seed):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "ramsden-tht/" + seed))


def schematic_nets():
    """{(ref, pin): net} from the schematic, so the board matches it exactly."""
    out = ROOT / "tools" / "_netlist.net"
    subprocess.run(["kicad-cli", "sch", "export", "netlist", "--format", "kicadsexpr", "-o", str(out),
                    str(ROOT / f"{D.NAME}.kicad_sch")], check=True, capture_output=True)
    nets = {}
    for n in find_all(find(parse(out.read_text(encoding="utf8")), "nets"), "net"):
        for node in find_all(n, "node"):
            nets[(str(find(node, "ref")[1]), str(find(node, "pin")[1]))] = str(find(n, "name")[1])
    return nets


def write_project():
    def cls(name, clearance, width, priority):
        return {"name": name, "clearance": clearance, "track_width": width, "via_diameter": VIA_D, "via_drill": 0.4,
                "wire_width": 6, "bus_width": 12, "line_style": 0, "priority": priority,
                "schematic_color": "rgba(0, 0, 0, 0.000)", "pcb_color": "rgba(0, 0, 0, 0.000)",
                "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                "microvia_diameter": 0.3, "microvia_drill": 0.1}
    pro = {
        "board": {"design_settings": {
            "defaults": {"board_outline_line_width": 0.1, "silk_line_width": 0.12},
            "rules": {"min_clearance": 0.2, "min_track_width": 0.2, "min_via_annular_width": 0.15, "min_via_diameter": 0.6,
                      "min_through_hole_diameter": 0.3, "min_hole_clearance": 0.25, "min_hole_to_hole": 0.25,
                      "min_copper_edge_clearance": 0.4, "min_silk_clearance": 0.0, "min_text_height": 0.6,
                      "min_text_thickness": 0.1},
            "rule_severities": {"lib_footprint_issues": "ignore", "lib_footprint_mismatch": "ignore"}}},
        "boards": [], "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": f"{D.NAME}.kicad_pro", "version": 3},
        "net_settings": {"classes": [cls("Default", 0.2, D.SIGNAL, 2147483647)], "meta": {"version": 4},
                         "netclass_patterns": []},
        "pcbnew": {"page_layout_descr_file": ""}, "sheets": [[uid("root"), "Root"]], "text_variables": {},
    }
    (ROOT / f"{D.NAME}.kicad_pro").write_text(json.dumps(pro, indent=2))


def build():
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    tb = board.GetTitleBlock()
    tb.SetTitle(D.TITLE)
    tb.SetRevision("1.0")
    nets, fps, sch_nets = {}, {}, schematic_nets()

    def net(name):
        if name not in nets:
            nets[name] = pcbnew.NETINFO_ITEM(board, name)
            board.Add(nets[name])
        return nets[name]

    def text(s, x, y, size, layer, rot=0):
        t = pcbnew.PCB_TEXT(board)
        t.SetText(s)
        t.SetPosition(pt(x, y))
        t.SetLayer({"F": pcbnew.F_SilkS, "B": pcbnew.B_SilkS}[layer])
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        t.SetTextThickness(mm(max(0.1, size * 0.15)))
        t.SetTextAngleDegrees(rot)
        t.SetMirrored(layer == "B")
        board.Add(t)

    for ref, p in D.PARTS.items():
        lib, name = p["fp"].split(":")
        fp = pcbnew.FootprintLoad(str(ROOT / "lib/pascale.pretty" if lib == "pascale" else FPLIB / f"{lib}.pretty"), name)
        fp.SetFPID(pcbnew.LIB_ID(lib, name))
        fp.SetReference(ref)
        fp.SetValue(p["value"])
        x, y, rot = p["at"]
        fp.SetPosition(pt(x, y))
        fp.SetOrientationDegrees(rot)
        fp.SetPath(pcbnew.KIID_PATH("/" + uid("sym/" + ref)))
        fp.SetSheetname("Root")
        fp.SetSheetfile(f"{D.NAME}.kicad_sch")
        fp.SetExcludedFromBOM(not p["buy"])
        fp.SetField("Compra", p["buy"] or "")
        fp.GetField("Compra").SetVisible(False)
        for it in (fp.Reference(), fp.Value()):
            it.SetLayer(pcbnew.F_Fab)
        for it in list(fp.GraphicalItems()):  # the cathode band is enough, the "K" lands on other pads
            if isinstance(it, pcbnew.PCB_TEXT) and it.GetText() == "K":
                fp.Remove(it)
        board.Add(fp)
        for pad in fp.Pads():
            n = sch_nets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(net(n))
        fps[ref] = fp

    # ---- Silkscreen for hand soldering: value printed on each part, pin names on each connector ----
    def centre(ref):
        pads = [p.GetPosition() for p in fps[ref].Pads()]
        return (sum(p.x for p in pads) / len(pads) / 1e6, sum(p.y for p in pads) / len(pads) / 1e6)

    for ref, p in D.PARTS.items():
        x, y = centre(ref) if p["pins"] else (0, 0)
        if ref[0] == "R":
            text(f"{ref} {p['value']}", x, y, 0.8, "F", p["at"][2])
        elif ref in ("D1", "D2"):
            text(ref, x, y, 0.9, "F", 90)
            text(p["value"], x - 1.95 if ref == "D1" else x + 2.1, y, 0.7, "F", 90)
        elif ref in ("D3", "D4"):
            text(f"{ref} {p['value']}", x, y + 1.95, 0.7, "F")
    for i, (name, x, y, _) in enumerate(D.LEDS):
        text(f"D{5 + i} {name}", x + (5.6 if x < 145 else -5.6), y, 0.8, "F")
    for s, x, y in [("C1 100uF", 161.75, 119.1), ("C2 100nF", 117.5, 110.1), ("C3 10uF", 122.6, 118.6), ("C4 10nF", 171, 127.4),
                    ("Q1 2N3904", 143.8, 134.5), ("BZ1", 106.5, 112.5), ("JP1", 171.5, 109.2)]:
        text(s, x, y, 0.8, "F", 90 if s.startswith("C3") else 0)
    text("3V3", 169.4, 111.6, 0.6, "F", 90)
    text("SYS", 169.4, 116.7, 0.6, "F", 90)
    for ref, (title, labels) in D.PIN_LABELS.items():
        pads = sorted((int(p.GetNumber()), p.GetPosition().x / 1e6, p.GetPosition().y / 1e6) for p in fps[ref].Pads())
        mid = (pads[0][1] + pads[-1][1]) / 2
        top = pads[0][2] - 2.35
        text(f"{ref} {title}", mid, top - 2.4, 0.9, "F")
        for (_, x, _), lab in zip(pads, labels):
            if lab:
                text(lab, x, top - 0.95, 0.6, "F")
    for s, x, y, size, layer, rot in D.TEXTS:
        text(s, x, y, size, layer, rot)

    # ---- Outline, 2 mm corner radius ----
    x0, y0, x1, y1 = D.BOARD
    r = 2.0
    shape = pcbnew.PCB_SHAPE(board)
    shape.SetLayer(pcbnew.Edge_Cuts)

    def edge(kind, *pts):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(kind)
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        if kind == pcbnew.SHAPE_T_ARC:
            s.SetArcGeometry(*[pt(*p) for p in pts])
        else:
            s.SetStart(pt(*pts[0]))
            s.SetEnd(pt(*pts[1]))
        board.Add(s)
    k = r * (1 - 0.70710678)
    SEG, ARC = pcbnew.SHAPE_T_SEGMENT, pcbnew.SHAPE_T_ARC
    edge(SEG, (x0 + r, y0), (x1 - r, y0))
    edge(SEG, (x1, y0 + r), (x1, y1 - r))
    edge(SEG, (x1 - r, y1), (x0 + r, y1))
    edge(SEG, (x0, y1 - r), (x0, y0 + r))
    edge(ARC, (x1 - r, y0), (x1 - k, y0 + k), (x1, y0 + r))
    edge(ARC, (x1, y1 - r), (x1 - k, y1 - k), (x1 - r, y1))
    edge(ARC, (x0 + r, y1), (x0 + k, y1 - k), (x0, y1 - r))
    edge(ARC, (x0, y0 + r), (x0 + k, y0 + k), (x0 + r, y0))

    # ---- Tracks (GND goes through the pours) ----
    pads, want, joined = [], {}, set()
    for ref, fp in fps.items():
        for p in fp.Pads():
            if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
                continue
            c, bb, n = p.GetPosition(), p.GetBoundingBox(), p.GetNetname()
            pads.append((n, c.x / 1e6, c.y / 1e6, bb.GetWidth() / 1e6, bb.GetHeight() / 1e6))
            if n in ("", "GND") or n.startswith("unconnected"):
                continue
            # Same net inside the LilyGo module: one pin is enough (27 and 26 of 3V3, 13 of VSYS)
            if ref == "U1" and p.GetNumber() in ("26", "27", "13"):
                continue
            want.setdefault(n, []).append((c.x / 1e6, c.y / 1e6))
    holes = [(x, y, 6.4) for x, y in D.HOLES.values()]
    widths = {("/" + n if n not in D.POWER_NETS else n): w for n, w in D.WIDTHS.items()}
    rt = Router(D.BOARD, pads, holes, quiet=D.NO_POUR, welcome=("/TP", "/TOUCH"))
    tracks, vias = rt.route({n: p for n, p in want.items() if len(p) > 1}, widths, D.SIGNAL)
    for n, layer, w, a, b in tracks:
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(pt(*a))
        t.SetEnd(pt(*b))
        t.SetWidth(mm(w))
        t.SetLayer((F, B)[layer])
        t.SetNet(net(n))
        board.Add(t)
    for n, x, y in vias:
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pt(x, y))
        v.SetWidth(mm(VIA_D))
        v.SetDrill(mm(0.4))
        v.SetNet(net(n))
        board.Add(v)
    print(f"{len(tracks)} segments, {len(vias)} vias")

    # ---- GND pours, with copper-free areas ----
    def area(rect, layers):
        z = pcbnew.ZONE(board)
        ol = z.Outline()
        ol.NewOutline()
        a, b, c, d = rect
        for x, y in [(a, b), (c, b), (c, d), (a, d)]:
            ol.Append(mm(x), mm(y))
        ls = pcbnew.LSET()
        for l in layers:
            ls.AddLayer(l)
        z.SetLayerSet(ls)
        return z
    for rect in D.NO_POUR:
        z = area(rect, (F, B))
        z.SetIsRuleArea(True)
        z.SetDoNotAllowZoneFills(True)
        for fn in (z.SetDoNotAllowTracks, z.SetDoNotAllowVias, z.SetDoNotAllowPads, z.SetDoNotAllowFootprints):
            fn(False)
        board.Add(z)
    for layer in (F, B):
        z = area((x0, y0, x1, y1), (layer,))
        z.SetNet(net("GND"))
        z.SetLocalClearance(mm(0.4))
        z.SetMinThickness(mm(0.3))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(mm(0.5))
        z.SetThermalReliefSpokeWidth(mm(0.6))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    board.Save(str(ROOT / f"{D.NAME}.kicad_pcb"))


if __name__ == "__main__":
    build()
    write_project()

"""Builds ramsden_carrier.kicad_pcb from design.py with KiCad's pcbnew (run with KiCad's python)."""
import os, json
import pathlib
import sys
import uuid

import subprocess

import pcbnew

import design as D
from sexpr import find, find_all, parse
from layout import PLACE, ROUTES, VIAS, TEXTS

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROJECT = "ramsden_carrier"
KICAD = pathlib.Path(os.environ.get("KICAD_DIR", pathlib.Path.home() / "AppData/Local/Programs/KiCad/10.0"))
FPLIB = KICAD / "share/kicad/footprints"


def schematic_nets():
    """{(ref, pin): net name} from the schematic, so the board matches it exactly."""
    out = ROOT / "tools" / "_netlist.net"
    subprocess.run([str(KICAD / "bin/kicad-cli.exe"), "sch", "export", "netlist", "--format", "kicadsexpr",
                    "-o", str(out), str(ROOT / f"{PROJECT}.kicad_sch")], check=True, capture_output=True)
    nets = {}
    for n in find_all(find(parse(out.read_text(encoding="utf8")), "nets"), "net"):
        name = str(find(n, "name")[1])
        for node in find_all(n, "node"):
            nets[(str(find(node, "ref")[1]), str(find(node, "pin")[1]))] = name
    return nets


def mm(v):
    return pcbnew.FromMM(v)


def pt(x, y):
    return pcbnew.VECTOR2I(mm(x), mm(y))


def uid(seed):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "ramsden-carrier/" + seed))


NETCLASS_POWER = {"+5V", "/VIN", "/VIN_RAW", "GND", "/BUZ_P", "/BUZ_N"}


def write_project():
    pro = {
        "board": {"design_settings": {
            "defaults": {"board_outline_line_width": 0.1, "copper_line_width": 0.2, "silk_line_width": 0.12,
                         "silk_text_size_h": 0.8, "silk_text_size_v": 0.8, "silk_text_thickness": 0.12},
            "rules": {"min_clearance": 0.15, "min_track_width": 0.15, "min_via_annular_width": 0.13,
                      "min_via_diameter": 0.5, "min_through_hole_diameter": 0.3, "min_hole_clearance": 0.25,
                      "min_hole_to_hole": 0.25, "min_copper_edge_clearance": 0.3, "min_silk_clearance": 0.0,
                      "min_text_height": 0.6, "min_text_thickness": 0.1},
            "track_widths": [0.0, 0.25, 0.4, 0.6],
            "via_dimensions": [{"diameter": 0.0, "drill": 0.0}, {"diameter": 0.6, "drill": 0.3}],
            "rule_severities": {"lib_footprint_issues": "ignore", "lib_footprint_mismatch": "ignore"},
        }},
        "boards": [], "libraries": {"pinned_footprint_libs": [], "pinned_symbol_libs": []},
        "meta": {"filename": f"{PROJECT}.kicad_pro", "version": 3},
        "net_settings": {
            "classes": [
                {"name": "Default", "clearance": 0.2, "track_width": 0.25, "via_diameter": 0.6, "via_drill": 0.3,
                 "wire_width": 6, "bus_width": 12, "line_style": 0, "priority": 2147483647, "schematic_color": "rgba(0, 0, 0, 0.000)",
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1},
                {"name": "Power", "clearance": 0.2, "track_width": 0.5, "via_diameter": 0.7, "via_drill": 0.35,
                 "wire_width": 6, "bus_width": 12, "line_style": 0, "priority": 0, "schematic_color": "rgba(0, 0, 0, 0.000)",
                 "pcb_color": "rgba(0, 0, 0, 0.000)", "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25, "diff_pair_width": 0.2,
                 "microvia_diameter": 0.3, "microvia_drill": 0.1},
            ],
            "meta": {"version": 4},
            "netclass_patterns": [{"netclass": "Power", "pattern": n} for n in sorted(NETCLASS_POWER)],
        },
        "pcbnew": {"page_layout_descr_file": ""},
        "sheets": [[uid("root"), "Root"]],
        "text_variables": {},
    }
    (ROOT / f"{PROJECT}.kicad_pro").write_text(json.dumps(pro, indent=2))


def norm(name):
    """Schematic net name: local labels get the root sheet prefix."""
    if name in D.POWER_NETS or name.startswith(("/", "unconnected")):
        return name
    return "/" + name


def load_fp(fpid):
    lib, name = fpid.split(":")
    path = ROOT / "lib" / "ramsden.pretty" if lib == "ramsden" else FPLIB / f"{lib}.pretty"
    fp = pcbnew.FootprintLoad(str(path), name)
    if fp is None:
        sys.exit(f"footprint not found: {fpid}")
    fp.SetFPID(pcbnew.LIB_ID(lib, name))
    return fp


def build():
    board = pcbnew.BOARD()
    board.SetCopperLayerCount(2)
    tb = board.GetTitleBlock()
    tb.SetTitle("Ramsden carrier for LilyGo T-Display-S3 AMOLED")
    tb.SetRevision("1.0")
    tb.SetCompany("pascale")

    nets = {}
    sch_nets = schematic_nets()

    def net(name):
        name = norm(name)
        if name not in nets:
            ni = pcbnew.NETINFO_ITEM(board, name)
            board.Add(ni)
            nets[name] = ni
        return nets[name]

    fps = {}
    for ref, p in D.PARTS.items():
        fp = load_fp(p["fp"])
        fp.SetReference(ref)
        fp.SetValue(p["value"])
        x, y, rot = PLACE[ref]
        fp.SetPosition(pt(x, y))
        fp.SetOrientationDegrees(rot)
        fp.SetPath(pcbnew.KIID_PATH("/" + uid("sym/" + ref)))
        fp.SetSheetname("Root")
        fp.SetSheetfile(f"{PROJECT}.kicad_sch")
        if p.get("dnp_bom"):
            fp.SetExcludedFromBOM(True)
            fp.SetExcludedFromPosFiles(True)
        for key in ("MPN", "LCSC"):
            fp.SetField(key, p.get(key.lower(), ""))
            f = fp.GetField(key)
            f.SetVisible(False)
            f.SetLayer(pcbnew.F_Fab)
        fp.Reference().SetLayer(pcbnew.F_Fab)
        board.Add(fp)
        for pad in fp.Pads():
            n = sch_nets.get((ref, pad.GetNumber()))
            if n:
                pad.SetNet(net(n))
        fps[ref] = fp

    def where(p):
        if isinstance(p[0], str):
            ref, num = p
            for pad in fps[ref].Pads():
                if pad.GetNumber() == str(num):
                    pos = pad.GetPosition()
                    return pos.x, pos.y, pad.GetNetname()
            sys.exit(f"no pad {p}")
        for vx, vy, vnet, *_ in VIAS:
            if abs(vx - p[0]) < 1e-6 and abs(vy - p[1]) < 1e-6:
                return mm(p[0]), mm(p[1]), norm(vnet)
        return mm(p[0]), mm(p[1]), None

    # Board outline with 1 mm corner radius
    x0, y0, x1, y1 = D.BOARD
    r = 1.0

    def edge_line(a, b):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(pt(*a))
        s.SetEnd(pt(*b))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)

    def edge_arc(c, start, mid, end):
        s = pcbnew.PCB_SHAPE(board)
        s.SetShape(pcbnew.SHAPE_T_ARC)
        s.SetArcGeometry(pt(*start), pt(*mid), pt(*end))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(mm(0.1))
        board.Add(s)

    k = r * (1 - 0.70710678)
    edge_line((x0 + r, y0), (x1 - r, y0))
    edge_line((x1, y0 + r), (x1, y1 - r))
    edge_line((x1 - r, y1), (x0 + r, y1))
    edge_line((x0, y1 - r), (x0, y0 + r))
    edge_arc(None, (x1 - r, y0), (x1 - k, y0 + k), (x1, y0 + r))
    edge_arc(None, (x1, y1 - r), (x1 - k, y1 - k), (x1 - r, y1))
    edge_arc(None, (x0 + r, y1), (x0 + k, y1 - k), (x0, y1 - r))
    edge_arc(None, (x0, y0 + r), (x0 + k, y0 + k), (x0 + r, y0))

    layers = {"F": pcbnew.F_Cu, "B": pcbnew.B_Cu}
    for layer, width, pts in ROUTES:
        coords = [where(p) for p in pts]
        names = {c[2] for c in coords if c[2]}
        if len(names) != 1:
            sys.exit(f"route {pts} touches nets {names}")
        n = net(names.pop())
        for a, b in zip(coords, coords[1:]):
            t = pcbnew.PCB_TRACK(board)
            t.SetStart(pcbnew.VECTOR2I(a[0], a[1]))
            t.SetEnd(pcbnew.VECTOR2I(b[0], b[1]))
            t.SetWidth(mm(width))
            t.SetLayer(layers[layer])
            t.SetNet(n)
            board.Add(t)

    for x, y, name, *size in VIAS:
        d, drill = size if size else (0.6, 0.3)
        v = pcbnew.PCB_VIA(board)
        v.SetPosition(pt(x, y))
        v.SetViaType(pcbnew.VIATYPE_THROUGH)
        v.SetWidth(mm(d))
        v.SetDrill(mm(drill))
        v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        v.SetNet(net(name))
        board.Add(v)

    # GND pour on both layers, kept back from the antenna end
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(net("GND"))
        z.SetLocalClearance(mm(0.25))
        z.SetMinThickness(mm(0.2))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
        z.SetThermalReliefGap(mm(0.3))
        z.SetThermalReliefSpokeWidth(mm(0.35))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        ol = z.Outline()
        ol.NewOutline()
        for cx, cy in [(x0, y0 + 1.5), (x1, y0 + 1.5), (x1, y1), (x0, y1)]:
            ol.Append(mm(cx), mm(cy))
        board.Add(z)

    for text, x, y, size, layer, rot in TEXTS:
        t = pcbnew.PCB_TEXT(board)
        t.SetText(text)
        t.SetPosition(pt(x, y))
        t.SetLayer({"F": pcbnew.F_SilkS, "B": pcbnew.B_SilkS}[layer])
        t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
        t.SetTextThickness(mm(max(0.1, size * 0.15)))
        t.SetTextAngleDegrees(rot)
        if layer == "B":
            t.SetMirrored(True)
        board.Add(t)

    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    out = ROOT / f"{PROJECT}.kicad_pcb"
    board.Save(str(out))
    return board


def dump_json(board):
    """Geometry for the matplotlib preview (tools/plot.py)."""
    def m(v):
        return v / 1e6
    data = {"pads": [], "tracks": [], "vias": [], "crtyd": [], "zones": [], "refs": []}
    for fp in board.GetFootprints():
        bb = fp.GetCourtyard(pcbnew.F_CrtYd).BBox()
        data["crtyd"].append([fp.GetReference(), m(bb.GetX()), m(bb.GetY()), m(bb.GetWidth()), m(bb.GetHeight())])
        data["refs"].append([fp.GetReference(), m(fp.GetPosition().x), m(fp.GetPosition().y)])
        for p in fp.Pads():
            poly = p.GetEffectivePolygon(pcbnew.F_Cu if p.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu)
            outline = poly.Outline(0)
            data["pads"].append({"ref": fp.GetReference(), "num": p.GetNumber(), "net": p.GetNetname(),
                                 "th": p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH,
                                 "pts": [[m(outline.CPoint(i).x), m(outline.CPoint(i).y)] for i in range(outline.PointCount())]})
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA":
            data["vias"].append([m(t.GetPosition().x), m(t.GetPosition().y), m(t.GetWidth(pcbnew.F_Cu)), t.GetNetname()])
        else:
            data["tracks"].append([m(t.GetStart().x), m(t.GetStart().y), m(t.GetEnd().x), m(t.GetEnd().y),
                                   m(t.GetWidth()), "F" if t.GetLayer() == pcbnew.F_Cu else "B", t.GetNetname()])
    for z in board.Zones():
        layer = "F" if z.GetLayer() == pcbnew.F_Cu else "B"
        fill = z.GetFilledPolysList(z.GetLayer())
        for i in range(fill.OutlineCount()):
            o = fill.Outline(i)
            data["zones"].append([layer, [[m(o.CPoint(j).x), m(o.CPoint(j).y)] for j in range(o.PointCount())]])
    (ROOT / "tools" / "_geom.json").write_text(json.dumps(data))


if __name__ == "__main__":
    b = build()
    write_project()
    dump_json(b)
    print("pcb ok")

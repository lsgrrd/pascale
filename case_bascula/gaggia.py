"""Gaggia Classic Pro on raised legs, with the scale and its steel bracket underneath.

The machine is only a stand-in, drawn from photos: everything marked (photo) can be off by about
5 mm. Part to make:
  pata.stl    one of four equal cylinders, print as exported or turn them in steel

The machine sits as low as it can: MACHINE_GAP over the foot of the bracket. The front sheet of the
bracket is cut by BRACKET_CUT so its cup plate comes down with it, close to the tray.

World axes are those of case.py (Y from the front edge of the scale to the back), but Z = 0 is the
table. The machine is built with its own Y = 0 at the front and Z = 0 at its underside.

Run: just gaggia        (checks that nothing touches, then exports)
"""
import json
import math
import sys

import cadquery as cq

import case
from case import box, cbox, cyl

OUT = case.OUT

# ---------------- Machine: measure these on the real one before printing ----------------
FOOT_D, FOOT_H = 22.0, 8.0            # stock rubber feet (photo)
FOOT_X = 85.5                         # from the centre line to the centre of a foot (photo)
FOOT_Y = (17.5, 211.0)                # from the front of the drip tray to each foot (photo)
TRAY_TOP = 58.0                       # underside of the machine to the top of the tray (photo)
TRAY_D = 141.0                        # front of the tray to the water tank (photo)

# ---------------- Machine, the rest ----------------
MW, MD, MH = 203.0, 240.0, 371.0      # 380 mm with feet; the 230 mm of the spec sheet include the knob
HEAD_Z = 201.0                        # underside of the upper housing
FRONT_W, SPLAY_Y = 137.0, 110.0       # the housing opens from 137 mm at the front to full width here
GROUP_Y = 66.0
SHEET = 1.2
HANDLE_ANGLE = 50.0                   # portafilter locked in: from the front (0) towards the right side (90)

# ---------------- Scale and bracket ----------------
SCALE_LIFT = 2.2                      # 3 mm rubber feet in their 0.8 mm recess
PLATFORM = SCALE_LIFT + case.PLATE_Z + case.PLATE_T + case.SKIN
BRACKET_CUT = 25.0                    # taken off the bottom edge of the front sheet; 0 = as it came
BRACKET_IN = 98.0 - BRACKET_CUT       # platform to the underside of the top plate, at its lowest
BRACKET_SCREW = 62.0 - BRACKET_CUT    # thumb screws over the platform: new holes, lower by the same
BRACKET_T = 2.0
BRACKET_X = 8.0                       # moved right: the drain pipe of the machine (photo) passes on its left
BRACKET_Y = case.CELL_Y - 52.5        # front face of the upright

# ---------------- Position of the machine ----------------
MACHINE_GAP = 5.0                     # foot of the bracket to the underside of the machine
MZ = round(PLATFORM + BRACKET_T + MACHINE_GAP)     # table to the underside of the machine
MY = BRACKET_Y + BRACKET_T + 4.5      # front of the tray, behind the upright

# ---------------- Cable to the machine: thermometer and shot signal ----------------
CABLE_D = 7.0
CABLE_UP = 250.0                      # where it goes in at the back, over the table (to be decided on the real one)

# ---------------- Legs ----------------
LEG_D = 30.0
PAD_D, PAD_T = 25.0, 3.0              # adhesive rubber pad under each one
CUP, CUP_CLR = 5.0, 1.5               # the stock rubber foot sits in a cup


def rod(p, q, d):
    v = cq.Vector(*q) - cq.Vector(*p)
    return cq.Workplane(cq.Plane(p, normal=v.toTuple())).circle(d / 2).extrude(v.Length)


def ball(p, d):
    return cq.Workplane("XY").sphere(d / 2).translate(p)


def front_text(txt, size, x, z, y, t, font="Arial", kind="bold"):
    """Raised text on a face that looks to -Y."""
    return cq.Workplane("XZ", origin=(x, y, z)).text(txt, size, t, combine=False, font=font, kind=kind)


def join(*parts):
    out = parts[0]
    for p in parts[1:]:
        out = out.union(p)
    return out


def several(*parts):
    return cq.Workplane().add(cq.Compound.makeCompound([v for p in parts for v in p.vals()]))


def housing_plan(inset=0.0):
    f, w = FRONT_W / 2, MW / 2
    s = cq.Workplane("XY").polyline([(-f, 0), (f, 0), (w, SPLAY_Y), (w, MD), (-w, MD), (-w, SPLAY_Y)]).close()
    return s.offset2D(-inset) if inset else s


def side_panel(x0):
    """Steel side of the lower half, with the notch around the drip tray."""
    pts = [(5, 0), (MD, 0), (MD, HEAD_Z), (128, HEAD_Z), (128, 155), (143, 147), (143, 48), (5, 48)]
    p = cq.Workplane("YZ").polyline(pts).close().extrude(SHEET).translate((x0, 0, 0))
    return (p.edges(cq.selectors.BoxSelector((-200, 142, 47), (200, 144, 49))).fillet(9)
            .edges(cq.selectors.BoxSelector((-200, 142, 146), (200, 144, 148))).fillet(5))


def machine():
    """Gaggia Classic Pro by material, in its own axes."""
    m = {}
    w = MW / 2

    # Steel: housing with the cup tray on top, side panels and back
    head = housing_plan().extrude(MH - HEAD_Z).translate((0, 0, HEAD_Z))
    head = head.edges("|Z").edges(cq.selectors.BoxSelector((-200, -1, 0), (200, 1, 400))).fillet(7)
    well = housing_plan(1.5).extrude(40)
    head = head.cut(well.intersect(box(-200, 200, -1, 122, -1, 41)).translate((0, 0, MH - 16)))
    head = head.cut(well.intersect(box(-200, 200, 122, 300, -1, 41)).translate((0, 0, MH - 5)))
    panels = join(side_panel(-w), side_panel(w - SHEET))
    back = box(-w + SHEET, w - SHEET, TRAY_D + 3, MD, 0, HEAD_Z)
    knob_hole = cq.Workplane("YZ", origin=(60, 69, 312)).circle(21).extrude(60)
    m["acero"] = several(head.cut(knob_hole), panels, back)

    # Black plastic: tray, lid of the tank, switches, knob, steam joint
    tray = box(-w, w, 0, TRAY_D, 0, TRAY_TOP).edges("<Y and >Z").fillet(9)
    tray = tray.cut(box(-w + 9, w - 9, 9, TRAY_D - 5, TRAY_TOP - 1.2, TRAY_TOP + 1))
    tray = tray.cut(side_panel(-w)).cut(side_panel(w - SHEET))
    lid = housing_plan(2.0).extrude(5).intersect(box(-200, 200, 123, 300, -1, 41)).translate((0, 0, MH - 5))
    for x in (-27, 27):
        lid = lid.cut(cbox(x, 165, 40, 17, MH - 4, MH + 2))
    black = [tray, lid, cq.Workplane("YZ", origin=(70, 69, 312)).circle(20.5).extrude(22),
             cq.Workplane("YZ", origin=(92, 69, 312)).circle(17.5).extrude(33).faces(">X").edges().fillet(3)]
    icons = []
    for x, icon in ((-30.5, "power"), (0, "cup"), (30.5, "steam")):
        black.append(box(x - 13, x + 13, -2, 0, 304, 338).edges("|Y").fillet(1.5))
        # Rocker: lower half sticks out
        black.append(cq.Workplane("YZ").polyline([(-2, 307), (-8.5, 310), (-4, 323), (-4, 335), (-2, 335)]).close()
                     .extrude(20).translate((x - 10, 0, 0)))
        if icon == "power":
            icons += [cq.Workplane("XZ", origin=(x, -4, 329)).circle(2).circle(1.4).extrude(0.3),
                      box(x - 0.3, x + 0.3, -6.9, -5, 314.5, 318.5)]
        elif icon == "cup":
            icons += [box(x - 3, x + 2, -7.4, -5, 314, 318), box(x + 2, x + 3.6, -7.2, -5, 315.5, 317.4),
                      box(x - 4, x + 3.5, -7.8, -5, 312.4, 313)]
        else:
            icons += [box(x + d - 0.4, x + d + 0.4, -7.2, -5, 313.5, 318.5) for d in (-2.2, 0, 2.2)]
    joint = [(81, 54, 188), (97, 54, 184), (109, 54, 172)]   # the wand points straight to the side
    for a, b in zip(joint, joint[1:]):
        n = 4
        for i in range(n):
            p = [a[k] + (b[k] - a[k]) * i / n for k in range(3)]
            q = [a[k] + (b[k] - a[k]) * (i + 0.62) / n for k in range(3)]
            black.append(rod(p, q, 14))
    black += [cyl(-76, 96, 122 + 8 * i, 127 + 8 * i, 13) for i in range(4)]
    m["negro"] = several(*black)

    # Chrome: logo, group, steam wand, drain pipe of the valve
    group = join(cyl(0, GROUP_Y, 185, HEAD_Z, 88), cyl(0, GROUP_Y, 179, 185.1, 74))
    wand = [rod((70, 56, HEAD_Z), (70, 56, 191), 9), ball((70, 56, 190), 9), rod((70, 56, 190), (81, 54, 188), 8),
            rod((81, 54, 188), (97, 54, 184), 8), rod((97, 54, 184), (109, 54, 172), 8),
            rod((109, 54, 172), (151.5, 54, 105), 8), rod((149.9, 54, 107.5), (155.3, 54, 99), 11), ball((155.3, 54, 99), 11)]
    logo = [front_text("GAGGIA", 17, 0, 235, 0, 2.5), box(-27, 27, -2.5, 0, 226.6, 227.8),
            front_text("CLASSIC", 8, 0, 222, 0, 1.5, kind="regular")]
    m["cromo"] = several(group, *wand, *logo, cyl(-76, 96, 68, HEAD_Z, 8))

    grate = box(-w + 9.5, w - 9.5, 9.5, TRAY_D - 5.5, TRAY_TOP - 1.2, TRAY_TOP)
    pts = [(x * 11 + (5.5 if r % 2 else 0), 24 + r * 10) for r in range(11) for x in range(-6, 7)
           if abs(x * 11 + (5.5 if r % 2 else 0)) < 72]
    m["rejilla"] = grate.cut(cq.Workplane("XY").pushPoints(pts).circle(3.1).extrude(200))

    m["tanque"] = box(-w + SHEET, w - SHEET, TRAY_D, TRAY_D + 3, TRAY_TOP - 20, HEAD_Z)
    m["blanco"] = several(front_text("MAX", 6, 45, 143, TRAY_D, 0.3, kind="regular"), box(54, 77, TRAY_D - 0.3, TRAY_D, 140, 140.8), *icons)
    m["luces"] = several(*[box(x - 5.5, x + 5.5, -1.5, 0, 288.5, 295.5) for x in (-30.5, 0, 30.5)])
    mark = cq.Workplane("XZ", origin=(0, 0, 0)).polyline([(-3, 212), (3, 212), (0, 206)]).close().extrude(0.3)
    m["marcas"] = several(mark, cq.Workplane("XZ", origin=(-59, 0, 210)).circle(2.2).extrude(0.3))
    m["goma"] = several(*[cyl(sx * FOOT_X, y, -FOOT_H, 0, FOOT_D) for sx in (-1, 1) for y in FOOT_Y])

    # Two portafilters: the one in the photo of the real setup, and the stock one
    ring = cyl(0, GROUP_Y, 158, 179, 70).cut(cyl(0, GROUP_Y, 157, 172, 60))
    a = math.radians(HANDLE_ANGLE)
    handle = [(d * math.sin(a), GROUP_Y - d * math.cos(a), 171) for d in (33, 150, 163)]
    m["porta_bola"] = several(ring, rod(*handle[:2], 11), ball(handle[2], 38))
    body = join(cyl(0, GROUP_Y, 163, 179, 70), cyl(0, GROUP_Y, 148, 164, 18))
    spout = [rod((0, GROUP_Y, 152), (s * 15, GROUP_Y, 146), 11) for s in (-1, 1)] + [
        rod((s * 15, GROUP_Y, 148), (s * 17, GROUP_Y, 133), 11) for s in (-1, 1)]
    m["porta_original"] = several(body, *spout, rod((0, 34, 173), (0, 14, 174), 18))
    m["mango_original"] = box(-14, 14, -105, 18, 164, 187).edges("|Y").fillet(9)
    return {n: p.translate((0, MY, MZ)) for n, p in m.items()}


def bracket():
    """Steel stand, the upright in front of the tray."""
    y0, cy, z = BRACKET_Y, case.CELL_Y, PLATFORM
    foot = cbox(0, cy, 105, 105, z, z + BRACKET_T).edges("|Z").fillet(8).cut(cbox(0, cy + 4, 75, 65, z - 1, z + 3))
    up = cbox(0, y0 + BRACKET_T / 2, 80, BRACKET_T, z, z + BRACKET_IN + BRACKET_T)
    for x in (-20, 20):
        up = up.cut(box(x - 2.5, x + 2.5, y0 - 1, y0 + 5, z + 8 - BRACKET_CUT, z + 68 - BRACKET_CUT).edges("|Y").fillet(2.4))
    zt = z + BRACKET_IN
    top = box(-75, 75, y0 + 12, y0 + 144, zt, zt + BRACKET_T).edges("|Z").fillet(8)
    for x in range(-56, 57, 14):           # slots of the cup plate
        top = top.cut(box(x - 3, x + 3, y0 + 30, y0 + 128, zt - 1, zt + 3).edges("|Z").fillet(2.9))
    top = top.union(box(-40, 40, y0, y0 + 14, zt, zt + BRACKET_T))
    screws = [rod((x, y0, z + BRACKET_SCREW), (x, y0 - 12, z + BRACKET_SCREW), 12) for x in (-20, 20)]
    move = (BRACKET_X, 0, 0)
    return join(foot, up, top).translate(move), several(*screws).translate(move)


def cup():
    z = PLATFORM + BRACKET_IN + BRACKET_T
    c = cyl(0, MY + GROUP_Y, z, z + 55, 68).faces("<Z").edges().fillet(12)
    return c.cut(cyl(0, MY + GROUP_Y, z + 5, z + 60, 63).faces("<Z").edges().fillet(11))


def leg(sx, i):
    """Plain cylinder with a slightly narrower base, like the ones already on the machine."""
    x, y, top = sx * FOOT_X, MY + FOOT_Y[i], MZ - FOOT_H + CUP
    c = cyl(x, y, PAD_T, top, LEG_D).faces("<Z").edges().chamfer(4, 1.2).faces(">Z").edges().chamfer(0.8)
    return c.cut(cyl(x, y, MZ - FOOT_H, top + 1, FOOT_D + CUP_CLR))


def harness():
    """From the connector of the scale, over the table and up behind the machine."""
    x, z = case.HARNESS[0], SCALE_LIFT + case.HARNESS[1]
    y, back, low = case.D + 35.5, MY + MD + CABLE_D / 2 + 3, CABLE_D / 2 + 0.5
    pts = [(x, y, z), (x, y + 8, z), (x, y + 30, low), (x, back - 12, low), (x, back, low + 12), (x, back, CABLE_UP)]
    return join(*[rod(p, q, CABLE_D) for p, q in zip(pts, pts[1:])], *[ball(p, CABLE_D) for p in pts[1:-1]])


def load_centre(stand):
    """Where bracket and cup push on the platform, from the middle of the load cell (x, y)."""
    foot = cq.Compound.makeCompound(stand.vals())
    c, steel, cup_g = foot.Center(), 500.0, 350.0
    return ((c.x * steel) / (steel + cup_g), (c.y * steel + (MY + GROUP_Y) * cup_g) / (steel + cup_g) - case.CELL_Y)


def vol(a, b):
    return case.vol(a, b)


def check(parts, m, stand):
    """Nothing may touch the scale or the bracket except each other, not even bent under load."""
    bad = []
    for n, p in parts.items():
        if p.solids().size() != 1:
            bad.append(f"{n}: {p.solids().size()} solids")
    names = list(parts)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            if (v := vol(parts[a], parts[b])) > 0.5:
                bad.append(f"{a} / {b}: {v:.1f} mm3")
        for n, p in m.items():
            if (v := vol(parts[a], p)) > 0.5:
                bad.append(f"{a} / {n}: {v:.1f} mm3")

    up = (0, 0, SCALE_LIFT)
    body = several(case.outline(0, 0, case.TOP).translate(up), case.acrylic().translate(up),
                   case.components()["arnes"].translate(up))
    floating = several(case.cover().translate(up), stand)
    around = {**parts, **m, "arnes": harness()}
    for n, p in around.items():
        if (v := vol(body, p)) > 0.01:
            bad.append(f"scale / {n}: {v:.1f} mm3")
    # It leaves towards the front without lifting the machine
    for d in (40, 80, 120, 160):
        for n, p in around.items():
            if n in ("porta_original", "mango_original", "porta_bola", "arnes"):  # the cable comes along
                continue
            if vol(several(body, floating).translate((0, -d, 0)), p) > 0.01:
                bad.append(f"sliding out {d} mm hits {n}")
    down, side, _ = case.TRAVEL
    pivot = (case.CELL_L / 2 - case.MOUNT_L / 2, case.CELL_Y, PLATFORM)
    moves = {"at rest": floating, "down": floating.translate((0, 0, -down)),
             "left": floating.translate((-side, 0, 0)), "right": floating.translate((side, 0, 0)),
             "front": floating.translate((0, -side, 0)), "back": floating.translate((0, side, 0))}
    for axis in ((1, 0, 0), (0, 1, 0)):
        for a in (1.5, -1.5):
            moves[f"tilted {a} around {axis}"] = floating.rotate(pivot, tuple(p + v for p, v in zip(pivot, axis)), a)
    x, y = load_centre(stand)
    if max(abs(x), abs(y)) > 30:
        bad.append(f"the load sits {x:.0f}, {y:.0f} mm off the middle; flexion.py only covers 30")
    for what, moved in moves.items():
        for n, p in around.items():
            if (v := vol(moved, p)) > 0.01:
                bad.append(f"platform {what} hits {n}: {v:.2f} mm3")
    return bad


def main():
    m = machine()
    stand, screws = bracket()
    parts = {f"pata_{i + 1}{side}": leg(sx, i) for side, sx in (("izq", -1), ("der", 1)) for i in (0, 1)}
    for n, p in {**parts, **m}.items():
        bb = cq.Compound.makeCompound(p.vals()).BoundingBox()
        print(f"{n:15} x {bb.xmin:6.1f}..{bb.xmax:6.1f}  y {bb.ymin:6.1f}..{bb.ymax:6.1f}  z {bb.zmin:5.1f}..{bb.zmax:5.1f}")
    cup_top = PLATFORM + BRACKET_IN + BRACKET_T
    facts = {
        "altura_bajo_maquina": MZ, "patas_suben": MZ - FOOT_H, "altura_total": MZ + MH,
        "aire_sobre_bracket": round(MZ - PLATFORM - BRACKET_T, 1), "aire_lados": round(FOOT_X - LEG_D / 2 - case.W / 2, 1),
        "charola_a_bracket": round(PLATFORM + BRACKET_IN - MZ - TRAY_TOP, 1),
        "taza_sin_fondo": round(MZ + 158 - cup_top, 1), "taza_original": round(MZ + 133 - cup_top, 1),
        "bascula_sube": SCALE_LIFT, "carga_descentrada": [round(v, 1) for v in load_centre(stand)],
        "pantalla": [round(v, 2) for v in case.window()[:2]] + [case.ACTIVE_L, case.ACTIVE_W],
    }
    print(json.dumps(facts, indent=1))
    bad = check(parts, m, several(stand, screws))
    if bad:
        sys.exit("FAILED\n" + "\n".join(bad))
    print("fit ok")

    preview = OUT / "preview" / "gaggia"
    preview.mkdir(parents=True, exist_ok=True)
    pads = several(*[cyl(sx * FOOT_X, MY + y, 0, PAD_T, PAD_D) for sx in (-1, 1) for y in FOOT_Y])
    for n, p in {**m, "patas": several(*parts.values()), "gomas_patas": pads, "bracket": stand, "tornillos": screws, "taza": cup(), "arnes": harness()}.items():
        cq.exporters.export(p, str(preview / f"{n}.stl"), tolerance=0.08, angularTolerance=0.15)
    (preview / "medidas.json").write_text(json.dumps(facts, indent=1))
    one = leg(1, 0).translate((-FOOT_X, -MY - FOOT_Y[0], -PAD_T))
    cq.exporters.export(one, str(OUT / "pata.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(one, str(OUT / "pata.step"))


if __name__ == "__main__":
    main()

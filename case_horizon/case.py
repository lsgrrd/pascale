"""paSCALE Horizon case: the Nadir case with a touch screen strip for the LilyGo T-Display-S3-Long.

Everything behind the strip is Nadir's (case_bascula/case.py): the load cell, the floating platform, the
deck, the pockets and the back wall. What changes is in front:

  tapa.stl        the strip, with an open window: the screen is touched directly, so there is no acrylic.
                  The glass sits 0.8 mm under the top; two ledges at its ends, over the black border, hold
                  it down. Exported face down
  base.stl        Nadir's base plus four pillars with a hook each, that carry the LilyGo by the ends of
                  its board, 14 mm over the PCB
  cubierta, soporte, plataforma, grapas: the same as Nadir's

The board is pcb_horizon/, at Nadir's place and with Nadir's holes. The LilyGo comes to it through a
30-wire 1.27 mm flat cable with an IDC socket at each end, straight back from its header.

LilyGo measures from LilyGO's 3D model (H685-PCB-3D.stp, T-Display-S3-Long) in its own axes: board
25.72 x 88.84, glass on top at z 0.75, board underside at z -4.05; x across, y along, USB-C at -y.
Here: X = -y (USB-C to the right), Y = LILY_Y + x (buttons and switch to the back), Z = z + LILY_DZ.

Run: just case-horizon    (checks every part against the real components, then exports)
"""
import pathlib
import sys

import cadquery as cq

OUT = pathlib.Path(__file__).parent
sys.path.insert(0, str(OUT.parent / "case_bascula"))
import case as n  # noqa: E402  Nadir's case: its numbers and its parts
from case import box, cbox, cyl  # noqa: E402

# ---------------- LilyGo T-Display-S3-Long ----------------
LONG_L, LONG_W = 88.84, 25.72       # board and glass, the same outline
LILY_Y = n.STRIP / 2                # centre of the glass across the strip
LEDGE = 0.8                         # lid over the glass at its ends: the glass top is this far under TOP
LEDGE_IN = 1.2                      # how far the ledges reach over the ends of the glass (border 2.8 mm)
GLASS_TOP = n.TOP - LEDGE
LILY_DZ = GLASS_TOP - 0.75
BOARD_LOW = -4.05 + LILY_DZ         # underside of the LilyGo board
GLASS_GAP = 0.25                    # around the glass, in the lid
WINDOW_CHAMFER = 0.6                # so the finger reaches the edge of the glass


def lily(x0, x1, y0, y1, z0, z1):
    """A box given in the LilyGo model's axes."""
    return box(-y1, -y0, LILY_Y + x0, LILY_Y + x1, z0 + LILY_DZ, z1 + LILY_DZ)


# Its parts underneath, from the 3D model: header, USB-C (vertical, opens downwards), Qwiic sockets, buttons, switch
UNDER = [(-8.99, -3.69, -24.43, -5.36, -9.55), (-4.47, 4.47, -39.82, -35.21, -10.35),
         (6.42, 12.42, -39.20, -35.60, -8.30), (-12.42, -6.42, -39.20, -35.60, -8.30),
         (10.46, 14.06, -17.21, -12.66, -5.87), (10.46, 14.06, -6.42, -1.87, -5.87), (9.16, 14.36, -31.50, -23.70, -5.57)]
PARTS_UNDER = 2.0                   # small parts everywhere else under its board, kept 1 mm from the edges

# ---------------- Pillars that carry it by the ends of its board ----------------
PILLAR_X = 45.3                     # inner face; the PCB ends at |X| 45
PILLAR_T, PILLAR_W = 3.0, 4.0       # thickness along X, width along Y
PILLAR_YS = (LILY_Y - 8, LILY_Y + 8)
HOOK_IN = PILLAR_X - (LONG_L / 2 - 0.8)    # under the board 0.8 mm
HOOK_T = 1.5
HOOK_GAP = 0.1

# ---------------- Flat cable: IDC on the LilyGo header, IDC on the PCB header (J8), ribbon between ----------------
HEADER_X = (5.36, 24.43)            # world X of the LilyGo header (and of J8, pin 1 at X 6.0)
IDC_W = 6.5                         # IDC socket across the rows
CABLE_T = 1.2


def board_y(ky):
    return 157 - ky


def window(z0, z1, inset_x=0.0, grow=GLASS_GAP):
    return cbox(0, LILY_Y, LONG_L + 2 * grow - 2 * inset_x, LONG_W + 2 * grow, z0, z1)


def lid():
    """Nadir's strip without buttons or acrylic, with the screen in a window."""
    z0 = n.TOP - n.LID
    s = n.outline(0, z0, n.TOP).faces(">Z").edges().chamfer(n.EDGE).intersect(box(-n.W, n.W, -1, n.STRIP, 0, n.TOP + 1))
    i = n.WALL + n.LIP_GAP
    s = s.union(n.outline(i, z0 - n.LIP_H, z0 + 0.1).cut(n.outline(i + n.LIP_T, z0 - n.LIP_H - 1, z0))
                .intersect(box(-n.W, n.W, -1, 37.4, 0, n.TOP)))
    s = s.union(box(-n.W / 2 + i, n.W / 2 - i, n.STRIP - 1.8, n.STRIP, n.DECK + 0.2, z0 + 0.1))   # closes the step
    for x, y in n.STRIP_SCREWS:
        s = s.union(cyl(x, y, n.SCREW_POST_TOP + 0.2, z0 + 0.1, 8).intersect(n.outline(i, 0, n.TOP)))
        inward = -1 if x > 0 else 1
        s = s.cut(cyl(x, y, 0, n.STRIP_SEAT + 12.6, n.M3_FREE)).cut(n.nut(x, y, n.STRIP_NUT, n.STRIP_NUT + n.NUT_T))
        s = s.cut(box(*sorted((x, x + inward * 8)), y - n.NUT_AF / 2, y + n.NUT_AF / 2, n.STRIP_NUT, n.STRIP_NUT + n.NUT_T))

    # The glass in a pocket from below, the window through without its two ends, the window edge chamfered
    s = s.cut(window(z0 - 1, GLASS_TOP + 0.05))
    s = s.cut(window(z0 - 1, n.TOP + 1, LEDGE_IN + GLASS_GAP))
    c = WINDOW_CHAMFER
    l, w = LONG_L + 2 * GLASS_GAP - 2 * (LEDGE_IN + GLASS_GAP), LONG_W + 2 * GLASS_GAP
    s = s.cut(cq.Workplane("XY", origin=(0, LILY_Y, n.TOP - c)).rect(l, w).workplane(offset=c + 0.01)
              .rect(l + 2 * c + 0.02, w + 2 * c + 0.02).loft())
    return s


def pillar(side, y):
    """Column beside the PCB with a hook under one end of the LilyGo board, a 45 degree gusset under it."""
    x0 = side * PILLAR_X
    x1 = side * (PILLAR_X + PILLAR_T)
    top = BOARD_LOW - HOOK_GAP
    p = box(*sorted((x0, x1)), y - PILLAR_W / 2, y + PILLAR_W / 2, n.FLOOR - 0.1, top)
    tip = side * (PILLAR_X - HOOK_IN)
    hook = (cq.Workplane("XZ", origin=(0, y + PILLAR_W / 2, 0))
            .polyline([(x0, top - HOOK_T - HOOK_IN), (tip, top - HOOK_T), (tip, top), (x0, top)]).close()
            .extrude(PILLAR_W))
    return p.union(hook)


def base():
    b = n.base()
    for side in (-1, 1):
        for y in PILLAR_YS:
            b = b.union(pillar(side, y))
    return b


def components():
    zt = n.PCB_Z + n.PCB_T
    out = {}
    step = OUT.parent / "pcb_horizon" / "tools" / "_board.step"
    if step.exists():
        s = cq.importers.importStep(str(step))
        out["pcb"] = cq.Workplane().add(cq.Compound.makeCompound(s.vals()).translate(cq.Vector(-145, 157, n.PCB_Z)))
    else:
        sys.exit("Falta pcb_horizon/tools/_board.step: corre primero just pcb-horizon")
    g = LONG_W / 2
    lilygo = lily(-g, g, -LONG_L / 2, LONG_L / 2, -4.05, 0.75)
    lilygo = lilygo.union(lily(-g + 1, g - 1, -LONG_L / 2 + 1, LONG_L / 2 - 1, -4.05 - PARTS_UNDER, -4.0))
    for x0, x1, y0, y1, z0 in UNDER:
        lilygo = lilygo.union(lily(x0, x1, y0, y1, z0, -4.0))
    out["lilygo"] = lilygo
    # IDC under the LilyGo header, ribbon straight back, IDC on J8 facing down
    hx0, hx1 = HEADER_X[0] - 1.4, HEADER_X[1] + 1.4
    ly = LILY_Y + (-8.99 - 3.69) / 2
    jy = board_y(116.4 + 1.27 / 2)
    low = zt + 1.0 + 5.0                            # top of the IDC on J8: header plastic, socket
    cable = box(hx0, hx1, ly - IDC_W / 2, ly + IDC_W / 2, low, -9.55 + LILY_DZ + 3.0)
    cable = cable.union(box(hx0, hx1, jy - IDC_W / 2, jy + IDC_W / 2, zt + 1.0, low + CABLE_T))
    cable = cable.union(box(hx0, hx1, ly, jy, low, low + CABLE_T))
    out["cable"] = cable
    out["plugs"] = box(-35, 37, 49, 55.5, zt, zt + 12.5)
    nadir = n.components()
    for name in ("celda", "bateria", "hx711", "cargador", "interruptor", "arnes"):
        out[name] = nadir[name]
    nuts = [n.nut(x, y, n.DECK_NUT, n.DECK_NUT + 2.4, 5.5) for x, y in n.DECK_SCREWS]
    nuts += [n.nut(x, y, zt, zt + 2.4, 5.5).union(cyl(x, y, zt, n.PCB_SEAT + 8, 3)) for x, y in n.PCB_HOLES]
    nuts += [n.nut(h - n.CELL_L / 2, n.CELL_Y, n.CELL_Z + n.CELL_S, n.CELL_Z + n.CELL_S + 3.2, 7) for h in n.CELL_HOLES]
    nuts += [cyl(x, n.STRAPS[k][1], n.STRAPS[k][3] + n.STRAP_T, n.STRAPS[k][3] + n.STRAP_T + 3, 5.5) for k in n.STRAPS for x in n.STRAPS[k][0]]
    out["tuercas"] = cq.Workplane().add(cq.Compound.makeCompound([v for s in nuts for v in s.vals()]))
    return out


def check(parts, comps):
    """Nadir's checks, plus the cable: it may touch the boards it plugs into, nothing else."""
    bad = n.check(parts, {k: v for k, v in comps.items() if k != "cable"})
    for name, other in {**parts, **comps}.items():
        if name in ("cable", "pcb", "lilygo"):
            continue
        v = n.vol(comps["cable"], other)
        if v > 0.5:
            bad.append(f"cable / {name}: {v:.1f} mm3")
    # The glass must be free in its pocket: 0.05 mm under the ledges, GLASS_GAP around
    glass = lily(-LONG_W / 2, LONG_W / 2, -LONG_L / 2, LONG_L / 2, -3.05, 0.75)
    for name in ("tapa", "base"):
        v = n.vol(glass, parts[name])
        if v > 0.01:
            bad.append(f"glass / {name}: {v:.2f} mm3")
    return bad


def export(p, name):
    cq.exporters.export(p, str(OUT / f"{name}.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(p, str(OUT / f"{name}.step"))


def main():
    parts = {"base": base(), "tapa": lid(), "cubierta": n.deck(), "soporte": n.plate(), "plataforma": n.cover(),
             **{f"grapa_{k}": n.strap(k) for k in n.STRAPS}}
    comps = components()
    for k, p in {**parts, **comps}.items():
        bb = cq.Compound.makeCompound(p.vals()).BoundingBox()
        print(f"{k:12} x {bb.xmin:6.1f}..{bb.xmax:6.1f}  y {bb.ymin:6.1f}..{bb.ymax:6.1f}  z {bb.zmin:5.1f}..{bb.zmax:5.1f}")
    bad = check(parts, comps)
    if bad:
        sys.exit("FAILED\n" + "\n".join(bad))
    print("fit ok")
    (OUT / "preview").mkdir(exist_ok=True)
    for k, p in parts.items():
        cq.exporters.export(p, str(OUT / "preview" / f"{k}.stl"), tolerance=0.05)
        if k.startswith("grapa_"):
            continue
        if k in ("tapa", "plataforma", "soporte"):
            p = p.rotate((0, 0, 0), (1, 0, 0), 180)
        export(p.translate((0, 0, -p.val().BoundingBox().zmin)), k)
    flat = []
    for i, k in enumerate(n.STRAPS):
        s = n.strap(k).rotate((0, 0, 0), (1, 0, 0), 180)
        bb = s.val().BoundingBox()
        flat.append(s.translate((-bb.center.x, 14 * i - bb.center.y, -bb.zmin)).val())
    export(cq.Workplane().add(cq.Compound.makeCompound(flat)), "grapas")
    for k in ("pcb", "lilygo", "cable"):
        cq.exporters.export(comps[k], str(OUT / "preview" / f"{k}.stl"), tolerance=0.4, angularTolerance=0.8)
    rest = [v for k, c in comps.items() if k not in ("pcb", "lilygo", "cable", "plugs") for v in c.vals()]
    cq.exporters.export(cq.Workplane().add(cq.Compound.makeCompound(rest)), str(OUT / "preview" / "modulos.stl"), tolerance=0.1)


if __name__ == "__main__":
    main()

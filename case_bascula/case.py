"""Coffee scale case: floating platform behind a flush strip with the screen and four touch buttons.

It always carries a steel bracket of about 500 g, so under the platform the body is 4 mm lower than
the strip: 5 mm of air for a platform that bends and, with the months, creeps. `flexion.py` computes
how much of it is used.

Printed parts (none needs supports):
  base.stl        tray with every component inside, print as exported (floor down)
  tapa.stl        screen strip, exported face down
  cubierta.stl    low deck under the platform with its spill dams, print as exported
  soporte.stl     ribbed plate screwed to the free end of the load cell, exported screw heads down
  plataforma.stl  clean top cover over the plate, exported face down
  reflector.stl   white box between the board and each pair of buttons, lights the dots. Print two, floor down
  grapas.stl      three straps that hold battery, HX711 and charger, exported upside down
  prueba_*.stl    one button and its reflector, to try the touch and the light before printing the rest
Laser cut:
  acrilico.dxf    clear sheet screwed over the whole strip, protects the screen and the symbols

Screws: only M2, M3 and M4 machine screws from one assortment (lengths 4 to 30), with their nuts and
washers. Nuts where there is load; where there is none the screw cuts its own thread in the plastic.

World axes: X right, Y from the front edge to the back, Z up from the table.
The board is pcb_tht/: KiCad (KX, KY) = (X + 145, 157 - Y).

The machine, its legs and the bracket are in gaggia.py.

Run: just case        (checks every part against the real components, then exports)
"""
import math
import pathlib
import sys

import cadquery as cq

OUT = pathlib.Path(__file__).parent

# ---------------- Outside ----------------
W, D = 130.0, 160.0
CORNER = 6.0
WALL, FLOOR = 2.4, 2.4
TOP = 25.0            # top of the strip
DECK = 21.0           # top of the deck, under the platform
LID = 2.0             # thickness of both
STRIP = 42.0          # depth of the screen strip
LIP_T, LIP_H, LIP_GAP = 1.6, 3.0, 0.25
EDGE = 0.5            # chamfer around the lid; the acrylic starts right inside it
ACRYLIC_T = 2.0       # 1 to 3 mm, sits on top of the strip

# ---------------- Board and LilyGo (same numbers as pcb_tht/tools/design.py) ----------------
PCB = (-45.0, 45.0, 7.0, 60.0)
PCB_Z = FLOOR + 2.2   # underside; trim the solder tails to 2 mm
PCB_T = 1.6
PCB_HOLES = [(-41, 54), (41, 54), (-41, 21), (41, 21)]
SOCKET = 11.0         # 8.5 mm female header + 2.5 mm plastic of the male one
LILY_T, STACK = 1.1, 5.5                    # LilyGo board; board front face to display glass
USB_X, REAR_Y = 31.443, 33.789              # LilyGo DXF (x, y) -> world (USB_X - y, REAR_Y - x)
GLASS = (0.54, 24.95, 4.86, 58.18)          # DXF x0, x1, y0, y1
ACTIVE_W, ACTIVE_L = 19.8, 44.22
WINDOW_MARGIN, WINDOW_T = 0.8, 1.0          # lid thickness left over the glass border

# ---------------- Touch pads: (x, y, label), copper tape inside the lid ----------------
PADS = [(-42.5, 29.25, "-"), (-42.5, 12.75, "modo"), (42.5, 29.25, "+"), (42.5, 12.75, "tara")]
PAD_W, PAD_H, PAD_DEEP = 15.0, 12.0, 1.0
# The copper blocks the light, so it comes out through tiny holes around it. An LED of pcb_tht sits under
# each button, inside a white box that closes against the lid
CELL_W, CELL_H, CELL_DEEP = 19.0, 15.6, 0.8     # inside of the box; lid thinned by CELL_DEEP there
DOT_D, DOTS = 1.2, 24
DOT_X, DOT_Y, DOT_R = 8.6, 7.0, 2.0             # rounded rectangle they follow: half sizes, corner
BOX_T, BOX_Z, LED_HOLE = 0.8, PCB_Z + PCB_T, 4.2   # walls, underside of its floor (on the board), hole for the LED
BOX_GAP = 0.15                                  # to the lid
ICON_DEEP = 0.4

# ---------------- Load cell, 75 x 12.7 x 12.7 bar ----------------
CELL_L, CELL_S = 75.0, 12.7
CELL_HOLES = (5.0, 20.0)      # from each end
CELL_Y = 104.0
CELL_Z = 7.5                  # 5.1 mm of air between the bar and the floor
CELL_SCREW, CELL_HEAD, SLOT = 5.4, 10.0, 3.0   # clears M4 and M5
CELL_HEAD_H = 4.2             # below, M4x10 with washer
CELL_HEAD_TOP = 5.4           # above, M4x14 with washer. If the cell has M5 threads: M4x20 through it and a nut
MOUNT_L, MOUNT_W = 24.0, 23.2
RIB_T, RIB_TOP = 2.4, 12.0    # two ribs across the floor beside the bar, so the base does not tilt it
PASS = (41.0, 52.5, 5.0)      # |x| from, to: where the wires cross those ribs, and their height there

# ---------------- Platform ----------------
PLAT_GAP_Y = 3.5              # platform starts behind the strip
PLATE_Z = 26.0                # 5 mm over the deck
PLATE_T, SKIN = 3.6, 1.2
PLATE_W, PLATE_D = 112.0, 106.0
SPINE = (2.0, 5.0, 17.0)      # ribs of the plate beside the bar: gap to it, thickness, lowest z
SPINE_X = -40.0
HOLE_CLR = 2.65               # deck hole around the ribs
# The platform may move this much (down, sideways, degrees) and still touch nothing
TRAVEL = (3.5, 1.5, 2.0)

# ---------------- Modules ----------------
BATT = (43.0, 27.0, -32.0, 77.5)        # pocket length, width, centre (102540: 40 x 25 x 10)
HX711 = (38.5, 23.5, 32.0, 77.5)        # fits the common 22 x 22 .. 37 x 21 boards
CHARGER = (29.0, 18.5, -38.0)           # HW-373 length, width, centre x; USB-C in the back wall
CHARGER_LIFT = 2.0
ROCKER = (13.7, 8.7, -8.0, 10.2)        # KCD11 cutout w, h, x, z
HARNESS = (24.0, 10.7, 12.6)            # x, z, hole: GX12 6-pin panel connector, or a PG7 gland

STRIP_SCREWS = [(-57.5, 7.5), (57.5, 7.5), (-57.5, 26), (57.5, 26)]       # M3x12 from below, nut in the post of the lid
DECK_SCREWS = [(-57.5, 52), (57.5, 52), (-57.5, 152.5), (57.5, 152.5)]   # M3x16 from below, nut in the deck
SCREW_POST_TOP = 9.0
STRIP_SEAT, DECK_SEAT, PCB_SEAT = 3.4, 6.2, 3.2     # where the screw heads stop, over the table side of the floor
STRIP_NUT = 11.5              # underside of the nut in the post of the lid
DECK_NUT = DECK - 1.0         # underside of the nut in the deck
M3_HEAD, M3_FREE, M3_TAP = 6.5, 3.4, 2.7
NUT_AF, NUT_T = 5.7, 2.7      # M3 nut (5.5 x 2.4) with clearance
COVER_SCREWS, COVER_SEAT, COVER_SCREW_Z = (75.0, 133.0), 59.5, 27.8    # M2x12 from each side: y, |x| of the head, z
ACRYLIC_TAP = 1.7             # M2x8, four corners, into the posts of the lid
# Straps: x of both screws, y, width, underside, and the two feet that hold the board: |x| from, to, y from, to, bottom
STRAPS = {"bateria": ((-58.6, -5.4), 86.0, 8.0, 13.5, None),
          "hx711": ((8.2, 55.8), 85.5, 8.0, 7.9, (15.5, 18.9, 85.7, 88.4, 5.2)),
          "cargador": ((-53.0, -23.0), 134.0, 8.0, 8.6, (7.4, 8.9, 130.5, 137.5, 6.15))}
STRAP_T = 2.4
DECK_POSTS = [(-57.5, 121), (57.5, 121), (0.5, 66), (6, 134)]
FEET = [(-50, 14), (50, 14), (-46, 150), (46, 150)]


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cbox(x, y, w, d, z0, z1):
    return box(x - w / 2, x + w / 2, y - d / 2, y + d / 2, z0, z1)


def cyl(x, y, z0, z1, d):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, y, z0))


def slot(x, y, z0, z1, d):
    return cyl(x - SLOT / 2, y, z0, z1, d).union(cyl(x + SLOT / 2, y, z0, z1, d)).union(
        cbox(x, y, SLOT, d, z0, z1))


def nut(x, y, z0, z1, af=NUT_AF):
    """Hexagon with a corner towards X."""
    return cq.Workplane("XY", origin=(x, y, z0)).polygon(6, af / math.cos(math.pi / 6)).extrude(z1 - z0)


def side_rod(x0, x1, y, z, d):
    return cq.Workplane("YZ", origin=(min(x0, x1), y, z)).circle(d / 2).extrude(abs(x1 - x0))


def outline(inset, z0, z1):
    return (box(-W / 2 + inset, W / 2 - inset, inset, D - inset, z0, z1)
            .edges("|Z").fillet(max(CORNER - inset, 0.5)))


def window():
    """Visible area centre and size in world coordinates: x, y, length, width."""
    return (USB_X - (GLASS[2] + GLASS[3]) / 2, REAR_Y - (GLASS[0] + GLASS[1]) / 2,
            ACTIVE_L + 2 * WINDOW_MARGIN, ACTIVE_W + 2 * WINDOW_MARGIN)


def dots():
    """Centres of the holes, evenly spaced along the rounded rectangle."""
    a, b, quarter = DOT_X - DOT_R, DOT_Y - DOT_R, math.pi / 2 * DOT_R
    sides = [((0, DOT_Y), (1, 0), a), ((a, b), 90, quarter), ((DOT_X, b), (0, -1), 2 * b), ((a, -b), 0, quarter),
             ((a, -DOT_Y), (-1, 0), 2 * a), ((-a, -b), -90, quarter), ((-DOT_X, -b), (0, 1), 2 * b),
             ((-a, b), 180, quarter), ((-a, DOT_Y), (1, 0), a)]
    total, out = sum(s[2] for s in sides), []
    for k in range(DOTS):
        at = k * total / DOTS
        for (x, y), way, length in sides:
            if at < length:
                break
            at -= length
        if isinstance(way, tuple):
            out.append((x + way[0] * at, y + way[1] * at))
        else:  # corner: clockwise from that angle
            t = math.radians(way) - at / DOT_R
            out.append((x + DOT_R * math.cos(t), y + DOT_R * math.sin(t)))
    return out


def button(x, y, label):
    """Everything to cut from the lid for one button."""
    z0 = TOP - LID
    c = cbox(x, y, CELL_W, CELL_H, z0 - 1, z0 + CELL_DEEP).union(cbox(x, y, PAD_W, PAD_H, z0 - 1, z0 + PAD_DEEP))
    c = c.union(cq.Workplane("XY", origin=(x, y, z0)).pushPoints(dots()).circle(DOT_D / 2).extrude(LID + 1))
    z = TOP - ICON_DEEP
    if label in "+-":
        icon = cbox(x, y, 7, 1.0, z, TOP + 1)
        if label == "+":
            icon = icon.union(cbox(x, y, 1.0, 7, z, TOP + 1))
    else:
        icon = cq.Workplane("XY", origin=(x, y, z)).text(label, 5.5, 1, combine=False)
    return c, icon


def reflector(x, ys):
    """White box with one cell per button, its floor around the LEDs. Half a turn makes the other side.

    An M3x12 from under the base goes through the board and into its boss, and holds both.
    """
    top, t = TOP - LID - BOX_GAP, BOX_T
    b = box(x - CELL_W / 2 - t, x + CELL_W / 2 + t, min(ys) - CELL_H / 2 - t, max(ys) + CELL_H / 2 + t, BOX_Z, top)
    out = 1 if x > 0 else -1
    for y in ys:
        b = b.cut(cbox(x, y, CELL_W, CELL_H, BOX_Z + t, top + 1)).cut(cyl(x, y, 0, top, LED_HOLE))
        b = b.cut(cbox(x + out * (CELL_W / 2 + t / 2), y, 2, 3, top - 2, top + 1))  # wire of the copper tape
    if len(ys) > 1:
        hx, hy = out * PCB_HOLES[3][0], PCB_HOLES[3][1]
        b = b.union(cyl(hx, hy, BOX_Z, PCB_SEAT + 13, 7)).cut(cyl(hx, hy, 0, PCB_SEAT + 12.4, M3_TAP))
    return b


def strap(name):
    (x0, x1), y, w, z, feet = STRAPS[name]
    s = box(x0 - 3.5, x1 + 3.5, y - w / 2, y + w / 2, z, z + STRAP_T).edges("|Z").fillet(2)
    for x in (x0, x1):
        s = s.cut(cyl(x, y, 0, TOP, M3_FREE))
    if feet:
        a, b, y0, y1, low = feet
        for side in (-1, 1):
            s = s.union(box(*sorted(((x0 + x1) / 2 + side * a, (x0 + x1) / 2 + side * b)), y0, y1, low, z + 0.1))
    return s


def post(x, y, top):
    """Screw post tied to the nearest side wall, and to the front or back one when close."""
    sx, sy = (1 if x > 0 else -1), (1 if y > D / 2 else -1)
    p = cyl(x, y, FLOOR - 0.1, top, 8).union(box(*sorted((x, x + sx * 6)), y - 2, y + 2, FLOOR - 0.1, top))
    if min(y, D - y) < 10:
        p = p.union(box(x - 2, x + 2, *sorted((y, y + sy * 6)), FLOOR - 0.1, top))
    return p.intersect(outline(0.5, 0, TOP))


def base():
    wall_top = DECK - LID
    b = outline(0, 0, wall_top).faces("<Z").edges().chamfer(0.6)
    b = b.union(outline(0, 5, TOP - LID).intersect(box(-W, W, -1, STRIP, 0, TOP)))
    b = b.cut(outline(WALL, FLOOR, TOP))

    for x, y in STRIP_SCREWS:
        b = b.union(post(x, y, SCREW_POST_TOP))
        b = b.cut(cyl(x, y, -1, 30, M3_FREE)).cut(cyl(x, y, -1, STRIP_SEAT, M3_HEAD))
    for x, y in DECK_SCREWS:
        foot = cyl(x, y, FLOOR - 0.1, DECK_SEAT + 2, 10).intersect(outline(0.5, 0, TOP))
        b = b.union(post(x, y, wall_top)).union(foot)
        b = b.cut(cyl(x, y, -1, 30, M3_FREE)).cut(cyl(x, y, -1, DECK_SEAT, M3_HEAD))

    for x, y in PCB_HOLES:
        b = b.union(cyl(x, y, FLOOR - 0.1, PCB_Z, 9.5)).cut(cyl(x, y, -1, PCB_Z + 1, M3_FREE))
        b = b.cut(cyl(x, y, -1, PCB_SEAT, M3_HEAD))
    for x, y in DECK_POSTS:
        b = b.union(cyl(x, y, FLOOR - 0.1, wall_top, 6).intersect(outline(0.5, 0, TOP)))
    for x, y in FEET:
        b = b.cut(cyl(x, y, -1, 0.8, 10.5))

    # Fixed end of the load cell, screwed from below
    x0 = -CELL_L / 2
    for side in (-1, 1):
        y = CELL_Y + side * (MOUNT_W - RIB_T) / 2
        rib = cbox(0, y, W - 2 * WALL + 0.2, RIB_T, FLOOR - 0.1, RIB_TOP)
        for sx in (-1, 1):
            rib = rib.cut(cbox(sx * (PASS[0] + PASS[1]) / 2, y, PASS[1] - PASS[0], 10, PASS[2], 30))
            b = b.union(cbox(sx * 47, CELL_Y, 12, 6, FLOOR - 0.1, FLOOR + 4).cut(   # zip tie for the wires
                cbox(sx * 47, CELL_Y, 20, 3.4, FLOOR, FLOOR + 2.2)))
        b = b.union(rib)
    b = b.union(box(x0 - 2, x0 + MOUNT_L, CELL_Y - MOUNT_W / 2, CELL_Y + MOUNT_W / 2, FLOOR - 0.1, CELL_Z))
    for h in CELL_HOLES:
        b = b.cut(slot(x0 + h, CELL_Y, -1, CELL_Z + 1, CELL_SCREW)).cut(slot(x0 + h, CELL_Y, -1, CELL_HEAD_H, CELL_HEAD))

    # Battery and HX711 pockets, open in the middle of each short side for the wires
    for (l, w, x, y), h in ((BATT, 6.0), (HX711, 3.0)):
        ring = cbox(x, y, l + 2.4, w + 2.4, FLOOR - 0.1, FLOOR + h).cut(cbox(x, y, l, w, FLOOR, FLOOR + h + 1))
        b = b.union(ring.cut(cbox(x, y, l + 5, w - 9, FLOOR, FLOOR + h + 1)))

    for (x0, x1), y, _, z, _ in STRAPS.values():      # M3x8 from above
        for x in (x0, x1):
            b = b.union(cyl(x, y, FLOOR - 0.1, z, 7)).cut(cyl(x, y, max(FLOOR, z - 7), z + 1, M3_TAP))

    # HW-373: raised pad with its USB-C through the back wall and a stop behind it
    l, w, x = CHARGER
    y1 = D - WALL
    z = FLOOR + CHARGER_LIFT
    pad = box(x - w / 2 - 1.6, x + w / 2 + 1.6, y1 - l - 2, y1 + 0.1, FLOOR - 0.1, z + 4)
    pad = pad.cut(box(x - w / 2, x + w / 2, y1 - l, y1 + 1, z, z + 9))
    pad = pad.cut(box(x - w / 2 + 3, x + w / 2 - 3, y1 - l - 3, y1 - l + 1, z, z + 9))  # wires
    b = b.union(pad)
    uz = z + 1.6 + 1.6
    b = b.cut(cbox(x, D - 2, 12.5, 12, uz - 3.4, uz + 3.6).intersect(box(-W, W, y1 - 0.01, D + 5, 0, 30)))

    # Rocker switch, wall thinned so its clips hold
    rw, rh, rx, rz = ROCKER
    b = b.cut(box(rx - rw / 2, rx + rw / 2, y1 - 1, D + 1, rz - rh / 2, rz + rh / 2))
    b = b.cut(box(rx - rw / 2 - 2, rx + rw / 2 + 2, y1 - 1, D - 1.5, rz - rh / 2 - 1.5, rz + rh / 2 + 1.5))

    # One connector for the harness to the machine
    cx, cz, hole = HARNESS
    b = b.cut(cq.Workplane("XZ", origin=(cx, D + 1, cz)).circle(hole / 2).extrude(6))
    t = cq.Workplane("XZ", origin=(45.5, D + 0.01, cz)).text("CAFETERA", 4, 0.41, combine=False)
    b = b.cut(t.rotate((45.5, 0, 0), (45.5, 0, 1), 180).translate((0, 2 * D + 0.02 - 0.41, 0)))

    # Buzzer holes in the left wall, in front of the buzzer
    for i in range(4):
        b = b.cut(cq.Workplane("YZ").circle(1.0).extrude(10).translate((-W / 2 - 5, 38 + 3 * i, 13)))
    return b


def hole(grow):
    """Deck opening for the bar and the ribs of the plate: x0, x1, half width."""
    return (SPINE_X - HOLE_CLR - grow, CELL_L / 2 + HOLE_CLR + grow,
            CELL_S / 2 + SPINE[0] + SPINE[1] + HOLE_CLR + grow)


def hole_box(grow, z0, z1):
    x0, x1, h = hole(grow)
    return box(x0, x1, CELL_Y - h, CELL_Y + h, z0, z1)


def deck():
    """Flat underneath. The tongue goes under the strip, with a dam where nobody sees it."""
    z0, i = DECK - LID, WALL + LIP_GAP
    s = outline(0, z0, DECK).intersect(box(-W, W, STRIP + 0.2, D + 1, 0, TOP))
    s = s.union(box(-W / 2 + i, W / 2 - i, 38.2, STRIP + 1, z0, DECK))
    s = s.union(box(-W / 2 + i, W / 2 - i, 38.2, 39.4, DECK - 0.1, DECK + 1.8))
    s = s.union(hole_box(1.2, DECK - 0.1, DECK + 1)).cut(hole_box(0, 0, TOP))
    for x, y in DECK_SCREWS:
        s = s.cut(cyl(x, y, 0, TOP, M3_FREE)).cut(nut(x, y, DECK_NUT, TOP))
    return s


def lid():
    z0 = TOP - LID
    front = box(-W, W, -1, STRIP, 0, TOP + 1)
    s = outline(0, z0, TOP).faces(">Z").edges().chamfer(EDGE).intersect(front)
    i = WALL + LIP_GAP
    s = s.union(outline(i, z0 - LIP_H, z0 + 0.1).cut(outline(i + LIP_T, z0 - LIP_H - 1, z0))
                .intersect(box(-W, W, -1, 37.4, 0, TOP)))
    s = s.union(box(-W / 2 + i, W / 2 - i, STRIP - 1.8, STRIP, DECK + 0.2, z0 + 0.1))   # closes the step
    for x, y in STRIP_SCREWS:
        s = s.union(cyl(x, y, SCREW_POST_TOP + 0.2, z0 + 0.1, 8).intersect(outline(i, 0, TOP)))
        inward = -1 if x > 0 else 1
        s = s.cut(cyl(x, y, 0, STRIP_SEAT + 12.6, M3_FREE)).cut(nut(x, y, STRIP_NUT, STRIP_NUT + NUT_T))
        s = s.cut(box(*sorted((x, x + inward * 8)), y - NUT_AF / 2, y + NUT_AF / 2, STRIP_NUT, STRIP_NUT + NUT_T))
        s = s.cut(cyl(x, y, TOP - 6.5, TOP + 1, ACRYLIC_TAP))

    # Glass recess from inside, window through
    gx0, gx1 = USB_X - GLASS[3] - 0.6, USB_X - GLASS[2] + 0.6
    gy0, gy1 = REAR_Y - GLASS[1] - 0.6, REAR_Y - GLASS[0] + 0.6
    s = s.cut(box(gx0, gx1, gy0, gy1, z0 - 1, TOP - WINDOW_T))
    wx, wy, wl, ww = window()
    s = s.cut(cbox(wx, wy, wl, ww, z0 - 1, TOP + 1))

    for x, y, label in PADS:
        cut, icon = button(x, y, label)
        s = s.cut(cut).cut(icon)
    for side in (-1, 1):  # the lip makes way for the reflectors
        s = s.cut(cbox(side * PADS[2][0], 21, CELL_W + 2 * BOX_T + 0.4, 34.2, z0 - LIP_H - 1, z0))
    return s


def acrylic():
    y1 = STRIP - 0.3
    a = (box(-W / 2 + EDGE, W / 2 - EDGE, EDGE, y1, TOP, TOP + ACRYLIC_T)
         .edges("|Z and <Y").fillet(CORNER - EDGE).edges("|Z and >Y").fillet(0.5))
    for x, y in STRIP_SCREWS:
        a = a.cut(cyl(x, y, TOP - 1, TOP + ACRYLIC_T + 1, 2.4))
    return a


def plate():
    p = cbox(0, CELL_Y, PLATE_W, PLATE_D, PLATE_Z, PLATE_Z + PLATE_T).edges("|Z").fillet(3)
    x1 = CELL_L / 2
    gap, t, low = SPINE
    y = CELL_S / 2 + gap
    p = p.union(box(x1 - MOUNT_L, x1, CELL_Y - y - t, CELL_Y + y + t, CELL_Z + CELL_S, PLATE_Z + 0.1))
    for side in (-1, 1):
        rib = cbox((SPINE_X + x1) / 2, CELL_Y + side * (y + t / 2), x1 - SPINE_X, t, low, PLATE_Z + 0.1)
        p = p.union(rib)
    top = PLATE_Z + PLATE_T
    for h in CELL_HOLES:
        p = p.cut(slot(x1 - h, CELL_Y, 0, top + 1, CELL_SCREW)).cut(slot(x1 - h, CELL_Y, top - CELL_HEAD_TOP, top + 1, CELL_HEAD))
        p = p.cut(slot(h - x1, CELL_Y, 0, PLATE_Z + 1.4, CELL_HEAD))      # room for nuts on the fixed end
    for side in (-1, 1):
        for y in COVER_SCREWS:
            p = p.cut(side_rod(side * (COVER_SEAT - 12.5), side * W, y, COVER_SCREW_Z, ACRYLIC_TAP))
    return p


def cover():
    y0 = STRIP + PLAT_GAP_Y
    top = PLATE_Z + PLATE_T + SKIN
    c = box(-W / 2, W / 2, y0, D, PLATE_Z, top)
    c = c.edges("|Z and >Y").fillet(CORNER).edges("|Z and <Y").fillet(1.5).faces(">Z").edges().chamfer(0.5)
    c = c.cut(cbox(0, CELL_Y, PLATE_W + 0.5, PLATE_D + 0.5, PLATE_Z - 1, PLATE_Z + PLATE_T).edges("|Z").fillet(3))
    for side in (-1, 1):
        for y in COVER_SCREWS:
            c = c.cut(side_rod(side * 50, side * W, y, COVER_SCREW_Z, 2.3))
            c = c.cut(side_rod(side * COVER_SEAT, side * W, y, COVER_SCREW_Z, 4.4))
    return c


def components():
    """Stand-ins of the real parts in their places. The board itself comes from KiCad's STEP if present."""
    zt = PCB_Z + PCB_T
    out = {}
    step = OUT.parent / "pcb_tht" / "tools" / "_board.step"
    if step.exists():
        s = cq.importers.importStep(str(step))
        bb = s.val().BoundingBox() if s.size() == 1 else cq.Compound.makeCompound(s.vals()).BoundingBox()
        comp = cq.Compound.makeCompound(s.vals())
        # KiCad STEP: X = KX, Y = -KY, board underside near Z = 0
        out["pcb"] = cq.Workplane().add(comp.translate(cq.Vector(-145, 157, PCB_Z - STEP_Z0)))
    else:
        out["pcb"] = box(*PCB, PCB_Z, zt)
    lz = zt + SOCKET
    out["lilygo"] = box(USB_X - 58.846, USB_X, REAR_Y - 25.5, REAR_Y, lz, lz + LILY_T).union(
        box(USB_X - GLASS[3], USB_X - GLASS[2], REAR_Y - GLASS[1], REAR_Y - GLASS[0], lz + LILY_T, lz + LILY_T + STACK))
    out["lilygo"] = out["lilygo"].union(box(USB_X - 52, USB_X, 12, 30, lz - 3.6, lz))  # parts on its back
    for i, y in enumerate((32.5, 32.5 - 22.86)):
        out[f"tira{i + 1}"] = box(-21.8, 13.9, y - 1.25, y + 1.25, zt, lz)
    # JST plugs on the rear connectors, with room for the wires to bend
    out["plugs"] = box(-35, 37, 49, 55.5, zt, zt + 12.5)
    out["celda"] = cbox(0, CELL_Y, CELL_L, CELL_S, CELL_Z, CELL_Z + CELL_S)
    out["bateria"] = cbox(BATT[2], BATT[3], 41, 25.5, FLOOR, FLOOR + 10.5)
    out["hx711"] = cbox(HX711[2], HX711[3], 37, 21, FLOOR, FLOOR + 2.7).union(  # 1.1 mm of solder under it
        cbox(HX711[2], HX711[3], 29, 16, FLOOR, FLOOR + 5))
    l, w, x = CHARGER
    z = FLOOR + CHARGER_LIFT
    out["cargador"] = box(x - 8.75, x + 8.75, D - WALL - 28, D - WALL, z, z + 1.6).union(
        box(x - 4.5, x + 4.5, D - WALL - 7, D - WALL + 1.2, z + 1.6, z + 4.8))
    rw, rh, rx, rz = ROCKER
    out["interruptor"] = box(rx - 6.6, rx + 6.6, D - 18, D, rz - 4.2, rz + 4.2).union(
        box(rx - 7.5, rx + 7.5, D, D + 2, rz - 5.25, rz + 5.25))
    # Nuts and screw tips inside, at their real size. The cell ones are only there if it has M5 threads
    nuts = [nut(x, y, DECK_NUT, DECK_NUT + 2.4, 5.5) for x, y in DECK_SCREWS]
    nuts += [nut(x, y, zt, zt + 2.4, 5.5).union(cyl(x, y, zt, PCB_SEAT + 8, 3)) for x, y in PCB_HOLES[:2]]
    nuts += [nut(h - CELL_L / 2, CELL_Y, CELL_Z + CELL_S, CELL_Z + CELL_S + 3.2, 7) for h in CELL_HOLES]
    nuts += [cyl(x, STRAPS[n][1], STRAPS[n][3] + STRAP_T, STRAPS[n][3] + STRAP_T + 3, 5.5) for n in STRAPS for x in STRAPS[n][0]]
    out["tuercas"] = cq.Workplane().add(cq.Compound.makeCompound([v for n in nuts for v in n.vals()]))
    cx, cz, _ = HARNESS
    back = cq.Workplane("XZ", origin=(cx, D, cz))
    out["arnes"] = back.circle(6).extrude(24).union(back.workplane(offset=WALL).circle(8).extrude(4)).union(
        cq.Workplane("XZ", origin=(cx, D + 35, cz)).circle(8).extrude(35))
    return out


STEP_Z0 = 0.0


def vol(a, b):
    a = cq.Compound.makeCompound(a.vals())
    b = cq.Compound.makeCompound(b.vals())
    r = a.intersect(b)
    return r.Volume() if r else 0.0


def check(parts, comps):
    """No printed part may overlap another one or a component, and the platform must float."""
    bad = []
    names = list(parts)
    for i, a in enumerate(names):
        if parts[a].solids().size() != 1:
            bad.append(f"{a}: {parts[a].solids().size()} solids")
        for b in names[i + 1:]:
            v = vol(parts[a], parts[b])
            if v > 0.5:
                bad.append(f"{a} / {b}: {v:.1f} mm3")
        for c, shape in comps.items():
            v = vol(parts[a], shape)
            if v > 0.5:
                bad.append(f"{a} / {c}: {v:.1f} mm3")
    cn = list(comps)
    for i, a in enumerate(cn):
        for b in cn[i + 1:]:
            if {a, b} <= {"pcb", "lilygo", "tira1", "tira2", "plugs"}:
                if (a, b) != ("pcb", "lilygo"):
                    continue
            v = vol(comps[a], comps[b])
            if v > 0.5:
                bad.append(f"{a} / {b}: {v:.1f} mm3")
    # Bent, pushed or tilted by TRAVEL, the platform must still touch nothing but the cell
    down, side, tilt = TRAVEL
    pivot = (CELL_L / 2 - MOUNT_L / 2, CELL_Y, CELL_Z + CELL_S)
    moves = {f"moved {d}": (lambda q, d=d: q.translate(d))
             for d in ((0, 0, -down), (side, 0, 0), (-side, 0, 0), (0, side, 0), (0, -side, 0))}
    for axis in ((1, 0, 0), (0, 1, 0)):
        for a in (tilt, -tilt):
            end = tuple(p + v for p, v in zip(pivot, axis))
            moves[f"tilted {a} around {axis}"] = lambda q, a=a, end=end: q.rotate(pivot, end, a)
    fixed = {n: p for n, p in {**parts, **comps}.items() if n not in ("soporte", "plataforma", "celda")}
    for what, move in moves.items():
        for m in ("soporte", "plataforma"):
            moved = move(parts[m])
            for n, other in fixed.items():
                v = vol(moved, other)
                if v > 0.01:
                    bad.append(f"{m} {what} hits {n}: {v:.2f} mm3")
    # The bar only touches its mount: 4 mm free below, 2 mm on the sides
    bar = cbox(MOUNT_L / 2, CELL_Y, CELL_L - MOUNT_L - 0.2, CELL_S + 4, CELL_Z - 4, CELL_Z + CELL_S)
    for n, other in fixed.items():
        v = vol(bar, other)
        if v > 0.01:
            bad.append(f"celda too close to {n}: {v:.2f} mm3")
    return bad


def export(p, name):
    cq.exporters.export(p, str(OUT / f"{name}.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(p, str(OUT / f"{name}.step"))


def main():
    parts = {"base": base(), "tapa": lid(), "cubierta": deck(), "soporte": plate(), "plataforma": cover(), "acrilico": acrylic(),
             "reflector_i": reflector(-PADS[2][0], (PADS[0][1], PADS[1][1])), "reflector_d": reflector(PADS[2][0], (PADS[2][1], PADS[3][1])),
             **{f"grapa_{n}": strap(n) for n in STRAPS}}
    comps = components()
    for n, p in {**parts, **comps}.items():
        bb = cq.Compound.makeCompound(p.vals()).BoundingBox()
        print(f"{n:12} x {bb.xmin:6.1f}..{bb.xmax:6.1f}  y {bb.ymin:6.1f}..{bb.ymax:6.1f}  z {bb.zmin:5.1f}..{bb.zmax:5.1f}")
    bad = check(parts, comps)
    if bad:
        sys.exit("FAILED\n" + "\n".join(bad))
    print("fit ok")
    for n, p in parts.items():
        cq.exporters.export(p, str(OUT / "preview" / f"{n}.stl"), tolerance=0.05)
        if n == "reflector_i" or n.startswith("grapa_"):
            continue
        if n == "acrilico":
            cq.exporters.exportDXF(p.faces(">Z").wires(), str(OUT / "acrilico.dxf"))
            continue
        if n in ("tapa", "plataforma", "soporte"):
            p = p.rotate((0, 0, 0), (1, 0, 0), 180)
        p = p.translate((0, 0, -p.val().BoundingBox().zmin))
        export(p, n.removesuffix("_d"))
    flat = []
    for i, n in enumerate(STRAPS):
        s = strap(n).rotate((0, 0, 0), (1, 0, 0), 180)
        bb = s.val().BoundingBox()
        flat.append(s.translate((-bb.center.x, 14 * i, -bb.zmin)).translate((0, -bb.center.y, 0)).val())
    export(cq.Workplane().add(cq.Compound.makeCompound(flat)), "grapas")
    cut, icon = button(0, 0, "+")
    tile = cbox(0, 0, CELL_W + 7, CELL_H + 7, TOP - LID, TOP).cut(cut).cut(icon)
    export(tile.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, TOP)), "prueba_tapa")
    export(reflector(0.001, (0,)).translate((0, 0, -BOX_Z)), "prueba_reflector")
    for n in ("pcb", "lilygo"):
        cq.exporters.export(comps[n], str(OUT / "preview" / f"{n}.stl"), tolerance=0.4, angularTolerance=0.8)
    rest = cq.Workplane().add(cq.Compound.makeCompound([v for n, c in comps.items() if n not in ("pcb", "lilygo", "plugs") for v in c.vals()]))
    # What shines through the lid, and the painted symbols
    glow = [cyl(x + a, y + b, TOP - 1.2, TOP - 0.05, DOT_D) for x, y, _ in PADS for a, b in dots()]
    marks = [button(*p)[1].intersect(box(-W, W, 0, D, 0, TOP - 0.1)) for p in PADS]
    for n, shapes in (("puntos", glow), ("simbolos", marks)):
        both = cq.Workplane().add(cq.Compound.makeCompound([v for s in shapes for v in s.vals()]))
        cq.exporters.export(both, str(OUT / "preview" / f"{n}.stl"), tolerance=0.05)
    cq.exporters.export(rest, str(OUT / "preview" / "modulos.stl"), tolerance=0.1)


if __name__ == "__main__":
    main()

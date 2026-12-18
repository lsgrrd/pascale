"""Parametric case for the LilyGo T-Display-S3 AMOLED (1.91") sitting on top of the espresso machine.

Two printed parts:
  front.stl            bezel tray that holds the board face down (print face down, no supports)
  stand_usb_*.stl      hollow wedge the bezel screws onto; wires go into it and out the back notch
                       (print on its base, no supports). Pick the variant matching where the
                       USB-C end of the board is when the screen reads upright.

Scale version: stand_scale_*.stl adds a tray behind the stand holding a bar load cell, and
  platform.stl (print top face down) sits on it. Cell fixed end: 2x M4x8..10 from below; platform
  to the free end: 2x M4x10 from the top. The HX711 goes loose in the tray.

Assembly: board face down into front.stl, wires through the stand's plate opening and out the
back notch, then 4x M3x16..20 screws from the front into the stand.
All screws are socket or pan head; their heads sit in counterbores.

Run:  python case.py        (needs: pip install cadquery)
Board coordinates come from LilyGo's DXF (drawn from the component/back side) and STEP model:
x across the board (0..25.5), y along it (USB end at y=0), Z from the front face of the case
toward the back.
"""
import math
import pathlib

import cadquery as cq
from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
from OCP.gp import gp_Trsf

OUT = pathlib.Path(__file__).parent

# ---------------- Board (from LilyGo DXF/STEP) ----------------
PCB_W, PCB_L = 25.5, 58.8
PCB_T = 1.1
STACK = 5.5                           # PCB front face -> top of display glass
GLASS_Y = (4.86, 58.18)               # glass extent along y
ACTIVE_W, ACTIVE_L = 19.8, 44.22      # visible AMOLED area
BUTTONS = [(3.96, 2.2), (21.54, 2.2)] # IO21 / IO0 tact switches (front side, USB end)
BUTTON_TOP = 2.2                      # switch height above PCB front
USB_TOP = 3.5                         # USB-C receptacle height above PCB front
QWIIC_CORNER = (21.3, 3.3)            # back-side connector to keep posts away from

# ---------------- Fit / print ----------------
CLR = 0.3            # gap around the PCB
WALL = 2.0
FRONT_T = 1.6        # front plate thickness
WINDOW_MARGIN = 0.8  # window larger than the active area on each side
WINDOW_SHIFT = 0.0   # move the window along the board if the image looks off-centre
WINDOW_CHAMFER = 0.8
BAY = 7.2            # screw bay at each end of the bezel
DEPTH = 13.5         # bezel tray depth (front face to back rim)
TAB_T = 0.8          # flex button thickness
BUTTON_GAP = 0.3     # plunger to switch gap at rest
USB_HOLE = True      # opening for a USB-C plug (programming)
USB_HOLE_W, USB_HOLE_H = 12.5, 7.5

SCREW_CLEAR = 3.4    # M3 through the bezel
M3_HEAD_D, M3_HEAD_H = 6.5, 3.5  # counterbores, fit socket and pan heads
M4_HEAD_D, M4_HEAD_H = 8.5, 4.5
SCREW_PILOT = 2.6    # M3 self-tapping into the stand
BOSS_D = 8.0

# ---------------- Stand ----------------
TILT = 30.0          # screen tilt back from vertical, degrees
PLATE_T = 3.0        # stand plate the bezel screws onto
BASE_T = 4.0
SHELL = 2.4
BACK_EXTRA = 6.0     # extra stand depth behind the plate (room for screw tips and wires)
BOSS_L = 6.0         # screw boss length behind the plate
POST = 2.2           # posts pressing the PCB back corners
POST_PRELOAD = 0.2
WIRE_NOTCH_W, WIRE_NOTCH_H = 18.0, 10.0
MAGNET_D, MAGNET_H = 10.2, 3.2   # pockets for 10x3 mm magnets / bumpers (0 to disable)

# ---------------- Cherry MX keys (one on each side of the screen, pressed downward) ----------------
KEYS = True
KEY_W = 24.0         # width of each side wing
KEY_H = 18.0         # wing deck height
KEY_Y = 15.0         # switch centre measured from the front of the stand
MX_HOLE = 14.0       # plate cutout; printed holes come out small, try 14.1 if the switch is tight
MX_PLATE = 1.5       # plate thickness where the switch clips snap
MX_POCKET = 15.6     # room under the plate for the clips, housing, pins and wires

# ---------------- Scale behind the stand (stand_scale_*.stl + platform.stl) ----------------
PLAT_W, PLAT_D = 110.0, 110.0  # platform size, X x Y; fits the V60 stand base (95 x 105) either way round
PLAT_T = 5.0
PLAT_GAP = 2.0       # platform to stand / tray clearance
CELL_L, CELL_H = 75.0, 12.7    # bar load cell (YZC-131 5 kg)
CELL_HOLES = (5.0, 20.0)       # hole centres measured from each end
CELL_SCREW = 4.5     # M4 clearance; holes are slots so +-1.5 mm of spacing error still fits
SLOT = 3.0
FIX_SPACER = 4.0     # raises the fixed end so the cell can bend
FREE_SPACER = 4.0    # platform block on the free end
MOUNT_L, MOUNT_W = 24.0, 16.0  # spacer blocks
STOP_GAP = 1.0       # overload stops under the platform corners
CABLE_HOLE_W, CABLE_HOLE_H = 12.0, 8.0  # power / sensors exit in the tray's back wall
HX711_SIZE = (38.5, 23.5)    # cradle fits the common 22x22 .. 37x21 HX711 boards
CHARGER_SIZE = (28.5, 18.5)  # HW-373 (TP4056 USB-C) power input, length x width, USB-C in the back wall
CHARGER_X = 15.0             # charger centre across the tray
POCKET_WALL, POCKET_H = 1.2, 3.0
CHARGER_LIFT = 2.0           # raises the charger so a USB-C plug clears the tray floor

# Pour-over (V60) stand that sits on the platform; preview only
V60_BASE = (105.0, 95.0)     # X (across the post) x Y (along the arm)
V60_TOP = (150.0, 120.0)
V60_POST_W = 60.0
V60_HEIGHT = 80.0            # base to top of the top plate (the stock stand adjusts 140-190)
V60_T = 2.0
V60_POST_FRONT = True       # post next to the screen, arm reaching back

# ---------------- Derived ----------------
X0, X1 = -CLR - WALL, PCB_W + CLR + WALL              # bezel outer, across
Y0, Y1 = -CLR - BAY - WALL, PCB_L + CLR + BAY + WALL  # bezel outer, along
OUT_W, OUT_L = X1 - X0, Y1 - Y0
PCB_FRONT_Z = FRONT_T + STACK
PCB_BACK_Z = PCB_FRONT_Z + PCB_T
SCREWS = [(2.2, -4.6), (PCB_W - 2.2, -4.6), (2.2, PCB_L + 4.6), (PCB_W - 2.2, PCB_L + 4.6)]


def box(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def cyl(x, y, z0, z1, d):
    return cq.Workplane("XY").circle(d / 2).extrude(z1 - z0).translate((x, y, z0))


def front():
    body = box(X0, X1, Y0, Y1, 0, DEPTH).edges("|Z").fillet(2.5).faces("<Z").edges().chamfer(0.6)
    body = body.cut(box(-CLR, PCB_W + CLR, -CLR - BAY, PCB_L + CLR + BAY, FRONT_T, DEPTH + 1))

    # M3 screws in the end bays, heads sunk into the front
    for x, y in SCREWS:
        body = body.union(cyl(x, y, 0, DEPTH, BOSS_D))
        body = body.cut(cyl(x, y, -1, DEPTH + 1, SCREW_CLEAR))
        body = body.cut(cyl(x, y, -1, M3_HEAD_H, M3_HEAD_D))

    # Display window, centred on the glass, chamfered toward the front
    cy = (GLASS_Y[0] + GLASS_Y[1]) / 2 + WINDOW_SHIFT
    ww, wl = ACTIVE_W + 2 * WINDOW_MARGIN, ACTIVE_L + 2 * WINDOW_MARGIN
    c = WINDOW_CHAMFER
    window = (cq.Workplane("XY").workplane(offset=-0.01).center(PCB_W / 2, cy)
              .rect(ww + 2 * c, wl + 2 * c).workplane(offset=c).rect(ww, wl).loft())
    window = window.union(box(PCB_W / 2 - ww / 2, PCB_W / 2 + ww / 2, cy - wl / 2, cy + wl / 2, 0, FRONT_T + 1))
    body = body.cut(window)

    # Flex tabs over the two board buttons: hinge toward the centre, free end at the long wall
    plunger_top = PCB_FRONT_Z - BUTTON_TOP - BUTTON_GAP
    for bx, by in BUTTONS:
        left = bx < PCB_W / 2
        free, root = (0.5, 10.5) if left else (PCB_W - 0.5, PCB_W - 10.5)
        tx0, tx1 = min(free, root), max(free, root)
        ty0, ty1 = by - 2.0, by + 2.0
        s = 0.5
        slot_x0, slot_x1 = (tx0 - s, tx1) if left else (tx0, tx1 + s)
        slot = box(slot_x0, slot_x1, ty0 - s, ty1 + s, -1, FRONT_T + 1).cut(box(tx0, tx1, ty0, ty1, -2, FRONT_T + 2))
        body = body.cut(slot)
        body = body.cut(box(tx0, tx1, ty0, ty1, TAB_T, FRONT_T + 0.01))
        body = body.union(cyl(bx, by, TAB_T - 0.01, plunger_top, 2.6))

    if USB_HOLE:
        uz = PCB_FRONT_Z - USB_TOP / 2
        body = body.cut(box(PCB_W / 2 - USB_HOLE_W / 2, PCB_W / 2 + USB_HOLE_W / 2, Y0 - 1, -CLR - BAY + 0.1,
                            max(FRONT_T, uz - USB_HOLE_H / 2), uz + USB_HOLE_H / 2))
    return body


def place(usb_left):
    """Matrix taking bezel coordinates to stand/world coordinates (X along, Y depth, Z up)."""
    a = math.radians(TILT)
    s, c = math.sin(a), math.cos(a)
    u = (0, s, c)       # up the slope
    n = (0, -c, s)      # out of the screen
    p0 = (0, 0, BASE_T + PLATE_T * s)  # bottom edge of the plate's front face
    # Bezel x -> u, y -> X, Z -> -n (a proper rotation); optionally turned 180 deg in the screen plane
    sx, sy = (1, 1) if usb_left else (-1, -1)
    cx, cy = PCB_W / 2, PCB_L / 2
    cols = [[sx * u[i] for i in range(3)], [sy * (1, 0, 0)[i] for i in range(3)], [-n[i] for i in range(3)]]
    # world = p0 + (x - X0) u + (y - cy) X + (DEPTH - Z) n, with x,y mirrored about the centre if flipped
    t = [p0[i] + (cx - X0) * u[i] + DEPTH * n[i] - sx * cx * u[i] - sy * cy * (1, 0, 0)[i] for i in range(3)]
    m = gp_Trsf()
    m.SetValues(*[v for i in range(3) for v in (cols[0][i], cols[1][i], cols[2][i], t[i])])
    return m, u, n, p0


def moved(wp, m):
    return cq.Workplane().add(cq.Shape.cast(BRepBuilderAPI_Transform(wp.val().wrapped, m, True).Shape()))


def profile():
    """Key points of the stand's side profile, as (Y, Z)."""
    _, u, n, p0 = place(True)

    def add(p, v, k):
        return (p[1] + v[1] * k, p[2] + v[2] * k)

    P0 = (p0[1], p0[2])
    P1 = add(p0, u, OUT_W)
    P0b = add(p0, n, -PLATE_T)
    P1b = (P1[0] + u[2] * PLATE_T, P1[1] - u[1] * PLATE_T)
    A_low = add(p0, n, DEPTH)
    return P0, P1, P0b, P1b, A_low, P1b[0] + BACK_EXTRA


def key_centres():
    A_low = profile()[4]
    return [(side * (OUT_L / 2 + KEY_W / 2), A_low[0] + KEY_Y) for side in (-1, 1)]


def slot(x, y, z0, z1, d, travel=SLOT):
    """Hole elongated along X."""
    return cyl(x - travel / 2, y, z0, z1, d).union(cyl(x + travel / 2, y, z0, z1, d)).union(
        box(x - travel / 2, x + travel / 2, y - d / 2, y + d / 2, z0, z1))


def scale_dims():
    """Platform extent and the Z levels of the load cell stack."""
    y_back = profile()[5]
    y0 = y_back + PLAT_GAP
    cell_z = BASE_T + FIX_SPACER
    plat_z = cell_z + CELL_H + FREE_SPACER
    return y0, y0 + PLAT_D, y0 + PLAT_D / 2, cell_z, plat_z


def scale_tray(body):
    y_back = profile()[5]
    y0, y1, yc, cell_z, plat_z = scale_dims()
    w = PLAT_W / 2
    body = body.union(box(-w, w, y_back - SHELL, y1, 0, plat_z - 1.5).edges("|Z").edges(">Y").fillet(3))
    body = body.cut(box(-w + SHELL, w - SHELL, y_back, y1 - SHELL, BASE_T, plat_z))

    # Fixed end of the load cell, screwed from below
    x_end = -CELL_L / 2
    body = body.union(box(x_end, x_end + MOUNT_L, yc - MOUNT_W / 2, yc + MOUNT_W / 2, BASE_T - 0.1, cell_z))
    for hx in CELL_HOLES:
        body = body.cut(slot(x_end + hx, yc, -1, cell_z + 1, CELL_SCREW))
        body = body.cut(slot(x_end + hx, yc, -1, M4_HEAD_H, M4_HEAD_D))

    for sx in (-1, 1):
        for sy in (y0 + 10, y1 - 10):
            body = body.union(cyl(sx * 35, sy, BASE_T - 0.1, plat_z - STOP_GAP, 6))
            if MAGNET_D:
                body = body.cut(cyl(sx * (w - 9), sy, -0.1, MAGNET_H, MAGNET_D))

    body = body.cut(box(-w + 10, -w + 10 + CABLE_HOLE_W, y1 - SHELL - 1, y1 + 1, BASE_T + 1, BASE_T + 1 + CABLE_HOLE_H))

    # HX711 cradle beside the cell, with room and gaps for the wires at both header ends
    t = POCKET_WALL
    my = y1 - 28
    hw, hd = HX711_SIZE
    hx0 = -w + SHELL + 8
    ring = box(hx0 - t, hx0 + hw + t, my - hd / 2 - t, my + hd / 2 + t, BASE_T - 0.1, BASE_T + POCKET_H)
    ring = ring.cut(box(hx0, hx0 + hw, my - hd / 2, my + hd / 2, BASE_T, BASE_T + POCKET_H + 1))
    ring = ring.cut(box(hx0 - t - 1, hx0 + hw + t + 1, my - hd / 2 + 4, my + hd / 2 - 4, BASE_T, BASE_T + POCKET_H + 1))
    body = body.union(ring)

    # USB-C power board on a raised pad, port against the back wall, wires out the inner end
    cl, cw = CHARGER_SIZE
    cx = CHARGER_X
    cy1 = y1 - SHELL
    lift = BASE_T + CHARGER_LIFT
    pad = box(cx - cw / 2 - t, cx + cw / 2 + t, cy1 - cl - t, cy1, BASE_T - 0.1, lift + POCKET_H)
    pad = pad.cut(box(cx - cw / 2, cx + cw / 2, cy1 - cl, cy1 + 1, lift, lift + 10))
    pad = pad.cut(box(cx - cw / 2 + 3, cx + cw / 2 - 3, cy1 - cl - t - 1, cy1 - cl + 0.01, lift, lift + 10))
    body = body.union(pad)
    uz = lift + 1.0 + 1.6  # PCB + half the USB-C receptacle
    return body.cut(box(cx - 6, cx + 6, cy1 - 1, y1 + 1, uz - 3.75, uz + 3.75))


def platform():
    """Weighing platform in assembly position; screwed to the free end of the cell from the top."""
    y0, y1, yc, cell_z, plat_z = scale_dims()
    w = PLAT_W / 2
    p = box(-w, w, y0, y1, plat_z, plat_z + PLAT_T).edges("|Z").fillet(3).faces(">Z").edges().chamfer(0.8)
    x_end = CELL_L / 2
    p = p.union(box(x_end - MOUNT_L, x_end, yc - MOUNT_W / 2, yc + MOUNT_W / 2, cell_z + CELL_H, plat_z + 0.1))
    top = plat_z + PLAT_T
    for hx in CELL_HOLES:
        x = x_end - hx
        p = p.cut(slot(x, yc, cell_z + CELL_H - 1, top + 1, CELL_SCREW))
        p = p.cut(slot(x, yc, top - M4_HEAD_H, top + 1, M4_HEAD_D))
    return p


def stand(usb_left, scale=False):
    m, u, n, p0 = place(usb_left)
    s, c = u[1], u[2]
    P0, P1, P0b, P1b, A_low, y_back = profile()
    outline = [(A_low[0], 0), (y_back, 0), (y_back, P1b[1]), P1b, P1, P0, A_low]
    body = cq.Workplane("YZ").polyline(outline).close().extrude(OUT_L).translate((-OUT_L / 2, 0, 0))

    yi, zt = y_back - SHELL, P1b[1] - SHELL
    t_top = (zt - BASE_T) / c
    inner = [P0b, (yi, BASE_T), (yi, zt), (P0b[0] + t_top * s, zt)]
    body = body.cut(cq.Workplane("YZ").polyline(inner).close().extrude(OUT_L - 2 * SHELL)
                    .translate((-OUT_L / 2 + SHELL, 0, 0)))

    def local(shape):
        return moved(shape, m)

    outer = cq.Workplane("YZ").polyline(outline).close().extrude(OUT_L).translate((-OUT_L / 2, 0, 0))
    for x, y in SCREWS:
        boss = local(cyl(x, y, DEPTH + PLATE_T - 0.5, DEPTH + PLATE_T + BOSS_L, BOSS_D + 1)).intersect(outer)
        body = body.union(boss)
        body = body.cut(local(cyl(x, y, DEPTH - 0.1, DEPTH + PLATE_T + BOSS_L - 1, SCREW_PILOT)))

    # Opening for the wires soldered along both long edges of the board, or for the connectors
    # of the carrier PCB (pcb/) soldered behind it, which spans y 12.5..54
    body = body.cut(local(box(-CLR, PCB_W + CLR, 12, 55, DEPTH - 1, DEPTH + PLATE_T + 1)))

    # Posts pressing the PCB back corners against the bezel (clear of the Qwiic connector)
    for px, py in [(1.7, 2.0), (1.7, PCB_L - 1.8), (PCB_W - 1.7, PCB_L - 1.8), (PCB_W - 1.7, 2.0)]:
        if math.dist((px, py), QWIIC_CORNER) < 5:
            continue
        body = body.union(local(box(px - POST / 2, px + POST / 2, py - POST / 2, py + POST / 2,
                                    PCB_BACK_Z - POST_PRELOAD, DEPTH + 0.5)))

    # Wire exit at the back; with the scale it opens into the tray instead of the table
    notch_z = BASE_T if scale else -1
    body = body.cut(box(-WIRE_NOTCH_W / 2, WIRE_NOTCH_W / 2, yi - 1, y_back + 1, notch_z, WIRE_NOTCH_H))
    if scale:
        body = scale_tray(body)

    if KEYS:
        for kx, ky in key_centres():
            side = 1 if kx > 0 else -1
            x_in, x_out = sorted((side * OUT_L / 2, side * (OUT_L / 2 + KEY_W)))
            wing = box(x_in, x_out, A_low[0], y_back, 0, KEY_H).edges("|Z").edges(">X" if side > 0 else "<X").fillet(3)
            body = body.union(wing)
            h, p = MX_HOLE / 2, MX_POCKET / 2
            body = body.cut(box(kx - h, kx + h, ky - h, ky + h, KEY_H - MX_PLATE - 0.1, KEY_H + 1))
            body = body.cut(box(kx - p, kx + p, ky - p, ky + p, BASE_T, KEY_H - MX_PLATE))
            # Tunnel for the switch wires into the stand's hollow
            tx0, tx1 = sorted((side * (OUT_L / 2 - SHELL - 1), kx))
            body = body.cut(box(tx0, tx1, ky + 4, ky + 10, BASE_T, BASE_T + 6))
            if MAGNET_D:
                body = body.cut(cyl(kx, y_back - 7, -0.1, MAGNET_H, MAGNET_D))

    if MAGNET_D:
        for x in (-OUT_L / 2 + 9, OUT_L / 2 - 9):
            for y in (A_low[0] + 8, y_back - 8):
                body = body.cut(cyl(x, y, -0.1, MAGNET_H, MAGNET_D))
    # Fill tiny voids trapped where the screw bosses meet the walls
    solid = max(body.solids().vals(), key=lambda s: s.Volume())
    return cq.Workplane().add(cq.Solid.makeSolid(solid.outerShell()))


def board(usb_left):
    """Rough board volume for the assembly preview."""
    m, *_ = place(usb_left)
    b = box(0, PCB_W, 0, PCB_L, PCB_FRONT_Z, PCB_BACK_Z).union(box(0.54, 24.95, *GLASS_Y, FRONT_T, PCB_FRONT_Z))
    return moved(b, m)


def v60_stand():
    """Pour-over stand resting on the platform, built with the post at the back then turned if needed."""
    y0, y1, yc, cell_z, plat_z = scale_dims()
    z = plat_z + PLAT_T
    bx, by = V60_BASE
    tx, ty = V60_TOP
    back = yc + by / 2
    s = box(-bx / 2, bx / 2, back - by, back, z, z + V60_T).cut(box(-30, 30, back - by / 2 - 30, back - by / 2 + 30, z - 1, z + 3))
    s = s.union(box(-V60_POST_W / 2, V60_POST_W / 2, back - V60_T, back, z, z + V60_HEIGHT))
    top = box(-tx / 2, tx / 2, back - ty, back - 15, z + V60_HEIGHT - V60_T, z + V60_HEIGHT)
    top = top.union(box(-V60_POST_W / 2, V60_POST_W / 2, back - 15, back, z + V60_HEIGHT - V60_T, z + V60_HEIGHT))
    for i in range(7):
        x = -45 + i * 15
        top = top.cut(box(x - 3, x + 3, back - ty + 15, back - 30, z + V60_HEIGHT - 5, z + V60_HEIGHT + 1))
    s = s.union(top)
    return s.rotate((0, yc, 0), (0, yc, 1), 180) if V60_POST_FRONT else s


def keycaps():
    """Switch and 1u keycap stand-ins for the preview."""
    out = cq.Workplane()
    for kx, ky in key_centres():
        out = out.union(box(kx - 7.5, kx + 7.5, ky - 7.5, ky + 7.5, KEY_H, KEY_H + 5.5))
        out = out.union(cq.Workplane("XY").workplane(offset=KEY_H + 5.5).center(kx, ky)
                        .rect(18, 18).workplane(offset=8).rect(12.5, 14).loft())
    return out


if __name__ == "__main__":
    f = front()
    cq.exporters.export(f, str(OUT / "front.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(f, str(OUT / "front.step"))
    for scale in (False, True):
        for usb_left in (True, False):
            name = f"stand{'_scale' if scale else ''}_usb_{'left' if usb_left else 'right'}"
            s = stand(usb_left, scale)
            cq.exporters.export(s, str(OUT / f"{name}.stl"), tolerance=0.02, angularTolerance=0.1)
            cq.exporters.export(s, str(OUT / f"{name}.step"))
    plat = platform()
    printable = plat.rotate((0, 0, 0), (1, 0, 0), 180)  # top face on the bed
    printable = printable.translate((0, 0, -printable.val().BoundingBox().zmin))
    cq.exporters.export(printable, str(OUT / "platform.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(printable, str(OUT / "platform.step"))
    # Assembled parts for viewer.html
    preview = OUT / "preview"
    preview.mkdir(exist_ok=True)
    m, *_ = place(True)
    cq.exporters.export(moved(f, m), str(preview / "front.stl"), tolerance=0.05)
    cq.exporters.export(board(True), str(preview / "board.stl"), tolerance=0.05)
    if KEYS:
        cq.exporters.export(keycaps(), str(preview / "keys.stl"), tolerance=0.05)
    cq.exporters.export(plat, str(preview / "platform.stl"), tolerance=0.05)
    y0, y1, yc, cell_z, plat_z = scale_dims()
    cell = box(-CELL_L / 2, CELL_L / 2, yc - CELL_H / 2, yc + CELL_H / 2, cell_z, cell_z + CELL_H)
    my, t = y1 - 28, POCKET_WALL
    hx0 = -PLAT_W / 2 + SHELL + 8
    cell = cell.union(box(hx0 + 2, hx0 + 36, my - 10.5, my + 10.5, BASE_T, BASE_T + 4))  # HX711 stand-in
    cy1 = y1 - SHELL
    cell = cell.union(box(CHARGER_X - 8.75, CHARGER_X + 8.75, cy1 - 26, cy1, BASE_T + CHARGER_LIFT, BASE_T + CHARGER_LIFT + 4.2))
    cq.exporters.export(cell, str(preview / "cell.stl"), tolerance=0.05)
    cq.exporters.export(v60_stand(), str(preview / "v60.stl"), tolerance=0.05)
    print("ok", OUT_W, OUT_L)

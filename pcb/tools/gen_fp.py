"""Writes the project footprints into lib/ramsden.pretty."""
import pathlib

import design as D

ROOT = pathlib.Path(__file__).resolve().parents[1]
LIB = ROOT / "lib" / "ramsden.pretty"


def line(x1, y1, x2, y2, layer, w=0.12):
    return (f'\t(fp_line (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) '
            f'(stroke (width {w}) (type solid)) (layer "{layer}"))\n')


def rect(x1, y1, x2, y2, layer, w=0.12):
    return (line(x1, y1, x2, y1, layer, w) + line(x2, y1, x2, y2, layer, w) +
            line(x2, y2, x1, y2, layer, w) + line(x1, y2, x1, y1, layer, w))


def text(kind, value, x, y, layer, size=1.0, hide=False):
    h = " (hide yes)" if hide else ""
    return (f'\t(property "{kind}" "{value}" (at {x:.3f} {y:.3f} 0) (layer "{layer}"){h}\n'
            f'\t\t(effects (font (size {size} {size}) (thickness {size * 0.15:.3f}))))\n')


def lilygo():
    """Both 1x14 headers of the LilyGo, origin at pin 1. The module sits on the bottom side."""
    name = "LilyGo_T-Display-S3-AMOLED_Carrier"
    s = f'(footprint "{name}"\n\t(version 20241229)\n\t(generator "ramsden_gen")\n\t(layer "F.Cu")\n'
    s += '\t(descr "LilyGo T-Display-S3 AMOLED (1.91in) 2x14 headers, 22.86 mm apart. Module mounted on the bottom side, component side facing the carrier")\n'
    s += text("Reference", "REF**", 11.43, -3.2, "F.Fab")
    s += text("Value", name, 11.43, 16.5, "F.Fab", 0.8)
    s += '\t(attr through_hole)\n'
    # Pins joined inside the module: the carrier doesn't need to link them again
    s += '\t(jumper_pad_groups ("1" "26" "27") ("12" "13") ("11" "15" "16" "24" "25"))\n'
    dx = D.HDR_X[1] - D.HDR_X[0]
    # LilyGo outline (DXF x -0.087..25.571, y -0.064..58.846) relative to pin 1 (1.289, 51.943)
    x0, x1 = -0.087 - 1.289, 25.571 - 1.289
    y0, y1 = 51.943 - 58.846, 51.943 + 0.064
    s += rect(x0, y0, x1, y1, "B.Fab", 0.1)
    # USB-C and the two connectors at the USB end, for orientation
    s += rect(12.747 - 1.289 - 4.5, 51.943 - 7.3, 12.747 - 1.289 + 4.5, y1, "B.Fab", 0.1)
    s += f'\t(fp_text user "USB-C" (at {12.747 - 1.289:.3f} {51.943 - 3.0:.3f} 0) (layer "B.Fab") (effects (font (size 0.8 0.8) (thickness 0.12)) (justify mirror)))\n'
    s += f'\t(fp_text user "ANTENNA" (at {11.43:.3f} {y0 + 1.8:.3f} 0) (layer "B.Fab") (effects (font (size 0.8 0.8) (thickness 0.12)) (justify mirror)))\n'
    for col in (0, 1):
        x = col * dx
        s += rect(x - 0.95, -0.95, x + 0.95, 13 * D.PITCH + 0.95, "F.CrtYd", 0.05)
    s += line(-1.6, -1.27, -1.6, 1.27, "F.SilkS", 0.15)
    for num, pname, _, _ in D.LILYGO_PINS:
        col = 0 if num <= 14 else 1
        i = (num - 1) % 14
        x, y = col * dx, i * D.PITCH
        shape = "rect" if num == 1 else "circle"
        s += (f'\t(pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size 1.7 1.7) (drill 1.0) '
              f'(layers "*.Cu" "*.Mask") (pinfunction "{pname}") (pintype "passive"))\n')
    s += ')\n'
    (LIB / f"{name}.kicad_mod").write_text(s)


def buzzer():
    """Huaneng MLT-8530 8.5 x 8.5 mm magnetic buzzer (LCSC C94599). Pads 3/4 are mechanical."""
    name = "Buzzer_MLT-8530"
    s = f'(footprint "{name}"\n\t(version 20241229)\n\t(generator "ramsden_gen")\n\t(layer "F.Cu")\n'
    s += '\t(descr "Huaneng MLT-8530 SMD magnetic buzzer 8.5x8.5x3 mm, land pattern from LCSC/EasyEDA")\n'
    s += text("Reference", "REF**", 0, -5.8, "F.SilkS")
    s += text("Value", name, 0, 5.8, "F.Fab")
    s += '\t(attr smd)\n'
    s += rect(-4.25, -4.25, 4.25, 4.25, "F.Fab", 0.1)
    s += f'\t(fp_circle (center 0 0) (end 1.0 0) (stroke (width 0.1) (type solid)) (fill no) (layer "F.Fab"))\n'
    for a, b in [((-2.2, -4.35), (2.2, -4.35)), ((-2.2, 4.35), (2.2, 4.35)),
                 ((-4.35, -2.2), (-4.35, 2.2)), ((4.35, -2.2), (4.35, 2.2))]:
        s += line(*a, *b, "F.SilkS", 0.12)
    s += f'\t(fp_text user "+" (at -1.6 2.6 0) (layer "F.SilkS") (effects (font (size 1.2 1.2) (thickness 0.18))))\n'
    s += rect(-4.95, -4.95, 4.95, 4.95, "F.CrtYd", 0.05)
    for num, (x, y) in [("1", (-3.6, 3.6)), ("2", (3.6, 3.6)), ("", (3.6, -3.6)), ("", (-3.6, -3.6))]:
        s += f'\t(pad "{num}" smd rect (at {x} {y}) (size 2.4 2.4) (layers "F.Cu" "F.Paste" "F.Mask"))\n'
    s += ')\n'
    (LIB / f"{name}.kicad_mod").write_text(s)


if __name__ == "__main__":
    LIB.mkdir(parents=True, exist_ok=True)
    lilygo()
    buzzer()
    print("footprints ok")

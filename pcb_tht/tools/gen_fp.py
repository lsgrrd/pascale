"""Writes the LilyGo socket footprint (module above the board, screen up) into lib/pascale.pretty."""
import pathlib

import design as D

LIB = pathlib.Path(__file__).resolve().parents[1] / "lib" / "pascale.pretty"
NAME = "LilyGo_T-Display-S3-AMOLED_Socket"


def rect(x1, y1, x2, y2, layer, w):
    return (f'\t(fp_rect (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) '
            f'(stroke (width {w}) (type solid)) (fill no) (layer "{layer}"))\n')


def text(s, x, y, layer, size=1.0, rot=0):
    return (f'\t(fp_text user "{s}" (at {x:.3f} {y:.3f} {rot}) (layer "{layer}") '
            f'(effects (font (size {size} {size}) (thickness {size * 0.15:.3f}))))\n')


def prop(kind, value, y):
    return (f'\t(property "{kind}" "{value}" (at 16.5 {y} 0) (layer "F.Fab")\n'
            f'\t\t(effects (font (size 1 1) (thickness 0.15))))\n')


def main():
    x0, x1, y0, y1 = D.MODULE
    mid = D.ROW_GAP / 2
    s = f'(footprint "{NAME}"\n\t(version 20241229)\n\t(generator "pascale_gen")\n\t(layer "F.Cu")\n'
    s += '\t(descr "LilyGo T-Display-S3 AMOLED 1.91in on two 1x14 female headers 22.86 mm apart, screen up. Origin at pin 1 (3V3)")\n'
    s += prop("Reference", "REF**", mid - 2) + prop("Value", NAME, mid + 2)
    s += '\t(attr through_hole)\n'
    # Joined inside the module, so the board doesn't have to link them again
    s += '\t(jumper_pad_groups ("1" "26" "27") ("12" "13") ("11" "15" "16" "24" "25"))\n'
    s += rect(x0, y0, x1, y1, "F.SilkS", 0.15) + rect(x0, y0, x1, y1, "F.Fab", 0.1)
    s += text("USB-C", x1 - 1.6, 16.0, "F.SilkS", 0.9, 90) + text("ANTENA", x0 + 1.6, 7.0, "F.SilkS", 0.9, 90)
    s += text("LILYGO, PANTALLA HACIA ARRIBA", 16.5, mid - 5, "F.SilkS", 1.0)
    for row in (0, 1):
        y = row * D.ROW_GAP
        s += rect(-1.27, y - 1.27, 13 * D.PITCH + 1.27, y + 1.27, "F.SilkS", 0.12)
        s += rect(-1.55, y - 1.55, 13 * D.PITCH + 1.55, y + 1.55, "F.CrtYd", 0.05)
    for num, pname, _ in D.LILYGO_PINS:
        row, i = divmod(num - 1, 14)
        x, y = i * D.PITCH, row * D.ROW_GAP
        shape = "rect" if num == 1 else "circle"
        s += (f'\t(pad "{num}" thru_hole {shape} (at {x:.3f} {y:.3f}) (size 1.8 1.8) (drill 1.0) '
              f'(layers "*.Cu" "*.Mask") (pinfunction "{pname}") (pintype "passive"))\n')
        s += text(pname.replace("IO", ""), x, y + (2.2 if row == 0 else -2.2), "F.SilkS", 0.7)
    (LIB / f"{NAME}.kicad_mod").write_text(s + ")\n")


if __name__ == "__main__":
    LIB.mkdir(parents=True, exist_ok=True)
    main()

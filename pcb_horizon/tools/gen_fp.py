"""Writes the footprint of the header for the flat cable to the LilyGo into lib/pascale.pretty."""
import pathlib

import design as D

LIB = pathlib.Path(__file__).resolve().parents[1] / "lib" / "pascale.pretty"
NAME = "LilyGo_T-Display-S3-Long_Cable"


def rect(x1, y1, x2, y2, layer, w):
    return (f'\t(fp_rect (start {x1:.3f} {y1:.3f}) (end {x2:.3f} {y2:.3f}) '
            f'(stroke (width {w}) (type solid)) (fill no) (layer "{layer}"))\n')


def text(s, x, y, layer, size=1.0, rot=0):
    return (f'\t(fp_text user "{s}" (at {x:.3f} {y:.3f} {rot}) (layer "{layer}") '
            f'(effects (font (size {size} {size}) (thickness {size * 0.15:.3f}))))\n')


def prop(kind, value, y):
    return (f'\t(property "{kind}" "{value}" (at 8.9 {y} 0) (layer "F.Fab")\n'
            f'\t\t(effects (font (size 1 1) (thickness 0.15))))\n')


def main():
    end = 14 * D.PITCH
    s = f'(footprint "{NAME}"\n\t(version 20241229)\n\t(generator "pascale_gen")\n\t(layer "F.Cu")\n'
    s += ('\t(descr "2x15 male header, 1.27 mm, for an IDC flat cable to the 2x15 header on the back of the '
          'LilyGo T-Display-S3-Long. Pin numbers as on the LilyGo (P5). Origin at pin 1")\n')
    s += prop("Reference", "REF**", -4) + prop("Value", NAME, 5)
    s += '\t(attr through_hole)\n'
    s += rect(-0.95, -0.95, end + 0.95, D.ROW + 0.95, "F.SilkS", 0.12)
    s += rect(-0.95, -0.95, end + 0.95, D.ROW + 0.95, "F.Fab", 0.1)
    # The IDC socket of the cable sits on it and is wider: nothing else may stand there
    s += rect(-2.3, -2.6, end + 2.3, D.ROW + 2.6, "F.CrtYd", 0.05)
    s += ('\t(fp_poly (pts (xy -1.6 -0.6) (xy -1.6 0.6) (xy -1.0 0)) (stroke (width 0.12) (type solid)) '
          '(fill yes) (layer "F.SilkS"))\n')
    s += text("1", -2.6, 0, "F.SilkS", 0.8) + text("30", end + 2.9, D.ROW, "F.SilkS", 0.8)
    s += text("A LILYGO: CABLE PLANO, PIN 1 CON PIN 1", end / 2, -3.3, "F.SilkS", 0.8)
    for num, pname, _ in D.LONG_PINS:
        col, row = divmod(num - 1, 2)
        shape = "rect" if num == 1 else "circle"
        s += (f'\t(pad "{num}" thru_hole {shape} (at {col * D.PITCH:.3f} {row * D.ROW:.3f}) (size 1.0 1.0) (drill 0.65) '
              f'(layers "*.Cu" "*.Mask") (pinfunction "{pname}") (pintype "passive"))\n')
    (LIB / f"{NAME}.kicad_mod").write_text(s + ")\n")


if __name__ == "__main__":
    LIB.mkdir(parents=True, exist_ok=True)
    main()

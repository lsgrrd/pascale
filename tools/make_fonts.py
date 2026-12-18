#!/usr/bin/env python3
"""Genera ui_fonts.h y zenith/face_fonts.h: DejaVu Sans Mono suavizada (4 bits por pixel) para las pantallas.

Uso: python3 tools/make_fonts.py   (necesita Pillow y la fuente DejaVu)
Fuente: DejaVu Sans Mono, licencia Bitstream Vera, https://dejavu-fonts.github.io/License.html
"""
import pathlib
from PIL import Image, ImageDraw, ImageFont

TTF = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
ROOT = pathlib.Path(__file__).resolve().parent.parent
TEXT = "".join(map(chr, range(32, 127))) + "°±·–—…¡¿áéíóúüñÁÉÍÓÚÜÑ"
NUMBERS = "0123456789.:-–° sg$"

FONTS = [  # nombre, tamaño en px, caracteres
    ("font14", 14, TEXT),
    ("font18", 18, TEXT),
    ("font44", 44, NUMBERS),
]
ZENITH_FONTS = [
    ("font20", 20, TEXT),
    ("font28", 28, TEXT + "▸"),
    ("font56", 56, "corta"),
    ("font64", 64, "0123456789.-"),
]

# Iconos como caracteres de uso privado, en una cuadrícula de 24 x 24 con trazo de 1.7
ICON_FONTS = {"font14": 18, "font18": 22}  # fuente: tamaño del icono en px


def stroke(d, s, points, width=1.7, fill=255):
    pts = [(x * s, y * s) for x, y in points]
    d.line(pts, fill=fill, width=round(width * s), joint="curve")
    r = width * s / 2
    for x, y in (pts[0], pts[-1]):
        d.ellipse((x - r, y - r, x + r, y + r), fill=fill)


def disc(d, s, x, y, r, fill=255):
    d.ellipse(((x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s), fill=fill)


def icon_time(d, s):
    disc(d, s, 12, 12, 10.1)
    disc(d, s, 12, 12, 8.5, 0)
    stroke(d, s, [(12, 7), (12, 12.3), (15.4, 14.3)])


def icon_weight(d, s):  # Pesa
    disc(d, s, 12, 5.6, 4.1)
    disc(d, s, 12, 5.6, 2.4, 0)
    stroke(d, s, [(6.6, 9.4), (17.4, 9.4), (20.6, 21), (3.4, 21), (6.6, 9.4), (17.4, 9.4)])


def icon_temp(d, s):  # Termómetro
    stroke(d, s, [(12, 5.6), (12, 15)], 9)
    disc(d, s, 12, 17.2, 5.7)
    stroke(d, s, [(12, 5.6), (12, 15)], 5.6, 0)
    disc(d, s, 12, 17.2, 4, 0)
    stroke(d, s, [(12, 9.5), (12, 17)], 2)
    disc(d, s, 12, 17.2, 2.3)


def solid(d, s, points):
    d.polygon([(x * s, y * s) for x, y in points], fill=255)


def icon_up(d, s):
    solid(d, s, [(12, 6), (18, 17), (6, 17)])


def icon_down(d, s):
    solid(d, s, [(12, 18), (18, 7), (6, 7)])


def icon_flat(d, s):
    solid(d, s, [(18, 12), (7, 6), (7, 18)])


def icon_box(d, s):  # Triángulo de las cajas de número, pegado al valor
    solid(d, s, [(17, 12), (8, 5), (8, 19)])


def icon_power(d, s):  # Rayo
    stroke(d, s, [(13.5, 3), (6, 13.5), (11.5, 13.5), (10.5, 21), (18, 10.5), (12.5, 10.5), (13.5, 3), (6, 13.5)])


ICONS = {0xE007: icon_box, 0xE006: icon_power, 0xE000: icon_time, 0xE001: icon_weight, 0xE002: icon_temp, 0xE003: icon_up, 0xE004: icon_down, 0xE005: icon_flat}
NARROW = {0xE003, 0xE004, 0xE005, 0xE007}  # Sin márgenes a los lados, para poner dos juntas


def pack(img):
    px = [round(p / 17) for p in img.tobytes()]
    if len(px) % 2:
        px.append(0)
    return bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))


def write(path, fonts, inside=False):  # inside: en el espacio de nombres de la Zenith, con su tamaño
    glyph, kind = ("Glyph", "Font") if inside else ("UiGlyph", "UiFont")
    out = [
        "// Generado por tools/make_fonts.py: no editar a mano.",
        "// DejaVu Sans Mono, licencia Bitstream Vera. Alfa de 4 bits, dos pixeles por byte.",
        "#pragma once",
        "#include <stdint.h>",
        "",
        *(["namespace zenith {", ""] if inside else []),
        f"struct {glyph} {{",
        "  uint16_t code;      // Unicode",
        "  uint8_t w, h;       // Tamaño del bitmap",
        "  int8_t dx;          // Del cursor al borde izquierdo",
        "  int16_t dy;         // De la línea base al borde superior (negativo = arriba)",
        "  uint8_t advance;",
        "  uint32_t offset;",
        "};",
        f"struct {kind} {{ const {glyph} *glyphs; int count; const uint8_t *alpha;{' uint8_t size;' if inside else ''} }};",
        "",
    ]
    for name, size, chars in fonts:
        font = ImageFont.truetype(TTF, size)
        data, glyphs = bytearray(), []
        for ch in sorted(set(chars)):
            x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
            w, h = max(0, x1 - x0), max(0, y1 - y0)
            offset = len(data)
            if ch == " ":
                w = h = 0
            if w and h:
                img = Image.new("L", (w, h), 0)
                ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
                data += pack(img)
            glyphs.append((ord(ch), w, h, x0, y0, round(font.getlength(ch)), offset))
        for code, draw in sorted(ICONS.items()):
            side = None if inside else ICON_FONTS.get(name)
            if not side:
                continue
            big = Image.new("L", (side * 16, side * 16), 0)
            draw(ImageDraw.Draw(big), side * 16 / 24)
            # Centrado con la altura de las mayúsculas
            trim = round(side * 0.16) if code in NARROW else 0
            glyphs.append((code, side, side, -trim, -round(size * 0.35 + side / 2), side - 2 * trim, len(data)))
            data += pack(big.resize((side, side), Image.LANCZOS))
        out.append(f"const uint8_t {name}Alpha[] PROGMEM = {{")
        for i in range(0, len(data), 24):
            out.append("  " + ",".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
        out.append("};")
        out.append(f"const {glyph} {name}Glyphs[]{'' if inside else ' PROGMEM'} = {{")
        for i in range(0, len(glyphs), 5):
            out.append("  " + " ".join("{%d,%d,%d,%d,%d,%d,%d}," % g for g in glyphs[i:i + 5]))
        out.append("};")
        out.append(f"const {kind} {name} = {{{name}Glyphs, {len(glyphs)}, {name}Alpha{f', {size}' if inside else ''}}};")
        out.append("")
        print(f"{name}: {len(glyphs)} glifos, {len(data)} bytes")
    if inside:
        out += ["}  // namespace zenith", ""]
    path.write_text("\n".join(out), encoding="utf-8")


write(ROOT / "ui_fonts.h", FONTS)
write(ROOT / "zenith" / "face_fonts.h", ZENITH_FONTS, True)

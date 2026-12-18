"""Parts, nets, placement and silkscreen of the through-hole scale board (single source of truth).

KiCad top view == the scale seen from above, rear side up. The LilyGo T-Display-S3 AMOLED plugs into
two 1x14 sockets with the screen facing up, antenna to the left and USB-C to the right.
"""
NAME = "bascula_tht"
TITLE = "paSCALE Nadir, through-hole board for LilyGo T-Display-S3 AMOLED"

# ---------------- Board geometry (KiCad mm) ----------------
BOARD = (100.0, 97.0, 190.0, 150.0)   # x0, y0, x1, y1
HOLES = {"H1": (104, 103), "H2": (186, 103), "H3": (104, 136), "H4": (186, 136)}
LILYGO = (124.5, 124.5)               # pin 1 (3V3). Row 1-14 goes right, row 15-28 is ROW_GAP below
PITCH, ROW_GAP = 2.54, 22.86
# Module outline relative to pin 1: antenna end, USB end, rear edge, front edge (LilyGo DXF)
MODULE = (-6.903, 52.007, -1.376, 24.282)

# LilyGo schematic, headers P6 (1-14) and P5 (15-28): (pin, name, net)
LILYGO_PINS = [
    (1, "3V3", "+3V3"), (2, "IO1", "HX_DT"), (3, "IO2", "HX_SCK"), (4, "IO3", "BUZ"),
    (5, "IO10", "ONEWIRE"), (6, "IO11", "TOUCH1"), (7, "IO12", "TOUCH2"), (8, "IO13", "TOUCH3"),
    (9, "IO14", "TOUCH4"), (10, "IO15", None), (11, "GND", "GND"), (12, "VSYS", "VSYS"),
    (13, "VSYS", "VSYS"), (14, "IO16", "BREW"),
    (15, "GND", "GND"), (16, "GND", "GND"), (17, "IO46", None), (18, "IO45", None), (19, "IO44", None),
    (20, "IO43", None), (21, "IO42", "LED1"), (22, "IO41", "LED2"), (23, "IO40", "LED3"), (24, "GND", "GND"),
    (25, "GND", "GND"), (26, "3V3", "+3V3"), (27, "3V3", "+3V3"), (28, "IO39", "LED4"),
]
POWER_NETS = {"+3V3", "GND"}          # drawn as power symbols; the rest are labels

R_FP = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"
DO41 = "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal"
DO35 = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
DISC = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
RADIAL = "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm"


def conn(value, nets, sch, at):
    n = len(nets)
    return dict(lib=f"Connector_Generic:Conn_01x0{n}", value=value,
                fp=f"Connector_JST:JST_XH_B{n}B-XH-A_1x0{n}_P2.50mm_Vertical",
                pins=dict(enumerate(nets, 1)), sch=sch, at=at, buy=f"JST-XH 2.5 mm macho recto, {n} pines")


def res(value, a, b, sch, at, buy=None):
    return dict(lib="Device:R", value=value, fp=R_FP, pins={1: a, 2: b}, sch=sch, at=at,
                buy=buy or f"Resistencia {value} 1/4 W")


# at = (x, y, rotation) of pin 1. Rotation 90 puts pin 2 above pin 1.
PARTS = {
    "U1": dict(lib="pascale:T-Display-S3-AMOLED", value="LilyGo T-Display-S3 AMOLED",
               fp="pascale:LilyGo_T-Display-S3-AMOLED_Socket", pins={p: n for p, _, n in LILYGO_PINS},
               sch=(55.88, 99.06), at=(*LILYGO, 0), buy="2 tiras hembra 1x14 de 2.54 mm (altura 8.5 mm)"),

    # ---- Power: two Schottky diodes pick USB 5 V when present, the battery otherwise ----
    "J1": conn("CARGADOR", ["USB5V", "BAT", "GND"], (119.38, 38.1), (155, 104.5, 0)),
    "J2": conn("SWITCH", ["BAT", "BAT_SW"], (144.78, 38.1), (146.4, 104.5, 0)),
    "J7": conn("BAT LILYGO", ["BAT_SW", "GND"], (246.38, 38.1), (180.3, 114.2, 0)),
    "D1": dict(lib="Device:D_Schottky", value="1N5817", fp=DO41, pins={1: "VSYS", 2: "BAT_SW"},
               sch=(170.18, 38.1), at=(150.6, 120.7, 90), buy="Schottky 1N5817 (o 1N5819)"),
    "D2": dict(lib="Device:D_Schottky", value="1N5817", fp=DO41, pins={1: "VSYS", 2: "USB5V"},
               sch=(195.58, 38.1), at=(154.4, 120.7, 90), buy="Schottky 1N5817 (o 1N5819)"),
    "C1": dict(lib="Device:C_Polarized", value="100uF 16V", fp=RADIAL, pins={1: "VSYS", 2: "GND"},
               sch=(220.98, 38.1), at=(160.5, 115, 0), buy="Electrolítico 100 µF 16 V, Ø 6.3 mm"),

    # ---- HX711 module (3.3 V, so DT/SCK stay at ESP32 levels) ----
    "J4": conn("HX711", ["GND", "HX_DT", "HX_SCK", "+3V3"], (119.38, 68.58), (114.6, 104.5, 0)),
    "C2": dict(lib="Device:C", value="100nF", fp=DISC, pins={1: "GND", 2: "+3V3"},
               sch=(144.78, 68.58), at=(115, 112, 0), buy="Cerámico 100 nF (104)"),
    "C3": dict(lib="Device:C_Polarized", value="10uF", fp=RADIAL, pins={1: "+3V3", 2: "GND"},
               sch=(162.56, 68.58), at=(118.5, 118, 180), buy="Electrolítico 10 µF 16 V o más, Ø 5 a 6.3 mm"),

    # ---- One harness to the machine: DS18B20 on the boiler (pins 1-3) and brew signal (4-6) ----
    "J3": conn("CAFETERA", ["GND", "DQ", "+3V3", "BREW_V", "BREW_IN", "GND"], (193.04, 68.58), (166, 104.5, 0)),
    "R2": res("100", "ONEWIRE", "DQ", (218.44, 68.58), (128.5, 120.7, 90)),
    "R1": res("4.7k", "ONEWIRE", "+3V3", (236.22, 68.58), (131.7, 120.7, 90)),

    # ---- Four copper-tape pads, one wire each ----
    "J5": conn("TOUCH", ["TP1", "TP2", "TP3", "TP4"], (119.38, 101.6), (132, 104.5, 0)),
    "R8": res("1k", "TOUCH1", "TP1", (144.78, 101.6), (136.6, 120.7, 90)),
    "R9": res("1k", "TOUCH2", "TP2", (162.56, 101.6), (139.7, 120.7, 90)),
    "R10": res("1k", "TOUCH3", "TP3", (180.34, 101.6), (142.8, 120.7, 90)),
    "R11": res("1k", "TOUCH4", "TP4", (198.12, 101.6), (145.9, 120.7, 90)),

    # ---- Brew signal: 3.3-5 V logic or a dry contact between V and S, high = brewing ----
    "JP1": dict(lib="Connector_Generic:Conn_01x03", value="V SHOT", fp="Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
                pins={1: "+3V3", 2: "BREW_V", 3: "VSYS"}, sch=(144.78, 134.62), at=(171.5, 111.6, 0),
                buy="Tira macho 1x3 de 2.54 mm + 1 jumper"),
    "R3": res("10k", "BREW", "BREW_IN", (170.18, 134.62), (167.2, 120.7, 90)),
    "R4": res("100k", "BREW", "GND", (187.96, 134.62), (175.4, 120.7, 90)),
    "C4": dict(lib="Device:C", value="10nF", fp=DISC, pins={1: "BREW", 2: "GND"},
               sch=(205.74, 134.62), at=(169.5, 129.5, 0), buy="Cerámico 10 nF (103)"),
    "D3": dict(lib="Device:D_Schottky", value="BAT85", fp=DO35, pins={1: "+3V3", 2: "BREW"},
               sch=(223.52, 134.62), at=(159.5, 129.5, 0), buy="Schottky BAT85 (o BAT43)"),

    # ---- Buzzer: IO3 -> NPN, magnetic passive buzzer from VSYS ----
    "R5": res("1k", "BUZ", "BUZ_B", (119.38, 167.64), (160, 134.2, 0)),
    "R7": res("10k", "BUZ_B", "GND", (137.16, 167.64), (160, 137.4, 0)),
    "Q1": dict(lib="Transistor_BJT:2N3904", value="2N3904", fp="Package_TO_SOT_THT:TO-92_Inline_Wide",
               pins={1: "GND", 2: "BUZ_B", 3: "BUZ_N"}, sch=(157.48, 167.64), at=(150, 134.5, 0), buy="Transistor NPN 2N3904"),
    "BZ1": dict(lib="Device:Buzzer", value="Buzzer pasivo", fp="Buzzer_Beeper:Buzzer_12x9.5RM7.6",
                pins={1: "BUZ_P", 2: "BUZ_N"}, sch=(180.34, 167.64), at=(102.7, 112.6, 0),
                buy="Buzzer magnético PASIVO 12 mm, pines a 7.6 mm"),
    "D4": dict(lib="Device:D", value="1N4148", fp=DO35, pins={1: "BUZ_P", 2: "BUZ_N"},
               sch=(200.66, 167.64), at=(160, 143.6, 0), buy="Diodo 1N4148"),
    "R6": res("47", "VSYS", "BUZ_P", (220.98, 167.64), (160, 140.6, 0)),
}
# ---- One light under each touch key (case_bascula: LED at world (+-42.5, 12.75 / 29.25)) ----
# Amber: about 2 V, so a 3.3 V pin drives it evenly on USB or battery. A white one would need 3 V
LEDS = [("-", 102.5, 127.75, (126, 140, 0)), ("MODO", 102.5, 144.25, (126, 143, 0)),
        ("+", 187.5, 127.75, (146, 140, 0)), ("TARA", 187.5, 144.25, (146, 143, 0))]
for _i, (_name, _x, _y, _r) in enumerate(LEDS, 1):
    PARTS[f"D{4 + _i}"] = dict(lib="Device:LED", value=f"LED {_name}", fp="LED_THT:LED_D3.0mm", pins={1: "GND", 2: f"LA{_i}"},
                               sch=(27.94 + 20.32 * _i, 137.16), at=(_x, _y + 1.27, 90), buy="LED ámbar difuso 3 mm")
    PARTS[f"R{11 + _i}"] = res("220", f"LED{_i}", f"LA{_i}", (27.94 + 20.32 * _i, 154.94), _r)
for _i, (_ref, (_x, _y)) in enumerate(HOLES.items()):
    PARTS[_ref] = dict(lib="Mechanical:MountingHole", value="M3", fp="MountingHole:MountingHole_3.2mm_M3", pins={},
                       sch=(30.48 + 12.7 * _i, 177.8), at=(_x, _y, 0), buy=None)

NOTES = [
    ((109.22, 27.94), "Power: HW-373 (IN+, OUT+, OUT-). USB 5 V wins over the battery through D1/D2, so the battery only charges"),
    ((109.22, 58.42), "HX711 module (IO1 DT, IO2 SCK)                          Harness to the machine: DS18B20 on IO10, brew on IO16"),
    ((109.22, 91.44), "Capacitive pads on IO11-IO14 (ESP32-S3 touch channels): -, mode, +, tare"),
    ((109.22, 124.46), "Brew signal, high = brewing. NEVER mains: use an isolated detector. JP1 selects V = 3V3 or VSYS"),
    ((40.64, 127), "Lights under the touch keys, IO42-IO39"),
    ((109.22, 157.48), "Passive buzzer on IO3. R6 sets the volume"),
]

# Copper-free areas (x0, y0, x1, y1): touch traces (stray capacitance) and the LilyGo antenna
NO_POUR = [(129.0, 101.0, 148.2, 126.2), (116.6, 122.6, 123.0, 150.0)]

SIGNAL, POWER_W = 0.4, 0.9
WIDTHS = {"VSYS": POWER_W, "USB5V": POWER_W, "BAT": POWER_W, "BAT_SW": POWER_W, "+3V3": 0.6,
          "BUZ_P": 0.6, "BUZ_N": 0.6, "BREW_V": 0.6}

# (text, x, y, size, layer, rotation)
TEXTS = [("PASCALE NADIR v1", 112, 134, 1.0, "F", 90),
         ("CAFETERA: NUNCA 110/220 V", 141, 127.5, 1.4, "B", 0),
         ("JP1 elige V SHOT = 3V3 o SYS", 141, 130, 1.0, "B", 0)]
PIN_LABELS = {
    "J4": ("HX711", ["G", "DT", "SCK", "3V3"]), "J3": ("CAFETERA: TEMP / SHOT", ["G", "DQ", "3V3", "V", "S", "G"]),
    "J5": ("TOUCH", ["-", "MODO", "+", "TARA"]), "J2": ("SWITCH", ["", ""]),
    "J1": ("CARGADOR", ["IN+", "OUT+", "OUT-"]),
    "J7": ("A BAT LILYGO", ["+", "-"]),
}

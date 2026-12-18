"""Parts, nets, placement and silkscreen of the paSCALE Horizon board (single source of truth).

KiCad top view == the scale seen from above, rear side up, same frame as pcb_tht:
world (X, Y) of case_horizon = (KX - 145, 157 - KY).

The LilyGo T-Display-S3-Long does not plug into this board. It sits 14 mm higher, under the screen
window of the lid, and its 2x15 male header (1.27 mm, on its back) comes here through a 30-wire flat
cable with an IDC socket at each end. Plugged straight on, there would be no height left for the
connectors.

The Long charges its own battery (SY6970), so the HW-373 is only the USB-C socket: 5 V go through D1
to the VBUS pins of the header. The battery goes through the power switch to the LilyGo's JST-GH.
"""
NAME = "horizon"
TITLE = "paSCALE Horizon, through-hole board for LilyGo T-Display-S3-Long"

# ---------------- Board geometry (KiCad mm), same outline and holes as pcb_tht ----------------
BOARD = (100.0, 97.0, 190.0, 150.0)   # x0, y0, x1, y1
HOLES = {"H1": (104, 103), "H2": (186, 103), "H3": (104, 136), "H4": (186, 136)}

# ---------------- Header to the LilyGo ----------------
# 2 x 15 at 1.27 mm. Pin 1 at HEADER, pins 1-3-5... go right along X, the even row is ROW below it.
HEADER = (151.0, 116.4)
PITCH, ROW = 1.27, 1.27
# Schematic T-Display-S3-Long-3.4-V1.0, connector P5 (PZ127-2-15-S): (pin, name, net or None)
LONG_PINS = [
    (1, "GND", "GND"), (2, "GND", "GND"), (3, "GND", "GND"), (4, "GND", "GND"),
    (5, "IO47", None), (6, "IO38", None), (7, "IO48", None), (8, "IO39", None),
    (9, "IO9", None), (10, "IO40", None), (11, "IO8", "BUZ"), (12, "IO41", None),
    (13, "IO7", "BREW"), (14, "IO42", None), (15, "IO6", "ONEWIRE"), (16, "TXD", None),
    (17, "IO5", "HX_DT"), (18, "RXD", None), (19, "IO4", "HX_SCK"), (20, "IO45", None),
    (21, "IO3", None), (22, "IO46", None), (23, "VBAT", None), (24, "GND", "GND"),
    (25, "VBAT", None), (26, "GND", "GND"), (27, "VBUS", "VBUS"), (28, "3V3", "+3V3"),
    (29, "VBUS", "VBUS"), (30, "3V3", "+3V3"),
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


# at = (x, y, rotation) of pin 1. Rotation 90 puts pin 2 above pin 1, 180 puts it to the left.
PARTS = {
    "J8": dict(lib="pascale:T-Display-S3-Long", value="A LILYGO (cable plano)",
               fp="pascale:LilyGo_T-Display-S3-Long_Cable", pins={p: n for p, _, n in LONG_PINS},
               sch=(55.88, 99.06), at=(*HEADER, 0), buy="Tira macho 2x15 de 1.27 mm, recta"),

    # ---- Power: USB-C of the HW-373 into the LilyGo's charger; battery through the switch ----
    "J1": conn("USB-C", ["USB5V", "GND"], (119.38, 38.1), (154.5, 104.5, 0)),
    "D1": dict(lib="Device:D_Schottky", value="1N5817", fp=DO41, pins={1: "VBUS", 2: "USB5V"},
               sch=(170.18, 38.1), at=(150, 110.5, 0), buy="Schottky 1N5817 (o 1N5819)"),
    "J9": conn("BATERIA", ["BAT", "GND"], (144.78, 38.1), (129, 104.5, 0)),
    "J2": conn("SWITCH", ["BAT", "BAT_SW"], (195.58, 38.1), (137.5, 104.5, 0)),
    "J7": conn("BAT LILYGO", ["BAT_SW", "GND"], (220.98, 38.1), (146, 104.5, 0)),

    # ---- HX711 module (3.3 V, so DT/SCK stay at ESP32 levels) ----
    "J4": conn("HX711", ["GND", "HX_DT", "HX_SCK", "+3V3"], (119.38, 68.58), (115.5, 104.5, 0)),
    "C2": dict(lib="Device:C", value="100nF", fp=DISC, pins={1: "GND", 2: "+3V3"},
               sch=(144.78, 68.58), at=(116, 111, 0), buy="Cerámico 100 nF (104)"),
    "C1": dict(lib="Device:C_Polarized", value="100uF 16V", fp=RADIAL, pins={1: "+3V3", 2: "GND"},
               sch=(162.56, 68.58), at=(127, 112.5, 0), buy="Electrolítico 100 µF 16 V, Ø 6.3 mm, 11 mm de alto o menos"),

    # ---- One harness to the machine, same as Nadir: DS18B20 (pins 1-3) and brew signal (4-6) ----
    "J3": conn("CAFETERA", ["GND", "DQ", "+3V3", "BREW_V", "BREW_IN", "GND"], (193.04, 68.58), (166, 104.5, 0)),
    "R2": res("100", "ONEWIRE", "DQ", (218.44, 68.58), (177, 126, 180)),
    "R1": res("4.7k", "ONEWIRE", "+3V3", (236.22, 68.58), (177, 129.5, 180)),

    # ---- Brew signal: 3.3-5 V logic or a dry contact between V and S, high = brewing ----
    "JP1": dict(lib="Connector_Generic:Conn_01x03", value="V SHOT", fp="Connector_PinHeader_2.54mm:PinHeader_1x03_P2.54mm_Vertical",
                pins={1: "+3V3", 2: "BREW_V", 3: "VBUS"}, sch=(144.78, 134.62), at=(183.5, 108.5, 0),
                buy="Tira macho 1x3 de 2.54 mm + 1 jumper"),
    "R3": res("10k", "BREW", "BREW_IN", (170.18, 134.62), (170.5, 137, 0)),
    "R4": res("100k", "BREW", "GND", (187.96, 134.62), (170.5, 140.5, 0)),
    "C4": dict(lib="Device:C", value="10nF", fp=DISC, pins={1: "BREW", 2: "GND"},
               sch=(205.74, 134.62), at=(175, 145.5, 0), buy="Cerámico 10 nF (103)"),
    "D3": dict(lib="Device:D_Schottky", value="BAT85", fp=DO35, pins={1: "+3V3", 2: "BREW"},
               sch=(223.52, 134.62), at=(180, 133, 180), buy="Schottky BAT85 (o BAT43)"),

    # ---- Buzzer: IO8 -> NPN, magnetic passive buzzer from 3V3 (on battery there is no 5 V) ----
    "R5": res("1k", "BUZ", "BUZ_B", (119.38, 167.64), (124, 127, 0)),
    "R7": res("10k", "BUZ_B", "GND", (137.16, 167.64), (124, 130.5, 0)),
    "Q1": dict(lib="Transistor_BJT:2N3904", value="2N3904", fp="Package_TO_SOT_THT:TO-92_Inline_Wide",
               pins={1: "GND", 2: "BUZ_B", 3: "BUZ_N"}, sch=(157.48, 167.64), at=(124.5, 142.5, 0), buy="Transistor NPN 2N3904"),
    "BZ1": dict(lib="Device:Buzzer", value="Buzzer pasivo", fp="Buzzer_Beeper:Buzzer_12x9.5RM7.6",
                pins={1: "BUZ_P", 2: "BUZ_N"}, sch=(180.34, 167.64), at=(102.7, 112.6, 0),
                buy="Buzzer magnético PASIVO 12 mm, 3 V, pines a 7.6 mm"),
    "D4": dict(lib="Device:D", value="1N4148", fp=DO35, pins={1: "BUZ_P", 2: "BUZ_N"},
               sch=(200.66, 167.64), at=(125.3, 133.7, 0), buy="Diodo 1N4148"),
    "R6": res("22", "+3V3", "BUZ_P", (220.98, 167.64), (124, 138, 0)),
}
for _i, (_ref, (_x, _y)) in enumerate(HOLES.items()):
    PARTS[_ref] = dict(lib="Mechanical:MountingHole", value="M3", fp="MountingHole:MountingHole_3.2mm_M3", pins={},
                       sch=(30.48 + 12.7 * _i, 177.8), at=(_x, _y, 0), buy=None)

NOTES = [
    ((109.22, 27.94), "Power: USB-C of the HW-373 (IN+, IN-) through D1 to VBUS; the LilyGo charges the battery. SWITCH cuts the battery"),
    ((109.22, 58.42), "HX711 module (IO5 DT, IO4 SCK)                          Harness to the machine: DS18B20 on IO6, brew on IO7"),
    ((109.22, 91.44), "To the LilyGo T-Display-S3-Long: 30-wire 1.27 mm flat cable, pin 1 to pin 1"),
    ((109.22, 124.46), "Brew signal, high = brewing. NEVER mains: use an isolated detector. JP1 selects V = 3V3 or USB 5 V"),
    ((109.22, 157.48), "Passive buzzer on IO8, from 3V3. R6 sets the volume"),
]

# Copper-free area (x0, y0, x1, y1): under the LilyGo's antenna, 14 mm above
NO_POUR = [(100.0, 123.0, 117.0, 150.0)]

SIGNAL, POWER_W = 0.4, 0.9
# VBUS and 3V3 leave the 1.27 mm header, so 0.5 mm; the LilyGo takes at most 0.53 A from USB
WIDTHS = {"VBUS": 0.5, "USB5V": POWER_W, "BAT": POWER_W, "BAT_SW": POWER_W, "+3V3": 0.5,
          "BUZ_P": 0.6, "BUZ_N": 0.6, "BREW_V": 0.6}

# (text, x, y, size, layer, rotation)
TEXTS = [("PASCALE HORIZON v1", 160, 147.5, 1.0, "F", 0),
         ("CAFETERA: NUNCA 110/220 V", 150, 126, 1.2, "B", 0),
         ("JP1 elige V SHOT = 3V3 o USB", 150, 128.5, 0.9, "B", 0),
         ("ANTES DE CONECTAR EL LILYGO:", 150, 134, 0.9, "B", 0),
         ("pin 30 del LilyGo con 3V3 de aqui", 150, 136, 0.9, "B", 0),
         ("debe sonar el multimetro", 150, 138, 0.9, "B", 0),
         ("ZONA DE ANTENA", 108.5, 143, 0.9, "F", 90)]
PIN_LABELS = {
    "J4": ("HX711", ["G", "DT", "SCK", "3V3"]), "J3": ("CAFETERA: TEMP / SHOT", ["G", "DQ", "3V3", "V", "S", "G"]),
    "J2": ("SWITCH", ["", ""]), "J1": ("USB-C", ["IN+", "IN-"]), "J9": ("BATERIA", ["+", "-"]),
    "J7": ("A LILYGO", ["+", "-"]),
}
# Labels of the other parts: (text, x, y, size, rotation)
PART_LABELS = [("C1 100uF", 128.25, 116.6, 0.8, 0), ("C2 100nF", 118.5, 113.4, 0.8, 0), ("C4 10nF", 177.5, 143.2, 0.8, 0),
               ("Q1 2N3904", 127, 146, 0.8, 0), ("BZ1", 106.5, 112.5, 0.8, 0), ("JP1", 186.1, 108.5, 0.8, 90),
               ("3V3", 183.5, 106.3, 0.6, 0), ("USB", 183.5, 115.7, 0.6, 0)]

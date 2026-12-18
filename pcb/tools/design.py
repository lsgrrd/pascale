"""Single source of truth for the carrier board: parts, nets, schematic and PCB placement.

The carrier sits behind the LilyGo T-Display-S3 AMOLED (component side to component side),
soldered to its two 1x14 headers. KiCad top view == the LilyGo component-side view of
LilyGo's pinout picture (antenna up, USB down, 3V3/IO1/IO2... column on the left).
"""

# ---------------- Board geometry (KiCad mm) ----------------
# Origin (100, 100) = top-left corner of the carrier. LilyGo DXF x maps to X - 100,
# DXF y (USB end at 0) maps to 154.0 - Y.
BOARD = (100.0, 100.0, 125.5, 141.5)  # x0, y0, x1, y1  (DXF y 54.0 .. 12.5)
HDR_X = (101.289, 124.149)            # header columns (22.86 mm apart)
HDR_Y0 = 102.057                      # first row (3V3 / GND), pitch 2.54 toward the USB end
PITCH = 2.54

# LilyGo header: (pin, name, net, electrical type). Pins 1-14 left column top->bottom,
# 15-28 right column top->bottom. None = not connected.
LILYGO_PINS = [
    (1, "3V3", "+3V3", "passive"),
    (2, "IO1", "HX_DT", "bidirectional"),
    (3, "IO2", "HX_SCK", "bidirectional"),
    (4, "IO3", "BUZ", "bidirectional"),
    (5, "IO10", "ONEWIRE", "bidirectional"),
    (6, "IO11", None, "bidirectional"),
    (7, "IO12", None, "bidirectional"),
    (8, "IO13", None, "bidirectional"),
    (9, "IO14", "KEY1", "bidirectional"),
    (10, "IO15", "KEY2", "bidirectional"),
    (11, "GND", "GND", "passive"),
    (12, "VSYS", "+5V", "passive"),
    (13, "VSYS", "+5V", "passive"),
    (14, "IO16", "BREW", "bidirectional"),
    (15, "GND", "GND", "passive"),
    (16, "GND", "GND", "passive"),
    (17, "IO46", None, "bidirectional"),
    (18, "IO45", None, "bidirectional"),
    (19, "IO44", None, "bidirectional"),
    (20, "IO43", None, "bidirectional"),
    (21, "IO42", None, "bidirectional"),
    (22, "IO41", None, "bidirectional"),
    (23, "IO40", None, "bidirectional"),
    (24, "GND", "GND", "passive"),
    (25, "GND", "GND", "passive"),
    (26, "3V3", "+3V3", "passive"),
    (27, "3V3", "+3V3", "passive"),
    (28, "IO39", None, "bidirectional"),
]

POWER_NETS = {"+3V3", "+5V", "GND"}

R0603 = "Resistor_SMD:R_0603_1608Metric"
C0603 = "Capacitor_SMD:C_0603_1608Metric"


def jst(n):
    return f"Connector_JST:JST_PH_B{n}B-PH-K_1x0{n}_P2.00mm_Vertical"


# ref: lib_id, value, footprint, {pin: net}, sch (x, y), pcb (x, y, rot), mpn, lcsc
PARTS = {
    "U1": dict(lib="ramsden:T-Display-S3-AMOLED", value="LilyGo T-Display-S3 AMOLED",
               fp="ramsden:LilyGo_T-Display-S3-AMOLED_Carrier",
               pins={p: n for p, _, n, _ in LILYGO_PINS}, sch=(55.88, 99.06),
               mpn="LilyGo H-T-Display-S3-AMOLED", lcsc="", dnp_bom=True),
    # Power input (5 V from the USB-C board in the scale tray)
    "J1": dict(lib="Connector_Generic:Conn_01x02", value="PWR 5V", fp=jst(2),
               pins={1: "VIN_RAW", 2: "GND"}, sch=(119.38, 38.1), mpn="JST B2B-PH-K-S(LF)(SN)", lcsc="C131337"),
    "F1": dict(lib="Device:Polyfuse", value="0.5A", fp="Fuse:Fuse_1206_3216Metric",
               pins={1: "VIN_RAW", 2: "VIN"}, sch=(137.16, 38.1), mpn="BSMD1206-050-6V", lcsc="C883122"),
    "D2": dict(lib="Diode:SMF5V0A", value="SMF5.0A", fp="Diode_SMD:D_SOD-123F",
               pins={1: "VIN", 2: "GND"}, sch=(152.4, 38.1), mpn="SMF5.0A", lcsc="C193402"),
    "D1": dict(lib="Device:D_Schottky", value="B5819W", fp="Diode_SMD:D_SOD-123",
               pins={1: "+5V", 2: "VIN"}, sch=(172.72, 38.1), mpn="B5819W SL", lcsc="C8598"),
    "C1": dict(lib="Device:C", value="22uF", fp="Capacitor_SMD:C_0805_2012Metric",
               pins={1: "+5V", 2: "GND"}, sch=(193.04, 38.1), mpn="CL21A226MAQNNNE", lcsc="C45783"),
    # DS18B20 (GND, DQ, VDD like the TO-92 pinout)
    "J2": dict(lib="Connector_Generic:Conn_01x03", value="TEMP DS18B20", fp=jst(3),
               pins={1: "GND", 2: "ONEWIRE", 3: "+3V3"}, sch=(119.38, 68.58), mpn="JST B3B-PH-K-S(LF)(SN)", lcsc="C131339"),
    "R1": dict(lib="Device:R", value="4.7k", fp=R0603,
               pins={1: "+3V3", 2: "ONEWIRE"}, sch=(137.16, 68.58), mpn="0603WAF4701T5E", lcsc="C23162"),
    # HX711 module (GND, DT, SCK, VCC like the module header)
    "J4": dict(lib="Connector_Generic:Conn_01x04", value="HX711", fp=jst(4),
               pins={1: "GND", 2: "HX_DT", 3: "HX_SCK", 4: "+3V3"}, sch=(170.18, 68.58),
               mpn="JST B4B-PH-K-S(LF)(SN)", lcsc="C131334"),
    # ESD on the long 1-Wire cable to the boiler
    "D4": dict(lib="Device:D_TVS", value="PESD5V0S1BA", fp="Diode_SMD:D_SOD-323",
               pins={1: "ONEWIRE", 2: "GND"}, sch=(152.4, 68.58), mpn="PESD5V0S1BA,115", lcsc="C19224"),
    # Both Cherry MX keys on one plug (KEY1, GND, KEY2), to GND when pressed (firmware: INPUT_PULLUP)
    "J5": dict(lib="Connector_Generic:Conn_01x03", value="KEYS", fp=jst(3),
               pins={1: "KEY1", 2: "GND", 3: "KEY2"}, sch=(119.38, 99.06), mpn="JST B3B-PH-K-S(LF)(SN)", lcsc="C131339"),
    # Brew signal (3.3-5 V logic, high = brewing) -> 5 V tolerant Schmitt buffer -> IO16.
    # Servo-style pinout GND, V+, SIG; V+ is the 5 V rail to power the detector module.
    "J3": dict(lib="Connector_Generic:Conn_01x03", value="BREW", fp=jst(3),
               pins={1: "GND", 2: "+5V", 3: "BREW_IN"}, sch=(119.38, 132.08), mpn="JST B3B-PH-K-S(LF)(SN)", lcsc="C131339"),
    "R2": dict(lib="Device:R", value="1k", fp=R0603,
               pins={1: "BREW_IN", 2: "BREW_F"}, sch=(157.48, 132.08), mpn="0603WAF1001T5E", lcsc="C21190"),
    "R3": dict(lib="Device:R", value="100k", fp=R0603,
               pins={1: "BREW_F", 2: "GND"}, sch=(172.72, 132.08), mpn="0603WAF1003T5E", lcsc="C25803"),
    "C3": dict(lib="Device:C", value="1nF", fp=C0603,
               pins={1: "BREW_F", 2: "GND"}, sch=(187.96, 132.08), mpn="CL10B102KB8NNNC", lcsc="C1588"),
    "U2": dict(lib="74xGxx:74LVC1G17", value="74LVC1G17", fp="Package_TO_SOT_SMD:SOT-23-5",
               pins={2: "BREW_F", 3: "GND", 4: "BREW", 5: "+3V3"}, sch=(213.36, 132.08),
               mpn="SN74LVC1G17DBVR", lcsc="C7836"),
    "C2": dict(lib="Device:C", value="100nF", fp=C0603,
               pins={1: "+3V3", 2: "GND"}, sch=(236.22, 132.08), mpn="CC0603KRX7R9BB104", lcsc="C14663"),
    # Buzzer: IO3 -> N-MOSFET low side, magnetic transducer from 5 V
    "R6": dict(lib="Device:R", value="100R", fp=R0603,
               pins={1: "BUZ", 2: "BUZ_G"}, sch=(119.38, 165.1), mpn="0603WAF1000T5E", lcsc="C22775"),
    "R7": dict(lib="Device:R", value="100k", fp=R0603,
               pins={1: "BUZ_G", 2: "GND"}, sch=(134.62, 165.1), mpn="0603WAF1003T5E", lcsc="C25803"),
    "Q1": dict(lib="Transistor_FET:AO3400A", value="AO3400A", fp="Package_TO_SOT_SMD:SOT-23",
               pins={1: "BUZ_G", 2: "GND", 3: "BUZ_N"}, sch=(152.4, 165.1), mpn="AO3400A", lcsc="C20917"),
    "BZ1": dict(lib="Device:Buzzer", value="MLT-8530", fp="ramsden:Buzzer_MLT-8530",
                pins={1: "BUZ_P", 2: "BUZ_N"}, sch=(175.26, 165.1), mpn="MLT-8530", lcsc="C94599"),
    "D3": dict(lib="Device:D", value="1N4148WS", fp="Diode_SMD:D_SOD-323",
               pins={1: "BUZ_P", 2: "BUZ_N"}, sch=(193.04, 165.1), mpn="1N4148WS", lcsc="C2128"),
    "R8": dict(lib="Device:R", value="47R 1206", fp="Resistor_SMD:R_1206_3216Metric",
               pins={1: "+5V", 2: "BUZ_P"}, sch=(210.82, 165.1), mpn="1206W4F470JT5E", lcsc="C17969"),
}

NOTES = [
    ((109.22, 27.94), "Power in: 5 V from the USB-C board in the scale tray -> LilyGo VSYS"),
    ((109.22, 58.42), "DS18B20 (1-Wire, IO10) + TVS          HX711 module (IO1 DT, IO2 SCK)"),
    ((109.22, 88.9), "Cherry MX keys: IO14 tare, IO15 (both INPUT_PULLUP)"),
    ((109.22, 121.92), "Brew signal 3.3-5 V logic, high = brewing -> 74LVC1G17 (5 V tolerant) -> IO16"),
    ((109.22, 154.94), "Buzzer on IO3 (tone()), low-side N-MOSFET, 47R sets the volume"),
    ((22.86, 71.12), "LilyGo T-Display-S3 AMOLED, soldered component side down onto the carrier"),
]

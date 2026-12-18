"""Writes lib/ramsden.kicad_sym and the schematic from design.py (labels on every pin)."""
import os, copy
import pathlib
import uuid

from sexpr import Q, dump, find, find_all, parse, q
import design as D

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROJECT = "ramsden_carrier"
KICAD_SYM = pathlib.Path(os.environ.get("KICAD_DIR", pathlib.Path.home() / "AppData/Local/Programs/KiCad/10.0")) / "share/kicad/symbols"


def uid(seed):
    return str(uuid.uuid5(uuid.NAMESPACE_URL, "ramsden-carrier/" + seed))


def font(size=1.27, hide=False, justify=None):
    e = ["effects", ["font", ["size", size, size]]]
    if justify:
        e.append(["justify"] + justify.split())
    if hide:
        e.append(["hide", "yes"])
    return e


# ---------------- Project symbol library (LilyGo module) ----------------
def lilygo_symbol():
    name = "T-Display-S3-AMOLED"
    sym = ["symbol", Q(name), ["pin_names", ["offset", 1.016]],
           ["exclude_from_sim", "no"], ["in_bom", "yes"], ["on_board", "yes"],
           ["property", "Reference", "U", ["at", 0, 21.59, 0], font()],
           ["property", "Value", Q(name), ["at", 0, -21.59, 0], font()],
           ["property", "Footprint", Q("ramsden:LilyGo_T-Display-S3-AMOLED_Carrier"), ["at", 0, -24.13, 0], font(hide=True)],
           ["property", "Datasheet", Q("https://github.com/Xinyuan-LilyGO/T-Display-S3-AMOLED"), ["at", 0, -26.67, 0], font(hide=True)],
           ["property", "Description", Q("LilyGo ESP32-S3 board with 1.91in AMOLED, 2x14 pin headers"), ["at", 0, 0, 0], font(hide=True)]]
    body = ["symbol", Q(name + "_0_1"),
            ["rectangle", ["start", -10.16, 19.05], ["end", 10.16, -19.05],
             ["stroke", ["width", 0.254], ["type", "default"]], ["fill", ["type", "background"]]]]
    pins = ["symbol", Q(name + "_1_1")]
    for num, pname, _, etype in D.LILYGO_PINS:
        left = num <= 14
        i = (num - 1) % 14
        y = 16.51 - 2.54 * i
        x = -15.24 if left else 15.24
        pins.append(["pin", etype, "line", ["at", x, round(y, 2), 0 if left else 180], ["length", 5.08],
                     ["name", Q(pname), font()], ["number", Q(num), font()]])
    sym += [body, pins]
    return sym


def write_symbol_lib():
    lib = ["kicad_symbol_lib", ["version", 20241209], ["generator", Q("ramsden_gen")], lilygo_symbol()]
    out = ROOT / "lib" / "ramsden.kicad_sym"
    out.parent.mkdir(exist_ok=True)
    out.write_text(dump(lib) + "\n", encoding="utf8")
    return lib


# ---------------- Library symbol loading (with 'extends' flattened) ----------------
_libs = {}


def load_lib(lib):
    if lib not in _libs:
        path = ROOT / "lib" / "ramsden.kicad_sym" if lib == "ramsden" else KICAD_SYM / f"{lib}.kicad_sym"
        _libs[lib] = {s[1]: s for s in find_all(parse(path.read_text(encoding="utf8")), "symbol")}
    return _libs[lib]


def lib_symbol(lib_id):
    lib, name = lib_id.split(":")
    syms = load_lib(lib)
    sym = syms[name]
    ext = find(sym, "extends")
    if ext:
        parent = lib_symbol(f"{lib}:{ext[1]}")
        pname = parent[1].split(":")[1]
        flat = copy.deepcopy(parent)
        for sub in find_all(flat, "symbol"):
            sub[1] = Q(sub[1].replace(pname + "_", name + "_", 1))
        overrides = {p[1]: p for p in find_all(sym, "property")}
        flat[:] = [x for x in flat if not (isinstance(x, list) and x[0] == "property" and x[1] in overrides)]
        idx = max(i for i, x in enumerate(flat) if isinstance(x, list) and x[0] in ("property", "on_board", "in_bom"))
        flat[idx + 1:idx + 1] = list(overrides.values())
        sym = flat
    sym = copy.deepcopy(sym)
    sym[1] = Q(lib_id)
    return sym


def pins_of(sym):
    """[(number, x, y, angle)] from a (flattened) library symbol."""
    out = []
    for sub in find_all(sym, "symbol"):
        for p in find_all(sub, "pin"):
            at = find(p, "at")
            out.append((str(find(p, "number")[1]), float(at[1]), float(at[2]), int(float(at[3]))))
    return out


# ---------------- Schematic ----------------
STUB = 2.54
OUT = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}  # pin angle -> outward direction (sch, y down)


def r2(v):
    return round(v, 3)


def build():
    root_uuid = uid("root")
    items = []
    used = {}
    pwr_n = [0]

    def power(net, x, y, direction):
        """Power symbol at (x, y), graphics pointing along the outward direction."""
        pwr_n[0] += 1
        ref = f"#PWR{pwr_n[0]:02d}"
        lid = f"power:{net}"
        used[lid] = lib_symbol(lid)
        if net == "GND":
            rot = {(0, 1): 0, (1, 0): 90, (0, -1): 180, (-1, 0): 270}[direction]
        else:
            rot = {(0, -1): 0, (-1, 0): 90, (0, 1): 180, (1, 0): 270}[direction]
        items.append(place(lid, ref, net, x, y, rot, {"1": None}, hidden_ref=True))

    def place(lid, ref, value, x, y, rot, pinmap, hidden_ref=False, fp="", fields=None, exclude_bom=False):
        u = uid("sym/" + ref)
        props = [
            ["property", "Reference", Q(ref), ["at", r2(x + 2.54), r2(y - 1.27), 0], font(hide=hidden_ref, justify="left")],
            ["property", "Value", q(value), ["at", r2(x + 2.54), r2(y + 1.27), 0], font(hide=hidden_ref and not ref.startswith("#PWR"), justify="left")],
            ["property", "Footprint", Q(fp), ["at", x, y, 0], font(hide=True)],
            ["property", "Datasheet", Q(""), ["at", x, y, 0], font(hide=True)],
        ]
        for k, v in (fields or {}).items():
            props.append(["property", Q(k), q(v), ["at", x, y, 0], font(hide=True)])
        node = ["symbol", ["lib_id", Q(lid)], ["at", r2(x), r2(y), rot], ["unit", 1],
                ["exclude_from_sim", "no"], ["in_bom", "no" if exclude_bom or ref.startswith("#") else "yes"],
                ["on_board", "no" if ref.startswith("#") else "yes"], ["dnp", "no"], ["uuid", Q(u)]] + props
        for p in pinmap:
            node.append(["pin", Q(p), ["uuid", Q(uid(f"pin/{ref}/{p}"))]])
        node.append(["instances", ["project", Q(PROJECT), ["path", Q("/" + root_uuid), ["reference", Q(ref)], ["unit", 1]]]])
        return node

    def wire(x1, y1, x2, y2):
        items.append(["wire", ["pts", ["xy", r2(x1), r2(y1)], ["xy", r2(x2), r2(y2)]],
                      ["stroke", ["width", 0], ["type", "default"]], ["uuid", Q(uid(f"w/{x1},{y1},{x2},{y2}"))]])

    def label(net, x, y, direction):
        ang = {(1, 0): 0, (0, -1): 90, (-1, 0): 180, (0, 1): 270}[direction]
        just = "left bottom" if ang in (0, 90) else "right bottom"
        items.append(["label", q(net), ["at", r2(x), r2(y), ang], font(justify=just),
                      ["uuid", Q(uid(f"l/{net}/{x},{y}"))]])

    for ref, p in D.PARTS.items():
        sym = lib_symbol(p["lib"])
        used[p["lib"]] = sym
        x, y = p["sch"]
        pins = pins_of(sym)
        fields = {"MPN": p.get("mpn", ""), "LCSC": p.get("lcsc", "")}
        items.append(place(p["lib"], ref, p["value"], x, y, 0, [n for n, *_ in pins], fp=p["fp"], fields=fields,
                           exclude_bom=p.get("dnp_bom", False)))
        for num, px, py, ang in pins:
            sx, sy = x + px, y - py
            dx, dy = OUT[ang]
            ex, ey = sx + dx * STUB, sy + dy * STUB
            net = p["pins"].get(int(num)) if num.isdigit() else None
            if net is None:
                items.append(["no_connect", ["at", r2(sx), r2(sy)], ["uuid", Q(uid(f"nc/{ref}/{num}"))]])
                continue
            wire(sx, sy, ex, ey)
            if net in D.POWER_NETS:
                power(net, ex, ey, (dx, dy))
            else:
                label(net, ex, ey, (dx, dy))

    # PWR_FLAGs: the supplies come from connectors / the LilyGo, which ERC can't see as drivers
    used["power:PWR_FLAG"] = lib_symbol("power:PWR_FLAG")
    for i, net in enumerate(["+5V", "+3V3", "GND"]):
        x, y = 30.48 + i * 12.7, 160.02
        items.append(place("power:PWR_FLAG", f"#FLG{i + 1:02d}", "PWR_FLAG", x, y, 0, ["1"], hidden_ref=True))
        wire(x, y, x, y + STUB)
        power(net, x, y + STUB, (0, 1))

    for (x, y), text in D.NOTES:
        items.append(["text", q(text), ["exclude_from_sim", "no"], ["at", x, y, 0],
                      font(1.524, justify="left bottom"), ["uuid", Q(uid("t/" + text))]])

    sch = ["kicad_sch", ["version", 20250114], ["generator", Q("eeschema")], ["generator_version", Q("9.0")],
           ["uuid", Q(root_uuid)], ["paper", Q("A4")],
           ["title_block", ["title", Q("Ramsden carrier for LilyGo T-Display-S3 AMOLED")], ["rev", Q("1.0")],
            ["company", Q("pascale")]],
           ["lib_symbols"] + list(used.values())]
    sch += items
    sch.append(["sheet_instances", ["path", Q("/"), ["page", Q("1")]]])
    (ROOT / f"{PROJECT}.kicad_sch").write_text(dump(sch) + "\n", encoding="utf8")


def write_tables():
    (ROOT / "sym-lib-table").write_text(
        '(sym_lib_table\n\t(version 7)\n\t(lib (name "ramsden")(type "KiCad")(uri "${KIPRJMOD}/lib/ramsden.kicad_sym")(options "")(descr "Ramsden carrier"))\n)\n')
    (ROOT / "fp-lib-table").write_text(
        '(fp_lib_table\n\t(version 7)\n\t(lib (name "ramsden")(type "KiCad")(uri "${KIPRJMOD}/lib/ramsden.pretty")(options "")(descr "Ramsden carrier"))\n)\n')


if __name__ == "__main__":
    write_symbol_lib()
    write_tables()
    build()
    print("schematic ok")

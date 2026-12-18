"""Regenerates the whole carrier project and the fabrication files.

Run with KiCad's python:  "%LOCALAPPDATA%/Programs/KiCad/10.0/bin/python.exe" tools/build.py
Fails if ERC or DRC (with schematic parity) report anything.
"""
import os, csv
import pathlib
import re
import subprocess
import sys
import zipfile

import design as D

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
KICAD = pathlib.Path(os.environ.get("KICAD_DIR", pathlib.Path.home() / "AppData/Local/Programs/KiCad/10.0")) / "bin"
CLI = str(KICAD / "kicad-cli.exe")
PY = str(KICAD / "python.exe")
NAME = "ramsden_carrier"
SCH, PCB = ROOT / f"{NAME}.kicad_sch", ROOT / f"{NAME}.kicad_pcb"
FAB = ROOT / "fab"


def run(*args):
    r = subprocess.run([str(a) for a in args], capture_output=True, text=True, cwd=HERE)
    if r.returncode:
        sys.exit(f"{args[:3]} failed:\n{r.stdout}\n{r.stderr}")
    return r.stdout


def check(report, pattern):
    text = report.read_text(encoding="utf8")
    m = re.search(pattern, text)
    if not m or any(int(n) for n in m.groups()):
        sys.exit(f"{report.name} is not clean:\n{text}")


def main():
    for script in ("gen_sch.py", "gen_fp.py", "gen_pcb.py"):
        run(PY, HERE / script)

    run(CLI, "sch", "erc", "--severity-all", "-o", ROOT / "erc.rpt", SCH)
    check(ROOT / "erc.rpt", r"ERC messages: (\d+)")
    run(CLI, "pcb", "drc", "--severity-all", "--schematic-parity", "-o", ROOT / "drc.rpt", PCB)
    check(ROOT / "drc.rpt", r"Found (\d+) DRC violations \*\*\s+\*\* Found (\d+) unconnected pads \*\*\s+\*\* Found (\d+) Footprint")

    gerbers = FAB / "gerbers"
    gerbers.mkdir(parents=True, exist_ok=True)
    for f in gerbers.iterdir():
        f.unlink()
    layers = "F.Cu,B.Cu,F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"
    run(CLI, "pcb", "export", "gerbers", "--layers", layers, "--subtract-soldermask", "-o", str(gerbers) + "/", PCB)
    run(CLI, "pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "--generate-map",
        "--map-format", "pdf", "-o", str(gerbers) + "/", PCB)
    with zipfile.ZipFile(FAB / f"{NAME}_gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(gerbers.iterdir()):
            if f.suffix != ".pdf":
                z.write(f, f.name)

    # JLCPCB BOM (Comment, Designator, Footprint, LCSC) grouped by part; the LilyGo is not assembled
    groups = {}
    for ref, p in D.PARTS.items():
        if p.get("dnp_bom"):
            continue
        key = (p["value"], p["fp"].split(":")[1], p.get("mpn", ""), p.get("lcsc", ""))
        groups.setdefault(key, []).append(ref)
    with open(FAB / "bom_jlcpcb.csv", "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["Comment", "Designator", "Footprint", "MPN", "LCSC Part #"])
        for (value, fp, mpn, lcsc), refs in sorted(groups.items(), key=lambda kv: kv[1][0]):
            w.writerow([value, ",".join(sorted(refs, key=lambda r: (re.sub(r"\d", "", r), int(re.sub(r"\D", "", r))))),
                        fp, mpn, lcsc])

    # JLCPCB CPL. JLC places parts by their body centre: SMD footprints have their origin there, the
    # through-hole JST headers have it on pin 1, so those use the courtyard centre instead.
    # Y is negated to match the Gerber coordinates.
    import pcbnew
    board = pcbnew.LoadBoard(str(PCB))
    with open(FAB / "cpl_jlcpcb.csv", "w", newline="") as dst:
        w = csv.writer(dst)
        w.writerow(["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
        for fp in sorted(board.GetFootprints(), key=lambda f: f.GetReference()):
            if fp.IsExcludedFromPosFiles():
                continue
            if fp.GetAttributes() & pcbnew.FP_THROUGH_HOLE:
                c = fp.GetCourtyard(pcbnew.F_CrtYd).BBox().Centre()
            else:
                c = fp.GetPosition()
            w.writerow([fp.GetReference(), f"{pcbnew.ToMM(c.x):.3f}mm", f"{-pcbnew.ToMM(c.y):.3f}mm",
                        "Top" if fp.GetLayer() == pcbnew.F_Cu else "Bottom",
                        f"{fp.GetOrientationDegrees() % 360:.0f}"])

    run(CLI, "sch", "export", "pdf", "-o", FAB / f"{NAME}_schematic.pdf", SCH)
    run(CLI, "pcb", "export", "pdf", "--layers", "F.Fab,F.SilkS,Edge.Cuts", "--include-border-title",
        "-o", FAB / f"{NAME}_assembly.pdf", PCB)
    for side in ("top", "bottom"):
        run(CLI, "pcb", "render", "--side", side, "--quality", "high", "--background", "opaque",
            "--width", "1200", "--height", "1600", "--zoom", "1.0", "-o", FAB / f"render_{side}.png", PCB)
    run(CLI, "pcb", "render", "--rotate", "-35,0,-25", "--quality", "high", "--background", "opaque",
        "--width", "1600", "--height", "1200", "--zoom", "0.9", "-o", FAB / "render_3d.png", PCB)
    print("ERC/DRC clean, fabrication files in", FAB)


if __name__ == "__main__":
    main()

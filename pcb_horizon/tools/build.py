"""Regenerates the whole project and the fabrication files. Run with KiCad's python: just pcb

Stops if ERC or DRC (with schematic parity) report anything.
"""
import csv
import os
import pathlib
import re
import shutil
import subprocess
import sys
import zipfile

import design as D

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
SCH, PCB = ROOT / f"{D.NAME}.kicad_sch", ROOT / f"{D.NAME}.kicad_pcb"
FAB = ROOT / "fab"
TEMPLATES = [pathlib.Path(p) for p in ("/app/extensions/Library/template", "/app/share/kicad/template",
                                       "/app/extensions/Library/symbols", "/app/extensions/Library/footprints")]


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


def library_tables():
    """KiCad's stock library tables, so the checks work even if KiCad was never opened."""
    cfg = HERE / "_config"
    os.environ["KICAD_CONFIG_HOME"] = str(cfg)
    for d in (cfg, cfg / "10.0"):
        d.mkdir(exist_ok=True)
        for t in ("sym-lib-table", "fp-lib-table"):
            shutil.copy(next(p / t for p in TEMPLATES if (p / t).exists()), d / t)


def main():
    library_tables()
    (ROOT / "drc.rpt").unlink(missing_ok=True)
    for script in ("gen_sch.py", "gen_fp.py", "gen_pcb.py"):
        print(run("python3", HERE / script), end="")
    run("kicad-cli", "sch", "erc", "--severity-all", "-o", ROOT / "erc.rpt", SCH)
    check(ROOT / "erc.rpt", r"ERC messages: (\d+)")
    run("kicad-cli", "pcb", "drc", "--severity-all", "--schematic-parity", "-o", ROOT / "drc.rpt", PCB)
    check(ROOT / "drc.rpt", r"Found (\d+) DRC violations \*\*\s+\*\* Found (\d+) unconnected pads \*\*\s+\*\* Found (\d+) Footprint")

    gerbers = FAB / "gerbers"
    gerbers.mkdir(parents=True, exist_ok=True)
    for f in gerbers.iterdir():
        f.unlink()
    run("kicad-cli", "pcb", "export", "gerbers", "--layers", "F.Cu,B.Cu,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts",
        "--subtract-soldermask", "-o", f"{gerbers}/", PCB)
    run("kicad-cli", "pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "-o", f"{gerbers}/", PCB)
    with zipfile.ZipFile(FAB / f"{D.NAME}_gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for f in sorted(gerbers.iterdir()):
            z.write(f, f.name)

    groups = {}
    for ref, p in D.PARTS.items():
        if p["buy"]:
            groups.setdefault(p["buy"], []).append(ref)
    with open(FAB / "lista_de_compras.csv", "w", newline="", encoding="utf8") as f:
        w = csv.writer(f)
        w.writerow(["Cantidad", "Componente", "Referencias"])
        for buy, refs in groups.items():
            w.writerow([len(refs), buy, " ".join(refs)])

    run("kicad-cli", "sch", "export", "pdf", "-o", FAB / "esquematico.pdf", SCH)
    for side in ("top", "bottom"):
        run("kicad-cli", "pcb", "render", "--side", side, "--quality", "high", "--background", "opaque",
            "--width", "1800", "--height", "1150", "--zoom", "1.0", "-o", FAB / f"render_{side}.png", PCB)
    # Real part volumes for the collision check of case_horizon/case.py
    run("kicad-cli", "pcb", "export", "step", "--subst-models", "--force", "-o", HERE / "_board.step", PCB)
    print("ERC and DRC clean, files in", FAB)


if __name__ == "__main__":
    main()

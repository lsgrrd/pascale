#!/usr/bin/env python3
"""Compila el simulador: junta la lógica de pascale.ino con ui.h y un Arduino de mentira.

No copia el código: extrae del sketch las constantes, las variables y las funciones que la
pantalla necesita. Si alguna cambia de nombre, falla aquí con un mensaje claro.
"""
import os, pathlib, re, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent
# MODEL=horizon compila la paSCALE Horizon (640x180, táctil en la pantalla) en build/simulator-horizon
MODEL = os.environ.get("MODEL", "nadir")
OUT = ROOT / "build" / ("simulator" if MODEL == "nadir" else f"simulator-{MODEL}")
TFT = pathlib.Path(os.environ.get("TFT_ESPI", pathlib.Path.home() / "Arduino/libraries/TFT_eSPI"))
FUNCTIONS = """tareFunction stepRatio nextRatio targetWeight recordTemperature recordShot showingShotGraph
getShotAxes shotFlowAt shotPreinfusionSeconds shotSmoothFlowAt shotDate incrementCoffeeShotCounter
backflushDue descaleDue acknowledgeMaintenance setDoseFromScale nextSoundMode showToast clockNow
historyCount browseHistory showHistoryShot checkAndIncrementCoffeeShotCounter resetCounterFlag
updateCupDetection trackHeating preheating
shotTrend checkStopAlert learn finishShot settleShot
channelPitch localDate trackEnergy toggleEnergyUnit nextTariff
maintenanceDone figureAt pickFigure toggleFigure nextSaverOption menuStep menuPress
startCalibration stepCalWeight nextCalWeight calNext updateCalibration finishCalibration
netGo openNetSetup updateNetSetup netNext
zenithPairing zenithConnected pairZenith updateZenith linkPacket
wakeScreen trackActivity screenBrightness
bootClick bootDoubleClick bootLongPress menuClick menuLongPress tareClick
touchStep touchUseful touchEvent""".split()

ino = (ROOT / "pascale.ino").read_text(encoding="utf-8").replace("\r\n", "\n")


def between(start, end):
    a, b = ino.find(start), ino.find(end)
    if a < 0 or b < a:
        sys.exit(f"No encontré en pascale.ino el bloque entre {start!r} y {end!r}")
    return ino[a:b]


def function(name):
    m = re.search(rf"^[A-Za-z][\w \*]*\b{name}\([^{{;]*\) \{{.*?^\}}", ino, re.M | re.S)
    if not m:
        sys.exit(f"No encontré la función {name}() en pascale.ino")
    return m.group(0)


bodies = [function(n) for n in FUNCTIONS]
# Como hace Arduino: prototipos primero (sin los que ya traen valores por omisión)
protos = [b[: b.index(" {")] + ";" for b in bodies if "tareFunction" not in b[:40]]
parts = [
    '#include "model.h"\n#include "pascale_link.h"',
    between("const int WIDTH", "// LIBRARY OBJECTS"),
    "TFT_eSPI tft = TFT_eSPI();\nTFT_eSprite sprite = TFT_eSprite(&tft);",
    between("struct Cup {", "// Declared here"),
    "void tareFunction(bool autoTared = false);",
    *protos, *bodies,
]
OUT.mkdir(parents=True, exist_ok=True)
(OUT / "sketch.inc").write_text("\n\n".join(parts), encoding="utf-8")

# El motor de DOOM es C y casi nunca cambia: cada archivo se compila solo si hace falta
ENGINE = ROOT / "src" / "doom"
newest = max(h.stat().st_mtime for h in ENGINE.glob("*.h"))
objects, jobs = [], []
(OUT / "doom").mkdir(exist_ok=True)
for c in sorted(ENGINE.glob("*.c")):
    o = OUT / "doom" / f"{c.stem}.o"
    objects.append(str(o))
    if not o.exists() or o.stat().st_mtime < max(newest, c.stat().st_mtime):
        jobs.append(subprocess.Popen(["gcc", "-O2", "-w", "-fno-pie", "-fno-strict-aliasing", "-c", str(c), "-o", str(o)]))
if any([j.wait() for j in jobs]):
    sys.exit("No compiló src/doom")

env = ROOT / ("env.h" if (ROOT / "env.h").exists() else "env.example.h")
cmd = ["g++", "-std=c++17", "-O2", "-w", "-fpermissive", "-fno-pie", "-no-pie", f"-I{HERE / 'shim'}", f"-I{TFT}",
       f"-I{ROOT}", f"-I{OUT}", f'-DENV_FILE="{env}"', *(["-DPASCALE_HORIZON"] if MODEL == "horizon" else []), str(HERE / "sim.cpp"), str(TFT / "TFT_eSPI.cpp"), *objects,
       "-o", str(OUT / "sim")]
sys.exit(subprocess.run(cmd).returncode)

"""Preview of the board from tools/_geom.json (run with the system python + matplotlib)."""
import json
import pathlib
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, Polygon, Rectangle

HERE = pathlib.Path(__file__).parent
g = json.loads((HERE / "_geom.json").read_text())
out = sys.argv[1] if len(sys.argv) > 1 else str(HERE / "_preview.png")
show_zones = "--zones" in sys.argv

fig, ax = plt.subplots(figsize=(9, 14), dpi=110)
ax.add_patch(Rectangle((100, 100), 25.5, 41.5, fill=False, ec="gold", lw=1.5))
if show_zones:
    for layer, pts in g["zones"]:
        ax.add_patch(Polygon(pts, closed=True, fc=("#c33" if layer == "F" else "#33c"), alpha=0.12, ec="none"))
for ref, x, y, w, h in g["crtyd"]:
    ax.add_patch(Rectangle((x, y), w, h, fill=False, ec="#999", lw=0.5, ls="--"))
for t in g["tracks"]:
    x1, y1, x2, y2, w, layer, net = t
    ax.plot([x1, x2], [y1, y2], color=("#d22" if layer == "F" else "#22d"), lw=w * 22, alpha=0.75,
            solid_capstyle="round")
for p in g["pads"]:
    ax.add_patch(Polygon(p["pts"], closed=True, fc=("#b80" if p["th"] else "#c66"), ec="k", lw=0.3, alpha=0.9))
    cx = sum(q[0] for q in p["pts"]) / len(p["pts"])
    cy = sum(q[1] for q in p["pts"]) / len(p["pts"])
    if p["net"]:
        ax.text(cx, cy, p["net"].replace("+", ""), fontsize=4.2, ha="center", va="center", rotation=60)
for x, y, d, net in g["vias"]:
    ax.add_patch(Circle((x, y), d / 2, fc="#2a2", ec="k", lw=0.3))
for ref, x, y in g["refs"]:
    ax.text(x, y, ref, fontsize=7, color="navy", ha="center", va="center", weight="bold", alpha=0.6)
ax.set_xlim(99, 126.5)
ax.set_ylim(142.5, 99)
ax.set_aspect("equal")
ax.grid(True, lw=0.2)
ax.set_xticks(range(99, 127))
ax.set_yticks(range(99, 143))
ax.tick_params(labelsize=5)
fig.tight_layout()
fig.savefig(out)
print(out)

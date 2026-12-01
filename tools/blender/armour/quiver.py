import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rivet, rotate, sweep, translate, tube

LODS = [{"round": 16, "arrows": 5}, {"round": 10, "arrows": 3}, {"round": 6, "arrows": 0}]

TILT = 18.0


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    place = translate(0.05, 0.12, -0.135) @ rotate(TILT, "Z") @ rotate(-90, "X")
    model.add("case", "LEATHER", [tube(0.055, -0.22, 0.22, d["round"], 0.006, place)])
    trim = [tube(0.06, 0.2, 0.225, d["round"], 0.003, place), tube(0.06, -0.225, -0.2, d["round"], 0.003, place)]
    model.add("bands", "TRIM", trim)
    shafts, fletch = [], []
    for k in range(d["arrows"]):
        a = 2 * math.pi * k / max(1, d["arrows"])
        x, y = 0.025 * math.cos(a), 0.025 * math.sin(a)
        shafts.append(tube(0.005, 0.2, 0.36, 6, 0.0, place @ translate(x, y, 0)))
        fletch.append(tube(0.014, 0.3, 0.355, 6, 0.0, place @ translate(x, y, 0)))
    if shafts:
        model.add("arrows", "LEATHER", shafts)
        model.add("fletching", "STRAP", fletch)
    model.add("strap", "STRAP", [sweep(0.007, [(-0.12, 0.3, -0.1), (0.0, 0.1, -0.17), (0.08, -0.1, -0.15)], 4)] if d["round"] > 6 else [])


if __name__ == "__main__":
    finish("quiver", LODS, build)

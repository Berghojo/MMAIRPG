import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, sweep, translate

LODS = [{"round": 20, "strap": 24}, {"round": 12, "strap": 12}, {"round": 8, "strap": 0}]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    beak = lathe([(0.05, 0.0), (0.045, 0.04), (0.03, 0.1), (0.014, 0.16), (0.0, 0.19)], d["round"], translate(0, 0.075, 0.085) @ rotate(-90 + 18, "X") @ rotate(0, "Z"))
    face = lathe([(0.0, 0.0), (0.075, 0.0), (0.095, 0.03), (0.097, 0.07), (0.075, 0.11), (0.0, 0.125)], d["round"], translate(0, 0.06, 0.02) @ rotate(-90, "X") @ rotate(0, "Z"))
    model.add("mask", "PRIMARY", [beak, face])
    glass, trim, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * 0.036, 0.115, 0.088)
        glass.append(lathe([(0, 0.0), (0.019, 0.0), (0.019, 0.006), (0, 0.01)], d["round"], at))
        trim.append(lathe([(0.024, -0.002), (0.024, 0.008), (0.016, 0.01), (0.016, 0.004)], d["round"], at))
    if d["strap"]:
        strap.append(sweep(0.006, [(0.09 * math.sin(a), 0.1, 0.093 * math.cos(a)) for a in [2 * math.pi * k / d["strap"] for k in range(d["strap"])]], 4, closed=True))
        model.add("straps", "STRAP", strap)
    model.add("lenses", "GLOW", glass)
    model.add("rims", "TRIM", trim)


if __name__ == "__main__":
    finish("plague_mask", LODS, build)

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, sweep, translate

LODS = [{"round": 20, "strap": 24, "tube": 8}, {"round": 12, "strap": 14, "tube": 5}, {"round": 8, "strap": 0, "tube": 0}]

HEAD_Y = 0.105
EYE_X = 0.036
RADIUS = 0.115
LENS = 0.026


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    trim, glass, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * EYE_X, HEAD_Y, RADIUS - 0.004)
        trim.append(lathe([(LENS + 0.008, -0.004), (LENS + 0.008, 0.018), (LENS - 0.002, 0.022), (LENS - 0.002, 0.012), (LENS + 0.004, 0.008)], d["round"], at))
        glass.append(lathe([(0, 0.014), (LENS - 0.003, 0.014), (LENS - 0.003, 0.02), (0, 0.026)], d["round"], at))
    trim.append(sweep(0.006, [(-0.012, HEAD_Y, RADIUS + 0.004), (0.0, HEAD_Y + 0.006, RADIUS + 0.008), (0.012, HEAD_Y, RADIUS + 0.004)], 5 if d["tube"] else 4))
    if d["strap"]:
        ring = [(RADIUS * 1.0 * math.sin(a), HEAD_Y, RADIUS * 1.02 * math.cos(a)) for a in [2 * math.pi * k / d["strap"] for k in range(d["strap"])]]
        strap.append(sweep(0.006, ring, 4, closed=True))
    model.add("rims", "TRIM", trim)
    model.add("lenses", "GLOW", glass)
    if strap:
        model.add("strap", "STRAP", strap)


if __name__ == "__main__":
    finish("goggles", LODS, build)

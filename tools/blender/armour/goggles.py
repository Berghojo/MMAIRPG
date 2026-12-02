import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rotate, sweep, translate

LODS = [{"round": 20, "strap": 24, "tube": 8}, {"round": 12, "strap": 14, "tube": 5}, {"round": 8, "strap": 0, "tube": 0}]

HEAD_Y = 0.104
EYE_X = 0.033
RADIUS = 0.093
LENS = 0.020


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    trim, glass, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * EYE_X, HEAD_Y, RADIUS - 0.002) @ rotate(-sx * 8.0, "Y")
        trim.append(lathe([(LENS + 0.006, -0.004), (LENS + 0.006, 0.011), (LENS - 0.001, 0.014), (LENS - 0.001, 0.007), (LENS + 0.003, 0.004)], d["round"], at))
        glass.append(lathe([(0, 0.008), (LENS - 0.002, 0.008), (LENS - 0.002, 0.013), (0, 0.017)], d["round"], at))
    trim.append(sweep(0.0045, [(-0.012, HEAD_Y, RADIUS + 0.003), (0.0, HEAD_Y + 0.004, RADIUS + 0.006), (0.012, HEAD_Y, RADIUS + 0.003)], 5 if d["tube"] else 4))
    if d["strap"]:
        ring = [(0.096 * math.sin(a), HEAD_Y, 0.108 * math.cos(a) - 0.008) for a in [2 * math.pi * k / d["strap"] for k in range(d["strap"])]]
        strap.append(sweep(0.005, ring, 4, closed=True))
    model.add("rims", "TRIM", trim)
    model.add("lenses", "GLOW", glass)
    if strap:
        model.add("strap", "STRAP", strap)


if __name__ == "__main__":
    finish("goggles", LODS, build)

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, lathe, rotate, shell, sweep, translate

LODS = [{"round": 20, "strap": 24, "across": 14, "along": 10}, {"round": 12, "strap": 12, "across": 8, "along": 6}, {"round": 8, "strap": 0, "across": 6, "along": 4}]

FACE = Dome((0.0, 0.092, 0.024), (0.0, 0.0, 1.0), (0.108, 0.086, 0.108), up=(0.0, 1.0, 0.0), forward=(1.0, 0.0, 0.0))


def face_surface(u, v):
    th = 0.75 + 1.62 * v
    ph = (u - 0.5) * 1.65
    return FACE.at(th, ph)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    beak = lathe([(0.044, 0.0), (0.04, 0.035), (0.026, 0.095), (0.012, 0.155), (0.0, 0.185)], d["round"], translate(0, 0.082, 0.118) @ rotate(18, "X"))
    face = shell(face_surface, d["across"], d["along"], 0.005)
    model.add("mask", "PRIMARY", [beak, face])
    glass, trim, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * 0.036, 0.106, 0.114)
        glass.append(lathe([(0, 0.0), (0.019, 0.0), (0.019, 0.006), (0, 0.01)], d["round"], at))
        trim.append(lathe([(0.024, -0.002), (0.024, 0.008), (0.016, 0.01), (0.016, 0.004)], d["round"], at))
    if d["strap"]:
        strap.append(sweep(0.006, [(0.114 * math.sin(a), 0.105, 0.116 * math.cos(a)) for a in [2 * math.pi * k / d["strap"] for k in range(d["strap"])]], 4, closed=True))
        model.add("straps", "STRAP", strap)
    model.add("lenses", "GLOW", glass)
    model.add("rims", "TRIM", trim)


if __name__ == "__main__":
    finish("plague_mask", LODS, build)

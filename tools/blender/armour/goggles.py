import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, lathe, rivet, rotate, sweep, translate

LODS = [{"round": 22, "strap": 26, "tube": 8, "rivets": True}, {"round": 14, "strap": 14, "tube": 5, "rivets": False}, {"round": 8, "strap": 0, "tube": 0, "rivets": False}]

HEAD_Y = 0.162
EYE_X = 0.032
RADIUS = 0.095
LENS = 0.021


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    trim, glass, strap = [], [], []
    for sx in (-1.0, 1.0):
        at = translate(sx * EYE_X, HEAD_Y, RADIUS - 0.006) @ rotate(-26.0, "X") @ rotate(-sx * 14.0, "Y")
        trim.append(lathe([
            (LENS + 0.007, -0.003), (LENS + 0.008, 0.006), (LENS + 0.006, 0.014),
            (LENS + 0.002, 0.018), (LENS - 0.002, 0.018), (LENS - 0.002, 0.008),
            (LENS + 0.003, 0.004), (LENS + 0.003, -0.003)
        ], d["round"], at))
        glass.append(lathe([(0, 0.009), (LENS - 0.001, 0.009), (LENS - 0.001, 0.014), (0, 0.018)], d["round"], at))
        if d["rivets"]:
            for k in range(6):
                a = 2 * math.pi * k / 6
                r_at = at @ translate((LENS + 0.004) * math.cos(a), (LENS + 0.004) * math.sin(a), 0.016)
                trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0022, 6))
                trim[-1].transform(r_at)
    trim.append(sweep(0.0042, [(-0.014, HEAD_Y + 0.002, RADIUS + 0.002), (0.0, HEAD_Y + 0.007, RADIUS + 0.006), (0.014, HEAD_Y + 0.002, RADIUS + 0.002)], 6 if d["tube"] else 4))
    if d["strap"]:
        ring = []
        for k in range(d["strap"]):
            a = 2 * math.pi * k / d["strap"]
            y = HEAD_Y - 0.014 * (1.0 - math.cos(a)) * 0.5
            ring.append((0.097 * math.sin(a), y, 0.107 * math.cos(a) - 0.010))
        strap.append(sweep(0.0065, ring, 4, closed=True))
    model.add("rims", "TRIM", trim)
    model.add("lenses", "GLOW", glass)
    if strap:
        model.add("strap", "STRAP", strap)


if __name__ == "__main__":
    finish("goggles", LODS, build)

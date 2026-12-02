import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, lathe, rotate, sweep, translate

LODS = [{"ring": 28, "tube": 8, "gem": 10}, {"ring": 16, "tube": 5, "gem": 6}, {"ring": 9, "tube": 0, "gem": 0}]

BAND_Y = 0.146
RX = 0.092
RZ = 0.106
Z_OFF = -0.008
WING = [(0.0, 0.0), (0.035, 0.012), (0.095, 0.055), (0.125, 0.105), (0.068, 0.075), (0.052, 0.118), (0.012, 0.065)]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    ring = [(RX * math.sin(a), BAND_Y - 0.008 * max(0.0, math.cos(a)), RZ * math.cos(a) + Z_OFF) for a in [2 * math.pi * k / d["ring"] for k in range(d["ring"])]]
    model.add("band", "ACCENT", [sweep(0.0055, ring, max(4, d["tube"] or 4), closed=True)])
    wings = []
    for sx in (-1.0, 1.0):
        wing = blade([(-x, y) for x, y in WING], half_thickness=0.003,
                     matrix=translate(sx * RX, BAND_Y, Z_OFF + 0.015) @ rotate(0 if sx > 0 else 180, "Y") @ rotate(-90, "Y") @ rotate(-28, "Z"))
        wings.append(wing)
    model.add("wings", "PRIMARY", wings)
    if d["gem"]:
        model.add("gem", "GLOW", [lathe([(0, 0), (0.011, 0.0), (0.011, 0.005), (0, 0.013)], d["gem"], translate(0.0, BAND_Y - 0.008, RZ + Z_OFF + 0.004) @ rotate(0, "X"))])


if __name__ == "__main__":
    finish("circlet_valkyrie", LODS, build)

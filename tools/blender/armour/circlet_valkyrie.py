import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, lathe, rotate, sweep, translate

LODS = [{"ring": 28, "tube": 8, "gem": 10}, {"ring": 16, "tube": 5, "gem": 6}, {"ring": 9, "tube": 0, "gem": 0}]

BAND_Y = 0.185
RADIUS = 0.108
WING = [(-0.04, 0.0), (0.03, 0.01), (0.1, 0.06), (0.15, 0.16), (0.06, 0.12), (0.03, 0.2), (-0.01, 0.1)]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    ring = [(RADIUS * math.sin(a), BAND_Y + 0.012 * math.cos(2 * a) * 0.0, RADIUS * math.cos(a)) for a in [2 * math.pi * k / d["ring"] for k in range(d["ring"])]]
    model.add("band", "ACCENT", [sweep(0.0085, ring, max(4, d["tube"] or 4), closed=True)])
    wings = []
    for sx in (-1.0, 1.0):
        wing = blade([(-x, y) for x, y in WING], half_thickness=0.004,
                     matrix=translate(sx * RADIUS, BAND_Y - 0.005, 0.0) @ rotate(0 if sx > 0 else 180, "Y") @ rotate(-90, "Y") @ rotate(-20, "Z"))
        wings.append(wing)
    model.add("wings", "PRIMARY", wings)
    if d["gem"]:
        model.add("gem", "GLOW", [lathe([(0, 0), (0.014, 0.0), (0.014, 0.006), (0, 0.016)], d["gem"], translate(0.0, BAND_Y, RADIUS + 0.006) @ rotate(0, "X"))])


if __name__ == "__main__":
    finish("circlet_valkyrie", LODS, build)

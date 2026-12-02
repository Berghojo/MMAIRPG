import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, rivet, shell, surface_rim, torso_normal, torso_point

LODS = [
    {"across": 24, "rim": 6, "rivets": 7},
    {"across": 14, "rim": 4, "rivets": 4},
    {"across": 8, "rim": 0, "rivets": 0},
]

BANDS = 3
SPAN = 1.15
PLATE = 0.0045


def band_surface(i):
    t0 = 0.085 + 0.05 * i - 0.016

    def surface(u, v):
        a = SPAN * (2 * u - 1)
        center = 1.0 - abs(2 * u - 1)
        chevron = -0.016 * (center ** 1.3)
        keel = 0.007 * (center ** 1.8)
        return torso_point(a, t0 + 0.034 * v + chevron, 0.007 + 0.003 * math.sin(math.pi * v) + keel), torso_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(BANDS):
        surface = band_surface(i)
        plates.append(shell(surface, d["across"], 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 0.0, d["across"], 0.003, 0.0045, d["rim"]))
            for k in range(d["rivets"]):
                point, normal = surface((k + 0.5) / d["rivets"], 0.5)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0045))
    model.add("bands", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("plackart_heavy", LODS, build)

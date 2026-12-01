import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, rivet, shell, surface_rim, torso_normal, torso_point

LODS = [
    {"across": 14, "rim": 5, "rivets": 4},
    {"across": 8, "rim": 3, "rivets": 2},
    {"across": 5, "rim": 0, "rivets": 0},
]

PLATE = 0.0035
LAMES = ((0.0, -0.1, 0.42), (-0.075, -0.18, 0.4), (-0.15, -0.26, 0.36))


def lame(index):
    top, bottom, half = LAMES[index]

    def surface(u, v):
        a = half * (2 * u - 1)
        return torso_point(a, top + (bottom - top) * v, 0.016 + 0.004 * index + 0.003 * math.sin(math.pi * u)), torso_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(len(LAMES)):
        surface = lame(i)
        plates.append(shell(surface, d["across"], 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.003, 0.0035, d["rim"]))
            for k in range(d["rivets"]):
                point, normal = surface((k + 0.5) / d["rivets"], 0.25)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.004))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("apron_plates", LODS, build)

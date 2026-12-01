import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [{"across": 12, "rim": 5, "rivets": 4}, {"across": 8, "rim": 3, "rivets": 2}, {"across": 5, "rim": 0, "rivets": 0}]

PLATE = 0.0042
LAMES = ((0.14, 0.2), (0.185, 0.25), (0.23, 0.30))


def lame(index):
    t0, t1 = LAMES[index]

    def surface(u, v):
        a = -0.35 + 1.9 * u
        return limb_point(a, -(t0 + (t1 - t0) * v), 0.012 + 0.004 * index + 0.003 * math.sin(math.pi * v)), limb_normal(a)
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
            for k in range(d["rivets"] if i == 0 else 2):
                point, normal = surface(0.15 + 0.7 * k / 3, 0.4)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0038))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("thigh_guard", LODS, build)

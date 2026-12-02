import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [
    {"across": 28, "rim": 6, "rivets": 8},
    {"across": 16, "rim": 4, "rivets": 4},
    {"across": 8, "rim": 0, "rivets": 0},
]

LAMES = 3
PLATE = 0.0048
FIRST_T = 0.11
STEP = 0.045
LENGTH = 0.054
GAP = 0.18


def lame_surface(index):
    t0 = FIRST_T + STEP * index
    out = 0.005 + 0.0028 * index

    def surface(u, v):
        a = GAP + (2 * math.pi - 2 * GAP) * u
        chevron = 0.012 * max(0.0, math.cos(a - math.pi * 0.5)) * v
        t = t0 + LENGTH * v + chevron
        keel = 0.0035 * max(0.0, math.cos(a - math.pi * 0.5))
        return limb_point(a, -t, out + 0.0025 * math.sin(math.pi * v) + keel), limb_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(LAMES):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], 3 if lod < 2 else 1, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.004, 0.0045, d["rim"]))
            for k in range(d["rivets"]):
                point, normal = surface((k + 0.5) / d["rivets"], 0.45)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0046))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("rerebrace_heavy", LODS, build)

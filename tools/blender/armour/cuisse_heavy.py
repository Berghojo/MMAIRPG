import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [
    {"across": 18, "along": 5, "rim": 6, "rivets": 5},
    {"across": 10, "along": 3, "rim": 4, "rivets": 3},
    {"across": 6, "along": 2, "rim": 0, "rivets": 0},
]

PLATE = 0.0045
LAMES = ((0.14, 0.32, -0.2, 1.4, 0.012), (0.30, 0.38, -0.45, 1.5, 0.014), (0.36, 0.43, -0.45, 1.5, 0.017))


def lame_surface(index):
    t0, t1, a0, a1, out = LAMES[index]

    def surface(u, v):
        a = a0 + (a1 - a0) * u
        return limb_point(a, -(t0 + (t1 - t0) * v), out + 0.003 * math.sin(math.pi * v)), limb_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(len(LAMES)):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], d["along"] if i == 0 else 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.0035, 0.005, d["rim"]))
            for k in range(d["rivets"] if i == 0 else 2):
                u = 0.06 + 0.88 * k / max(1, (d["rivets"] if i == 0 else 2) - 1)
                for v in ((0.1, 0.9) if i == 0 else (0.5,)):
                    point, normal = surface(0.04 if k % 2 == 0 else 0.96, v) if i == 0 else surface(u, v)
                    trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0042))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("cuisse_heavy", LODS, build)

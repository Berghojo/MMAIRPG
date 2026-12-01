import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [
    {"across": 24, "rim": 6, "rivets": 6, "rows": 3},
    {"across": 14, "rim": 4, "rivets": 4, "rows": 2},
    {"across": 8, "rim": 0, "rivets": 0, "rows": 1},
]

T0 = 0.19
LENGTH = 0.05
PLATE = 0.004


def cuff_surface(u, v):
    a = 2 * math.pi * u
    return limb_point(a, -(T0 + LENGTH * v), 0.013 + 0.008 * v), (math.sin(a), 0.2, math.cos(a))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("band", "ACCENT", [shell(cuff_surface, d["across"], d["rows"], PLATE)])
    if d["rim"]:
        trim = [surface_rim(cuff_surface, 0.0, d["across"], 0.003, 0.003, d["rim"]),
                surface_rim(cuff_surface, 1.0, d["across"], 0.003, 0.003, d["rim"])]
        for k in range(d["rivets"]):
            point, normal = cuff_surface((k + 0.5) / d["rivets"], 0.5)
            trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0035))
        model.add("rim", "TRIM", trim)


if __name__ == "__main__":
    finish("cuff_brass", LODS, build)

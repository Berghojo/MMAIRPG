import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [
    {"across": 28, "rim": 6, "rivets": 10, "rows": 6},
    {"across": 16, "rim": 4, "rivets": 5, "rows": 3},
    {"across": 8, "rim": 0, "rivets": 0, "rows": 2},
]

T0, T1 = 0.165, 0.250
PLATE = 0.0042
GAP = 0.12


def cuff_surface(u, v):
    a = GAP + (2 * math.pi - 2 * GAP) * u
    t = T0 + (T1 - T0) * v
    peak = 0.005 * max(0.0, math.cos(a)) * v
    return limb_point(a, -t, 0.004 + 0.009 * v * v + peak), (math.sin(a), 0.28 * v, math.cos(a))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("cuff", "PRIMARY", [shell(cuff_surface, d["across"], d["rows"], PLATE)])
    if d["rim"]:
        trim = [surface_rim(cuff_surface, 1.0, d["across"], 0.003, 0.0045, d["rim"]),
                surface_rim(cuff_surface, 0.0, d["across"], 0.003, 0.0035, d["rim"])]
        for k in range(d["rivets"]):
            point, normal = cuff_surface((k + 0.5) / d["rivets"], 0.55)
            trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0046))
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("cuff_heavy", LODS, build)

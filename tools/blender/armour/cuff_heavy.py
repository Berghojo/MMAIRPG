import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 28, "rim": 6, "rivets": 8, "rows": 6, "straps": True},
    {"across": 16, "rim": 4, "rivets": 4, "rows": 3, "straps": False},
    {"across": 8, "rim": 0, "rivets": 0, "rows": 2, "straps": False},
]

T0, T1 = 0.165, 0.252
PLATE = 0.0040
GAP = 0.14


def cuff_surface(u, v):
    a = GAP + (2 * math.pi - 2 * GAP) * u
    t = T0 + (T1 - T0) * v
    ridge = max(0.0, math.cos(a))
    peak = 0.0055 * (ridge ** 2) * (0.35 + 0.65 * v)
    flute = 0.0018 * math.sin(a * 4.0) * math.sin(math.pi * v)
    return limb_point(a, -t, 0.0032 + 0.0068 * v * v + peak + flute), (math.sin(a), 0.24 * v, math.cos(a))


def strap_surface(y):
    def surf(u, v):
        a = -math.pi * 0.96 + math.pi * 1.92 * u
        return limb_point(a, -(y + 0.010 * (v - 0.5)), 0.0018), limb_normal(a)
    return surf


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("cuff", "PRIMARY", [shell(cuff_surface, d["across"], d["rows"], PLATE)])
    if d["rim"]:
        trim = [surface_rim(cuff_surface, 1.0, d["across"], 0.0032, 0.0044, d["rim"]),
                surface_rim(cuff_surface, 0.0, d["across"], 0.0032, 0.0036, d["rim"])]
        for k in range(d["rivets"]):
            point, normal = cuff_surface((k + 0.5) / d["rivets"], 0.55)
            trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0042))
        model.add("trim", "ACCENT", trim)
    if d["straps"]:
        model.add("straps", "STRAP", [shell(strap_surface(0.175), 16, 1, 0.0028)])


if __name__ == "__main__":
    finish("cuff_heavy", LODS, build)

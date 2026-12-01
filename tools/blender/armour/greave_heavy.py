import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 16, "along": 10, "rim": 6, "rivets": 5},
    {"across": 10, "along": 6, "rim": 4, "rivets": 3},
    {"across": 6, "along": 3, "rim": 0, "rivets": 0},
]

T0, T1 = 0.075, 0.30
SPAN = 1.25
PLATE = 0.0045
RIDGE = 0.011
STAND = 0.007


def surface(u, v):
    a = (2 * u - 1) * SPAN
    keel = max(0.0, 1.0 - abs(2 * u - 1) * 1.6)
    flare = 0.006 * (1.0 - v) ** 2
    height = STAND + RIDGE * keel * keel + flare
    return limb_point(a, -(T0 + (T1 - T0) * v), height), limb_normal(a)


def side_row(a, count, d):
    pieces = []
    for k in range(count):
        point, normal = surface(0.5 + a / (2 * SPAN), 0.12 + 0.78 * k / max(1, count - 1))
        pieces.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0042))
    return pieces


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("shell", "PRIMARY", [shell(surface, d["across"], d["along"], PLATE)])
    if not d["rim"]:
        return
    trim = [surface_rim(surface, 0.0, d["across"], 0.003, 0.0055, d["rim"])]
    keel = []
    for k in range(d["along"] + 1):
        point, normal = surface(0.5, 0.06 + 0.94 * k / d["along"])
        keel.append(tuple(p + n * (PLATE + 0.0025) for p, n in zip(point, normal)))
    trim.append(sweep(0.0042, keel, d["rim"]))
    for sign in (-0.95, 0.95):
        trim += side_row(sign, d["rivets"], d)
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("greave_heavy", LODS, build)

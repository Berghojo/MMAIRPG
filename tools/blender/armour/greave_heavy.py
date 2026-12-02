import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 18, "along": 10, "rim": 6, "rivets": 5, "straps": True},
    {"across": 10, "along": 6, "rim": 4, "rivets": 3, "straps": False},
    {"across": 6, "along": 3, "rim": 0, "rivets": 0, "straps": False},
]

T0, T1 = 0.075, 0.30
SPAN = 1.25
PLATE = 0.0045
RIDGE = 0.012
STAND = 0.006


def surface(u, v):
    a = (2 * u - 1) * SPAN
    keel = max(0.0, 1.0 - abs(2 * u - 1) * 1.65)
    flute = -0.0024 * math.sin(abs(2 * u - 1) * math.pi) * math.sin(math.pi * v)
    flare = 0.005 * (1.0 - v) ** 2 + 0.003 * (v ** 2)
    height = STAND + RIDGE * keel * keel + flare + flute
    return limb_point(a, -(T0 + (T1 - T0) * v), height), limb_normal(a)


def strap_surface(y):
    def surf(u, v):
        a = -math.pi * 0.96 + math.pi * 1.92 * u
        return limb_point(a, -(y + 0.011 * (v - 0.5)), 0.002), limb_normal(a)
    return surf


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
    trim = [surface_rim(surface, 0.0, d["across"], 0.0032, 0.0052, d["rim"]),
            surface_rim(surface, 1.0, d["across"], 0.0032, 0.0045, d["rim"])]
    keel = []
    for k in range(d["along"] + 1):
        point, normal = surface(0.5, 0.04 + 0.92 * k / d["along"])
        keel.append(tuple(p + n * (PLATE + 0.0025) for p, n in zip(point, normal)))
    trim.append(sweep(0.0042, keel, d["rim"]))
    for sign in (-0.95, 0.95):
        trim += side_row(sign, d["rivets"], d)
    model.add("trim", "ACCENT", trim)
    if d["straps"]:
        model.add("straps", "STRAP", [shell(strap_surface(y), 16, 1, 0.003) for y in (0.12, 0.25)])


if __name__ == "__main__":
    finish("greave_heavy", LODS, build)

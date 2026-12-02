import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim

LODS = [{"across": 14, "rim": 5, "rivets": 4, "straps": True}, {"across": 8, "rim": 3, "rivets": 2, "straps": False}, {"across": 5, "rim": 0, "rivets": 0, "straps": False}]

PLATE = 0.0042
LAMES = ((0.14, 0.205), (0.185, 0.255), (0.23, 0.305))


def lame(index):
    t0, t1 = LAMES[index]

    def surface(u, v):
        a = -0.35 + 1.9 * u
        keel = max(0.0, 1.0 - abs(u - 0.5) * 2.6)
        chevron = 0.011 * (keel ** 1.4) * v
        return limb_point(a, -(t0 + (t1 - t0) * v + chevron), 0.010 + 0.0035 * index + 0.0045 * keel * keel + 0.0025 * math.sin(math.pi * v)), limb_normal(a)
    return surface


def strap_surface(y):
    def surf(u, v):
        a = -math.pi * 0.96 + math.pi * 1.92 * u
        return limb_point(a, -(y + 0.010 * (v - 0.5)), 0.002), limb_normal(a)
    return surf


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(len(LAMES)):
        surface = lame(i)
        plates.append(shell(surface, d["across"], 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.0032, 0.0038, d["rim"]))
            if i == 0:
                trim.append(surface_rim(surface, 0.0, d["across"], 0.0030, 0.0035, d["rim"]))
            for k in range(d["rivets"] if i == 0 else 2):
                point, normal = surface(0.14 + 0.72 * k / max(1, (d["rivets"] if i == 0 else 2) - 1), 0.42)
                trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0038))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)
    if d["straps"]:
        model.add("straps", "STRAP", [shell(strap_surface(y), 16, 1, 0.003) for y in (0.17, 0.27)])


if __name__ == "__main__":
    finish("thigh_guard", LODS, build)

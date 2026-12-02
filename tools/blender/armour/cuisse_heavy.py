import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, limb_normal, limb_point, rivet, shell, surface_rim, sweep

LODS = [
    {"across": 20, "along": 6, "rim": 6, "rivets": 5, "straps": True},
    {"across": 12, "along": 3, "rim": 4, "rivets": 3, "straps": False},
    {"across": 6, "along": 2, "rim": 0, "rivets": 0, "straps": False},
]

PLATE = 0.0045
LAMES = ((0.14, 0.32, -0.22, 1.42, 0.009), (0.30, 0.38, -0.42, 1.48, 0.012), (0.36, 0.43, -0.42, 1.48, 0.015))


def lame_surface(index):
    t0, t1, a0, a1, out = LAMES[index]

    def surface(u, v):
        a = a0 + (a1 - a0) * u
        keel = max(0.0, 1.0 - abs(u - 0.40) * 2.8)
        flute = -0.0022 * math.sin(min(1.0, abs(u - 0.40) * 2.1) * math.pi) * math.sin(math.pi * v)
        chevron = 0.015 * (keel ** 1.4) * v
        t = t0 + (t1 - t0) * v + chevron
        lift = out + 0.0068 * (keel ** 2) + 0.003 * math.sin(math.pi * v) + flute
        return limb_point(a, -t, lift), limb_normal(a)
    return surface


def strap_surface(y):
    def surface(u, v):
        a = -math.pi * 0.96 + math.pi * 1.92 * u
        return limb_point(a, -(y + 0.012 * (v - 0.5)), 0.002), limb_normal(a)
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim, straps = [], [], []
    for i in range(len(LAMES)):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], d["along"] if i == 0 else 2, PLATE))
        if d["rim"]:
            trim.append(surface_rim(surface, 1.0, d["across"], 0.0035, 0.005, d["rim"]))
            if i == 0:
                trim.append(surface_rim(surface, 0.0, d["across"], 0.0032, 0.0045, d["rim"]))
                keel_pts = [tuple(p + n * (PLATE + 0.002) for p, n in zip(*surface(0.40, k / 6))) for k in range(7)]
                trim.append(sweep(0.0036, keel_pts, d["rim"]))
            for k in range(d["rivets"] if i == 0 else 2):
                u = 0.06 + 0.88 * k / max(1, (d["rivets"] if i == 0 else 2) - 1)
                for v in ((0.12, 0.88) if i == 0 else (0.5,)):
                    point, normal = surface(0.05 if k % 2 == 0 else 0.95, v) if i == 0 else surface(u, v)
                    trim.append(rivet(tuple(p + n * PLATE for p, n in zip(point, normal)), normal, 0.0042))
    if d["straps"]:
        for y in (0.19, 0.34):
            straps.append(shell(strap_surface(y), 18, 1, 0.003))
    model.add("plates", "PRIMARY", plates)
    if trim:
        model.add("trim", "ACCENT", trim)
    if straps:
        model.add("straps", "STRAP", straps)


if __name__ == "__main__":
    finish("cuisse_heavy", LODS, build)

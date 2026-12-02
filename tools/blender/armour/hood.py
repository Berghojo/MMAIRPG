import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, shell, smoothstep, surface_rim

LODS = [
    {"across": 28, "along": 16, "rim": 6},
    {"across": 16, "along": 9, "rim": 4},
    {"across": 8, "along": 5, "rim": 0},
]

DOME = Dome((0.0, 0.114, -0.008), (1.0, 0.0, 0.0), (0.112, 0.136, 0.130), up=(0.0, 0.0, -1.0), forward=(0.0, 1.0, 0.0))


def surface(u, v):
    ph = -0.5 * math.pi + 2.0 * math.pi * u
    s = math.sin(ph)
    c = math.cos(ph)
    th_rim = 2.02 + 0.34 * s - 0.74 * max(0.0, -s)
    th = 0.002 + (th_rim - 0.002) * v
    pt, nrm = DOME.at(th, ph)
    x, y, z = pt
    top_weight = max(0.0, s) ** 2.4
    dorsal = 0.022 * top_weight * (0.25 + 0.75 * v)
    back_tip = 0.050 * ((1.0 - v) ** 1.6) * (0.4 + 0.6 * max(0.0, s))
    brow_peak = 0.022 * (v ** 3) * (max(0.0, s) ** 2.8)
    cheek_drape = 0.017 * (v ** 2) * (abs(c) ** 2) * (1.0 - max(0.0, s))
    folds = 0.0035 * math.sin(ph * 6.0) * (v ** 1.5)
    x = x * (0.97 + 0.04 * v) + (1.0 if x >= 0 else -1.0) * (cheek_drape + folds * 0.5)
    y = y + dorsal + brow_peak * 0.28 - 0.010 * (1.0 - v) ** 2
    z = z - back_tip + brow_peak + folds * 0.4
    return (x, y, z), nrm


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("hood", "PRIMARY", [shell(surface, d["across"], d["along"], 0.0055)])
    if d["rim"]:
        model.add("trim", "ACCENT", [surface_rim(surface, 1.0, d["across"], 0.005, 0.0036, d["rim"])])


if __name__ == "__main__":
    finish("hood", LODS, build)

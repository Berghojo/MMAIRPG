import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, shell, surface_rim

LODS = [
    {"across": 30, "along": 18, "rim": 6},
    {"across": 16, "along": 9, "rim": 4},
    {"across": 8, "along": 5, "rim": 0},
]

DOME = Dome((0.0, 0.122, -0.014), (1.0, 0.0, 0.0), (0.128, 0.152, 0.146), up=(0.0, 0.0, -1.0), forward=(0.0, 1.0, 0.0))


def surface(u, v):
    ph = -0.5 * math.pi + 2.0 * math.pi * u
    s = math.sin(ph)
    c = math.cos(ph)
    th_rim = 2.08 + 0.36 * s - 0.72 * max(0.0, -s)
    th = 0.002 + (th_rim - 0.002) * v
    pt, nrm = DOME.at(th, ph)
    x, y, z = pt
    top_weight = max(0.0, s) ** 2.0
    dorsal = 0.034 * top_weight * (0.20 + 0.80 * v)
    back_tip = 0.078 * ((1.0 - v) ** 1.45) * (0.45 + 0.55 * max(0.0, s))
    brow_peak = 0.044 * (v ** 2.6) * (max(0.0, s) ** 2.6)
    cheek_drape = 0.028 * (v ** 1.8) * (abs(c) ** 1.8) * (1.0 - 0.65 * max(0.0, s))
    drape_folds = 0.0075 * math.sin(ph * 5.0 + 0.5) * (v ** 1.4) + 0.004 * math.cos(ph * 9.0) * (v ** 1.8)
    x = x * (0.98 + 0.08 * v) + (1.0 if x >= 0 else -1.0) * (cheek_drape + drape_folds * 0.6)
    y = y + dorsal + brow_peak * 0.22 - 0.016 * (1.0 - v) ** 1.8 - 0.028 * (v ** 2.2) * max(0.0, -s)
    z = z - back_tip + brow_peak + drape_folds * 0.5
    return (x, y, z), nrm


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("hood", "PRIMARY", [shell(surface, d["across"], d["along"], 0.0065)])
    if d["rim"]:
        model.add("trim", "ACCENT", [surface_rim(surface, 1.0, d["across"], 0.0055, 0.0038, d["rim"])])


if __name__ == "__main__":
    finish("hood", LODS, build)

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, lathe, sweep, tube
from mm_steam import bolt_circle, collar, gauge, ribs, valve_wheel

LODS = [
    {"round": 22, "fine": 10, "detail": True},
    {"round": 12, "fine": 6, "detail": True},
    {"round": 7, "fine": 4, "detail": False},
]

BODY = [(0, -0.2), (0.05, -0.195), (0.085, -0.16), (0.09, -0.12), (0.09, 0.1), (0.085, 0.14), (0.05, 0.18), (0, 0.19)]


def cage_bar(angle, radius, z0, z1, fine):
    return sweep(0.006, [(radius * math.cos(angle), radius * math.sin(angle), z) for z in (z0, (z0 + z1) / 2, z1)], max(4, fine - 3))


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("body", "METAL", lathe(BODY, n))
    model.add("stripe", "GLOW", [tube(0.0915, z - 0.012, z + 0.012, n, 0.0) for z in (-0.06, 0.06)])
    brass = [collar(0.095, z, 0.018, n, 0.0, 0.0) for z in (-0.14, 0.12)]
    brass.append(tube(0.03, 0.18, 0.235, n, 0.005))
    brass.append(lathe([(0, -0.215), (0.045, -0.215), (0.055, -0.195), (0, -0.19)], n))
    model.add("brass", "TRIM", brass)
    if d["detail"]:
        hub = (0.0, 0.0, 0.265)
        model.add("valve", "TRIM", valve_wheel(hub, (0, 0, 1), 0.06, 5, 14), motion="spin", pivot=hub, axis=(0, 0, 1), amount=1.0)
        bars = [cage_bar(2 * math.pi * k / 4 + math.pi / 4, 0.045, 0.19, 0.265, d["fine"]) for k in range(4)]
        model.add("safety_cage", "METAL", bars)
        model.add("bolts", "METAL", bolt_circle((0, 0, -0.18), (0, 0, 1), 0.065, 10, 0.006, hexagonal=True)
                  + bolt_circle((0, 0, 0.17), (0, 0, 1), 0.06, 8, 0.005))
        gauge(model, "gauge", (0.0, 0.0905, 0.0), (0, 1, 0), 0.035, 2.4, n, True)
        model.add("ribs", "METAL", ribs(0.0, 0.0, -0.1, 0.1, 0.0925, 5, 0.006, n))
    model.add("handles", "LEATHER", [sweep(0.01, [(side * 0.09, 0.0, -0.03), (side * 0.135, 0.0, -0.03), (side * 0.135, 0.0, 0.07), (side * 0.09, 0.0, 0.07)], 5)
                                     for side in (1, -1)])


if __name__ == "__main__":
    author("valve_canister", len(LODS), build, views=((0.6, 0.45, 0.35), (-0.5, 0.4, -0.3)), target=(0, 0, 0.03), lens=45)

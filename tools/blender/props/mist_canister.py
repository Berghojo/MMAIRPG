import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, sweep, tube
from mm_steam import bolt_circle, collar, gauge, ribs, valve_wheel

LODS = [
    {"round": 20, "fine": 10, "detail": True},
    {"round": 12, "fine": 6, "detail": True},
    {"round": 7, "fine": 4, "detail": False},
]

BODY = [(0, -0.17), (0.04, -0.165), (0.065, -0.14), (0.068, -0.1), (0.068, 0.09), (0.062, 0.13), (0.04, 0.16), (0, 0.17)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("body", "METAL", lathe(BODY, n))
    model.add("window", "GLOW", box((0.0685, 0.0, 0.0), (0.003, 0.014, 0.07), 0.0, 1))
    brass = [collar(0.0715, z, 0.016, n, 0.0, 0.0) for z in (-0.12, 0.1)]
    brass.append(tube(0.02, 0.16, 0.2, n, 0.004))
    brass.append(lathe([(0, -0.185), (0.03, -0.185), (0.038, -0.17), (0, -0.168)], n))
    if d["detail"]:
        brass += ribs(0.0, 0.0, -0.09, 0.07, 0.0695, 4, 0.004, n)
        brass.append(sweep(0.007, [(0.0, 0.0, 0.19), (0.0, 0.03, 0.2), (0.0, 0.07, 0.19), (0.0, 0.09, 0.15)], d["fine"]))
    model.add("brass", "TRIM", brass)
    if d["detail"]:
        hub = (0.0, 0.0, 0.215)
        model.add("valve", "TRIM", valve_wheel(hub, (0, 0, 1), 0.045, 4, 12), motion="spin", pivot=hub, axis=(0, 0, 1), amount=1.0)
        model.add("bolts", "METAL", bolt_circle((0, 0, -0.135), (0, 0, 1), 0.052, 8, 0.0055, hexagonal=True)
                  + bolt_circle((0, 0, 0.14), (0, 0, 1), 0.045, 6, 0.005))
        gauge(model, "gauge", (-0.0645, 0.0, 0.04), (-1, 0, 0), 0.026, 2.4, n, True)
    model.add("straps", "LEATHER", [tube(0.0695, z - 0.01, z + 0.01, n, 0.0) for z in (-0.045, 0.045)])


if __name__ == "__main__":
    author("mist_canister", len(LODS), build, views=((0.5, 0.35, 0.3), (-0.45, 0.3, -0.2)), target=(0, 0, 0.02), lens=45)

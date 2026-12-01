import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, lathe, sweep, tube
from mm_steam import bolt_circle, collar, gauge, ribs

LODS = [
    {"round": 20, "fine": 10, "detail": True},
    {"round": 12, "fine": 6, "detail": True},
    {"round": 7, "fine": 4, "detail": False},
]

BODY = [(0, -0.085), (0.03, -0.08), (0.058, -0.055), (0.07, -0.02), (0.07, 0.02), (0.058, 0.055), (0.035, 0.078), (0, 0.082)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("body", "METAL", lathe(BODY, n))
    brass = [tube(0.026, 0.075, 0.11, n, 0.004), collar(0.0715, 0.0, 0.014, n, 0.0, 0.0)]
    if d["detail"]:
        brass += ribs(0.0, 0.0, -0.045, 0.045, 0.0715, 3, 0.006, n)
        brass.append(lathe([(0, -0.09), (0.016, -0.09), (0.022, -0.082), (0, -0.08)], n))
        brass.append(sweep(0.0042, [(0.0, 0.03 * math.cos(2 * math.pi * k / 12), 0.135 + 0.03 * math.sin(2 * math.pi * k / 12)) for k in range(12)],
                           5, closed=True))
    model.add("brass", "TRIM", brass)
    if d["detail"]:
        straps = []
        for k in range(10):
            a = 2 * math.pi * k / 10
            straps.append(sweep(0.0032, [(0.0715 * math.cos(a) * s, 0.0715 * math.sin(a) * s, z) for s, z in
                                         ((0.62, -0.074), (0.93, -0.05), (1.0, 0.0), (0.93, 0.05), (0.62, 0.074))], 4))
        model.add("straps", "METAL", straps)
        gauge(model, "gauge", (0.0, 0.0705, 0.0), (0, 1, 0), 0.02, 2.2, n, True)
        model.add("bolts", "METAL", bolt_circle((0, 0, 0.072), (0, 0, 1), 0.04, 6, 0.0045))
    model.add("pin", "GLOW", tube(0.0045, 0.11, 0.122, 6, 0.0))


if __name__ == "__main__":
    author("pressure_grenade", len(LODS), build, views=((0.3, 0.2, 0.15), (-0.25, 0.2, -0.1)), target=(0, 0, 0.02), lens=50)

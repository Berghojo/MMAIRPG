import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, sweep, tube
from mm_steam import collar, rivet

LODS = [
    {"round": 20, "cage": True},
    {"round": 12, "cage": True},
    {"round": 6, "cage": False},
]

GLASS = [(0, -0.09), (0.024, -0.088), (0.04, -0.07), (0.046, -0.04), (0.046, 0.0), (0.04, 0.03), (0.02, 0.05), (0.012, 0.07), (0.012, 0.085), (0, 0.085)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("glass", "GLOW", lathe(GLASS, n))
    brass = [lathe([(0, 0.07), (0.018, 0.07), (0.02, 0.09), (0.016, 0.105), (0, 0.108)], n), collar(0.0225, 0.082, 0.012, n, 0.0, 0.0)]
    brass.append(lathe([(0, -0.1), (0.022, -0.1), (0.03, -0.09), (0.0, -0.088)], n))
    model.add("brass", "TRIM", brass)
    if d["cage"]:
        straps = []
        for k in range(4):
            a = 2 * math.pi * (k + 0.5) / 4
            path = [(0.048 * math.cos(a), 0.048 * math.sin(a), z) for z in (-0.07, -0.03, 0.0, 0.03)]
            straps.append(sweep(0.0034, [(p[0] * (1 - 0.0 * i), p[1], p[2]) for i, p in enumerate(path)], 4))
        straps.append(collar(0.0475, -0.01, 0.01, n, 0.0, 0.0))
        model.add("straps", "METAL", straps)
        model.add("label", "LEATHER", box((0.0475, 0.0, -0.02), (0.0025, 0.016, 0.022), 0.0, 1))
    model.add("cork", "LEATHER", lathe([(0, 0.105), (0.011, 0.105), (0.013, 0.118), (0, 0.12)], max(6, n // 2)))


if __name__ == "__main__":
    author("heal_vial", len(LODS), build, views=((0.35, 0.2, 0.2), (-0.3, 0.15, -0.15)), target=(0, 0, 0.0), lens=50)

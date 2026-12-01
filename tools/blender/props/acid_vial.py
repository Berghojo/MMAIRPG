import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, sweep, tube
from mm_steam import collar, hex_bolt

LODS = [
    {"round": 20, "cage": True},
    {"round": 12, "cage": True},
    {"round": 6, "cage": False},
]

FLASK = [(0, -0.075), (0.03, -0.072), (0.052, -0.05), (0.058, -0.015), (0.05, 0.02), (0.03, 0.048), (0.014, 0.06), (0.012, 0.09), (0, 0.09)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("glass", "GLOW", lathe(FLASK, n))
    model.add("stopper", "TRIM", [lathe([(0, 0.085), (0.017, 0.085), (0.02, 0.1), (0.011, 0.115), (0, 0.117)], n),
                                  collar(0.0185, 0.078, 0.012, n, 0.0, 0.0)])
    if d["cage"]:
        bars = []
        for k in range(6):
            a = 2 * math.pi * (k + 0.5) / 6
            bars.append(sweep(0.003, [(0.06 * math.cos(a), 0.06 * math.sin(a), z) for z in (-0.06, -0.02, 0.01)], 4))
        bars.append(collar(0.0595, -0.03, 0.008, n, 0.0, 0.0))
        bars.append(tube(0.034, -0.082, -0.07, n, 0.003))
        model.add("cage", "METAL", bars)
        model.add("warning_plate", "TRIM", box((0.0605, 0.0, -0.012), (0.003, 0.014, 0.014), 0.001, 1))
        model.add("plate_bolts", "METAL", hex_bolt((0.0636, 0.0, -0.012), (1, 0, 0), 0.0045, 0.003, False))


if __name__ == "__main__":
    author("acid_vial", len(LODS), build, views=((0.3, 0.2, 0.15), (-0.3, 0.15, -0.1)), target=(0, 0, 0.0), lens=50)

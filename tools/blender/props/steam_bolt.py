import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, lathe, rotate, tube
from mm_steam import collar, ribs

LODS = [
    {"round": 20, "fins": 4, "ribs": 5},
    {"round": 12, "fins": 4, "ribs": 2},
    {"round": 6, "fins": 0, "ribs": 0},
]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("core", "GLOW", lathe([(0, -0.16), (0.022, -0.15), (0.044, -0.08), (0.048, 0.0), (0.04, 0.09), (0.018, 0.15), (0, 0.19)], n))
    shell = [lathe([(0, 0.215), (0.012, 0.2), (0.026, 0.165), (0.0, 0.165)], n)]
    shell.append(tube(0.056, 0.02, 0.05, n, 0.006))
    shell.append(tube(0.052, -0.1, -0.075, n, 0.004))
    shell += ribs(0.0, 0.0, -0.12, 0.0, 0.052, d["ribs"], 0.007, n) if d["ribs"] else []
    model.add("rings", "TRIM", shell)
    fins = []
    for k in range(d["fins"]):
        a = 2 * math.pi * k / d["fins"] + math.pi / 4
        fin = box((0.07, 0, -0.14), (0.022, 0.003, 0.04), 0.001, 1)
        fin.transform(rotate(math.degrees(a), "Z"))
        fins.append(fin)
    if fins:
        model.add("fins", "METAL", fins)
    model.add("nozzle", "METAL", tube(0.03, -0.2, -0.15, n, 0.004))


if __name__ == "__main__":
    author("steam_bolt", len(LODS), build, views=((0.7, 0.4, 0.5), (-0.5, 0.3, -0.6)), target=(0, 0, 0), lens=45)

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import lathe, sweep, tube
from mm_steam import bolt_circle, chain_links, collar

LODS = [
    {"round": 16, "fine": 8, "links": 6, "bolts": True, "chain": True},
    {"round": 10, "fine": 5, "links": 4, "bolts": False, "chain": True},
    {"round": 6, "fine": 4, "links": 0, "bolts": False, "chain": False},
]

SHANK_BACK = -0.22
HEAD_TIP = 0.62
CHAIN_END = -1.15


def eye_path(samples):
    return [(0.03 * math.cos(2 * math.pi * k / samples), 0.0, SHANK_BACK - 0.02 + 0.03 * math.sin(2 * math.pi * k / samples))
            for k in range(samples)]


def barb_path(side, samples):
    return [(side * (0.02 + 0.08 * math.sin(math.pi / 2 * k / samples)), 0.0, 0.24 + 0.2 * k / samples) for k in range(samples + 1)]


def build(model, lod):
    d = LODS[lod]
    n, f = d["round"], d["fine"]
    model.add("shank", "METAL", [tube(0.021, SHANK_BACK, 0.2, n, 0.004),
                                 lathe([(0, 0.2), (0.021, 0.2), (0.034, 0.24), (0.034, 0.3), (0, 0.3)], n)])
    model.add("head", "TRIM", lathe([(0, 0.3), (0.034, 0.3), (0.05, 0.36), (0.044, 0.45), (0.026, 0.55), (0, HEAD_TIP)], n))
    model.add("barbs", "METAL", [sweep(0.011, barb_path(side, f), max(4, f - 1)) for side in (1, -1)])
    model.add("collar", "TRIM", collar(0.03, SHANK_BACK + 0.04, 0.03, n, 0.0, 0.0))
    model.add("eye", "TRIM", sweep(0.008, eye_path(14 if lod == 0 else 8), 5 if lod == 0 else 4, closed=True))
    if d["bolts"]:
        model.add("collar_bolts", "METAL", bolt_circle((0, 0, SHANK_BACK + 0.055), (0, 0, 1), 0.03, 6, 0.005))
    if d["chain"]:
        model.add("chain", "METAL", chain_links([(0.0, 0.0, SHANK_BACK - 0.05), (0.0, 0.0, CHAIN_END)], 0.07, 0.022, 0.0058, d["links"]))


if __name__ == "__main__":
    author("harpoon_anchor", len(LODS), build, views=((1.4, 0.9, 0.9), (-1.2, 0.2, 0.9)), target=(0, 0, -0.25))

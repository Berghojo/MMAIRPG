import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, lathe, frame, ring, slab, sweep, tube
from mm_steam import bolt_circle, gear

LODS = [
    {"round": 32, "fine": 12, "turns": 10, "teeth": 20, "detail": True},
    {"round": 18, "fine": 8, "turns": 6, "teeth": 14, "detail": False},
    {"round": 8, "fine": 4, "turns": 0, "teeth": 8, "detail": False},
]

AXLE_Y, AXLE_Z = 0.52, -0.06
DRUM_HALF = 0.15
CHEEK = [(-0.2, 0.1), (0.2, 0.1), (0.14, 0.34), (0.3, 0.86), (0.24, 0.98), (0.16, 0.96), (0.02, 0.72), (-0.16, 0.72), (-0.26, 0.6), (-0.24, 0.4)]
LEGS = [(0.0, 0.52), (math.radians(125), 0.48), (math.radians(-125), 0.48)]


def across(x0, x1, radius, segments, y=AXLE_Y, z=AXLE_Z, bevel=0.0):
    return tube(radius, 0, x1 - x0, segments, bevel, frame((x0, y, z), (1, 0, 0)))


def build(model, lod):
    d = LODS[lod]
    n, f = d["round"], d["fine"]
    up = frame((0, 0, 0), (0, 1, 0))
    model.add("foot", "METAL", lathe([(0, 0.05), (0.2, 0.05), (0.24, 0.08), (0.22, 0.13), (0, 0.13)], n, up))
    legs, claws = [], []
    for turn, reach in LEGS:
        s, c = math.sin(turn), math.cos(turn)
        legs.append(sweep(0.03, [(0.16 * s, 0.1, 0.16 * c), (0.36 * s, 0.12, 0.36 * c), (reach * s, 0.02, reach * c)], f))
        claws.append(lathe([(0, 0.0), (0.05, 0.0), (0.06, 0.02), (0.035, 0.05), (0, 0.055)], n // 2 + 2, frame((reach * s, 0, reach * c), (0, 1, 0))))
    model.add("legs", "METAL", legs)
    model.add("claws", "TRIM", claws)
    model.add("cheeks", "METAL", [slab(CHEEK, 0.014, 0.006 if d["detail"] else 0.0, 1, frame((side * (DRUM_HALF + 0.03), 0, 0), (0, 0, 1))) for side in (1, -1)])
    model.add("axle", "TRIM", across(-0.25, 0.27, 0.028, n // 2 + 2, bevel=0.006))
    model.add("drum", "LEATHER", across(-DRUM_HALF, DRUM_HALF, 0.1, n))
    model.add("flanges", "TRIM", [across(x, x + 0.018, 0.2, n, bevel=0.005) for x in (-DRUM_HALF, DRUM_HALF - 0.018)])
    if d["turns"]:
        step = 2 * (DRUM_HALF - 0.035) / d["turns"]
        model.add("cable", "METAL", [ring(0.158, 0.1, -0.5 * step * 0.9, 0.5 * step * 0.9, n, frame((-DRUM_HALF + 0.035 + step * (k + 0.5), AXLE_Y, AXLE_Z), (1, 0, 0)))
                                     for k in range(d["turns"])])
    else:
        model.add("cable", "METAL", across(-DRUM_HALF + 0.02, DRUM_HALF - 0.02, 0.155, n))
    gear(model, "wheel", (0.215, AXLE_Y, AXLE_Z), (1, 0, 0), 0.15, d["teeth"], 0.024, n, 0.0)
    model.add("crank", "METAL", sweep(0.016, [(-0.24, AXLE_Y, AXLE_Z), (-0.27, AXLE_Y, AXLE_Z), (-0.275, AXLE_Y + 0.17, AXLE_Z - 0.06), (-0.36, AXLE_Y + 0.17, AXLE_Z - 0.06)], f))
    model.add("grip", "LEATHER", across(-0.41, -0.31, 0.027, n // 2 + 2, AXLE_Y + 0.17, AXLE_Z - 0.06, 0.006))
    model.add("pulley", "TRIM", across(-DRUM_HALF - 0.02, DRUM_HALF + 0.02, 0.034, n // 2 + 2, 0.92, 0.215))
    model.add("sheave", "TRIM", ring(0.075, 0.03, -0.022, 0.022, n, frame((0, 0.92, 0.215), (1, 0, 0))))
    model.add("coil", "GLOW", tube(0.052, 0, 0.13, n // 2 + 2, 0.012, frame((0, 0.13, -0.17), (0, 1, 0))))
    model.add("cap", "TRIM", lathe([(0, 0.0), (0.066, 0.0), (0.066, 0.02), (0.03, 0.045), (0, 0.05)], n // 2 + 2, frame((0, 0.26, -0.17), (0, 1, 0))))
    if d["detail"]:
        model.add("coil_bands", "METAL", [ring(0.06, 0.05, z, z + 0.012, 16, frame((0, 0.13, -0.17), (0, 1, 0))) for z in (0.02, 0.055, 0.09)])
        model.add("lamps", "GLOW", [lathe([(0, 0), (0.022, 0), (0.018, 0.016), (0, 0.022)], 10, frame((side * (DRUM_HALF + 0.045), 0.9, 0.215), (side, 0, 0))) for side in (1, -1)])
        model.add("bolts", "TRIM", bolt_circle((0, 0.13, 0), (0, 1, 0), 0.19, 6, 0.012))
        model.add("braces", "METAL", [box((0, 0.36, 0.14), (DRUM_HALF + 0.03, 0.014, 0.022), 0.004), box((0, 0.66, -0.2), (DRUM_HALF + 0.03, 0.014, 0.022), 0.004)])


if __name__ == "__main__":
    author("rope_winch", len(LODS), build, views=((0.8, 0.45, 0.9), (-0.9, 0.35, -0.5), (0.0, 0.15, 1.0)), target=(0, 0.5, 0.0), lens=45)

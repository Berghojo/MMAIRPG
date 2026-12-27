import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import box, frame, lathe, ring, rotate, sweep
from mm_steam import rivet

LODS = [{"round": 18, "windings": 8, "detail": True}, {"round": 14, "windings": 6, "detail": False}, {"round": 7, "windings": 0, "detail": False}]

FOOT = [(0, 0.0), (0.24, 0.0), (0.25, 0.03), (0.2, 0.07), (0.17, 0.16), (0.19, 0.19), (0.19, 0.22), (0, 0.22)]
CORE = [(0, 0.2), (0.1, 0.2), (0.072, 1.18), (0, 1.18)]
CAP = [(0, 1.16), (0.13, 1.16), (0.14, 1.19), (0.05, 1.24), (0.04, 1.32), (0, 1.32)]
CROWN_HEIGHT, CROWN_RADIUS = 1.36, 0.2
TIP = [(0, 1.36), (0.045, 1.4), (0.05, 1.45), (0.03, 1.5), (0, 1.53)]
LEGS = 3


def circle(radius, height, corners):
    return [(radius * math.cos(2 * math.pi * k / corners), height, radius * math.sin(2 * math.pi * k / corners)) for k in range(corners)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    upward = frame((0, 0, 0), (0, 1, 0))
    model.add("foot", "METAL", lathe(FOOT, n, upward))
    model.add("core", "LEATHER", lathe(CORE, n, upward))
    model.add("cap", "TRIM", lathe(CAP, n, upward))
    model.add("crown", "TRIM", sweep(0.055, circle(CROWN_RADIUS, CROWN_HEIGHT, n), 8 if d["detail"] else 5, closed=True))
    model.add("tip", "GLOW", lathe(TIP, max(6, n // 2), upward))
    spokes = [box((0, CROWN_HEIGHT - 0.02, CROWN_RADIUS * 0.5), (0.014, 0.014, CROWN_RADIUS * 0.5), 0.0, 1, rotate(120.0 * k, "Y")) for k in range(LEGS)]
    model.add("spokes", "METAL", spokes)
    legs = []
    for k in range(LEGS):
        a = 2 * math.pi * (k + 0.5) / LEGS
        out = (math.sin(a), math.cos(a))
        legs.append(sweep(0.022, [(out[0] * r, y, out[1] * r) for r, y in ((0.14, 0.2), (0.27, 0.16), (0.36, 0.02))], 8 if d["detail"] else 4))
    model.add("legs", "TRIM", legs)
    windings = []
    for k in range(d["windings"]):
        height = 0.28 + 0.84 * k / (d["windings"] - 1)
        windings.append(sweep(0.012, circle(0.108 - 0.028 * (height - 0.2), height, n), 5 if d["detail"] else 4, closed=True))
    if windings:
        model.add("windings", "TRIM", windings)
        model.add("lamp", "GLOW", ring(0.196, 0.18, 0.1, 0.13, n, upward))
    if d["detail"]:
        model.add("rivets", "TRIM", [rivet((0.215 * math.sin(a), 0.06, 0.215 * math.cos(a)), (math.sin(a), 0.5, math.cos(a)), 0.01) for a in (2 * math.pi * k / 9 for k in range(9))])


if __name__ == "__main__":
    author("tesla_coil", len(LODS), build, views=((1.4, 1.5, 2.2), (-2.0, 0.8, -1.2)), target=(0, 0.75, 0.0), lens=28)

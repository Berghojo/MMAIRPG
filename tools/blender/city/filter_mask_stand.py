"""Filtermaskenstand: hooded respirators on pegs, a shelf of screw canisters and a bin of spent filters."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("filter_mask_stand")
W = 1.86

for sx in (-1, 1):
    x = sx * W / 2
    p.box("timber", (x, 0.10, 1.08), (0.10, 0.10, 2.16))
    p.box("timber", (x, 0.05, 0.05), (0.14, 0.82, 0.10))
    for sy in (-1, 1):
        p.beam("timber", (x, 0.10 + sy * 0.32, 0.10), (x, 0.10 + sy * 0.03, 0.52), 0.05, 0.05)
    p.turned("brass", (x, 0.10, 2.16), ((0.075, 0.0), (0.08, 0.03), (0.03, 0.08), (0.05, 0.12), (0.01, 0.16)), segs=12)
for z, h in ((0.42, 0.09), (0.98, 0.09), (1.50, 0.10), (2.04, 0.10)):
    p.box("timber", (0, 0.10, z), (W, 0.07, h))
for k in range(9):
    p.box("timber", (-0.72 + k * 0.18, 0.135, 1.52), (0.165, 0.025, 1.06))
p.solid("fabric_green", [(-1.10, -0.40, 2.17), (1.10, -0.40, 2.17), (1.10, 0.10, 2.40), (-1.10, 0.10, 2.40)],
        [(-1.10, -0.40, 2.195), (1.10, -0.40, 2.195), (1.10, 0.10, 2.425), (-1.10, 0.10, 2.425)])
p.solid("fabric_green", [(-1.10, 0.10, 2.40), (1.10, 0.10, 2.40), (1.10, 0.48, 2.22), (-1.10, 0.48, 2.22)],
        [(-1.10, 0.10, 2.425), (1.10, 0.10, 2.425), (1.10, 0.48, 2.245), (-1.10, 0.48, 2.245)])
for k in range(10):
    x = -0.99 + k * 0.22
    p.solid("fabric_green", [(x - 0.105, -0.40, 2.19), (x + 0.105, -0.40, 2.19), (x + 0.05, -0.405, 2.06), (x - 0.05, -0.405, 2.06)],
            [(x - 0.105, -0.392, 2.19), (x + 0.105, -0.392, 2.19), (x + 0.05, -0.397, 2.06), (x - 0.05, -0.397, 2.06)])
for x in (-1.06, 0.0, 1.06):
    p.tube("brass", [(x, -0.39, 2.17), (x, 0.10, 2.40), (x, 0.47, 2.22)], 0.020, sides=8)
for sx in (-1, 1):
    p.tube("brass", [(sx * 0.93, 0.08, 1.90), (sx * 0.98, -0.36, 2.17)], 0.016, sides=6)


def canister(x, y, z, r, h, yaw=0.0, lean=(0.0, 0.0)):
    p.turned("iron", (x, y, z), ((r * 0.8, 0.0), (r, h * 0.12), (r, h * 0.78), (r * 0.72, h * 0.9), (r * 0.5, h)), segs=12, yaw=yaw, lean=lean)
    p.turned("brass", (x, y, z), ((r * 1.06, h * 0.30), (r * 1.08, h * 0.34), (r * 1.08, h * 0.50), (r * 1.06, h * 0.54)), segs=12, yaw=yaw, lean=lean)


def mask(x, z, hose, tint):
    y = -0.02
    p.ball("fabric_green", (x, y + 0.04, z + 0.03), (0.34, 0.20, 0.38), detail=2)
    p.ball("timber", (x, y - 0.05, z - 0.015), (0.22, 0.13, 0.27), detail=2)
    for side in (-1, 1):
        ex = x + side * 0.062
        p.turned("brass", (ex, y - 0.095, z + 0.045), ((0.048, 0.0), (0.056, 0.012), (0.052, 0.034), (0.042, 0.036)), segs=14, lean=(math.pi / 2, 0.0))
        p.turned("glass_teal", (ex, y - 0.11, z + 0.045), ((0.040, 0.0), (0.036, 0.016), (0.015, 0.026)), segs=14, lean=(math.pi / 2, 0.0))
    p.turned("brass", (x, y - 0.09, z - 0.075), ((0.066, 0.0), (0.050, 0.05), (0.046, 0.08)), segs=14, lean=(math.pi / 2 - 0.35, 0.0))
    if tint:
        for side in (-1, 1):
            canister(x + side * 0.095, y - 0.11, z - 0.14, 0.048, 0.085, lean=(0.5, side * 0.5))
    else:
        canister(x, y - 0.15, z - 0.17, 0.062, 0.11, lean=(0.55, 0.0))
    if hose:
        path = [(x, y - 0.16, z - 0.12), (x + 0.02, y - 0.17, z - 0.30), (x + 0.11, y - 0.12, z - 0.42), (x + 0.16, y - 0.04, z - 0.34)]
        p.tube("iron", path, 0.028, sides=10)
        for a, b in zip(path[:-1], path[1:]):
            for t in (0.3, 0.7):
                at = tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
                p.loop_rope("iron", at, 0.028, 0.008, tilt=(0.6, 0.3, 0), segs=10, sides=4)
    for side in (-1, 1):
        p.tube("timber", [(x + side * 0.14, y + 0.02, z + 0.08), (x + side * 0.07, y + 0.07, z + 0.24), (x, y + 0.085, z + 0.29)], 0.011, sides=5)
    p.tube("brass", [(x, 0.11, z + 0.30), (x, -0.01, z + 0.29), (x, -0.03, z + 0.33)], 0.013, sides=6)


mask(-0.62, 1.63, True, False)
mask(-0.21, 1.66, False, True)
mask(0.21, 1.62, False, False)
mask(0.63, 1.65, True, True)

p.box("timber", (0, -0.06, 0.99), (W - 0.06, 0.36, 0.05))
p.tube("brass", [(-0.90, -0.23, 1.06), (0.90, -0.23, 1.06)], 0.012, sides=8)
for x in (-0.90, -0.30, 0.30, 0.90):
    p.tube("brass", [(x, -0.23, 1.01), (x, -0.23, 1.06)], 0.010, sides=6)
for k, x in enumerate((-0.80, -0.64, -0.48, -0.32, -0.02, 0.14, 0.52, 0.68, 0.82)):
    canister(x, -0.07 + 0.02 * (k % 2), 1.015, 0.065 - 0.006 * (k % 3 == 0), 0.17 + 0.03 * (k % 2))
canister(-0.72, -0.07, 1.20, 0.058, 0.14)
p.tube("iron", [(0.24, -0.09, 1.07), (0.40, -0.05, 1.07)], 0.052, sides=14)
p.turned("brass", (0.24, -0.09, 1.07), ((0.055, 0.0), (0.055, 0.04)), segs=14, lean=(0.0, -math.pi / 2))

for z in (0.60, 1.30):
    p.tube("brass", [(-0.89, 0.04, z), (-0.89, -0.08, z), (-0.89, -0.10, z + 0.05)], 0.012, sides=6)
p.cloth("fabric_green", [[(-0.98, -0.07, 1.32), (-0.86, -0.09, 1.32), (-0.76, -0.07, 1.31)], [(-1.03, -0.11, 1.05), (-0.88, -0.14, 1.02), (-0.73, -0.11, 1.07)],
                         [(-1.06, -0.09, 0.66), (-0.90, -0.13, 0.62), (-0.70, -0.10, 0.70)]])
for x, mat in ((-0.45, "iron"), (0.10, "timber")):
    p.box(mat, (x, -0.06, 0.20), (0.46, 0.40, 0.34))
    for z in (0.08, 0.33):
        p.box("brass" if mat == "timber" else "timber", (x, -0.06, z), (0.48, 0.42, 0.03))
for k, (x, y, turn) in enumerate(((-0.56, -0.08, 0.5), (-0.42, -0.14, 2.0), (-0.34, 0.0, 1.1), (-0.50, 0.04, 2.8))):
    canister(x, y, 0.36, 0.055, 0.14, yaw=turn, lean=(0.9 * math.cos(turn), 0.9 * math.sin(turn)))
for k in range(3):
    p.loop_rope("iron", (0.10, -0.06, 0.39 + 0.045 * k), 0.15 - 0.012 * k, 0.026, segs=18, sides=8)
p.tube("iron", [(0.22, -0.12, 0.48), (0.34, -0.28, 0.40), (0.40, -0.30, 0.12), (0.56, -0.36, 0.03)], 0.026, sides=8)
p.stave_barrel((0.66, -0.12, 0.0), 0.20, 0.52, staves=12, wood=("timber", "timber"), hoop="brass", lid=True)
canister(0.66, -0.12, 0.52, 0.11, 0.22)
p.tube("brass", [(0.74, -0.18, 0.62), (0.82, -0.24, 0.64), (0.82, -0.26, 0.58)], 0.012, sides=6)
p.finish()

"""Parkpergola: timber garden pergola on ashlar plinths with knee braces, notched lattice and climbing vines."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("park_pergola")
for sy in (-2.40, 0.0, 2.40):
    for sx in (-1.80, 1.80):
        p.box("ashlar_dark", (sx, sy, 0.02), (0.56, 0.56, 0.44))
        p.box("ashlar", (sx, sy, 0.38), (0.46, 0.46, 0.32))
        p.box("brass", (sx, sy, 0.56), (0.48, 0.48, 0.05))
        p.box("timber", (sx, sy, 1.92), (0.24, 0.24, 2.72))
        p.box("timber", (sx, sy, 3.16), (0.34, 0.34, 0.12))
        in_x = -1 if sx > 0 else 1
        p.beam("timber", (sx, sy, 2.52), (sx + in_x * 0.68, sy, 3.24), 0.11, 0.11)
        if sy < 2.0:
            p.beam("timber", (sx, sy, 2.58), (sx, sy + 0.62, 3.24), 0.10, 0.10)
        if sy > -2.0:
            p.beam("timber", (sx, sy, 2.58), (sx, sy - 0.62, 3.24), 0.10, 0.10)

for sx in (-1.80, 1.80):
    p.box("timber", (sx, 0.0, 3.28), (0.20, 5.64, 0.22))
    p.box("brass", (sx, 0.0, 3.40), (0.22, 5.66, 0.04))

for sy in (-2.40, -1.20, 0.0, 1.20, 2.40):
    p.box("planks_dark", (0.0, sy, 3.44), (4.48, 0.14, 0.16))

for sx in (-1.40, -0.70, 0.0, 0.70, 1.40):
    p.box("planks", (sx, 0.0, 3.56), (0.09, 5.56, 0.09))

STEMS = (
    ((-1.96, -2.26), (-1.62, -2.44), (-1.98, -2.52), (-1.70, -2.22)), ((1.96, 2.26), (1.62, 2.44), (1.98, 2.52), (1.70, 2.22)),
)
for corner in STEMS:
    wound = [(x, y, 0.10 + 0.86 * k) for k, (x, y) in enumerate(corner)]
    sx = 1.0 if corner[0][0] > 0 else -1.0
    top = [(sx * 1.66, sx * 1.9, 3.62), (sx * 1.35, sx * 0.9, 3.68), (sx * 1.60, sx * -0.4, 3.66), (sx * 0.9, sx * -1.6, 3.67)]
    fk.limb(p, "bark", wound + top, [0.060, 0.055, 0.050, 0.045, 0.040, 0.032, 0.022, 0.008], segs=5)
    for number, (x, y, z) in enumerate(wound[1:]):
        for k in range(7):
            turn = k * fk.GOLDEN_ANGLE + number
            out = (math.cos(turn), math.sin(turn), 0.25)
            fk.sprig(p, "foliage", (x + out[0] * 0.12, y + out[1] * 0.12, z - 0.3 + 0.1 * k), out, 0.26, turn)

CANOPY = (
    ((-1.60, -2.00, 3.68), (0.80, 0.80, 0.26), 24), ((-1.25, -1.05, 3.70), (0.85, 0.75, 0.24), 22), ((-1.62, 0.05, 3.68), (0.70, 0.75, 0.24), 20),
    ((-0.70, -2.10, 3.68), (0.60, 0.55, 0.20), 12), ((1.60, 2.00, 3.68), (0.80, 0.80, 0.26), 24), ((1.25, 1.05, 3.70), (0.85, 0.75, 0.24), 22),
    ((1.62, -0.05, 3.68), (0.70, 0.75, 0.24), 20), ((0.70, 2.10, 3.68), (0.60, 0.55, 0.20), 12), ((0.90, -1.55, 3.68), (0.65, 0.60, 0.20), 12),
    ((-0.90, 1.55, 3.68), (0.65, 0.60, 0.20), 12),
)
for number, (center, radii, count) in enumerate(CANOPY):
    fk.cluster(p, "foliage", center, radii, count, 0.44, phase=number * 1.3, lowest=-0.3)

RACEMES = ((-1.30, -1.70, 0.62), (-0.95, -0.95, 0.48), (-1.45, -0.35, 0.56), (-0.55, -2.05, 0.42), (-1.50, 0.45, 0.46), (1.30, 1.70, 0.62),
           (0.95, 0.95, 0.48), (1.45, 0.35, 0.56), (0.55, 2.05, 0.42), (1.50, -0.45, 0.46), (0.75, -1.45, 0.44), (-0.75, 1.45, 0.44))
for number, (x, y, length) in enumerate(RACEMES):
    rows = int(length / 0.058)
    for k in range(rows):
        wide = 0.20 * (1.0 - 0.75 * k / rows)
        for n in range(4):
            turn = n * math.tau / 4 + k * 0.8 + number
            way = (math.cos(turn), math.sin(turn), -0.55)
            fk.blade(p, "fabric_blue" if k % 3 else "fabric_cream", (x, y, 3.60 - 0.058 * k), way, (math.cos(turn), math.sin(turn), 1.0), wide, 0.55)
p.finish()

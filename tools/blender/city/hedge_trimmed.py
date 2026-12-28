"""Formschnitthecke: molded ashlar planter curb with corner piers, a leaf-cut boxwood hedge and the gardener's shears."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("hedge_trimmed")
p.box("ashlar_dark", (0.0, 0.0, 0.06), (3.30, 1.02, 0.24))
for k in range(5):
    x = -1.12 + k * 0.56
    for sy in (-1, 1):
        p.box("ashlar", (x, sy * 0.41, 0.28), (0.545, 0.10, 0.22))
        p.box("ashlar_dark", (x, sy * 0.465, 0.27), (0.34, 0.014, 0.10))
        p.lump("brass", (x, sy * 0.476, 0.27), (0.045, 0.02, 0.045), detail=2)
p.box("brass", (0.0, -0.46, 0.40), (3.10, 0.04, 0.04))
p.box("brass", (0.0, 0.46, 0.40), (3.10, 0.04, 0.04))
for sx in (-1, 1):
    x = sx * 1.56
    p.box("ashlar_dark", (x, 0.0, 0.26), (0.34, 1.08, 0.52))
    for sy in (-1, 1):
        p.box("ashlar", (x, sy * 0.545, 0.28), (0.20, 0.03, 0.30))
    p.box("ashlar", (x, 0.0, 0.54), (0.40, 1.14, 0.08))
    p.box("ashlar_dark", (x, 0.0, 0.595), (0.28, 0.36, 0.035))
    p.turned("brass", (x, 0.0, 0.61), ((0.08, 0.0), (0.05, 0.025), (0.11, 0.06), (0.105, 0.11), (0.06, 0.145), (0.015, 0.165)), segs=16)
p.box("dirt", (0.0, 0.0, 0.39), (2.78, 0.76, 0.04))

p.box("foliage", (0.0, 0.0, 0.83), (2.56, 0.54, 0.80), bevel=0.14)


def leaf_at(point, out, k):
    turn = k * 2.39996
    spread = (math.cos(turn), math.sin(turn))
    way = [0.28 * out[i] for i in range(3)]
    flat = [i for i in range(3) if abs(out[i]) < 0.5]
    for i, part in zip(flat, spread):
        way[i] += part
    p.leaf("foliage", point, way, 0.10 + 0.01 * (k % 3), 0.084)


count = 0
for i in range(29):
    x = -1.30 + i * 0.093
    swell = 0.018 * math.sin(i * 0.9)
    for j in range(7):
        y = -0.27 + j * 0.09
        leaf_at((x + 0.02 * (j % 2), y, 1.238 + swell * 0.5 - 0.035 * abs(j - 3) / 3), (0, 0, 1), count)
        count += 1
    for j in range(8):
        z = 0.47 + j * 0.10
        for sy in (-1, 1):
            leaf_at((x + 0.025 * (j % 2), sy * (0.267 + swell * 0.5), z), (0, sy, 0), count)
            count += 1
for sx in (-1, 1):
    for j in range(8):
        for k in range(6):
            leaf_at((sx * 1.272, -0.24 + k * 0.096, 0.48 + j * 0.10), (sx, 0, 0), count)
            count += 1

for k, (x, sy, z) in enumerate(((-1.05, -1, 0.92), (-0.78, -1, 0.66), (-0.20, -1, 1.00), (0.10, -1, 0.72), (0.66, -1, 0.94), (1.02, -1, 0.68),
                                (-0.92, 1, 0.80), (0.0, 1, 0.94), (0.88, 1, 0.74))):
    y = sy * 0.332
    for j in range(5):
        a = j * 2 * math.pi / 5 + k
        p.leaf("fabric_red", (x, y, z), (math.cos(a), sy * 0.35, math.sin(a)), 0.09, 0.07, 0.008)
    p.lump("brass", (x, y + sy * 0.012, z), (0.032, 0.028, 0.032))

for k in range(14):
    x = -1.28 + k * 0.19 + 0.05 * (k % 3)
    p.leaf("foliage", (x, -0.43 + 0.03 * (k % 2), 0.425), (math.cos(k * 2.1), math.sin(k * 2.1), 0.0), 0.09, 0.055, 0.005)

for side in (-1, 1):
    p.tube("brass", [(1.40, -0.36 + side * 0.075, 0.60), (1.52, -0.36, 0.605), (1.66, -0.36 - side * 0.05, 0.602)], 0.012, sides=6)
    p.loop_rope("ashlar_dark", (1.385, -0.36 + side * 0.085, 0.60), 0.035, 0.011, segs=12)
p.finish()

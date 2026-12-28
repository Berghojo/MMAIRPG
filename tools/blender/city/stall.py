"""Marktstand: pitched-roof wooden market stall with sagging striped awning, baskets of produce, hanging herbs and a scale."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("stall")
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("timber", (sx * 1.28, sy * 0.78, 1.28), (0.12, 0.12, 2.56))
        p.box("planks_dark", (sx * 1.28, sy * 0.78, 0.05), (0.17, 0.17, 0.10))
        p.beam("timber", (sx * 1.28, sy * 0.78, 2.02), (sx * 0.90, sy * 0.78, 2.42), 0.07, 0.07)
        for z in (0.90, 2.36):
            p.lump("brass", (sx * 1.345, sy * 0.78, z), (0.04, 0.05, 0.05))
    p.beam("timber", (sx * 1.28, -0.78, 2.40), (sx * 1.28, 0.0, 3.04), 0.08, 0.08)
    p.beam("timber", (sx * 1.28, 0.78, 2.40), (sx * 1.28, 0.0, 3.04), 0.08, 0.08)
    p.beam("timber", (sx * 1.28, -0.78, 2.40), (sx * 1.28, 0.78, 2.40), 0.07, 0.07)
for sy in (-0.78, 0.78):
    p.beam("timber", (-1.34, sy, 2.45), (1.34, sy, 2.45), 0.07, 0.09)

for k in range(8):
    p.box("timber", (0.01 * (k % 2), -0.755 + k * 0.215, 0.90), (2.78 - 0.02 * (k % 3), 0.205, 0.09))
p.box("planks_dark", (0.0, 0.0, 0.28), (2.56, 1.48, 0.07))
for k in range(13):
    x = -1.17 + k * 0.195
    p.box("planks_dark", (x, -0.76, 0.54), (0.182, 0.07, 0.66 - 0.02 * (k % 3 == 1)))
for k in range(-2, 3):
    p.box("timber", (k * 0.60, -0.81, 0.54), (0.07, 0.04, 0.72))
for z in (0.25, 0.81):
    p.box("timber", (0.0, -0.815, z), (2.54, 0.035, 0.07))
    for k in range(-2, 3):
        p.lump("brass", (k * 0.60, -0.835, z), (0.035, 0.028, 0.035))
p.box("planks_dark", (0.68, -0.838, 0.56), (0.42, 0.02, 0.26), rot=(0, 0.04, 0))
for k, (w, dz) in enumerate(((0.28, 0.06), (0.20, 0.0), (0.24, -0.06))):
    p.box("fabric_cream", (0.68, -0.852, 0.56 + dz), (w, 0.008, 0.022), rot=(0, 0.04, 0))

BAYS = 8
for sy in (-1, 1):
    for k in range(BAYS):
        x0, x1 = -1.66 + k * 3.32 / BAYS, -1.66 + (k + 1) * 3.32 / BAYS
        xm = (x0 + x1) / 2
        mat = "fabric_cream" if k % 2 else "fabric_red"
        rows = []
        for t, sag in ((0.0, 0.0), (0.25, 0.022), (0.5, 0.034), (0.75, 0.026), (1.0, 0.0)):
            y, z = sy * 1.22 * t, 3.09 - 0.79 * t - sag
            rows.append([(x0, y, z), (xm, y, z - 0.022 * t * (1.3 - t) * 4), (x1, y, z)])
        p.cloth(mat, rows)
        flap = [[(x0, sy * 1.22, 2.30), (xm, sy * 1.225, 2.29), (x1, sy * 1.22, 2.30)],
                [(x0 + 0.01, sy * 1.232, 2.13), (xm, sy * 1.24, 2.10), (x1 - 0.01, sy * 1.232, 2.13)],
                [(x0 + 0.11, sy * 1.235, 2.04), (xm, sy * 1.24, 2.00), (x1 - 0.11, sy * 1.235, 2.04)]]
        p.cloth(mat, flap)
        p.lump("brass", (xm, sy * 1.235, 2.00), (0.04, 0.03, 0.045))
    p.tube("timber", [(-1.66, sy * 1.21, 2.30), (1.66, sy * 1.21, 2.30)], 0.018, sides=8)
p.tube("timber", [(-1.68, 0.0, 3.085), (1.68, 0.0, 3.085)], 0.045, sides=10)
for sx in (-1, 1):
    p.lump("brass", (sx * 1.64, 0.0, 3.085), (0.08, 0.09, 0.09), detail=2)
p.hanging_lantern((0.0, -0.76, 2.19), scale=0.52, cap="brass")


def basket(x, y, z, r, fill, size, count):
    p.turned("straw", (x, y, z), ((r * 0.78, 0.0), (r, 0.12), (r * 1.04, 0.13)), segs=14, squash=0.86)
    for dz, rr in ((0.02, 0.82), (0.065, 0.91), (0.13, 1.05)):
        p.loop_rope("straw", (x, y, z + dz), r * rr, 0.013, squash=0.86, segs=14, sides=4)
    for k in range(count):
        a = k * 2.39996
        d = (r - size * 0.55) * math.sqrt((k + 0.5) / count)
        lift = 0.12 + (size * 0.6 if k < count * 0.35 else 0.0)
        p.ball(fill, (x + math.cos(a) * d, y + math.sin(a) * d * 0.86, z + lift), (size, size, size * 0.92), turn=(0.3 * (k % 3), 0, a), detail=1 + (k < count * 0.35))


basket(-1.00, -0.48, 0.945, 0.24, "foliage", 0.115, 16)
basket(-0.46, -0.50, 0.945, 0.23, "fabric_red", 0.095, 18)
basket(0.09, -0.48, 0.945, 0.23, "straw", 0.10, 15)
basket(0.62, -0.50, 0.945, 0.22, "foliage_blossom", 0.09, 17)
for x, y in ((-0.66, -0.20), (0.34, -0.24)):
    p.box("planks_dark", (x, y, 0.975), (0.20, 0.012, 0.09), rot=(-0.3, 0, 0))
    p.box("fabric_cream", (x, y - 0.010, 0.978), (0.12, 0.006, 0.022), rot=(-0.3, 0, 0))

for k, (x, y, z) in enumerate(((1.04, -0.42, 0.945), (1.06, -0.41, 1.045), (0.99, -0.06, 0.945))):
    p.turned("straw", (x, y, z), ((0.15, 0.0), (0.17, 0.02), (0.17, 0.08), (0.15, 0.10)), segs=18, yaw=k)
    p.loop_rope("fabric_red", (x, y, z + 0.05), 0.171, 0.012, segs=22, sides=4)
for k, (x, yaw) in enumerate(((-1.02, 0.2), (-0.76, -0.1), (-0.89, 0.05))):
    z = 1.00 + (0.10 if k == 2 else 0.0)
    p.ball("straw", (x, 0.10, z), (0.15, 0.36, 0.13), turn=(0, 0, yaw))
    for j in (-1, 0, 1):
        p.box("timber", (x - math.sin(yaw) * j * 0.08, 0.10 + math.cos(yaw) * j * 0.08, z + 0.062 - abs(j) * 0.008), (0.09, 0.015, 0.008), rot=(0, 0, yaw + 0.5))
for k, (x, mat) in enumerate(((-0.45, "fabric_cream"), (-0.25, "foliage"), (-0.05, "fabric_red"))):
    p.tube(mat, [(x, 0.20, 1.02), (x + 0.02, 0.66, 1.02)], 0.075, sides=12)
    for y in (0.24, 0.62):
        p.loop_rope("timber", (x + 0.01, y, 1.02), 0.077, 0.008, tilt=(math.pi / 2, 0, 0), segs=16, sides=4)
for x, y, h in ((0.22, 0.34, 0.26), (0.38, 0.46, 0.20), (0.36, 0.20, 0.16)):
    p.turned("planks_dark", (x, y, 0.945), ((0.055, 0.0), (0.085, h * 0.3), (0.085, h * 0.68), (0.045, h * 0.85), (0.055, h)), segs=14)
    p.turned("straw", (x, y, 0.945 + h), ((0.05, 0.0), (0.035, 0.025)), segs=10)

p.turned("brass", (0.80, 0.32, 0.945), ((0.14, 0.0), (0.05, 0.04), (0.025, 0.34), (0.045, 0.37)), segs=14)
p.tube("brass", [(0.56, 0.32, 1.31), (1.04, 0.32, 1.31)], 0.016, sides=8)
for x, drop in ((0.57, 0.17), (1.03, 0.20)):
    for dx in (-0.07, 0.07):
        p.tube("brass", [(x, 0.32, 1.31), (x + dx, 0.32, 1.31 - drop)], 0.005, sides=4)
    p.turned("brass", (x, 0.32, 1.285 - drop), ((0.03, 0.0), (0.095, 0.03), (0.10, 0.04)), segs=18)
p.turned("brass", (0.57, 0.32, 1.155), ((0.035, 0.0), (0.035, 0.05), (0.012, 0.07)), segs=10)

p.tube("timber", [(-1.28, -0.70, 2.30), (-0.28, -0.70, 2.28)], 0.014, sides=6)
p.tube("timber", [(0.28, -0.70, 2.28), (1.28, -0.70, 2.30)], 0.014, sides=6)
for k, x in enumerate((-1.08, -0.82, -0.56)):
    p.tube("straw", [(x, -0.70, 2.29), (x, -0.70, 2.14)], 0.006, sides=4)
    p.loop_rope("straw", (x, -0.70, 2.13), 0.022, 0.008, segs=10, sides=4)
    for j in range(14):
        a = j * 2.39996
        p.leaf("foliage", (x, -0.70, 2.14), (math.cos(a) * 0.35, math.sin(a) * 0.35, -1.0), 0.20 + 0.05 * (j % 3), 0.055, 0.008)
for k, x in enumerate((0.55, 0.72, 0.89, 1.06)):
    p.tube("straw", [(x, -0.70, 2.29), (x, -0.70, 2.19)], 0.006, sides=4)
    length = 0.24 + 0.05 * (k % 2)
    p.tube("fabric_red", [(x, -0.70, 2.19), (x + 0.025, -0.70, 2.19 - length * 0.5), (x, -0.70, 2.19 - length)], 0.034, sides=10)
    for z in (2.19, 2.19 - length):
        p.lump("straw", (x, -0.70, z), (0.04, 0.04, 0.04))

p.crate((-0.72, 0.12, 0.525), (0.56, 0.54, 0.42), planks="timber", frame="planks_dark")
p.crate((0.68, 0.12, 0.525), (0.56, 0.54, 0.42), planks="planks_dark", frame="timber")
p.sack("fabric_cream", (0.02, 0.14, 0.315), 0.21, 0.48, yaw=0.4)
p.stave_barrel((1.44, 0.38, 0.0), 0.17, 0.46, staves=11, lid=False, hoop="brass")
for k in range(9):
    a = k * 2.39996
    p.ball("foliage" if k % 3 else "straw", (1.44 + math.cos(a) * 0.08, 0.38 + math.sin(a) * 0.08, 0.40 + 0.02 * (k % 3)), (0.11, 0.11, 0.10), detail=1)
p.turned("planks_dark", (-0.55, 0.98, 0.42), ((0.18, 0.0), (0.19, 0.04), (0.17, 0.055)), segs=16)
for a in (0.5, 2.6, 4.7):
    p.tube("timber", [(-0.55 + math.cos(a) * 0.17, 0.98 + math.sin(a) * 0.17, 0.0), (-0.55 + math.cos(a) * 0.10, 0.98 + math.sin(a) * 0.10, 0.43)], 0.026, sides=8)
p.finish()

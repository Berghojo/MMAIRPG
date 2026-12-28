"""Zeitungskiosk: copper-domed wooden newsstand with open serving hatch, rope-tied bundles, paper racks and a lantern."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("newspaper_kiosk")
WALL_X, WALL_Y, COUNTER = 0.86, 0.62, 1.02

p.box("planks_dark", (0, 0, 0.07), (1.92, 1.46, 0.14))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("planks_dark", (sx * WALL_X, sy * WALL_Y, 1.31), (0.14, 0.14, 2.36))
        p.turned("brass", (sx * WALL_X, sy * WALL_Y, 0.14), ((0.11, 0.0), (0.11, 0.07), (0.09, 0.1)), segs=8, smooth=False)
        p.turned("brass", (sx * WALL_X, sy * WALL_Y, 2.36), ((0.09, 0.0), (0.12, 0.06), (0.12, 0.13)), segs=8, smooth=False)

for k in range(8):
    x = -0.70 + k * 0.20
    p.box("planks_dark", (x, -WALL_Y, 0.58), (0.19, 0.06, 0.88))
    p.box("planks_dark", (x, WALL_Y, 1.31), (0.19, 0.06, 2.34))
for sx in (-1, 1):
    for k in range(5):
        p.box("planks_dark", (sx * WALL_X, -0.42 + k * 0.21, 1.31), (0.06, 0.2, 2.34))
for sx in (-0.54, 0.0, 0.54):
    for z, h in ((0.32, 0.26), (0.74, 0.42)):
        p.box("copper", (sx, -WALL_Y - 0.04, z), (0.42, 0.025, h))
        for dx in (-0.18, 0.18):
            p.lump("brass", (sx + dx, -WALL_Y - 0.058, z), (0.035, 0.035, 0.035))

p.box("planks_dark", (0, -WALL_Y - 0.14, COUNTER), (1.86, 0.44, 0.08))
p.beam("brass", (-0.93, -WALL_Y - 0.37, COUNTER), (0.93, -WALL_Y - 0.37, COUNTER), 0.035, 0.05)
for sx in (-0.7, 0.7):
    p.beam("brass", (sx, -WALL_Y - 0.03, 0.74), (sx, -WALL_Y - 0.30, COUNTER - 0.05), 0.035, 0.035)


def bundle(x, y, z, w, d, sheets, yaw):
    for k in range(sheets):
        turn = yaw + (0.06 if k % 3 == 1 else -0.04 if k % 3 == 2 else 0.0)
        p.box("plaster_cream", (x + 0.008 * (k % 2), y, z + 0.012 + k * 0.028), (w, d, 0.024), rot=(0, 0, turn))
    top = z + sheets * 0.028 - 0.001
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.box("planks_dark", (x + sa * d * 0.22, y - ca * d * 0.22, top), (w * 0.8, d * 0.11, 0.006), rot=(0, 0, yaw))
    for row in (0.02, 0.18):
        p.box("planks_dark", (x - sa * d * row, y + ca * d * row, top), (w * 0.72, d * 0.035, 0.005), rot=(0, 0, yaw))
    p.box("brass", (x, y, top + 0.004), (0.022, d + 0.02, 0.012), rot=(0, 0, yaw))


bundle(-0.56, -0.74, COUNTER + 0.04, 0.38, 0.28, 6, 0.08)
bundle(-0.10, -0.76, COUNTER + 0.04, 0.34, 0.26, 3, -0.12)
bundle(0.34, -0.75, COUNTER + 0.04, 0.34, 0.27, 5, 0.04)
bundle(-0.62, -0.94, 0.0, 0.46, 0.34, 9, 0.22)
bundle(-0.58, -0.96, 0.25, 0.44, 0.32, 4, -0.18)
bundle(0.70, -0.92, 0.0, 0.44, 0.32, 6, -0.3)
p.turned("brass", (0.68, -0.76, COUNTER + 0.04), ((0.07, 0.0), (0.085, 0.1), (0.06, 0.13), (0.02, 0.15)), segs=10)

for sx in (-1, 1):
    hinge = sx * (WALL_X + 0.07)
    p.box("planks_dark", (hinge + sx * 0.04, -0.34, 1.58), (0.05, 0.74, 1.12))
    for row, z in enumerate((1.20, 1.55, 1.90)):
        p.beam("brass", (hinge + sx * 0.12, -0.68, z - 0.1), (hinge + sx * 0.12, 0.0, z - 0.1), 0.02, 0.02)
        for k in range(3):
            y = -0.57 + k * 0.23
            tall = 0.27 if (row + k) % 2 else 0.24
            p.box("plaster_cream", (hinge + sx * 0.088, y, z + 0.02), (0.012, 0.18, tall), rot=(0, sx * 0.1, 0))
            p.box("copper" if (row + k) % 3 == 0 else "planks_dark", (hinge + sx * 0.10, y, z + 0.09), (0.008, 0.14, 0.045), rot=(0, sx * 0.1, 0))
            for line in (-0.01, -0.06):
                p.box("planks_dark", (hinge + sx * 0.097, y, z + line), (0.006, 0.13, 0.014), rot=(0, sx * 0.1, 0))

for k in range(5):
    x = -0.62 + k * 0.31
    p.box("plaster_cream", (x, WALL_Y - 0.07, 1.72 + 0.04 * (k % 2)), (0.24, 0.02, 0.34), rot=(0, 0.05 * (k - 2), 0))
p.box("planks_dark", (0, WALL_Y - 0.12, 1.34), (1.6, 0.18, 0.05))
for x, h in ((-0.5, 0.2), (-0.34, 0.26), (0.28, 0.18), (0.52, 0.23)):
    p.turned("copper", (x, WALL_Y - 0.13, 1.37), ((0.06, 0.0), (0.065, h * 0.7), (0.03, h * 0.85), (0.03, h)), segs=8)

p.box("planks_dark", (0, 0, 2.52), (1.96, 1.50, 0.16))
p.beam("brass", (-0.98, -0.76, 2.60), (0.98, -0.76, 2.60), 0.045, 0.045)
p.box("brass", (0, -0.77, 2.50), (1.0, 0.04, 0.2))
p.box("planks_dark", (0, -0.79, 2.50), (0.92, 0.02, 0.13))
for k, w in enumerate((0.07, 0.04, 0.09, 0.05, 0.07, 0.04, 0.08, 0.06)):
    p.box("plaster_cream", (-0.36 + k * 0.103, -0.805, 2.50), (w * 0.8, 0.012, 0.09 if k in (0, 4) else 0.065))

slats = 9
for k in range(slats):
    x0, x1 = -1.02 + k * 2.04 / slats, -1.02 + (k + 1) * 2.04 / slats
    mat = "copper" if k % 2 else "planks_dark"
    p.solid(mat, [(x0 + 0.004, -0.72, 2.40), (x1 - 0.004, -0.72, 2.40), (x1 - 0.004, -1.08, 2.20), (x0 + 0.004, -1.08, 2.20)],
            [(x0 + 0.004, -0.72, 2.43), (x1 - 0.004, -0.72, 2.43), (x1 - 0.004, -1.08, 2.23), (x0 + 0.004, -1.08, 2.23)])
    p.turned(mat, ((x0 + x1) / 2, -1.07, 2.11), ((0.02, 0.0), (0.08, 0.04), (0.105, 0.11)), segs=10, squash=0.22)
for sx in (-0.96, 0.96):
    p.beam("brass", (sx, -0.72, 2.12), (sx, -1.04, 2.21), 0.03, 0.03)

p.turned("copper", (0, 0, 2.60), ((1.12, 0.0), (1.04, 0.08), (0.86, 0.14), (0.66, 0.28), (0.50, 0.46), (0.30, 0.58), (0.14, 0.63)),
         segs=8, squash=0.78, yaw=math.pi / 8, smooth=False)
for k in range(8):
    a = k * math.pi / 4 + math.pi / 8
    turn = math.pi / 8
    spine = []
    for r, z in ((1.12, 0.0), (0.86, 0.14), (0.66, 0.28), (0.50, 0.46), (0.14, 0.63)):
        lx, ly = math.cos(a - turn) * r, math.sin(a - turn) * r * 0.78
        spine.append((lx * math.cos(turn) - ly * math.sin(turn), lx * math.sin(turn) + ly * math.cos(turn), 2.61 + z))
    p.tube("brass", spine, 0.022, sides=5)
p.turned("brass", (0, 0, 3.21), ((0.15, 0.0), (0.16, 0.05), (0.07, 0.09), (0.04, 0.17), (0.09, 0.23), (0.09, 0.27), (0.02, 0.34), (0.012, 0.52)), segs=10)

p.tube("brass", [(0.93, -0.66, 2.28), (1.06, -0.82, 2.34), (1.12, -0.92, 2.30), (1.14, -0.95, 2.20)], 0.018, sides=6)
p.hanging_lantern((1.14, -0.95, 1.98), scale=0.48)
for row, z in enumerate((1.62, 2.02)):
    p.box("planks_dark", (0, 0.50, z), (1.58, 0.20, 0.04))
    for k in range(5):
        x = -0.62 + k * 0.31
        if (k + row) % 3 == 0:
            for j in range(3):
                p.tube("plaster_cream", [(x - 0.11, 0.48, z + 0.06 + 0.06 * (j == 2)), (x + 0.11, 0.46 + 0.02 * j, z + 0.06 + 0.06 * (j == 2))], 0.034, sides=10)
                p.loop_rope("brass", (x, 0.47 + 0.01 * j, z + 0.06 + 0.06 * (j == 2)), 0.036, 0.007, tilt=(0, 1.5708, 0), segs=10, sides=4)
        else:
            for j in range(4 + k % 2):
                p.box("plaster_cream", (x + 0.007 * (j % 2), 0.48, z + 0.036 + j * 0.026), (0.22, 0.16, 0.022))
p.turned("planks_dark", (0.30, -0.10, 0.62), ((0.17, 0.0), (0.19, 0.03), (0.19, 0.07)), segs=14)
for a in (0.3, 2.4, 4.5):
    p.tube("brass", [(0.30 + 0.20 * math.cos(a), -0.10 + 0.20 * math.sin(a), 0.14), (0.30 + 0.11 * math.cos(a), -0.10 + 0.11 * math.sin(a), 0.63)], 0.022, sides=6)
p.turned("copper", (-0.40, -0.18, 0.14), ((0.16, 0.0), (0.18, 0.34), (0.19, 0.36)), segs=12)
for k, (dx, dy) in enumerate(((-0.06, 0.0), (0.04, 0.05), (0.03, -0.07))):
    p.tube("plaster_cream", [(-0.40 + dx, -0.18 + dy, 0.20), (-0.40 + dx * 2.2, -0.18 + dy * 2.2, 0.70 + 0.04 * k)], 0.03, sides=8)
for k in range(-4, 5):
    p.lump("brass", (k * 0.22, -0.765, 2.45 if abs(k) > 2 else 2.62), (0.035, 0.035, 0.035))
p.finish()

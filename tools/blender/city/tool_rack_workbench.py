"""Werkbank: heavy plank bench with iron vice, drawers and a tool board hung with saw, hammers, wrenches and tongs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("tool_rack_workbench")
TOP = 0.95
BOARD_Y = 0.40

for k in range(5):
    p.box("timber", (0.02 * (k % 2), -0.36 + k * 0.175, TOP - 0.05), (2.36 - 0.03 * (k % 3), 0.168, 0.10))
for sx in (-1.06, 1.06):
    for sy in (-0.34, 0.34):
        p.box("timber", (sx, sy, 0.43), (0.14, 0.14, 0.86))
        p.box("iron", (sx, sy, 0.03), (0.18, 0.18, 0.06))
        p.box("iron", (sx, sy, 0.78), (0.165, 0.165, 0.08))
    p.box("timber", (sx, 0, 0.22), (0.09, 0.66, 0.1))
    p.beam("iron", (sx, 0.30, 0.82), (sx * 0.62, 0.34, 0.28), 0.04, 0.04)
p.box("timber", (0, 0.30, 0.22), (2.1, 0.09, 0.1))
for k in range(3):
    p.box("planks_dark", (0.0, -0.16 + k * 0.2, 0.285), (2.14, 0.19, 0.035))

p.box("planks_dark", (0.58, 0.02, 0.68), (0.82, 0.68, 0.36))
for z in (0.595, 0.765):
    p.box("timber", (0.58, -0.335, z), (0.74, 0.03, 0.15))
    p.loop_rope("brass", (0.58, -0.358, z - 0.012), 0.045, 0.011, tilt=(math.pi / 2, 0, 0), squash=0.6, segs=10)
    for dx in (-0.3, 0.3):
        p.lump("iron", (0.58 + dx, -0.352, z), (0.035, 0.035, 0.035))

p.box("iron", (-0.86, -0.40, TOP + 0.05), (0.20, 0.20, 0.10))
for y, h in ((-0.45, 0.15), (-0.62, 0.15)):
    p.box("iron", (-0.86, y, TOP + 0.10), (0.24, 0.07, h))
    p.box("brass", (-0.86, y, TOP + 0.182), (0.24, 0.06, 0.018))
p.cyl("brass", (-0.86, -0.50, TOP + 0.05), 0.028, 0.028, 0.24, segs=8, rot=(math.pi / 2, 0, 0))
p.tube("iron", [(-0.99, -0.745, TOP - 0.05), (-0.86, -0.745, TOP + 0.05), (-0.73, -0.745, TOP + 0.15)], 0.017, sides=6)
for end in ((-0.99, -0.745, TOP - 0.05), (-0.73, -0.745, TOP + 0.15)):
    p.lump("brass", end, (0.055, 0.055, 0.055))

for sx in (-1.14, 1.14):
    p.box("timber", (sx, BOARD_Y + 0.03, 1.53), (0.09, 0.09, 1.20))
    p.turned("brass", (sx, BOARD_Y + 0.03, 2.13), ((0.075, 0.0), (0.075, 0.03), (0.03, 0.09)), segs=8, smooth=False)
for k in range(6):
    p.box("planks_dark", (0, BOARD_Y + 0.05, 1.17 + k * 0.16), (2.2, 0.05, 0.152))
p.box("timber", (0, BOARD_Y - 0.02, 2.11), (2.44, 0.16, 0.07))


def peg(x, z):
    p.cyl("iron", (x, BOARD_Y + 0.02, z), 0.014, 0.014, 0.09, segs=6, rot=(math.pi / 2, 0, 0))


FRONT = BOARD_Y - 0.035
p.solid("iron", [(-1.02, FRONT, 1.74), (-0.42, FRONT, 1.64), (-0.42, FRONT, 1.56), (-1.02, FRONT, 1.56)],
        [(-1.02, FRONT + 0.016, 1.74), (-0.42, FRONT + 0.016, 1.64), (-0.42, FRONT + 0.016, 1.56), (-1.02, FRONT + 0.016, 1.56)])
for k in range(12):
    x = -1.0 + k * 0.049
    p.solid("iron", [(x, FRONT, 1.562), (x + 0.02, FRONT, 1.525), (x + 0.042, FRONT, 1.562)],
            [(x, FRONT + 0.014, 1.562), (x + 0.02, FRONT + 0.014, 1.525), (x + 0.042, FRONT + 0.014, 1.562)])
p.loop_rope("timber", (-1.06, FRONT, 1.66), 0.085, 0.032, tilt=(math.pi / 2, 0, 0), squash=1.15, segs=14, sides=6)
peg(-1.06, 1.75)

for x, z, length, head in ((-0.20, 1.92, 0.46, 0.22), (0.06, 1.92, 0.36, 0.17)):
    p.tube("timber", [(x, FRONT, z), (x, FRONT, z - length * 0.6), (x, FRONT, z - length)], 0.024, sides=8, taper=1.25)
    p.box("iron", (x + 0.01, FRONT, z), (head, 0.075, 0.075))
    p.box("brass", (x + 0.01 + head * 0.55, FRONT, z), (0.035, 0.06, 0.06))
    peg(x - 0.055, z - 0.05)
    peg(x + 0.055, z - 0.05)

for x, length in ((0.30, 0.50), (0.44, 0.42), (0.56, 0.35), (0.66, 0.29)):
    size = length * 0.11
    p.box("brass" if x == 0.44 else "iron", (x, FRONT, 1.92 - length * 0.52), (size * 0.6, 0.02, length * 0.96))
    p.loop_rope("iron", (x, FRONT, 1.93), size * 0.72, size * 0.28, tilt=(math.pi / 2, 0, 0), segs=10, sides=5)
    for side in (-1, 1):
        p.beam("iron", (x + side * size * 0.45, FRONT, 1.92 - length), (x + side * size * 0.85, FRONT, 1.92 - length - size * 1.2), size * 0.5, 0.02)
    peg(x, 1.93)

for side in (-1, 1):
    p.tube("iron", [(0.90 + side * 0.11, FRONT, 1.38), (0.90 + side * 0.05, FRONT, 1.66), (0.90 - side * 0.03, FRONT, 1.80),
                    (0.90 - side * 0.01, FRONT, 1.96)], 0.018, sides=6)
p.lump("brass", (0.90, FRONT - 0.012, 1.75), (0.05, 0.05, 0.05))
peg(0.90, 1.84)
p.loop_rope("brass", (-0.55, FRONT, 1.92), 0.11, 0.018, tilt=(math.pi / 2, 0, 0), segs=16)
for k in range(6):
    a = k * math.pi / 3
    p.beam("brass", (-0.55, FRONT, 1.92), (-0.55 + math.cos(a) * 0.14, FRONT, 1.92 + math.sin(a) * 0.14), 0.022, 0.018)
peg(-0.55, 2.01)
p.coil("iron", (0.05, FRONT - 0.02, 1.26), 0.07, 0.008, 3, segs=14)
peg(0.05, 1.34)
peg(1.02, 1.37)
p.box("fabric_red", (1.02, FRONT, 1.28), (0.14, 0.015, 0.2), rot=(0, 0.12, 0))

p.turned("brass", (0.12, 0.10, TOP), ((0.09, 0.0), (0.10, 0.09), (0.07, 0.14), (0.025, 0.17), (0.025, 0.2)), segs=12)
p.tube("brass", [(0.14, 0.08, TOP + 0.19), (0.24, 0.02, TOP + 0.27), (0.34, -0.04, TOP + 0.29)], 0.013, sides=6, taper=0.6)
p.loop_rope("brass", (0.03, 0.14, TOP + 0.12), 0.05, 0.012, tilt=(math.pi / 2, 0, -0.6), segs=10)
for x, y, r in ((0.62, -0.16, 0.14), (0.86, 0.06, 0.09), (0.70, -0.16, 0.08)):
    z = TOP + (0.05 if r == 0.08 else 0.0)
    p.turned("brass" if r < 0.1 else "iron", (x, y, z), ((r, 0.0), (r, 0.05)), segs=18, smooth=False)
    p.turned("iron", (x, y, z + 0.05), ((r * 0.28, 0.0), (r * 0.22, 0.035)), segs=8)
    for k in range(10):
        a = k * math.pi / 5
        p.box("brass" if r < 0.1 else "iron", (x + math.cos(a) * r * 1.08, y + math.sin(a) * r * 1.08, z + 0.025),
              (r * 0.24, r * 0.2, 0.048), rot=(0, 0, a))
p.box("fabric_red", (-0.30, -0.30, TOP + 0.012), (0.34, 0.26, 0.024), rot=(0, 0, 0.3))
p.box("fabric_red", (-0.33, -0.46, TOP - 0.10), (0.24, 0.02, 0.22), rot=(0.1, 0, 0.3))
p.tube("iron", [(-0.55, 0.08, TOP + 0.02), (-0.10, -0.10, TOP + 0.02)], 0.016, sides=6)
p.tube("timber", [(-0.72, 0.15, TOP + 0.028), (-0.55, 0.08, TOP + 0.02)], 0.028, sides=8)

for x, y, turn in ((-0.62, 0.0, 0.2), (-0.20, 0.08, -0.15)):
    p.box("iron", (x, y, 0.40), (0.34, 0.30, 0.20), rot=(0, 0, turn))
    for k in range(4):
        p.tube("brass" if k % 2 else "iron", [(x - 0.12 + k * 0.08, y - 0.06, 0.48), (x - 0.14 + k * 0.09, y + 0.05, 0.62)], 0.018, sides=6)
for row, z in enumerate((1.17, 1.49, 1.81, 1.97)):
    for x in (-1.03, -0.52, 0.0, 0.52, 1.03):
        p.lump("iron", (x + 0.02 * (row % 2), BOARD_Y + 0.02, z), (0.03, 0.03, 0.03))
for k, (x, length) in enumerate(((-0.34, 0.20), (-0.26, 0.24), (-0.18, 0.18), (-0.10, 0.22))):
    p.turned("timber", (x, FRONT, 1.24), ((0.02, 0.0), (0.032, 0.03), (0.022, 0.11), (0.026, 0.12)), segs=10)
    p.box("brass", (x, FRONT, 1.215), (0.038, 0.038, 0.03))
    p.box("iron", (x, FRONT, 1.205 - length * 0.3), (0.014 + 0.006 * (k % 2), 0.012, length * 0.6))
p.box("planks_dark", (-0.22, FRONT + 0.025, 1.29), (0.36, 0.10, 0.03))
p.turned("iron", (-1.20, -0.30, 0.0), ((0.11, 0.0), (0.15, 0.26), (0.16, 0.28)), segs=14)
p.loop_rope("iron", (-1.20, -0.30, 0.31), 0.15, 0.009, tilt=(1.25, 0, 0.6), squash=0.9, segs=14, sides=4)
for k in range(5):
    p.tube("timber" if k % 2 else "iron", [(-1.20 + 0.04 * (k - 2), -0.30, 0.2), (-1.20 + 0.07 * (k - 2), -0.30 + 0.03 * (k % 3 - 1), 0.50 + 0.03 * k)], 0.016, sides=6)
for k in range(9):
    p.cyl("iron" if k % 3 else "brass", (0.30 + 0.035 * k, -0.33 + 0.02 * (k % 3), TOP), 0.012, 0.012, 0.05 + 0.01 * (k % 2), segs=6)
for k in range(3):
    p.tube("brass", [(-0.48 + 0.10 * k, 0.24, TOP + 0.03), (-0.42 + 0.10 * k, 0.30, TOP + 0.03)], 0.03, sides=10)
p.finish()

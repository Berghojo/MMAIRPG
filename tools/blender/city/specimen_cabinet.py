"""Praeparateschrank: collector's cabinet with glowing jar specimens, labelled drawers and a door left ajar."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("specimen_cabinet")
W, D = 1.56, 0.58
SHELVES = (0.955, 1.425, 1.875)

for sx in (-1, 1):
    for sy in (-1, 1):
        p.turned("brass", (sx * 0.72, sy * 0.24, 0.0), ((0.055, 0.0), (0.075, 0.04), (0.045, 0.09), (0.06, 0.13)), segs=12)
p.box("timber", (0, 0, 0.51), (W, D, 0.76))
p.box("timber", (0, 0, 0.92), (W + 0.10, D + 0.08, 0.07))
p.box("timber", (0, 0, 0.14), (W + 0.06, D + 0.05, 0.06))
for row, z in enumerate((0.31, 0.53, 0.75)):
    for col, x in enumerate((-0.50, 0.0, 0.50)):
        out = 0.14 if (row, col) == (1, 2) else 0.0
        p.box("timber", (x, -D / 2 - 0.012 - out, z), (0.46, 0.03, 0.19))
        p.box("brass", (x, -D / 2 - 0.032 - out, z + 0.035), (0.13, 0.012, 0.055))
        p.box("plaster_cream", (x, -D / 2 - 0.040 - out, z + 0.035), (0.10, 0.008, 0.035))
        p.loop_rope("brass", (x, -D / 2 - 0.045 - out, z - 0.04), 0.035, 0.009, tilt=(math.pi / 2, 0, 0), squash=0.65, segs=10)
        if out:
            p.box("timber", (x, -D / 2 - out / 2, z - 0.085), (0.42, out, 0.015))
            for sx in (-1, 1):
                p.box("timber", (x + sx * 0.20, -D / 2 - out / 2, z - 0.02), (0.015, out, 0.12))
            for k in range(4):
                p.tube("brass", [(x - 0.14 + 0.09 * k, -D / 2 - 0.02, z - 0.055), (x - 0.10 + 0.09 * k, -D / 2 - 0.12, z - 0.055)], 0.014, sides=6)

p.box("timber", (0, D / 2 - 0.04, 1.62), (W - 0.04, 0.05, 1.36))
for sx in (-1, 1):
    p.box("timber", (sx * (W / 2 - 0.035), 0, 1.62), (0.07, D - 0.02, 1.36))
    p.box("timber", (sx * (W / 2 - 0.035), -D / 2 + 0.01, 1.62), (0.10, 0.06, 1.36))
    p.tube("brass", [(sx * (W / 2 - 0.035), -D / 2 - 0.03, 1.0), (sx * (W / 2 - 0.035), -D / 2 - 0.03, 2.26)], 0.018, sides=8)
p.box("timber", (0, -D / 2 + 0.03, 1.62), (0.05, 0.04, 1.36))
for z in SHELVES[1:]:
    p.box("timber", (0, 0, z - 0.019), (W - 0.12, D - 0.10, 0.04))
    p.box("brass", (0, -D / 2 + 0.05, z - 0.019), (W - 0.12, 0.015, 0.045))
p.box("timber", (0, 0, 2.32), (W + 0.06, D + 0.04, 0.08))
p.box("timber", (0, 0, 2.39), (W + 0.16, D + 0.12, 0.07))
p.box("brass", (0, -D / 2 - 0.065, 2.39), (W + 0.16, 0.012, 0.03))
p.solid("timber", [(-0.60, -D / 2 - 0.02, 2.42), (0.60, -D / 2 - 0.02, 2.42), (0.28, -D / 2 - 0.02, 2.60), (0.0, -D / 2 - 0.02, 2.66),
                   (-0.28, -D / 2 - 0.02, 2.60)],
        [(-0.60, -D / 2 + 0.05, 2.42), (0.60, -D / 2 + 0.05, 2.42), (0.28, -D / 2 + 0.05, 2.60), (0.0, -D / 2 + 0.05, 2.66), (-0.28, -D / 2 + 0.05, 2.60)])
p.loop_rope("brass", (0, -D / 2 - 0.035, 2.52), 0.09, 0.018, tilt=(math.pi / 2, 0, 0), segs=20)
for k in range(8):
    a = k * math.pi / 4
    p.beam("brass", (0, -D / 2 - 0.035, 2.52), (math.cos(a) * 0.13, -D / 2 - 0.035, 2.52 + math.sin(a) * 0.13), 0.016, 0.016)


def jar(x, z, r, h, kind, y=-0.08):
    p.turned("glass_teal", (x, y, z), ((r * 0.95, 0.0), (r * 1.04, h * 0.04), (r * 1.04, h * 0.12), (r * 0.9, h * 0.13)), segs=14)
    for k in range(3):
        a = math.pi / 2 + (k - 1) * 1.45
        p.tube("glass_teal", [(x + math.cos(a) * r * 0.97, y + math.sin(a) * r * 0.97, z + h * 0.11), (x + math.cos(a) * r, y + math.sin(a) * r, z + h * 0.72),
                              (x + math.cos(a) * r * 0.55, y + math.sin(a) * r * 0.55, z + h * 0.90)], 0.008, sides=4)
    p.loop_rope("glass_teal", (x, y, z + h * 0.72), r, 0.009, segs=16, sides=4)
    p.turned("brass", (x, y, z + h * 0.89), ((r * 0.60, 0.0), (r * 0.66, h * 0.07), (r * 0.25, h * 0.10), (r * 0.18, h * 0.16)), segs=12)
    p.box("plaster_cream", (x, y - r * 1.05, z + h * 0.08), (r * 0.95, 0.008, h * 0.10))
    if kind == 0:
        for k in range(5):
            a = k * 2.4
            p.tube("fungus_glow", [(x, y, z + 0.02), (x + math.cos(a) * r * 0.3, y + math.sin(a) * r * 0.3, z + h * 0.34),
                                   (x + math.cos(a) * r * 0.62, y + math.sin(a) * r * 0.62, z + h * (0.50 + 0.04 * k))], r * 0.09, sides=5, taper=0.4)
            p.lump("fungus_glow", (x + math.cos(a) * r * 0.62, y + math.sin(a) * r * 0.62, z + h * (0.51 + 0.04 * k)), (r * 0.3, r * 0.3, r * 0.3))
    elif kind == 1:
        p.ball("fungus_glow", (x, y, z + h * 0.46), (r * 1.1, r * 0.9, r * 1.35), turn=(0.3, 0.2, 0))
        p.tube("fungus_glow", [(x, y, z + h * 0.40), (x + r * 0.45, y - r * 0.2, z + h * 0.28), (x + r * 0.1, y - r * 0.4, z + h * 0.14),
                               (x - r * 0.4, y - r * 0.1, z + h * 0.18)], r * 0.14, sides=6, taper=0.3)
        for side in (-1, 1):
            p.lump("brass", (x + side * r * 0.25, y - r * 0.44, z + h * 0.52), (r * 0.2, r * 0.2, r * 0.2))
    else:
        p.turned("plaster_cream", (x, y, z + 0.02), ((r * 0.2, 0.0), (r * 0.16, h * 0.4)), segs=8)
        p.turned("fungus_glow", (x, y, z + h * 0.40), ((r * 0.62, 0.0), (r * 0.54, h * 0.10), (r * 0.30, h * 0.17), (r * 0.04, h * 0.19)), segs=12)
        p.turned("fungus_glow", (x + r * 0.42, y - r * 0.2, z + h * 0.18), ((r * 0.30, 0.0), (r * 0.22, h * 0.07), (r * 0.02, h * 0.10)), segs=10)


for x, z, r, h, kind in ((-0.53, SHELVES[0], 0.13, 0.37, 1), (-0.22, SHELVES[0], 0.09, 0.26, 2), (0.20, SHELVES[0], 0.11, 0.32, 0),
                         (0.54, SHELVES[0], 0.12, 0.35, 2), (-0.56, SHELVES[1], 0.09, 0.30, 0), (-0.27, SHELVES[1], 0.14, 0.38, 2),
                         (0.30, SHELVES[1], 0.14, 0.39, 1), (0.60, SHELVES[1], 0.07, 0.22, 0), (-0.52, SHELVES[2], 0.12, 0.33, 2),
                         (-0.24, SHELVES[2], 0.08, 0.23, 1), (0.18, SHELVES[2], 0.085, 0.36, 0), (0.50, SHELVES[2], 0.13, 0.31, 1)):
    jar(x, z, r, h, kind)
for k in range(5):
    p.box("plaster_cream" if k % 2 else "timber", (-0.045 - 0.052 * (k % 3), 0.06, SHELVES[0] + 0.03 + 0.04 * k), (0.15, 0.22, 0.036), rot=(0, 0, 0.1 * (k - 2)))
p.ball("plaster_cream", (0.08, -0.06, SHELVES[2] + 0.075), (0.14, 0.17, 0.15))
for side in (-1, 1):
    p.lump("timber", (0.08 + side * 0.032, -0.14, SHELVES[2] + 0.08), (0.04, 0.025, 0.045), detail=2)

hinge_x, hinge_y = W / 2 - 0.02, -D / 2 - 0.03
ang = math.radians(128)
ux, uy = math.cos(ang), -math.sin(ang)


def door(u, z):
    return (hinge_x - ux * u * 1.0, hinge_y + uy * u, z)


DOOR = 0.70
for u in (0.035, DOOR - 0.035):
    p.tube("timber", [door(u, 1.0), door(u, 2.26)], 0.032, sides=8)
for z in (1.02, 1.63, 2.24):
    p.tube("timber", [door(0.03, z), door(DOOR - 0.03, z)], 0.030, sides=8)
for u in (0.25, 0.47):
    p.tube("brass", [door(u, 1.04), door(u, 2.22)], 0.009, sides=6)
for z in (1.33, 1.95):
    p.tube("brass", [door(0.05, z), door(DOOR - 0.05, z)], 0.009, sides=6)
p.lump("brass", door(DOOR - 0.05, 1.56), (0.06, 0.06, 0.06), detail=2)

p.tube("brass", [(-0.66, -0.10, 2.43), (-0.66, -0.10, 2.55)], 0.012, sides=6)
p.ball("glass_teal", (-0.66, -0.10, 2.63), (0.19, 0.19, 0.19))
p.ball("fungus_glow", (-0.66, -0.10, 2.63), (0.09, 0.09, 0.09))
p.loop_rope("brass", (-0.66, -0.10, 2.63), 0.10, 0.008, tilt=(0.5, 0.3, 0), segs=20)
for k in range(3):
    p.tube("plaster_cream", [(0.20, -0.02 + 0.08 * k, 2.46), (0.62, 0.02 + 0.07 * k, 2.46)], 0.035, sides=10)
p.finish()

"""Milchkarren: two-wheeled farm handcart carrying strapped tin churns, one churn and a ladle left standing beside it."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("milk_churn_cart")
BED = 0.66


def churn(x, y, z, scale, yaw, open_lid=False):
    s = scale
    p.turned("plaster_grey", (x, y, z), ((0.17 * s, 0.0), (0.19 * s, 0.03 * s), (0.19 * s, 0.44 * s), (0.11 * s, 0.56 * s), (0.11 * s, 0.63 * s),
                                  (0.13 * s, 0.65 * s)), segs=18)
    for h, r in ((0.035, 0.193), (0.24, 0.193), (0.44, 0.193)):
        p.loop_rope("iron", (x, y, z + h * s), r * s, 0.012 * s, segs=14, sides=4)
    for side in (-1, 1):
        ca, sa = math.cos(yaw) * side, math.sin(yaw) * side
        p.tube("iron", [(x + ca * 0.17 * s, y + sa * 0.17 * s, z + 0.47 * s), (x + ca * 0.215 * s, y + sa * 0.215 * s, z + 0.56 * s),
                        (x + ca * 0.12 * s, y + sa * 0.12 * s, z + 0.62 * s)], 0.014 * s, sides=6)
    if open_lid:
        p.turned("plaster_grey", (x, y, z + 0.60 * s), ((0.10 * s, 0.0), (0.10 * s, 0.02 * s)), segs=14, smooth=False)
        return
    p.turned("plaster_grey", (x, y, z + 0.64 * s), ((0.135 * s, 0.0), (0.14 * s, 0.025 * s), (0.08 * s, 0.06 * s), (0.03 * s, 0.065 * s), (0.04 * s, 0.10 * s),
                                            (0.015 * s, 0.11 * s)), segs=14)
    p.tube("iron", [(x, y, z + 0.69 * s), (x + 0.14 * s, y + 0.06 * s, z + 0.60 * s), (x + 0.19 * s, y + 0.08 * s, z + 0.44 * s)], 0.006, sides=4)


for k in range(6):
    p.box("planks", (0.02 * (k % 2), -0.40 + k * 0.16, BED), (1.56 - 0.03 * (k % 3), 0.150, 0.055))
for sy in (-1, 1):
    p.box("timber", (0.0, sy * 0.45, BED - 0.06), (1.62, 0.08, 0.10))
    for x in (-0.72, -0.02, 0.72):
        p.box("timber", (x, sy * 0.47, BED + 0.20), (0.06, 0.05, 0.42))
        p.lump("iron", (x, sy * 0.50, BED + 0.02), (0.04, 0.04, 0.04), detail=2)
    for z in (BED + 0.18, BED + 0.37):
        p.box("planks", (0.0, sy * 0.465, z), (1.54, 0.035, 0.085))
    p.tube("timber", [(0.66, sy * 0.43, BED - 0.06), (1.02, sy * 0.36, BED + 0.02), (1.30, sy * 0.34, BED + 0.10)], 0.030, sides=10)
    p.turned("iron", (1.30, sy * 0.34, BED + 0.10), ((0.04, 0.0), (0.042, 0.13), (0.025, 0.15)), segs=10, lean=(0, math.pi / 2))
p.box("planks", (-0.78, 0.0, BED + 0.20), (0.04, 0.94, 0.40))
p.tube("timber", [(1.30, -0.34, BED + 0.10), (1.30, 0.34, BED + 0.10)], 0.024, sides=8)

for sy in (-1, 1):
    centre = (-0.10, sy * 0.62, 0.47)
    p.loop_rope("iron", centre, 0.445, 0.028, tilt=(math.pi / 2, 0, 0), segs=32, sides=8)
    p.loop_rope("timber", centre, 0.40, 0.033, tilt=(math.pi / 2, 0, 0), segs=28, sides=8)
    for k in range(12):
        a = k * math.pi / 6 + 0.13
        p.tube("timber", [centre, (-0.10 + math.cos(a) * 0.39, sy * 0.62, 0.47 + math.sin(a) * 0.39)], 0.022, sides=8, taper=0.8)
        p.lump("iron", (-0.10 + math.cos(a + 0.26) * 0.445, sy * 0.652, 0.47 + math.sin(a + 0.26) * 0.445), (0.022, 0.022, 0.022))
    p.cyl("timber", (-0.10, sy * 0.62 + 0.08, 0.47), 0.085, 0.085, 0.16, segs=14, rot=(math.pi / 2, 0, 0))
    p.cyl("iron", (-0.10, sy * 0.62 + 0.11 if sy > 0 else sy * 0.62 - 0.05, 0.47), 0.04, 0.035, 0.06, segs=10, rot=(math.pi / 2, 0, 0))
p.tube("iron", [(-0.10, -0.66, 0.47), (-0.10, 0.66, 0.47)], 0.030, sides=8)
for x, y in ((0.60, -0.30), (0.60, 0.30), (-0.70, 0.0)):
    p.box("timber", (x, y, (BED - 0.05) / 2), (0.075, 0.075, BED - 0.05))
    p.box("iron", (x, y, 0.025), (0.11, 0.11, 0.05))

for x, y, s, yaw in ((-0.55, 0.20, 1.0, 0.2), (-0.53, -0.21, 0.92, 1.4), (-0.11, 0.17, 0.96, 0.9), (-0.10, -0.23, 1.02, -0.4),
                     (0.33, 0.18, 0.86, 2.0)):
    churn(x, y, BED + 0.028, s, yaw)
for x in (-0.55, -0.10):
    p.tube("straw", [(x, -0.47, BED + 0.02), (x, -0.43, BED + 0.34), (x, -0.20, BED + 0.46), (x, 0.0, BED + 0.34), (x, 0.20, BED + 0.46),
                     (x, 0.43, BED + 0.34), (x, 0.47, BED + 0.02)], 0.014, sides=6)
for k in range(30):
    x, y = 0.30 + 0.36 * ((k * 7) % 11) / 11, -0.34 + 0.30 * ((k * 5) % 9) / 9
    a = k * 1.3
    p.tube("straw", [(x - math.cos(a) * 0.11, y - math.sin(a) * 0.11, BED + 0.035), (x + math.cos(a) * 0.11, y + math.sin(a) * 0.11, BED + 0.05 + 0.01 * (k % 4))],
           0.006, sides=3)

churn(0.62, -0.80, 0.0, 1.08, 0.7)
churn(0.98, -0.62, 0.0, 0.84, -0.3, open_lid=True)
p.tube("iron", [(0.98, -0.62, 0.30), (1.10, -0.64, 0.62), (1.14, -0.65, 0.68), (1.17, -0.66, 0.64)], 0.012, sides=6)
p.stave_barrel((-0.92, -0.55, 0.0), 0.17, 0.30, staves=11, wood=("planks", "timber"), hoop="iron", lid=False)
p.tube("iron", [(-1.09, -0.55, 0.29), (-0.92, -0.66, 0.46), (-0.75, -0.55, 0.29)], 0.009, sides=5)
p.finish()

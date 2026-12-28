"""Fassgruppe: dockside cluster of three coopered oak barrels with single staves, iron hoops, a brass tap and its drip pail."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("barrels")

p.stave_barrel((-0.36, 0.22, 0.0), 0.368, 0.962, staves=15, yaw=0.1)
p.stave_barrel((0.38, 0.18, 0.0), 0.348, 0.92, staves=14, wood=("planks", "planks_dark"), yaw=0.7)
p.stave_barrel((-0.02, -0.36, 0.0), 0.338, 0.875, staves=14, yaw=0.25)

p.turned("brass", (-0.02, -0.68, 0.30), ((0.035, 0.0), (0.030, 0.03), (0.022, 0.055)), segs=12, lean=(math.pi / 2, 0.0))
p.tube("brass", [(-0.02, -0.70, 0.30), (-0.02, -0.722, 0.29), (-0.02, -0.722, 0.255)], 0.014, sides=8)
p.tube("brass", [(-0.02, -0.705, 0.30), (-0.02, -0.705, 0.345)], 0.008, sides=6)
p.tube("brass", [(-0.052, -0.705, 0.345), (0.012, -0.705, 0.345)], 0.008, sides=6)
p.turned("timber", (-0.02, -0.63, 0.0), ((0.07, 0.0), (0.09, 0.13), (0.093, 0.14)), segs=14)
for z, r in ((0.03, 0.077), (0.11, 0.089)):
    p.loop_rope("iron", (-0.02, -0.63, z), r, 0.006, segs=16, sides=4)
p.loop_rope("iron", (-0.02, -0.63, 0.15), 0.092, 0.006, tilt=(0.9, 0, 0), segs=14, sides=4)

for sx, x, y in ((-1, -0.36, 0.22), (1, 0.38, 0.18)):
    p.solid("timber", [(x - 0.07, y - 0.40, 0.0), (x + 0.07, y - 0.40, 0.0), (x + 0.07, y - 0.29, 0.0), (x - 0.07, y - 0.29, 0.0)],
            [(x - 0.07, y - 0.33, 0.085), (x + 0.07, y - 0.33, 0.085), (x + 0.07, y - 0.29, 0.085), (x - 0.07, y - 0.29, 0.085)])

top = 0.962 - 0.035
p.turned("brass", (-0.45, 0.20, top), ((0.04, 0.0), (0.046, 0.009), (0.02, 0.016)), segs=14)
p.turned("brass", (-0.26, 0.30, top), ((0.035, 0.0), (0.04, 0.066), (0.043, 0.07)), segs=14)
p.loop_rope("brass", (-0.215, 0.30, top + 0.035), 0.022, 0.006, tilt=(math.pi / 2, 0, 0), segs=12, sides=5)
p.tube("timber", [(0.24, 0.05, 0.92), (0.46, 0.22, 0.92)], 0.016, sides=10)
p.tube("planks", [(0.425, 0.265, 0.944), (0.505, 0.165, 0.944)], 0.045, sides=14)
p.coil("iron", (0.40, 0.14, 0.885), 0.075, 0.007, 2, segs=18)

a = math.radians(-64)
for k, (dz, width) in enumerate(((0.60, 0.12), (0.55, 0.09), (0.50, 0.11))):
    bx, by = 0.38 + math.cos(a) * 0.362, 0.18 + math.sin(a) * 0.362
    p.box("planks", (bx, by, dz), (width, 0.012, 0.018), rot=(0, 0.06 * (k - 1), a + math.pi / 2))
p.finish()

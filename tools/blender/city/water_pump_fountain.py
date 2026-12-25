"""Wasserpumpe: stone neighborhood pump basin with molded coping, visible pool, brass spout and iron pump handle."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("water_pump_fountain")
p.cyl("ashlar_dark", (0, 0, -0.30), 1.80, 1.76, 0.36, segs=12, smooth=False)
p.lathe("ashlar", (0, 0, 0.06), [
    (1.74, 0.0), (1.66, 0.44), (1.78, 0.50), (1.78, 0.62),
    (1.48, 0.62), (1.44, 0.24), (0.0, 0.24),
], segs=12, smooth=False)
p.cyl("water", (0, 0, 0.56), 1.46, 1.46, 0.04, segs=12)

for k in range(5):
    x = -0.34 + k * 0.17
    p.box("iron", (x, -0.82, 0.61), (0.04, 0.56, 0.03))
p.box("iron", (0.0, -0.56, 0.61), (0.76, 0.05, 0.04))
p.box("iron", (0.0, -1.08, 0.61), (0.76, 0.05, 0.04))

p.lathe("ashlar_dark", (0, 0, 0.30), [
    (0.54, 0.0), (0.48, 0.26), (0.42, 0.44), (0.36, 1.82), (0.44, 1.96), (0.44, 2.06),
], segs=12)
p.cyl("iron", (0, 0, 0.96), 0.40, 0.40, 0.09, segs=12)
p.cyl("brass", (0, 0, 1.66), 0.39, 0.39, 0.10, segs=12)
p.cyl("brass", (0, 0, 2.28), 0.48, 0.48, 0.14, segs=12)

p.pipe("brass", [(0.0, -0.34, 1.70), (0.0, -0.78, 1.66), (0.0, -0.88, 1.48)], 0.075)
p.cyl("brass", (0.0, -0.40, 1.70), 0.14, 0.12, 0.08, segs=8, rot=(math.pi / 2, 0, 0))
p.cyl("water", (0.0, -0.88, 0.58), 0.035, 0.03, 0.90, segs=6)

p.box("iron", (0.40, 0.0, 1.72), (0.14, 0.16, 0.22))
p.pipe("iron", [(0.42, 0.0, 1.72), (0.86, 0.0, 1.46), (1.02, 0.0, 1.18)], 0.04)
p.dome("brass", (1.04, 0.0, 1.15), 0.07, 0.07, segs=8, rings=3)
p.dome("brass", (1.04, 0.0, 1.15), 0.07, -0.07, segs=8, rings=3)

p.dome("copper", (0, 0, 2.42), 0.46, 0.38, segs=12, rings=4, ribs=6, rib_mat="brass")
p.cyl("brass", (0, 0, 2.78), 0.06, 0.02, 0.20, segs=6)
p.finish(1800)

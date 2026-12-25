"""Fass: coopered oak barrel with recessed top lid, iron hoops and brass bung spigot."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_barrel")
r, h = 0.39, 0.96
prof = [
    (0.0, 0.03),
    (r * 0.78, 0.03),
    (r * 0.80, 0.0),
    (r * 0.85, 0.0),
    (r * 0.96, h * 0.22),
    (r, h * 0.50),
    (r * 0.96, h * 0.78),
    (r * 0.85, h),
    (r * 0.80, h),
    (r * 0.78, h - 0.035),
    (0.0, h - 0.035),
]
p.lathe("planks_dark", (0.0, 0.0, 0.0), prof, segs=16, smooth=False)
p.cyl("timber", (0.0, 0.0, h - 0.042), r * 0.77, r * 0.77, 0.012, segs=16, smooth=False)
for frac, rf in ((0.10, 0.91), (0.32, 0.99), (0.68, 0.99), (0.90, 0.91)):
    p.cyl("iron", (0.0, 0.0, h * frac - 0.022), r * rf, r * rf, 0.044, segs=16, smooth=False)
p.cyl("brass", (0.0, -r * 0.98, h * 0.50), 0.026, 0.022, 0.04, segs=8, rot=(math.pi / 2, 0, 0))
p.cyl("brass", (0.14, 0.06, h - 0.035), 0.030, 0.026, 0.025, segs=8)
p.finish(650, glb_rel="furniture/barrel.glb")

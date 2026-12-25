"""Zypresse: tall columnar Mediterranean cypress with fluted bark trunk and layered tapered pine foliage whorls."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cypress")
p.cyl("bark", (0.0, 0.0, -0.08), 0.28, 0.18, 1.55, segs=8)
tiers = (
    (1.05, 0.96, 1.95),
    (2.35, 0.92, 2.05),
    (3.65, 0.84, 2.05),
    (4.95, 0.72, 1.95),
    (6.20, 0.56, 1.80),
    (7.35, 0.38, 1.65),
)
for idx, (z, r, h) in enumerate(tiers):
    ang = idx * 0.55
    p.cyl("foliage_pine", (0.0, 0.0, z), r, r * 0.24, h, segs=8, rot=(0, 0, ang), smooth=False)
    for k in range(3):
        a = ang + k * 2.0 * math.pi / 3.0
        p.dome("foliage_pine", (math.cos(a) * r * 0.34, math.sin(a) * r * 0.34, z + h * 0.18),
               r * 0.62, h * 0.42, segs=5, rings=2)

p.finish(850)

"""Kuestenkiefer: wind-sculpted harbor stone pine leaning gracefully with exposed roots and layered flat pine pads."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_coastal")
for k in range(4):
    a = k * math.pi / 2.0 + 0.2
    p.beam("bark", (math.cos(a) * 0.56, math.sin(a) * 0.56, -0.08), (math.cos(a) * 0.14, math.sin(a) * 0.14, 0.65), 0.18, 0.18)

p.beam("bark", (0.0, 0.0, -0.05), (0.48, -0.15, 2.35), 0.34, 0.34)
p.beam("bark", (0.48, -0.15, 2.30), (1.08, -0.35, 4.35), 0.24, 0.24)
p.beam("bark", (0.68, -0.22, 3.15), (-0.42, 0.34, 4.25), 0.17, 0.17)
p.beam("bark", (0.88, -0.28, 3.80), (0.62, 0.52, 4.95), 0.15, 0.15)

pads = (
    (1.12, -0.36, 4.45, 2.15, 1.18),
    (-0.42, 0.32, 4.25, 1.56, 0.94),
    (0.62, 0.50, 5.05, 1.42, 0.88),
    (1.85, -0.52, 4.20, 1.18, 0.72),
)
for cx, cy, cz, r, h in pads:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage_pine", segs=7)
    p.dome("foliage_pine", (cx, cy, cz + 0.04), r * 0.95, -h * 0.36, segs=7, rings=2)

p.finish(950)

"""Herbstbirke: silver-barked birch tree with graceful forked boughs and layered golden-amber autumn crown."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_autumn")
for k in range(4):
    a = k * math.pi / 2.0 + 0.4
    p.beam("bark_birch", (math.cos(a) * 0.44, math.sin(a) * 0.44, -0.10), (math.cos(a) * 0.14, math.sin(a) * 0.14, 0.78), 0.16, 0.16)
p.cyl("bark_birch", (0.0, 0.0, -0.08), 0.28, 0.18, 1.95, segs=8)
p.beam("bark_birch", (0.0, 0.0, 1.82), (0.06, -0.05, 3.55), 0.26, 0.26)

for bx, by, bz in ((1.18, -0.48, 4.05), (-1.12, 0.48, 4.20), (0.30, 0.76, 5.15), (-0.48, -0.84, 4.85)):
    p.beam("bark_birch", (0.04, -0.03, 2.55), (bx * 0.72, by * 0.72, bz - 0.30), 0.12, 0.12)

crowns = (
    (0.02, 0.0, 4.45, 2.05, 1.68),
    (1.18, -0.48, 3.78, 1.45, 1.22),
    (-1.12, 0.48, 3.95, 1.44, 1.20),
    (0.28, 0.30, 5.55, 1.32, 1.24),
    (-0.48, -0.82, 4.85, 1.24, 1.10),
)
for cx, cy, cz, r, h in crowns:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage_autumn", segs=7)
    p.dome("foliage_autumn", (cx, cy, cz + 0.04), r * 0.94, -h * 0.40, segs=7, rings=2)

p.finish(950)

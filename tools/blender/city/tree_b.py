"""Alleenbaum B: tall slender boulevard elm with root collar, high forked limbs and tiered sculpted lush canopy."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_b")
for k in range(4):
    a = k * math.pi / 2.0 + 0.6
    p.beam("bark", (math.cos(a) * 0.48, math.sin(a) * 0.48, -0.10), (math.cos(a) * 0.16, math.sin(a) * 0.16, 0.85), 0.18, 0.18)
p.cyl("bark", (0.0, 0.0, -0.08), 0.32, 0.20, 2.20, segs=8)
p.beam("bark", (0.0, 0.0, 2.08), (-0.06, 0.05, 4.25), 0.30, 0.30)

for bx, by, bz in ((0.85, -0.68, 4.35), (-0.92, -0.22, 4.55), (0.45, 0.88, 5.45)):
    p.beam("bark", (-0.04, 0.03, 3.25), (bx * 0.72, by * 0.72, bz - 0.30), 0.13, 0.13)

crowns = (
    (0.0, 0.0, 5.05, 1.72, 1.55),
    (0.84, -0.68, 4.15, 1.32, 1.15),
    (-0.92, -0.20, 4.35, 1.28, 1.12),
    (0.12, 0.14, 6.20, 1.24, 1.30),
    (0.46, 0.86, 5.45, 1.18, 1.05),
)
for cx, cy, cz, r, h in crowns:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage", segs=7)
    p.dome("foliage", (cx, cy, cz + 0.04), r * 0.94, -h * 0.40, segs=7, rings=2)

p.finish(950)

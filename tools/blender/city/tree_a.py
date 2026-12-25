"""Parkbaum A: broadleaf park oak with flared root buttresses, forked boughs and layered sculpted lush canopy."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_a")
for k in range(4):
    a = k * math.pi / 2.0 + 0.3
    p.beam("bark", (math.cos(a) * 0.54, math.sin(a) * 0.54, -0.10), (math.cos(a) * 0.18, math.sin(a) * 0.18, 0.85), 0.20, 0.20)
p.cyl("bark", (0.0, 0.0, -0.08), 0.36, 0.22, 1.85, segs=8)
p.beam("bark", (0.0, 0.0, 1.72), (0.08, -0.06, 3.45), 0.34, 0.34)

boughs = ((1.15, -0.52, 3.95), (-1.05, 0.62, 4.10), (0.24, 0.86, 4.85), (-0.42, -0.88, 4.65))
for bx, by, bz in boughs:
    p.beam("bark", (0.05, -0.04, 2.75), (bx * 0.72, by * 0.72, bz - 0.35), 0.15, 0.15)

crowns = (
    (0.05, -0.05, 4.35, 1.95, 1.65),
    (1.18, -0.52, 3.65, 1.48, 1.25),
    (-1.08, 0.58, 3.85, 1.45, 1.22),
    (0.22, 0.78, 5.25, 1.38, 1.35),
    (-0.46, -0.82, 4.85, 1.32, 1.18),
)
for cx, cy, cz, r, h in crowns:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage", segs=7)
    p.dome("foliage", (cx, cy, cz + 0.04), r * 0.96, -h * 0.42, segs=7, rings=2)

p.finish(950)

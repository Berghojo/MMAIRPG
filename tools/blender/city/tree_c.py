"""Hoflinde C: broad spreading courtyard linden with low boughs, root flare and wide layered canopy."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_c")
for k in range(5):
    a = 2.0 * math.pi * k / 5.0
    p.beam("bark", (math.cos(a) * 0.58, math.sin(a) * 0.58, -0.10), (math.cos(a) * 0.20, math.sin(a) * 0.20, 0.85), 0.20, 0.20)
p.cyl("bark", (0.0, 0.0, -0.08), 0.38, 0.24, 3.05, segs=8)

for bx, by, bz in ((1.35, 0.32, 3.60), (-1.25, -0.42, 3.70), (0.05, -0.82, 4.55), (-0.15, 0.92, 4.45)):
    p.beam("bark", (0.0, 0.0, 2.25), (bx * 0.72, by * 0.72, bz - 0.35), 0.16, 0.16)

crowns = (
    (0.0, 0.0, 3.85, 2.25, 1.75),
    (1.32, 0.32, 3.35, 1.52, 1.25),
    (-1.24, -0.40, 3.45, 1.56, 1.28),
    (0.05, -0.80, 4.65, 1.38, 1.25),
    (-0.18, 0.88, 4.45, 1.32, 1.15),
)
for cx, cy, cz, r, h in crowns:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage", segs=7)
    p.dome("foliage", (cx, cy, cz + 0.04), r * 0.95, -h * 0.42, segs=7, rings=2)

p.finish(950)

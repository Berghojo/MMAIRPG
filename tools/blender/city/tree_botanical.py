"""Botanikbaum: ornamental Wissenschaftsbezirk specimen tree in an ashlar-and-brass tree curb with glowing seed pods."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_botanical")
p.cyl("ashlar_dark", (0.0, 0.0, -0.06), 0.80, 0.76, 0.18, segs=10, smooth=False)
p.cyl("ashlar", (0.0, 0.0, 0.12), 0.74, 0.72, 0.26, segs=10, smooth=False)
p.cyl("brass", (0.0, 0.0, 0.36), 0.78, 0.78, 0.08, segs=10)
p.cyl("dirt", (0.0, 0.0, 0.34), 0.66, 0.66, 0.05, segs=10)

p.cyl("bark_birch", (0.0, 0.0, 0.34), 0.26, 0.16, 3.65, segs=8)
for bx, by, bz in ((1.02, -0.48, 4.15), (-0.98, 0.42, 4.30), (0.20, 0.32, 5.45)):
    p.beam("bark_birch", (0.0, 0.0, 2.75), (bx * 0.72, by * 0.72, bz - 0.30), 0.12, 0.12)

crowns = (
    (0.0, 0.0, 4.65, 1.92, 1.62),
    (1.02, -0.48, 3.95, 1.38, 1.18),
    (-0.98, 0.42, 4.15, 1.38, 1.18),
    (0.18, 0.22, 5.75, 1.28, 1.22),
)
for cx, cy, cz, r, h in crowns:
    p.foliage_tuft((cx, cy, cz), r, h, mat="foliage", segs=6)
    p.dome("foliage", (cx, cy, cz + 0.04), r * 0.94, -h * 0.38, segs=6, rings=2)

for px, py, pz in ((1.36, -0.58, 4.45), (-1.28, 0.48, 4.65), (0.38, -0.88, 5.65), (-0.58, 0.86, 5.45), (0.10, 0.0, 6.75)):
    p.cyl("fungus_glow", (px, py, pz - 0.12), 0.16, 0.22, 0.18, segs=6, smooth=False)
    p.cone("sapphire_glow", (px, py, pz + 0.06), 0.22, 0.26, segs=6, smooth=False)

p.finish(1050)

"""Russbaum: weathered foundry street tree rooted in a bolted cast-iron street grate with gnarled soot-dark branches."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tree_soot")
p.box("iron", (0.0, 0.0, 0.04), (1.72, 1.72, 0.08))
p.box("dirt", (0.0, 0.0, 0.06), (1.36, 1.36, 0.06))
for k in (-0.45, 0.45):
    p.box("iron_rust", (k, 0.0, 0.09), (0.08, 1.66, 0.03))
    p.box("iron_rust", (0.0, k, 0.09), (1.66, 0.08, 0.03))

p.cyl("bark_soot", (0.0, 0.0, 0.04), 0.29, 0.20, 1.70, segs=8)
p.beam("bark_soot", (0.0, 0.0, 1.65), (0.10, -0.06, 3.15), 0.26, 0.26)

boughs = (
    (0.95, -0.38, 3.85, 1.26, 0.96),
    (-0.92, 0.34, 3.65, 1.18, 0.90),
    (0.12, 0.54, 4.55, 1.12, 0.94),
    (-0.22, -0.68, 4.30, 1.04, 0.85),
)
for bx, by, bz, r, h in boughs:
    p.beam("bark_soot", (0.06, -0.04, 2.35), (bx * 0.78, by * 0.78, bz - 0.22), 0.13, 0.13)
    p.foliage_tuft((bx, by, bz), r, h, mat="foliage_soot", segs=6)
    p.dome("foliage_soot", (bx, by, bz + 0.04), r * 0.92, -h * 0.38, segs=6, rings=2)

p.finish(950)

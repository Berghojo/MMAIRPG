"""Sporenzuchtbehaelter: giant glass-and-brass Atoxic spore cultivation vat housing glowing subterranean fungi."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("spore_cultivation_vat")
p.cyl("iron", (0, 0, -2.00), 5.60, 5.40, 3.70, segs=16, smooth=False)
p.cyl("brass", (0, 0, 1.60), 5.55, 5.55, 0.42, segs=16)
p.cyl("glass_teal", (0, 0, 1.95), 4.80, 4.80, 15.80, segs=16)

for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.cyl("brass", (ca * 5.05, sa * 5.05, 1.75), 0.26, 0.26, 16.20, segs=8)
    if k % 2 == 0:
        p.pipe("copper", [
            (ca * 5.55, sa * 5.55, 1.75),
            (ca * 5.55, sa * 5.55, 10.50),
            (ca * 4.95, sa * 4.95, 10.50),
        ], 0.22)

for z in (6.8, 12.2, 17.5):
    p.cyl("brass", (0, 0, z), 5.28, 5.28, 0.45, segs=16)

p.cyl("bark_soot", (0, 0, 2.00), 1.65, 1.05, 12.20, segs=10)
p.dome("fungus_cap", (0, 0, 13.80), 3.70, 2.50, segs=12, rings=4)
p.dome("fungus_glow", (0, 0, 13.85), 3.45, -1.05, segs=12, rings=3)
for sx, sy, sh, sr in ((2.0, 1.4, 8.6, 1.65), (-2.1, -1.2, 7.4, 1.45), (-0.8, 2.2, 6.4, 1.25)):
    p.beam("bark_soot", (sx * 0.35, sy * 0.35, 2.0), (sx, sy, sh), sr * 0.32, sr * 0.32)
    p.dome("fungus_cap", (sx, sy, sh), sr, sr * 0.65, segs=10, rings=3)
    p.dome("fungus_glow", (sx, sy, sh + 0.04), sr * 0.88, -sr * 0.28, segs=10, rings=2)

p.dome("copper", (0, 0, 17.90), 5.10, 5.15, segs=16, rings=5, ribs=8, rib_mat="brass")
p.cyl("brass", (0, 0, 22.90), 0.35, 0.06, 2.15, segs=8)
p.finish(2800)

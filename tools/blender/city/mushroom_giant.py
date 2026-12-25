"""Riesenpilz: giant subterranean bioluminescent mushroom with curved root-flared stalk, shelf rings and companions."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("mushroom_giant")
p.cyl("rock_dark", (0.0, 0.0, -0.10), 1.35, 1.05, 0.28, segs=8, smooth=False)
for k in range(4):
    a = k * math.pi / 2.0 + 0.35
    p.beam("bark_soot", (math.cos(a) * 1.15, math.sin(a) * 1.15, 0.0), (math.cos(a) * 0.32, math.sin(a) * 0.32, 0.95), 0.28, 0.28)

p.beam("bark_soot", (0.0, 0.0, 0.05), (0.28, -0.12, 2.15), 0.56, 0.56)
p.beam("bark_soot", (0.28, -0.12, 2.10), (0.12, -0.04, 4.10), 0.40, 0.40)
p.cyl("bark_soot", (0.22, -0.08, 2.85), 0.44, 0.34, 0.22, segs=8)
p.dome("fungus_cap", (0.12, -0.04, 4.02), 2.18, 1.38, segs=12, rings=4)
p.dome("fungus_glow", (0.12, -0.04, 4.06), 2.04, -0.58, segs=12, rings=3)
p.dome("fungus_glow", (0.12, -0.04, 4.92), 0.72, 0.46, segs=8, rings=2)

for sx, sy, sh, cr in ((-1.15, -0.62, 2.15, 0.96), (1.08, 0.56, 1.72, 0.82), (-0.42, 0.98, 1.25, 0.56)):
    p.beam("bark_soot", (sx * 0.32, sy * 0.32, 0.0), (sx, sy, sh), cr * 0.26, cr * 0.26)
    p.dome("fungus_cap", (sx, sy, sh), cr, cr * 0.68, segs=8, rings=3)
    p.dome("fungus_glow", (sx, sy, sh + 0.02), cr * 0.90, -cr * 0.30, segs=8, rings=2)
    p.dome("fungus_glow", (sx, sy, sh + cr * 0.48), cr * 0.34, cr * 0.22, segs=6, rings=2)

p.finish(950)

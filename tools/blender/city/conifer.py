"""Nadelbaum: tall alpine spruce conifer with flared bark roots and seven layered scalloped pine bough whorls."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("conifer")
for k in range(4):
    a = k * math.pi / 2.0 + 0.4
    p.beam("bark", (math.cos(a) * 0.52, math.sin(a) * 0.52, -0.10), (math.cos(a) * 0.16, math.sin(a) * 0.16, 0.78), 0.18, 0.18)
p.cyl("bark", (0.0, 0.0, -0.08), 0.34, 0.16, 2.55, segs=8)

tiers = (
    (1.45, 2.32, 2.55),
    (2.90, 1.98, 2.45),
    (4.30, 1.64, 2.35),
    (5.65, 1.30, 2.20),
    (6.95, 0.96, 1.95),
    (8.15, 0.62, 1.65),
    (9.10, 0.34, 1.15),
)
for idx, (z, r, h) in enumerate(tiers):
    ang = idx * 0.52
    p.cyl("foliage_pine", (0.0, 0.0, z), r, r * 0.18, h, segs=8, rot=(0, 0, ang), smooth=False)
    if r >= 0.90:
        for k in range(4):
            a = ang + k * math.pi / 2.0
            p.dome("foliage_pine", (math.cos(a) * r * 0.46, math.sin(a) * r * 0.46, z + h * 0.12),
                   r * 0.54, h * 0.38, segs=5, rings=2)

p.finish(950)

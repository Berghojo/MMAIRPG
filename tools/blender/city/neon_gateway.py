"""Leuchttor (Die Tiefe): market gate of pipes and planks hung with red lanterns and glyph signs, spanning a street."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("neon_gateway")
HALF = 7.6
for sx in (-1, 1):
    p.box("ashlar_dark", (sx * HALF, 0, 0.3), (2.0, 2.0, 1.4), bevel=0.08)
    p.cyl("iron_rust", (sx * HALF, 0, 0.9), 0.55, 0.45, 9.4, segs=12)
    p.cyl("iron", (sx * (HALF - 0.9), 0, 0.9), 0.22, 0.22, 8.4, segs=8)
    for h in (2.4, 5.6, 8.6):
        p.cyl("brass", (sx * HALF, 0, h), 0.72, 0.72, 0.3, segs=12)
    p.box("iron", (sx * (HALF + 0.1), -0.7, 5.2), (1.3, 0.25, 5.0))
    for k in range(4):
        h = 7.0 - k * 1.2
        p.box("neon_red", (sx * (HALF + 0.1), -0.86, h), (0.85, 0.08, 0.13))
        p.box("neon_red", (sx * (HALF + 0.1) + (0.25 if k % 2 else -0.25), -0.86, h - 0.35), (0.13, 0.08, 0.7))
        p.box("neon_red", (sx * (HALF + 0.1), -0.86, h - 0.62), (0.6, 0.08, 0.12))
p.box("timber", (0, 0, 9.2), (17.6, 0.8, 0.6), bevel=0.05)
p.box("planks_dark", (0, 0, 8.0), (14.2, 0.5, 0.45))
for x in (-4.4, 0.0, 4.4):
    p.box("timber", (x, 0, 8.6), (0.4, 0.6, 1.0))
for sy in (-1, 1):
    p.quad_block("iron_rust", [(-9.8, sy * 1.7, 9.9), (9.8, sy * 1.7, 9.9), (8.8, 0, 11.0), (-8.8, 0, 11.0)], 0.18)
for sx in (-1, 1):
    p.beam("brass", (sx * 8.8, 0, 11.1), (sx * 10.4, 0, 12.2), 0.3, 0.3)
p.cogwheel("brass", (0, -0.55, 9.4), 1.15, teeth=12, thick=0.3)
for k in range(9):
    x = (k - 4) * 1.55
    drop = 0.5 + 0.35 * math.cos(k * math.pi / 4) ** 2
    p.beam("iron", (x, 0, 7.8), (x + 0.01, 0, 7.8 - drop), 0.04, 0.04)
    p.lathe("neon_red", (x, 0, 7.0 - drop), [(0.1, 0.0), (0.34, 0.2), (0.34, 0.55), (0.1, 0.8)], segs=8)
p.finish(2200)

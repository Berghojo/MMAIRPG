"""Eindaemmungsspule (Atoxic, Reaktorium): stacked ring coil around a teal core with cable feet and winged-cog plate."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("containment_coil")
p.cyl("rock_dark", (0, 0, -0.4), 2.7, 2.5, 0.8, segs=8, smooth=False)
p.cyl("iron", (0, 0, 0.4), 2.0, 1.8, 0.5, segs=16)
p.cyl("neon_teal", (0, 0, 0.9), 0.55, 0.55, 4.6, segs=12)
for k in range(6):
    p.torus_ring("copper" if k % 2 else "brass", (0, 0, 1.3 + k * 0.75), 1.5 - 0.1 * abs(k - 2.5), 0.2, segs=16, tube_segs=5)
for k in range(4):
    a = math.pi / 4 + k * math.pi / 2
    x, y = math.sin(a), math.cos(a)
    p.beam("iron", (x * 1.9, y * 1.9, 0.4), (x * 1.5, y * 1.5, 5.6), 0.22, 0.22)
    p.pipe("iron_rust", [(x * 1.7, y * 1.7, 1.0), (x * 2.5, y * 2.5, 1.0), (x * 2.9, y * 2.9, -0.2)], 0.14)
p.cyl("iron", (0, 0, 5.5), 1.9, 1.5, 0.5, segs=16)
p.dome("copper", (0, 0, 6.0), 1.3, 0.9, segs=16, rings=5)
p.dome("neon_teal", (0, 0, 7.2), 0.45, 0.45, segs=12, rings=4)
p.dome("neon_teal", (0, 0, 7.2), 0.45, -0.45, segs=12, rings=4)
p.cogwheel("brass", (0, -1.85, 3.2), 0.6, teeth=10, thick=0.2)
for sx in (-1, 1):
    for k in range(3):
        p.beam("brass", (sx * 0.5, -1.85, 3.3 - k * 0.2), (sx * (1.5 - k * 0.25), -1.7, 3.8 - k * 0.4), 0.06, 0.18)
p.finish(2900)

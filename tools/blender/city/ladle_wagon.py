"""Pfannenwagen (Industriebezirk): slag ladle of molten iron on a short piece of rail."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("ladle_wagon")
for sx in (-1, 1):
    p.box("iron", (sx * 0.75, 0, 0.12), (0.12, 7.0, 0.2))
for k in range(8):
    p.box("timber", (0, (k - 3.5) * 0.9, 0.0), (2.3, 0.3, 0.14))
for y in (-1.3, 1.3):
    for sx in (-1, 1):
        p.cyl("iron", (sx * 0.75 + 0.08, y, 0.56), 0.36, 0.36, 0.16, segs=14, rot=(0, -math.pi / 2, 0))
    p.beam("iron", (-0.8, y, 0.56), (0.8, y, 0.56), 0.12, 0.12)
p.box("iron_rust", (0, 0, 0.95), (1.5, 4.0, 0.3), bevel=0.04)
for sy in (-1, 1):
    p.beam("iron", (0, sy * 1.7, 1.0), (0, sy * 1.55, 2.5), 0.5, 0.25)
    p.cyl("brass", (0, sy * 1.45, 2.4), 0.24, 0.24, 0.5, segs=10, rot=(math.pi / 2, 0, 0))
    p.box("iron", (0, sy * 2.3, 0.95), (0.4, 0.7, 0.35))
p.lathe("iron", (0, 0, 1.2), [(0.5, 0.0), (0.95, 0.3), (1.2, 1.2), (1.35, 1.9), (1.45, 1.95), (1.2, 1.9), (1.15, 1.6)], segs=18)
p.cyl("lava", (0, 0, 2.8), 1.16, 1.16, 0.06, segs=18)
p.torus_ring("brass", (0, 0, 2.3), 1.3, 0.07, segs=18, tube_segs=5)
p.finish(1800)

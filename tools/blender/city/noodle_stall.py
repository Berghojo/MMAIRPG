"""Garkueche (Die Tiefe): steaming street kitchen with stools, lanterns and a neon board."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("noodle_stall")
p.box("planks_dark", (0, 0, 0.55), (3.6, 1.3, 1.1), bevel=0.03)
p.box("planks", (0, -0.25, 1.14), (4.0, 1.9, 0.1), bevel=0.02)
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("timber", (sx * 1.85, sy * 0.95 + 0.25, 1.4), (0.13, 0.13, 2.9))
p.quad_block("fabric_red", [(-2.3, -1.7, 2.5), (2.3, -1.7, 2.5), (2.3, 1.5, 3.1), (-2.3, 1.5, 3.1)], 0.06)
for k in range(9):
    p.quad_sheet("fabric_cream" if k % 2 else "fabric_red", (-2.3 + k * 0.511, -1.71, 2.55), (-2.3 + (k + 1) * 0.511, -1.71, 2.55),
                 (-2.3 + (k + 0.8) * 0.511, -1.73, 2.2), (-2.3 + (k + 0.2) * 0.511, -1.73, 2.2))
for x, r in ((-1.0, 0.36), (0.1, 0.3)):
    p.lathe("iron", (x, 0.25, 1.18), [(r * 0.7, 0.0), (r, 0.15), (r, 0.5), (r * 0.9, 0.5), (r * 0.88, 0.4)], segs=12)
    p.cyl("molten", (x, 0.25, 1.14), r * 0.6, r * 0.6, 0.06, segs=12)
p.cyl("copper", (1.1, 0.35, 1.18), 0.3, 0.26, 0.8, segs=12)
p.pipe("copper", [(1.1, 0.35, 1.95), (1.1, 0.35, 3.4), (1.5, 0.35, 3.9)], 0.09)
for x in (-1.4, -0.45, 0.5, 1.4):
    p.cyl("timber", (x, -1.55, -0.05), 0.05, 0.05, 0.62, segs=6)
    p.cyl("fabric_blue", (x, -1.55, 0.55), 0.2, 0.2, 0.1, segs=10)
    p.lathe("plaster_cream", (x + 0.05, -0.8, 1.19), [(0.06, 0.0), (0.14, 0.09), (0.12, 0.08)], segs=8)
for x in (-1.9, -0.65, 0.65, 1.9):
    p.lathe("neon_red", (x, -1.72, 1.78), [(0.05, 0.0), (0.16, 0.1), (0.16, 0.26), (0.05, 0.36)], segs=8)
p.box("iron", (0, -1.0, 3.35), (2.2, 0.12, 0.7))
for k in range(4):
    x = -0.75 + k * 0.5
    p.box("neon_teal", (x, -1.09, 3.5), (0.32, 0.04, 0.06))
    p.box("neon_teal", (x + (0.1 if k % 2 else -0.1), -1.09, 3.32), (0.06, 0.04, 0.36))
    p.box("neon_teal", (x, -1.09, 3.18), (0.26, 0.04, 0.05))
for x in (-1.0, 1.0):
    p.box("iron", (x, -0.9, 2.95), (0.08, 0.08, 0.5))
p.finish(1500)

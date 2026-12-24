"""Flurkapelle (Aussenbezirk): weathered domed field chapel with buttresses, an ivy-grown side and a votive light."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("field_shrine")
p.steps("rock", (0, 0, 0.6), (9.0, 9.0), 3)
p.box("rock", (0, 0, -0.8), (11.0, 11.0, 1.8))
p.box("ashlar", (0, 0, 4.4), (7.0, 7.0, 7.6), bevel=0.15)
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 3.6, sy * 3.6, 3.6), (1.3, 1.3, 6.2), rot=(0, 0, 0.785), bevel=0.1)
        p.cone("ashlar_dark", (sx * 3.6, sy * 3.6, 6.7), 0.8, 1.8, segs=4)
p.box("ashlar_dark", (0, 0, 8.4), (8.0, 8.0, 0.6), bevel=0.1)
for yaw, x, y in ((math.pi / 2, 3.5, 0), (-math.pi / 2, -3.5, 0), (math.pi, 0, 3.5)):
    p.window(x, y, 2.4, 1.7, 4.4, yaw, pointed=True)
p.portal(0, -3.5, 0.6, 2.0, 3.6)
p.cyl("ashlar", (0, 0, 8.6), 3.1, 3.0, 2.6, segs=16)
for k in range(8):
    a = 2 * math.pi * k / 8
    p.window(math.sin(a) * 3.0, -math.cos(a) * 3.0, 9.1, 0.7, 1.7, a)
p.dome("copper", (0, 0, 11.2), 3.3, 3.6, segs=18, rings=6, ribs=8)
p.cyl("ashlar", (0, 0, 14.4), 0.7, 0.6, 1.4, segs=8)
p.cone("copper", (0, 0, 15.8), 0.95, 1.7, segs=8)
p.cyl("brass", (0, 0, 17.2), 0.08, 0.03, 2.0, segs=6)
for x, y, z, r in ((3.4, 2.4, 1.6, 1.1), (3.6, 1.4, 3.0, 0.9), (3.4, 2.7, 4.4, 1.0), (3.5, 1.8, 5.8, 0.8), (2.4, 3.6, 2.4, 0.9), (2.7, 3.5, 5.0, 0.7)):
    p.dome("foliage", (x, y, z), r, r * 0.8, segs=8, rings=3)
    p.dome("foliage", (x, y, z), r, -r * 0.6, segs=8, rings=2)
p.box("rock", (-4.6, -3.2, 0.7), (1.8, 1.0, 1.1), rot=(0.1, 0.2, 0.5), bevel=0.15)
p.box("rock", (4.4, -4.0, 0.5), (1.2, 0.9, 0.8), rot=(0.2, 0.1, 1.1), bevel=0.12)
p.finish(5500)

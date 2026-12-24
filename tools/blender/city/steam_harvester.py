"""Dampfmaeher (Aussenbezirk): parked steam harvester with a reel, funnel and big spoked wheels."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("steam_harvester")
for sx in (-1, 1):
    p.wheel((sx * 1.35, 0.6, 1.1), 1.04, axle="X", spokes=12, width=0.24)
    p.wheel((sx * 1.05, 3.6, 0.55), 0.5, axle="X", spokes=8, width=0.16)
p.beam("iron", (-1.35, 0.6, 1.1), (1.35, 0.6, 1.1), 0.18, 0.18)
p.beam("iron", (-1.05, 3.6, 0.55), (1.05, 3.6, 0.55), 0.14, 0.14)
p.box("iron_rust", (0, 1.6, 1.35), (1.7, 5.2, 0.4), bevel=0.04)
p.cyl("fabric_green", (0, 4.0, 2.1), 0.68, 0.68, 3.0, segs=16, rot=(math.pi / 2, 0, 0))
for y in (1.2, 2.5, 3.9):
    p.cyl("brass", (0, y + 0.1, 2.1), 0.73, 0.73, 0.12, segs=16, rot=(math.pi / 2, 0, 0))
p.cyl("iron", (0, 3.4, 2.6), 0.2, 0.3, 1.7, segs=12)
p.dome("brass", (0, 2.2, 2.7), 0.3, 0.4, segs=10, rings=4)
p.box("planks", (0, 0.1, 2.2), (1.5, 1.5, 1.3), bevel=0.05)
for sx in (-1, 1):
    for y in (-0.6, 0.8):
        p.box("iron", (sx * 0.75, y, 3.2), (0.08, 0.08, 1.4))
p.box("fabric_red", (0, 0.1, 3.95), (1.9, 1.9, 0.12))
p.box("iron_rust", (0, -1.6, 0.75), (4.4, 0.9, 0.5), bevel=0.05)
for sx in (-1, 1):
    p.beam("iron", (sx * 0.7, 0.0, 1.4), (sx * 1.6, -1.6, 0.8), 0.16, 0.16)
    p.beam("iron", (sx * 2.1, -1.4, 0.9), (sx * 2.1, -2.3, 1.35), 0.12, 0.12)
for k in range(5):
    a = 2 * math.pi * k / 5
    y, z = -2.3 + math.cos(a) * 0.85, 1.35 + math.sin(a) * 0.85
    p.beam("timber", (-2.1, y, z), (2.1, y, z), 0.1, 0.2)
    for sx in (-1, 1):
        p.beam("timber", (sx * 1.95, -2.3, 1.35), (sx * 1.95, y, z), 0.08, 0.08)
for k in range(12):
    p.cyl("iron", ((k - 5.5) * 0.38, -2.0, 0.42), 0.07, 0.01, 0.42, segs=4, rot=(math.pi / 2, 0, 0))
p.finish(2600)

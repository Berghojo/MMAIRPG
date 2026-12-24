"""Erntewagen (Aussenbezirk): ladder wagon piled with straw sheaves, a scarecrow leaning on its side."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("hay_wagon")
for y in (-1.3, 1.5):
    for sx in (-1, 1):
        p.wheel((sx * 0.95, y, 0.62), 0.57, axle="X", spokes=10, width=0.1)
    p.beam("timber", (-0.95, y, 0.62), (0.95, y, 0.62), 0.12, 0.12)
p.box("planks", (0, 0.1, 0.9), (1.5, 4.2, 0.12))
for sx in (-1, 1):
    for h in (1.15, 1.75):
        p.beam("timber", (sx * (0.75 + (h - 0.9) * 0.35), -2.0, h), (sx * (0.75 + (h - 0.9) * 0.35), 2.2, h), 0.09, 0.09)
    for k in range(7):
        y = -1.9 + k * 0.67
        p.beam("timber", (sx * 0.72, y, 0.95), (sx * 1.1, y, 1.9), 0.07, 0.07)
p.box("straw", (0, 0.1, 1.45), (1.6, 3.9, 0.95), bevel=0.2)
p.box("straw", (0.05, 0.2, 2.1), (1.9, 3.5, 0.6), rot=(0, 0.04, 0.03), bevel=0.25)
p.box("straw", (-0.05, 0.0, 2.55), (1.4, 2.6, 0.5), rot=(0.03, 0, -0.05), bevel=0.2)
p.beam("timber", (0, -2.0, 0.75), (0, -4.2, 0.12), 0.12, 0.12)
p.beam("timber", (-0.5, -4.1, 0.15), (0.5, -4.1, 0.15), 0.1, 0.1)
p.beam("timber", (0.4, 1.3, 2.4), (1.0, 1.9, 4.0), 0.06, 0.06)
for k in range(3):
    p.beam("iron", (1.0, 1.9, 4.0), (0.95 + k * 0.12, 1.85 + k * 0.05, 4.4), 0.035, 0.035)
p.beam("timber", (1.9, 0.0, -0.1), (1.9, 0.0, 2.3), 0.1, 0.1)
p.beam("timber", (1.9, -0.8, 1.6), (1.9, 0.8, 1.6), 0.08, 0.08)
p.box("fabric_blue", (1.9, 0.0, 1.35), (0.35, 0.7, 0.85), bevel=0.08)
p.dome("fabric_cream", (1.9, 0.0, 2.05), 0.22, 0.24, segs=8, rings=3)
p.dome("fabric_cream", (1.9, 0.0, 2.05), 0.22, -0.2, segs=8, rings=3)
p.cone("straw", (1.9, 0.0, 2.2), 0.42, 0.36, segs=10)
p.finish(2200)

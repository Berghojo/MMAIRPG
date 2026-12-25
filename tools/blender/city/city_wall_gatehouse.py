"""Stadttor: monumental twin-tower fortified gatehouse with arched barbican, iron portcullis, banners and clockwork."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("city_wall_gatehouse")
for sx in (-1, 1):
    tx = sx * 10.5
    p.cyl("ashlar_dark", (tx, 0, -6.0), 7.60, 6.75, 12.2, segs=14, smooth=False)
    p.cyl("brass", (tx, 0, 6.0), 6.95, 6.95, 0.55, segs=14)
    p.cyl("ashlar", (tx, 0, 6.2), 6.55, 6.10, 25.0, segs=14, smooth=False)
    p.cyl("ashlar_dark", (tx, 0, 18.5), 6.48, 6.48, 0.65, segs=14)
    p.cyl("ashlar_dark", (tx, 0, 31.0), 6.35, 7.25, 2.5, segs=14, smooth=False)
    for k in range(10):
        a = 2.0 * math.pi * k / 10.0
        ca, sa = math.cos(a), math.sin(a)
        p.box("ashlar", (tx + ca * 6.65, sa * 6.65, 34.4), (1.85, 1.10, 2.05), rot=(0, 0, a + math.pi / 2))
    p.cone("copper", (tx, 0, 34.2), 6.45, 9.6, segs=12, smooth=False)
    for k in range(6):
        a = k * math.pi / 3.0
        p.beam("brass", (tx + math.cos(a) * 6.40, math.sin(a) * 6.40, 34.2), (tx, 0.0, 43.8), 0.20, 0.20)
    p.cyl("brass", (tx, 0, 43.5), 0.30, 0.06, 4.4, segs=8)
    for sy in (-1, 1):
        p.hanging_lantern((sx * 6.2, sy * 4.8, 12.4), scale=1.9)
        p.banner((tx, sy * 6.6, 26.0), 2.4, 8.2, rot_z=0.0 if sy < 0 else math.pi)

p.box("ashlar", (0, 0, 22.0), (16.2, 10.2, 14.5))
p.box("ashlar_dark", (0, 0, 29.9), (17.2, 11.2, 2.1))
p.box("brass", (0, 0, 31.1), (17.5, 11.5, 0.45))
for bx in (-6.6, -4.0, -1.4, 1.4, 4.0, 6.6):
    for sy in (-4.8, 4.8):
        p.box("ashlar", (bx, sy, 32.3), (1.65, 1.25, 2.15))

for sy in (-5.2, 5.2):
    p.arch("ashlar_dark", (0, sy, 8.2), 12.6, 6.5, 1.25, 1.25, segs=12, pointed=True)
    p.arch("brass", (0, sy * 1.03, 8.5), 11.8, 6.1, 0.45, 0.45, segs=12, pointed=True)
    for wx in (-4.2, 0.0, 4.2):
        p.window(wx, sy, 18.6, 2.1, 4.6, 0.0 if sy < 0 else math.pi, glass="amber_window", frame="brass", pointed=True)

for px in (-4.8, -3.6, -2.4, -1.2, 0.0, 1.2, 2.4, 3.6, 4.8):
    p.cyl("iron", (px, 0.0, 10.2), 0.14, 0.14, 5.2, segs=6)
for pz in (11.2, 12.8, 14.4):
    p.beam("iron", (-5.2, 0.0, pz), (5.2, 0.0, pz), 0.18, 0.18)

p.cogwheel("brass", (0.0, -5.55, 24.8), 2.55, teeth=12, thick=0.38, axis="Y")
p.cogwheel("brass", (0.0, 5.55, 24.8), 2.55, teeth=12, thick=0.38, axis="Y")
p.finish(5000)

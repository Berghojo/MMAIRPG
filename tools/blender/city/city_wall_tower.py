"""Stadtmauerturm: fortified round bastion tower with battered plinth, machicolations, arrow slits and ribbed spire."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("city_wall_tower")
p.cyl("ashlar_dark", (0, 0, -6.0), 7.80, 6.75, 12.2, segs=16, smooth=False)
p.cyl("brass", (0, 0, 6.0), 6.95, 6.95, 0.55, segs=16)
p.cyl("ashlar", (0, 0, 6.2), 6.60, 6.05, 20.6, segs=16, smooth=False)
p.cyl("ashlar_dark", (0, 0, 15.8), 6.52, 6.52, 0.65, segs=16)
p.cyl("ashlar_dark", (0, 0, 26.6), 6.30, 7.15, 2.4, segs=16, smooth=False)
p.cyl("brass", (0, 0, 28.9), 7.22, 7.22, 0.35, segs=16)

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar", (ca * 6.55, sa * 6.55, 30.35), (1.75, 1.15, 2.25), rot=(0, 0, a + math.pi / 2))
    p.box("ashlar_dark", (ca * 6.55, sa * 6.55, 31.55), (1.92, 1.32, 0.28), rot=(0, 0, a + math.pi / 2))
    p.beam("ashlar_dark", (ca * 5.95, sa * 5.95, 24.4), (ca * 6.85, sa * 6.85, 27.2), 0.55, 0.72)

for k in range(6):
    a = k * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    for z in (11.5, 20.5):
        r = 6.60 - (z - 6.2) * 0.026
        p.box("ashlar_dark", (ca * r, sa * r, z), (0.35, 1.05, 3.10), rot=(0, 0, a))
        p.box("amber_window", (ca * (r + 0.14), sa * (r + 0.14), z), (0.12, 0.52, 2.35), rot=(0, 0, a))

p.cyl("ashlar_dark", (0, 0, 29.0), 5.65, 5.45, 1.4, segs=16, smooth=False)
p.cone("copper", (0, 0, 30.2), 5.85, 8.6, segs=12, smooth=False)
for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    p.beam("brass", (math.cos(a) * 5.80, math.sin(a) * 5.80, 30.2), (0.0, 0.0, 38.8), 0.18, 0.18)

for k in range(4):
    a = k * math.pi / 2.0
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar_dark", (ca * 3.85, sa * 3.85, 32.8), (1.45, 1.55, 2.40), rot=(0, 0, a))
    p.box("lamp_glow", (ca * 4.58, sa * 4.58, 32.7), (0.14, 0.92, 1.55), rot=(0, 0, a))
    p.cone("copper", (ca * 3.85, sa * 3.85, 34.0), 1.15, 1.35, segs=6, smooth=False)

p.cyl("brass", (0, 0, 38.5), 0.28, 0.05, 4.0, segs=8)
p.dome("brass", (0, 0, 39.2), 0.55, 0.55, segs=10, rings=3)
p.dome("brass", (0, 0, 39.2), 0.55, -0.55, segs=10, rings=3)
p.finish(2200)

"""Kaiserkolonnade (Innenstadt): quarter-round screen of paired columns with urns and crimson banners."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("imperial_colonnade")
R = 9.0
CY = -5.6
ANGLES = [math.radians(-56 + k * 16) for k in range(8)]
SPOTS = [(math.sin(a) * R, CY + math.cos(a) * R, a) for a in ANGLES]
for x, y, a in SPOTS:
    p.box("ashlar_dark", (x, y, 0.2), (1.6, 1.6, 1.2), rot=(0, 0, -a), bevel=0.06)
    p.cyl("ashlar", (x, y, 0.7), 0.42, 0.34, 4.6, segs=12)
    p.box("brass", (x, y, 5.35), (1.0, 1.0, 0.3), rot=(0, 0, -a))
for (x0, y0, _), (x1, y1, _) in zip(SPOTS[:-1], SPOTS[1:]):
    p.beam("ashlar", (x0, y0, 5.9), (x1, y1, 5.9), 0.9, 1.1)
    p.beam("brass", (x0, y0, 6.5), (x1, y1, 6.5), 0.2, 1.3)
for k, (x, y, a) in enumerate(SPOTS):
    if k % 2:
        p.lathe("ashlar", (x, y, 6.5), [(0.3, 0.0), (0.2, 0.3), (0.55, 0.8), (0.6, 1.2), (0.35, 1.5)], segs=10)
        p.dome("foliage", (x, y, 7.9), 0.65, 0.6, segs=8, rings=3)
    elif 0 < k:
        p.banner((x - math.sin(a) * 0.55, y - math.cos(a) * 0.55, 5.0), 0.9, 3.4, rot_z=-a)
for k in (0, -1):
    x, y, _ = SPOTS[k]
    p.lamp(x, y, 6.5, 0.7)
p.finish(2500)

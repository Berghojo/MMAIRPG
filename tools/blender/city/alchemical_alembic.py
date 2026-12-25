"""Alchemie-Destille: monumental copper alembic retort with glowing condensation core and three satellite flasks."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("alchemical_alembic")
p.cyl("ashlar_dark", (0, 0, -1.50), 5.80, 5.50, 3.00, segs=12, smooth=False)
p.cyl("brass", (0, 0, 1.45), 5.65, 5.65, 0.38, segs=12)

p.lathe("copper", (0, 0, 1.75), [
    (4.65, 0.0), (4.85, 2.6), (4.45, 6.4), (3.85, 8.8), (2.40, 11.4), (2.25, 12.1),
], segs=16)
for z, r in ((3.8, 4.86), (7.6, 4.52), (10.5, 3.92)):
    p.cyl("brass", (0, 0, z), r, r, 0.42, segs=16)

p.cyl("reactor", (0, 0, 13.80), 2.15, 2.15, 8.40, segs=14)
for z in (15.4, 18.2, 21.0):
    p.cyl("brass", (0, 0, z), 2.52, 2.52, 0.44, segs=14)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("iron", (math.cos(a) * 2.38, math.sin(a) * 2.38, 13.70), 0.16, 0.16, 8.60, segs=6)

p.dome("copper", (0, 0, 22.15), 2.52, 2.75, segs=14, rings=5, ribs=6, rib_mat="brass")
p.cyl("brass", (0, 0, 24.75), 0.48, 0.10, 3.70, segs=8)

for k in range(3):
    a = k * 2.0 * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    fx, fy = ca * 4.65, sa * 4.65
    p.cyl("ashlar_dark", (fx, fy, 1.50), 1.55, 1.45, 0.85, segs=10)
    p.cyl("copper", (fx, fy, 2.30), 1.32, 1.24, 10.60, segs=12)
    for z in (5.6, 9.6, 12.6):
        p.cyl("brass", (fx, fy, z), 1.40, 1.40, 0.30, segs=12)
    p.dome("reactor", (fx, fy, 12.90), 1.22, 1.35, segs=12, rings=4)
    p.pipe("brass", [
        (fx, fy, 14.15),
        (fx, fy, 16.40),
        (ca * 2.40, sa * 2.40, 19.60),
    ], 0.32)

p.finish(3000)

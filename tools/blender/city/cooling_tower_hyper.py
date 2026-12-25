"""Kuehlturm: hyperboloid soot-brick foundry cooling tower with buttress legs, brass compression rings and vent glow."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cooling_tower_hyper")
p.cyl("ashlar_dark", (0, 0, -1.50), 8.20, 8.00, 2.20, segs=18, smooth=False)
p.lathe("brick_soot", (0, 0, 2.80), [
    (7.65, 0.0), (6.55, 5.2), (5.55, 11.2), (4.95, 17.5), (4.85, 22.0), (5.25, 26.5), (6.05, 30.8),
], segs=20)
p.cyl("molten", (0, 0, 32.80), 5.25, 5.25, 0.70, segs=18)

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    ca, sa = math.cos(a), math.sin(a)
    a2 = a + math.pi / 12.0
    p.beam("iron", (ca * 7.80, sa * 7.80, 0.65), (math.cos(a2) * 7.55, math.sin(a2) * 7.55, 3.10), 0.45, 0.45)
    p.beam("iron", (ca * 7.80, sa * 7.80, 0.65), (math.cos(a - math.pi / 12.0) * 7.55, math.sin(a - math.pi / 12.0) * 7.55, 3.10), 0.45, 0.45)
    if k % 2 == 0:
        p.beam("iron_rust", (ca * 7.75, sa * 7.75, 2.80), (ca * 5.05, sa * 5.05, 22.50), 0.36, 0.42)
        p.beam("iron_rust", (ca * 5.05, sa * 5.05, 22.50), (ca * 6.18, sa * 6.18, 33.40), 0.34, 0.38)

for z, r in ((2.90, 7.85), (10.50, 6.25), (18.50, 5.18), (26.50, 5.12), (33.15, 6.25)):
    p.cyl("brass", (0, 0, z), r, r, 0.58, segs=20)
p.pipe("iron", [(7.95, 0.0, 0.60), (7.95, 0.0, 10.50), (6.10, 0.0, 10.50)], 0.36)
p.finish(2200)

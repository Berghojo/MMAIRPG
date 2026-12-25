"""Laternenpylon: tall Die-Tiefe iron street pylon with four cantilevered crane arms, giant hanging lanterns and neon beacon."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("hanging_lantern_pylon")
p.cyl("ashlar_dark", (0, 0, -2.00), 3.45, 3.15, 3.25, segs=10, smooth=False)
p.cyl("brass", (0, 0, 1.20), 3.20, 2.95, 0.35, segs=10)
p.cyl("iron", (0, 0, 1.50), 1.45, 0.62, 25.80, segs=12)
for z in (6.5, 13.0, 19.5, 25.5):
    r = 1.45 - (z - 1.50) * (0.83 / 25.80)
    p.cyl("brass", (0, 0, z), r + 0.22, r + 0.22, 0.42, segs=12)

for k in range(4):
    a = k * math.pi / 2.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron_rust", (ca * 2.85, sa * 2.85, 1.45), (ca * 1.22, sa * 1.22, 8.60), 0.34, 0.34)
    p.beam("brass", (ca * 0.65, sa * 0.65, 22.80), (ca * 6.20, sa * 6.20, 25.40), 0.32, 0.36)
    p.beam("iron", (ca * 0.72, sa * 0.72, 20.60), (ca * 4.40, sa * 4.40, 24.65), 0.20, 0.20)
    p.beam("iron", (ca * 0.62, sa * 0.62, 26.80), (ca * 5.80, sa * 5.80, 25.30), 0.14, 0.14)
    p.beam("iron", (ca * 5.80, sa * 5.80, 25.25), (ca * 5.80, sa * 5.80, 20.80), 0.14, 0.14)
    p.hanging_lantern((ca * 5.80, sa * 5.80, 19.35), scale=4.20)

p.cyl("brass", (0, 0, 27.15), 1.15, 0.95, 0.65, segs=10)
p.dome("neon_red", (0, 0, 27.80), 1.15, 1.45, segs=12, rings=4)
p.torus_ring("iron", (0, 0, 28.10), 1.32, 0.08, segs=16, tube_segs=5)
p.cyl("brass", (0, 0, 29.15), 0.16, 0.04, 1.45, segs=6)
p.finish(2200)

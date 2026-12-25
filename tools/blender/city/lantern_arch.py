"""Laternenbogen: ornate wrought-iron street arch with ashlar plinths, lattice ribs and three caged lanterns."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("lantern_arch")
SPAN = 4.40
SPRING = 5.05
RISE = 1.92
SEGS = 14

for sx in (-1, 1):
    x = sx * SPAN
    p.cyl("ashlar_dark", (x, 0.0, -0.30), 0.42, 0.36, 0.52, segs=8, smooth=False)
    p.cyl("ashlar", (x, 0.0, 0.22), 0.34, 0.28, 0.48, segs=8, smooth=False)
    p.cyl("brass", (x, 0.0, 0.68), 0.30, 0.24, 0.10, segs=8)
    p.cyl("iron", (x, 0.0, 0.76), 0.16, 0.11, SPRING - 0.76, segs=8)
    for z in (1.65, 3.40, SPRING - 0.10):
        p.cyl("brass", (x, 0.0, z), 0.18, 0.18, 0.12, segs=8)
    p.cone("brass", (x, 0.0, SPRING + 0.10), 0.14, 0.38, segs=8)
    p.beam("iron", (x, 0.0, 4.15), (x - sx * 0.92, 0.0, 5.55), 0.075, 0.075)
    p.beam("iron", (x, 0.0, 4.65), (x - sx * 0.56, 0.0, 5.42), 0.055, 0.055)

upper = []
lower = []
for k in range(SEGS + 1):
    a = math.pi * k / SEGS
    ca, sa = -math.cos(a), math.sin(a)
    upper.append((ca * SPAN, 0.0, SPRING + sa * RISE))
    lower.append((ca * (SPAN - 0.30), 0.0, SPRING - 0.16 + sa * (RISE - 0.20)))

for k in range(SEGS):
    p.beam("iron", upper[k], upper[k + 1], 0.11, 0.12)
    p.beam("iron", lower[k], lower[k + 1], 0.07, 0.08)
    if k % 2 == 0:
        p.beam("brass", lower[k], upper[k + 1], 0.045, 0.045)
    else:
        p.beam("brass", upper[k], lower[k + 1], 0.045, 0.045)

p.cyl("brass", (0.0, 0.0, SPRING + RISE + 0.04), 0.10, 0.03, 0.32, segs=8)

for lx in (-2.20, 0.0, 2.20):
    u = lx / (SPAN - 0.30)
    ly = SPRING - 0.16 + math.sqrt(max(0.0, 1.0 - u * u)) * (RISE - 0.20)
    p.beam("brass", (lx, 0.0, ly), (lx, 0.0, ly - 0.56), 0.035, 0.035)
    p.hanging_lantern((lx, 0.0, ly - 0.86), scale=1.05)

p.finish(2200)

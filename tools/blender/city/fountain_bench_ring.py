"""Brunnenrondell: round stone bench in four arcs around a basin with a two-tier spout column and brass gargoyle taps."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("fountain_bench_ring")
QUARTER = math.pi / 2
GAP = 0.20

for k in range(16):
    a = k * math.pi / 8
    p.arc_block("ashlar_dark", (0, 0, 0), 0.02 + 0.98, 1.44, 0.12, a + 0.004, a + math.pi / 8 - 0.004, steps=3)
    p.arc_block("ashlar", (0, 0, 0.12), 1.08, 1.34, 0.40, a + 0.008, a + math.pi / 8 - 0.008, steps=3, chamfer=0.035)
for k in range(12):
    a = k * math.pi / 6 + 0.13
    p.arc_block("ashlar_dark" if k == 7 else "ashlar", (0, 0, 0.52), 1.02, 1.44, 0.13, a + 0.006, a + math.pi / 6 - 0.006, steps=4, chamfer=0.04)
p.turned("ashlar_dark", (0, 0, 0.0), ((1.09, 0.0), (1.09, 0.2)), segs=40, smooth=False)
p.turned("water", (0, 0, 0.2), ((1.09, 0.0), (1.09, 0.24)), segs=40, smooth=False)
for r in (0.52, 0.80):
    p.loop_rope("water", (0, 0, 0.44), r, 0.009, segs=28, sides=4)
for x, y in ((0.62, -0.55), (-0.3, -0.82), (-0.74, 0.28), (0.45, 0.68), (0.86, 0.1), (-0.5, -0.45)):
    p.turned("brass", (x, y, 0.438), ((0.035, 0.0), (0.035, 0.012)), segs=8, smooth=False)

p.turned("ashlar_dark", (0, 0, 0.2), ((0.40, 0.0), (0.40, 0.26), (0.32, 0.36), (0.26, 0.40)), segs=8, smooth=False)
p.turned("ashlar", (0, 0, 0.60), ((0.22, 0.0), (0.17, 0.12), (0.15, 0.46), (0.22, 0.60), (0.28, 0.66)), segs=8, smooth=False)
p.turned("ashlar", (0, 0, 1.24), ((0.20, 0.0), (0.52, 0.14), (0.66, 0.23), (0.66, 0.29), (0.56, 0.29), (0.45, 0.22), (0.10, 0.18)), segs=24)
p.turned("water", (0, 0, 1.45), ((0.55, 0.0), (0.55, 0.05)), segs=24, smooth=False)
p.turned("ashlar", (0, 0, 1.46), ((0.14, 0.0), (0.09, 0.14), (0.12, 0.34), (0.30, 0.44), (0.36, 0.52), (0.28, 0.52), (0.08, 0.46)), segs=16)
p.turned("brass", (0, 0, 1.94), ((0.11, 0.0), (0.05, 0.10), (0.09, 0.18), (0.11, 0.26), (0.07, 0.34), (0.025, 0.40), (0.015, 0.52)), segs=12)
p.lump("brass", (0, 0, 2.50), (0.09, 0.09, 0.12), detail=2)

for k in range(4):
    a = k * QUARTER
    ca, sa = math.cos(a), math.sin(a)
    p.lump("brass", (ca * 0.19, sa * 0.19, 0.98), (0.17, 0.17, 0.19), turn=(0, 0, a), detail=2)
    p.tube("brass", [(ca * 0.16, sa * 0.16, 1.0), (ca * 0.34, sa * 0.34, 1.04), (ca * 0.44, sa * 0.44, 0.99)], 0.036, sides=8, taper=0.8)
    p.loop_rope("brass", (ca * 0.44, sa * 0.44, 0.985), 0.033, 0.01, segs=10, sides=4)
    p.tube("water", [(ca * 0.45, sa * 0.45, 0.98), (ca * 0.56, sa * 0.56, 0.93), (ca * 0.66, sa * 0.66, 0.76), (ca * 0.73, sa * 0.73, 0.45)],
           0.022, sides=6, taper=0.6)
    b = a + QUARTER / 2
    p.tube("water", [(math.cos(b) * 0.62, math.sin(b) * 0.62, 1.52), (math.cos(b) * 0.72, math.sin(b) * 0.72, 1.40),
                     (math.cos(b) * 0.79, math.sin(b) * 0.79, 1.00), (math.cos(b) * 0.82, math.sin(b) * 0.82, 0.45)], 0.018, sides=5)

for k in range(4):
    start, end = k * QUARTER - QUARTER / 2 + GAP, k * QUARTER + QUARTER / 2 - GAP
    span = end - start
    for j in range(3):
        a0, a1 = start + span * j / 3 + 0.004, start + span * (j + 1) / 3 - 0.004
        p.arc_block("ashlar", (0, 0, 0.42), 1.84, 2.42, 0.11, a0, a1, steps=4, chamfer=0.035)
        p.arc_block("ashlar_dark", (0, 0, 0.0), 1.90, 2.34, 0.07, a0, a1, steps=3)
    for j in (0.06, 0.5, 0.94):
        a = start + span * j
        p.arc_block("ashlar_dark", (0, 0, 0.07), 1.96, 2.26, 0.35, a - 0.055, a + 0.055, steps=1, chamfer=0.05)
        p.lump("brass", (math.cos(a) * 2.27, math.sin(a) * 2.27, 0.27), (0.12, 0.12, 0.12), turn=(0, 0, a))
        p.tube("brass", [(math.cos(a) * 1.90, math.sin(a) * 1.90, 0.50), (math.cos(a) * 1.82, math.sin(a) * 1.82, 0.84),
                         (math.cos(a) * 1.78, math.sin(a) * 1.78, 1.0)], 0.03, sides=6)
    for z, thick in ((0.98, 0.07), (0.74, 0.05)):
        p.arc_block("ashlar" if z > 0.9 else "brass", (0, 0, z), 1.73, 1.73 + thick, 0.09 if z > 0.9 else 0.045, start, end, steps=12,
                    chamfer=0.014)
    for end_angle in (start + 0.02, end - 0.02):
        p.loop_rope("brass", (math.cos(end_angle) * 2.14, math.sin(end_angle) * 2.14, 0.63), 0.10, 0.022,
                    tilt=(math.pi / 2, 0, end_angle + math.pi / 2), segs=14)
p.turned("brass", (math.cos(-1.3) * 2.16, math.sin(-1.3) * 2.16, 0.53), ((0.075, 0.0), (0.085, 0.015), (0.04, 0.03), (0.05, 0.16), (0.02, 0.19)), segs=10)
p.box("ashlar_dark", (math.cos(-1.85) * 2.12, math.sin(-1.85) * 2.12, 0.555), (0.34, 0.24, 0.05), rot=(0, 0, 0.4))
p.finish()

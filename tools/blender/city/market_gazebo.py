"""Marktpavillon: octagonal Victorian gazebo with cast-iron columns, balustrades, spandrels, cupola and chandelier."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("market_gazebo")
p.cyl("ashlar_dark", (0, 0, -0.40), 4.62, 4.56, 0.52, segs=8, smooth=False)
p.cyl("ashlar", (0, 0, 0.12), 4.30, 4.24, 0.30, segs=8, smooth=False)
p.cyl("flagstone" if "flagstone" in p.parts else "ashlar_dark", (0, 0, 0.40), 3.96, 3.96, 0.04, segs=8, smooth=False)

R_COL = 3.86
Z_BASE = 0.42
Z_TOP = 4.02
cols = []
for k in range(8):
    a = 2.0 * math.pi * k / 8.0 + math.pi / 8.0
    cx, cy = math.cos(a) * R_COL, math.sin(a) * R_COL
    cols.append((cx, cy, a))
    p.cyl("ashlar_dark", (cx, cy, Z_BASE), 0.28, 0.24, 0.36, segs=8, smooth=False)
    p.cyl("brass", (cx, cy, Z_BASE + 0.36), 0.22, 0.18, 0.10, segs=8)
    p.cyl("iron", (cx, cy, Z_BASE + 0.44), 0.14, 0.12, Z_TOP - Z_BASE - 0.56, segs=8)
    p.cyl("brass", (cx, cy, Z_TOP - 0.14), 0.22, 0.26, 0.16, segs=8)

for k in range(8):
    x0, y0, _ = cols[k]
    x1, y1, _ = cols[(k + 1) % 8]
    mx, my = (x0 + x1) * 0.5, (y0 + y1) * 0.5
    p.beam("iron", (x0, y0, Z_TOP - 0.06), (x1, y1, Z_TOP - 0.06), 0.18, 0.22)
    p.beam("brass", (x0, y0, Z_TOP + 0.08), (x1, y1, Z_TOP + 0.08), 0.22, 0.08)
    p.beam("iron", (x0, y0, Z_TOP - 0.72), (mx, my, Z_TOP - 0.08), 0.07, 0.07)
    p.beam("iron", (x1, y1, Z_TOP - 0.72), (mx, my, Z_TOP - 0.08), 0.07, 0.07)
    if k not in (1, 5):
        p.beam("brass", (x0, y0, Z_BASE + 0.92), (x1, y1, Z_BASE + 0.92), 0.08, 0.07)
        p.beam("iron", (x0, y0, Z_BASE + 0.22), (x1, y1, Z_BASE + 0.22), 0.07, 0.06)
        for s in range(1, 6):
            t = s / 6.0
            bx, by = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            p.beam("iron", (bx, by, Z_BASE + 0.22), (bx, by, Z_BASE + 0.92), 0.04, 0.04)

p.cyl("brass", (0, 0, Z_TOP + 0.12), 4.48, 4.56, 0.20, segs=8, smooth=False)
p.cone("fabric_red", (0, 0, Z_TOP + 0.30), 4.62, 2.38, segs=8, smooth=False)
for k in range(8):
    a = 2.0 * math.pi * k / 8.0
    p.beam("brass", (math.cos(a) * 4.58, math.sin(a) * 4.58, Z_TOP + 0.32), (0.0, 0.0, Z_TOP + 2.68), 0.09, 0.09)

p.cyl("brass", (0, 0, Z_TOP + 2.48), 0.72, 0.72, 0.14, segs=8)
p.cyl("amber_window", (0, 0, Z_TOP + 2.62), 0.54, 0.54, 0.48, segs=8, smooth=False)
p.cone("copper", (0, 0, Z_TOP + 3.08), 0.76, 0.56, segs=8, smooth=False)
p.cyl("brass", (0, 0, Z_TOP + 3.60), 0.08, 0.02, 0.45, segs=6)

p.beam("brass", (0, 0, Z_TOP + 2.20), (0, 0, 3.55), 0.06, 0.06)
p.torus_ring("brass", (0, 0, 3.55), 0.68, 0.04, segs=16, tube_segs=5)
for k in range(4):
    a = k * math.pi / 2.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (0, 0, 3.68), (ca * 0.68, sa * 0.68, 3.55), 0.035, 0.035)
    p.hanging_lantern((ca * 0.68, sa * 0.68, 3.32), scale=0.62)

p.finish(3400)

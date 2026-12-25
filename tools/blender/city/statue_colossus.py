"""Kolossstatue: monumental armored steampunk colossus with crested helm, shield, draped cloak and aether halberd."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("statue_colossus")
p.cyl("ashlar_dark", (0, 0, -0.50), 4.60, 4.45, 1.80, segs=8, smooth=False)
p.cyl("ashlar", (0, 0, 1.30), 3.95, 3.65, 1.20, segs=8, smooth=False)
p.box("ashlar", (0, 0, 5.40), (5.50, 5.50, 5.90))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 2.75, sy * 2.75, 5.40), (0.85, 0.85, 6.00))
        p.cyl("iron", (sx * 3.15, sy * 3.15, 2.50), 0.24, 0.18, 1.45, segs=8)
        p.hanging_lantern((sx * 3.15, sy * 3.15, 4.30), scale=1.15)
for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.box("brass", (sa * 2.78, -ca * 2.78, 5.40), (3.10, 0.16, 3.60), rot=(0, 0, yaw))
    p.box("ashlar_dark", (sa * 2.82, -ca * 2.82, 5.40), (2.55, 0.12, 3.00), rot=(0, 0, yaw))
p.box("ashlar_dark", (0, 0, 8.65), (6.40, 6.40, 0.65))
p.box("brass", (0, 0, 9.15), (6.65, 6.65, 0.35))

for sx in (-1, 1):
    p.box("iron", (sx * 1.15, -0.10, 9.65), (1.15, 1.75, 0.75))
    p.beam("brass", (sx * 1.12, 0.0, 9.95), (sx * 0.96, -0.05, 13.05), 0.95, 1.05)
    p.dome("brass", (sx * 0.96, -0.45, 13.10), 0.56, 0.45, segs=8, rings=3)
    p.beam("iron", (sx * 0.96, -0.05, 13.05), (sx * 0.82, 0.0, 16.05), 1.05, 1.12)
    p.box("brass", (sx * 1.15, -0.15, 15.80), (0.95, 1.35, 1.45), rot=(0, sx * 0.18, 0))

p.cyl("iron", (0, 0, 15.80), 1.55, 1.42, 1.35, segs=12)
p.cyl("brass", (0, 0, 16.55), 1.65, 1.65, 0.45, segs=12)
p.box("brass", (0, -1.58, 16.75), (0.85, 0.32, 0.72))

p.cyl("brass", (0, 0, 17.05), 1.45, 2.15, 4.95, segs=12)
p.box("brass", (0, -1.32, 19.85), (2.85, 1.35, 3.25), bevel=0.22)
p.torus_ring("iron", (0, -2.02, 20.15), 0.78, 0.12, segs=14, tube_segs=5, rot=(math.pi / 2, 0, 0))
p.dome("reactor", (0, -2.04, 20.15), 0.58, 0.36, segs=10, rings=3)

for sx in (-1, 1):
    p.dome("brass", (sx * 2.38, 0.0, 21.15), 1.32, 1.25, segs=10, rings=4)
    p.torus_ring("iron", (sx * 2.38, 0.0, 21.15), 1.34, 0.12, segs=12, tube_segs=4, rot=(0, sx * 0.35, 0))

p.cyl("iron", (0, 0, 21.85), 1.18, 0.92, 0.95, segs=10)
p.cyl("brass", (0, 0, 22.75), 0.96, 0.88, 1.65, segs=12)
p.dome("brass", (0, 0, 24.35), 0.95, 1.05, segs=12, rings=4)
p.box("iron", (0, -0.88, 23.65), (1.15, 0.35, 0.32))
p.box("lamp_glow", (0, -0.96, 23.65), (0.86, 0.14, 0.16))
p.box("brass", (0, 0.10, 25.35), (0.28, 2.15, 0.95))
p.box("fabric_red", (0, 0.45, 25.90), (0.22, 2.35, 0.72))

p.cogwheel("brass", (0.0, 1.65, 21.60), 3.15, teeth=12, thick=0.34, axis="Y")

p.beam("brass", (-2.35, 0.0, 20.90), (-2.95, -0.95, 17.50), 0.72, 0.72)
p.beam("iron", (-2.95, -0.95, 17.50), (-2.35, -1.75, 14.90), 0.64, 0.64)
p.box("iron", (-2.35, -2.05, 13.10), (2.25, 0.32, 6.80))
p.box("brass", (-2.35, -2.20, 13.10), (1.85, 0.12, 6.20))
p.box("iron", (-2.35, -2.26, 13.10), (1.35, 0.10, 5.40))
p.dome("brass", (-2.35, -2.32, 13.40), 0.48, 0.32, segs=10, rings=3)

p.beam("brass", (2.35, 0.0, 20.90), (3.45, -0.55, 22.85), 0.72, 0.72)
p.beam("iron", (3.45, -0.55, 22.85), (3.65, -1.05, 25.20), 0.62, 0.62)
p.cyl("brass", (3.65, -1.15, 9.40), 0.24, 0.18, 19.60, segs=10)
p.cyl("brass", (3.65, -1.15, 28.60), 0.55, 0.35, 0.65, segs=10)
p.dome("reactor", (3.65, -1.15, 29.85), 0.96, 1.05, segs=12, rings=4)
p.dome("reactor", (3.65, -1.15, 29.85), 0.96, -0.85, segs=12, rings=3)
p.torus_ring("brass", (3.65, -1.15, 29.85), 1.25, 0.10, segs=16, tube_segs=5, rot=(0.5, 0.3, 0))
p.cone("brass", (3.65, -1.15, 30.85), 0.36, 0.85, segs=8)

for i in range(4):
    u0, u1 = -1.9 + i * 0.95, -1.9 + (i + 1) * 0.95
    w0 = 0.22 * math.sin(i * 1.4)
    w1 = 0.22 * math.sin((i + 1) * 1.4)
    p.quad_sheet("fabric_red", (u0, 1.35, 21.40), (u1, 1.35, 21.40),
                 (u1 * 1.32, 2.55 + w1, 10.60), (u0 * 1.32, 2.55 + w0, 10.60))

p.finish(3600)

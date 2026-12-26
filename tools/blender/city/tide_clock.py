"""Gezeitenuhr (Hafenviertel): octagonal sea-mark tower with four tide dials, a copper wave crown and a storm bell."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tide_clock")
p.steps("ashlar_dark", (0, 0, 0.8), (9.0, 9.0), 3)
p.box("rock", (0, 0, -0.8), (11.4, 11.4, 1.6))
p.hollow_rotunda("ashlar", "flagstone", "planks_dark", (0, 0, 0.8), 4.0, 3.25, 5.5, segs=8,
                 portal_angles=(-math.pi * 0.5,), portal_half_ang=0.40, portal_h=3.6,
                 frame_mat="ashlar_dark", ramp_len=2.2, ramp_drop=1.4, floor_depth=1.6)
p.cyl("ashlar", (0, 0, 6.4), 3.78, 3.2, 14.4, segs=8, smooth=False)
p.cyl("brass", (0, 0.7, 0.8), 0.75, 0.62, 1.2, segs=10)
p.cyl("neon_teal", (0, 0.7, 2.0), 0.45, 0.45, 2.4, segs=10)
p.torus_ring("brass", (0, 0.7, 3.2), 0.72, 0.09, segs=14, tube_segs=5)
p.hanging_lantern((0, -0.8, 4.8), scale=0.75)
for z, r in ((6.0, 3.95), (13.0, 3.65), (20.6, 3.7)):
    p.cyl("brass", (0, 0, z), r, r, 0.5, segs=8, smooth=False)
for k in range(4):
    a = k * math.pi / 2
    p.window(math.sin(a) * 3.55, -math.cos(a) * 3.55, 8.0, 1.3, 4.0, a, "neon_teal")
p.portal(0, -3.7, 0.8, 2.4, 3.6, open_door=True)
p.box("planks_dark", (0, 0, 24.2), (7.6, 7.6, 6.6), bevel=0.2)
p.box("brass", (0, 0, 27.7), (8.4, 8.4, 0.5))
for face in range(4):
    a = face * math.pi / 2
    nx, ny = math.sin(a), -math.cos(a)
    p.cyl("neon_teal", (nx * 3.8, ny * 3.8, 24.2), 2.6, 2.6, 0.2, segs=20, rot=(math.pi / 2, 0, a))
    p.torus_ring("brass", (nx * 3.95, ny * 3.95, 24.2), 2.75, 0.24, segs=20, tube_segs=6, rot=(math.pi / 2, 0, a))
    p.beam("iron", (nx * 4.1, ny * 4.1, 24.2), (nx * 4.1 - ny * 1.6, ny * 4.1 + nx * 1.6, 25.6), 0.2, 0.2)
    for k in range(4):
        b = a + (k - 1.5) * 0.36
        p.beam("copper", (math.sin(b) * 4.0, -math.cos(b) * 4.0, 27.9), (math.sin(b) * 5.0, -math.cos(b) * 5.0, 30.0 + (k % 2) * 0.8), 0.7, 0.3)
for sx in (-1, 1):
    for sy in (-1, 1):
        p.cyl("ashlar", (sx * 2.4, sy * 2.4, 27.9), 0.4, 0.34, 5.4, segs=8)
p.lathe("brass", (0, 0, 28.9), [(1.9, 0.0), (1.5, 0.5), (1.1, 1.8), (0.7, 2.6), (0.0, 2.9)], segs=16)
p.dome("copper", (0, 0, 33.3), 4.0, 4.4, segs=16, rings=6, ribs=8)
p.cyl("brass", (0, 0, 37.4), 0.22, 0.05, 6.0, segs=6)
p.box("brass", (0.9, 0, 41.4), (2.4, 0.12, 0.8))
p.finish(6500)

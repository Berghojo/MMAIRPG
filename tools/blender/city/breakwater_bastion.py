"""Wellenbrecherbastion: fortified coastal sea bastion with battered base, embrasures, battlements and harbor beacon."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("breakwater_bastion")
p.hollow_rotunda("ashlar_dark", "flagstone", "timber", (0, 0, 0.35), 11.2, 9.6, 6.0, segs=12,
                 portal_angles=(-math.pi * 0.5,), portal_half_ang=0.26, portal_h=4.4,
                 frame_mat="ashlar", ramp_len=3.0, ramp_drop=3.0, floor_depth=8.4)
p.box("planks_dark", (0, 3.2, 0.85), (3.8, 1.4, 0.96))
for bx, by in ((-5.4, 1.8), (-4.4, 2.6), (5.2, 1.8)):
    p.barrel((bx, by, 0.35), radius=0.38, height=0.92)
p.chandelier((0, 0.0, 4.8), radius=1.8, drop=1.4, arms=6)
p.cyl("brass", (0, 0, 6.35), 11.10, 11.10, 0.55, segs=12)
p.cyl("ashlar", (0, 0, 6.20), 10.40, 9.60, 15.40, segs=12, smooth=False)
p.cyl("ashlar_dark", (0, 0, 21.40), 9.90, 10.90, 2.30, segs=12, smooth=False)
p.cyl("brass", (0, 0, 23.60), 11.00, 11.00, 0.35, segs=12)

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar", (ca * 10.10, sa * 10.10, 24.95), (2.40, 1.45, 2.35), rot=(0, 0, a + math.pi / 2))
    p.box("ashlar_dark", (ca * 10.10, sa * 10.10, 26.20), (2.58, 1.62, 0.30), rot=(0, 0, a + math.pi / 2))
    if k % 2 == 0:
        p.box("ashlar_dark", (ca * 10.00, sa * 10.00, 14.00), (0.55, 1.75, 3.60), rot=(0, 0, a))
        p.box("amber_window", (ca * 10.22, sa * 10.22, 14.00), (0.16, 1.05, 2.75), rot=(0, 0, a))
        p.beam("ashlar_dark", (ca * 9.55, sa * 9.55, 19.00), (ca * 10.65, sa * 10.65, 22.00), 0.72, 0.85)

p.cyl("iron", (0, 0, 23.60), 4.40, 3.85, 8.40, segs=12)
p.cyl("brass", (0, 0, 31.85), 4.25, 4.50, 0.55, segs=12)
p.torus_ring("iron", (0, 0, 33.15), 4.35, 0.11, segs=16, tube_segs=5)
p.cyl("lamp_glow", (0, 0, 32.30), 3.15, 3.15, 3.45, segs=12)
for k in range(8):
    a = k * math.pi / 4.0
    p.cyl("brass", (math.cos(a) * 3.45, math.sin(a) * 3.45, 32.25), 0.18, 0.18, 3.55, segs=6)
p.dome("copper", (0, 0, 35.70), 4.45, 4.95, segs=12, rings=5, ribs=8, rib_mat="brass")
p.cyl("brass", (0, 0, 40.55), 0.28, 0.05, 2.60, segs=8)
p.finish(4400)

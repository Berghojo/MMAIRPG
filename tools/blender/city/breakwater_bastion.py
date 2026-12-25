"""Wellenbrecherbastion: fortified coastal sea bastion with battered base, embrasures, battlements and harbor beacon."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("breakwater_bastion")
p.cyl("ashlar_dark", (0, 0, -8.00), 12.50, 10.90, 14.20, segs=12, smooth=False)
p.cyl("brass", (0, 0, 6.10), 11.10, 11.10, 0.55, segs=12)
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
p.finish(2600)

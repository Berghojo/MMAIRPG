"""Teslaturm: arcane electrical spire with buttressed iron base, glowing torus coils and plasma crown orb."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tesla_spire")
p.cyl("ashlar_dark", (0, 0, -1.50), 5.20, 4.90, 2.85, segs=12, smooth=False)
p.cyl("ashlar", (0, 0, 1.35), 4.55, 4.25, 0.65, segs=12, smooth=False)
p.cyl("iron", (0, 0, 1.95), 3.45, 2.05, 13.40, segs=12)
for z in (5.6, 10.2, 15.1):
    r = 3.45 - (z - 1.95) * (1.40 / 13.40)
    p.cyl("brass", (0, 0, z), r + 0.24, r + 0.24, 0.45, segs=12)

for k in range(6):
    a = k * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (ca * 4.35, sa * 4.35, 1.50), (ca * 2.10, sa * 2.10, 15.20), 0.36, 0.42)
    p.box("iron", (ca * 4.35, sa * 4.35, 2.05), (0.95, 0.95, 1.40), rot=(0, 0, a))

p.cyl("iron", (0, 0, 15.40), 1.45, 0.56, 15.60, segs=12)
for z, r in ((18.2, 4.45), (22.2, 3.65), (26.2, 2.85), (29.8, 2.05)):
    p.torus_ring("reactor", (0, 0, z), r, 0.26, segs=22, tube_segs=6)
    p.torus_ring("brass", (0, 0, z - 0.36), r + 0.14, 0.12, segs=22, tube_segs=5)
    for k in range(4):
        a = k * math.pi / 2.0 + z * 0.2
        p.beam("iron", (0, 0, z - 0.36), (math.cos(a) * r, math.sin(a) * r, z - 0.36), 0.16, 0.16)

p.cyl("brass", (0, 0, 30.80), 0.85, 0.95, 0.55, segs=12)
p.dome("reactor", (0, 0, 32.35), 1.55, 1.55, segs=14, rings=5)
p.dome("reactor", (0, 0, 32.35), 1.55, -1.55, segs=14, rings=4)
p.torus_ring("brass", (0, 0, 32.35), 1.95, 0.11, segs=20, tube_segs=5, rot=(0.6, 0.3, 0))
p.torus_ring("brass", (0, 0, 32.35), 1.95, 0.11, segs=20, tube_segs=5, rot=(-0.6, 0.3, 1.1))
p.finish(3600)

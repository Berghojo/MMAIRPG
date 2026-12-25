"""Aetherkondensator: ribbed Atoxic condenser tower with glowing core column, external iron ribs and copper cupola."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("aether_condenser_tower")
p.cyl("ashlar_dark", (0, 0, -2.00), 6.20, 5.85, 3.45, segs=12, smooth=False)
p.cyl("brass", (0, 0, 1.40), 5.95, 5.95, 0.35, segs=12)
p.cyl("reactor", (0, 0, 1.65), 2.85, 2.65, 26.20, segs=16)

for k in range(6):
    a = k * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron", (ca * 5.40, sa * 5.40, 1.50), (ca * 3.85, sa * 3.85, 28.00), 0.58, 0.65)
    p.pipe("copper", [
        (ca * 4.55, sa * 4.55, 1.50),
        (ca * 4.55, sa * 4.55, 14.50),
        (ca * 3.25, sa * 3.25, 26.80),
    ], 0.28)

for z in (7.8, 14.8, 21.8, 27.6):
    r = 5.20 - (z - 1.50) * (1.35 / 26.50)
    p.torus_ring("brass", (0, 0, z), r, 0.34, segs=18, tube_segs=6)
    p.torus_ring("reactor", (0, 0, z + 0.42), r - 0.35, 0.16, segs=18, tube_segs=5)

p.cyl("brass", (0, 0, 27.95), 4.65, 4.65, 0.55, segs=14)
p.dome("copper", (0, 0, 28.40), 4.45, 4.85, segs=14, rings=5, ribs=6, rib_mat="brass")
p.cyl("brass", (0, 0, 33.15), 0.36, 0.06, 4.25, segs=8)
p.dome("reactor", (0, 0, 35.80), 0.75, 0.75, segs=10, rings=3)
p.dome("reactor", (0, 0, 35.80), 0.75, -0.75, segs=10, rings=3)
p.finish(4400)

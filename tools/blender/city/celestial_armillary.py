"""Himmelssphaere: monumental brass celestial armillary sphere on stone podium with glowing core and meridian axis."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("celestial_armillary")
p.cyl("ashlar_dark", (0, 0, -1.50), 6.20, 5.90, 2.65, segs=16, smooth=False)
p.cyl("ashlar", (0, 0, 1.15), 5.05, 4.75, 1.45, segs=16, smooth=False)
p.cyl("brass", (0, 0, 2.55), 5.10, 5.10, 0.32, segs=16)

p.lathe("brass", (0, 0, 2.80), [
    (1.45, 0.0), (1.15, 0.8), (0.85, 2.8), (0.62, 5.4), (1.10, 6.1),
], segs=14)
for k in range(4):
    a = k * math.pi / 2.0
    p.beam("iron", (math.cos(a) * 3.80, math.sin(a) * 3.80, 2.65),
           (math.cos(a) * 0.85, math.sin(a) * 0.85, 8.20), 0.34, 0.34)

CZ = 14.20
rings = (
    (6.20, (0.0, 0.0, 0.0), 0.24),
    (5.65, (0.65, 0.20, 0.0), 0.22),
    (5.05, (-0.55, 0.55, 0.0), 0.20),
    (4.35, (0.35, -0.70, 0.0), 0.18),
    (6.20, (math.pi / 2, 0.0, 0.0), 0.22),
)
for r, rot, tube in rings:
    p.torus_ring("brass", (0, 0, CZ), r, tube, segs=28, tube_segs=6, rot=rot)

p.beam("iron", (0.0, 2.20, CZ - 6.80), (0.0, -2.20, CZ + 7.20), 0.26, 0.26)
p.cone("brass", (0.0, -2.20, CZ + 7.15), 0.42, 1.15, segs=8)
p.dome("reactor", (0, 0, CZ), 1.75, 1.75, segs=16, rings=5)
p.dome("reactor", (0, 0, CZ), 1.75, -1.75, segs=16, rings=4)
p.torus_ring("copper", (0, 0, CZ), 2.35, 0.12, segs=20, tube_segs=5, rot=(0.45, -0.25, 0))
p.finish(3800)

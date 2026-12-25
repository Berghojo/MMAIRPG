"""Wasserturm: industrial elevated timber water tank on braced steel trestle legs with iron hoops and copper roof."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("water_tank")
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 1.45, sy * 1.45, 0.25), (0.62, 0.62, 0.65))
        p.beam("iron", (sx * 1.45, sy * 1.45, 0.55), (sx * 1.28, sy * 1.28, 6.00), 0.22, 0.22)
    p.beam("iron", (sx * 1.38, -1.38, 3.25), (sx * 1.38, 1.38, 3.25), 0.14, 0.14)
    p.beam("iron_rust", (sx * 1.44, -1.44, 0.65), (sx * 1.36, 1.36, 3.25), 0.10, 0.10)
    p.beam("iron_rust", (sx * 1.44, 1.44, 0.65), (sx * 1.36, -1.36, 3.25), 0.10, 0.10)
    p.beam("iron_rust", (sx * 1.36, -1.36, 3.25), (sx * 1.28, 1.28, 5.95), 0.10, 0.10)
    p.beam("iron_rust", (sx * 1.36, 1.36, 3.25), (sx * 1.28, -1.28, 5.95), 0.10, 0.10)
for sy in (-1, 1):
    p.beam("iron", (-1.38, sy * 1.38, 3.25), (1.38, sy * 1.38, 3.25), 0.14, 0.14)
    p.beam("iron_rust", (-1.44, sy * 1.44, 0.65), (1.36, sy * 1.36, 3.25), 0.10, 0.10)
    p.beam("iron_rust", (1.44, sy * 1.44, 0.65), (-1.36, sy * 1.36, 3.25), 0.10, 0.10)

p.cyl("iron", (0, 0, 5.85), 2.15, 2.15, 0.28, segs=16)
p.cyl("planks_dark", (0, 0, 6.12), 1.98, 1.94, 3.05, segs=16, smooth=False)
for z in (6.45, 7.15, 7.95, 8.75):
    p.cyl("iron", (0, 0, z), 2.02, 2.02, 0.11, segs=16)
p.cone("copper", (0, 0, 9.12), 2.24, 1.15, segs=16, smooth=False)
p.cyl("brass", (0, 0, 10.20), 0.10, 0.03, 0.45, segs=6)
p.cyl("iron", (0.0, 0.0, 0.0), 0.24, 0.24, 5.95, segs=10)
p.pipe("copper", [(0.45, -1.95, 6.80), (0.45, -2.18, 6.80), (0.45, -2.18, 0.0)], 0.09)
p.finish(1800)

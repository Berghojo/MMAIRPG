"""Planetarium (Wissenschaftsbezirk): walk-around brass orrery with glowing planets on a star-inlaid base."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("aether_orrery")
p.cyl("ashlar_dark", (0, 0, -0.4), 3.9, 3.7, 0.9, segs=24)
p.cyl("ashlar", (0, 0, 0.5), 3.1, 3.0, 0.35, segs=24)
for k in range(8):
    a = 2 * math.pi * k / 8
    p.box("brass", (math.sin(a) * 1.9, -math.cos(a) * 1.9, 0.87), (0.16, 1.9, 0.05), rot=(0, 0, a))
p.lathe("iron", (0, 0, 0.8), [(1.0, 0.0), (0.7, 0.5), (0.35, 1.0), (0.3, 2.4), (0.45, 2.6)], segs=14)
p.dome("lamp_glow", (0, 0, 4.2), 0.75, 0.75, segs=16, rings=5)
p.dome("lamp_glow", (0, 0, 4.2), 0.75, -0.75, segs=16, rings=5)
for k, (r, a, size, mat) in enumerate(((1.5, 0.6, 0.18, "copper"), (2.1, 2.5, 0.26, "sapphire_glow"), (2.8, 4.1, 0.24, "neon_red"),
                                       (3.6, 5.4, 0.44, "brass"), (4.4, 1.4, 0.36, "sapphire_glow"))):
    h = 3.4 + k * 0.32
    x, y = math.cos(a) * r, math.sin(a) * r
    p.beam("brass", (0, 0, h), (x, y, h), 0.09, 0.09)
    p.beam("brass", (x, y, h), (x + 0.001, y, h + 0.55), 0.06, 0.06)
    for sgn in (-1, 1):
        p.dome(mat, (x, y, h + 0.55 + size), size, sgn * size, segs=10, rings=4)
    if k in (1, 3):
        p.torus_ring("brass", (x, y, h + 0.55 + size), size * 1.6, 0.03, segs=18, tube_segs=4, rot=(0.4, 0, 0))
p.torus_ring("brass", (0, 0, 4.2), 4.9, 0.09, segs=36, tube_segs=5, rot=(0.35, 0.1, 0))
p.finish(2600)

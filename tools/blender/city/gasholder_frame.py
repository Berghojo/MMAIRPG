"""Gasometer: Victorian cast-iron lattice gasholder guide frame cradling a riveted telescopic steel bell."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("gasholder_frame")
p.cyl("brick_soot", (0, 0, -1.50), 8.60, 8.50, 3.30, segs=18, smooth=False)
p.cyl("ashlar_dark", (0, 0, 1.75), 8.70, 8.70, 0.38, segs=18)
p.cyl("iron_rust", (0, 0, 1.90), 7.55, 7.55, 9.60, segs=18)
p.cyl("iron_rust", (0, 0, 11.40), 7.25, 7.25, 7.90, segs=18)
p.cyl("brass", (0, 0, 11.35), 7.62, 7.62, 0.35, segs=18)
p.dome("iron", (0, 0, 19.25), 7.35, 3.65, segs=18, rings=5, ribs=10, rib_mat="iron_rust")
p.cyl("brass", (0, 0, 22.80), 1.75, 1.55, 0.45, segs=12)
p.cyl("molten", (0, 0, 23.20), 1.25, 1.25, 1.25, segs=12)
p.cone("iron", (0, 0, 24.40), 1.65, 0.65, segs=12)

COLS = 10
R = 8.40
levels = (1.90, 7.50, 13.10, 18.70, 24.30)
for k in range(COLS):
    a0 = 2.0 * math.pi * k / COLS
    a1 = 2.0 * math.pi * (k + 1) / COLS
    c0, s0 = math.cos(a0), math.sin(a0)
    c1, s1 = math.cos(a1), math.sin(a1)
    p.cyl("iron", (c0 * R, s0 * R, 1.85), 0.36, 0.32, 22.80, segs=8)
    p.dome("brass", (c0 * R, s0 * R, 24.65), 0.42, 0.52, segs=8, rings=3)
    for j in range(len(levels) - 1):
        z0, z1 = levels[j], levels[j + 1]
        mat = "brass" if j == len(levels) - 2 else "iron"
        p.beam(mat, (c0 * R, s0 * R, z1), (c1 * R, s1 * R, z1), 0.32, 0.38)
        p.beam("iron_rust", (c0 * R, s0 * R, z0), (c1 * R, s1 * R, z1), 0.16, 0.16)
        p.beam("iron_rust", (c1 * R, s1 * R, z0), (c0 * R, s0 * R, z1), 0.16, 0.16)

p.finish(3600)

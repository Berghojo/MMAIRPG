"""Kristalllaterne (Atoxic): teal crystals growing out of a riveted iron cage over a dark stone stump."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("crystal_lantern")
p.cyl("rock_dark", (0, 0, -0.4), 1.5, 1.2, 1.0, segs=7, smooth=False)
p.box("rock_dark", (0.8, 0.5, 0.2), (0.9, 0.7, 0.7), rot=(0.2, 0.1, 0.6), bevel=0.1)
for x, y, h, r, lean, turn in ((0, 0, 3.4, 0.38, 0.0, 0.0), (0.45, 0.1, 2.3, 0.28, 0.3, 0.4), (-0.4, 0.2, 2.6, 0.27, -0.25, 1.1),
                               (0.1, -0.5, 1.8, 0.24, 0.28, -1.4), (-0.2, 0.55, 1.7, 0.2, -0.3, 1.8)):
    rot = (0.0, lean, turn)
    p.cyl("neon_teal", (x, y, 0.4), r, r * 0.8, h * 0.72, segs=6, rot=rot, smooth=False)
    top = (x + math.sin(lean) * math.cos(turn) * h * 0.72, y + math.sin(lean) * math.sin(turn) * h * 0.72, 0.4 + math.cos(lean) * h * 0.72)
    p.cyl("sapphire_glow", top, r * 0.8, 0.02, h * 0.28, segs=6, rot=rot, smooth=False)
for k in range(6):
    a = 2 * math.pi * k / 6
    pts = [(math.sin(a) * r, math.cos(a) * r, z) for r, z in ((1.05, 0.4), (1.3, 1.5), (1.05, 2.8), (0.45, 3.7))]
    for q0, q1 in zip(pts[:-1], pts[1:]):
        p.beam("iron", q0, q1, 0.09, 0.09)
for z, r in ((0.6, 1.1), (1.5, 1.3), (2.8, 1.05), (3.7, 0.45)):
    p.torus_ring("brass", (0, 0, z), r, 0.05, segs=18, tube_segs=4)
p.finish(1600)

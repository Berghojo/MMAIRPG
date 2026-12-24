"""Praeparatekuppel (Wissenschaftsbezirk): glass bell over a glowing exotic plant with brass feed pipes."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("specimen_dome")
p.cyl("ashlar_dark", (0, 0, -0.3), 1.9, 1.8, 0.8, segs=16)
p.cyl("brass", (0, 0, 0.5), 1.6, 1.6, 0.25, segs=16)
for k in range(10):
    a = 2 * math.pi * k / 10
    pts = [(math.sin(a) * r, -math.cos(a) * r, z) for r, z in ((1.5, 0.7), (1.5, 2.2), (1.2, 3.1), (0.6, 3.7), (0.0, 3.85))]
    for q0, q1 in zip(pts[:-1], pts[1:]):
        p.beam("brass", q0, q1, 0.06, 0.06)
for z, r in ((1.5, 1.5), (2.2, 1.5), (3.1, 1.2)):
    p.torus_ring("brass", (0, 0, z), r, 0.035, segs=20, tube_segs=4)
p.cyl("brass", (0, 0, 3.8), 0.18, 0.05, 0.6, segs=8)
p.dome("foliage", (0, 0, 0.75), 1.2, 0.35, segs=12, rings=3)
for k in range(6):
    a = 2 * math.pi * k / 6 + 0.3
    bend = [(0, 0, 0.8), (math.sin(a) * 0.3, math.cos(a) * 0.3, 1.5), (math.sin(a) * 0.75, math.cos(a) * 0.75, 1.9 + 0.12 * (k % 3))]
    for q0, q1 in zip(bend[:-1], bend[1:]):
        p.beam("foliage", q0, q1, 0.08, 0.14)
    p.cone("neon_teal" if k % 2 else "sapphire_glow", bend[-1], 0.18, 0.4, segs=8)
p.cyl("foliage", (0, 0, 0.8), 0.12, 0.07, 1.6, segs=8)
p.lathe("neon_teal", (0, 0, 2.3), [(0.08, 0.0), (0.34, 0.25), (0.42, 0.55), (0.2, 0.75)], segs=10)
p.pipe("copper", [(1.7, 0.3, -0.05), (2.2, 0.3, -0.05), (2.2, 0.3, 1.3), (1.5, 0.3, 1.3)], 0.08)
p.box("brass", (0, -1.75, 0.65), (0.9, 0.06, 0.35), rot=(-0.35, 0, 0))
p.finish(1900)

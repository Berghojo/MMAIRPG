"""Stadtbrunnen: three-tier Baroque plaza fountain with molded stone basin, visible water and brass spouts."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("fountain")
p.cyl("ashlar_dark", (0, 0, -0.20), 4.20, 4.16, 0.36, segs=16, smooth=False)
p.lathe("ashlar", (0, 0, 0.16), [
    (3.92, 0.0), (3.86, 0.12), (3.76, 0.56), (4.00, 0.62), (4.02, 0.74),
    (3.54, 0.74), (3.50, 0.60), (3.44, 0.20), (0.0, 0.20),
], segs=16, smooth=False)
p.cyl("water", (0, 0, 0.74), 3.50, 3.50, 0.04, segs=16)

for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar_dark", (ca * 3.84, sa * 3.84, 0.56), (0.52, 0.52, 0.78), rot=(0, 0, a), bevel=0.04)
    p.cyl("brass", (ca * 3.84, sa * 3.84, 0.94), 0.16, 0.12, 0.14, segs=8)
    p.dome("brass", (ca * 3.84, sa * 3.84, 1.08), 0.12, 0.14, segs=8, rings=3)

p.lathe("ashlar_dark", (0, 0, 0.34), [
    (1.18, 0.0), (1.12, 0.36), (0.90, 0.56), (0.76, 0.80), (0.64, 1.56), (0.86, 1.88), (0.86, 2.00),
], segs=16)
p.cyl("brass", (0, 0, 1.12), 0.78, 0.78, 0.10, segs=16)
p.cyl("brass", (0, 0, 2.18), 0.90, 0.90, 0.10, segs=16)

for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("ashlar", (ca * 1.10, sa * 1.10, 0.68), (ca * 0.72, sa * 0.72, 2.12), 0.24, 0.30)
    p.pipe("brass", [
        (ca * 0.62, sa * 0.62, 1.55),
        (ca * 1.06, sa * 1.06, 1.62),
        (ca * 1.24, sa * 1.24, 1.46),
    ], 0.065)
    p.cyl("water", (ca * 1.38, sa * 1.38, 0.76), 0.05, 0.04, 0.72, segs=6, rot=(sa * 0.18, -ca * 0.18, 0))

p.lathe("copper", (0, 0, 2.26), [
    (0.68, 0.0), (1.30, 0.16), (1.68, 0.36), (1.72, 0.44), (1.54, 0.44), (1.42, 0.28), (0.0, 0.20),
], segs=20)
p.torus_ring("brass", (0, 0, 2.68), 1.66, 0.055, segs=20, tube_segs=6)
p.cyl("water", (0, 0, 2.62), 1.48, 1.48, 0.04, segs=18)

p.lathe("brass", (0, 0, 2.64), [
    (0.46, 0.0), (0.36, 0.18), (0.28, 0.56), (0.44, 0.74), (0.76, 0.90),
    (0.78, 0.96), (0.64, 0.96), (0.50, 0.80), (0.22, 0.80), (0.16, 1.14), (0.04, 1.42), (0.0, 1.48),
], segs=16)
p.cyl("water", (0, 0, 3.54), 0.64, 0.64, 0.03, segs=14)
p.finish(3600)

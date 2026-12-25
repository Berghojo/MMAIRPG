"""Hafenpoller: cast-iron mooring bollards with coiled hemp hawser, framed dock crates and hooped oak barrel."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("dock_bollard_cluster")
for bx in (-1.08, 1.08):
    p.cyl("ashlar_dark", (bx, 0.0, -0.20), 0.40, 0.38, 0.22, segs=8, smooth=False)
    p.cyl("iron", (bx, 0.0, 0.02), 0.36, 0.34, 0.08, segs=10)
    p.lathe("iron", (bx, 0.0, 0.10), [
        (0.28, 0.0), (0.24, 0.14), (0.21, 0.52), (0.29, 0.58),
        (0.32, 0.66), (0.28, 0.74), (0.14, 0.78), (0.0, 0.78),
    ], segs=12)
    p.beam("iron", (bx - 0.34, 0.0, 0.50), (bx + 0.34, 0.0, 0.50), 0.075, 0.075)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        p.cyl("brass", (bx + math.cos(a) * 0.30, math.sin(a) * 0.30, 0.09), 0.03, 0.03, 0.04, segs=6)

for k in range(4):
    p.torus_ring("field", (-1.08, 0.0, 0.16 + k * 0.082), 0.27 + (k % 2) * 0.015, 0.044, segs=16, tube_segs=5)
p.torus_ring("field", (-0.52, -0.14, 0.05), 0.24, 0.042, segs=14, tube_segs=5)
p.torus_ring("field", (-0.52, -0.14, 0.12), 0.16, 0.038, segs=12, tube_segs=5)

p.crate((-0.06, 0.80, 0.36), (1.16, 0.84, 0.72), planks="planks_dark", frame="timber")
p.crate((-0.14, 0.78, 1.00), (0.86, 0.66, 0.56), rot=(0, 0, 0.14), planks="planks", frame="timber")
p.barrel((0.86, 0.92, 0.0), radius=0.35, height=0.92)
p.finish(2200)

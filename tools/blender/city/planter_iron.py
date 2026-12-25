"""Eisenpflanzkuebel: riveted cast-iron Victorian street planter with brass guard rails and ferns."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("planter_iron")
for sx in (-0.82, 0.82):
    for sy in (-0.46, 0.46):
        p.box("iron", (sx, sy, 0.07), (0.16, 0.16, 0.14))
        p.box("iron", (sx, sy, 0.44), (0.12, 0.12, 0.62))
        p.cyl("brass", (sx, sy, 0.78), 0.055, 0.025, 0.12, segs=8)

p.box("iron", (0.0, 0.0, 0.44), (1.68, 0.98, 0.58))
for kx in (-0.54, 0.0, 0.54):
    for sy in (-0.50, 0.50):
        p.box("iron", (kx, sy, 0.44), (0.08, 0.04, 0.54))
        p.cyl("brass", (kx, sy + (0.025 if sy > 0 else -0.025), 0.64), 0.028, 0.028, 0.025, segs=6, rot=(math.pi / 2, 0, 0))
        p.cyl("brass", (kx, sy + (0.025 if sy > 0 else -0.025), 0.24), 0.028, 0.028, 0.025, segs=6, rot=(math.pi / 2, 0, 0))
p.box("iron", (0.0, 0.0, 0.74), (1.80, 1.10, 0.07))
for sy in (-0.50, 0.50):
    p.beam("brass", (-0.82, sy, 0.84), (0.82, sy, 0.84), 0.032, 0.032)
for sx in (-0.82, 0.82):
    p.beam("brass", (sx, -0.50, 0.84), (sx, 0.50, 0.84), 0.032, 0.032)
p.box("dirt", (0.0, 0.0, 0.76), (1.58, 0.88, 0.05))

for fx, fy, r, h, mat in (
    (-0.48, 0.0, 0.40, 0.62, "foliage_pine"),
    (0.0, 0.04, 0.46, 0.70, "foliage"),
    (0.48, -0.02, 0.40, 0.60, "foliage_pine"),
    (-0.24, -0.22, 0.30, 0.42, "foliage"),
    (0.26, 0.22, 0.30, 0.44, "foliage_pine"),
):
    p.dome(mat, (fx, fy, 0.78), r, h, segs=7, rings=2)
p.finish(1150)

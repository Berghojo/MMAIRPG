"""Aetherkohlenbecken: forged brass tripod brazier on ashlar plinth cradling a glowing faceted aether crystal."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("aether_brazier")
p.cyl("ashlar_dark", (0, 0, -0.20), 0.96, 0.90, 0.36, segs=8, smooth=False)
p.cyl("ashlar", (0, 0, 0.16), 0.86, 0.78, 0.34, segs=8, smooth=False)
p.cyl("brass", (0, 0, 0.48), 0.80, 0.76, 0.07, segs=8)

for k in range(3):
    a = 2.0 * math.pi * k / 3.0
    ca, sa = math.cos(a), math.sin(a)
    pts = [
        (ca * 0.72, sa * 0.72, 0.50),
        (ca * 0.56, sa * 0.56, 1.18),
        (ca * 0.40, sa * 0.40, 1.82),
        (ca * 0.66, sa * 0.66, 2.26),
    ]
    for q0, q1 in zip(pts[:-1], pts[1:]):
        p.beam("brass", q0, q1, 0.10, 0.10)
    p.box("iron", (ca * 0.72, sa * 0.72, 0.58), (0.18, 0.18, 0.16), rot=(0, 0, a))
    p.beam("iron", (ca * 0.40, sa * 0.40, 1.82), (0.0, 0.0, 1.48), 0.06, 0.06)

p.torus_ring("iron", (0, 0, 1.18), 0.56, 0.045, segs=18, tube_segs=5)
p.torus_ring("brass", (0, 0, 1.82), 0.42, 0.042, segs=18, tube_segs=5)
p.cyl("brass", (0, 0, 1.38), 0.12, 0.08, 0.24, segs=8)

p.lathe("iron", (0, 0, 1.96), [
    (0.0, 0.0), (0.44, 0.04), (0.64, 0.18), (0.84, 0.44),
    (0.86, 0.50), (0.72, 0.50), (0.56, 0.26), (0.0, 0.20),
], segs=12, smooth=False)
p.torus_ring("brass", (0, 0, 2.46), 0.82, 0.045, segs=18, tube_segs=5)

crystals = (
    (0.0, 0.0, 0.30, 0.96, 0.0, 0.0),
    (0.24, 0.12, 0.17, 0.66, 0.26, 0.4),
    (-0.22, 0.16, 0.16, 0.62, -0.24, 1.1),
    (0.04, -0.25, 0.16, 0.58, 0.22, -1.5),
    (-0.18, -0.18, 0.14, 0.50, -0.26, -0.7),
)
for cx, cy, r, h, lean, turn in crystals:
    rot = (0.0, lean, turn)
    p.cyl("reactor", (cx, cy, 2.24), r, r * 0.78, h * 0.68, segs=6, rot=rot, smooth=False)
    top = (cx + math.sin(lean) * math.cos(turn) * h * 0.68,
           cy + math.sin(lean) * math.sin(turn) * h * 0.68,
           2.24 + math.cos(lean) * h * 0.68)
    p.cyl("sapphire_glow", top, r * 0.78, 0.02, h * 0.32, segs=6, rot=rot, smooth=False)

for k in range(6):
    a = k * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (ca * 0.78, sa * 0.78, 2.46), (ca * 0.58, sa * 0.58, 2.98), 0.038, 0.038)
p.torus_ring("brass", (0, 0, 2.98), 0.58, 0.028, segs=18, tube_segs=4)
p.finish(1800)

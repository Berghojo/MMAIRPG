"""Kanonenofen: Victorian cast-iron potbelly parlor stove with footed hearth, glowing grate, brass trim and flue."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_stove")
p.cyl("ashlar_dark", (0.0, 0.0, 0.0), 0.46, 0.44, 0.06, segs=8, smooth=False)
for k in range(4):
    a = k * math.pi / 2 + math.pi / 4
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron", (ca * 0.36, sa * 0.36, 0.05), (ca * 0.24, sa * 0.24, 0.22), 0.07, 0.07)

prof = [
    (0.0, 0.18),
    (0.32, 0.18),
    (0.34, 0.28),
    (0.27, 0.36),
    (0.36, 0.58),
    (0.37, 0.74),
    (0.30, 0.94),
    (0.28, 1.06),
    (0.22, 1.16),
    (0.0, 1.18),
]
p.lathe("iron", (0.0, 0.0, 0.0), prof, segs=12)
for z, r in ((0.28, 0.35), (0.64, 0.38), (0.98, 0.30), (1.13, 0.24)):
    p.torus_ring("brass", (0.0, 0.0, z), r, 0.018, segs=12, tube_segs=4)

p.box("iron", (0.0, -0.35, 0.62), (0.28, 0.07, 0.28))
p.box("lava", (0.0, -0.382, 0.62), (0.18, 0.018, 0.16))
for dx in (-0.05, 0.0, 0.05):
    p.box("iron", (dx, -0.39, 0.62), (0.018, 0.016, 0.18))
p.box("brass", (0.13, -0.39, 0.62), (0.028, 0.03, 0.06))
p.box("iron", (0.0, -0.33, 0.26), (0.24, 0.06, 0.10))
p.box("brass", (0.0, -0.365, 0.26), (0.08, 0.025, 0.024))

p.cyl("iron", (0.0, 0.08, 1.14), 0.10, 0.095, 0.46, segs=10)
p.torus_ring("brass", (0.0, 0.08, 1.24), 0.105, 0.016, segs=10, tube_segs=4)
p.torus_ring("brass", (0.0, 0.08, 1.56), 0.105, 0.016, segs=10, tube_segs=4)
p.finish(1050, glb_rel="furniture/stove.glb")

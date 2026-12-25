"""Aushangtafel: timber town notice board with stone footings, pitched copper hood, lantern and parchment flyers."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("notice_board")
for sx in (-1, 1):
    x = sx * 1.12
    p.box("ashlar_dark", (x, 0.0, 0.05), (0.30, 0.30, 0.50))
    p.box("ashlar", (x, 0.0, 0.34), (0.24, 0.24, 0.10))
    p.box("timber", (x, 0.0, 1.44), (0.16, 0.16, 2.16))
    p.box("iron", (x, 0.0, 0.42), (0.19, 0.19, 0.06))
    p.box("iron", (x, 0.0, 2.40), (0.19, 0.19, 0.06))
    p.beam("timber", (x, 0.0, 0.72), (sx * 0.72, 0.0, 1.04), 0.09, 0.09)
    p.beam("timber", (x, 0.0, 2.08), (sx * 0.76, 0.0, 2.44), 0.08, 0.08)

p.box("planks_dark", (0.0, 0.0, 1.72), (2.12, 0.10, 1.32))
p.box("timber", (0.0, 0.0, 1.04), (2.22, 0.16, 0.10))
p.box("timber", (0.0, 0.0, 2.40), (2.22, 0.16, 0.10))
p.box("brass", (0.0, 0.0, 2.46), (2.18, 0.18, 0.04))

flyers = (
    (-0.72, 1.96, 0.36, 0.42, 0.06, "plaster_cream"),
    (-0.18, 1.88, 0.40, 0.46, -0.04, "plaster_ochre"),
    (0.46, 1.98, 0.38, 0.40, 0.05, "plaster_cream"),
    (0.84, 1.72, 0.26, 0.34, -0.07, "plaster_ochre"),
    (-0.62, 1.40, 0.42, 0.36, -0.05, "plaster_ochre"),
    (0.06, 1.38, 0.34, 0.42, 0.04, "plaster_cream"),
    (0.56, 1.42, 0.32, 0.34, -0.03, "plaster_cream"),
)
for sy in (-1, 1):
    for fx, fz, fw, fh, rot, mat in flyers:
        p.box(mat, (fx, sy * 0.062, fz), (fw, 0.014, fh), rot=(0, rot, 0))
        p.cyl("fabric_red", (fx, sy * 0.072, fz + fh * 0.36), 0.025, 0.025, 0.012, segs=6, rot=(1.5708, 0, 0))

for sy in (-1, 1):
    p.quad_block("copper", [(-1.34, sy * 0.38, 2.44), (1.34, sy * 0.38, 2.44), (1.34, 0.0, 2.74), (-1.34, 0.0, 2.74)], 0.05)
p.beam("brass", (-1.36, 0.0, 2.79), (1.36, 0.0, 2.79), 0.07, 0.07)
p.box("timber", (0.0, 0.0, 2.52), (2.40, 0.30, 0.08))

p.beam("iron", (1.12, -0.08, 2.34), (1.12, -0.34, 2.34), 0.035, 0.035)
p.hanging_lantern((1.12, -0.34, 2.08), scale=0.46)
p.finish(1500)

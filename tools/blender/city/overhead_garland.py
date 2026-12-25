"""Lichtergirlande: catenary street garland with wall brackets, triangular bunting pennants and hanging lanterns."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("overhead_garland")
HALF_SPAN = 4.60
Z_END = 5.96
SAG = 0.72
SEGS = 14


def cable_z(x):
    u = x / HALF_SPAN
    return Z_END - SAG * (1.0 - u * u)


pts = [(-HALF_SPAN + 2.0 * HALF_SPAN * k / SEGS, 0.0, cable_z(-HALF_SPAN + 2.0 * HALF_SPAN * k / SEGS)) for k in range(SEGS + 1)]
for a, b in zip(pts[:-1], pts[1:]):
    p.beam("iron", a, b, 0.042, 0.042)

for sx in (-1, 1):
    p.box("iron", (sx * HALF_SPAN, 0.0, Z_END), (0.12, 0.14, 0.24))
    p.cyl("brass", (sx * (HALF_SPAN - 0.08), 0.0, Z_END), 0.06, 0.06, 0.08, segs=8)

bunting_mats = ("fabric_red", "fabric_blue", "fabric_green", "fabric_cream")
for k in range(-6, 7):
    x = k * 0.68
    z = cable_z(x)
    if k % 3 == 0:
        p.beam("brass", (x, 0.0, z), (x, 0.0, z - 0.18), 0.024, 0.024)
        p.hanging_lantern((x, 0.0, z - 0.34), scale=0.68)
    else:
        mat = bunting_mats[abs(k) % len(bunting_mats)]
        p.quad_sheet(mat, (x - 0.18, 0.0, z - 0.02), (x + 0.18, 0.0, z - 0.02),
                     (x + 0.02, 0.02, z - 0.42), (x - 0.02, 0.02, z - 0.42))
        p.cyl("brass", (x, 0.0, z), 0.032, 0.032, 0.04, segs=6)

p.finish(1600)

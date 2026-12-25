"""Marktstandgruppe: twin timber market stalls with striped awnings, brass lanterns, wares, crate and oak barrel."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("market_stall_cluster")
for ox, canopy in ((-1.32, "fabric_red"), (1.32, "fabric_blue")):
    for px in (-1.04, 1.04):
        for py in (-0.70, 0.70):
            h = 2.34 if py < 0 else 2.60
            p.box("timber", (ox + px, py, h / 2), (0.11, 0.11, h))
        p.beam("timber", (ox + px, -0.70, 2.02), (ox + px, -0.35, 2.38), 0.06, 0.06)
        p.beam("timber", (ox + px, 0.70, 2.26), (ox + px, 0.35, 2.58), 0.06, 0.06)
    p.box("planks_dark", (ox, 0.0, 0.44), (2.08, 1.30, 0.84))
    p.box("timber", (ox, -0.04, 0.90), (2.22, 1.48, 0.09))
    for k in range(-2, 3):
        p.box("timber", (ox + k * 0.48, -0.66, 0.44), (0.07, 0.05, 0.84))
    p.quad_block(canopy, [
        (ox - 1.24, -1.00, 2.28), (ox + 1.24, -1.00, 2.28),
        (ox + 1.24, 0.96, 2.66), (ox - 1.24, 0.96, 2.66),
    ], 0.06)
    for k in range(6):
        x0 = ox - 1.22 + k * (2.44 / 6)
        x1 = x0 + (2.44 / 6)
        mat = "fabric_cream" if k % 2 else canopy
        p.quad_sheet(mat, (x0, -1.01, 2.30), (x1, -1.01, 2.30), (x1 - 0.03, -1.02, 2.04), (x0 + 0.03, -1.02, 2.04))
    p.hanging_lantern((ox, -0.68, 2.16), scale=0.45, cap="brass")

    for bx, mat in ((-0.66, "foliage"), (0.0, "fabric_cream"), (0.66, "foliage_blossom")):
        p.box("timber", (ox + bx, -0.14, 1.04), (0.50, 0.56, 0.18))
        p.dome(mat, (ox + bx, -0.14, 1.12), 0.22, 0.18, segs=6, rings=2)
    p.cyl("brass", (ox - 0.56, 0.34, 0.94), 0.14, 0.10, 0.32, segs=8)
    p.cyl("brass", (ox + 0.52, 0.36, 0.94), 0.16, 0.12, 0.28, segs=8)

p.crate((0.0, 0.26, 0.34), (0.54, 0.62, 0.68), planks="timber", frame="planks_dark")
p.barrel((0.0, -0.74, 0.0), radius=0.30, height=0.78, hoops="brass")
p.finish(2200)

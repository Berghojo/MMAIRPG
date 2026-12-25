"""Marktstand: classic pitched-roof wooden market stall with striped awning, scalloped valance, lantern and wares."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("stall")
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("timber", (sx * 1.28, sy * 0.78, 1.28), (0.12, 0.12, 2.56))
        p.beam("timber", (sx * 1.28, sy * 0.78, 2.02), (sx * 0.90, sy * 0.78, 2.42), 0.07, 0.07)
    p.beam("timber", (sx * 1.28, -0.78, 2.40), (sx * 1.28, 0.0, 3.04), 0.08, 0.08)
    p.beam("timber", (sx * 1.28, 0.78, 2.40), (sx * 1.28, 0.0, 3.04), 0.08, 0.08)

p.box("timber", (0.0, 0.0, 0.90), (2.78, 1.72, 0.09))
p.box("planks_dark", (0.0, 0.0, 0.28), (2.56, 1.48, 0.07))
p.box("planks_dark", (0.0, -0.76, 0.54), (2.54, 0.07, 0.68))
for k in range(-2, 3):
    p.box("timber", (k * 0.60, -0.79, 0.54), (0.07, 0.04, 0.72))

for sy in (-1, 1):
    p.quad_block("fabric_red", [
        (-1.66, sy * 1.22, 2.28), (1.66, sy * 1.22, 2.28),
        (1.66, 0.0, 3.06), (-1.66, 0.0, 3.06),
    ], 0.05)
    for k in range(8):
        x0 = -1.64 + k * (3.28 / 8)
        x1 = x0 + (3.28 / 8)
        mat = "fabric_cream" if k % 2 else "fabric_red"
        p.quad_sheet(mat, (x0, sy * 1.23, 2.30), (x1, sy * 1.23, 2.30),
                     (x1 - 0.03, sy * 1.24, 2.00), (x0 + 0.03, sy * 1.24, 2.00))

p.beam("timber", (-1.68, 0.0, 3.08), (1.68, 0.0, 3.08), 0.09, 0.09)
p.hanging_lantern((0.0, -0.76, 2.24), scale=0.52, cap="brass")

wares = (
    (-0.92, -0.18, "foliage"),
    (-0.30, -0.18, "foliage_blossom"),
    (0.32, -0.18, "fabric_cream"),
    (0.94, -0.18, "fabric_red"),
)
for wx, wy, mat in wares:
    p.box("timber", (wx, wy, 1.04), (0.52, 0.56, 0.18))
    p.dome(mat, (wx, wy, 1.12), 0.22, 0.18, segs=6, rings=2)

for k, (cx, mat) in enumerate(((-0.75, "fabric_cream"), (-0.42, "foliage"), (-0.10, "fabric_red"))):
    p.cyl(mat, (cx, 0.42, 1.06), 0.11, 0.11, 0.62, segs=8, rot=(math.pi / 2, 0, 0))
p.cyl("brass", (0.58, 0.36, 0.94), 0.15, 0.11, 0.36, segs=8)
p.cyl("brass", (0.94, 0.34, 0.94), 0.13, 0.09, 0.30, segs=8)
p.crate((-0.72, 0.12, 0.52), (0.56, 0.54, 0.42), planks="timber", frame="planks_dark")
p.crate((0.68, 0.12, 0.52), (0.56, 0.54, 0.42), planks="planks_dark", frame="timber")
p.finish(1800)

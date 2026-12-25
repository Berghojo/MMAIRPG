"""Blumenkarren: hand-crafted wooden flower vendor cart with upright spoked wheels, striped canopy and blossoms."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("flower_cart")
for sy in (-1, 1):
    p.wheel((-0.46, sy * 0.68, 0.46), 0.43, axle="Y", spokes=8, width=0.075)
    p.box("timber", (0.76, sy * 0.46, 0.32), (0.09, 0.09, 0.64))
    p.beam("timber", (0.86, sy * 0.44, 0.72), (1.24, sy * 0.42, 0.84), 0.065, 0.065)
    p.cyl("brass", (1.24, sy * 0.42, 0.84), 0.042, 0.042, 0.05, segs=8, rot=(0, math.pi / 2, 0))
p.beam("iron", (-0.46, -0.74, 0.46), (-0.46, 0.74, 0.46), 0.065, 0.065)
p.beam("timber", (0.76, -0.46, 0.30), (0.76, 0.46, 0.30), 0.06, 0.06)

p.box("planks_dark", (0.0, 0.0, 0.62), (2.10, 1.18, 0.10))
for sy in (-1, 1):
    p.box("timber", (0.0, sy * 0.56, 0.88), (2.06, 0.08, 0.42))
    p.box("brass", (0.0, sy * 0.61, 1.07), (2.04, 0.04, 0.05))
for sx in (-1, 1):
    p.box("timber", (sx * 1.02, 0.0, 0.88), (0.08, 1.20, 0.42))
    p.box("brass", (sx * 1.06, 0.0, 1.07), (0.04, 1.24, 0.05))

for sx in (-1, 1):
    for sy in (-1, 1):
        p.cyl("timber", (sx * 0.90, sy * 0.50, 1.04), 0.048, 0.042, 1.32, segs=8)
        p.cyl("brass", (sx * 0.90, sy * 0.50, 1.06), 0.058, 0.058, 0.06, segs=8)
        p.cyl("brass", (sx * 0.90, sy * 0.50, 2.30), 0.058, 0.058, 0.06, segs=8)
        p.beam("iron", (sx * 0.90, sy * 0.50, 2.02), (sx * 0.62, sy * 0.50, 2.30), 0.032, 0.032)

p.quad_block("fabric_green", [(-1.22, -0.78, 2.26), (1.22, -0.78, 2.26), (1.22, 0.0, 2.54), (-1.22, 0.0, 2.54)], 0.05)
p.quad_block("fabric_green", [(-1.22, 0.0, 2.54), (1.22, 0.0, 2.54), (1.22, 0.78, 2.26), (-1.22, 0.78, 2.26)], 0.05)
p.beam("brass", (-1.24, 0.0, 2.59), (1.24, 0.0, 2.59), 0.055, 0.055)
for sy in (-1, 1):
    for k in range(8):
        x0 = -1.20 + k * 0.30
        x1 = x0 + 0.30
        mat = "fabric_cream" if k % 2 else "fabric_green"
        p.quad_sheet(mat, (x0, sy * 0.79, 2.28), (x1, sy * 0.79, 2.28),
                     (x1 - 0.03, sy * 0.80, 2.04), (x0 + 0.03, sy * 0.80, 2.04))

p.box("planks", (0.0, 0.0, 1.06), (1.92, 1.02, 0.06))
p.box("planks", (0.0, 0.16, 1.20), (1.84, 0.44, 0.14))

blooms = (
    (-0.72, -0.22, 1.12, "fabric_red"),
    (-0.24, -0.22, 1.12, "foliage_blossom"),
    (0.24, -0.22, 1.12, "fabric_blue"),
    (0.72, -0.22, 1.12, "amber_window"),
    (-0.68, 0.18, 1.28, "foliage_blossom"),
    (-0.20, 0.18, 1.28, "fabric_red"),
    (0.28, 0.18, 1.28, "amber_window"),
    (0.72, 0.18, 1.28, "fabric_blue"),
)
for bx, by, bz, mat in blooms:
    p.box("timber", (bx, by, bz + 0.05), (0.42, 0.36, 0.12))
    p.box("dirt", (bx, by, bz + 0.10), (0.36, 0.30, 0.04))
    p.foliage_tuft((bx, by, bz + 0.12), 0.19, 0.18, mat="foliage", segs=6)
    for dx, dy, dz in ((-0.07, -0.04, 0.25), (0.07, 0.05, 0.27)):
        p.dome(mat, (bx + dx, by + dy, bz + dz), 0.095, 0.085, segs=5, rings=2)

p.hanging_lantern((-0.90, -0.62, 2.02), scale=0.45)
p.finish(2500)

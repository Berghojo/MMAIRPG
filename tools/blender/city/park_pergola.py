"""Parkpergola: timber garden pergola on ashlar plinths with knee braces, notched lattice and climbing vines."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("park_pergola")
for sy in (-2.40, 0.0, 2.40):
    for sx in (-1.80, 1.80):
        p.box("ashlar_dark", (sx, sy, 0.02), (0.56, 0.56, 0.44))
        p.box("ashlar", (sx, sy, 0.38), (0.46, 0.46, 0.32))
        p.box("brass", (sx, sy, 0.56), (0.48, 0.48, 0.05))
        p.box("timber", (sx, sy, 1.92), (0.24, 0.24, 2.72))
        p.box("timber", (sx, sy, 3.16), (0.34, 0.34, 0.12))
        in_x = -1 if sx > 0 else 1
        p.beam("timber", (sx, sy, 2.52), (sx + in_x * 0.68, sy, 3.24), 0.11, 0.11)
        if sy < 2.0:
            p.beam("timber", (sx, sy, 2.58), (sx, sy + 0.62, 3.24), 0.10, 0.10)
        if sy > -2.0:
            p.beam("timber", (sx, sy, 2.58), (sx, sy - 0.62, 3.24), 0.10, 0.10)

for sx in (-1.80, 1.80):
    p.box("timber", (sx, 0.0, 3.28), (0.20, 5.64, 0.22))
    p.box("brass", (sx, 0.0, 3.40), (0.22, 5.66, 0.04))

for sy in (-2.40, -1.20, 0.0, 1.20, 2.40):
    p.box("planks_dark", (0.0, sy, 3.44), (4.48, 0.14, 0.16))

for sx in (-1.40, -0.70, 0.0, 0.70, 1.40):
    p.box("planks", (sx, 0.0, 3.56), (0.09, 5.56, 0.09))

vines = (
    (-1.68, -2.10, 3.56, 0.72, 0.42, "foliage"),
    (-0.92, -1.42, 3.56, 0.66, 0.36, "foliage_blossom"),
    (-1.55, -0.42, 3.56, 0.68, 0.38, "foliage"),
    (1.56, -1.60, 3.56, 0.64, 0.36, "foliage"),
    (0.84, -0.62, 3.56, 0.62, 0.34, "foliage_blossom"),
    (1.64, 0.96, 3.56, 0.74, 0.40, "foliage"),
    (0.68, 1.92, 3.56, 0.68, 0.38, "foliage_blossom"),
    (-0.78, 1.68, 3.56, 0.64, 0.36, "foliage"),
    (-1.72, 2.15, 3.56, 0.60, 0.36, "foliage"),
    (-1.78, -2.26, 2.42, 0.34, 0.42, "foliage"),
    (-1.78, -2.26, 1.54, 0.28, 0.36, "foliage_blossom"),
    (1.78, 2.26, 2.48, 0.34, 0.40, "foliage"),
    (1.78, 2.26, 1.62, 0.28, 0.34, "foliage_blossom"),
)
for vx, vy, vz, vr, vh, mat in vines:
    p.foliage_tuft((vx, vy, vz), vr, vh, mat=mat, segs=6)

p.finish(2200)

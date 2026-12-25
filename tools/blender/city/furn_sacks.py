"""Saecke: clustered woven burlap grain and flour sacks cinched with twine collars."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_sacks")


def standing_sack(mat, x, y, z, r, h):
    prof = [
        (0.0, 0.0),
        (r * 0.86, 0.0),
        (r * 1.05, h * 0.22),
        (r * 1.00, h * 0.50),
        (r * 0.80, h * 0.74),
        (r * 0.40, h * 0.85),
        (r * 0.58, h * 0.96),
        (r * 0.44, h),
        (0.0, h * 0.92),
    ]
    p.lathe(mat, (x, y, z), prof, segs=12)
    p.torus_ring("timber", (x, y, z + h * 0.84), r * 0.43, 0.024, segs=12, tube_segs=5)


standing_sack("fabric_cream", -0.26, 0.08, 0.0, 0.26, 0.84)
standing_sack("straw", 0.22, 0.14, 0.0, 0.25, 0.78)
standing_sack("fabric_cream", -0.02, -0.24, 0.0, 0.22, 0.66)
p.cyl("straw", (0.14, -0.26, 0.17), 0.19, 0.17, 0.54, segs=10, rot=(0.0, math.pi * 0.48, -0.45))
p.dome("straw", (0.14, -0.26, 0.17), 0.19, 0.12, segs=8, rings=2)
p.dome("straw", (0.62, -0.50, 0.18), 0.17, 0.12, segs=8, rings=2)
p.finish(1000, glb_rel="furniture/sacks.glb")

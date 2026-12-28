"""Blumenkaesten: a planter on iron brackets below a window sill, one with red geraniums, one with white and blue flowers.

Origin on the sill in the middle of the window.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

LENGTH, DEPTH, HEIGHT = 1.30, 0.20, 0.19
FRONT, FOOT = -0.42, -0.10
BUSHES = ((-0.52, 0.17, 0.24), (-0.30, 0.20, 0.31), (-0.07, 0.18, 0.26), (0.16, 0.21, 0.33), (0.38, 0.18, 0.27), (0.55, 0.14, 0.21))
BLOOMS = ((-0.58, -0.07, 0.24), (-0.46, -0.10, 0.31), (-0.35, -0.02, 0.38), (-0.24, -0.11, 0.33), (-0.10, -0.06, 0.34), (0.02, -0.11, 0.28),
          (0.12, -0.03, 0.40), (0.23, -0.12, 0.36), (0.35, -0.07, 0.33), (0.46, -0.11, 0.29), (0.58, -0.06, 0.25))
TRAILS = ((-0.48, 0.20), (-0.16, 0.27), (0.20, 0.17), (0.44, 0.25))
KINDS = {"red": ("fabric_red", "fabric_red"), "white": ("fabric_cream", "fabric_blue")}

for name, petals in KINDS.items():
    p = Piece(f"window_flowers_{name}")
    centre = FRONT + DEPTH / 2
    p.box("timber", (0.0, centre, FOOT + HEIGHT / 2), (LENGTH, DEPTH, HEIGHT))
    p.box("planks", (0.0, FRONT - 0.012, FOOT + HEIGHT - 0.025), (LENGTH + 0.05, 0.03, 0.05))
    for x in (-0.45, 0.45):
        p.beam("iron", (x, -0.02, FOOT - 0.02), (x, FRONT, FOOT - 0.02), 0.03, 0.025)
        p.beam("iron", (x, -0.03, FOOT - 0.26), (x, FRONT + 0.04, FOOT - 0.03), 0.025, 0.025)
    top = FOOT + HEIGHT - 0.02
    for x, radius, height in BUSHES:
        p.foliage_tuft((x, centre, top), radius, height, segs=5)
    for number, (x, y, z) in enumerate(BLOOMS):
        size = 0.052 if number % 2 else 0.043
        at = (x, centre + y, top + z - 0.10)
        p.lathe(petals[number % 2], at, [(0.0, 0.0), (size, 0.03), (size * 0.8, 0.06), (0.0, 0.07)], segs=6, smooth=False)
    for x, drop in TRAILS:
        for lean in (-0.05, 0.05):
            p.quad_sheet("foliage", (x - 0.06, FRONT - 0.02, top), (x + 0.06, FRONT - 0.02, top), (x + 0.03 + lean, FRONT - 0.07, top - drop), (x - 0.03 + lean, FRONT - 0.07, top - drop))
    p.finish()

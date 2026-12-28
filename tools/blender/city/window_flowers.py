"""Blumenkaesten: a planter on iron brackets below a window sill, one with red geraniums, one with white and blue flowers.

Origin on the sill in the middle of the window.
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

LENGTH, DEPTH, HEIGHT = 1.30, 0.20, 0.19
FRONT, FOOT = -0.42, -0.10
BUSHES = ((-0.52, 0.17, 0.24), (-0.30, 0.20, 0.31), (-0.07, 0.18, 0.26), (0.16, 0.21, 0.33), (0.38, 0.18, 0.27), (0.55, 0.14, 0.21))
BLOOMS = ((-0.58, -0.07, 0.24), (-0.46, -0.10, 0.31), (-0.35, -0.02, 0.38), (-0.24, -0.11, 0.33), (-0.10, -0.06, 0.34), (0.02, -0.11, 0.28),
          (0.12, -0.03, 0.40), (0.23, -0.12, 0.36), (0.35, -0.07, 0.33), (0.46, -0.11, 0.29), (0.58, -0.06, 0.25))
TRAILS = ((-0.48, 0.20), (-0.16, 0.27), (0.20, 0.17), (0.44, 0.25))
LEAVES, PETALS, TRAIL_LEAVES = 22, 5, 7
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
    for number, (x, radius, height) in enumerate(BUSHES):
        p.dome("foliage", (x, centre, top - 0.02), radius * 0.62, height * 0.62, segs=5, rings=2)
        for k in range(LEAVES):
            up = 0.12 + 0.88 * (k + 0.5) / LEAVES
            ring = math.sqrt(1.0 - up * up)
            turn = k * fk.GOLDEN_ANGLE + number
            out = (math.cos(turn) * ring, math.sin(turn) * ring * 0.72, up)
            at = (x + out[0] * radius * 0.55, centre + out[1] * radius * 0.55, top + out[2] * height * 0.58)
            fk.blade(p, "foliage", at, (out[0] + 0.5 * math.cos(turn + 1.3), out[1] - 0.15, out[2] * 0.5 + 0.1), (out[0], out[1], out[2] + 0.4), 0.115 + 0.012 * (k % 3), 0.40)
    for number, (x, y, z) in enumerate(BLOOMS):
        size = 0.074 if number % 2 else 0.062
        at = (x, centre + y - 0.03, top + z - 0.05)
        for k in range(PETALS):
            turn = k * math.tau / PETALS + number
            fk.blade(p, petals[number % 2], at, (math.cos(turn), math.sin(turn) * 0.7 - 0.35, math.sin(turn) * 0.7 + 0.35), (0.0, -0.8, 0.6), size, 0.52)
        fk.blade(p, "brass", (at[0] - 0.012, at[1] - 0.016, at[2]), (1.0, 0.0, 0.0), (0.0, -0.8, 0.6), 0.026, 0.5)
    for number, (x, drop) in enumerate(TRAILS):
        for k in range(TRAIL_LEAVES):
            down = drop * (k + 0.3) / TRAIL_LEAVES
            side = 1.0 if (k + number) % 2 else -1.0
            fk.blade(p, "foliage", (x + 0.02 * math.sin(k * 1.7), FRONT - 0.03, top - down), (side * 0.8, -0.25, -0.75), (0.0, -1.0, 0.25), 0.105 - 0.006 * k, 0.42)
    p.finish()

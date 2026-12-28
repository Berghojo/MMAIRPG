"""Fensterlaeden: a pair of louvred shutters folded back beside a window, in green, blue and red.

Origin on the sill in the middle of the window; the leaves stand clear of the 0.12 m stone frame of a 1.24 m opening.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

INNER, WIDTH, HEIGHT = 0.77, 0.47, 1.74
STILE, FACE, BACK = 0.065, -0.105, -0.045
SLATS = ((0.09, 0.78, 6), (0.88, 1.62, 6))


def board(p, material, x0, x1, z0, z1, front, back):
    p.box(material, ((x0 + x1) / 2, (front + back) / 2, (z0 + z1) / 2), (x1 - x0, back - front, z1 - z0))


for colour in ("green", "blue", "red"):
    wood = f"boards_{colour}"
    p = Piece(f"window_shutters_{colour}")
    for side in (-1, 1):
        middle = side * (INNER + WIDTH / 2)
        for edge in (-1, 1):
            at = middle + edge * (WIDTH - STILE) / 2
            board(p, wood, at - STILE / 2, at + STILE / 2, 0.0, HEIGHT, FACE, BACK)
        for low, high in ((0.0, 0.09), (0.78, 0.88), (1.62, HEIGHT)):
            half = WIDTH / 2 - STILE
            board(p, wood, middle - half, middle + half, low, high, FACE, BACK)
        for low, high, count in SLATS:
            step = (high - low) / count
            half = WIDTH / 2 - STILE
            for k in range(count):
                z = low + k * step
                p.quad_sheet(wood, (middle - half, FACE + 0.012, z), (middle + half, FACE + 0.012, z), (middle + half, BACK, z + step * 1.25), (middle - half, BACK, z + step * 1.25))
        for z in (0.24, 1.44):
            ends = sorted((side * (INNER - 0.05), side * (INNER + 0.24)))
            board(p, "iron", ends[0], ends[1], z - 0.018, z + 0.018, FACE - 0.012, FACE)
    p.finish()

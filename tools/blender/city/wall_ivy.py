"""Efeu: ivy that creeps over the coping of a wall and hangs down its face. Origin on the wall's top edge, front towards -Y."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

COPING_EDGE = -0.13
STRANDS = (
    (-1.62, 0.75, -0.10), (-1.42, 1.35, 0.08), (-1.20, 2.05, -0.06), (-0.98, 1.60, 0.12), (-0.76, 2.70, 0.05), (-0.55, 2.25, -0.12),
    (-0.34, 3.05, 0.07), (-0.12, 2.55, -0.05), (0.10, 1.90, 0.10), (0.30, 2.35, -0.09), (0.52, 1.45, 0.06), (0.74, 1.75, 0.13),
    (0.95, 1.10, -0.08), (1.16, 1.50, 0.05), (1.38, 0.90, 0.10), (1.58, 0.55, -0.05),
)
LEAF_STEP = 0.135
COVER_DEPTH = 0.86
COVER_ROWS = 7

p = Dressed("wall_ivy")


def on_strand(number, down):
    x, _, sway = STRANDS[number]
    return x + sway * math.sin(down * 1.7), COPING_EDGE - 0.02 + 0.03 * math.cos(down * 2.3 + number), 0.02 - down


p.cloth("foliage", [[(x + sway * math.sin(length * COVER_DEPTH * row / COVER_ROWS * 1.7), COPING_EDGE + 0.05 - 0.05 * (number % 2), 0.0 - length * COVER_DEPTH * row / COVER_ROWS)
                     for number, (x, length, sway) in enumerate(STRANDS)] for row in range(COVER_ROWS + 1)])

for number, (x, length, sway) in enumerate(STRANDS):
    p.tube("bark", [(x, 0.34, 0.03), (x, 0.05, 0.05)] + [on_strand(number, length * k / 8) for k in range(9)], 0.012, sides=5)
    for k in range(int(length / LEAF_STEP) + 1):
        down = k * LEAF_STEP
        px, py, pz = on_strand(number, down)
        size = 0.25 - 0.09 * down / length
        for side in (-1, 1):
            lean = side * (0.28 + 0.12 * math.sin(k * 1.9 + number))
            p.leaf("foliage", (px + side * size * 0.33, py - 0.02 - 0.02 * ((k + number) % 3), pz + 0.05 - 0.045 * side), (lean, -0.42, -0.85), size, size * 0.92)
for k in range(24):
    x = -1.62 + k * 0.141
    for row, y in enumerate((0.26, 0.10, -0.06)):
        turn = k * 2.4 + row * 1.3
        p.leaf("foliage", (x + 0.05 * (row % 2), y, 0.05 + 0.015 * (k % 3)), (math.cos(turn), 0.6 * math.sin(turn) - 0.4, 0.22), 0.21, 0.18)
p.finish()

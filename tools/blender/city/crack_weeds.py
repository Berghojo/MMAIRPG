"""Unkraut in der Fuge am Mauerfuss: tufts of grass, two dandelions and a cushion of moss along a wall behind it."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
from foliage_kit import blade  # noqa: E402
from mathutils import Vector  # noqa: E402

p = Piece("crack_weeds")
TUFTS = ((-0.82, 0.30, 0.20, 9), (-0.46, 0.34, 0.13, 6), (-0.10, 0.31, 0.27, 11), (0.28, 0.35, 0.15, 7), (0.63, 0.30, 0.22, 9), (0.95, 0.34, 0.12, 5))
for n, (x, y, height, count) in enumerate(TUFTS):
    for k in range(count):
        turn = k * 2.399963 + n
        lean = 0.35 + 0.35 * ((k * 0.618) % 1.0)
        way = Vector((math.cos(turn) * lean, math.sin(turn) * lean - 0.12, 1.0))
        blade(p, "foliage" if (k + n) % 4 else "foliage_soot", (x + math.cos(turn) * 0.03, y + math.sin(turn) * 0.02, 0.0), way,
              (math.cos(turn), math.sin(turn), 0.3), height * (0.7 + 0.3 * ((k * 0.382) % 1.0)), 0.075)
for x, y in ((-0.28, 0.26), (0.46, 0.27)):
    for k in range(8):
        turn = 2.0 * math.pi * k / 8
        blade(p, "foliage", (x, y, 0.01), (math.cos(turn), math.sin(turn), 0.18), (0, 0, 1), 0.15, 0.20)
    p.cyl("foliage", (x, y, 0.0), 0.006, 0.005, 0.16, segs=5)
    p.cyl("straw", (x, y, 0.155), 0.028, 0.018, 0.018, segs=8)
p.finish()

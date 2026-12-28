"""Verstreutes Stroh und Spaene am Rand von Hof, Markt und Werkstatt."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
from ground_kit import stalk, windrow  # noqa: E402

p = Piece("litter_straw")
for k, (x, y, turn) in enumerate(windrow(95, 1.2, 1.0)):
    stalk(p, "straw" if k % 6 else "planks", x, y, 0.13 + 0.03 * (k % 4), turn, thick=0.005 + 0.002 * (k % 2), lift=0.006 * (k % 3))
p.finish()

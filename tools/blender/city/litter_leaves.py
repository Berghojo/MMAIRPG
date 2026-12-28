"""Herbstlaub an der Hauswand: a windrow of dry leaves with a few green ones, blown against the wall behind it."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
from ground_kit import lying_leaf, windrow  # noqa: E402

p = Piece("litter_leaves")
SIZES = (0.125, 0.095, 0.140, 0.085, 0.110)
KINDS = ("foliage_autumn", "foliage_autumn", "bark", "foliage_autumn", "foliage_soot")
for k, (x, y, turn) in enumerate(windrow(150, 1.35, 0.85)):
    lying_leaf(p, KINDS[k % 5], x, y, SIZES[(k * 3) % 5], turn, tilt=0.10 if k % 3 == 0 else -0.05)
p.finish()

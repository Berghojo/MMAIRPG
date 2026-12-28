"""Weggeworfene Zeitungen und Handzettel, dazwischen etwas Stroh aus einer Kiste."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
from ground_kit import lying_leaf, sheet, stalk, windrow  # noqa: E402

p = Piece("litter_papers")
for x, y, w, h, turn, lifted in (
    (-0.55, 0.22, 0.30, 0.42, 0.35, 0.05), (-0.38, 0.08, 0.30, 0.42, 1.10, 0.02), (0.20, 0.30, 0.15, 0.21, 2.20, 0.04),
    (0.62, 0.05, 0.15, 0.21, 0.70, 0.03), (0.85, 0.28, 0.21, 0.30, 1.75, 0.06), (-0.95, -0.05, 0.12, 0.17, 2.70, 0.02),
):
    sheet(p, "plaster_cream", x, y, w, h, turn, lifted)
for k, (x, y, turn) in enumerate(windrow(26, 1.0, 0.7)):
    stalk(p, "straw", x, y, 0.10 + 0.02 * (k % 4), turn)
for k, (x, y, turn) in enumerate(windrow(12, 1.1, 0.6)):
    lying_leaf(p, "foliage_autumn", x, y - 0.05, 0.09, turn + 0.7)
p.finish()

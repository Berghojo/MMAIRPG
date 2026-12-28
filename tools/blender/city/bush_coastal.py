"""Kuestenbusch: windswept heather and dwarf pine on gnarled stems, all leaning the same way."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("bush_coastal")
STEMS = (
    ((-0.10, 0.00), (0.10, 0.06, 0.30), (0.34, 0.12, 0.62)), ((0.08, -0.08), (-0.18, -0.14, 0.26), (-0.44, -0.20, 0.54)),
    ((0.00, 0.10), (0.36, -0.08, 0.24), (0.74, -0.24, 0.44)), ((-0.05, 0.05), (-0.36, 0.14, 0.24), (-0.70, 0.24, 0.44)),
    ((0.05, 0.10), (0.16, 0.30, 0.22), (0.26, 0.48, 0.40)),
)
for (x, y), middle, end in STEMS:
    fk.limb(p, "bark", [(x, y, -0.05), middle, end], [0.07, 0.05, 0.015], segs=5)
TUFTS = (
    ((0.18, 0.04, 0.60), (0.80, 0.70, 0.48), 30, "foliage_pine"), ((0.80, -0.26, 0.42), (0.58, 0.52, 0.36), 20, "foliage_soot"),
    ((-0.72, 0.24, 0.42), (0.58, 0.52, 0.36), 20, "foliage_pine"), ((0.28, 0.52, 0.38), (0.50, 0.44, 0.32), 16, "foliage_soot"),
    ((-0.40, -0.40, 0.40), (0.54, 0.46, 0.34), 18, "foliage_pine"),
)
for number, (center, radii, count, mat) in enumerate(TUFTS):
    fk.crown(p, mat, center, radii, count, 0.34, phase=number * 1.5, lowest=-0.25)
for number, (center, radii, _, _) in enumerate(TUFTS):
    for k in range(5):
        a = k * fk.GOLDEN_ANGLE + number
        out = (math.cos(a) * 0.62, math.sin(a) * 0.62, 0.72)
        at = [center[i] + out[i] * radii[i] * 0.70 for i in range(3)]
        for petal in range(4):
            turn = petal * math.tau / 4 + k
            fk.blade(p, "fabric_cream" if k % 3 else "fabric_blue", at, (math.cos(turn) + out[0] * 0.3, math.sin(turn) + out[1] * 0.3, 0.45), (out[0] * 0.5, out[1] * 0.5, 1.0), 0.085, 0.60)
p.finish()

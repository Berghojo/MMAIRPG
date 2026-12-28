"""Pilzgruppe: cluster of curved bioluminescent Atoxic mushrooms with ribbed caps and glowing gills on dark rock."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402
from fungus_kit import mushroom  # noqa: E402

p = Piece("fungus_cluster")
p.cyl("rock_dark", (0.0, 0.0, -0.08), 0.78, 0.62, 0.18, segs=7, smooth=False)
fk.cluster(p, "foliage_soot", (0.05, 0.05, 0.08), (0.62, 0.56, 0.16), 14, 0.26, lowest=0.1)

shrooms = (
    (0.0, 0.0, 0.10, 1.18, 0.60, 0.42, 0.08, 0.3),
    (0.54, -0.24, 0.04, 0.88, 0.44, 0.30, 0.24, -0.5),
    (-0.50, 0.22, 0.04, 0.80, 0.42, 0.28, -0.22, 0.9),
    (0.14, 0.48, 0.04, 0.62, 0.34, 0.24, 0.20, 1.4),
    (-0.34, -0.44, 0.04, 0.48, 0.26, 0.18, -0.22, -1.2),
)
for sx, sy, sz, h, cr, ch, lean, turn in shrooms:
    tx = sx + math.sin(lean) * math.cos(turn) * h
    ty = sy + math.sin(lean) * math.sin(turn) * h
    tz = sz + math.cos(lean) * h
    mushroom(p, (sx, sy, sz), (tx, ty, tz), cr, ch, cr * 0.17, segs=16, lean=(math.sin(lean) * math.cos(turn) * -0.3, math.sin(lean) * math.sin(turn) * -0.3), phase=turn * 2, spots=3)

p.finish()

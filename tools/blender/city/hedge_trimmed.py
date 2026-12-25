"""Formschnitthecke: molded ashlar planter curb with corner piers, sculpted boxwood hedge and topiary accents."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("hedge_trimmed")
p.box("ashlar_dark", (0.0, 0.0, 0.06), (3.30, 1.02, 0.24))
p.box("ashlar", (0.0, 0.0, 0.28), (3.18, 0.92, 0.22))
p.box("brass", (0.0, 0.0, 0.40), (3.24, 0.96, 0.04))
for sx in (-1, 1):
    p.box("ashlar_dark", (sx * 1.56, 0.0, 0.26), (0.34, 1.08, 0.52))
    p.box("ashlar", (sx * 1.56, 0.0, 0.54), (0.40, 1.14, 0.08))
    p.dome("brass", (sx * 1.56, 0.0, 0.58), 0.11, 0.12, segs=8, rings=3)
p.box("dirt", (0.0, 0.0, 0.39), (2.82, 0.72, 0.04))

p.box("foliage", (0.0, 0.0, 0.72), (2.78, 0.74, 0.66), bevel=0.09)
for x in (-1.02, -0.34, 0.34, 1.02):
    p.foliage_tuft((x, 0.0, 0.94), 0.42, 0.34, mat="foliage", segs=6)
for x in (-0.98, 0.0, 0.98):
    p.dome("foliage_blossom", (x, -0.28, 0.92), 0.14, 0.11, segs=5, rings=2)
    p.dome("foliage_blossom", (x, 0.28, 0.92), 0.14, 0.11, segs=5, rings=2)
p.finish(1400)

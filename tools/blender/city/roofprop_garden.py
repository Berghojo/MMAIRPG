"""Dachgarten: pair of framed rooftop timber garden beds with layered herbs and flowers plus a slatted garden bench."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_garden")
for dy in (-0.88, 0.88):
    p.box("timber", (CX, CY + dy, 0.25), (2.36, 0.68, 0.50))
    p.box("planks_dark", (CX, CY + dy, 0.51), (2.44, 0.74, 0.06))
    p.box("dirt", (CX, CY + dy, 0.50), (2.20, 0.54, 0.04))
    for dx, mat in ((-0.72, "foliage"), (0.0, "foliage_blossom"), (0.72, "foliage")):
        p.foliage_tuft((CX + dx, CY + dy, 0.52), 0.34, 0.36, mat=mat, segs=5)
p.box("planks", (CX, CY, 0.44), (1.56, 0.34, 0.06))
for dx in (-0.66, 0.66):
    p.box("iron", (CX + dx, CY, 0.22), (0.08, 0.28, 0.44))
p.finish(650, glb_rel="any/roofprop_garden.glb")

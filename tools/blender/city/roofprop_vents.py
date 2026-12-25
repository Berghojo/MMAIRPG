"""Dachluefter: cluster of flanged cast-iron rooftop exhaust stacks with brass collars, elbows and rain cowls."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_vents")
stacks = (
    (-0.68, 0.48, 1.58, 0.16, "brass"),
    (0.20, -0.58, 2.08, 0.22, "copper"),
    (0.78, 0.68, 1.22, 0.13, "brass"),
    (-0.28, -0.18, 0.92, 0.28, "copper"),
)
for dx, dy, h, r, cap in stacks:
    x, y = CX + dx, CY + dy
    p.cyl("iron", (x, y, 0.0), r * 1.35, r * 1.25, 0.14, segs=8)
    p.cyl("iron", (x, y, 0.12), r, r * 0.94, h - 0.12, segs=8)
    p.cyl("brass", (x, y, h * 0.55), r * 1.14, r * 1.14, 0.08, segs=8)
    p.cyl("brass", (x, y, h - 0.04), r * 1.18, r * 1.18, 0.08, segs=8)
    p.cone(cap, (x, y, h + 0.12), r * 1.62, r * 1.25, segs=8, smooth=False)
    for k in range(3):
        a = k * 2.0 * math.pi / 3.0
        p.beam("iron", (x + math.cos(a) * r * 0.85, y + math.sin(a) * r * 0.85, h),
               (x + math.cos(a) * r * 0.85, y + math.sin(a) * r * 0.85, h + 0.15), 0.03, 0.03)
p.pipe("copper", [(CX - 0.68, CY + 0.48, 1.18), (CX + 0.20, CY - 0.58, 1.18)], 0.085)
p.finish(760, glb_rel="any/roofprop_vents.glb")

"""Dachwassertank: hooped wooden rooftop water cistern on cross-braced steel legs with conical copper cap and pipe."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_tank")
for dx in (-0.78, 0.78):
    for dy in (-0.78, 0.78):
        p.box("iron", (CX + dx, CY + dy, 0.78), (0.14, 0.14, 1.56))
    p.beam("iron_rust", (CX + dx, CY - 0.78, 0.14), (CX + dx, CY + 0.78, 1.50), 0.07, 0.07)
    p.beam("iron_rust", (CX + dx, CY + 0.78, 0.14), (CX + dx, CY - 0.78, 1.50), 0.07, 0.07)
p.box("iron", (CX, CY, 1.56), (1.98, 1.98, 0.12))
p.cyl("planks_dark", (CX, CY, 1.62), 1.04, 1.02, 1.92, segs=14, smooth=False)
for z in (1.88, 2.52, 3.16):
    p.cyl("iron", (CX, CY, z), 1.07, 1.07, 0.08, segs=14)
p.cone("copper", (CX, CY, 3.52), 1.18, 0.76, segs=14, smooth=False)
p.cyl("brass", (CX, CY, 4.24), 0.06, 0.02, 0.24, segs=6)
p.pipe("copper", [(CX + 0.42, CY - 1.04, 2.00), (CX + 0.42, CY - 1.16, 2.00), (CX + 0.42, CY - 1.16, 0.0)], 0.065)
p.finish(650, glb_rel="any/roofprop_tank.glb")

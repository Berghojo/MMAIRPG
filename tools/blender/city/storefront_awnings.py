"""Ladenmarkisen: striped scalloped storefront awnings in red, green and blue with brass rollers and curved iron brackets."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

for color in ("red", "green", "blue"):
    p = Piece(f"awning_fabric_{color}")
    mat_main = f"fabric_{color}"
    stripes = 7
    w = (2.92 - 0.08) / stripes
    for k in range(stripes):
        x0 = 0.08 + k * w
        x1 = x0 + w
        mat = "fabric_cream" if k % 2 else mat_main
        p.quad_sheet(mat, (x0, -0.05, 3.45), (x1, -0.05, 3.45), (x1, -1.48, 2.75), (x0, -1.48, 2.75))
        p.quad_sheet(mat, (x0, -1.48, 2.75), (x1, -1.48, 2.75), (x1 - 0.03, -1.50, 2.46), (x0 + 0.03, -1.50, 2.46))

    p.box("iron", (1.50, -0.06, 3.45), (2.88, 0.07, 0.08))
    p.box("brass", (1.50, -1.48, 2.75), (2.92, 0.07, 0.07))
    for sx in (0.12, 2.88):
        p.beam("iron", (sx, -0.05, 2.75), (sx, -1.48, 2.75), 0.055, 0.055)
        p.beam("iron", (sx, -0.05, 2.38), (sx, -0.82, 2.75), 0.045, 0.045)
        p.box("brass", (sx, -1.52, 2.75), (0.08, 0.06, 0.08))
    p.finish(220, glb_rel=f"any/awning_fabric_{color}.glb")

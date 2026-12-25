"""Waescheleine: braced wooden rooftop clothesline posts with sagging iron wires and gently billowing linens."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_laundry")
for sx in (-1.24, 1.24):
    p.box("ashlar_dark", (CX + sx, CY, 0.12), (0.24, 0.24, 0.24))
    p.box("timber", (CX + sx, CY, 1.06), (0.10, 0.10, 2.08))
    p.box("timber", (CX + sx, CY, 1.98), (0.09, 1.24, 0.09))
    for sy in (-1, 1):
        p.beam("timber", (CX + sx, CY, 1.56), (CX + sx, CY + sy * 0.46, 1.98), 0.055, 0.055)

mats = ("fabric_red", "fabric_cream", "fabric_blue", "fabric_green")
for li, dy in enumerate((-0.52, 0.52)):
    p.beam("iron", (CX - 1.24, CY + dy, 1.98), (CX, CY + dy, 1.88), 0.024, 0.024)
    p.beam("iron", (CX, CY + dy, 1.88), (CX + 1.24, CY + dy, 1.98), 0.024, 0.024)
    for k, (x0, x1, h) in enumerate(((-1.02, -0.44, 0.72), (-0.28, 0.28, 0.64), (0.44, 1.00, 0.76))):
        mat = mats[(k + li * 2) % 4]
        z_top = 1.93 if k != 1 else 1.89
        p.quad_sheet(mat, (CX + x0, CY + dy, z_top), (CX + x1, CY + dy, z_top),
                     (CX + x1, CY + dy + 0.08, z_top - h), (CX + x0, CY + dy + 0.08, z_top - h))
        for px in (x0 + 0.08, x1 - 0.08):
            p.box("timber", (CX + px, CY + dy, z_top + 0.03), (0.03, 0.04, 0.08))
p.finish(360, glb_rel="any/roofprop_laundry.glb")

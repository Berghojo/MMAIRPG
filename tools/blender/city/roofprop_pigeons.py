"""Taubenschlag: wooden rooftop dovecote on timber legs with tiled gable roof, perches, entry holes and pigeons."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_pigeons")
for sx in (-0.82, 0.82):
    for sy in (-0.52, 0.52):
        p.box("timber", (CX + sx, CY + sy, 0.26), (0.10, 0.10, 0.52))
p.box("planks", (CX, CY, 0.82), (1.78, 1.18, 0.72))
p.box("timber", (CX, CY, 0.48), (1.88, 1.28, 0.08))
p.box("timber", (CX, CY - 0.66, 0.66), (1.68, 0.22, 0.05))
for dx in (-0.52, 0.0, 0.52):
    p.box("rock_dark", (CX + dx, CY - 0.60, 0.84), (0.24, 0.05, 0.30))
    p.box("timber", (CX + dx, CY - 0.61, 1.01), (0.30, 0.06, 0.05))
for sy in (-1, 1):
    p.quad_block("roof_tile", [
        (CX - 1.00, CY + sy * 0.74, 1.12), (CX + 1.00, CY + sy * 0.74, 1.12),
        (CX + 1.00, CY, 1.54), (CX - 1.00, CY, 1.54),
    ], 0.07)
p.beam("timber", (CX - 1.02, CY, 1.58), (CX + 1.02, CY, 1.58), 0.08, 0.08)
for px, py, pz in ((CX - 0.38, CY - 0.68, 0.76), (CX + 0.44, CY, 1.68)):
    p.box("plaster_grey", (px, py, pz), (0.12, 0.20, 0.12))
    p.box("ashlar_dark", (px, py - 0.09, pz + 0.08), (0.08, 0.09, 0.09))
p.finish(420, glb_rel="any/roofprop_pigeons.glb")

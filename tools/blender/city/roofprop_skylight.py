"""Oberlicht: pitched rooftop skylight on molded ashlar curb with warm glass panes and brass glazing mullions."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_skylight")
p.box("ashlar_dark", (CX, CY, 0.17), (2.22, 1.82, 0.34))
p.box("brass", (CX, CY, 0.38), (2.30, 1.90, 0.08))
for sy in (-1, 1):
    p.quad_block("glass_lit", [
        (CX - 1.08, CY + sy * 0.88, 0.42), (CX + 1.08, CY + sy * 0.88, 0.42),
        (CX + 1.08, CY, 0.98), (CX - 1.08, CY, 0.98),
    ], 0.03)
    for dx in (-1.08, -0.54, 0.0, 0.54, 1.08):
        p.beam("brass", (CX + dx, CY + sy * 0.90, 0.42), (CX + dx, CY, 1.00), 0.06, 0.06)
p.beam("brass", (CX - 1.12, CY, 1.01), (CX + 1.12, CY, 1.01), 0.08, 0.08)
for sx in (-1.08, 1.08):
    bm = p._bm("iron")
    vs = [bm.verts.new(q) for q in ((CX + sx, CY - 0.88, 0.42), (CX + sx, CY + 0.88, 0.42), (CX + sx, CY, 0.98))]
    bm.faces.new(vs if sx > 0 else vs[::-1])
p.finish(320, glb_rel="any/roofprop_skylight.glb")

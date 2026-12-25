"""Botanikpflanzkuebel: ribbed copper and brass botanical urn with layered foliage crown and luminous crystal buds."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("planter_botanical")
p.cyl("ashlar_dark", (0, 0, -0.06), 0.74, 0.70, 0.18, segs=8, smooth=False)
p.lathe("copper", (0, 0, 0.12), [
    (0.62, 0.0), (0.68, 0.18), (0.78, 0.56), (0.85, 0.66),
    (0.86, 0.74), (0.72, 0.74), (0.68, 0.58), (0.0, 0.58),
], segs=8, smooth=False)
p.cyl("brass", (0, 0, 0.76), 0.87, 0.87, 0.09, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0 + math.pi / 8.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (ca * 0.65, sa * 0.65, 0.14), (ca * 0.82, sa * 0.82, 0.78), 0.06, 0.06)
p.cyl("dirt", (0, 0, 0.72), 0.70, 0.70, 0.06, segs=8)

p.foliage_tuft((0.0, 0.0, 0.76), 0.76, 0.72, mat="foliage", segs=7)
for k in range(5):
    a = 2.0 * math.pi * k / 5.0
    ca, sa = math.cos(a), math.sin(a)
    p.foliage_tuft((ca * 0.42, sa * 0.42, 0.92), 0.40, 0.38, mat="foliage", segs=5)

stems = ((0.0, 0.0, 1.98, 0.24, 0.0, 0.0), (0.40, 0.26, 1.62, 0.15, 0.28, 0.5),
         (-0.38, 0.28, 1.56, 0.14, -0.26, 1.3), (0.08, -0.44, 1.52, 0.14, 0.24, -1.5))
for bx, by, bz, br, lean, turn in stems:
    p.beam("bark", (bx * 0.25, by * 0.25, 0.82), (bx, by, bz - 0.12), 0.05, 0.05)
    p.cyl("fungus_glow", (bx, by, bz - 0.16), br * 0.72, br, 0.18, segs=6, rot=(0, lean, turn), smooth=False)
    p.cone("sapphire_glow", (bx, by, bz + 0.02), br, br * 1.15, segs=6, smooth=False)

p.finish(1500)

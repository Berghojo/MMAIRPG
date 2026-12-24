"""Wassertor (Innenstadt): the city wall crosses the river on three arches with raised portcullises between two towers."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("river_gate")
SPAN = 14.0
for k in range(4):
    x = (k - 1.5) * (SPAN + 3.6)
    p.box("ashlar_dark", (x, 0, 2.0), (3.6, 10.5, 20.0), bevel=0.2)
    for sy in (-1, 1):
        p.cyl("ashlar_dark", (x, sy * 5.2, -8.0), 1.8, 1.5, 12.0, segs=10)
        p.cone("ashlar", (x, sy * 5.2, 4.0), 1.6, 2.2, segs=10)
for k in range(3):
    x = (k - 1) * (SPAN + 3.6)
    for sy in (-4.4, 0.0, 4.4):
        p.arch("ashlar", (x, sy, 6.2), SPAN + 0.6, 6.0, 1.5, 1.4, segs=12)
    for i in range(7):
        gx = x + (i - 3) * 1.9
        top = 6.2 + 6.0 * math.sin(math.pi * (0.5 + (gx - x) / SPAN))
        p.beam("iron", (gx, -3.0, 7.4), (gx, -3.0, top), 0.24, 0.24)
        p.cone("iron", (gx, -3.0, 7.0), 0.2, 0.5, segs=6)
    for h in (8.0, 9.6):
        p.beam("iron", (x - 5.6, -3.0, h), (x + 5.6, -3.0, h), 0.2, 0.2)
    p.box("lamp_glow", (x, -5.4, 13.4), (0.6, 0.4, 0.9))
p.box("ashlar", (0, 0, 17.6), (56.4, 9.6, 8.4), bevel=0.2)
p.box("brass", (0, 0, 21.9), (57.2, 10.4, 0.4))
for k in range(19):
    for sy in (-1, 1):
        p.box("ashlar", ((k - 9) * 3.0, sy * 4.6, 23.0), (1.6, 0.8, 1.9))
for k in range(9):
    p.window((k - 4) * 5.9, -4.8, 15.2, 1.4, 4.2, 0.0)
    p.window((k - 4) * 5.9, 4.8, 15.2, 1.4, 4.2, math.pi)
for sx in (-1, 1):
    p.turret((sx * 27.0, 0, -8.0), 5.0, 42.0, 13.0, segs=12)
    p.banner((sx * 20.0, -5.1, 21.0), 2.2, 8.0)
p.finish(9000)

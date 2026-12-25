"""Dampfkessel: riveted vertical street steam boiler with firebox grate, copper feed pipes, pressure gauge and valve."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("steam_boiler_unit")
p.box("ashlar_dark", (0, 0, 0.22), (3.52, 2.32, 0.84))
p.box("ashlar", (0, 0, 0.64), (3.36, 2.16, 0.08))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("iron", (sx * 1.48, sy * 0.88, 0.68), (0.28, 0.28, 0.10))

p.cyl("iron_rust", (0, 0, 0.68), 1.04, 1.02, 2.58, segs=16)
for z in (0.76, 1.56, 2.38, 3.18):
    p.cyl("brass", (0, 0, z), 1.07, 1.07, 0.09, segs=16)
p.dome("iron", (0, 0, 3.24), 1.04, 0.66, segs=16, rings=5, ribs=8, rib_mat="brass")
p.cyl("brass", (0, 0, 3.84), 0.30, 0.26, 0.34, segs=12)
p.dome("brass", (0, 0, 4.18), 0.26, 0.16, segs=12, rings=3)

p.box("iron", (0.0, -1.04, 1.44), (0.86, 0.16, 0.80))
p.box("molten", (0.0, -1.11, 1.44), (0.64, 0.05, 0.56))
for k in range(-2, 3):
    p.box("iron", (k * 0.13, -1.14, 1.44), (0.035, 0.04, 0.58))
p.box("brass", (0.36, -1.15, 1.44), (0.08, 0.07, 0.18))

p.cyl("iron", (0.48, 0.12, 3.36), 0.30, 0.24, 2.16, segs=12)
p.cyl("brass", (0.48, 0.12, 4.46), 0.29, 0.29, 0.10, segs=12)
p.cyl("iron", (0.48, 0.12, 5.44), 0.31, 0.34, 0.16, segs=12)
p.cone("iron_rust", (0.48, 0.12, 5.66), 0.36, 0.24, segs=12)
for k in range(3):
    a = k * 2.0 * math.pi / 3.0
    p.beam("iron", (0.48 + math.cos(a) * 0.24, 0.12 + math.sin(a) * 0.24, 5.52),
           (0.48 + math.cos(a) * 0.24, 0.12 + math.sin(a) * 0.24, 5.68), 0.03, 0.03)

p.pipe("copper", [(-1.26, -0.58, 0.68), (-1.26, -0.58, 2.84), (-0.78, -0.42, 2.84)], 0.10)
p.pipe("copper", [(1.22, -0.32, 0.68), (1.22, -0.32, 2.22), (0.94, -0.26, 2.22)], 0.075)
p.cyl("brass", (-1.26, -0.58, 2.00), 0.15, 0.15, 0.18, segs=10)
p.valve_wheel((-1.26, -0.82, 2.00), 0.32, axis="Y", rim="brass", spokes=6)
p.cyl("iron", (-1.26, -0.68, 2.00), 0.045, 0.045, 0.18, segs=8, rot=(math.pi / 2, 0, 0))

p.cyl("brass", (-0.56, -1.04, 2.54), 0.18, 0.18, 0.10, segs=12, rot=(math.pi / 2, 0, 0))
p.cyl("lamp_glow", (-0.56, -1.10, 2.54), 0.14, 0.14, 0.02, segs=12, rot=(math.pi / 2, 0, 0))
p.finish(2200)

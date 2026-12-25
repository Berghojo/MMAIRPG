"""Uhrkiosk: Victorian cast-iron street clock pillar with poster drum, copper dome and four-faced dial turret."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("street_clock_kiosk")
p.cyl("ashlar_dark", (0, 0, -0.30), 1.32, 1.24, 0.54, segs=12, smooth=False)
p.cyl("ashlar", (0, 0, 0.24), 1.18, 1.10, 0.56, segs=12, smooth=False)
p.cyl("brass", (0, 0, 0.78), 1.14, 1.10, 0.10, segs=12)

p.cyl("iron", (0, 0, 0.86), 1.00, 0.94, 3.00, segs=16)
for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (ca * 0.99, sa * 0.99, 0.90), (ca * 0.94, sa * 0.94, 3.84), 0.06, 0.06)
    if k % 2 == 0:
        am = a + math.pi / 8.0
        p.box("plaster_ochre", (math.cos(am) * 0.97, math.sin(am) * 0.97, 2.36), (0.04, 0.54, 1.48), rot=(0, 0, am))

p.cyl("brass", (0, 0, 3.82), 1.16, 1.22, 0.26, segs=16)
p.dome("copper", (0, 0, 4.06), 1.14, 1.02, segs=16, rings=5, ribs=8, rib_mat="brass")

p.cyl("iron", (0, 0, 4.98), 0.26, 0.22, 1.38, segs=12)
p.cyl("brass", (0, 0, 5.45), 0.30, 0.30, 0.10, segs=12)
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass", (ca * 0.24, sa * 0.24, 5.56), (ca * 0.72, sa * 0.72, 6.36), 0.075, 0.075)

p.box("iron", (0, 0, 6.38), (1.36, 1.36, 0.14))
p.box("iron", (0, 0, 7.06), (1.24, 1.24, 1.24))
p.box("brass", (0, 0, 7.70), (1.40, 1.40, 0.12))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.cyl("brass", (sx * 0.62, sy * 0.62, 6.44), 0.07, 0.07, 1.24, segs=8)

for face in range(4):
    a = face * math.pi / 2.0
    nx, ny = math.sin(a), -math.cos(a)
    tx, ty = math.cos(a), math.sin(a)
    rot = (math.pi / 2, 0.0, a)
    cx, cy, cz = nx * 0.63, ny * 0.63, 7.06
    p.torus_ring("brass", (cx, cy, cz), 0.46, 0.045, segs=16, tube_segs=5, rot=rot)
    p.cyl("lamp_glow", (cx, cy, cz), 0.44, 0.44, 0.04, segs=16, rot=rot)
    p.beam("iron", (cx + nx * 0.04, cy + ny * 0.04, cz),
           (cx + nx * 0.04 + tx * 0.12, cy + ny * 0.04 + ty * 0.12, cz + 0.30), 0.04, 0.04)
    p.beam("iron", (cx + nx * 0.045, cy + ny * 0.045, cz),
           (cx + nx * 0.045 + tx * 0.24, cy + ny * 0.045 + ty * 0.24, cz - 0.08), 0.045, 0.045)

p.cone("copper", (0, 0, 7.76), 0.84, 0.66, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0
    p.beam("brass", (math.cos(a) * 0.82, math.sin(a) * 0.82, 7.76), (0.0, 0.0, 8.42), 0.038, 0.038)
p.cyl("brass", (0, 0, 8.40), 0.06, 0.02, 0.28, segs=6)
p.finish(2500)

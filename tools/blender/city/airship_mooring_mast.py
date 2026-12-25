"""Luftschiffmast: tall latticed iron airship mooring mast with boarding deck, balustrade, beacon and copper dome."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("airship_mooring_mast")
p.box("ashlar_dark", (0, 0, 0.85), (9.60, 9.60, 4.70))
p.box("ashlar", (0, 0, 3.30), (8.80, 8.80, 0.55))
p.cyl("iron", (0, 0, 3.20), 1.35, 0.82, 28.0, segs=12)
for z in (10.0, 17.0, 24.0, 30.2):
    p.cyl("brass", (0, 0, z), 1.38 - (z - 3.2) * 0.017, 1.38 - (z - 3.2) * 0.017, 0.35, segs=12)

legs = []
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    legs.append((ca, sa))
    p.beam("iron", (ca * 4.50, sa * 4.50, 3.30), (ca * 1.45, sa * 1.45, 31.0), 0.52, 0.52)

levels = (3.4, 9.2, 15.2, 21.2, 27.0, 30.8)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    r0 = 4.50 - (z0 - 3.30) * (3.05 / 27.70)
    r1 = 4.50 - (z1 - 3.30) * (3.05 / 27.70)
    for k in range(4):
        c0, s0 = legs[k]
        c1, s1 = legs[(k + 1) % 4]
        p.beam("brass", (c0 * r1, s0 * r1, z1), (c1 * r1, s1 * r1, z1), 0.24, 0.24)
        p.beam("iron_rust", (c0 * r0, s0 * r0, z0), (c1 * r1, s1 * r1, z1), 0.16, 0.16)
        p.beam("iron_rust", (c1 * r0, s1 * r0, z0), (c0 * r1, s0 * r1, z1), 0.16, 0.16)

for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron", (ca * 1.65, sa * 1.65, 28.0), (ca * 5.25, sa * 5.25, 31.0), 0.24, 0.24)
p.cyl("brass", (0, 0, 30.85), 5.60, 5.60, 0.55, segs=16)
p.cyl("iron", (0, 0, 31.40), 5.25, 5.25, 0.25, segs=16)
p.torus_ring("brass", (0, 0, 32.55), 5.40, 0.09, segs=20, tube_segs=5)
for k in range(16):
    a = 2.0 * math.pi * k / 16.0
    p.cyl("iron", (math.cos(a) * 5.38, math.sin(a) * 5.38, 31.55), 0.08, 0.08, 1.05, segs=6)

p.cyl("lamp_glow", (0, 0, 31.65), 1.65, 1.65, 3.65, segs=12)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("brass", (math.cos(a) * 1.82, math.sin(a) * 1.82, 31.60), 0.14, 0.14, 3.75, segs=6)
p.dome("copper", (0, 0, 35.30), 2.15, 3.10, segs=12, rings=5, ribs=6, rib_mat="brass")
p.cyl("brass", (0, 0, 38.25), 0.28, 0.06, 3.55, segs=8)
p.torus_ring("brass", (0, 0, 39.80), 0.85, 0.09, segs=14, tube_segs=5)
p.finish(2800)

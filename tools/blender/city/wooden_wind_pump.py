"""Windpumpe: rural timber-trestle wind water pump with elevated wooden cistern, brass hub and multi-blade rotor."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("wooden_wind_pump")
legs = []
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    legs.append((ca, sa))
    p.box("ashlar_dark", (ca * 3.45, sa * 3.45, -0.40), (0.95, 0.95, 2.25))
    p.beam("timber", (ca * 3.45, sa * 3.45, 0.55), (ca * 1.05, sa * 1.05, 20.20), 0.34, 0.34)

levels = (0.8, 6.2, 11.8, 16.4, 19.8)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    r0 = 3.45 - (z0 - 0.55) * (2.40 / 19.65)
    r1 = 3.45 - (z1 - 0.55) * (2.40 / 19.65)
    for k in range(4):
        c0, s0 = legs[k]
        c1, s1 = legs[(k + 1) % 4]
        p.beam("timber", (c0 * r1, s0 * r1, z1), (c1 * r1, s1 * r1, z1), 0.22, 0.22)
        p.beam("planks_dark", (c0 * r0, s0 * r0, z0), (c1 * r1, s1 * r1, z1), 0.14, 0.14)

p.cyl("iron", (0, 0, 0.0), 0.18, 0.18, 19.80, segs=8)
p.cyl("planks_dark", (0, 0, 12.20), 2.45, 2.40, 3.85, segs=14, smooth=False)
for z in (12.6, 13.8, 15.0, 15.8):
    p.cyl("iron", (0, 0, z), 2.48, 2.48, 0.14, segs=14)
p.cone("roof_tile", (0, 0, 16.00), 2.75, 1.85, segs=14, smooth=False)

HZ = 20.40
HY = -1.90
p.box("iron", (0.0, 0.0, HZ), (1.35, 3.20, 1.15))
p.beam("iron", (0.0, 1.50, HZ), (0.0, 4.90, HZ), 0.16, 0.16)
p.quad_sheet("fabric_red", (0.0, 3.10, HZ + 1.35), (0.0, 5.10, HZ + 1.15), (0.0, 5.10, HZ - 1.15), (0.0, 3.10, HZ - 1.35))
p.cyl("brass", (0.0, HY - 0.45, HZ), 0.72, 0.55, 0.85, segs=10, rot=(math.pi / 2, 0, 0))
p.torus_ring("brass", (0.0, HY, HZ), 4.75, 0.11, segs=24, tube_segs=5, rot=(math.pi / 2, 0, 0))
p.torus_ring("iron", (0.0, HY, HZ), 2.35, 0.09, segs=18, tube_segs=5, rot=(math.pi / 2, 0, 0))

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("timber", (0.0, HY, HZ), (ca * 5.05, HY, HZ + sa * 5.05), 0.14, 0.12)
    tx, tz = -sa, ca
    p.quad_sheet("planks", (ca * 1.9 + tx * 0.22, HY + 0.06, HZ + sa * 1.9 + tz * 0.22),
                 (ca * 4.95 + tx * 0.42, HY + 0.06, HZ + sa * 4.95 + tz * 0.42),
                 (ca * 4.95 - tx * 0.12, HY - 0.06, HZ + sa * 4.95 - tz * 0.12),
                 (ca * 1.9 - tx * 0.08, HY - 0.06, HZ + sa * 1.9 - tz * 0.08))

p.finish(2200)

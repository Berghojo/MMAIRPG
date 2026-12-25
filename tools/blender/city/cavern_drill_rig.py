"""Hoehlenbohrturm: subterranean iron derrick drill rig with helical auger bit, reactor core shaft and top beacon."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cavern_drill_rig")
legs = []
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    legs.append((ca, sa))
    p.box("ashlar_dark", (ca * 5.70, sa * 5.70, -0.45), (1.65, 1.65, 3.10))
    p.beam("iron", (ca * 5.70, sa * 5.70, 0.90), (ca * 1.80, sa * 1.80, 30.00), 0.65, 0.65)

levels = (1.2, 8.2, 15.6, 23.0, 29.6)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    r0 = 5.70 - (z0 - 0.90) * (3.90 / 29.10)
    r1 = 5.70 - (z1 - 0.90) * (3.90 / 29.10)
    for k in range(4):
        c0, s0 = legs[k]
        c1, s1 = legs[(k + 1) % 4]
        p.beam("brass", (c0 * r1, s0 * r1, z1), (c1 * r1, s1 * r1, z1), 0.34, 0.34)
        p.beam("iron_rust", (c0 * r0, s0 * r0, z0), (c1 * r1, s1 * r1, z1), 0.20, 0.20)
        p.beam("iron_rust", (c1 * r0, s1 * r0, z0), (c0 * r1, s0 * r1, z1), 0.20, 0.20)

p.cyl("iron_rust", (0, 0, 0.0), 0.28, 2.75, 13.80, segs=12)
for k in range(7):
    z = 1.6 + k * 1.85
    r = 0.28 + (z / 13.80) * 2.50
    p.torus_ring("brass", (0, 0, z), r + 0.14, 0.16, segs=14, tube_segs=5, rot=(0.24, 0.0, k * 0.8))

p.cyl("iron", (0, 0, 13.60), 2.95, 2.65, 1.35, segs=12)
p.cyl("reactor", (0, 0, 14.80), 1.85, 1.85, 13.80, segs=12)
for z in (18.0, 22.0, 26.0):
    p.cyl("brass", (0, 0, z), 2.15, 2.15, 0.38, segs=12)

p.box("iron", (0, 0, 29.70), (3.95, 3.95, 0.75))
p.dome("reactor", (0, 0, 31.60), 1.45, 1.55, segs=12, rings=4)
p.dome("reactor", (0, 0, 31.60), 1.45, -1.25, segs=12, rings=3)
p.finish(4400)

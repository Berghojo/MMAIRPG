"""Hafensignalmast: latticed maritime semaphore mast with beacon lantern, yardarm, signal flags and crow's nest."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("maritime_signal_mast")
p.box("ashlar_dark", (0, 0, 0.95), (7.20, 7.20, 4.90))
p.box("ashlar", (0, 0, 3.45), (6.60, 6.60, 0.45))

legs = []
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    legs.append((ca, sa))
    p.beam("iron", (ca * 3.30, sa * 3.30, 3.55), (ca * 0.90, sa * 0.90, 27.80), 0.40, 0.40)

levels = (3.6, 9.6, 15.6, 21.6, 27.6)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    r0 = 3.30 - (z0 - 3.55) * (2.40 / 24.25)
    r1 = 3.30 - (z1 - 3.55) * (2.40 / 24.25)
    for k in range(4):
        c0, s0 = legs[k]
        c1, s1 = legs[(k + 1) % 4]
        p.beam("brass", (c0 * r1, s0 * r1, z1), (c1 * r1, s1 * r1, z1), 0.20, 0.20)
        p.beam("iron_rust", (c0 * r0, s0 * r0, z0), (c1 * r1, s1 * r1, z1), 0.14, 0.14)

p.cyl("brass", (0, 0, 27.55), 2.55, 2.55, 0.45, segs=12)
p.torus_ring("iron", (0, 0, 28.75), 2.45, 0.08, segs=16, tube_segs=5)
for k in range(8):
    a = k * math.pi / 4.0
    p.cyl("iron", (math.cos(a) * 2.42, math.sin(a) * 2.42, 27.95), 0.07, 0.07, 0.85, segs=6)

p.cyl("lamp_glow", (0, 0, 28.00), 1.15, 1.15, 2.25, segs=12)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("brass", (math.cos(a) * 1.28, math.sin(a) * 1.28, 27.95), 0.11, 0.11, 2.35, segs=6)
p.cone("copper", (0, 0, 30.25), 1.55, 1.45, segs=12, smooth=False)
p.cyl("iron", (0, 0, 31.60), 0.18, 0.05, 3.40, segs=8)

p.beam("brass", (-7.40, 0.0, 22.00), (7.40, 0.0, 22.00), 0.26, 0.26)
p.beam("iron", (-5.20, 0.0, 22.00), (0.0, 0.0, 26.20), 0.12, 0.12)
p.beam("iron", (5.20, 0.0, 22.00), (0.0, 0.0, 26.20), 0.12, 0.12)
for sx, mat in ((-6.60, "fabric_red"), (6.60, "fabric_blue")):
    p.quad_sheet(mat, (sx - 0.72, 0.0, 21.85), (sx + 0.72, 0.0, 21.85),
                 (sx + 0.55, 0.12, 16.40), (sx - 0.55, 0.12, 16.40))
    p.beam("iron", (sx, 0.0, 22.00), (sx, 0.0, 14.80), 0.06, 0.06)

p.finish(2200)

"""Untergrund-Relaisbogen: monumental subterranean power relay arch with twin braced pylons and glowing plasma arc."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("subterranean_relay_arch")
for sx in (-1, 1):
    px = sx * 6.80
    p.box("ashlar_dark", (px, 0, 0.25), (3.55, 4.65, 4.50))
    p.box("iron", (px, 0, 12.20), (3.15, 4.25, 19.60))
    for z in (6.5, 13.0, 19.5):
        p.box("brass", (px, 0, z), (3.40, 4.50, 0.45))
    for sy in (-2.18, 2.18):
        p.box("reactor", (px, sy, 12.40), (0.75, 0.14, 12.80))
    p.cyl("brass", (px, 0, 22.00), 1.85, 1.55, 3.25, segs=12)
    p.torus_ring("reactor", (px, 0, 23.60), 1.98, 0.18, segs=16, tube_segs=5)
    p.dome("reactor", (px, 0, 25.95), 1.38, 1.45, segs=12, rings=4)
    p.dome("reactor", (px, 0, 25.95), 1.38, -1.05, segs=12, rings=3)

SEGS = 14
outer = []
inner = []
for k in range(SEGS + 1):
    a = math.pi * k / SEGS
    ca, sa = -math.cos(a), math.sin(a)
    outer.append((ca * 6.80, 0.0, 18.00 + sa * 7.45))
    inner.append((ca * 5.85, 0.0, 18.00 + sa * 6.35))

for k in range(SEGS):
    p.beam("iron", outer[k], outer[k + 1], 1.10, 0.85)
    p.beam("reactor", inner[k], inner[k + 1], 0.36, 0.36)
    p.beam("brass", inner[k], outer[k + 1], 0.22, 0.22)
    p.beam("brass", outer[k], inner[k + 1], 0.22, 0.22)

p.box("brass", (0.0, 0.0, 25.55), (1.85, 1.65, 1.35))
p.dome("reactor", (0.0, 0.0, 26.25), 0.72, 0.95, segs=10, rings=3)
p.finish(2400)

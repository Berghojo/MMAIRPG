"""Leviathangerippe (Hafenviertel): bleached whale skeleton on iron cradles, the harbour's landmark curiosity."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("whale_skeleton")
N = 15
SPINE = [(-7.0 + k * 1.0, 0.0, 3.2 + 0.5 * math.sin(k * 0.26)) for k in range(N)]
p.box("ashlar_dark", (0.0, 0, -0.2), (17.0, 4.8, 0.8), bevel=0.1)
p.box("ashlar", (0.0, 0, 0.25), (16.2, 4.0, 0.2))
for k, q in enumerate(SPINE):
    r = 0.32 - 0.012 * k
    p.cyl("plaster_cream", (q[0] - 0.48, q[1], q[2]), r, r * 0.85, 0.96, segs=8, rot=(0, math.pi / 2, 0))
    p.beam("plaster_cream", q, (q[0] + 0.25, 0, q[2] + 0.85 - 0.03 * k), 0.12, 0.22)
    if 1 < k < 10:
        reach = 1.6 - 0.09 * abs(k - 4)
        for sy in (-1, 1):
            rib = [q, (q[0] + 0.1, sy * reach * 0.8, q[2] - 0.35), (q[0] + 0.25, sy * reach, q[2] - 1.3), (q[0] + 0.35, sy * reach * 0.55, q[2] - 2.25)]
            for a, b in zip(rib[:-1], rib[1:]):
                p.beam("plaster_cream", a, b, 0.15, 0.15)
HEAD = SPINE[0]
p.beam("plaster_cream", HEAD, (HEAD[0] - 1.0, 0, HEAD[2] + 0.2), 1.2, 1.3)
for sy in (-1, 1):
    p.beam("plaster_cream", (HEAD[0] - 0.8, sy * 0.6, HEAD[2] + 0.3), (HEAD[0] - 2.2, 0, HEAD[2] - 0.7), 0.3, 0.35)
    jaw = [(HEAD[0] - 0.4, sy * 0.8, HEAD[2] - 0.6), (HEAD[0] - 1.5, sy * 0.85, HEAD[2] - 1.6), (HEAD[0] - 2.2, sy * 0.3, HEAD[2] - 2.0)]
    for a, b in zip(jaw[:-1], jaw[1:]):
        p.beam("plaster_cream", a, b, 0.2, 0.26)
    TAIL = SPINE[-1]
    p.beam("plaster_cream", TAIL, (TAIL[0] + 1.1, sy * 1.7, TAIL[2] + 0.2), 0.16, 0.5)
    p.beam("plaster_cream", (SPINE[2][0], sy * 1.4, 2.2), (SPINE[2][0] + 1.2, sy * 2.1, 0.9), 0.18, 0.4)
for k in (1, 6, 12):
    q = SPINE[k]
    p.beam("iron", (q[0], -0.7, 0.3), (q[0], 0, q[2] - 0.2), 0.12, 0.12)
    p.beam("iron", (q[0], 0.7, 0.3), (q[0], 0, q[2] - 0.2), 0.12, 0.12)
p.box("brass", (0, -2.1, 0.8), (1.6, 0.1, 0.7), rot=(-0.3, 0, 0))
for x in (-7.4, 7.4):
    p.lamp(x, -1.6, 0.3, 1.6)
p.finish(2600)

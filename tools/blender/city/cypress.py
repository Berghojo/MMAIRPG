"""Zypresse: tall columnar cypress of upright sprays crowding round a dark core on a short fluted trunk."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

FLARES = (1.0, 0.82, 0.93, 0.76, 0.97, 0.86, 0.90)
HEIGHTS = (1.0, 0.82, 1.14, 0.90, 1.06)
LIFTS = (0.0, 0.16, 0.07, 0.22, 0.11, 0.03)
TIP_HEIGHT = 9.0
SPRAY = 1.05
TAPER, TAPER_FROM = 0.55, 5.0
GIRTH = 1.04

p = Piece("cypress")
for k in range(5):
    a = k * math.tau / 5.0
    fk.limb(p, "bark", [(math.cos(a) * 0.30, math.sin(a) * 0.30, -0.08), (math.cos(a) * 0.14, math.sin(a) * 0.14, 0.55),
                        (math.cos(a) * 0.08, math.sin(a) * 0.08, 1.5)], [0.04, 0.09, 0.07], segs=5)
fk.limb(p, "bark", [(0, 0, -0.08), (0, 0, 1.6), (0, 0, 5.0)], [0.22, 0.17, 0.08], segs=8)

fk.limb(p, "foliage_pine", [(0, 0, 1.05), (0, 0, 1.8), (0, 0, 3.4), (0, 0, 5.2), (0, 0, 6.8), (0, 0, 8.1)],
        [0.16, 0.50, 0.52, 0.42, 0.24, 0.04], segs=9)

rows = (
    (0.90, 0.62, 10),
    (1.30, 0.84, 11),
    (1.75, 0.93, 11),
    (2.25, 0.96, 11),
    (2.75, 0.95, 11),
    (3.25, 0.93, 11),
    (3.75, 0.89, 11),
    (4.25, 0.84, 10),
    (4.75, 0.80, 10),
    (5.25, 0.74, 10),
    (5.75, 0.66, 9),
    (6.25, 0.58, 9),
    (6.70, 0.50, 8),
    (7.15, 0.41, 8),
    (7.55, 0.33, 7),
    (7.90, 0.24, 6),
)
for idx, (z, radius, count) in enumerate(rows):
    for k in range(count):
        a = k * math.tau / count + idx * 0.71
        ca, sa = math.cos(a), math.sin(a)
        flare = FLARES[(k + idx * 3) % len(FLARES)]
        tall = SPRAY * HEIGHTS[(k + idx * 2) % len(HEIGHTS)] * (1.0 - TAPER * max(0.0, z - TAPER_FROM) / (TIP_HEIGHT - TAPER_FROM))
        foot = (ca * radius * 0.52, sa * radius * 0.52, z + LIFTS[(k + idx) % len(LIFTS)])
        tip = (ca * radius * GIRTH * flare, sa * radius * GIRTH * flare, min(foot[2] + tall, TIP_HEIGHT - 0.2))
        way = (tip[0] - foot[0], tip[1] - foot[1], tip[2] - foot[2])
        length = math.sqrt(sum(c * c for c in way))
        fk.leaf(p, "foliage_pine", foot, way, (ca, sa, 0.0), length, 0.20)
        for sign in (-1.0, 1.0):
            branch = (way[0] - sa * sign * 0.34, way[1] + ca * sign * 0.34, way[2] * 0.82)
            fk.leaf(p, "foliage_pine", foot, branch, (ca, sa, 0.1), length * 0.66, 0.19)

for k in range(6):
    a = k * math.tau / 6.0
    fk.leaf(p, "foliage_pine", (math.cos(a) * 0.12, math.sin(a) * 0.12, 7.9), (math.cos(a) * 0.06, math.sin(a) * 0.06, 1.0),
            (math.cos(a), math.sin(a), 0.0), TIP_HEIGHT - 7.9 - 0.12 * (k % 3), 0.14)

p.finish()

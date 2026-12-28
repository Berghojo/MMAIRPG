"""Nadelbaum: alpine spruce with flared roots, a tapering trunk and drooping serrated boughs up to a pointed leader."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

LENGTHS = (1.0, 0.86, 0.95, 0.80, 0.92, 0.88, 0.97, 0.83)
LIFTS = (0.0, 0.13, -0.07, 0.18, 0.04, -0.10, 0.09)
TWISTS = (0.0, 0.17, -0.12, 0.09, -0.18, 0.13)
TIP_HEIGHT = 10.25
SKIRT_HEADINGS = (0.0, math.pi * 0.5, math.pi, math.pi * 1.5)

p = Piece("conifer")
for k in range(5):
    a = k * math.tau / 5.0 + 0.4
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark", [(ca * 0.66, sa * 0.66, -0.09), (ca * 0.34, sa * 0.34, 0.14), (ca * 0.14, sa * 0.14, 0.72)],
            [0.05, 0.12, 0.16], segs=5)
fk.limb(p, "bark", [(0, 0, -0.08), (0.02, 0.01, 1.4), (-0.02, 0.02, 3.6), (0.02, -0.01, 6.2), (0, 0, 8.6), (0, 0, 9.9)],
        [0.36, 0.27, 0.21, 0.14, 0.08, 0.02], segs=9)

whorls = (
    (1.62, 2.32, 9),
    (2.25, 2.14, 8),
    (2.88, 2.02, 8),
    (3.52, 1.86, 8),
    (4.16, 1.70, 8),
    (4.80, 1.55, 7),
    (5.44, 1.40, 7),
    (6.06, 1.22, 7),
    (6.68, 1.06, 7),
    (7.28, 0.90, 6),
    (7.88, 0.72, 6),
    (8.44, 0.56, 6),
    (8.98, 0.42, 5),
    (9.45, 0.28, 5),
)
for idx, (z, reach, count) in enumerate(whorls):
    droop = reach * 0.62
    curl = reach * 0.20
    for k in range(count):
        a = k * math.tau / count + idx * 0.47 + TWISTS[(k + idx) % len(TWISTS)]
        length = reach * LENGTHS[(k + idx * 3) % len(LENGTHS)]
        if idx == 0 and k < len(SKIRT_HEADINGS):
            a, length = SKIRT_HEADINGS[k], reach
        root = (0.0, 0.0, z + reach * 0.42 + LIFTS[(k + idx * 2) % len(LIFTS)])
        fk.bough(p, "foliage_pine", root, a, length, length * 0.50, reach * 0.18, droop, curl,
                 segments=4 if reach > 0.6 else 3, fold=0.62)
    if idx < 13:
        for k in range(count - 2):
            a = (k + 0.5) * math.tau / (count - 2) + idx * 0.47 + 0.3
            length = reach * 0.70 * LENGTHS[(k + idx) % len(LENGTHS)]
            fk.bough(p, "foliage_pine", (0.0, 0.0, z + reach * 0.30 + 0.40), a, length, length * 0.52,
                     0.0, reach * 0.36, reach * 0.06, segments=3, fold=0.8)

    if idx < 10:
        for k in range(4):
            a = k * math.tau / 4.0 + idx * 0.47 + 1.05
            length = reach * 0.86 * LENGTHS[(k * 3 + idx) % len(LENGTHS)]
            fk.bough(p, "foliage_pine", (0.0, 0.0, z + reach * 0.42 + 0.30), a, length, length * 0.50,
                     reach * 0.10, droop * 0.82, curl, segments=3, fold=0.7)

for tier, (z, reach) in enumerate(((9.30, 0.34), (9.55, 0.24), (9.78, 0.15))):
    for k in range(5):
        a = k * math.tau / 5.0 + tier * 0.9
        fk.bough(p, "foliage_pine", (0.0, 0.0, z + 0.2), a, reach, reach * 0.55, 0.0, reach * 0.7, 0.0, segments=2, fold=0.8)
for k in range(3):
    a = k * math.tau / 3.0
    fk.leaf(p, "foliage_pine", (0.0, 0.0, 9.75), (0.0, 0.0, 1.0), (math.cos(a), math.sin(a), 0.0), TIP_HEIGHT - 9.75, 0.2)

p.finish()

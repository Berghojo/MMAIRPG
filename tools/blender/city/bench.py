"""Parkbank: cast-iron ends with scrolls and a brass rosette, slatted oak seat and back. Sitters look towards -Y."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

HALF = 0.80
SEAT = tuple((-0.235 + 0.092 * k, 0.450 - 0.010 * k + 0.012 * (k == 0)) for k in range(5))
BACK = tuple((0.185 + 0.024 * k, 0.545 + 0.088 * k) for k in range(4))


def scroll(p, x, centre, radius, start, turns, thick):
    y, z = centre
    p.tube("iron", [(x, y + math.cos(start + turns * math.tau * k / 14) * radius * (1.0 - 0.72 * k / 14),
                     z + math.sin(start + turns * math.tau * k / 14) * radius * (1.0 - 0.72 * k / 14)) for k in range(15)], thick, sides=5)


for target in (None, "furniture/bench.glb"):
    p = Dressed("bench")
    for x in (-HALF, 0.0, HALF):
        heavy = 0.021 if x else 0.017
        p.tube("iron", [(x, -0.265, 0.02), (x, -0.225, 0.12), (x, -0.245, 0.27), (x, -0.225, 0.415), (x, -0.08, 0.425), (x, 0.13, 0.395), (x, 0.20, 0.50),
                        (x, 0.235, 0.68), (x, 0.265, 0.862)], heavy, sides=6)
        p.tube("iron", [(x, 0.262, 0.02), (x, 0.205, 0.14), (x, 0.165, 0.28), (x, 0.13, 0.395)], heavy, sides=6)
        for y in (-0.262, 0.258):
            p.box("iron", (x, y, 0.012), (0.075, 0.042, 0.024))
        if x:
            scroll(p, x, (-0.03, 0.27), 0.115, 0.4, 1.4, 0.011)
            p.tube("iron", [(x, -0.23, 0.42), (x, -0.262, 0.56), (x, -0.215, 0.655), (x, -0.05, 0.665), (x, 0.12, 0.645), (x, 0.222, 0.62)], 0.018, sides=6)
            p.turned("brass", (x + math.copysign(0.012, x), -0.03, 0.27), ((0.001, -0.020), (0.030, -0.014), (0.036, 0.0), (0.030, 0.014), (0.001, 0.020)), segs=10, lean=(0.0, math.pi / 2))
            p.ball("brass", (x, 0.265, 0.862), (0.036, 0.036, 0.036), detail=1)
    for number, (y, z) in enumerate(SEAT):
        p.box("planks" if number % 2 else "timber", (0.0, y, z), (1.75, 0.078, 0.030), rot=(0.10, 0.0, 0.0))
    for number, (y, z) in enumerate(BACK):
        p.box("timber" if number % 2 else "planks", (0.0, y, z), (1.75, 0.028, 0.074), rot=(0.26, 0.0, 0.0))
    for x in (-HALF, 0.0, HALF):
        for y, z in SEAT:
            p.ball("brass", (x, y, z + 0.018), (0.018, 0.018, 0.010), detail=1)
    p.finish(target)

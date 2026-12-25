"""War banner of a marching horde: tall pole with a crossbar, torn red cloth and an iron cog on top. Origin = grip."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("horde_standard")
p.beam("timber", (0, 0, -1.0), (0, 0, 2.45), 0.06, 0.06)
p.beam("timber", (-0.52, 0, 2.15), (0.52, 0, 2.15), 0.05, 0.05)
hem = (0.42, 0.62, 0.30, 0.70, 0.46, 0.58)
columns = len(hem)
for k in range(columns):
    x0, x1 = -0.48 + 0.96 * k / columns, -0.48 + 0.96 * (k + 1) / columns
    top = 2.12
    rows = 4
    for r in range(rows):
        z1 = top - (top - 0.95 - hem[k] * 0.45) * r / rows
        z0 = top - (top - 0.95 - hem[k] * 0.45) * (r + 1) / rows
        p.box("fabric_red", ((x0 + x1) / 2, -0.04, (z0 + z1) / 2), (x1 - x0, 0.012, z1 - z0))
for k in range(8):
    a = k * math.pi / 4
    p.box("iron", (0.17 * math.cos(a), 0, 2.62 + 0.17 * math.sin(a)), (0.07, 0.05, 0.07), rot=(0, -a, 0))
for k in range(8):
    a, b = k * math.pi / 4, (k + 1) * math.pi / 4
    p.beam("iron", (0.13 * math.cos(a), 0, 2.62 + 0.13 * math.sin(a)), (0.13 * math.cos(b), 0, 2.62 + 0.13 * math.sin(b)), 0.045, 0.045)
p.finish(1200)

"""Torch carried by the front rows of a marching horde: wooden shaft, iron basket, pitch-soaked cloth. Origin = grip."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("horde_torch")
p.beam("timber", (0, 0, -0.45), (0, 0, 0.50), 0.05, 0.05)
p.beam("fabric_blue", (0, 0, 0.46), (0, 0, 0.66), 0.10, 0.10)
for k in range(4):
    a = math.pi / 4 + k * math.pi / 2
    p.beam("iron", (0.03 * math.cos(a), 0.03 * math.sin(a), 0.44), (0.10 * math.cos(a), 0.10 * math.sin(a), 0.72), 0.018, 0.018)
p.finish(400)

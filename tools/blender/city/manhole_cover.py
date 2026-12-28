"""Schachtdeckel der Stadtwerke: round iron cover with a cogwheel relief and brass rivets in a ring of dark setts."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("manhole_cover")
STONES = 14
for k in range(STONES):
    a = 2.0 * math.pi * k / STONES
    p.box("ashlar_dark", (math.sin(a) * 0.52, -math.cos(a) * 0.52, 0.004), (0.215, 0.13, 0.03), rot=(0.0, 0.0, a))
p.cyl("iron", (0.0, 0.0, -0.012), 0.445, 0.435, 0.024, segs=28)
p.cyl("iron_rust", (0.0, 0.0, 0.012), 0.385, 0.385, 0.003, segs=28)
TEETH = 12
for k in range(TEETH):
    a = 2.0 * math.pi * k / TEETH
    p.box("iron", (math.sin(a) * 0.300, -math.cos(a) * 0.300, 0.019), (0.070, 0.075, 0.010), rot=(0.0, 0.0, a))
p.cyl("iron", (0.0, 0.0, 0.014), 0.272, 0.272, 0.010, segs=24)
p.cyl("iron_rust", (0.0, 0.0, 0.024), 0.185, 0.185, 0.002, segs=20)
for k in range(6):
    a = 2.0 * math.pi * k / 6
    p.box("iron", (math.sin(a) * 0.12, -math.cos(a) * 0.12, 0.029), (0.034, 0.16, 0.008), rot=(0.0, 0.0, a))
p.cyl("brass", (0.0, 0.0, 0.024), 0.062, 0.055, 0.012, segs=12)
for k in range(8):
    a = 2.0 * math.pi * (k + 0.5) / 8
    p.cyl("brass", (math.sin(a) * 0.412, -math.cos(a) * 0.412, 0.012), 0.014, 0.012, 0.010, segs=6)
p.finish()

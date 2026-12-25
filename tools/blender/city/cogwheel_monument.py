"""Zahnradmonument: foundry industrial monument of interlocking giant brass and iron cogwheels over a forge hearth."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cogwheel_monument")
p.box("ashlar_dark", (0, 0, 0.55), (10.80, 7.60, 4.10))
p.box("ashlar", (0, 0, 2.75), (10.10, 6.90, 0.55))
for sx in (-3.65, 3.65):
    p.box("iron", (sx, 0, 10.60), (1.85, 2.45, 15.80))
    p.box("brass", (sx, 0, 18.60), (2.15, 2.75, 0.45))
    p.beam("iron_rust", (sx * 1.28, -2.85, 2.85), (sx, -1.10, 14.50), 0.55, 0.55)
    p.beam("iron_rust", (sx * 1.28, 2.85, 2.85), (sx, 1.10, 14.50), 0.55, 0.55)

p.box("iron", (0, 0, 4.40), (5.20, 4.20, 3.20))
p.box("molten", (0, 0, 4.55), (4.40, 4.32, 2.50))
for k in range(-3, 4):
    p.box("iron", (k * 0.62, -2.18, 4.55), (0.14, 0.12, 2.65))
    p.box("iron", (k * 0.62, 2.18, 4.55), (0.14, 0.12, 2.65))

p.beam("iron", (-4.80, 0, 13.50), (4.80, 0, 13.50), 0.85, 0.85)
p.cogwheel("brass", (0.0, 0.0, 13.50), 6.20, teeth=14, thick=0.60, axis="Y")
p.cogwheel("iron", (-4.80, -0.60, 21.60), 3.60, teeth=12, thick=0.42, axis="Y")
p.cogwheel("brass", (4.40, 0.60, 21.00), 3.20, teeth=10, thick=0.42, axis="Y")
p.beam("iron", (-4.80, -0.60, 18.50), (-4.80, -0.60, 21.60), 0.68, 0.68)
p.beam("iron", (4.40, 0.60, 18.50), (4.40, 0.60, 21.00), 0.68, 0.68)
p.finish(3800)

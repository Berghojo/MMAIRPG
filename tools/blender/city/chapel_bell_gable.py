"""Dorfkapelle: stone countryside chapel with buttressed nave, pitched tiled roof, rose window and copper bell spire."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("chapel_bell_gable")
p.box("ashlar_dark", (0, 0, -0.40), (9.60, 12.80, 3.20))
p.hall((0, 0, 1.20), (9.00, 12.20), 7.60, wall="ashlar", trim="ashlar_dark", glass="amber_window", bays=(3, 4), storeys=1, pointed=True,
       frame="brass", door=True)
p.portal(0.0, -6.10, 1.20, 2.40, 3.80, yaw=0.0, leaf="planks_dark", frame="ashlar_dark")
p.steps("ashlar_dark", (0.0, -6.80, 1.20), (3.40, 1.60), 3, rise=0.40, tread=0.35)

for sy in (-3.6, 0.0, 3.6):
    for sx in (-1, 1):
        p.box("ashlar_dark", (sx * 4.75, sy, 4.40), (0.85, 0.95, 6.40))
        p.cone("ashlar", (sx * 4.75, sy, 7.60), 0.65, 1.25, segs=4, smooth=False)

p.gable("roof_tile", (0, 0, 8.80), (9.60, 12.60), 4.20, along="Y", overhang=0.45, ends="ashlar")

p.cyl("brass", (0.0, -6.22, 6.80), 1.45, 1.45, 0.25, segs=16, rot=(math.pi / 2, 0, 0))
p.cyl("lamp_glow", (0.0, -6.28, 6.80), 1.22, 1.22, 0.12, segs=16, rot=(math.pi / 2, 0, 0))
for k in range(4):
    a = k * math.pi / 4.0
    p.beam("brass", (-math.cos(a) * 1.22, -6.34, 6.80 - math.sin(a) * 1.22),
           (math.cos(a) * 1.22, -6.34, 6.80 + math.sin(a) * 1.22), 0.12, 0.12)

p.box("ashlar", (0.0, -4.10, 13.40), (5.00, 3.80, 8.80))
p.box("ashlar_dark", (0.0, -4.10, 17.85), (5.45, 4.25, 0.65))
for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    ox = 2.55 if abs(sa) > 0.5 else 1.95
    p.window(sa * ox, -4.10 - ca * ox, 14.00, 1.25, 2.85, yaw, glass="amber_window", frame="brass", pointed=True)
p.cone("copper", (0.0, -4.10, 18.15), 2.95, 8.20, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0
    p.beam("brass", (math.cos(a) * 2.90, -4.10 + math.sin(a) * 2.90, 18.15), (0.0, -4.10, 26.35), 0.12, 0.12)
p.cyl("brass", (0.0, -4.10, 26.15), 0.14, 0.03, 2.20, segs=6)
p.finish(2800)

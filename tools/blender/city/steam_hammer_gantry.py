"""Dampfhammer-Portal: heavy foundry steam drop-hammer gantry with A-frame piers, glowing ingot anvil and flywheel."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("steam_hammer_gantry")
p.box("ashlar_dark", (0, 0, 0.15), (12.40, 8.80, 3.30))
p.box("ashlar", (0, 0, 1.90), (11.80, 8.20, 0.35))

for sx in (-1, 1):
    px = sx * 4.75
    p.box("iron", (px, 0, 11.75), (2.15, 2.85, 19.60))
    p.box("brass", (px, 0, 11.75), (2.30, 3.00, 0.45))
    for sy in (-1, 1):
        p.beam("iron_rust", (sx * 5.70, sy * 3.65, 2.00), (px, sy * 1.15, 18.50), 0.68, 0.68)
        p.beam("iron", (sx * 5.35, sy * 2.65, 8.80), (px, sy * 1.15, 8.80), 0.42, 0.42)

p.box("iron", (0, 0, 21.25), (12.40, 4.10, 3.45))
p.box("brass", (0, 0, 23.15), (12.90, 4.45, 0.65))
p.cyl("iron", (0, 0, 23.45), 1.95, 1.85, 2.40, segs=14)
p.dome("brass", (0, 0, 25.85), 1.85, 0.95, segs=14, rings=4)

p.cyl("iron_rust", (0, 0, 9.60), 1.55, 1.55, 10.20, segs=14)
for z in (12.2, 15.8):
    p.cyl("brass", (0, 0, z), 1.72, 1.72, 0.38, segs=14)
p.box("iron", (0, 0, 8.65), (4.40, 4.40, 2.90))
p.box("brass", (0, 0, 7.20), (4.55, 4.55, 0.35))

p.box("iron_rust", (0, 0, 2.75), (5.40, 5.40, 1.55))
p.box("molten", (0, 0, 3.85), (4.20, 4.20, 0.95))

p.cogwheel("brass", (5.85, 0.0, 15.20), 4.10, teeth=12, thick=0.48, axis="X")
p.pipe("copper", [(-4.85, -1.65, 2.20), (-4.85, -1.65, 21.40), (-2.00, -1.65, 21.40)], 0.34)
p.finish(2600)

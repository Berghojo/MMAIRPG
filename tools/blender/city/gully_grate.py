"""Strassenablauf: cast-iron street drain with slanted bars in an ashlar frame, set into the gutter."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("gully_grate")
for sx in (-1, 1):
    p.box("ashlar_dark", (sx * 0.31, 0.0, 0.004), (0.10, 0.46, 0.03))
for sy in (-1, 1):
    p.box("ashlar_dark", (0.0, sy * 0.19, 0.004), (0.72, 0.08, 0.03))
p.box("rock_dark", (0.0, 0.0, -0.012), (0.54, 0.32, 0.016))
for sx in (-1, 0, 1):
    p.box("iron", (sx * 0.24, 0.0, 0.010), (0.035, 0.30, 0.028))
for sy in (-1, 1):
    p.box("iron", (0.0, sy * 0.145, 0.010), (0.52, 0.03, 0.028))
for x in (-0.195, -0.150, -0.105, -0.060, 0.060, 0.105, 0.150, 0.195):
    p.box("iron_rust", (x, 0.0, 0.008), (0.018, 0.28, 0.022), rot=(0.0, 0.25, 0.0))
p.finish()

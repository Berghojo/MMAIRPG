"""Ladenschilder: ornate framed wrought-iron guild shop signs in red, green and blue with brass corner bosses and crest."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

for color in ("red", "green", "blue"):
    p = Piece(f"sign_fabric_{color}")
    p.box("iron", (1.50, -0.07, 3.35), (2.26, 0.10, 0.64))
    p.box(f"fabric_{color}", (1.50, -0.125, 3.35), (2.06, 0.03, 0.48))
    for z in (3.06, 3.64):
        p.box("brass", (1.50, -0.135, z), (2.18, 0.04, 0.045))
    for x in (0.42, 2.58):
        p.box("brass", (x, -0.135, 3.35), (0.05, 0.04, 0.60))
        p.box("iron", (x, -0.04, 3.35), (0.12, 0.08, 0.72))
    for x in (0.45, 2.55):
        for z in (3.08, 3.62):
            p.box("brass", (x, -0.15, z), (0.09, 0.04, 0.09))
    p.box("brass", (1.50, -0.145, 3.35), (0.28, 0.025, 0.28), rot=(0, 0.7854, 0))
    p.box("iron", (1.50, -0.10, 3.70), (0.76, 0.06, 0.08))
    p.box("brass", (1.50, -0.11, 3.74), (0.24, 0.07, 0.08))
    p.finish(220, glb_rel=f"any/sign_fabric_{color}.glb")

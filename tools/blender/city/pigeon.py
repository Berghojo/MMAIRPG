"""City pigeon in two pieces: prop_pigeon (body, looking towards -Y) and prop_pigeon_wing (left wing, hinged at the origin along Y)."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

body = Piece("pigeon")
body.dome("plaster_grey", (0, 0.0, 0.13), 0.065, 0.055, segs=8, rings=3)
body.dome("plaster_grey", (0, 0.0, 0.13), 0.065, -0.055, segs=8, rings=3)
body.dome("plaster_grey", (0, 0.06, 0.13), 0.05, 0.04, segs=8, rings=2)
body.beam("slate", (0, 0.08, 0.135), (0, 0.21, 0.12), 0.07, 0.015)
body.beam("slate", (0, -0.045, 0.15), (0, -0.085, 0.215), 0.045, 0.045)
body.dome("slate", (0, -0.092, 0.215), 0.03, 0.03, segs=8, rings=2)
body.dome("slate", (0, -0.092, 0.215), 0.03, -0.025, segs=8, rings=2)
body.beam("brass", (0, -0.115, 0.215), (0, -0.15, 0.205), 0.012, 0.012)
for sx in (-1, 1):
    body.beam("roof_tile", (sx * 0.02, 0.0, 0.0), (sx * 0.02, 0.0, 0.08), 0.01, 0.01)
body.finish(500)

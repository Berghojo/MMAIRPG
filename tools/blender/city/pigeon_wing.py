"""Left wing of the city pigeon: hinge at the origin along Y, feathers towards +X."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

wing = Piece("pigeon_wing")
wing.quad_block("plaster_grey", [(0, -0.06, 0), (0.15, -0.075, 0), (0.15, 0.05, 0), (0, 0.07, 0)], 0.012)
wing.quad_block("slate", [(0.15, -0.075, 0), (0.31, -0.02, 0), (0.29, 0.055, 0), (0.15, 0.05, 0)], 0.009)
wing.finish(60)

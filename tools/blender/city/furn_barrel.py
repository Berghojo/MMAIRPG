"""Fass: coopered oak barrel of single staves with riveted hoops, a boarded lid, a bung and a brass tap."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("furn_barrel")
p.stave_barrel((0.0, 0.0, 0.0), 0.375, 0.96, staves=14)
p.cyl("planks_dark", (0.0, 0.0, 0.02), 0.29, 0.29, 0.03, segs=6)
p.turned("brass", (0.14, 0.06, 0.915), ((0.030, 0.0), (0.030, 0.018), (0.018, 0.026)), segs=8)
p.tube("brass", [(0.0, -0.33, 0.16), (0.0, -0.40, 0.16)], 0.016, sides=7)
p.tube("brass", [(0.0, -0.385, 0.19), (0.0, -0.385, 0.115)], 0.012, sides=6)
p.box("brass", (0.0, -0.385, 0.200), (0.060, 0.014, 0.014))
p.finish(glb_rel="furniture/barrel.glb")

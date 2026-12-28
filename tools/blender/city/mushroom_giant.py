"""Riesenpilz: three glowing cave mushrooms with wavy rims, lit gills and root-flared stalks on dark rock."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402
import foliage_kit as fk  # noqa: E402
from fungus_kit import mushroom  # noqa: E402

p = Dressed("mushroom_giant")
for x, y, size, turn in ((0.0, 0.0, 2.1, 0.2), (0.75, 0.62, 1.1, 1.2), (-0.82, -0.40, 1.2, 2.4), (0.35, -0.85, 0.8, 0.7), (-0.55, 0.85, 0.9, 1.9)):
    p.lump("rock_dark", (x, y, -0.02), (size, size * 0.86, size * 0.26), turn=(0.08, 0.05, turn), detail=2)
for k in range(6):
    a = k * math.tau / 6.0 + 0.35
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark_soot", [(ca * 1.28, sa * 1.28, 0.02), (ca * 0.80, sa * 0.80, 0.24), (ca * 0.30, sa * 0.30, 0.95)], [0.04, 0.12, 0.16], segs=6)

mushroom(p, (0.0, 0.0, 0.05), (0.12, -0.04, 4.05), 2.16, 1.36, 0.27, segs=36, lean=(0.05, -0.04), phase=0.6, spots=7)
for x, y, top, r, phase, lean in ((-1.15, -0.62, 2.15, 0.98, 1.9, (-0.12, -0.08)), (1.08, 0.56, 1.72, 0.84, 3.3, (0.12, 0.08)), (-0.42, 0.98, 1.25, 0.58, 4.4, (-0.05, 0.14))):
    mushroom(p, (x * 0.42, y * 0.42, 0.0), (x, y, top), r, r * 0.66, r * 0.15, segs=22, lean=lean, phase=phase)
for x, y, r in ((0.92, -0.72, 0.16), (1.12, -0.52, 0.11), (-1.05, 0.42, 0.13), (0.62, -1.02, 0.10)):
    mushroom(p, (x, y, 0.05), (x * 1.06, y * 1.06, 0.12 + r * 1.9), r, r * 0.7, r * 0.18, segs=10, phase=x * 3, spots=2)
p.finish()

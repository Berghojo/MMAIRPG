"""What is left of smashed street furniture, by matter (heaps for a footprint of 1 m radius, scaled by the game), the bits that
fly off, and the hammer of whoever puts it back together (grip at the origin, handle along +Z, face towards -Y)."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

SPLINTER = 0.09


def splintered(p, mat, at, length, width, thick, turn, tilt=0.0, roll=0.0):
    """A board broken off at one end: the broken edge runs out in three points."""
    ct, st, ca, sa = math.cos(tilt), math.sin(tilt), math.cos(turn), math.sin(turn)
    cr, sr = math.cos(roll), math.sin(roll)

    def place(x, y, z):
        y, z = y * cr - z * sr, y * sr + z * cr
        x, z = x * ct - z * st, x * st + z * ct
        return (at[0] + x * ca - y * sa, at[1] + x * sa + y * ca, at[2] + z)

    h, w = thick / 2, width / 2
    outline = ((-length / 2, -w), (length / 2 - SPLINTER, -w), (length / 2 + SPLINTER * 0.4, -w * 0.55), (length / 2 - SPLINTER * 0.7, -w * 0.1),
               (length / 2 + SPLINTER, w * 0.35), (length / 2 - SPLINTER * 0.5, w), (-length / 2, w))
    p.solid(mat, [place(x, y, -h) for x, y in outline], [place(x, y, h) for x, y in outline])


def bent_hoop(p, at, radius, turn, tilt):
    ring = []
    for k in range(15):
        a = turn + 5.3 * k / 14
        r = radius * (1.0 + 0.14 * math.sin(2 * a))
        ring.append((at[0] + math.cos(a) * r, at[1] + math.sin(a) * r, at[2] + math.sin(a) * math.sin(tilt) * r + 0.03 * math.sin(3 * a)))
    p.tube("iron", ring, 0.017, sides=4)


wood = Dressed("wreck_wood")
for mat, x, y, z, length, turn, tilt, roll in (
        ("planks", -0.30, 0.10, 0.05, 1.15, 0.35, 0.02, 0.0), ("timber", 0.28, -0.32, 0.06, 0.95, 2.30, 0.03, 0.0),
        ("planks_dark", 0.10, 0.42, 0.05, 1.05, 3.50, 0.02, 0.0), ("planks", 0.42, 0.18, 0.13, 0.90, 1.25, 0.16, 0.2),
        ("timber", -0.42, -0.36, 0.11, 0.85, 5.35, 0.12, -0.25), ("planks_dark", -0.08, -0.10, 0.20, 1.10, 0.95, 0.20, 0.15),
        ("planks", 0.02, 0.12, 0.29, 0.80, 2.80, -0.24, 0.35), ("timber", 0.12, -0.05, 0.37, 0.62, 4.40, 0.62, 0.5),
        ("planks_dark", -0.66, 0.30, 0.04, 0.46, 1.90, 0.02, 0.0), ("planks", 0.72, -0.28, 0.04, 0.40, 0.60, 0.02, 0.0)):
    splintered(wood, mat, (x, y, z), length, 0.15, 0.034, turn, tilt, roll)
bent_hoop(wood, (0.22, 0.12, 0.22), 0.34, 0.6, 0.5)
bent_hoop(wood, (-0.38, 0.42, 0.06), 0.28, 2.4, 0.2)
wood.finish()

stone = Dressed("wreck_stone")
stone.turned("dirt", (0.0, 0.0, 0.0), ((0.74, 0.0), (0.56, 0.12), (0.30, 0.21), (0.06, 0.25)), segs=11, squash=0.86, smooth=False)
for x, y, z, inner, start, lean in ((-0.36, 0.20, 0.02, 0.36, 0.4, 0.0), (0.38, -0.12, 0.02, 0.38, 3.3, 0.0), (0.02, 0.44, 0.10, 0.34, 1.9, 0.0),
                                    (0.10, -0.46, 0.02, 0.36, 5.0, 0.0)):
    stone.arc_block("ashlar", (x, y, z), inner, inner + 0.12, 0.24, start, start + 1.05, steps=3, chamfer=0.02)
for k, (x, y, z, s) in enumerate(((-0.62, -0.34, 0.08, 0.22), (0.66, 0.36, 0.07, 0.20), (-0.18, -0.20, 0.24, 0.24), (0.24, 0.16, 0.25, 0.20), (-0.80, 0.18, 0.05, 0.13),
                                  (0.46, -0.66, 0.05, 0.15), (-0.28, 0.72, 0.05, 0.14))):
    stone.lump("ashlar_dark" if k % 3 else "ashlar", (x, y, z), (s, s * 0.8, s * 0.65), turn=(k * 0.8, k * 0.5, k * 1.3), detail=1)
stone.finish()

metal = Dressed("wreck_metal")
for x, y, z, w, d, rot in ((-0.26, 0.16, 0.10, 0.78, 0.52, (0.18, 0.10, 0.4)), (0.32, -0.18, 0.14, 0.70, 0.48, (-0.22, 0.14, 1.7)), (0.02, 0.02, 0.30, 0.60, 0.42, (0.35, -0.42, 2.7)),
                           (0.24, 0.50, 0.05, 0.50, 0.34, (0.06, 0.05, 0.9))):
    metal.box("iron_rust", (x, y, z), (w, d, 0.022), rot=rot)
metal.tube("iron", [(-0.80, -0.30, 0.05), (-0.30, -0.36, 0.09), (0.10, -0.24, 0.24), (0.34, 0.14, 0.30), (0.46, 0.62, 0.08)], 0.042, sides=7)
metal.tube("iron", [(-0.62, 0.52, 0.04), (-0.20, 0.36, 0.12), (0.08, 0.02, 0.40), (0.14, -0.12, 0.56)], 0.032, sides=6)
metal.tube("brass", [(0.70, -0.46, 0.03), (0.40, -0.56, 0.05), (0.06, -0.62, 0.04)], 0.028, sides=6)
bent_hoop(metal, (-0.12, -0.10, 0.20), 0.30, 1.2, 0.5)
for k, (x, y) in enumerate(((-0.58, -0.10), (0.62, 0.20), (-0.10, 0.72), (0.28, -0.76))):
    metal.lump("iron", (x, y, 0.045), (0.12, 0.10, 0.08), turn=(k, k * 0.6, k * 1.1))
metal.finish()

plank = Dressed("shard_plank")
splintered(plank, "planks", (0.0, 0.0, 0.0), 0.62, 0.13, 0.032, 0.0)
plank.finish()

chunk = Dressed("shard_stone")
chunk.lump("ashlar", (0.0, 0.0, 0.06), (0.24, 0.18, 0.15), turn=(0.4, 0.2, 0.9), detail=1)
chunk.finish()

plate = Dressed("shard_plate")
plate.box("iron_rust", (0.0, 0.0, 0.0), (0.36, 0.24, 0.018))
plate.box("iron_rust", (0.20, 0.0, 0.05), (0.14, 0.24, 0.018), rot=(0.0, -0.75, 0.0))
for x in (-0.13, 0.08):
    plate.lump("iron", (x, 0.08, 0.012), (0.03, 0.03, 0.03))
plate.finish()

hammer = Dressed("repair_hammer")
hammer.turned("timber", (0.0, 0.0, -0.07), ((0.017, 0.0), (0.021, 0.03), (0.016, 0.12), (0.014, 0.24), (0.013, 0.32)), segs=8)
hammer.box("iron", (0.0, 0.0, 0.25), (0.045, 0.075, 0.045))
hammer.turned("iron", (0.0, -0.036, 0.25), ((0.020, 0.0), (0.019, 0.035), (0.027, 0.045), (0.027, 0.066)), segs=10, lean=(math.pi / 2, 0.0, 0.0))
hammer.solid("iron", [(-0.022, 0.036, 0.23), (0.022, 0.036, 0.23), (0.022, 0.036, 0.27), (-0.022, 0.036, 0.27)],
             [(-0.022, 0.105, 0.246), (0.022, 0.105, 0.246), (0.022, 0.105, 0.254), (-0.022, 0.105, 0.254)])
hammer.finish()

"""Kisten: boarded shipping crates with battens, nails, stencilled labels and rope handles; one, and a stack of three."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

BOARDS, GAP, BATTEN, PROUD = 4, 0.012, 0.085, 0.022


def crate(p, center, size, turn, brace=1, label=True, pry=False):
    """Boards all around, battens over the edges, one diagonal brace on each long side."""
    cx, cy, cz = center
    w, d, h = size
    ca, sa = math.cos(turn), math.sin(turn)

    def put(mat, x, y, z, sx, sy, sz, rot=(0.0, 0.0)):
        p.box(mat, (cx + x * ca - y * sa, cy + x * sa + y * ca, cz + z), (sx, sy, sz), rot=(rot[0], rot[1], turn))

    inner = (w - 2 * PROUD, d - 2 * PROUD, h - 2 * PROUD)
    p.box("planks_dark", center, tuple(q - 0.05 for q in inner), rot=(0, 0, turn))
    for k in range(BOARDS):
        z = -inner[2] / 2 + inner[2] * (k + 0.5) / BOARDS
        tall = inner[2] / BOARDS - GAP
        shade = ("planks", "planks", "timber", "planks")[(k + brace) % 4]
        for side in (-1, 1):
            put(shade, 0, side * (inner[1] / 2 - 0.012), z, inner[0], 0.024, tall)
            put(shade, side * (inner[0] / 2 - 0.012), 0, z, 0.024, inner[1] - 0.05, tall)
        y = -inner[1] / 2 + inner[1] * (k + 0.5) / BOARDS
        lift = 0.030 if pry and k == 0 else 0.0
        put(("planks", "timber")[k % 2], 0, y, inner[2] / 2 - 0.010 + lift, inner[0], inner[1] / BOARDS - GAP, 0.024, rot=(0.0, 0.035 if lift else 0.0))
    for side in (-1, 1):
        for end in (-1, 1):
            put("timber", end * (w / 2 - BATTEN / 2), side * (d / 2 - PROUD / 2), 0, BATTEN, PROUD, h)
            put("timber", side * (w / 2 - PROUD / 2), end * (d / 2 - PROUD - BATTEN / 2), 0, PROUD, BATTEN, h)
            put("timber", 0, side * (d / 2 - PROUD / 2), end * (h / 2 - BATTEN / 2), w - 2 * BATTEN, PROUD, BATTEN)
            put("timber", side * (w / 2 - PROUD / 2), 0, end * (h / 2 - BATTEN / 2), PROUD, d - 2 * BATTEN - 2 * PROUD, BATTEN)
        slope = math.atan2(h - 2 * BATTEN, w - 2 * BATTEN)
        put("timber", 0, side * (d / 2 - PROUD / 2 - 0.003), 0, math.hypot(w, h) - 3.1 * BATTEN, PROUD, BATTEN * 0.85, rot=(0.0, brace * side * slope))
        put("timber", side * (w / 2 - BATTEN / 2 - PROUD), 0, h / 2 - PROUD / 2, BATTEN, d - 0.05, PROUD)
        grip = side * (w / 2 + 0.004)
        p.tube("straw", [(cx + grip * ca - y * sa, cy + grip * sa + y * ca, cz + h * 0.20 + z) for y, z in ((-0.10, 0.03), (-0.05, -0.05), (0.05, -0.05), (0.10, 0.03))], 0.012, sides=5)
        for end in (-1, 1):
            for up in (-1, 1):
                put("iron", end * (w / 2 - BATTEN / 2), side * (d / 2 + 0.002), up * (h / 2 - BATTEN / 2), 0.022, 0.008, 0.022)
    if label:
        put("fabric_cream", w * 0.20, -d / 2 - 0.001, h * 0.16, 0.20, 0.006, 0.13)
        put("fabric_red", w * 0.20, -d / 2 - 0.005, h * 0.185, 0.14, 0.004, 0.022)
        put("iron", w * 0.20, -d / 2 - 0.005, h * 0.135, 0.11, 0.004, 0.012)


SINGLE = (0.95, 0.90, 0.875)
STACK = (((-0.50, 0.02, 0.4375), 0.05, 1, True, False), ((0.505, 0.0, 0.4375), -0.06, -1, False, True), ((0.02, 0.01, 1.2875), 0.16, 1, True, False))
p = Dressed("crate")
crate(p, (0.0, 0.0, 0.4375), SINGLE, 0.0, pry=True)
p.finish("furniture/crate.glb")
for target in (None, "furniture/crate_stack.glb"):
    p = Dressed("crates")
    for center, turn, brace, label, pry in STACK:
        crate(p, center, (0.93, 0.92, 0.875) if center[2] < 1.0 else (0.88, 0.84, 0.82), turn, brace, label, pry)
    p.finish(target)

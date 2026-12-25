"""Planetarium: brass mechanical orrery monument with stepped plinth, tilted orbital rings, planets and solar orb."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("orrery")
p.cyl("ashlar_dark", (0, 0, -0.25), 2.65, 2.55, 0.65, segs=16, smooth=False)
p.cyl("ashlar", (0, 0, 0.40), 2.35, 2.15, 0.85, segs=16, smooth=False)
p.cyl("brass", (0, 0, 1.20), 2.25, 2.25, 0.22, segs=16)

p.lathe("brass", (0, 0, 1.40), [
    (0.85, 0.0), (0.62, 0.45), (0.36, 1.60), (0.30, 4.40), (0.58, 5.10), (0.42, 5.50),
], segs=14)
p.cogwheel("brass", (0, 0, 2.35), 1.25, teeth=12, thick=0.20, axis="Z")
p.cogwheel("iron", (0, 0, 3.65), 0.92, teeth=10, thick=0.18, axis="Z")

CZ = 6.95
p.dome("lamp_glow", (0, 0, CZ), 1.05, 1.05, segs=14, rings=5)
p.dome("lamp_glow", (0, 0, CZ), 1.05, -1.05, segs=14, rings=4)

orbits = (
    (3.35, (0.32, 0.14, 0.0), 0.55, 0.48, "copper"),
    (4.55, (-0.28, 0.22, 0.4), 2.15, 0.62, "brass"),
    (5.70, (0.18, -0.34, 0.9), 4.10, 0.54, "copper"),
)
for r, rot, pang, pr, mat in orbits:
    p.torus_ring("brass", (0, 0, CZ), r, 0.10, segs=26, tube_segs=6, rot=rot)
    from mathutils import Euler, Vector
    pos = Vector((math.cos(pang) * r, math.sin(pang) * r, 0.0))
    pos.rotate(Euler(rot, "XYZ"))
    px, py, pz = pos.x, pos.y, CZ + pos.z
    p.beam("iron", (0, 0, CZ), (px, py, pz), 0.07, 0.07)
    p.dome(mat, (px, py, pz), pr, pr, segs=10, rings=4)
    p.dome(mat, (px, py, pz), pr, -pr, segs=10, rings=3)
    p.torus_ring("brass", (px, py, pz), pr * 1.45, 0.04, segs=14, tube_segs=4, rot=(0.4, 0.2, pang))

p.finish(3600)

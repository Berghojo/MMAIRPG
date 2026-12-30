"""The boiler helm of the heavy classes and the town guard: a riveted pot with a barred sight, a grille over the mouth and a relief valve."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from face_helms import CrossHelm, FaceParts
from helm_fittings import SKIN
from plate_kit import Model, finish, sweep

LODS = range(3)


def build(lod):
    parts = FaceParts(Model(lod), lod, CrossHelm(), "PRIMARY", "ACCENT", "STRAP")
    parts.body()
    parts.throat_guard(1, 0.054, 0.038)
    parts.slit(-0.80, 0.80, 0.044, 0.070, "STRAP", frame_radius=0.0060)
    parts.lamp(1)
    if lod == 2:
        return
    guards = [(a, 0.036, 0.078) for a in (-0.60, -0.36, -0.12, 0.12, 0.36, 0.60)]
    parts.add("ACCENT", [sweep(0.0052, parts.helm.line([(a, low), (a, high)], SKIN + 0.007, 2), 5) for a, low, high in guards])
    for side in (-1, 1):
        parts.louvres(side * 0.36, -0.060, 5, 0.17)
        parts.handle(side)
        parts.elbows(side)
        parts.seam(side * 1.62, -0.140, 0.170, 0.070, 8)
    parts.edge_line([(0.0, 0.034), (0.0, -0.150)], 0.0075)
    parts.edge_line([(-3.14, 0.190), (0.0, 0.190), (3.14, 0.190)], 0.0070, count=26)
    parts.rim()
    parts.dial(-1.98, 0.080, 0.019)
    parts.valve(1.98, 0.080, 0.020)


if __name__ == "__main__":
    finish("helm_great", LODS, build)

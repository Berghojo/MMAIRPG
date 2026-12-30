"""The dark steel set's closed helm: a grim beaten face with lamp, gunner's sight, elbow pipes and two looping hoses."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from heavy_helm import HeavyHelm, heavy_face
from plate_kit import Model, finish

LODS = range(3)


def build(lod):
    model = Model(lod)
    parts = heavy_face(model, lod, HeavyHelm(), ("PRIMARY", "ACCENT", "STRAP"))
    parts.throat_guard(3, 0.066, 0.042, lambda a: 0.80 + 0.35 * max(0.0, 1.0 - abs(a) / 0.7))
    for side in (-1, 1):
        parts.drum(side)
        parts.elbows(side)
    parts.lamp(1)
    parts.sight(-1)
    if lod == 2:
        return
    parts.handle(1)
    parts.dial(2.05, 0.030, 0.019)
    parts.louvres(-2.00, 0.050, 4, 0.18)


if __name__ == "__main__":
    finish("helm_knight", LODS, build)

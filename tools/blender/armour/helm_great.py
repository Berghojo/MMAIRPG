"""The boiler helm of the heavy classes and the town guard: a beaten closed face, slotted breathing drums and a relief valve."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from heavy_helm import HeavyHelm, heavy_face
from plate_kit import Model, finish

LODS = range(3)


def build(lod):
    parts = heavy_face(Model(lod), lod, HeavyHelm(), ("PRIMARY", "ACCENT", "STRAP"), bars=3)
    for side in (-1, 1):
        parts.drum(side, hose=False, length=0.034)
        parts.handle(side)
    parts.lamp(1)
    if lod == 2:
        return
    for side in (-1, 1):
        parts.elbows(side)
    parts.dial(-1.98, 0.080, 0.019)
    parts.valve(1.98, 0.080, 0.020)
    parts.nape(-0.020)


if __name__ == "__main__":
    finish("helm_great", LODS, build)

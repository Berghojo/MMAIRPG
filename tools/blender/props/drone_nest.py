import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import blade, frame, lathe, ring, rotate, translate
from mm_steam import rivet

LODS = [{"round": 24, "detail": True}, {"round": 14, "detail": False}, {"round": 8, "detail": False}]

DRUM = [(0, 0.0), (0.2, 0.0), (0.215, 0.012), (0.215, 0.05), (0.19, 0.066), (0.15, 0.07), (0, 0.055)]
PETAL = [(-0.075, 0.0), (0.075, 0.0), (0.05, 0.11), (0.0, 0.14), (-0.05, 0.11)]
PETALS, OPENED_DEGREES = 6, 52


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    upward = frame((0, 0, 0), (0, 1, 0))
    model.add("drum", "METAL", lathe(DRUM, n, upward))
    model.add("rim", "TRIM", ring(0.226, 0.2, 0.024, 0.042, n, upward))
    model.add("core", "GLOW", lathe([(0, 0.05), (0.11, 0.055), (0.1, 0.085), (0, 0.1)], n, upward))
    petals = []
    for k in range(PETALS):
        turn = rotate(360.0 * k / PETALS + 90, "Y") @ translate(0.185, 0.055, 0) @ rotate(-OPENED_DEGREES, "Z")
        petals.append(blade(PETAL, half_thickness=0.007, matrix=turn))
    model.add("petals", "TRIM", petals)
    if d["detail"]:
        model.add("core_ring", "TRIM", ring(0.128, 0.108, 0.06, 0.082, n, upward))
        model.add("lamps", "GLOW", [lathe([(0, 0), (0.014, 0), (0.01, 0.01), (0, 0.012)], 8, frame((0.214 * math.sin(a), 0.016, 0.214 * math.cos(a)), (math.sin(a), 0, math.cos(a))))
                                    for a in (2 * math.pi * k / 6 for k in range(6))])
        model.add("rivets", "METAL", [rivet((0.226 * math.sin(a), 0.033, 0.226 * math.cos(a)), (math.sin(a), 0, math.cos(a)), 0.007)
                                      for a in (2 * math.pi * k / 12 for k in range(12))])


if __name__ == "__main__":
    author("drone_nest", len(LODS), build, views=((0.5, 0.45, 0.7), (-0.7, 0.3, -0.4)), target=(0, 0.08, 0.0), lens=50)

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import lathe, tube
from mm_steam import collar

LODS = [
    {"round": 16, "detail": True},
    {"round": 10, "detail": True},
    {"round": 6, "detail": False},
]

SLUG = [(0, -0.05), (0.014, -0.048), (0.018, -0.03), (0.018, 0.0), (0.016, 0.03), (0.011, 0.06), (0.004, 0.09), (0, 0.1)]
STREAK = [(0, -0.42), (0.004, -0.38), (0.009, -0.25), (0.012, -0.12), (0.014, -0.05), (0, -0.05)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("slug", "TRIM", lathe(SLUG, n))
    model.add("streak", "GLOW", lathe(STREAK, n))
    if d["detail"]:
        model.add("driving_bands", "METAL", [collar(0.0185, z, 0.006, n, 0.0, 0.0) for z in (-0.04, -0.01, 0.02)])


if __name__ == "__main__":
    author("rifle_slug", len(LODS), build, views=((0.35, 0.2, -0.05), (-0.25, 0.2, -0.1)), target=(0, 0, -0.15), lens=50)

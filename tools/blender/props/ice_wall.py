import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import frame, lathe

LODS = [{"sides": 6, "rubble": True}, {"sides": 5, "rubble": True}, {"sides": 4, "rubble": False}]

# x, z, height, girth, lean sideways, lean forward: a wall of 2 m that is stretched to the length of the barrier
SHARDS = [
    (-0.94, 0.02, 1.15, 0.13, -0.32, 0.05), (-0.74, -0.05, 1.75, 0.17, -0.18, -0.06), (-0.5, 0.06, 2.15, 0.19, -0.1, 0.07),
    (-0.24, -0.04, 1.9, 0.18, 0.06, -0.08), (0.02, 0.03, 2.55, 0.22, -0.03, 0.03), (0.29, -0.06, 2.05, 0.18, 0.1, -0.05),
    (0.53, 0.05, 2.3, 0.2, 0.05, 0.08), (0.77, -0.03, 1.6, 0.16, 0.2, -0.04), (0.95, 0.04, 1.05, 0.12, 0.36, 0.06),
]
RUBBLE = [
    (-0.85, 0.2, 0.55, 0.09, -0.35, 0.6), (-0.6, -0.22, 0.7, 0.1, 0.1, -0.6), (-0.36, 0.24, 0.6, 0.1, -0.2, 0.65), (-0.1, -0.24, 0.75, 0.11, -0.1, -0.55),
    (0.15, 0.25, 0.7, 0.11, 0.2, 0.6), (0.42, -0.23, 0.6, 0.1, 0.25, -0.6), (0.66, 0.22, 0.65, 0.1, 0.1, 0.6), (0.88, -0.18, 0.5, 0.08, 0.4, -0.5),
]


def shard(x, z, height, girth, sideways, forward, sides):
    profile = [(0, -0.12), (girth * 0.82, -0.12), (girth, height * 0.28), (girth * 0.78, height * 0.72), (0, height)]
    return lathe(profile, sides, frame((x, 0, z), (sideways, 1, forward)))


def build(model, lod):
    d = LODS[lod]
    model.add("shards", "GLOW", [shard(*s, d["sides"]) for s in SHARDS])
    if d["rubble"]:
        model.add("rubble", "TRIM", [shard(*s, d["sides"] - 1) for s in RUBBLE])


if __name__ == "__main__":
    author("ice_wall", len(LODS), build, views=((0.6, 1.4, 4.2), (-3.0, 1.6, 2.2)), target=(0, 1.0, 0.0), lens=45)

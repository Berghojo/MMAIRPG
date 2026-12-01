"""The Schuetze's long duster (docs/concept/classes_turnaround_all.png, top row): red-brown leather to mid-shin,
fitted over chest and arms, open in front below the belt and split at the back, with a stand collar and a broad belt.
Room is left for the pauldrons, bracers and knee cops that are worn over it."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import ARM, Garment, Hole, across, belt, decimated, fitted, hanging, hanging_binding, hemmed, \
    keep_above, stand_collar, symmetric
from mm_sculpt import smoothstep

NAME = "schuetze_duster_m"
LODS = [
    {"ratio": 0.42, "rows": 26, "cols": 20, "ring": 40, "collar": (5, 16)},
    {"ratio": 0.17, "rows": 12, "cols": 10, "ring": 20, "collar": (2, 8)},
    {"ratio": 0.05, "rows": 4, "cols": 5, "ring": 10, "collar": (0, 0)},
]
WAIST = 1.0
NECK = Hole((0.0, 0.055), (0.088, 0.092), 1.475, 0.45)
WRIST_AT = 0.93
BODY_EASE, SLEEVE_EASE = 0.014, 0.009
SKIRT_TOP, HEM = WAIST + 0.045, 0.27
FRONT_GAP = (0.16, 0.52)
SPLIT_TOP, BACK_GAP = 0.78, 0.16
CLOTH = 0.006
BELT_LOW, BELT_HIGH = WAIST - 0.012, WAIST + 0.052


def coat_body(g):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", WRIST_AT)
    rules = {
        "pelvis": [keep_above(WAIST)], "spine": [keep_above(WAIST), NECK], "chest": [NECK],
        "neck": [NECK], "shoulder": [NECK], "upperarm": [], "forearm": [wrist], "hand": [wrist],
    }
    return fitted(ref, rules, lambda p, base: np.where(np.isin(base, ARM), SLEEVE_EASE, BODY_EASE))


def skirt_span(y):
    depth = smoothstep(SKIRT_TOP, HEM, y)
    back = BACK_GAP * smoothstep(SPLIT_TOP, HEM, y) if y < SPLIT_TOP else 0.0
    return FRONT_GAP[0] + (FRONT_GAP[1] - FRONT_GAP[0]) * depth, math.pi - back


def build(g, lod, settings, body):
    torso_region = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
    coat = hemmed(decimated(body, settings["ratio"]), CLOTH) if lod < 2 else decimated(body, settings["ratio"])
    g.add(lod, "coat", "CLOTH", coat, torso_region)
    skirt, piping = hanging(g.ref, SKIRT_TOP, HEM, settings["rows"], settings["cols"], skirt_span, thickness=CLOTH,
                            piping=("bottom", "first"))
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(SKIRT_TOP, HEM))
    if lod < 2:
        g.add(lod, "piping", "TRIM", symmetric(piping), **hanging_binding(SKIRT_TOP, HEM))
    g.add(lod, "belt", "LEATHER", belt(g.ref, BELT_LOW, BELT_HIGH, settings["ring"], 0.032), ("pelvis", "spine"))
    rows, cols = settings["collar"]
    if rows:
        g.add(lod, "collar", "CLOTH", symmetric(stand_collar(NECK, rows, cols, 0.075, 0.018, 0.34, BODY_EASE)),
              ("neck", "chest", "shoulder"))


def main():
    g = Garment(NAME, "m", len(LODS))
    body = coat_body(g)
    print(f"coat body: {len(body.v)} vertices, {body.triangles()} triangles")
    for lod, settings in enumerate(LODS):
        build(g, lod, settings, body)
    g.export()


if __name__ == "__main__":
    main()

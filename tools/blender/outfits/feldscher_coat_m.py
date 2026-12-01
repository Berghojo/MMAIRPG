"""The Feldscher's surgeon coat (docs/concept/classes_turnaround_all.png, fourth row): a white coat to the shins with
red-edged skirts open in front over a red apron, split at the back, a stand collar and a broad belt. Pauldrons,
bracers and knee guards are worn over it."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Garment, Hole, belt, finished, hanging, hanging_binding, jacket, \
    stand_collar, symmetric
from mm_sculpt import smoothstep

NAME = "feldscher_coat_m"
WAIST = 1.0
NECK = Hole((0.0, 0.055), (0.086, 0.09), 1.49, 0.45)
CLOTH = 0.006
SKIRT_TOP, HEM = WAIST + 0.04, 0.3
APRON_HEM = 0.4
SPLIT_TOP = 0.8


def skirt_span(y):
    depth = smoothstep(SKIRT_TOP, HEM, y)
    back = 0.14 * smoothstep(SPLIT_TOP, HEM, y) if y < SPLIT_TOP else 0.0
    return 0.3 + 0.35 * depth, math.pi - back


def apron_span(y):
    return 0.0, 0.3 + 0.06 * smoothstep(SKIRT_TOP, APRON_HEM, y)


def build(g, lod, settings, body):
    rows, cols = settings["rows"], settings["cols"]
    g.add(lod, "coat", "CLOTH", finished(body, lod, settings, CLOTH), TORSO_REGION)
    skirt, edge = hanging(g.ref, SKIRT_TOP, HEM, rows, cols, skirt_span, ease=0.03, flare=0.08, thickness=CLOTH,
                          piping=("bottom", "first") if lod < 2 else (), piping_width=0.03)
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(SKIRT_TOP, HEM))
    if edge:
        g.add(lod, "skirt_edge", "CLOTH2", symmetric(edge), **hanging_binding(SKIRT_TOP, HEM))
    apron, trim = hanging(g.ref, SKIRT_TOP, APRON_HEM, max(rows * 2 // 3, 3), max(cols // 3, 2), apron_span,
                          ease=0.024, flare=0.02, thickness=0.004, piping=("bottom", "last") if lod < 2 else ())
    g.add(lod, "apron", "CLOTH2", symmetric(apron), **hanging_binding(SKIRT_TOP, APRON_HEM))
    if trim:
        g.add(lod, "apron_trim", "TRIM", symmetric(trim), **hanging_binding(SKIRT_TOP, APRON_HEM))
    g.add(lod, "belt", "LEATHER", belt(g.ref, WAIST - 0.01, WAIST + 0.05, settings["ring"], 0.04), ("pelvis", "spine"))
    collar_rows, collar_cols = settings["collar"]
    if collar_rows:
        g.add(lod, "collar", "CLOTH", symmetric(stand_collar(NECK, collar_rows, collar_cols, 0.06, 0.012, 0.3, 0.014)),
              ("neck", "chest", "shoulder"))


def main():
    g = Garment(NAME, "m", len(LODS))
    body = jacket(g.ref, NECK, WAIST, ease=0.015)
    for lod, settings in enumerate(LODS):
        build(g, lod, settings, body)
    g.export()


if __name__ == "__main__":
    main()

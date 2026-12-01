"""The Bollwerk's padded undersuit (docs/concept/classes_turnaround_all.png, third row): a quilted arming coat with
long sleeves under the plate, and a long tabard falling before and behind from the belt to below the knees, edged
in brass. The cuirass, pauldrons, vambraces and cuisses are worn over it."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Garment, Hole, belt, finished, hanging, hanging_binding, jacket, symmetric
from mm_sculpt import smoothstep

NAME = "bollwerk_undersuit_m"
NECK = Hole((0.0, 0.055), (0.09, 0.094), 1.48, 0.4)
HEM = 0.9
PADDING = 0.008
TABARD_TOP, TABARD_HEM = 1.02, 0.4
TABARD_WIDTH = 0.36


def front_span(y):
    return 0.0, TABARD_WIDTH + 0.1 * smoothstep(TABARD_TOP, TABARD_HEM, y)


def back_span(y):
    return math.pi - TABARD_WIDTH - 0.12 * smoothstep(TABARD_TOP, TABARD_HEM, y), math.pi


def build(g, lod, settings, body):
    rows, cols = max(settings["rows"] * 2 // 3, 3), max(settings["cols"] // 3, 2)
    g.add(lod, "arming_coat", "CLOTH", finished(body, lod, settings, PADDING), TORSO_REGION)
    for name, span in (("front", front_span), ("back", back_span)):
        cloth, edge = hanging(g.ref, TABARD_TOP, TABARD_HEM, rows, cols, span, ease=0.05, flare=0.03, thickness=0.006,
                              piping=("bottom", "last" if name == "front" else "first") if lod < 2 else (),
                              piping_width=0.018)
        g.add(lod, f"{name}_tabard", "CLOTH", symmetric(cloth), **hanging_binding(TABARD_TOP, TABARD_HEM))
        if edge:
            g.add(lod, f"{name}_edge", "TRIM", symmetric(edge), **hanging_binding(TABARD_TOP, TABARD_HEM))
    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.98, 1.05, settings["ring"], 0.05), ("pelvis", "spine"))


def main():
    g = Garment(NAME, "m", len(LODS))
    body = jacket(g.ref, NECK, HEM, ease=0.02, sleeve_ease=0.014)
    for lod, settings in enumerate(LODS):
        build(g, lod, settings, body)
    g.export()


if __name__ == "__main__":
    main()

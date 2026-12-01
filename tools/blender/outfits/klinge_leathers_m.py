"""The Klinge's leathers (docs/concept/classes_turnaround_all.png, bottom row): a close leather jerkin to the hips
with long sleeves, a red scarf wound round the neck, and red cloth panels hanging before and behind from a broad
belt. Pauldrons, bracers and greaves are worn over it."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Garment, Hole, belt, finished, hanging, hanging_binding, jacket, \
    stand_collar, symmetric
from mm_sculpt import smoothstep

NAME = "klinge_leathers_m"
NECK = Hole((0.0, 0.055), (0.084, 0.088), 1.5, 0.4)
HEM, TILT = 0.9, -0.2
LEATHER = 0.005
PANEL_TOP, PANEL_HEM = 1.0, 0.5
PANEL_WIDTH = 0.34


def front_span(y):
    return 0.0, PANEL_WIDTH + 0.08 * smoothstep(PANEL_TOP, PANEL_HEM, y)


def back_span(y):
    return math.pi - PANEL_WIDTH - 0.06 * smoothstep(PANEL_TOP, PANEL_HEM, y), math.pi


def build(g, lod, settings, body):
    rows, cols = max(settings["rows"] // 2, 3), max(settings["cols"] // 4, 2)
    g.add(lod, "jerkin", "LEATHER", finished(body, lod, settings, LEATHER), TORSO_REGION)
    for name, span in (("front", front_span), ("back", back_span)):
        cloth, edge = hanging(g.ref, PANEL_TOP, PANEL_HEM, rows, cols, span, ease=0.03, flare=0.02, thickness=0.004,
                              piping=("bottom",) if lod < 2 else ())
        g.add(lod, f"{name}_panel", "CLOTH2", symmetric(cloth), **hanging_binding(PANEL_TOP, PANEL_HEM))
        if edge:
            g.add(lod, f"{name}_edge", "TRIM", symmetric(edge), **hanging_binding(PANEL_TOP, PANEL_HEM))
    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.97, 1.03, settings["ring"], 0.034), ("pelvis", "spine"))
    collar_rows, collar_cols = settings["collar"]
    scarf = stand_collar(NECK, max(collar_rows, 1), max(collar_cols, 6), 0.07, 0.05, 0.0, 0.02, thickness=0.01,
                         back_rise=0.0)
    g.add(lod, "scarf", "CLOTH2", symmetric(scarf), ("neck", "chest", "shoulder"))


def main():
    g = Garment(NAME, "m", len(LODS))
    body = jacket(g.ref, NECK, HEM, ease=0.011, sleeve_ease=0.008, tilt=TILT)
    for lod, settings in enumerate(LODS):
        build(g, lod, settings, body)
    g.export()


if __name__ == "__main__":
    main()

"""The female Klinge's sleek dark-leather assassin corset, crimson cowl scarf & pointed layered battle-skirt panels
(docs/concept/classes_lineup_ingame.png, classes_turnaround_all.png)."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import Garment, LODS, Hole, belt, belt_buckle, corset_panel, corset_straps, hanging, hanging_binding, stand_collar, symmetric
from mm_sculpt import smoothstep

NAME = "klinge_bustier_f"
CLOTH = 0.005


def build(g, lod, settings):
    rows, cols = settings["rows"], settings["cols"]
    c_rows = max(rows // 2, 4)
    c_cols = max(cols, 10)
    bodice, trim = corset_panel(g.ref, top_y=1.356, bot_y=1.158, rows=c_rows, cols=c_cols, ease=0.0105,
                                plunge=0.092, waist_dip=0.036, thickness=0.0048, piping_width=0.011)
    g.add(lod, "bodice", "LEATHER", symmetric(bodice), ("spine", "chest"))
    if lod < 2:
        g.add(lod, "bodice_trim", "TRIM", symmetric(trim), ("spine", "chest"))
        straps = corset_straps(g.ref, top_y=1.358, neck_y=1.476, width=0.016, ease=0.011)
        g.add(lod, "straps", "LEATHER", symmetric(straps), ("chest", "shoulder", "neck"))

    skirt_top, hem = 1.025, 0.36

    def side_span(y):
        depth = smoothstep(skirt_top, hem, y)
        return 0.94 + 0.16 * depth, 2.66 + 0.14 * depth

    def pointed_hem(a):
        return hem + 0.16 * abs(math.sin((a - 0.95) * 2.4))

    panels, edge = hanging(g.ref, skirt_top, hem, rows, max(cols * 2 // 3, 4), side_span, ease=0.022, flare=0.046,
                           thickness=CLOTH, piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.013,
                           pleats=0.014 if lod < 2 else 0.0, pleat_freq=8.5, hem_curve=pointed_hem)
    g.add(lod, "battle_panels", "CLOTH2", symmetric(panels), **hanging_binding(skirt_top, hem))
    if edge:
        g.add(lod, "panel_trim", "TRIM", symmetric(edge), **hanging_binding(skirt_top, hem))

    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.975, 1.036, settings["ring"], 0.024), ("pelvis", "spine"))
    g.add(lod, "sash", "CLOTH2", belt(g.ref, 1.028, 1.050, settings["ring"], 0.020), ("pelvis", "spine"))
    if lod < 2:
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 1.006, 0.038, 0.032, 0.032), ("pelvis", "spine"))

    collar_rows, collar_cols = settings["collar"]
    neck = Hole((0.0, 0.068), (0.062, 0.065), 1.515, 0.32)
    scarf = stand_collar(neck, max(collar_rows, 2), max(collar_cols, 8), 0.046, 0.010, 0.0, 0.008, thickness=0.009,
                         back_rise=0.0)
    g.add(lod, "scarf", "CLOTH2", symmetric(scarf), ("neck", "chest"))


def main():
    g = Garment(NAME, "f", len(LODS))
    for lod, settings in enumerate(LODS):
        build(g, lod, settings)
    g.export()


if __name__ == "__main__":
    main()

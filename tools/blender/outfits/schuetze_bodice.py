"""The female Schuetze's steampunk corseted bodice & open-front pleated duster tails
(docs/concept/classes_lineup_ingame.png, classes_turnaround_all.png)."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import Garment, LODS, belt, belt_buckle, corset_panel, corset_straps, hanging, hanging_binding, symmetric
from mm_sculpt import smoothstep

NAME = "schuetze_bodice_f"
CLOTH = 0.0055


def build(g, lod, settings):
    rows, cols = settings["rows"], settings["cols"]
    c_rows = max(rows // 2, 4)
    c_cols = max(cols, 10)
    bodice, trim = corset_panel(g.ref, top_y=1.352, bot_y=1.158, rows=c_rows, cols=c_cols, ease=0.0095,
                                plunge=0.088, waist_dip=0.036, thickness=0.005, piping_width=0.011)
    g.add(lod, "bodice", "LEATHER", symmetric(bodice), ("spine", "chest"))
    if lod < 2:
        g.add(lod, "bodice_trim", "TRIM", symmetric(trim), ("spine", "chest"))
        straps = corset_straps(g.ref, top_y=1.355, neck_y=1.475, width=0.017, ease=0.011)
        g.add(lod, "straps", "LEATHER", symmetric(straps), ("chest", "shoulder", "neck"))

    skirt_top, hem, split_top = 1.03, 0.30, 0.84

    def skirt_span(y):
        depth = smoothstep(skirt_top, hem, y)
        back = 0.24 * smoothstep(split_top, hem, y) if y < split_top else 0.0
        return 0.96 + 0.28 * depth, math.pi - back

    def hem_curve(a):
        return hem + 0.14 * math.exp(-((a - 1.0) / 0.42) ** 2) + 0.042 * abs(math.sin((a - 0.95) * 4.5)) - 0.03 * max(0.0, -math.cos(a))

    skirt, piping = hanging(g.ref, skirt_top, hem, rows, cols, skirt_span, ease=0.025, flare=0.072, thickness=CLOTH,
                            piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.016,
                            pleats=0.016 if lod < 2 else 0.0, pleat_freq=7.5, hem_curve=hem_curve)
    g.add(lod, "tails", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, hem))
    if piping:
        g.add(lod, "tails_trim", "TRIM", symmetric(piping), **hanging_binding(skirt_top, hem))

    lining, _ = hanging(g.ref, skirt_top - 0.01, hem + 0.03, max(rows // 2, 3), max(cols // 2, 4), skirt_span,
                        ease=0.018, flare=0.060, thickness=0.003, hem_curve=lambda a: hem_curve(a) + 0.03)
    if lod < 2:
        g.add(lod, "lining", "CLOTH2", symmetric(lining), **hanging_binding(skirt_top, hem))
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 1.005, 0.038, 0.032, 0.030), ("pelvis", "spine"))
    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.975, 1.038, settings["ring"], 0.022), ("pelvis", "spine"))


def main():
    g = Garment(NAME, "f", len(LODS))
    for lod, settings in enumerate(LODS):
        build(g, lod, settings)
    g.export()


if __name__ == "__main__":
    main()

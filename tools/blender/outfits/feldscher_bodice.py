"""The female Feldscher's tailored ivory-and-gold apothecary corset & pleated crimson-lined swallowtail battle-skirt
(docs/concept/classes_lineup_ingame.png, classes_turnaround_all.png)."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import Garment, LODS, belt, belt_buckle, corset_panel, corset_straps, hanging, hanging_binding, symmetric
from mm_sculpt import smoothstep

NAME = "feldscher_bodice_f"
CLOTH = 0.0055


def build(g, lod, settings):
    rows, cols = settings["rows"], settings["cols"]
    c_rows = max(rows // 2, 4)
    c_cols = max(cols, 10)
    bodice, trim = corset_panel(g.ref, top_y=1.358, bot_y=1.162, rows=c_rows, cols=c_cols, ease=0.0115,
                                plunge=0.072, waist_dip=0.034, thickness=0.005, piping_width=0.012)
    g.add(lod, "bodice", "CLOTH", symmetric(bodice), ("spine", "chest"))
    if lod < 2:
        g.add(lod, "bodice_trim", "TRIM", symmetric(trim), ("spine", "chest"))
        straps = corset_straps(g.ref, top_y=1.360, neck_y=1.476, width=0.018, ease=0.012)
        g.add(lod, "straps", "CLOTH", symmetric(straps), ("chest", "shoulder", "neck"))

    skirt_top, hem, split_top = 1.03, 0.28, 0.84

    def skirt_span(y):
        depth = smoothstep(skirt_top, hem, y)
        back = 0.20 * smoothstep(split_top, hem, y) if y < split_top else 0.0
        return 0.82 + 0.36 * depth, math.pi - back

    def hem_curve(a):
        return hem + 0.13 * math.exp(-((a - 0.85) / 0.42) ** 2) + 0.040 * abs(math.sin((a - 0.85) * 4.5)) - 0.02 * max(0.0, -math.cos(a))

    skirt, edge = hanging(g.ref, skirt_top, hem, rows, cols, skirt_span, ease=0.032, flare=0.076, thickness=CLOTH,
                          piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.022,
                          pleats=0.017 if lod < 2 else 0.0, pleat_freq=7.5, hem_curve=hem_curve)
    g.add(lod, "coat_skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, hem))
    if edge:
        g.add(lod, "skirt_edge", "CLOTH2", symmetric(edge), **hanging_binding(skirt_top, hem))

    lining, _ = hanging(g.ref, skirt_top - 0.01, hem + 0.03, max(rows // 2, 3), max(cols // 2, 4), skirt_span,
                        ease=0.024, flare=0.064, thickness=0.003, hem_curve=lambda a: hem_curve(a) + 0.03)
    if lod < 2:
        g.add(lod, "lining", "CLOTH2", symmetric(lining), **hanging_binding(skirt_top, hem))
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 1.008, 0.038, 0.032, 0.032), ("pelvis", "spine"))
    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.975, 1.038, settings["ring"], 0.024), ("pelvis", "spine"))
    g.add(lod, "sash", "CLOTH2", belt(g.ref, 1.030, 1.052, settings["ring"], 0.020), ("pelvis", "spine"))


def main():
    g = Garment(NAME, "f", len(LODS))
    for lod, settings in enumerate(LODS):
        build(g, lod, settings)
    g.export()


if __name__ == "__main__":
    main()

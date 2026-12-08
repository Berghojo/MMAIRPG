"""The female Bollwerk's Gothic-Baroque armoured bustier & sweeping gold-trimmed split battle-cloak skirt
(docs/concept/classes_lineup_ingame.png, classes_turnaround_all.png)."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import Garment, LODS, belt, belt_buckle, corset_panel, corset_straps, hanging, hanging_binding, symmetric
from mm_sculpt import smoothstep

NAME = "bollwerk_bustier_f"
CLOTH = 0.006


def build(g, lod, settings):
    rows, cols = settings["rows"], settings["cols"]
    c_rows = max(rows // 2, 4)
    c_cols = max(cols, 10)
    bodice, trim = corset_panel(g.ref, top_y=1.360, bot_y=1.158, rows=c_rows, cols=c_cols, ease=0.0135,
                                plunge=0.074, waist_dip=0.038, thickness=0.006, piping_width=0.013)
    g.add(lod, "plate_bodice", "METAL", symmetric(bodice), ("spine", "chest"))
    if lod < 2:
        g.add(lod, "bodice_trim", "TRIM", symmetric(trim), ("spine", "chest"))
        straps = corset_straps(g.ref, top_y=1.362, neck_y=1.478, width=0.020, ease=0.014)
        g.add(lod, "plate_straps", "METAL", symmetric(straps), ("chest", "shoulder", "neck"))
        g.add(lod, "chest_core", "GLOW", belt_buckle(g.ref, 1.255, 0.019, 0.021, 0.022, centre_y=1.24), ("chest", "spine"))

    skirt_top, hem, split_top = 1.03, 0.27, 0.85

    def skirt_span(y):
        depth = smoothstep(skirt_top, hem, y)
        back = 0.22 * smoothstep(split_top, hem, y) if y < split_top else 0.0
        return 1.06 + 0.16 * depth, math.pi - back

    def hem_curve(a):
        return hem + 0.12 * math.exp(-((a - 1.06) / 0.45) ** 2) + 0.048 * abs(math.sin((a - 1.0) * 4.2))

    skirt, piping = hanging(g.ref, skirt_top, hem, rows, cols, skirt_span, ease=0.030, flare=0.078, thickness=CLOTH,
                            piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.020,
                            pleats=0.018 if lod < 2 else 0.0, pleat_freq=7.0, hem_curve=hem_curve)
    g.add(lod, "war_skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, hem))
    if piping:
        g.add(lod, "skirt_trim", "TRIM", symmetric(piping), **hanging_binding(skirt_top, hem))

    g.add(lod, "belt", "LEATHER", belt(g.ref, 0.975, 1.042, settings["ring"], 0.026), ("pelvis", "spine"))
    if lod < 2:
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 1.008, 0.044, 0.038, 0.035), ("pelvis", "spine"))


def main():
    g = Garment(NAME, "f", len(LODS))
    for lod, settings in enumerate(LODS):
        build(g, lod, settings)
    g.export()


if __name__ == "__main__":
    main()

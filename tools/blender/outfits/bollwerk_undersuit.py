"""The Bollwerk's padded undersuit (docs/concept/classes_turnaround_all.png, third row): a quilted arming coat with
long sleeves under the plate, and a long tabard falling before and behind from the belt to below the knees, edged
in brass. A heavy cape hangs from the shoulders over the backplate to the ankles and spreads wider than the legs, so it
shows on both sides from the front. The cuirass, pauldrons, vambraces and cuisses are worn over the coat.

Run:  python -I bollwerk_undersuit.py [out_dir]   sculpt bodies (<name>_{m,f}.mmm/.mmb, three LODs)
      python -I bollwerk_undersuit.py --glb       client bodies (assets/models/outfits/undersuit_{m,f}.glb)"""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import HANGING_BONES, LODS, TORSO_REGION, Hole, around, belt, belt_buckle, edge_band, export_sculpt, finished, \
    hanging, hanging_binding, jacket, merge, panel, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "bollwerk_undersuit"
SLUG, CLASS = "undersuit", "bollwerk"
HIDE = ()
PADDING = 0.008
TABARD_WIDTH = 0.38
CAPE_REGION = ("chest",) + HANGING_BONES
CAPE_ANCHOR = [(1.05, 0.0), (0.8, 0.45), (0.2, 0.75)]
CAPE_THICKNESS = 0.007
CAPE_FOLD = 0.024
CAPE_FOLDS = 3.5
CAPE_HEIGHT = (1.47, 1.40, 1.28, 1.00, 0.60, 0.17)
CAPE_HALF_WIDTH = (0.155, 0.20, 0.235, 0.29, 0.37, 0.47)
CAPE_BACK = (-0.090, -0.170, -0.222, -0.235, -0.250, -0.285)
CAPE_WRAP = (0.055, 0.085, 0.10, 0.11, 0.12, 0.13)
CAPE_CORNER_DROP = 0.05
FITS = {
    "sculpt_m": SimpleNamespace(neck=Hole((0.0, 0.055), (0.09, 0.094), 1.48, 0.4), hem=0.9, tabard_top=1.02,
                                tabard_hem=0.40, tail_hem=0.30, split_top=0.84, belt=(0.98, 1.06)),
    "sculpt_f": SimpleNamespace(neck=Hole((0.0, 0.063), (0.088, 0.092), 1.501, 0.4), hem=0.91, tabard_top=1.03,
                                tabard_hem=0.40, tail_hem=0.32, split_top=0.85, belt=(0.99, 1.06)),
    "glb_m": SimpleNamespace(neck=Hole((0.0, 0.0), (0.086, 0.086), 1.55, 0.3), hem=0.93, tabard_top=1.06,
                             tabard_hem=0.44, tail_hem=0.35, split_top=0.88, belt=(1.02, 1.09)),
    "glb_f": SimpleNamespace(neck=Hole((0.0, 0.0), (0.08, 0.082), 1.55, 0.3), hem=0.93, tabard_top=1.06,
                             tabard_hem=0.44, tail_hem=0.35, split_top=0.88, belt=(1.02, 1.09)),
}


def cape_grid(rows, cols):
    """Left half of the cape: rows from the shoulders to the hem, columns from the spine to the front edge."""
    down = CAPE_HEIGHT[::-1]
    u = np.linspace(0.0, 1.0, cols + 1)
    grid = []
    for y in np.linspace(CAPE_HEIGHT[0], CAPE_HEIGHT[-1], rows + 1):
        fall = (CAPE_HEIGHT[0] - y) / (CAPE_HEIGHT[0] - CAPE_HEIGHT[-1])
        half_width, back, wrap = (np.interp(y, down, curve[::-1]) for curve in (CAPE_HALF_WIDTH, CAPE_BACK, CAPE_WRAP))
        fold = CAPE_FOLD * fall ** 0.7 * (np.cos(2 * math.pi * CAPE_FOLDS * u) - 1.0)
        drop = CAPE_CORNER_DROP * fall ** 3 * (u ** 4 - 0.4 * np.abs(np.sin(math.pi * CAPE_FOLDS * u)))
        grid.append(np.stack([half_width * u, y - drop, back + wrap * u ** 2 + fold], axis=1))
    return grid


def cape(rows, cols, trimmed):
    grid = cape_grid(rows, cols)
    outward = around(1.0)
    cloth = panel(grid, CAPE_THICKNESS, outward, open_cols=([False] * rows, None))
    if not trimmed:
        return cloth, None
    bands = [panel(edge_band(grid, edge, 0.022, CAPE_THICKNESS * 0.5, outward), 0.0022, outward) for edge in ("top", "bottom", "last")]
    return cloth, merge(*bands)


def build(g, lod, settings, body, fit):
    def front_span(y):
        return 0.0, TABARD_WIDTH + 0.06 * smoothstep(fit.tabard_top, fit.tabard_hem, y)

    def front_hem(a):
        return fit.tabard_hem + 0.075 * (a / max(TABARD_WIDTH + 0.06, 0.1)) ** 1.4

    def back_span(y):
        depth = smoothstep(fit.tabard_top, fit.tail_hem, y)
        vent = 0.20 * smoothstep(fit.split_top, fit.tail_hem, y) if y < fit.split_top else 0.0
        return 1.32 - 0.22 * depth, math.pi - vent

    def back_hem(a):
        return fit.tail_hem + 0.055 * math.exp(-((a - 1.3) / 0.42) ** 2) + 0.046 * abs(math.sin((a - 1.2) * 4.5))

    rows, cols = max(settings["rows"] * 2 // 3, 3), max(settings["cols"] // 3, 2)
    g.add(lod, "arming_coat", "CLOTH", finished(body, lod, settings, PADDING), TORSO_REGION)
    front_cloth, front_edge = hanging(g.ref, fit.tabard_top, fit.tabard_hem, rows, cols, front_span, ease=0.052,
                                      flare=0.028, thickness=0.006, piping=("bottom", "last") if lod < 2 else (),
                                      piping_width=0.020, hem_curve=front_hem)
    g.add(lod, "front_tabard", "CLOTH", symmetric(front_cloth), **hanging_binding(fit.tabard_top, fit.tabard_hem))
    if front_edge:
        g.add(lod, "front_edge", "TRIM", symmetric(front_edge), **hanging_binding(fit.tabard_top, fit.tabard_hem))
    back_cols = max(settings["cols"] * 2 // 3, 4)
    back_cloth, back_edge = hanging(g.ref, fit.tabard_top, fit.tail_hem, settings["rows"], back_cols, back_span,
                                    ease=0.054, flare=0.078, thickness=0.006,
                                    piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.020,
                                    pleats=0.018 if lod < 2 else 0.0, pleat_freq=6.5, hem_curve=back_hem)
    g.add(lod, "back_tabard", "CLOTH", symmetric(back_cloth), **hanging_binding(fit.tabard_top, fit.tail_hem))
    if back_edge:
        g.add(lod, "back_edge", "TRIM", symmetric(back_edge), **hanging_binding(fit.tabard_top, fit.tail_hem))
    cape_cloth, cape_edge = cape(max(settings["rows"] // 2, 4), max(settings["cols"] * 7 // 10, 4), lod < 2)
    cape_binding = dict(region=CAPE_REGION, region_y=(0.62, 1.6), anchor="pelvis", anchor_curve=CAPE_ANCHOR)
    g.add(lod, "cape", "CLOTH", symmetric(cape_cloth), **cape_binding)
    if cape_edge:
        g.add(lod, "cape_edge", "TRIM", symmetric(cape_edge), **cape_binding)
    g.add(lod, "belt", "LEATHER", belt(g.ref, *fit.belt, settings["ring"], 0.048), ("pelvis", "spine"))
    if lod < 2:
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 0.5 * (fit.belt[0] + fit.belt[1]), 0.048, 0.042, 0.056), ("pelvis", "spine"))


def make(g, key, lods):
    fit = FITS[key]
    body = jacket(g.ref, fit.neck, fit.hem, ease=0.02, sleeve_ease=0.014)
    for lod, settings in enumerate(lods):
        build(g, lod, settings, body, fit)


def main():
    if "--glb" in arguments():
        from mm_garment_glb import export_both
        export_both(SLUG, CLASS, HIDE, make)
        return
    export_sculpt(NAME, make)


if __name__ == "__main__":
    main()

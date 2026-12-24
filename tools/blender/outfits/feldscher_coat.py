"""The Feldscher's surgeon coat (docs/concept/classes_turnaround_all.png, fourth row): a white coat to the shins with
red-edged skirts open in front over a red apron, split at the back, a stand collar and a broad belt. Pauldrons,
bracers and knee guards are worn over it.

Run:  python -I feldscher_coat.py [out_dir]   sculpt bodies (<name>_{m,f}.mmm/.mmb, three LODs)
      python -I feldscher_coat.py --glb       client bodies (assets/models/outfits/field_coat_{m,f}.glb)"""
import math
import os
import sys
from types import SimpleNamespace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Hole, belt, belt_buckle, export_sculpt, finished, front_lapels, hanging, \
    hanging_binding, jacket, stand_collar, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "feldscher_coat"
SLUG, CLASS = "field_coat", "feldscher"
HIDE = ("upper_arms", "forearms")
CLOTH = 0.006
FITS = {
    "sculpt_m": SimpleNamespace(waist=1.0, neck=Hole((0.0, 0.062), (0.094, 0.084), 1.492, 0.34), hem=0.29, apron_hem=0.40,
                                split_top=0.80, lapel_top=1.42),
    "sculpt_f": SimpleNamespace(waist=1.01, neck=Hole((0.0, 0.063), (0.084, 0.088), 1.511, 0.45), hem=0.29,
                                apron_hem=0.40, split_top=0.80, lapel_top=1.44),
    "glb_m": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.084, 0.084), 1.55, 0.3), hem=0.31, apron_hem=0.42,
                             split_top=0.82, lapel_top=1.47),
    "glb_f": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.078, 0.08), 1.55, 0.3), hem=0.31, apron_hem=0.42,
                             split_top=0.82, lapel_top=1.47),
}


def build(g, lod, settings, body, fit):
    skirt_top = fit.waist + 0.04

    def skirt_span(y):
        depth = smoothstep(skirt_top, fit.hem, y)
        back = 0.16 * smoothstep(fit.split_top, fit.hem, y) if y < fit.split_top else 0.0
        return 0.28 + 0.38 * depth, math.pi - back

    def apron_span(y):
        return 0.0, 0.28 + 0.06 * smoothstep(skirt_top, fit.apron_hem, y)

    def hem_curve(a):
        return fit.hem + 0.034 * math.exp(-((a - 0.5) / 0.45) ** 2) + 0.030 * abs(math.sin((a - 0.4) * 4.5)) - 0.015 * max(0.0, -math.cos(a))

    rows, cols = settings["rows"], settings["cols"]
    g.add(lod, "coat", "CLOTH", finished(body, lod, settings, CLOTH), TORSO_REGION)
    skirt, edge = hanging(g.ref, skirt_top, fit.hem, rows, cols, skirt_span, ease=0.043, flare=0.066, thickness=CLOTH,
                          piping=("bottom", "first", "last") if lod < 2 else (), piping_width=0.024,
                          pleats=0.016 if lod < 2 else 0.0, pleat_freq=7.0, hem_curve=hem_curve)
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, fit.hem))
    if edge:
        g.add(lod, "skirt_edge", "CLOTH2", symmetric(edge), **hanging_binding(skirt_top, fit.hem))
    apron, trim = hanging(g.ref, skirt_top, fit.apron_hem, max(rows * 2 // 3, 3), max(cols // 3, 2), apron_span,
                          ease=0.024, flare=0.022, thickness=0.004, piping=("bottom", "last") if lod < 2 else (), piping_width=0.014)
    g.add(lod, "apron", "CLOTH2", symmetric(apron), **hanging_binding(skirt_top, fit.apron_hem))
    if trim:
        g.add(lod, "apron_trim", "TRIM", symmetric(trim), **hanging_binding(skirt_top, fit.apron_hem))
    if lod < 2:
        lapel, lapel_trim = front_lapels(g.ref, fit.lapel_top + 0.025, fit.waist + 0.06, rows=8 if lod == 0 else 4, cols=4 if lod == 0 else 2,
                                         top_a0=0.22, top_a1=0.64, bot_a0=0.08, bot_a1=0.22, ease=0.022, piping_width=0.011)
        g.add(lod, "lapel", "CLOTH2", symmetric(lapel), ("spine", "chest"))
        g.add(lod, "lapel_trim", "TRIM", symmetric(lapel_trim), ("spine", "chest"))
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, fit.waist + 0.02, 0.040, 0.034, 0.036), ("pelvis", "spine"))
    g.add(lod, "belt", "LEATHER", belt(g.ref, fit.waist - 0.012, fit.waist + 0.052, settings["ring"], 0.028),
          ("pelvis", "spine"))
    collar_rows, collar_cols = settings["collar"]
    if collar_rows:
        g.add(lod, "collar", "CLOTH",
              symmetric(stand_collar(fit.neck, collar_rows, collar_cols, 0.080, 0.022, 0.48, 0.014, back_rise=0.10)),
              ("neck", "chest", "shoulder"))


def make(g, key, lods):
    fit = FITS[key]
    body = jacket(g.ref, fit.neck, fit.waist, ease=0.015)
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

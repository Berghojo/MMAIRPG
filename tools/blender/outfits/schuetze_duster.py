"""The Schuetze's long duster (docs/concept/classes_turnaround_all.png, top row): red-brown leather to mid-shin,
fitted over chest and arms, open in front below the belt and split at the back, with a stand collar and a broad belt.
Room is left for the pauldrons, bracers and knee cops that are worn over it.

Run:  python -I schuetze_duster.py [out_dir]   sculpt bodies (<name>_{m,f}.mmm/.mmb, three LODs)
      python -I schuetze_duster.py --glb       client bodies human_{m,f}.glb (assets/models/outfits/duster_{m,f}.glb)"""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import ARM, LODS, Hole, across, belt, belt_buckle, decimated, export_sculpt, fitted, front_lapels, \
    hanging, hanging_binding, hemmed, keep_above, stand_collar, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "schuetze_duster"
SLUG, CLASS = "duster", "schuetze"
HIDE = ("upper_arms", "forearms")
CLOTH = 0.006
FRONT_GAP = (0.16, 0.56)
BACK_GAP = 0.24
FITS = {
    "sculpt_m": SimpleNamespace(waist=1.0, neck=Hole((0.0, 0.055), (0.088, 0.092), 1.475, 0.45), wrist_at=0.93,
                                body_ease=0.014, sleeve_ease=0.009, hem=0.26, split_top=0.80, lapel_top=1.41),
    "sculpt_f": SimpleNamespace(waist=1.01, neck=Hole((0.0, 0.063), (0.086, 0.09), 1.496, 0.45), wrist_at=0.93,
                                body_ease=0.016, sleeve_ease=0.009, hem=0.26, split_top=0.80, lapel_top=1.43),
    "glb_m": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.084, 0.084), 1.548, 0.3), wrist_at=0.9,
                             body_ease=0.014, sleeve_ease=0.011, hem=0.29, split_top=0.8, lapel_top=1.46),
    "glb_f": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.078, 0.08), 1.548, 0.3), wrist_at=0.9,
                             body_ease=0.014, sleeve_ease=0.011, hem=0.29, split_top=0.8, lapel_top=1.46),
}


def coat_body(g, fit):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", fit.wrist_at)
    rules = {
        "pelvis": [keep_above(fit.waist)], "spine": [keep_above(fit.waist), fit.neck], "chest": [fit.neck],
        "neck": [fit.neck], "shoulder": [fit.neck], "upperarm": [], "forearm": [wrist], "hand": [wrist],
    }
    return fitted(ref, rules, lambda p, base: np.where(np.isin(base, ARM), fit.sleeve_ease, fit.body_ease))


def build(g, lod, settings, body, fit):
    skirt_top = fit.waist + 0.045

    def skirt_span(y):
        depth = smoothstep(skirt_top, fit.hem, y)
        back = BACK_GAP * smoothstep(fit.split_top, fit.hem, y) if y < fit.split_top else 0.0
        return FRONT_GAP[0] + (FRONT_GAP[1] - FRONT_GAP[0]) * depth, math.pi - back

    def hem_curve(a):
        return fit.hem + 0.038 * math.exp(-((a - 0.35) / 0.45) ** 2) + 0.034 * abs(math.sin((a - 0.4) * 4.5)) - 0.020 * max(0.0, -math.cos(a))

    torso_region = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
    coat = hemmed(decimated(body, settings["ratio"]), CLOTH) if lod < 2 else decimated(body, settings["ratio"])
    g.add(lod, "coat", "CLOTH", coat, torso_region)
    skirt, piping = hanging(g.ref, skirt_top, fit.hem, settings["rows"], settings["cols"], skirt_span, ease=0.046, flare=0.070,
                            thickness=CLOTH, piping=("bottom", "first", "last"), piping_width=0.016,
                            pleats=0.016 if lod < 2 else 0.0, pleat_freq=7.0, hem_curve=hem_curve)
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, fit.hem))
    if lod < 2:
        g.add(lod, "piping", "TRIM", symmetric(piping), **hanging_binding(skirt_top, fit.hem))
        lapel, lapel_trim = front_lapels(g.ref, fit.lapel_top + 0.025, fit.waist + 0.06, rows=8 if lod == 0 else 4, cols=4 if lod == 0 else 2,
                                         top_a0=0.22, top_a1=0.68, bot_a0=0.08, bot_a1=0.22, ease=fit.body_ease + 0.008, piping_width=0.010)
        g.add(lod, "lapel", "LEATHER", symmetric(lapel), ("spine", "chest"))
        g.add(lod, "lapel_trim", "TRIM", symmetric(lapel_trim), ("spine", "chest"))
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, fit.waist + 0.02, 0.042, 0.036, 0.036), ("pelvis", "spine"))
    g.add(lod, "belt", "LEATHER", belt(g.ref, fit.waist - 0.014, fit.waist + 0.054, settings["ring"], 0.024),
          ("pelvis", "spine"))
    rows, cols = settings["collar"]
    if rows:
        g.add(lod, "collar", "CLOTH", symmetric(stand_collar(fit.neck, rows, cols, 0.062, 0.014, 0.38, fit.body_ease, back_rise=0.08)),
              ("neck", "chest", "shoulder"))


def make(g, key, lods):
    fit = FITS[key]
    body = coat_body(g, fit)
    print(f"coat body: {len(body.v)} vertices, {body.triangles()} triangles")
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

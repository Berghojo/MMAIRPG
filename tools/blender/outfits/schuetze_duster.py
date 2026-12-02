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

from mm_garment import ARM, LODS, Hole, across, belt, decimated, export_sculpt, fitted, hanging, hanging_binding, \
    hemmed, keep_above, stand_collar, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "schuetze_duster"
SLUG, CLASS = "duster", "schuetze"
HIDE = ("upper_arms", "forearms")
CLOTH = 0.006
FRONT_GAP = (0.16, 0.52)
BACK_GAP = 0.22
FITS = {
    "sculpt_m": SimpleNamespace(waist=1.0, neck=Hole((0.0, 0.055), (0.088, 0.092), 1.475, 0.45), wrist_at=0.93,
                                body_ease=0.014, sleeve_ease=0.009, hem=0.27, split_top=0.78),
    "sculpt_f": SimpleNamespace(waist=1.01, neck=Hole((0.0, 0.063), (0.086, 0.09), 1.496, 0.45), wrist_at=0.93,
                                body_ease=0.016, sleeve_ease=0.009, hem=0.27, split_top=0.78),
    "glb_m": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.084, 0.084), 1.548, 0.3), wrist_at=0.9,
                             body_ease=0.014, sleeve_ease=0.011, hem=0.29, split_top=0.8),
    "glb_f": SimpleNamespace(waist=1.04, neck=Hole((0.0, 0.0), (0.078, 0.08), 1.548, 0.3), wrist_at=0.9,
                             body_ease=0.014, sleeve_ease=0.011, hem=0.29, split_top=0.8),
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

    torso_region = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
    coat = hemmed(decimated(body, settings["ratio"]), CLOTH) if lod < 2 else decimated(body, settings["ratio"])
    g.add(lod, "coat", "CLOTH", coat, torso_region)
    skirt, piping = hanging(g.ref, skirt_top, fit.hem, settings["rows"], settings["cols"], skirt_span, ease=0.028, flare=0.042,
                            thickness=CLOTH, piping=("bottom", "first", "last"))
    g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, fit.hem))
    if lod < 2:
        g.add(lod, "piping", "TRIM", symmetric(piping), **hanging_binding(skirt_top, fit.hem))
    g.add(lod, "belt", "LEATHER", belt(g.ref, fit.waist - 0.012, fit.waist + 0.052, settings["ring"], 0.022),
          ("pelvis", "spine"))
    rows, cols = settings["collar"]
    if rows:
        g.add(lod, "collar", "CLOTH", symmetric(stand_collar(fit.neck, rows, cols, 0.075, 0.018, 0.34, fit.body_ease)),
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

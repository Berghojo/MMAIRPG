"""The Klinge's leathers (docs/concept/classes_turnaround_all.png, bottom row): a close leather jerkin to the hips
with long sleeves, a red scarf wound round the neck, and red cloth panels hanging before and behind from a broad
belt. Pauldrons, bracers and greaves are worn over it.

Run:  python -I klinge_leathers.py [out_dir]   sculpt bodies (<name>_{m,f}.mmm/.mmb, three LODs)
      python -I klinge_leathers.py --glb       client bodies (assets/models/outfits/leathers_{m,f}.glb)"""
import math
import os
import sys
from types import SimpleNamespace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Hole, belt, belt_buckle, export_sculpt, finished, hanging, hanging_binding, jacket, \
    stand_collar, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "klinge_leathers"
SLUG, CLASS = "leathers", "klinge"
HIDE = ("upper_arms", "forearms")
TILT = -0.2
LEATHER = 0.005
PANEL_WIDTH = 0.34
FITS = {
    "sculpt_m": SimpleNamespace(neck=Hole((0.0, 0.055), (0.084, 0.088), 1.5, 0.4), hem=0.9, panel_top=1.0,
                                panel_hem=0.44, belt=(0.97, 1.04)),
    "sculpt_f": SimpleNamespace(neck=Hole((0.0, 0.063), (0.082, 0.086), 1.521, 0.4), hem=0.91, panel_top=1.01,
                                panel_hem=0.46, belt=(0.98, 1.04)),
    "glb_m": SimpleNamespace(neck=Hole((0.0, 0.0), (0.082, 0.082), 1.555, 0.3), hem=0.93, panel_top=1.04,
                             panel_hem=0.52, belt=(1.01, 1.07)),
    "glb_f": SimpleNamespace(neck=Hole((0.0, 0.0), (0.076, 0.078), 1.555, 0.3), hem=0.93, panel_top=1.04,
                             panel_hem=0.52, belt=(1.01, 1.07)),
}


def build(g, lod, settings, body, fit):
    def front_span(y):
        return 0.0, PANEL_WIDTH + 0.06 * smoothstep(fit.panel_top, fit.panel_hem, y)

    def side_span(y):
        depth = smoothstep(fit.panel_top, fit.panel_hem, y)
        return 1.15 - 0.14 * depth, 2.55 + 0.20 * depth

    def back_span(y):
        return math.pi - PANEL_WIDTH - 0.12 * smoothstep(fit.panel_top, fit.panel_hem, y), math.pi

    def pointed_hem(a):
        return fit.panel_hem + 0.14 * abs(math.sin((a - 0.9) * 2.3))

    rows, cols = max(settings["rows"] * 2 // 3, 3), max(settings["cols"] // 2, 3)
    g.add(lod, "jerkin", "LEATHER", finished(body, lod, settings, LEATHER), TORSO_REGION)
    for name, span, ease, flare in (
        ("front", front_span, 0.030, 0.020),
        ("side", side_span, 0.034, 0.042),
        ("back", back_span, 0.034, 0.028),
    ):
        cloth, edge = hanging(g.ref, fit.panel_top, fit.panel_hem, rows, cols, span, ease=ease, flare=flare,
                              thickness=0.0045, piping=("bottom", "first", "last") if lod < 2 and name == "side" else (("bottom",) if lod < 2 else ()),
                              piping_width=0.013, pleats=0.012 if lod < 2 and name == "side" else 0.0, pleat_freq=8.5,
                              hem_curve=pointed_hem if name == "side" else None)
        g.add(lod, f"{name}_panel", "CLOTH2", symmetric(cloth), **hanging_binding(fit.panel_top, fit.panel_hem))
        if edge:
            g.add(lod, f"{name}_edge", "TRIM", symmetric(edge), **hanging_binding(fit.panel_top, fit.panel_hem))
    g.add(lod, "belt", "LEATHER", belt(g.ref, *fit.belt, settings["ring"], 0.034), ("pelvis", "spine"))
    if lod < 2:
        g.add(lod, "buckle", "TRIM", belt_buckle(g.ref, 0.5 * (fit.belt[0] + fit.belt[1]), 0.042, 0.036, 0.042), ("pelvis", "spine"))
    collar_rows, collar_cols = settings["collar"]
    scarf = stand_collar(fit.neck, max(collar_rows, 2), max(collar_cols, 8), 0.052, 0.014, 0.0, 0.018, thickness=0.012,
                         back_rise=0.0)
    g.add(lod, "scarf", "CLOTH2", symmetric(scarf), ("neck", "chest", "shoulder"))


def make(g, key, lods):
    fit = FITS[key]
    body = jacket(g.ref, fit.neck, fit.hem, ease=0.011, sleeve_ease=0.008, tilt=TILT)
    for lod, settings in enumerate(lods):
        build(g, lod, settings, body, fit)


def main():
    if "--glb" in arguments():
        from mm_garment_glb import export_both
        export_both(SLUG, CLASS, HIDE, make, main="leather")
        return
    export_sculpt(NAME, make)


if __name__ == "__main__":
    main()

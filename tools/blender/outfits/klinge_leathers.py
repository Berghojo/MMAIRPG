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

from mm_garment import LODS, TORSO_REGION, Hole, belt, export_sculpt, finished, hanging, hanging_binding, jacket, \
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
                                panel_hem=0.5, belt=(0.97, 1.03)),
    "sculpt_f": SimpleNamespace(neck=Hole((0.0, 0.063), (0.082, 0.086), 1.521, 0.4), hem=0.91, panel_top=1.01,
                                panel_hem=0.5, belt=(0.98, 1.04)),
    "glb_m": SimpleNamespace(neck=Hole((0.0, 0.0), (0.082, 0.082), 1.555, 0.3), hem=0.93, panel_top=1.04,
                             panel_hem=0.52, belt=(1.01, 1.07)),
    "glb_f": SimpleNamespace(neck=Hole((0.0, 0.0), (0.076, 0.078), 1.555, 0.3), hem=0.93, panel_top=1.04,
                             panel_hem=0.52, belt=(1.01, 1.07)),
}


def build(g, lod, settings, body, fit):
    def front_span(y):
        return 0.0, PANEL_WIDTH + 0.08 * smoothstep(fit.panel_top, fit.panel_hem, y)

    def back_span(y):
        return math.pi - PANEL_WIDTH - 0.06 * smoothstep(fit.panel_top, fit.panel_hem, y), math.pi

    rows, cols = max(settings["rows"] // 2, 3), max(settings["cols"] // 4, 2)
    g.add(lod, "jerkin", "LEATHER", finished(body, lod, settings, LEATHER), TORSO_REGION)
    for name, span in (("front", front_span), ("back", back_span)):
        cloth, edge = hanging(g.ref, fit.panel_top, fit.panel_hem, rows, cols, span, ease=0.03, flare=0.02,
                              thickness=0.004, piping=("bottom",) if lod < 2 else ())
        g.add(lod, f"{name}_panel", "CLOTH2", symmetric(cloth), **hanging_binding(fit.panel_top, fit.panel_hem))
        if edge:
            g.add(lod, f"{name}_edge", "TRIM", symmetric(edge), **hanging_binding(fit.panel_top, fit.panel_hem))
    g.add(lod, "belt", "LEATHER", belt(g.ref, *fit.belt, settings["ring"], 0.034), ("pelvis", "spine"))
    collar_rows, collar_cols = settings["collar"]
    scarf = stand_collar(fit.neck, max(collar_rows, 1), max(collar_cols, 6), 0.07, 0.05, 0.0, 0.02, thickness=0.01,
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

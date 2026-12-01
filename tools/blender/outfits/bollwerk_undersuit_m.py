"""The Bollwerk's padded undersuit (docs/concept/classes_turnaround_all.png, third row): a quilted arming coat with
long sleeves under the plate, and a long tabard falling before and behind from the belt to below the knees, edged
in brass. The cuirass, pauldrons, vambraces and cuisses are worn over it.

Run:  python -I bollwerk_undersuit_m.py [out_dir]   sculpt body (.mmm/.mmb, three LODs)
      python -I bollwerk_undersuit_m.py --glb       client bodies (assets/models/outfits/undersuit_{m,f}.glb)"""
import math
import os
import sys
from types import SimpleNamespace

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import LODS, TORSO_REGION, Garment, Hole, belt, finished, hanging, hanging_binding, jacket, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

NAME = "bollwerk_undersuit_m"
SLUG, CLASS = "undersuit", "bollwerk"
HIDE = ()
PADDING = 0.008
TABARD_WIDTH = 0.36
FITS = {
    "sculpt": SimpleNamespace(neck=Hole((0.0, 0.055), (0.09, 0.094), 1.48, 0.4), hem=0.9, tabard_top=1.02,
                              tabard_hem=0.4, belt=(0.98, 1.05)),
    "glb_m": SimpleNamespace(neck=Hole((0.0, 0.0), (0.086, 0.086), 1.55, 0.3), hem=0.93, tabard_top=1.06,
                             tabard_hem=0.42, belt=(1.02, 1.09)),
    "glb_f": SimpleNamespace(neck=Hole((0.0, 0.0), (0.08, 0.082), 1.55, 0.3), hem=0.93, tabard_top=1.06,
                             tabard_hem=0.42, belt=(1.02, 1.09)),
}


def build(g, lod, settings, body, fit):
    def front_span(y):
        return 0.0, TABARD_WIDTH + 0.1 * smoothstep(fit.tabard_top, fit.tabard_hem, y)

    def back_span(y):
        return math.pi - TABARD_WIDTH - 0.12 * smoothstep(fit.tabard_top, fit.tabard_hem, y), math.pi

    rows, cols = max(settings["rows"] * 2 // 3, 3), max(settings["cols"] // 3, 2)
    g.add(lod, "arming_coat", "CLOTH", finished(body, lod, settings, PADDING), TORSO_REGION)
    for name, span in (("front", front_span), ("back", back_span)):
        cloth, edge = hanging(g.ref, fit.tabard_top, fit.tabard_hem, rows, cols, span, ease=0.05, flare=0.03,
                              thickness=0.006,
                              piping=("bottom", "last" if name == "front" else "first") if lod < 2 else (),
                              piping_width=0.018)
        g.add(lod, f"{name}_tabard", "CLOTH", symmetric(cloth), **hanging_binding(fit.tabard_top, fit.tabard_hem))
        if edge:
            g.add(lod, f"{name}_edge", "TRIM", symmetric(edge), **hanging_binding(fit.tabard_top, fit.tabard_hem))
    g.add(lod, "belt", "LEATHER", belt(g.ref, *fit.belt, settings["ring"], 0.05), ("pelvis", "spine"))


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
    g = Garment(NAME, "m", len(LODS))
    make(g, "sculpt", LODS)
    g.export()


if __name__ == "__main__":
    main()

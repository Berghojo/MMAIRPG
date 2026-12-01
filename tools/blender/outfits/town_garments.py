"""The townsfolk's everyday clothes for the client bodies (assets/models/outfits/<slug>_{m,f}.glb): the tops and
legwear the NPC wardrobes and the district wardrobes (game/content/npc_wardrobe.cpp) pick, any class may wear.
Each garment is fitted to the glb reference body, skinned and unwrapped by mm_garment_glb, in the neutral town
palette the dye masks recolour per wearer.

Run:  python -I town_garments.py [slug ...]   (default: all)"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_garment import ARM, Hole, across, belt, bodice, finished, fitted, hanging, hanging_binding, jacket, \
    keep_below, stand_collar, symmetric
from mm_kit import arguments
from mm_sculpt import smoothstep

CLASS = "town"
TORSO = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
UPPER = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm")
LEGS = ("pelvis", "spine", "thigh", "shin")
ARMS_HIDDEN = ("upper_arms", "forearms")


def neck_hole(g, front_drop=0.0, wide=0.0):
    """The neck hole on the glb bodies, its front lowered by front_drop metres and widened by `wide`."""
    rx = (0.082 if g.gender == "m" else 0.076) + wide
    rz = (0.084 if g.gender == "m" else 0.078) + wide
    return Hole((0.0, 0.0), (rx, rz), 1.552, 0.3 + front_drop / max(rz, 1e-6))


def shell(g, settings, lod, body, slot, name, thickness, region=TORSO):
    g.add(lod, name, slot, finished(body, lod, settings, thickness), region)


def shirt(g, key, lods):
    body = jacket(g.ref, neck_hole(g, 0.02), 0.93, wrist_at=0.9, ease=0.009, sleeve_ease=0.01)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH", "shirt", 0.004)
        rows, cols = settings["collar"]
        if rows:
            g.add(lod, "collar", "CLOTH", symmetric(stand_collar(neck_hole(g, 0.02), rows, cols, 0.03, 0.02, 0.22, 0.008,
                                                                 thickness=0.003)), ("neck", "chest", "shoulder"))


def rags(g, key, lods):
    hem = 0.86
    body = jacket(g.ref, neck_hole(g, 0.03, 0.006), hem, ease=0.02, sleeve_cap=0.72, tilt=-0.12)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH", "tunic", 0.004, UPPER)
        g.add(lod, "cord", "LEATHER", belt(g.ref, 0.99, 1.02, settings["ring"], 0.03, thickness=0.006),
              ("pelvis", "spine"))


def waistcoat(g, key, lods):
    neck = Hole((0.0, 0.05), (0.09 if g.gender == "m" else 0.084, 0.13), 1.57, 2.0)
    body = jacket(g.ref, neck, 0.95, ease=0.012, sleeveless=True, tilt=-0.15)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH", "waistcoat", 0.005, UPPER)


def street_jacket(g, key, lods):
    neck = neck_hole(g, 0.05, 0.004)
    body = jacket(g.ref, neck, 0.9, wrist_at=0.9, ease=0.016, sleeve_ease=0.013)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "LEATHER", "jacket", 0.005)
        rows, cols = settings["collar"]
        if rows:
            g.add(lod, "collar", "LEATHER", symmetric(stand_collar(neck, rows, cols, 0.05, 0.05, 0.3, 0.016)),
                  ("neck", "chest", "shoulder"))


def greatcoat(g, key, lods):
    neck = neck_hole(g, 0.01, 0.004)
    waist, hem = 1.04, 0.34
    skirt_top = waist + 0.04
    body = jacket(g.ref, neck, waist, wrist_at=0.92, ease=0.02, sleeve_ease=0.016)

    def skirt_span(y):
        depth = smoothstep(skirt_top, hem, y)
        return 0.02 + 0.1 * depth, math.pi

    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH", "coat", 0.007)
        skirt, edge = hanging(g.ref, skirt_top, hem, settings["rows"], settings["cols"], skirt_span, ease=0.04,
                              flare=0.1, thickness=0.007, piping=("first",), piping_width=0.02)
        g.add(lod, "skirt", "CLOTH", symmetric(skirt), **hanging_binding(skirt_top, hem))
        g.add(lod, "placket", "CLOTH2", symmetric(edge), **hanging_binding(skirt_top, hem))
        rows, cols = settings["collar"]
        if rows:
            g.add(lod, "collar", "CLOTH", symmetric(stand_collar(neck, rows, cols, 0.085, 0.045, 0.32, 0.02)),
                  ("neck", "chest", "shoulder"))


def work_apron(g, key, lods):
    top, hem = 1.06, 0.42
    body = jacket(g.ref, neck_hole(g, 0.02), 0.93, wrist_at=0.42, ease=0.009, sleeve_ease=0.012)

    def apron_span(y):
        return 0.0, 1.0 + 0.12 * smoothstep(top, hem, y)

    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH2", "shirt", 0.004)
        apron, _ = hanging(g.ref, top, hem, settings["rows"], max(settings["cols"] // 2, 3), apron_span, ease=0.03,
                           flare=0.03, thickness=0.005)
        g.add(lod, "apron", "LEATHER", symmetric(apron), **hanging_binding(top, hem))
        g.add(lod, "strings", "LEATHER", belt(g.ref, top - 0.03, top, settings["ring"], 0.03, thickness=0.004),
              ("pelvis", "spine"))


def corset(g, key, lods):
    neck = neck_hole(g, 0.05, 0.03)
    chemise = jacket(g.ref, neck, 0.92, ease=0.007, sleeve_cap=0.55)
    stays = bodice(g.ref, 1.36 if g.gender == "f" else 1.3, 0.94, ease=0.017, top_tilt=-0.4)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, chemise, "CLOTH2", "chemise", 0.003, UPPER)
        shell(g, settings, lod, stays, "CLOTH", "stays", 0.006, ("pelvis", "spine", "chest"))


def legwear(g, hem_at, ease):
    """Trousers from the waist down both legs to hem_at along the shin."""
    waist = keep_below(1.06)
    hem = across(g.ref, "shin_l", "foot_l", hem_at)
    rules = {"pelvis": [waist], "spine": [waist], "thigh": [], "shin": [hem]}
    return fitted(g.ref, rules, lambda p, base: np.full(len(p), ease))


def trousers(g, key, lods):
    body = legwear(g, 0.86, 0.012)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH2", "trousers", 0.004, LEGS)
        g.add(lod, "belt", "LEATHER", belt(g.ref, 1.02, 1.06, settings["ring"], 0.022, thickness=0.006),
              ("pelvis", "spine"))


def breeches(g, key, lods):
    body = legwear(g, 0.2, 0.016)
    for lod, settings in enumerate(lods):
        shell(g, settings, lod, body, "CLOTH", "breeches", 0.004, LEGS)
        g.add(lod, "belt", "LEATHER", belt(g.ref, 1.02, 1.06, settings["ring"], 0.026, thickness=0.006),
              ("pelvis", "spine"))


def skirt(g, key, lods):
    top, hem = 1.04, 0.3
    for lod, settings in enumerate(lods):
        cloth, _ = hanging(g.ref, top, hem, settings["rows"], settings["cols"], lambda y: (0.0, math.pi), ease=0.02,
                           flare=0.12, thickness=0.004)
        g.add(lod, "skirt", "CLOTH", symmetric(cloth), **hanging_binding(top, hem))
        g.add(lod, "waistband", "CLOTH2", belt(g.ref, top - 0.01, top + 0.035, settings["ring"], 0.024),
              ("pelvis", "spine"))


GARMENTS = {
    "shirt": (shirt, ARMS_HIDDEN, "cloth"),
    "rags": (rags, (), "cloth"),
    "waistcoat": (waistcoat, (), "cloth"),
    "street_jacket": (street_jacket, ARMS_HIDDEN, "leather"),
    "greatcoat": (greatcoat, ARMS_HIDDEN, "cloth"),
    "work_apron": (work_apron, ("upper_arms",), "leather"),
    "corset": (corset, (), "cloth"),
    "trousers": (trousers, ("thighs",), "cloth2"),
    "breeches": (breeches, ("thighs",), "cloth"),
    "skirt": (skirt, (), "cloth"),
}


def main():
    from mm_garment_glb import export_both
    chosen = [a for a in arguments() if a in GARMENTS] or list(GARMENTS)
    for slug in chosen:
        make, hide, kind = GARMENTS[slug]
        export_both(slug, CLASS, hide, make, main=kind)


if __name__ == "__main__":
    main()

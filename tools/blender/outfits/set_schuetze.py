"""The Schuetze's set after docs/concept/schuetze_klassenwahl.png: oxblood long coat with brown leather sleeves
and crossed belts, dark leather trousers, buckled boots with turned-down cuffs, brass shoulder, forearm and knee plates.

The other classes reuse these patterns; set_classes.py exports all of them."""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from set_kit import chevrons, fields, lamed_tube, pointed, mirrored_cells, DENSITY, OUT, UP, FRONT, SCROLL, Limb, SetGarment, Trunk, border, both, box, buckle, cog, studs, embroidery, gem_plate, loft, merge, reduced, refined, rim, unit
from mm_garment import Hole, across, fitted, keep_above, keep_below, panel
import set_heroine as heroine

FITS = {
    "m": SimpleNamespace(waist=1.03, neck=Hole((0.0, 0.062), (0.080, 0.078), 1.500, 0.34), collar_top=0.105, open_chest=None,
                         hem=0.36, pauldron=1.0, belt_drop=0.045, flare=1.0, slant=0.03, coat=560),
    "f": SimpleNamespace(waist=1.02, neck=Hole((0.0, 0.066), (0.070, 0.074), 1.512, 0.45), collar_top=0.085, open_chest=0.10,
                         hem=0.40, pauldron=0.80, belt_drop=0.040, flare=1.75, slant=0.03, coat=600),
}
LODS = range(3)
SLEEVE_SPLIT = 0.62


def coat(g, fit):
    (open_coat if heroine.wears_open_cut(g) else closed_coat)(g, fit)


def open_coat(g, fit):
    """The women's cut: an armoured top and long gloves; the coat itself hangs from the low belt."""
    heroine.armoured_top(g, fit)
    heroine.long_gloves(g)
    hips, chest = Trunk(g.ref, 1.0), heroine.chest_trunk(g)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in LODS:
        tails(g, lod, fit, hips, heroine.SKIRT_OPENING)
        bodice(g, lod, fit, chest)
        g.soft(lod, "belt", "CLOTH2", hips.band(lambda a: fit.waist, 0.058, 0.026), ("pelvis", "spine"))
        if lod == 2:
            continue
        heroine.arm_rings(g, lod)
        forearm_armour(g, lod, fore, (BRACER,))
        collar(g, lod, fit)
        g.soft(lod, "belt_buckle", "TRIM", buckle(hips.frame(fit.waist, 0.0, 0.040), 0.044, 0.038), ("pelvis", "spine"))
        if lod == 0:
            hip_cog(g, lod, fit, hips)
        slung_belt(g, lod, fit, hips)


def forearm_armour(g, lod, fore, plates):
    g.soft(lod, "cuff", "TRIM", both(fore.band(0.90, 0.030, 0.017)), ("forearm",))
    g.soft(lod, "gauntlet", "LEATHER", both(fore.tube([(0.30, 0.016), (0.34, 0.026), (0.84, 0.020), (0.87, 0.012)])), ("forearm",))
    g.rigid(lod, "bracer", "TRIM", bracer(fore, plates), "forearm")
    g.rigid(lod, "bracer_rim", "TRIM", bracer_rims(fore, plates), "forearm")
    if lod < 2 and g.look.get("bracer", "TRIM"):
        g.rigid(lod, "bracer_fields", g.look.get("bracer", "TRIM"), merge(*[fields(fore.plate_grid(stations, ridge), chevrons(2, 0.12, 0.88, 0.13, 0.47, 0.03), fore.outward, 0.005, 0.007) for stations, ridge in plates]), "forearm")


def slung_belt(g, lod, fit, hips):
    g.soft(lod, "low_belt", "CLOTH2", hips.band(lambda a: fit.waist - 0.072 - fit.belt_drop * math.sin(a), 0.052, 0.038), ("pelvis", "spine", "thigh"),
           region_y=(0.86, 1.1), anchor="pelvis", anchor_curve=[(0.0, 0.8), (2.0, 0.8)])
    pouches(g, lod, fit, hips)


def hip_cog(g, lod, fit, hips):
    g.rigid(lod, "hip_cog", "TRIM", cog(hips.frame(fit.waist - 0.085, 0.62, 0.066), 0.050, 11), "pelvis", ("pelvis", "spine"), mirrored=False)
    hub = hips.frame(fit.waist - 0.085, 0.62, 0.060)
    g.rigid(lod, "hip_cog_hub", "TRIM", gem_plate(ring_round(*seat(hub), 0.017), hub[1][2], 0.012, 0.5), "pelvis", ("pelvis", "spine"), mirrored=False)


def closed_coat(g, fit):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", 0.95)
    elbow_up = across(ref, "upperarm_l", "forearm_l", SLEEVE_SPLIT)
    body = fitted(ref, {"pelvis": [keep_above(0.93)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck],
                        "upperarm": [across(ref, "upperarm_l", "forearm_l", 0.44)]}, lambda p, base: 0.016)
    upper_sleeve = fitted(ref, {"shoulder": [across(ref, "upperarm_l", "forearm_l", 0.22, False)], "upperarm": [across(ref, "upperarm_l", "forearm_l", 0.22, False), elbow_up]},
                          lambda p, base: 0.022)
    sleeve = fitted(ref, {"upperarm": [across(ref, "upperarm_l", "forearm_l", SLEEVE_SPLIT - 0.06, False)], "forearm": [wrist], "hand": [wrist]},
                    lambda p, base: 0.013)
    glove = fitted(ref, {"forearm": [across(ref, "forearm_l", "hand_l", 0.88, False)], "hand": []}, lambda p, base: 0.006, smooth=6)
    hips, chest = Trunk(ref, 1.0), Trunk(ref, 1.25, ("pelvis", "spine", "chest"), 0.06)
    upper, fore = Limb(ref, "upperarm_l", "forearm_l"), Limb(ref, "forearm_l", "hand_l")
    for lod in LODS:
        g.soft(lod, "coat", "LEATHER", reduced(body, DENSITY * fit.coat), ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm"))
        g.soft(lod, "upper_sleeve", "CLOTH", reduced(upper_sleeve, DENSITY * 180), ("shoulder", "upperarm"))
        g.soft(lod, "sleeve", "LEATHER", reduced(sleeve, DENSITY * 300), ("upperarm", "forearm"))
        g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 760), ("forearm", "hand"))
        tails(g, lod, fit, hips)
        g.soft(lod, "belt", "CLOTH2", hips.band(lambda a: fit.waist, 0.058, 0.026), ("pelvis", "spine"))
        if lod == 2:
            continue
        for t in (SLEEVE_SPLIT, 0.80):
            g.soft(lod, "sleeve_band_" + ("low" if t > 0.7 else "high"), "CLOTH", both(upper.band(t, 0.050, 0.019)), ("upperarm",))
        forearm_armour(g, lod, fore, (BRACER, ELBOW_GUARD))
        collar(g, lod, fit)
        front(g, lod, fit, hips, chest)
        coat_armour(g, lod, fit, chest, upper)
        slung_belt(g, lod, fit, hips)


COAT_PLATE = mirrored_cells([[(0.10, 0.08), (0.46, 0.06), (0.46, 0.34), (0.10, 0.40)], [(0.10, 0.47), (0.46, 0.41), (0.46, 0.64), (0.12, 0.70)], [(0.12, 0.76), (0.46, 0.70), (0.46, 0.92), (0.20, 0.92)]])


def coat_armour(g, lod, fit, chest, upper):
    """Steel over the coat: a breastplate, a plate between the shoulder blades and lames round the upper arms."""
    region = ("pelvis", "spine", "chest")
    low = fit.waist + 0.045
    for name, stops, middle in (("chest_plate", [(1.462, 0.50, 0.026), (1.400, 0.94, 0.030), (1.310, 1.16, 0.032), (1.200, 1.20, 0.030), (low, 0.98, 0.026)], 0.0),
                                ("back_plate", [(1.466, 0.56, 0.028), (1.400, 1.00, 0.032), (1.300, 1.30, 0.032), (1.200, 1.50, 0.028), (low, 1.40, 0.022)], math.pi)):
        shares = np.linspace(-1.0, 1.0, 21)
        point = 0.034 * np.maximum(1.0 - np.abs(shares) / 0.55, 0.0)
        rows = refined(stops, 4)
        grid = np.array([[chest.point(y - p * (1.0 - 2.2 * k / (len(rows) - 1)) ** 2, middle + s * half, ease + 0.010 * (1.0 - abs(s)) ** 1.5) for s, p in zip(shares, point)] for k, (y, half, ease) in enumerate(rows)])
        g.soft(lod, name, "METAL", panel(grid, 0.009, chest.outward), region)
        g.soft(lod, name + "_fields", "METAL", fields(grid, COAT_PLATE, chest.outward, 0.007), region)
        g.soft(lod, name + "_rim", "TRIM", rim(grid, 0.010, chest.outward, lift=0.004, thick=0.007), region)
    g.rigid(lod, "arm_lames", "METAL", lamed_tube(upper, 0.32, 0.86, 4, (0.026, 0.022)), "upperarm")


def tails(g, lod, fit, hips, opening=0.0):
    """`opening` moves the front edges towards the sides."""
    top, hem = fit.waist - 0.01, fit.hem
    knee = (top + hem) / 2
    cols = 5
    rows = [(top, top, 0.42 + opening, 3.02, 0.022), (0.86, 0.86, 0.52 + opening, 2.96, 0.040), (knee, knee, 0.66 + opening, 2.88, 0.060 * fit.flare),
            (hem - fit.slant, hem + 0.02 + fit.slant, 0.80 + opening, 2.76, 0.095 * fit.flare)]
    grid, cloth = hips.tail(rows, cols)
    binding = dict(region=("pelvis", "spine", "thigh"), region_y=(0.62, 1.2), anchor="pelvis", anchor_curve=[(top, 0.0), (0.8, 0.35), (hem, 0.6)])
    g.soft(lod, "tail", "CLOTH", both(cloth), **binding)
    if lod == 2:
        return
    edges = [border(grid, edge, 0.022, hips.outward) for edge in ("first", "last", "bottom")]
    g.soft(lod, "tail_trim", "TRIM", both(merge(*edges)), **binding)
    if lod == 0:
        along = np.asarray(grid)[2:-1:2, 1]
        g.soft(lod, "tail_studs", "TRIM", both(studs(along + hips.outward(along) / np.linalg.norm(hips.outward(along), axis=1, keepdims=True) * 0.004, hips.outward)), **binding)
    if g.look.get("apron", "METAL") and not heroine.wears_open_cut(g):
        tasset, _ = hips.tail([(top, top, 0.03, 0.62, 0.028), (0.93, 0.93, 0.03, 0.66, 0.034), (0.84, 0.84, 0.06, 0.62, 0.042)], 2)
        tasset = pointed(tasset, 0.050)
        g.soft(lod, "tasset", "METAL", both(panel(tasset, 0.009, hips.outward)), **binding)
        g.soft(lod, "tasset_fields", "METAL", both(fields(tasset, chevrons(2, 0.14, 0.84, 0.12, 0.47, 0.05), hips.outward, 0.007)), **binding)
        g.soft(lod, "tasset_rim", "TRIM", both(rim(tasset, 0.009, hips.outward, ("first", "last", "bottom"), 0.003, 0.006)), **binding)
    if lod == 0:
        g.soft(lod, "embroidery", "TRIM", both(embroidery(grid, SCROLL, 0.013, hips.outward)), **binding)


def collar(g, lod, fit):
    hole = fit.neck
    angles = np.linspace(0.42, math.pi, 15)
    rows = []
    for t, flare in ((0.0, 0.012), (0.55, 0.016), (1.0, 0.034)):
        x = (hole.radii[0] + flare) * np.sin(angles)
        z = hole.centre[1] + (hole.radii[1] + flare) * np.cos(angles)
        x[-1] = 0.0
        rows.append(np.stack([x, hole.top - hole.tilt * (z - hole.centre[1]) - 0.018 + fit.collar_top * t * (1.0 - 0.12 * np.cos(angles)), z], axis=1))

    def outward(p):
        return np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - hole.centre[1]], axis=1)

    region = ("neck", "chest", "shoulder")
    g.soft(lod, "collar", "CLOTH", both(panel(rows, 0.007, outward)), region)
    g.soft(lod, "collar_trim", "TRIM", both(merge(border(rows, "top", 0.012, outward), border(rows, "first", 0.012, outward))), region)


def front(g, lod, fit, hips, chest):
    region = ("pelvis", "spine", "chest")
    top = 1.455
    g.soft(lod, "belt_buckle", "TRIM", buckle(hips.frame(fit.waist, 0.0, 0.040), 0.044, 0.038), ("pelvis", "spine"))
    strap = sash(chest, fit, top, 16)
    g.soft(lod, "sash", "CLOTH2", strap, ("spine", "chest", "shoulder"))
    bandolier(g, lod, chest)
    point, axes = chest.frame(1.30, 0.06, 0.063)
    across_strap, along_strap = unit(axes[0] + axes[1]), unit(axes[1] - axes[0])
    g.rigid(lod, "sash_buckle", "TRIM", buckle((point, (across_strap, along_strap, axes[2])), 0.026, 0.026), "chest", ("spine", "chest"), mirrored=False)


BODICE_FIELDS = mirrored_cells([[(0.05, 0.22), (0.17, 0.20), (0.24, 0.84), (0.10, 0.84)]])
BODICE_SCROLLS = [[(abs(side - u), v) for u, v in line] for side in (0.0, 1.0) for line in
                  ([(0.30, 0.30), (0.36, 0.18), (0.43, 0.24), (0.42, 0.36), (0.37, 0.36)], [(0.46, 0.94), (0.42, 0.80), (0.36, 0.76), (0.33, 0.84), (0.37, 0.89)])]


def bodice(g, lod, fit, chest):
    """The women's fitted leather breastplate on the armoured top: a brass edge that dips in the middle, brass seams, a stone
    between them and a lower edge that ends in a short point below the bust; the neckline is open."""
    region = ("pelvis", "spine", "chest")
    shares = np.linspace(-1.0, 1.0, 25)
    stops = refined([(1.398, 0.98, 0.030), (1.340, 1.16, 0.036), (1.290, 1.14, 0.035), (heroine.TOP_HEM, 1.04, 0.028)], 5)
    grid = []
    for k, (y, half, ease) in enumerate(stops):
        high = (1.0 - k / (len(stops) - 1)) ** 2
        low = (k / (len(stops) - 1)) ** 2
        dip = 0.058 * np.maximum(1.0 - np.abs(shares) / 0.42, 0.0) ** 1.2 + 0.030 * np.maximum((np.abs(shares) - 0.6) / 0.4, 0.0)
        grid.append([chest.point(y - high * d - low * 0.030 * max(1.0 - abs(s) / 0.35, 0.0), s * half, ease + 0.007 * max(1.0 - abs(s) / 0.12, 0.0)) for s, d in zip(shares, dip)])
    g.soft(lod, "bodice", "METAL", panel(grid, 0.009, chest.outward), region)
    if lod == 2:
        return
    g.soft(lod, "bodice_fields", "METAL", fields(grid, BODICE_FIELDS, chest.outward, 0.005, 0.008), region)
    g.soft(lod, "bodice_scrolls", "TRIM", embroidery(grid, BODICE_SCROLLS, 0.007, chest.outward, 0.0105), region)
    g.soft(lod, "bodice_trim", "TRIM", rim(grid, 0.013, chest.outward, lift=0.004, thick=0.008), region)
    g.soft(lod, "bodice_seams", "TRIM", merge(*[embroidery(grid, [line], 0.006, chest.outward, 0.008) for u in (0.0, 1.0)
                                                for line in ([(abs(u - 0.20), 0.05), (abs(u - 0.27), 0.45), (abs(u - 0.36), 1.0)], [(abs(u - 0.50), 0.42), (abs(u - 0.33), 0.60), (abs(u - 0.12), 0.52)])]), region)
    if lod == 0:
        point, axes = chest.frame(1.290, 0.0, 0.055)
        g.rigid(lod, "bodice_mark", "TRIM", gem_plate([point + axes[0] * x + axes[1] * y for x, y in ((0, 0.042), (0.020, 0.012), (0.012, -0.022), (0, -0.040), (-0.012, -0.022), (-0.020, 0.012))], axes[2], 0.010, 0.5),
                "chest", ("spine", "chest"), mirrored=False)


def seat(place):
    return place[0], place[1][2]


def bandolier(g, lod, chest):
    """Three cartridge pouches with brass studs on the chest strap."""
    pouches, lids = [], []
    for y, a in ((1.375, 0.44), (1.225, -0.13), (1.165, -0.42)) :
        point, axes = chest.frame(y, a, 0.057)
        along, up = unit(axes[0] * 0.55 + axes[1]), unit(axes[1] * 0.55 - axes[0])
        pouches.append(box((point, (along, up, axes[2])), (0.022, 0.017, 0.012), 0.16))
        lids.append(box((point + axes[2] * 0.024, (along, up, axes[2])), (0.006, 0.006, 0.003), 0.3))
    g.rigid(lod, "bandolier", "CLOTH2", merge(*pouches), "chest", ("spine", "chest"), mirrored=False)
    if lod == 0:
        g.rigid(lod, "bandolier_studs", "TRIM", merge(*lids), "chest", ("spine", "chest"), mirrored=False)


def resampled(stops, count):
    """`count` rows between authored (height, angle) stops, evenly spread over the height."""
    heights = np.linspace(stops[0][0], stops[-1][0], count)
    y, a = np.array(sorted(stops)).T
    return [(float(h), float(np.interp(h, y, a))) for h in heights]


def sash(chest, fit, top, rows_wanted):
    """The strap from the left shoulder across the chest to the right hip and up the back."""
    stops = resampled([(1.455, 0.66), (1.34, 0.36), (1.25, -0.02), (1.15, -0.48), (fit.waist + 0.03, -1.05)], rows_wanted)
    width = 0.024
    rows = []
    for k, (y, a) in enumerate(stops):
        before, after = stops[max(k - 1, 0)], stops[min(k + 1, len(stops) - 1)]
        run = np.array([0.17 * (after[1] - before[1]), after[0] - before[0]])
        side = np.array([-run[1], run[0]]) / np.linalg.norm(run) * width
        rows.append([chest.point(y + s * side[1], a + s * side[0] / 0.17, 0.050) for s in (-1, 1)])
    return panel(rows, 0.012, chest.outward)


BRACER = ([(0.24, 0.036, 0.7, 2.5), (0.42, 0.028, 0.75, 2.4), (0.80, 0.024, 1.05, 2.1)], 0.012)
ELBOW_GUARD = ([(0.02, 0.060, 1.35, 1.9), (0.12, 0.050, 1.0, 2.2), (0.27, 0.042, 0.80, 2.40)], 0.016)


def bracer(fore, plates):
    return merge(*[fore.plate(stations, 0.008, ridge) for stations, ridge in plates])


def bracer_rims(fore, plates):
    return merge(*[rim(fore.plate_grid(stations, ridge), 0.009, fore.outward) for stations, ridge in plates])


def pouches(g, lod, fit, hips):
    region = ("pelvis",)
    y = fit.waist - 0.115
    if g.gender == "m":
        point, axes = hips.frame(y - 0.010, 1.02, 0.042)
        g.rigid(lod, "small_pouch", "CLOTH2", merge(box((point, axes), (0.036, 0.040, 0.020), 0.14), box((point + axes[1] * 0.022 + axes[2] * 0.036, axes), (0.040, 0.022, 0.005), 0.2)), "pelvis", region, mirrored=False)
        if lod == 0:
            g.rigid(lod, "small_pouch_trim", "TRIM", box((point + axes[2] * 0.044, axes), (0.010, 0.012, 0.003), 0.3), "pelvis", region, mirrored=False)
    place = hips.frame(y, -1.05, 0.040)
    g.rigid(lod, "pouch", "CLOTH2", box(place, (0.056, 0.054, 0.028), 0.12), "pelvis", region, mirrored=False)
    point, axes = place
    flap = box((point + axes[1] * 0.026 + axes[2] * 0.050, axes), (0.056, 0.030, 0.006), 0.2)
    g.rigid(lod, "pouch_flap", "CLOTH2", flap, "pelvis", region, mirrored=False)
    trim = [box((point + axes[1] * -0.004 + axes[2] * 0.060, axes), (0.013, 0.015, 0.004), 0.3)]
    trim += [box((point + axes[0] * s * 0.047 - axes[1] * 0.043 + axes[2] * 0.044, axes), (0.009, 0.009, 0.006), 0.3) for s in (-1, 1)]
    g.rigid(lod, "pouch_trim", "TRIM", merge(*trim), "pelvis", region, mirrored=False)
    g.soft(lod, "low_buckle", "TRIM", buckle(hips.frame(fit.waist - 0.072 - fit.belt_drop * math.sin(-0.42), -0.42, 0.052), 0.038, 0.034), region)


def long_legs(g, fit, density=620):
    ankle = across(g.ref, "shin_l", "foot_l", 0.72)
    legs = fitted(g.ref, {"spine": [keep_below(fit.waist + 0.01)], "pelvis": [keep_below(fit.waist + 0.01)], "thigh": [], "shin": [ankle]},
                  lambda p, base: 0.010)
    for lod in LODS:
        g.soft(lod, "legs", "LEATHER", reduced(legs, DENSITY * density), ("pelvis", "spine", "thigh", "shin"))


def thigh_plates(g, thigh):
    stations = [(0.36, 0.022, -0.9, 2.1), (0.60, 0.025, -1.0, 2.2), (0.86, 0.020, -0.9, 1.8)]
    grid = thigh.plate_grid(stations, 0.012)
    for lod in (0, 1):
        g.rigid(lod, "thigh_plate", "METAL", panel(grid, 0.009, thigh.outward), "thigh")
        g.rigid(lod, "thigh_plate_fields", "METAL", fields(grid, chevrons(3, 0.10, 0.88, 0.08), thigh.outward, 0.007), "thigh")
        g.rigid(lod, "thigh_plate_rim", "TRIM", rim(grid, 0.009, thigh.outward, lift=0.003, thick=0.006), "thigh")


def trousers(g, fit, legging_top=heroine.LEGGING_TOP):
    ref = g.ref
    if heroine.wears_open_cut(g):
        heroine.shorts_and_leggings(g, fit, legging_top)
    else:
        long_legs(g, fit)
    thigh, shin = Limb(ref, "thigh_l", "shin_l"), Limb(ref, "shin_l", "foot_l")
    if not heroine.wears_open_cut(g) and legging_top == heroine.LEGGING_TOP:
        thigh_plates(g, thigh)
    straps = (0.40, 0.54) if heroine.wears_open_cut(g) else (0.40, 0.54, 0.68)
    for lod in (0, 1):
        g.soft(lod, "thigh_strap", "CLOTH2", merge(*[thigh.band(t, 0.036, 0.014) for t in straps]), ("thigh",))
        g.soft(lod, "thigh_buckle", "TRIM", merge(*[buckle(thigh.frame(t, 0.35, 0.024), 0.022, 0.022) for t in (0.40, 0.54)]), ("thigh",))
        g.soft(lod, "knee_strap", "CLOTH2", both(shin.band(0.12, 0.030, 0.012)), ("shin", "thigh"))
        g.rigid(lod, "knee", "TRIM", knee_plate(thigh, shin), "shin", ("shin", "thigh"))
        g.rigid(lod, "knee_wing", "TRIM", shin.plate([(-0.055, 0.020, -1.25, 1.25), (0.0, 0.026, -1.35, 1.35), (0.055, 0.018, -1.15, 1.15)], 0.007, 0.004), "shin", ("shin", "thigh"))


def knee_plate(thigh, shin):
    base, (side, _, normal) = shin.frame(0.0, 0.0, 0.026)
    outline = [base + side * x + UP * y + normal * z for x, y, z in
               ((0.0, 0.100, 0.000), (0.056, 0.046, -0.010), (0.052, -0.036, -0.014), (0.0, -0.105, -0.008), (-0.052, -0.036, -0.014), (-0.056, 0.046, -0.010))]
    upper = [p + normal * 0.008 for p in base + (np.array(outline) - base) * 0.66]
    wings = []
    for s in (-1.0, 1.0):
        root = base + side * s * 0.046 - normal * 0.012
        wings.append(gem_plate([root + side * s * x + UP * y - normal * z for x, y, z in ((0.0, 0.046, 0.0), (0.030, 0.030, 0.016), (0.044, 0.0, 0.024), (0.024, -0.034, 0.016), (0.0, -0.040, 0.0))], unit(normal * 0.75 + side * s * 0.66), 0.010, 0.55))
    return merge(gem_plate(outline, normal, 0.018, 0.62), gem_plate(upper, normal, 0.030, 0.28), *wings)


def boots(g, fit):
    ref = g.ref
    shin = Limb(ref, "shin_l", "foot_l")
    shoe, sole, cap = shoe_shapes(ref, sabaton=g.look.get("toe_cap", "LEATHER") in ("METAL", "TRIM"))
    for lod in LODS:
        region = ("shin", "foot")
        g.soft(lod, "foot", "LEATHER", both(shoe), ("foot",))
        g.soft(lod, "shaft", "LEATHER", both(shin.tube([(0.26, 0.022), (0.40, 0.020), (0.72, 0.018), (0.90, 0.016), (1.02, 0.010)])), region)
        g.soft(lod, "sole", "LEATHER", both(sole), ("foot",))
        if lod == 2:
            continue
        g.soft(lod, "toe_cap", "LEATHER", both(cap), ("foot",))
        g.soft(lod, "turned_cuff", "CLOTH2", both(shin.tube([(0.24, 0.012), (0.23, 0.032), (0.36, 0.044), (0.37, 0.018)], tilt=0.018)), region)
        for t in (0.56, 0.74):
            g.soft(lod, "strap_" + ("low" if t > 0.6 else "high"), "CLOTH2", both(shin.band(t, 0.030, 0.020)), region)
            g.soft(lod, "strap_buckle_" + ("low" if t > 0.6 else "high"), "TRIM", both(buckle(shin.frame(t, 0.45, 0.029), 0.019, 0.019)), region)


def shoe_shapes(ref, sabaton=False):
    """A broad work boot lofted heel to toe round the foot: upper, sole with heel block, raised toe cap."""
    foot = ref.p[ref.left & (ref.base == "foot")]
    heel, toe = foot[:, 2].min() - 0.012, foot[:, 2].max() + 0.020
    length = toe - heel
    stations = [(0.0, 0.62, 0.105), (0.10, 0.96, 0.125), (0.34, 1.00, 0.128), (0.55, 1.00, 0.098), (0.74, 1.06, 0.078), (0.92, 0.98, 0.066), (1.0, 0.62, 0.046)]

    def across_foot(z):
        near = foot[np.abs(foot[:, 2] - np.clip(z, heel + 0.03, toe - 0.05)) < 0.016]
        return near[:, 0].min() - 0.010, near[:, 0].max() + 0.010

    def ring(t, width, top, grow=0.0, floor=0.024):
        z = heel + t * length
        low, high = across_foot(z)
        middle, half = (low + high) / 2, (high - low) / 2 * width + grow
        top += grow
        shape = [(-1.0, 0.0), (-1.0, 0.45), (-0.62, 0.88), (-0.2, 1.0), (0.2, 1.0), (0.62, 0.88), (1.0, 0.45), (1.0, 0.0)]
        return np.array([(middle + x * half, floor + y * (top - floor), z + (grow if t > 0.5 else -grow)) for x, y in shape])

    def keeled(t, width, top, grow):
        """Flat sides that meet in a ridge which runs forward to a point."""
        flat = ring(min(t, 1.0), width, top, grow)
        low, high, floor = flat[0, 0], flat[-1, 0], flat[0, 1]
        shape = [(0.0, 0.0, 0.0), (0.0, 0.42, 0.0), (0.18, 0.78, 0.006), (0.5, 1.06, 0.018), (0.82, 0.78, 0.006), (1.0, 0.42, 0.0), (1.0, 0.0, 0.0)]
        ahead = flat[0, 2] + max(t - 1.0, 0.0) * length
        return np.array([(low + (high - low) * x, floor + (top + grow - floor) * y, ahead + z) for x, y, z in shape])

    centre = np.array([foot[:, 0].mean(), 0.05, 0.0])

    def outward(p):
        return np.stack([p[:, 0] - centre[0], p[:, 1] - 0.04, np.zeros(len(p))], axis=1)

    upper = loft([ring(*s) for s in stations], outward, caps=(True, True))
    cap = loft([ring(t, w, h, 0.006) for t, w, h in ((0.77, 1.06, 0.074), (0.92, 0.98, 0.066), (1.0, 0.62, 0.046))], outward, caps=(False, True))
    rim = [ring(t, w, 0.03, 0.007)[[0, -1]] for t, w, _ in stations]
    outline = np.array([r[0] for r in rim] + [r[1] for r in reversed(rim)])
    rows = []
    for y in (0.030, 0.0):
        level = outline.copy()
        level[:, 1] = y
        rows.append(level)
    middle = outline.mean(axis=0)
    if sabaton:
        cap = merge(*[loft([keeled(*station) for station in lame], outward, closed=False, caps=(False, last)) for lame, last in ((SABATON[0], False), (SABATON[1], False), (SABATON[2], True))])
    return upper, loft(rows, lambda p: p - middle, caps=(True, True)), cap


"""Lames over the foot: (along the sole, width, height, away from the shoe), each flaring over the next one."""
SABATON = (((0.44, 1.00, 0.112, 0.006), (0.60, 1.04, 0.092, 0.014), (0.605, 1.04, 0.090, 0.004)),
           ((0.57, 1.04, 0.094, 0.006), (0.73, 1.06, 0.080, 0.014), (0.735, 1.06, 0.078, 0.004)),
           ((0.70, 1.06, 0.082, 0.006), (0.86, 1.00, 0.072, 0.012), (0.95, 0.84, 0.060, 0.012), (1.02, 0.50, 0.042, 0.012)))


"""Rows of a shoulder lame, one on each of its folds."""
FOLDS = (0.0, 0.16, 0.32, 0.50, 0.68, 0.86, 0.93, 1.0)
FAR_LAME = {"cols": 8, "folds": (0.0, 0.32, 0.86, 1.0)}
CAP_FIELDS = mirrored_cells([[(0.14, 0.14), (0.45, 0.11), (0.45, 0.29), (0.12, 0.29)], [(0.11, 0.35), (0.27, 0.35), (0.27, 0.80), (0.13, 0.80)], [(0.30, 0.35), (0.45, 0.35), (0.45, 0.80), (0.30, 0.80)]])
LAME_FIELDS = mirrored_cells([[(0.08, 0.36), (0.26, 0.36), (0.26, 0.82), (0.10, 0.82)], [(0.29, 0.36), (0.485, 0.36), (0.485, 0.82), (0.29, 0.82)]])


def pauldrons(g, fit):
    """A broad brass cap over the shoulder with a heavy raised frame and a pointed lower edge, two lames under it."""
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron * 1.16
    centre = ball + np.array([-0.014, -0.014, 0.002])

    def lame(t0, t1, r0, r1, spread, point, thick=0.010, cols=16, folds=FOLDS):
        """Flat faces that meet in a keel, folded outwards at a third of the way and again at the lip."""
        grid = []
        share = np.linspace(-1.0, 1.0, cols + 1)
        for t in folds:
            reach_down = t1 - t0 + point * (1.0 - np.abs(share))
            theta = t0 + reach_down * t
            r = r0 + (r1 - r0) * t + float(np.interp(t, (0.0, 0.32, 0.86, 1.0), (0.0, 0.021, 0.010, 0.020)))
            phi = share * spread
            keel = 0.030 * (1.0 - np.abs(share))
            planes = np.linspace(-spread, spread, 5)
            reach = (r * size + keel) * (0.16 + 0.84 * np.interp(phi, planes, np.cos(planes)))
            grid.append(np.stack([centre[0] + reach * np.sin(theta), centre[1] + reach * np.cos(theta), centre[2] + 0.112 * size * np.sin(phi) * (1.0 - 0.10 * t)], axis=1))
        return grid, panel(grid, thick, lambda p: p - centre)

    specs = ((-0.62, 0.86, 0.104, 0.130, 1.30, 0.28), (0.84, 1.26, 0.108, 0.124, 1.16, 0.28), (1.22, 1.62, 0.100, 0.114, 1.04, 0.28))
    shoulder = ("shoulder", "upperarm")
    away = lambda p: p - centre
    for lod in LODS:
        lames = [lame(*spec, **(FAR_LAME if lod == 2 else {})) for spec in specs]
        g.rigid(lod, "lames", "TRIM", merge(*[shape for _, shape in lames]), "upperarm", shoulder)
        if lod == 2:
            continue
        frames = [rim(lames[0][0], 0.020, away, lift=0.004, thick=0.010)] + [rim(grid, 0.013, away, ("bottom", "first", "last"), 0.003, 0.007) for grid, _ in lames[1:]]
        g.rigid(lod, "rims", "TRIM", merge(*frames), "upperarm", shoulder)
        grid = np.asarray(lames[0][0])
        metal = g.look.get("lames", "TRIM")
        g.rigid(lod, "inlay" if g.look.get("inlay", "LEATHER") else "fields", "LEATHER" if g.look.get("inlay", "LEATHER") else metal, fields(grid, CAP_FIELDS, away, 0.0075), "upperarm", shoulder)
        g.rigid(lod, "lame_fields", metal, merge(*[fields(lame_grid, LAME_FIELDS, away, 0.006) for lame_grid, _ in lames[1:]]), "upperarm", shoulder)
        g.rigid(lod, "keel", "TRIM", fields(grid, [[(0.475, 0.06), (0.525, 0.06), (0.512, 0.95), (0.488, 0.95)]], away, 0.017, 0.007), "upperarm", shoulder)
        if lod:
            continue
        low, high = grid[2, 7], grid[5, 7]
        middle = (low + high) / 2
        normal = unit(middle - centre)
        up = unit(low - high)
        side = np.cross(up, normal)
        crest = [middle + normal * 0.016 + side * x + up * y for x, y in ((0.0, 0.034), (0.020, 0.0), (0.0, -0.034), (-0.020, 0.0))]
        g.rigid(lod, "crest", "TRIM", gem_plate(crest, normal, 0.012, 0.35), "upperarm", shoulder)


def ring_round(point, normal, radius, count=8):
    side = unit(np.cross(normal, FRONT))
    up = np.cross(side, normal)
    return [point + normal * 0.012 + radius * (math.cos(a) * side + math.sin(a) * up) for a in np.arange(count) * 2 * math.pi / count]

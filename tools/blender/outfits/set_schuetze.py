"""The Schuetze's set after docs/concept/schuetze_klassenwahl.png: oxblood long coat with brown leather sleeves
and crossed belts, dark leather trousers, buckled boots with turned-down cuffs, brass shoulder, forearm and knee plates.

The other classes reuse these patterns; set_classes.py exports all of them."""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from set_kit import DENSITY, OUT, UP, FRONT, SCROLL, Limb, SetGarment, Trunk, border, both, box, buckle, embroidery, gem_plate, loft, merge, reduced, refined, rim, unit
from mm_garment import Hole, across, fitted, keep_above, keep_below, panel

FITS = {
    "m": SimpleNamespace(waist=1.03, neck=Hole((0.0, 0.062), (0.080, 0.078), 1.500, 0.34), collar_top=0.105, open_chest=None,
                         hem=0.36, pauldron=1.0, belt_drop=0.045, flare=1.0, slant=0.03, coat=560),
    "f": SimpleNamespace(waist=1.05, neck=Hole((0.0, 0.066), (0.070, 0.074), 1.512, 0.45), collar_top=0.085, open_chest=0.10,
                         hem=0.40, pauldron=0.80, belt_drop=0.040, flare=1.75, slant=0.03, coat=600),
}
LODS = range(3)
SLEEVE_SPLIT = 0.62


def coat(g, fit):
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
        g.soft(lod, "cuff", "TRIM", both(fore.band(0.90, 0.030, 0.017)), ("forearm",))
        g.soft(lod, "gauntlet", "LEATHER", both(fore.tube([(0.30, 0.016), (0.34, 0.026), (0.84, 0.020), (0.87, 0.012)])), ("forearm",))
        g.rigid(lod, "bracer", "TRIM", bracer(fore), "forearm")
        g.rigid(lod, "bracer_rim", "TRIM", bracer_rims(fore), "forearm")
        collar(g, lod, fit)
        front(g, lod, fit, hips, chest)
        g.soft(lod, "low_belt", "CLOTH2", hips.band(lambda a: fit.waist - 0.065 - fit.belt_drop * math.sin(a), 0.046, 0.038), ("pelvis", "spine", "thigh"),
               region_y=(0.86, 1.1), anchor="pelvis", anchor_curve=[(0.0, 0.8), (2.0, 0.8)])
        pouches(g, lod, fit, hips)
        if g.gender == "f":
            laced_waist(g, lod, fit, chest)


def tails(g, lod, fit, hips):
    top, hem = fit.waist - 0.01, fit.hem
    knee = (top + hem) / 2
    cols = 5
    rows = [(top, top, 0.42, 3.02, 0.022), (0.86, 0.86, 0.52, 2.96, 0.040), (knee, knee, 0.66, 2.88, 0.060 * fit.flare),
            (hem - fit.slant, hem + 0.02 + fit.slant, 0.80, 2.76, 0.095 * fit.flare)]
    grid, cloth = hips.tail(rows, cols)
    binding = dict(region=("pelvis", "spine", "thigh"), region_y=(0.62, 1.2), anchor="pelvis", anchor_curve=[(top, 0.0), (0.8, 0.35), (hem, 0.6)])
    g.soft(lod, "tail", "CLOTH", both(cloth), **binding)
    if lod == 2:
        return
    edges = [border(grid, edge, 0.022, hips.outward) for edge in ("first", "last", "bottom")]
    g.soft(lod, "tail_trim", "TRIM", both(merge(*edges)), **binding)
    apron = [(top, top, 0.0, 0.62, 0.026), (0.93, 0.95, 0.0, 0.66, 0.032), (0.82, 0.90, 0.02, 0.60, 0.040)]
    apron_grid, apron_cloth = hips.tail(apron, 2)
    g.soft(lod, "apron", "CLOTH", both(apron_cloth), **binding)
    if lod == 0:
        g.soft(lod, "apron_trim", "TRIM", both(border(apron_grid, "bottom", 0.012, hips.outward)), **binding)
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
    seam = resampled([(top, 0.40), (1.34, 0.50), (1.24, 0.36), (fit.waist + 0.01, 0.30)], 10)
    plastron = [[chest.point(y, a * s, 0.026) for s in (-1.0, -0.5, 0.0, 0.5, 1.0)] for y, a in seam]
    g.soft(lod, "plastron", "CLOTH", panel(plastron, 0.006, chest.outward), region)
    edge = [[chest.point(y, a + d, 0.032) for d in (0.0, 0.16)] for y, a in seam]
    g.soft(lod, "lapel", "LEATHER", both(panel(edge, 0.008, chest.outward)), region)
    g.soft(lod, "lapel_trim", "TRIM", both(border(edge, "first", 0.010, chest.outward)), region)
    if lod == 0:
        clasps = [box(chest.frame(y, 0.0, 0.033), (0.040, 0.0085, 0.004), 0.3) for y in np.linspace(fit.waist + 0.065, 1.36 if g.gender == "m" else 1.17, 4 if g.gender == "m" else 3)]
        g.rigid(lod, "clasps", "TRIM", merge(*clasps), "spine", region, mirrored=False)
    strap = sash(chest, fit, top, 16)
    g.soft(lod, "sash", "CLOTH2", strap, ("spine", "chest", "shoulder"))
    point, axes = chest.frame(1.27 if g.gender == "f" else 1.30, 0.06, 0.056)
    across_strap, along_strap = unit(axes[0] + axes[1]), unit(axes[1] - axes[0])
    g.rigid(lod, "sash_buckle", "TRIM", buckle((point, (across_strap, along_strap, axes[2])), 0.026, 0.026), "chest", ("spine", "chest"), mirrored=False)
    g.soft(lod, "belt_buckle", "TRIM", buckle(hips.frame(fit.waist, 0.0, 0.040), 0.036, 0.030), ("pelvis", "spine"))


def laced_waist(g, lod, fit, chest):
    """The women's fitted waist: a boned leather cincher with brass edges, laced in front."""
    region = ("pelvis", "spine", "chest")
    top, low = fit.waist + 0.135, fit.waist + 0.030
    side = [[chest.point(low + (top - low) * t + 0.020 * t * math.cos(a) ** 2, a, 0.036 + 0.004 * math.cos(6.0 * a)) for a in np.linspace(0.20, math.pi, 26)]
            for t in (1.0, 0.66, 0.33, 0.0)]
    g.soft(lod, "cincher", "LEATHER", both(panel(side, 0.007, chest.outward)), region)
    g.soft(lod, "cincher_rim", "TRIM", both(rim(side, 0.008, chest.outward, ("top", "bottom", "first"))), region)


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
        rows.append([chest.point(y + s * side[1], a + s * side[0] / 0.17, 0.042) for s in (-1, 1)])
    return panel(rows, 0.012, chest.outward)


BRACER = ([(0.24, 0.036, 0.7, 2.5), (0.42, 0.028, 0.75, 2.4), (0.80, 0.024, 1.05, 2.1)], 0.012)
ELBOW_GUARD = ([(0.02, 0.060, 1.35, 1.9), (0.12, 0.050, 1.0, 2.2), (0.27, 0.042, 0.80, 2.40)], 0.016)


def bracer(fore):
    return merge(*[fore.plate(stations, 0.008, ridge) for stations, ridge in (BRACER, ELBOW_GUARD)])


def bracer_rims(fore):
    return merge(*[rim(fore.plate_grid(stations, ridge), 0.009, fore.outward) for stations, ridge in (BRACER, ELBOW_GUARD)])


def pouches(g, lod, fit, hips):
    region = ("pelvis",)
    y = fit.waist - 0.115
    place = hips.frame(y, -1.05, 0.040)
    g.rigid(lod, "pouch", "CLOTH2", box(place, (0.052, 0.050, 0.026), 0.12), "pelvis", region, mirrored=False)
    point, axes = place
    flap = box((point + axes[1] * 0.026 + axes[2] * 0.050, axes), (0.056, 0.030, 0.006), 0.2)
    g.rigid(lod, "pouch_flap", "CLOTH2", flap, "pelvis", region, mirrored=False)
    trim = [box((point + axes[1] * -0.004 + axes[2] * 0.060, axes), (0.013, 0.015, 0.004), 0.3)]
    trim += [box((point + axes[0] * s * 0.047 - axes[1] * 0.043 + axes[2] * 0.044, axes), (0.009, 0.009, 0.006), 0.3) for s in (-1, 1)]
    g.rigid(lod, "pouch_trim", "TRIM", merge(*trim), "pelvis", region, mirrored=False)
    g.soft(lod, "low_buckle", "TRIM", buckle(hips.frame(fit.waist - 0.065 - fit.belt_drop * math.sin(-0.42), -0.42, 0.052), 0.030, 0.026), region)


def trousers(g, fit):
    ref = g.ref
    ankle = across(ref, "shin_l", "foot_l", 0.72)
    legs = fitted(ref, {"spine": [keep_below(fit.waist + 0.01)], "pelvis": [keep_below(fit.waist + 0.01)], "thigh": [], "shin": [ankle]},
                  lambda p, base: 0.010)
    thigh, shin = Limb(ref, "thigh_l", "shin_l"), Limb(ref, "shin_l", "foot_l")
    for lod in LODS:
        g.soft(lod, "legs", "LEATHER", reduced(legs, DENSITY * 620), ("pelvis", "spine", "thigh", "shin"))
        if lod == 2:
            continue
        g.soft(lod, "thigh_strap", "CLOTH2", thigh.band(0.42, 0.040, 0.014), ("thigh",))
        g.soft(lod, "thigh_buckle", "TRIM", buckle(thigh.frame(0.42, 0.35, 0.024), 0.026, 0.026), ("thigh",))
        g.soft(lod, "knee_strap", "CLOTH2", both(shin.band(0.12, 0.030, 0.012)), ("shin", "thigh"))
        g.rigid(lod, "knee", "TRIM", knee_plate(thigh, shin), "shin", ("shin", "thigh"))


def knee_plate(thigh, shin):
    base, (side, _, normal) = shin.frame(0.0, 0.0, 0.026)
    outline = [base + side * x + UP * y + normal * z for x, y, z in
               ((0.0, 0.085, -0.004), (0.046, 0.040, -0.010), (0.044, -0.030, -0.014), (0.0, -0.095, -0.010), (-0.044, -0.030, -0.014), (-0.046, 0.040, -0.010))]
    return gem_plate(outline, normal, 0.024, 0.40)


def boots(g, fit):
    ref = g.ref
    shin = Limb(ref, "shin_l", "foot_l")
    shoe, sole, cap = shoe_shapes(ref)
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


def shoe_shapes(ref):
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
    return upper, loft(rows, lambda p: p - middle, caps=(True, True)), cap


def pauldrons(g, fit):
    """Three brass lames over the shoulder, the top one rising to a crest, on a leather pad."""
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron * 1.12
    centre = ball + np.array([-0.012, -0.012, 0.002])

    def lame(t0, t1, r0, r1, spread, thick=0.009, cols=14, rows=6):
        grid = []
        for t in np.linspace(0.0, 1.0, rows + 1):
            theta, r = t0 + (t1 - t0) * t, r0 + (r1 - r0) * t + 0.010 * math.sin(math.pi * t)
            phi = np.linspace(-spread, spread, cols + 1)
            keel = 0.012 * (1.0 - np.abs(np.linspace(-1, 1, cols + 1))) ** 2
            reach = (r * size + keel) * (0.55 + 0.45 * np.cos(phi))
            grid.append(np.stack([centre[0] + reach * math.sin(theta), centre[1] + reach * math.cos(theta), centre[2] + 0.098 * size * np.sin(phi)], axis=1))
        return grid, panel(grid, thick, lambda p: p - centre)

    specs = ((-0.52, 0.98, 0.100, 0.140, 1.25), (0.86, 1.32, 0.110, 0.134, 1.14), (1.20, 1.66, 0.104, 0.124, 1.02))
    shoulder = ("shoulder", "upperarm")
    for lod in LODS:
        lames = [lame(*spec) for spec in specs]
        g.rigid(lod, "lames", "TRIM", merge(*[shape for _, shape in lames]), "upperarm", shoulder)
        if lod == 2:
            continue
        g.rigid(lod, "rims", "TRIM", merge(*[rim(grid, 0.011, lambda p: p - centre, ("bottom", "first", "last")) for grid, _ in lames]), "upperarm", shoulder)
        grid = np.asarray(lames[0][0])
        studs = []
        for column in (2, 12):
            point = grid[4, column]
            studs.append(gem_plate(ring_round(point, unit(point - centre), 0.011), unit(point - centre), 0.010, 0.55))
        g.rigid(lod, "studs", "LEATHER", merge(*studs), "upperarm", shoulder)


def ring_round(point, normal, radius, count=8):
    side = unit(np.cross(normal, FRONT))
    up = np.cross(side, normal)
    return [point + normal * 0.012 + radius * (math.cos(a) * side + math.sin(a) * up) for a in np.arange(count) * 2 * math.pi / count]

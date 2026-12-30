"""The Ronin's Sichelkessel set: indigo lacquered lamellae with brass edges over a cream robe, a rust-red sash, wide dark
trousers, tied shin guards and an aether tank on the back. Shared by the medium armour classes.

Writes set_ronin_{coat,trousers,boots,pauldrons}_{m,f}. Run: python -I set_ronin.py [out_dir] (MM_PIECES=coat,boots)"""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import set_heroine as heroine
import set_schuetze as pattern
from set_classes import SKIRT, TORSO, cloth_strip, hexagon, skirt_binding, varied
from set_kit import DENSITY, Limb, SetGarment, Trunk, border, both, box, loft, merge, reduced, refined
from mm_garment import Hole, across, fitted, keep_above, keep_below, panel

LODS = pattern.LODS
OPEN_BREAST_ROWS = [(1.415, 1.350, 0.84, 1.02), (1.350, 1.290, 1.12, 1.24), (1.290, heroine.TOP_HEM - 0.018, 1.58, 1.58)]
TASSETS_SHORTER = 0.09
LAME_OVERLAP = 0.012
BREAST_ROWS = [(1.425, 1.365, 0.80, 0.92), (1.365, 1.300, 1.02, 1.20), (1.300, 1.235, 1.58, 1.58)]
WAIST_ROWS = 3
TASSETS = [(-0.42, 0.42, 0.74), (0.52, 1.22, 0.70), (1.32, 2.02, 0.69), (2.12, 2.92, 0.70)]
TASSET_ROWS = 5
SODE_ROWS = [(-0.04, 0.12), (0.11, 0.27), (0.26, 0.42), (0.41, 0.58)]


def lame(trunk, top, bottom, a0, a1, ease, cols=14, lean=0.010):
    """One lacquered row: its lower edge stands off so that it covers the row beneath."""
    return [[trunk.point(top + (bottom - top) * t, a, ease + lean * t) for a in np.linspace(a0, a1, cols + 1)] for t in (0.0, 0.5, 1.0)]


def lacquer(g, lod, name, grids, trunk, region, mirrored=False, **binding):
    shape = lambda parts: both(merge(*parts)) if mirrored else merge(*parts)
    g.soft(lod, name, "METAL", shape([panel(grid, 0.007, trunk.outward) for grid in grids]), region, **binding)
    if lod < 2:
        g.soft(lod, name + "_edge", "TRIM", shape([border(grid, "bottom", 0.007, trunk.outward, 0.005, 0.004) for grid in grids]), region, **binding)


def cuirass(g, lod, fit, chest):
    front, back = [], []
    open_cut = heroine.wears_open_cut(g)
    for top, bottom, half_top, half_bottom in OPEN_BREAST_ROWS if open_cut else BREAST_ROWS:
        half = (half_top + half_bottom) / 2
        front.append(lame(chest, top, bottom - LAME_OVERLAP, -half, half, 0.026))
        back.append(lame(chest, top, bottom - LAME_OVERLAP, math.pi - half, math.pi + half, 0.024))
    lacquer(g, lod, "breast", front, chest, TORSO)
    lacquer(g, lod, "backplate", back, chest, TORSO)
    if not open_cut:
        heights = np.linspace(BREAST_ROWS[-1][1], fit.waist + 0.030, WAIST_ROWS + 1)
        waist = [lame(chest, a, b - LAME_OVERLAP, -math.pi, math.pi, 0.022, 36) for a, b in zip(heights, heights[1:])]
        lacquer(g, lod, "waist_lames", waist, chest, TORSO)
    if lod == 2:
        return
    collarbone = 1.430 if open_cut else 1.447
    frame = lame(chest, collarbone, collarbone - 0.029, -0.60, 0.60, 0.034, lean=0.0)
    behind = lame(chest, 1.447, 1.418, math.pi - 0.62, math.pi + 0.62, 0.032, lean=0.0)
    g.soft(lod, "breast_frame", "TRIM", merge(panel(frame, 0.009, chest.outward), panel(behind, 0.009, chest.outward)), TORSO)
    if open_cut:
        return
    straps = [[[chest.point(y, a + s * 0.10, 0.044) for s in (-1, 0, 1)] for y in np.linspace(1.462, 1.350, 5)] for a in (0.46, math.pi - 0.46)]
    g.soft(lod, "shoulder_straps", "LEATHER", both(merge(*[panel(s, 0.008, chest.outward) for s in straps])), TORSO + ("shoulder",))
    if lod == 0:
        knots = [box(chest.frame(1.352, a, 0.050), (0.017, 0.012, 0.005), 0.25) for a in (0.46, -0.46, math.pi - 0.46, math.pi + 0.46)]
        g.rigid(lod, "strap_knots", "TRIM", merge(*knots), "chest", TORSO, mirrored=False)
        cords = [box(chest.frame((top + bottom) / 2, a, 0.041), (0.0035, 0.018, 0.0025), 0.2) for top, bottom, *_ in BREAST_ROWS for a in (-0.52, -0.26, 0.0, 0.26, 0.52)]
        g.rigid(lod, "lacing", "CLOTH", merge(*cords), "chest", TORSO, mirrored=False)


def robe_skirt(g, lod, fit, hips):
    """The cream robe's short split skirt under the lamellae."""
    top = fit.waist - 0.02
    opening = heroine.SKIRT_OPENING if heroine.wears_open_cut(g) else 0.0
    rows = [(top, top, 0.30 + opening, 2.98, 0.020), (0.84, 0.84, 0.34 + opening, 2.96, 0.036), (0.60, 0.60, 0.42 + opening, 2.90, 0.052)]
    _, skirt = hips.tail(rows, 5)
    g.soft(lod, "robe_skirt", "CLOTH2", both(skirt), **skirt_binding(top, 0.60))


def hanging_lame(hips, waist, top, bottom, a0, a1, ease, cols=8):
    """A row of the skirt armour: it falls straight down from the widest part of the hips above it."""
    rows = []
    for t in (0.0, 0.5, 1.0):
        y = top + (bottom - top) * t
        row = []
        for a in np.linspace(a0, a1, cols + 1):
            reach = max(float(hips.radius(above, [a])[0]) for above in np.linspace(waist, y, 6)) + ease + 0.010 * t
            row.append(np.array([reach * math.sin(a), y, hips.centre[1] + reach * math.cos(a)]))
        rows.append(row)
    return rows


def tassets(g, lod, fit, hips):
    top = fit.waist - 0.045
    for k, (a0, a1, hem) in enumerate(TASSETS):
        hem += TASSETS_SHORTER if heroine.wears_open_cut(g) else 0.0
        heights = np.linspace(top, hem, TASSET_ROWS + 1)
        grids = [hanging_lame(hips, top, y0, y1 - LAME_OVERLAP, a0 - 0.01 * j, a1 + 0.01 * j, 0.050 + 0.007 * j) for j, (y0, y1) in enumerate(zip(heights, heights[1:]))]
        lacquer(g, lod, f"tasset{k}", grids, hips, mirrored=k > 0, **skirt_binding(top, hem))


def sash(g, lod, fit, hips):
    g.soft(lod, "obi", "CLOTH", hips.band(lambda a: fit.waist + 0.004, 0.092, 0.038, 0.014), ("pelvis", "spine"))
    top = fit.waist - 0.02
    cloth_strip(g, lod, "sash_long", "CLOTH", "CLOTH", hips, [(top, top, 0.42, 0.72, 0.078), (0.86, 0.86, 0.42, 0.78, 0.100), (0.58, 0.58, 0.40, 0.84, 0.122)], -0.03)
    cloth_strip(g, lod, "sash_short", "CLOTH", "CLOTH", hips, [(top, top, 0.16, 0.44, 0.074), (0.90, 0.90, 0.10, 0.42, 0.094), (0.70, 0.70, 0.06, 0.42, 0.108)], 0.03)
    if lod == 2:
        return
    g.soft(lod, "obi_folds", "CLOTH", merge(*[hips.band(lambda a, d=d: fit.waist + d + 0.006 * math.sin(2.0 * a), 0.018, 0.046, 0.010) for d in (-0.026, 0.004, 0.032)]), ("pelvis", "spine"))
    place = hips.frame(fit.waist, 0.44, 0.052)
    point, axes = place
    g.rigid(lod, "obi_knot", "CLOTH", merge(box(place, (0.036, 0.040, 0.020), 0.35), box((point + axes[0] * 0.045, axes), (0.024, 0.026, 0.013), 0.4),
                                            box((point - axes[0] * 0.045, axes), (0.024, 0.026, 0.013), 0.4)), "pelvis", ("pelvis", "spine"), mirrored=False)


def cylinder(point, axes, radius, low, high, sides=10):
    turns = np.arange(sides) * 2 * math.pi / sides

    def level(height, scale):
        return point + axes[1] * height + radius * scale * (np.outer(np.cos(turns), axes[0]) + np.outer(np.sin(turns), axes[2]))

    return loft([level(low, 0.86), level(low + 0.004, 1.0), level(high - 0.004, 1.0), level(high, 0.86)], lambda p: p - point, caps=(True, True))


def aether_tank(g, lod, chest):
    if lod == 2:
        return
    point, axes = chest.frame(1.325, math.pi - 0.62, 0.066)
    g.rigid(lod, "tank_glass", "GLOW", cylinder(point, axes, 0.022, -0.052, 0.052), "chest", TORSO, mirrored=False)
    caps = [cylinder(point, axes, 0.028, low, high) for low, high in ((-0.078, -0.048), (0.048, 0.078), (-0.007, 0.007))]
    caps.append(cylinder(point, axes, 0.012, 0.076, 0.096))
    g.rigid(lod, "tank_caps", "TRIM", merge(*caps), "chest", TORSO, mirrored=False)
    g.rigid(lod, "tank_mount", "LEATHER", box((point - axes[2] * 0.040, axes), (0.030, 0.060, 0.012), 0.1), "chest", TORSO, mirrored=False)


def forearm_guard(g, lod, fore):
    if lod == 2:
        return
    stations = [(0.22, 0.026, 0.2, 2.9), (0.50, 0.024, 0.25, 2.85), (0.86, 0.018, 0.4, 2.7)]
    g.rigid(lod, "kote", "METAL", fore.plate(stations, 0.008, 0.008), "forearm")
    grid = fore.plate_grid(stations, 0.008)
    g.rigid(lod, "kote_rim", "TRIM", merge(*[border(grid, edge, 0.010, fore.outward, 0.005, 0.005) for edge in ("first", "last", "top", "bottom")]), "forearm")
    if lod == 0:
        ribs = [fore.plate([(t - 0.014, 0.036, 0.7, 2.4), (t + 0.014, 0.036, 0.7, 2.4)], 0.005, 0.008) for t in (0.38, 0.54, 0.70)]
        g.rigid(lod, "kote_ribs", "TRIM", merge(*ribs), "forearm")


def coat(g, fit):
    (open_robe if heroine.wears_open_cut(g) else robe)(g, fit)


def open_robe(g, fit):
    """The women's cut: lacquered breast rows on a short top, the robe's skirt under the tassets."""
    heroine.armoured_top(g, fit)
    heroine.long_gloves(g)
    hips, chest = Trunk(g.ref, 1.0), heroine.chest_trunk(g)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in LODS:
        skirt_armour(g, lod, fit, hips, chest, fore)
        if lod < 2:
            heroine.arm_rings(g, lod)


def skirt_armour(g, lod, fit, hips, chest, fore):
    robe_skirt(g, lod, fit, hips)
    cuirass(g, lod, fit, chest)
    tassets(g, lod, fit, hips)
    sash(g, lod, fit, hips)
    aether_tank(g, lod, chest)
    forearm_guard(g, lod, fore)
    if lod < 2:
        if not heroine.wears_open_cut(g):
            pattern.collar(g, lod, varied(fit, collar_top=0.040))
        g.soft(lod, "wrist_band", "TRIM", both(fore.band(0.90, 0.026, 0.017)), ("forearm",))


def robe(g, fit):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", 0.95)
    under = fitted(ref, {"pelvis": [keep_above(0.93)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck],
                         "upperarm": [], "forearm": [wrist], "hand": [wrist]}, lambda p, base: 0.012)
    glove = fitted(ref, {"forearm": [across(ref, "forearm_l", "hand_l", 0.86, False)], "hand": []}, lambda p, base: 0.006, smooth=6)
    wide_neck = Hole(fit.neck.centre, tuple(r + 0.018 for r in fit.neck.radii), fit.neck.top, fit.neck.tilt)
    yoke = fitted(ref, {"spine": [keep_above(1.402), wide_neck], "chest": [keep_above(1.402), wide_neck], "neck": [wide_neck], "shoulder": [keep_above(1.402), wide_neck],
                        "upperarm": [keep_above(1.402), across(ref, "upperarm_l", "forearm_l", 0.10)]}, lambda p, base: 0.026)
    hips, chest = Trunk(ref, 1.0), Trunk(ref, 1.25, TORSO, 0.06)
    upper, fore = Limb(ref, "upperarm_l", "forearm_l"), Limb(ref, "forearm_l", "hand_l")
    for lod in LODS:
        g.soft(lod, "robe", "CLOTH2", reduced(under, DENSITY * 700), TORSO + ("neck", "shoulder", "upperarm", "forearm"))
        g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 760), ("forearm", "hand"))
        g.soft(lod, "yoke", "METAL", reduced(yoke, DENSITY * 300), TORSO + ("neck", "shoulder", "upperarm"))
        sleeve = upper.tube([(0.30, 0.016), (0.44, 0.026), (0.62, 0.034), (0.80, 0.034), (0.94, 0.018)], tilt=0.006)
        g.soft(lod, "wide_sleeve", "CLOTH2", both(sleeve), ("upperarm",))
        skirt_armour(g, lod, fit, hips, chest, fore)
        if lod < 2:
            g.soft(lod, "sleeve_tie", "CLOTH", both(upper.band(0.95, 0.022, 0.018)), ("upperarm",))


def trousers(g, fit):
    if heroine.wears_open_cut(g):
        heroine.shorts_and_leggings(g, fit)
        return
    ref = g.ref
    ankle = across(ref, "shin_l", "foot_l", 0.72)
    legs = fitted(ref, {"spine": [keep_below(fit.waist + 0.01)], "pelvis": [keep_below(fit.waist + 0.01)], "thigh": [], "shin": [ankle]},
                  lambda p, base: 0.010)
    thigh, shin = Limb(ref, "thigh_l", "shin_l"), Limb(ref, "shin_l", "foot_l")
    for lod in LODS:
        g.soft(lod, "legs", "LEATHER", reduced(legs, DENSITY * 420), ("pelvis", "spine", "thigh", "shin"))
        wide = thigh.tube([(0.30, 0.014), (0.45, 0.026), (0.62, 0.036), (0.80, 0.042), (0.96, 0.040)])
        puffed = shin.tube([(-0.04, 0.038), (0.06, 0.044), (0.16, 0.040), (0.25, 0.026), (0.30, 0.012)])
        g.soft(lod, "wide_legs", "LEATHER", both(merge(wide, puffed)), ("thigh", "shin"))


def boots(g, fit):
    pattern.boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in (0, 1):
        stations = [(0.17, 0.040, -1.25, 1.25), (0.36, 0.036, -1.35, 1.35), (0.64, 0.030, -1.3, 1.3), (0.88, 0.026, -1.1, 1.1)]
        g.rigid(lod, "suneate", "METAL", shin.plate(stations, 0.009, 0.014), "shin")
        grid = shin.plate_grid(stations, 0.014)
        g.rigid(lod, "suneate_rim", "TRIM", merge(*[border(grid, edge, 0.012, shin.outward, 0.005, 0.006) for edge in ("first", "last", "top", "bottom")]), "shin")
        g.rigid(lod, "knee", "TRIM", hexagon(shin.frame(0.05, 0.0, 0.050), 0.044, 0.058, 0.020), "shin", ("shin", "thigh"))
        for k, (high, low) in enumerate(((0.34, 0.52), (0.52, 0.34), (0.60, 0.78), (0.78, 0.60))):
            angles = np.linspace(-1.42, 1.42, 11)
            ridge = 0.014 * (1.0 - np.abs(angles) / 1.42) ** 1.3
            rows = [[shin.ring(high + (low - high) * (a + 1.42) / 2.84 + s * 0.016, 0.041 - 0.010 * abs(a) / 1.42 + r, np.array([a]))[0] for a, r in zip(angles, ridge)] for s in (-1, 1)]
            g.rigid(lod, f"cord{k}", "CLOTH", panel(rows, 0.005, shin.outward), "shin")


def pauldrons(g, fit):
    """Hanging shoulder shields of four lacquered rows under a brass cap."""
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    size = fit.pauldron
    region = ("shoulder", "upperarm")
    for lod in LODS:
        rows = [upper.plate_grid([(t0, 0.030 + 0.007 * k, 0.40, 2.74), (t1 + 0.02, (0.046 + 0.008 * k) * (0.5 + 0.5 * size), 0.36, 2.78)], 0.004) for k, (t0, t1) in enumerate(SODE_ROWS)]
        g.rigid(lod, "sode", "METAL", merge(*[panel(grid, 0.008, upper.outward) for grid in rows]), "upperarm", region)
        cap = upper.plate_grid([(-0.17, 0.004, 0.50, 2.64), (-0.09, 0.034, 0.44, 2.70), (0.02, 0.046, 0.40, 2.74)], 0.010)
        g.rigid(lod, "sode_cap", "METAL", panel(cap, 0.009, upper.outward), "upperarm", region)
        if lod == 2:
            continue
        edges = [border(grid, "bottom", 0.009, upper.outward, 0.006, 0.004) for grid in rows]
        edges += [border(cap, edge, 0.012, upper.outward, 0.005, 0.007) for edge in ("first", "last", "bottom")]
        edges += [border(rows[-1], edge, 0.009, upper.outward, 0.005, 0.005) for edge in ("first", "last")]
        g.rigid(lod, "sode_edges", "TRIM", merge(*edges), "upperarm", region)
        g.rigid(lod, "sode_mark", "TRIM", hexagon(upper.frame(-0.03, math.pi / 2, 0.056), 0.022, 0.026, 0.010), "upperarm", region)
        if lod == 0:
            cords = [box(upper.frame((t0 + t1) / 2, a, 0.043 + 0.008 * k), (0.0035, 0.013, 0.0025), 0.2) for k, (t0, t1) in enumerate(SODE_ROWS) for a in (0.9, 1.57, 2.24)]
            g.rigid(lod, "sode_lacing", "CLOTH", merge(*cords), "upperarm", region)


BOOT_LOOK = {"turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None, "toe_cap": "TRIM"}
COAT_LOOK = {"collar": "CLOTH2"}
PIECES = {"coat": (coat, COAT_LOOK), "trousers": (trousers, {}), "boots": (boots, BOOT_LOOK), "pauldrons": (pauldrons, {})}


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or list(PIECES)
    for gender, fit in pattern.FITS.items():
        for piece in wanted:
            make, look = PIECES[piece]
            g = SetGarment(f"set_ronin_{piece}_{gender}", gender, look)
            make(g, varied(fit))
            g.export()


if __name__ == "__main__":
    main()

"""The seven world boss collections, one set for every class, after docs/concept/legendaer_*.png:
erzbischof     - ivory vestments over violet, gold crosses, capes and tabards
schmiedefuerst - blackened iron with copper edges and glowing furnace grates
admiral        - navy coats with cream facings, gold anchors and chains
schrottbaron   - riveted scrap plates, red rags, a cog as badge
uhrwerkmonarch - ivory plate and cloth with gold edges, clock faces, violet tabards
hueter         - moss cloth, aged bronze, vines, leaves and lanterns
reaktorkoloss  - dark plate with copper edges, tubes and cyan coolant

Writes assets/models/outfits/<collection>_<class>_{coat,trousers,boots,pauldrons}_{m,f}.{mmm,mmb}. The scripts are the
source of these pieces, no .blend is kept (MM_BLEND=1 writes them). Run: python -I relic_sets.py [out_dir]
MM_PIECES=admiral.klinge.coat,... limits it, MM_SHARE=1/3 builds every third piece."""
import math
import os
import sys

import bpy  # noqa: F401 (makes mathutils importable)
import mathutils
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import set_classes as classes
import set_heroine as heroine
import set_schuetze as pattern
import set_themes as themes
from mm_garment import panel
from relic_kit import EMBLEMS, SHOULDER, SKIRT, TORSO, anchor, chain, clock, cross, diamond, grate, lantern, moss, moved, patches, turned, vine, wheel
from set_classes import LODS, cloth_strip, hexagon, skirt_binding, varied
from set_kit import FRONT, OUT, UP, Limb, SetGarment, border, both, box, buckle, cog, gem_plate, loft, merge, rim, unit
from set_themes import BELTS, FELDSCHER, KLINGE, LEGS, NO_BUCKLES, NO_COLLAR, PLATE, disc, pointed_plate, shawl, square_pauldrons, torn_strips, trunks, tube_along

NEAR = (0, 1)


# ---- shared parts

def coat_tail(fit, hips):
    """The grid of the long coat's left tail, as laid by set_schuetze.tails."""
    top, hem = fit.waist - 0.01, fit.hem
    knee = (top + hem) / 2
    return hips.tail([(top, top, 0.42, 3.02, 0.022), (0.86, 0.86, 0.52, 2.96, 0.040), (knee, knee, 0.66, 2.88, 0.060 * fit.flare), (hem - fit.slant, hem + 0.02 + fit.slant, 0.80, 2.76, 0.095 * fit.flare)], 5)[0]


def on_cloth(grid, hips, across, down, lift=0.007):
    g = np.asarray(grid, float)
    j, i = int(round(down * (g.shape[0] - 1))), int(round(across * (g.shape[1] - 1)))
    j, i = min(max(j, 1), g.shape[0] - 2), min(max(i, 1), g.shape[1] - 2)
    side, up = unit(g[j, i + 1] - g[j, i - 1]), unit(g[j - 1, i] - g[j + 1, i])
    normal = unit(np.cross(side, up))
    if normal @ hips.outward(g[j, i][None])[0] < 0:
        side, normal = -side, -normal
    return g[j, i] + normal * lift, (side, unit(np.cross(normal, side)), normal)


def tail_emblems(g, lod, fit, hips, theme, size=0.055, spots=((0.16, 0.80), (0.72, 0.80))):
    if lod < 2:
        grid = coat_tail(fit, hips)
        marks = [EMBLEMS[theme](on_cloth(grid, hips, *spot), size) for spot in spots]
        g.soft(lod, "tail_emblems", "TRIM", both(merge(*marks)), **skirt_binding(fit.waist, fit.hem))


def tabard(g, lod, fit, hips, theme, slot, hem, half=0.32, ease=0.034, point=0.09, size=0.05):
    top = fit.waist - 0.025
    middle = (top + hem) / 2
    cloth_strip(g, lod, "relic_tabard", slot, "TRIM", hips, [(top, top, -half, half, ease), (middle, middle, -half - 0.03, half + 0.03, ease + 0.020), (hem, hem, -half, half, ease + 0.042)], point)
    if lod < 2 and size:
        mark = hips.frame(hem + 0.10, 0.0, ease + 0.055)
        g.rigid(lod, "relic_tabard_mark", "TRIM", EMBLEMS[theme](mark, size), "pelvis", SKIRT, mirrored=False)


def belt_emblem(g, lod, fit, hips, theme, size=0.046):
    if lod < 2:
        g.rigid(lod, "belt_emblem_plate", "TRIM", disc(hips.frame(fit.waist, 0.0, 0.042), size, 0.012, 14), "pelvis", ("pelvis", "spine"), mirrored=False)
        g.rigid(lod, "belt_emblem", "TRIM", EMBLEMS[theme](hips.frame(fit.waist, 0.0, 0.056), size * 0.80), "pelvis", ("pelvis", "spine"), mirrored=False)


def chest_emblem(g, lod, chest, theme, y=1.30, angle=0.0, ease=0.075, size=0.045):
    if lod < 2:
        g.rigid(lod, "chest_emblem", "TRIM", EMBLEMS[theme](chest.frame(y, angle, ease), size), "chest", TORSO, mirrored=False)


def over_cloth(g, lod, fit, hips, slot, front, side, back=None, trim="TRIM"):
    """Short pointed cloths over the hips: front (angle 0.36..1.1), side and an optional back piece."""
    top = fit.waist - 0.02
    strips = [(0.36, 1.12, front, side, 0.030), (-1.12, -0.36, side, front, 0.030)]
    if back:
        strips += [(1.20, 2.20, side, back, 0.026), (-2.20, -1.20, back, side, 0.026)]
    torn_strips(g, lod, "over_cloth", slot, hips, top, strips, trim)


def bracer_window(g, lod, half=(0.024, 0.040)):
    if lod < 2:
        fore = Limb(g.ref, "forearm_l", "hand_l")
        grate(g, lod, "bracer_grate", fore.frame(0.52, 1.6, 0.046), half[0], half[1], 2, "forearm", ("forearm",), True)


def belt_lantern(g, lod, fit, hips, angle, size=0.115, drop=0.050):
    if lod < 2:
        point, axes = hips.frame(fit.waist - drop, angle, 0.085)
        lantern(g, lod, "belt_lantern", point, axes, size, "pelvis", ("pelvis",))


def gold_chain(g, lod, fit, hips, chest, from_chest=False):
    if lod == 0:
        if from_chest:
            line = chain(chest.point(1.38, 0.70, 0.060), chest.point(1.25, 0.10, 0.060), 0.040, FRONT)
            g.rigid(lod, "chest_chain", "TRIM", line, "chest", TORSO + ("shoulder",), mirrored=False)
        else:
            line = chain(hips.point(fit.waist - 0.05, -0.30, 0.070), hips.point(fit.waist - 0.07, -1.25, 0.085), 0.090, unit(FRONT - OUT * 0.6))
            g.rigid(lod, "hip_chain", "TRIM", line, "pelvis", ("pelvis",), mirrored=False)


def belly_grate(g, lod, place, half_w, half_h):
    if not heroine.wears_open_cut(g):
        grate(g, lod, "belly_grate", place, half_w, half_h, 2, "spine", TORSO, False)


def coolant_tube(g, lod, chest):
    """A glowing hose from the breastplate over the left shoulder, held by copper clamps."""
    if lod == 2:
        return
    start = heroine.TOP_HEM + 0.02 if heroine.wears_open_cut(g) else 1.20
    points = [chest.point(start, 0.55, 0.050), chest.point(1.32, 0.68, 0.070), chest.point(1.42, 0.78, 0.075), chest.point(1.46, 1.20, 0.060) + UP * 0.050]
    path = themes.smooth_path(points, 13 if lod == 0 else 7)
    g.rigid(lod, "coolant", "GLOW", tube_along(path, 0.0115), "chest", TORSO + ("shoulder",), mirrored=False)
    if lod == 0:
        g.rigid(lod, "coolant_clamps", "TRIM", merge(*[tube_along(path[k:k + 2], 0.0165) for k in (0, 3, 6, 9, 11)]), "chest", TORSO + ("shoulder",), mirrored=False)


def neck_ring(g, lod, fit, slot="METAL"):
    """A standing iron collar with bolts."""
    hole = fit.neck
    a = np.arange(26) * 2 * math.pi / 26
    ring = lambda grow, y: np.stack([(hole.radii[0] + grow) * np.sin(a), np.full(26, hole.top + y) - 0.022 * np.cos(a), hole.centre[1] + (hole.radii[1] + grow) * np.cos(a)], axis=1)
    centre = np.array([0.0, hole.top, hole.centre[1]])
    outward = lambda p: (p - centre) * np.array([1.0, 0.2, 1.0])
    region = ("neck", "chest", "shoulder")
    g.rigid(lod, "neck_ring", slot, loft([ring(0.046, -0.042), ring(0.042, 0.000), ring(0.030, 0.040)], outward), "chest", region, mirrored=False)
    g.rigid(lod, "neck_ring_inner", slot, loft([ring(0.022, -0.010), ring(0.022, 0.040)], lambda p: -outward(p)), "chest", region, mirrored=False)
    if lod < 2:
        lip = lambda y, grow: loft([ring(grow - 0.010, y - 0.008), ring(grow + 0.006, y - 0.005), ring(grow + 0.006, y + 0.006), ring(grow - 0.010, y + 0.009)], outward)
        g.rigid(lod, "neck_ring_lips", "TRIM", merge(lip(0.036, 0.030), lip(-0.036, 0.046)), "chest", region, mirrored=False)


def rags(g, lod, fit, hips, slot="CLOTH2"):
    torn_strips(g, lod, "rags", slot, hips, fit.waist - 0.02, [(0.24, 0.78, 0.66, 0.48, 0.030), (1.30, 2.00, 0.60, 0.50, 0.034), (-0.70, -0.30, 0.56, 0.70, 0.026), (-2.10, -1.35, 0.48, 0.62, 0.034)])


def scrap_skirt(g, lod, fit, hips):
    """Bent scrap plates hanging over the coat, no two alike."""
    if lod == 2:
        return
    spots = [(-0.95, 0.140, (0.058, 0.070), 0.08), (-1.45, 0.200, (0.062, 0.060), -0.10), (1.05, 0.150, (0.060, 0.064), -0.07), (1.60, 0.215, (0.055, 0.072), 0.10), (-1.15, 0.285, (0.056, 0.056), -0.05), (1.28, 0.300, (0.058, 0.058), 0.06)]
    plates, rivets = zip(*[patches(hips.frame(fit.waist - drop, angle, 0.062 + 0.10 * drop), [(0, 0, *size, turn, 0.0)]) for angle, drop, size, turn in spots])
    binding = skirt_binding(fit.waist, 0.68)
    g.soft(lod, "scrap", "METAL", merge(*plates), **binding)
    if lod == 0:
        g.soft(lod, "scrap_rivets", "TRIM", merge(*rivets), **binding)


def scrap_bracer(g, lod):
    if lod < 2:
        fore = Limb(g.ref, "forearm_l", "hand_l")
        plates, rivets = zip(*[patches(fore.frame(t, a, 0.032), [(0, 0, 0.034, 0.036, turn, 0.0)]) for t, a, turn in ((0.28, 1.7, 0.10), (0.52, 1.3, -0.12), (0.72, 1.9, 0.08))])
        g.rigid(lod, "scrap_bracer", "METAL", merge(*plates), "forearm")
        if lod == 0:
            g.rigid(lod, "scrap_bracer_rivets", "TRIM", merge(*rivets), "forearm")


def hanging_moss(g, lod, name, places, size, bone, region, mirrored=False):
    if lod < 2:
        g.rigid(lod, name, "CLOTH2", moss(places if lod == 0 else places[::2], size), bone, region, mirrored)


def hip_vine(g, lod, fit, hips):
    """A vine slung round the belt, falling down the right leg, with leaves."""
    if lod == 2:
        return
    y = fit.waist
    line = [hips.point(y + 0.015, 0.55, 0.052), hips.point(y - 0.040, 0.0, 0.066), hips.point(y - 0.020, -0.55, 0.064), hips.point(y - 0.060, -1.05, 0.072), hips.point(y - 0.180, -1.25, 0.082), hips.point(y - 0.290, -1.10, 0.090)]
    g.rigid(lod, "hip_vine", "LEATHER", vine(line, 0.012, 4 if lod == 0 else 2), "pelvis", SKIRT, mirrored=False)
    hanging_moss(g, lod, "hip_moss", [hips.frame(y - d, a, 0.082) for a, d in ((-0.90, 0.030), (-1.20, 0.120), (-1.10, 0.220), (0.40, 0.000))], 0.075, "pelvis", SKIRT)


def scales(g, lod, chest, hips, fit):
    """Overlapping bronze leaves over chest and hips."""
    plates = []
    for row, (y, count) in enumerate(((1.375, 4), (1.330, 5), (1.285, 4), (1.240, 3))):
        for k in range(count):
            a = (k - (count - 1) / 2) * 0.26
            point, (_, along, normal) = chest.frame(y, a, 0.052)
            plates.append(pointed_plate(point + along * 0.024, point - along * 0.042, 0.024, normal, 0.010))
    if lod < 2:
        g.soft(lod, "chest_scales", "TRIM", merge(*plates), TORSO)
    skirt = []
    for row, (drop, ease) in enumerate(((0.050, 0.044), (0.115, 0.056), (0.180, 0.070))):
        for k in range(7 if lod < 2 else 4):
            a = 0.42 + (k + 0.5 * (row % 2)) * (0.36 if lod < 2 else 0.63)
            point, (_, along, normal) = hips.frame(fit.waist - drop, a, ease)
            skirt.append(pointed_plate(point + along * 0.050, point - along * 0.070, 0.044 if lod < 2 else 0.070, normal, 0.010))
    g.soft(lod, "hip_scales", "METAL", both(merge(*skirt)), **skirt_binding(fit.waist, 0.70))


# ---- coats

def vesper_schuetze(g, fit):
    fit = varied(fit, hem=fit.hem - 0.04, slant=0.06, flare=fit.flare * 1.1, collar_top=fit.collar_top * 1.25)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        classes.cape(g, lod, chest)
        shawl(g, lod, fit, "CLOTH", 0.060, trim="TRIM")
        tabard(g, lod, fit, hips, "erzbischof", "CLOTH", 0.60, half=0.24, size=0.060)
        tail_emblems(g, lod, fit, hips, "erzbischof", 0.075)
        belt_emblem(g, lod, fit, hips, "erzbischof")
        if lod < 2:
            themes.belt_vials(g, lod, fit, hips, (0.62, 0.84, 1.06, 1.28))


def vesper_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        torn_strips(g, lod, "vestment", "CLOTH2", hips, fit.waist - 0.02, [(0.30, 0.95, 0.46, 0.38, -0.020), (-0.95, -0.30, 0.38, 0.46, -0.020)], "TRIM")
        tabard(g, lod, fit, hips, "erzbischof", "CLOTH", 0.52, half=0.30, ease=0.036, size=0.085)
        belt_emblem(g, lod, fit, hips, "erzbischof", 0.055)
        if lod < 2:
            ribs = [pointed_plate(p + a[1] * 0.018, p - a[1] * 0.030 + a[0] * s * 0.050, 0.013, a[2], 0.010) for y in ((1.345, 1.300, 1.262) if heroine.wears_open_cut(g) else (1.345, 1.300, 1.255, 1.210)) for s in (-1, 1) for p, a in [chest.frame(y, s * 0.16, 0.070)]]
            g.rigid(lod, "ribs", "TRIM", merge(*ribs), "chest", TORSO, mirrored=False)


def vesper_feldscher(g, fit):
    fit = varied(fit, hem=fit.hem - 0.10, slant=0.05, flare=fit.flare * 1.15)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.080, trim="TRIM")
        themes.court_tails(g, lod, fit, hips)
        tabard(g, lod, fit, hips, "erzbischof", "LEATHER", 0.50, half=0.26, ease=0.040, size=0.080)
        tail_emblems(g, lod, fit, hips, "erzbischof", 0.070)
        chest_emblem(g, lod, chest, "erzbischof", 1.31, 0.0, 0.062, 0.050)


def vesper_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        over_cloth(g, lod, fit, hips, "CLOTH", 0.66, 0.46, 0.54)
        tabard(g, lod, fit, hips, "erzbischof", "CLOTH", 0.62, half=0.22, ease=0.052, size=0.066)
        belt_emblem(g, lod, fit, hips, "erzbischof")


def furnace_schuetze(g, fit):
    fit = varied(fit, slant=0.01, flare=fit.flare * 1.1, collar_top=fit.collar_top * 1.2)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        classes.scarf(g, lod, fit)
        belt_emblem(g, lod, fit, hips, "schmiedefuerst")
        belt_lantern(g, lod, fit, hips, -0.72, 0.150)
        bracer_window(g, lod)
        if lod < 2:
            grate(g, lod, "chest_grate", chest.frame(1.27, 0.0, 0.052), 0.046, 0.044, 3, "chest", TORSO, False)


def furnace_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        neck_ring(g, lod, fit)
        tabard(g, lod, fit, hips, "schmiedefuerst", "METAL", 0.70, half=0.24, ease=0.040, size=0)
        bracer_window(g, lod, (0.034, 0.052))
        if lod < 2:
            grate(g, lod, "chest_grate", chest.frame(1.315, 0.0, 0.072), 0.105, 0.066, 6, "chest", TORSO, False)
            belly_grate(g, lod, chest.frame(1.165, 0.0, 0.066), 0.040, 0.034)


def furnace_feldscher(g, fit):
    classes.feldscher_coat(g, varied(fit, slant=0.01, flare=fit.flare * 1.1))
    hips, chest = trunks(g)
    for lod in LODS:
        neck_ring(g, lod, fit, "LEATHER")
        belt_emblem(g, lod, fit, hips, "schmiedefuerst")
        if lod < 2:
            themes.hoses(g, lod, chest)
            grate(g, lod, "chest_grate", chest.frame(1.27, 0.0, 0.056), 0.038, 0.050, 2, "chest", TORSO, False)


def furnace_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        torn_strips(g, lod, "iron_skirt", "LEATHER", hips, fit.waist - 0.02, [(0.34, 0.94, 0.74, 0.60, 0.034), (0.90, 1.60, 0.66, 0.54, 0.042), (1.56, 2.40, 0.60, 0.50, 0.040), (-0.94, -0.34, 0.60, 0.74, 0.034), (-1.60, -0.90, 0.54, 0.66, 0.042), (-2.40, -1.56, 0.50, 0.60, 0.040)], "TRIM")
        tabard(g, lod, fit, hips, "schmiedefuerst", "LEATHER", 0.74, half=0.20, ease=0.050, size=0)
        belt_emblem(g, lod, fit, hips, "schmiedefuerst")
        bracer_window(g, lod)
        if lod < 2:
            grate(g, lod, "tabard_grate", hips.frame(0.84, 0.0, 0.082), 0.026, 0.040, 2, "pelvis", SKIRT, False)


def tide_schuetze(g, fit):
    fit = varied(fit, slant=0.05, flare=fit.flare * 1.25, collar_top=fit.collar_top * 1.3)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.050, trim="TRIM")
        tail_emblems(g, lod, fit, hips, "admiral", 0.080)
        gold_chain(g, lod, fit, hips, chest)
        gold_chain(g, lod, fit, hips, chest, True)
        jabot(g, lod, chest)
        belt_lantern(g, lod, fit, hips, -1.30, 0.110, 0.120)


def jabot(g, lod, chest):
    """A cream neckcloth in three folds."""
    if lod == 2:
        return
    folds = []
    for k, (y, half, drop) in enumerate(((1.455, 0.16, 0.065), (1.415, 0.22, 0.070), (1.370, 0.17, 0.075))):
        rows = [[chest.point(y - drop * t, a * (1 - 0.15 * t), 0.052 + 0.010 * k * 0.4 + 0.012 * t + 0.006 * math.cos(9 * a / half)) for a in np.linspace(-half, half, 11)] for t in (0.0, 0.5, 1.0)]
        folds.append(panel(rows, 0.005, chest.outward))
    g.soft(lod, "jabot", "CLOTH2", merge(*folds), TORSO)


def tide_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.030)
        torn_strips(g, lod, "admiral_coat", "CLOTH", hips, fit.waist - 0.02, [(0.34, 1.25, 0.50, 0.42, -0.020), (1.20, 2.10, 0.42, 0.40, -0.020), (-1.25, -0.34, 0.42, 0.50, -0.020), (-2.10, -1.20, 0.40, 0.42, -0.020)], "TRIM")
        gold_chain(g, lod, fit, hips, chest)
        gold_chain(g, lod, fit, hips, chest, True)
        if lod < 2:
            g.rigid(lod, "gorget", "CLOTH2", hexagon(chest.frame(1.375, 0.0, 0.062), 0.066, 0.046, 0.008, 0.85), "chest", TORSO, mirrored=False)
            g.rigid(lod, "gorget_anchor", "TRIM", anchor(chest.frame(1.375, 0.0, 0.072), 0.036), "chest", TORSO, mirrored=False)
            marks = [anchor(hips.frame(0.58, a, 0.075), 0.060) for a in (0.72,)]
            g.soft(lod, "coat_anchors", "TRIM", both(merge(*marks)), **skirt_binding(fit.waist, 0.45))


def tide_feldscher(g, fit):
    fit = varied(fit, slant=0.03, flare=fit.flare * 1.2, collar_top=fit.collar_top * 1.2)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.080, trim="TRIM")
        jabot(g, lod, chest)
        tail_emblems(g, lod, fit, hips, "admiral", 0.075)
        gold_chain(g, lod, fit, hips, chest)
        if lod < 2:
            point, axes = hips.frame(fit.waist - 0.20, -1.12, 0.060)
            g.rigid(lod, "medic_bag", "LEATHER", merge(box((point, axes), (0.078, 0.056, 0.036), 0.10), box((point + axes[1] * 0.034 + axes[2] * 0.066, axes), (0.080, 0.026, 0.006), 0.2)), "pelvis", SKIRT, mirrored=False)
            face = (point + axes[2] * 0.074 - axes[1] * 0.006, axes)
            g.rigid(lod, "medic_bag_cross", "TRIM", merge(disc(face, 0.028, 0.005, 12), box(moved(face, out=0.005), (0.006, 0.018, 0.003), 0.2), box(moved(face, out=0.005), (0.018, 0.006, 0.003), 0.2)), "pelvis", SKIRT, mirrored=False)


def tide_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        over_cloth(g, lod, fit, hips, "CLOTH", 0.62, 0.48, 0.56)
        belt_lantern(g, lod, fit, hips, -1.05, 0.105, 0.075)
        if lod < 2:
            g.soft(lod, "cloth_anchors", "TRIM", both(anchor(hips.frame(0.70, 0.70, 0.072), 0.050)), **skirt_binding(fit.waist, 0.50))


def salvage_schuetze(g, fit):
    fit = varied(fit, slant=0.05)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        rags(g, lod, fit, hips)
        scrap_skirt(g, lod, fit, hips)
        scrap_bracer(g, lod)
        chest_emblem(g, lod, chest, "schrottbaron", 1.385, -0.62, 0.050, 0.044)
        if lod < 2:
            themes.belt_vials(g, lod, fit, hips, (-0.52, -0.74))


def salvage_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        rags(g, lod, fit, hips)
        scrap_skirt(g, lod, fit, hips)
        chest_emblem(g, lod, chest, "schrottbaron", 1.375, -0.58, 0.070, 0.058)
        if lod < 2:
            spec = [(-0.060, 0.045, 0.052, 0.044, 0.12, 0.0), (0.055, 0.030, 0.056, 0.050, -0.10, 0.003), (-0.045, -0.050, 0.060, 0.040, -0.06, 0.004), (0.060, -0.062, 0.046, 0.036, 0.14, 0.0)]
            plates, rivets = patches(chest.frame(1.285, 0.0, 0.066), spec)
            g.rigid(lod, "breast_patches", "METAL", plates, "chest", TORSO, mirrored=False)
            g.rigid(lod, "breast_rivets", "TRIM", rivets, "chest", TORSO, mirrored=False)


def salvage_feldscher(g, fit):
    fit = varied(fit, slant=0.04)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH2", 0.050, torn=0.040)
        rags(g, lod, fit, hips)
        scrap_skirt(g, lod, fit, hips)
        chest_emblem(g, lod, chest, "schrottbaron", 1.385, 0.56, 0.062, 0.040)


def salvage_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        rags(g, lod, fit, hips)
        scrap_skirt(g, lod, fit, hips)
        scrap_bracer(g, lod)
        chest_emblem(g, lod, chest, "schrottbaron", 1.360, -0.62, 0.060, 0.044)


def hour_schuetze(g, fit):
    fit = varied(fit, slant=0.12, hem=fit.hem - 0.02, flare=fit.flare * 1.15, collar_top=fit.collar_top * 1.15)
    pattern.coat(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        themes.court_tails(g, lod, fit, hips, "CLOTH2")
        tabard(g, lod, fit, hips, "uhrwerkmonarch", "CLOTH2", 0.52, half=0.20, ease=0.042, point=0.12, size=0.034)
        belt_emblem(g, lod, fit, hips, "uhrwerkmonarch", 0.050)
        if lod < 2:
            g.rigid(lod, "tabard_stone", "METAL", diamond(hips.frame(0.52, 0.0, 0.100), 0.026, 0.060, 0.010), "pelvis", SKIRT, mirrored=False)


def hour_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        torn_strips(g, lod, "court_cloth", "CLOTH2", hips, fit.waist - 0.02, [(0.30, 1.10, 0.50, 0.38, -0.022), (1.05, 2.00, 0.40, 0.34, -0.022), (-1.10, -0.30, 0.38, 0.50, -0.022), (-2.00, -1.05, 0.34, 0.40, -0.022)], "TRIM")
        tabard(g, lod, fit, hips, "uhrwerkmonarch", "CLOTH2", 0.60, half=0.26, ease=0.038, point=0.12, size=0.044)
        belt_emblem(g, lod, fit, hips, "uhrwerkmonarch", 0.056)
        chest_emblem(g, lod, chest, "uhrwerkmonarch", 1.320, 0.0, 0.074, 0.062)


def hour_feldscher(g, fit):
    fit = varied(fit, hem=fit.hem - 0.12, slant=0.10, flare=fit.flare * 1.2)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.070, trim="TRIM")
        themes.court_tails(g, lod, fit, hips, "CLOTH2")
        tabard(g, lod, fit, hips, "uhrwerkmonarch", "CLOTH", 0.52, half=0.22, ease=0.046, point=0.12, size=0.036)
        belt_emblem(g, lod, fit, hips, "uhrwerkmonarch", 0.050)
        wide_sleeve(g, lod, fore)


def wide_sleeve(g, lod, fore):
    """A bell sleeve that opens towards the hand, lined in violet."""
    bell = [(0.02, 0.022), (0.34, 0.040), (0.62, 0.066), (0.84, 0.090)]
    grid = [fore.ring(t, ease) for t, ease in bell]
    g.soft(lod, "bell", "CLOTH", both(loft(grid, fore.outward)), ("forearm",))
    inner = [fore.ring(t, ease - 0.004) for t, ease in bell[1:]]
    g.soft(lod, "bell_lining", "CLOTH2", both(loft(inner, lambda p: -fore.outward(p))), ("forearm",))
    if lod < 2:
        g.soft(lod, "bell_trim", "TRIM", both(fore.tube([(0.805, 0.088), (0.812, 0.097), (0.850, 0.101), (0.856, 0.090)])), ("forearm",))


def hour_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        over_cloth(g, lod, fit, hips, "CLOTH", 0.70, 0.40, 0.50)
        tabard(g, lod, fit, hips, "uhrwerkmonarch", "CLOTH2", 0.58, half=0.24, ease=0.048, point=0.12, size=0)
        belt_emblem(g, lod, fit, hips, "uhrwerkmonarch", 0.050)
        chest_emblem(g, lod, chest, "uhrwerkmonarch", 1.350, 0.0, 0.066, 0.036)


def verdant_schuetze(g, fit):
    fit = varied(fit, slant=0.04, flare=fit.flare * 1.1)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        classes.scarf(g, lod, fit)
        hip_vine(g, lod, fit, hips)
        belt_lantern(g, lod, fit, hips, -0.62, 0.140)
        tabard(g, lod, fit, hips, "hueter", "LEATHER", 0.68, half=0.20, ease=0.040, size=0)
        tail_emblems(g, lod, fit, hips, "hueter", 0.075)
        hanging_moss(g, lod, "hem_moss", [on_cloth(coat_tail(fit, hips), hips, u, 0.62 + 0.10 * (k % 2), 0.010) for k, u in enumerate((0.24, 0.42, 0.62, 0.82))], 0.085, "pelvis", SKIRT)


def verdant_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        hip_vine(g, lod, fit, hips)
        tabard(g, lod, fit, hips, "hueter", "CLOTH", 0.60, half=0.28, ease=0.038, size=0)
        if lod < 2:
            g.rigid(lod, "tabard_wheel", "TRIM", wheel(hips.frame(0.74, 0.0, 0.074), 0.044), "pelvis", SKIRT, mirrored=False)
            g.rigid(lod, "chest_wheel", "TRIM", wheel(chest.frame(1.310, 0.0, 0.072), 0.056), "chest", TORSO, mirrored=False)
        hanging_moss(g, lod, "collar_moss", [chest.frame(1.43, a, 0.060) for a in (-0.9, -0.5, 0.45, 0.85)], 0.080, "chest", TORSO + ("shoulder",))


def verdant_feldscher(g, fit):
    fit = varied(fit, slant=0.05, flare=fit.flare * 1.15)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        classes.scarf(g, lod, fit)
        hip_vine(g, lod, fit, hips)
        torn_strips(g, lod, "under_green", "LEATHER", hips, fit.waist - 0.02, [(1.10, 2.00, fit.hem + 0.06, fit.hem - 0.06, -0.020), (-2.00, -1.10, fit.hem - 0.06, fit.hem + 0.06, -0.020)])
        tabard(g, lod, fit, hips, "hueter", "CLOTH", 0.52, half=0.24, ease=0.046, size=0.075)
        belt_lantern(g, lod, fit, hips, -0.80, 0.135)
        if lod < 2:
            g.rigid(lod, "breast_lamp", "GLOW", disc(chest.frame(1.285, 0.0, 0.064), 0.034, 0.018, 12), "chest", TORSO, mirrored=False)
            g.rigid(lod, "breast_lamp_ring", "TRIM", merge(cog(chest.frame(1.285, 0.0, 0.062), 0.050, 10, 0.012, 0.70), *[box(turned(chest.frame(1.285, 0.0, 0.080), a), (0.003, 0.034, 0.003), 0.3) for a in (0.0, math.pi / 2)]), "chest", TORSO, mirrored=False)


def verdant_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        scales(g, lod, chest, hips, fit)
        tabard(g, lod, fit, hips, "hueter", "CLOTH", 0.64, half=0.22, ease=0.046, size=0.064)
        torn_strips(g, lod, "leaf_cloth", "CLOTH", hips, fit.waist - 0.02, [(1.00, 2.10, 0.60, 0.44, -0.010), (-2.10, -1.00, 0.44, 0.60, -0.010)])
        hanging_moss(g, lod, "hip_moss", [hips.frame(fit.waist - 0.24, a, 0.082) for a in (-1.35, -1.75, 1.45)], 0.090, "pelvis", SKIRT)


def reactor_schuetze(g, fit):
    fit = varied(fit, slant=0.0, flare=fit.flare * 1.1, collar_top=fit.collar_top * 1.3)
    pattern.coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        coolant_tube(g, lod, chest)
        hem_plates(g, lod, fit, hips)
        if lod < 2:
            grate(g, lod, "chest_grate", chest.frame(1.26, 0.0, 0.052), 0.040, 0.044, 2, "chest", TORSO, False)


def hem_plates(g, lod, fit, hips):
    """Riveted copper corners on the coat's front edges."""
    if lod == 2:
        return
    grid = coat_tail(fit, hips)
    plates, rivets = zip(*[patches(on_cloth(grid, hips, u, v, 0.008), [(0, 0, w, h, 0.0, 0.0)]) for u, v, w, h in ((0.10, 0.90, 0.030, 0.052), (0.06, 0.72, 0.020, 0.034), (0.50, 0.93, 0.050, 0.030), (0.86, 0.92, 0.034, 0.040))])
    g.soft(lod, "hem_plates", "TRIM", both(merge(*plates)), **skirt_binding(fit.waist, fit.hem))
    if lod == 0:
        g.soft(lod, "hem_rivets", "TRIM", both(merge(*rivets)), **skirt_binding(fit.waist, fit.hem))


def reactor_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        neck_ring(g, lod, fit)
        coolant_tube(g, lod, chest)
        chest_emblem(g, lod, chest, "reaktorkoloss", 1.345, 0.0, 0.074, 0.050)
        if lod < 2:
            belly_grate(g, lod, chest.frame(1.175, 0.0, 0.066), 0.044, 0.056)
            themes.hoses(g, lod, chest)


def reactor_feldscher(g, fit):
    fit = varied(fit, slant=0.0, flare=fit.flare * 1.1, collar_top=fit.collar_top * 1.2)
    classes.feldscher_coat(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.075, trim="TRIM")
        hem_plates(g, lod, fit, hips)
        if lod < 2:
            grate(g, lod, "chest_grate", chest.frame(1.25, 0.0, 0.058), 0.038, 0.040, 2, "chest", TORSO, False)
            themes.gauge(g, lod, hips, fit.waist - 0.05, -0.55, 0.060)


def reactor_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        coolant_tube(g, lod, chest)
        over_cloth(g, lod, fit, hips, "LEATHER", 0.76, 0.50, 0.58)
        tabard(g, lod, fit, hips, "reaktorkoloss", "LEATHER", 0.70, half=0.20, ease=0.050, size=0)
        chest_emblem(g, lod, chest, "reaktorkoloss", 1.335, 0.0, 0.068, 0.040)
        if lod < 2:
            belly_grate(g, lod, chest.frame(1.180, 0.0, 0.056), 0.030, 0.040)
            line = [hips.point(fit.waist - 0.030, -0.35, 0.070), hips.point(fit.waist - 0.075, -0.80, 0.080), hips.point(fit.waist - 0.095, -1.35, 0.078)]
            g.rigid(lod, "hip_coolant", "GLOW", tube_along(themes.smooth_path(line, 9), 0.011), "pelvis", ("pelvis",), mirrored=False)


# ---- trousers and boots

def on_knee(g, make):
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in NEAR:
        make(lod, shin)


def legs_for(theme, heavy):
    def build(g, fit):
        (classes.bollwerk_greaves if heavy else pattern.trousers)(g, fit)
        thigh = Limb(g.ref, "thigh_l", "shin_l")
        region = ("shin", "thigh")

        def knee(lod, shin):
            base = shin.frame(0.0, 0.0, 0.050)
            if theme in ("schmiedefuerst", "reaktorkoloss"):
                g.rigid(lod, "knee_cop", "METAL", shin.plate([(-0.17, 0.026, -1.2, 1.2), (0.0, 0.040, -1.4, 1.4), (0.15, 0.028, -1.2, 1.2)], 0.010, 0.010), "shin", region)
                if theme == "schmiedefuerst":
                    grate(g, lod, "knee_grate", shin.frame(0.0, 0.0, 0.058), 0.036, 0.048, 2, "shin", region, True)
                else:
                    g.rigid(lod, "knee_disc", "TRIM", merge(cog(shin.frame(0.0, 0.0, 0.056), 0.048, 9, 0.010, 0.60), hexagon(shin.frame(0.0, 0.0, 0.056), 0.024, 0.026, 0.014)), "shin", region)
            elif theme == "schrottbaron":
                plates, rivets = patches(shin.frame(0.0, 0.0, 0.044), [(0.0, 0.030, 0.050, 0.044, 0.10, 0.0), (0.004, -0.042, 0.044, 0.040, -0.12, 0.005)])
                g.rigid(lod, "knee_scrap", "METAL", plates, "shin", region)
                g.rigid(lod, "knee_scrap_rivets", "TRIM", rivets, "shin", region)
                strips, bolts = patches(thigh.frame(0.82 if heroine.wears_open_cut(g) else 0.55, 1.2, 0.030), [(0.0, 0.0, 0.050, 0.060, 0.08, 0.0)])
                g.rigid(lod, "thigh_scrap", "METAL", strips, "thigh")
                g.rigid(lod, "thigh_scrap_rivets", "TRIM", bolts, "thigh")
            elif theme in ("erzbischof", "uhrwerkmonarch", "admiral"):
                point, (side, up, normal) = base
                g.rigid(lod, "knee_star", "TRIM", merge(pointed_plate(point - UP * 0.010, point + UP * 0.120, 0.046, normal, 0.022), pointed_plate(point + UP * 0.012, point - UP * 0.120, 0.044, normal, 0.022)), "shin", region)
                mark = moved(base, out=0.022)
                g.rigid(lod, "knee_mark", "TRIM", {"erzbischof": cross, "uhrwerkmonarch": clock, "admiral": anchor}[theme](mark, 0.030), "shin", region)
            else:
                g.rigid(lod, "knee_dome", "METAL", shin.plate([(-0.15, 0.026, -1.1, 1.1), (0.0, 0.048, -1.35, 1.35), (0.13, 0.030, -1.1, 1.1)], 0.010, 0.016), "shin", region)
                g.rigid(lod, "knee_ribs", "TRIM", merge(*[shin.plate([(t - 0.018, 0.052 - abs(t) * 0.10, -1.2, 1.2), (t + 0.018, 0.052 - abs(t) * 0.10, -1.2, 1.2)], 0.006, 0.016) for t in (-0.11, 0.0, 0.11)]), "shin", region)
                g.rigid(lod, "thigh_vine", "LEATHER", vine([thigh.frame(t, a, 0.014 if heroine.wears_open_cut(g) else 0.024)[0] for t, a in ((0.30, 0.6), (0.45, 1.6), (0.60, 2.6), (0.75, 3.7), (0.88, 4.9))], 0.010, 3), "thigh")
        on_knee(g, knee)
    return build


def boots_for(theme, heavy):
    def build(g, fit):
        {"erzbischof": themes.pointed_greaves, "uhrwerkmonarch": themes.pointed_greaves}.get(theme, classes.plated_boots)(g, fit)
        shin = Limb(g.ref, "shin_l", "foot_l")
        for lod in NEAR:
            front = shin.frame(0.50, 0.0, 0.056)
            if theme in ("schmiedefuerst", "reaktorkoloss"):
                g.rigid(lod, "shin_ribs", "TRIM", merge(*[shin.plate([(t - 0.022, 0.050, -1.2, 1.2), (t + 0.022, 0.050, -1.2, 1.2)], 0.007, 0.014) for t in (0.34, 0.68)]), "shin")
                if heavy:
                    grate(g, lod, "shin_grate", shin.frame(0.51, 0.0, 0.058), 0.026, 0.042, 1, "shin", ("shin",), True)
                    pistons = [tube_along([shin.frame(t, a, 0.052)[0] for t in (0.24, 0.42, 0.60, 0.80)], 0.012, 6) for a in (1.5, -1.5)]
                    g.rigid(lod, "pistons", "TRIM", merge(*pistons), "shin")
            elif theme == "schrottbaron":
                plates, rivets = patches(front, [(0.004, 0.060, 0.042, 0.050, 0.10, 0.0), (-0.006, -0.036, 0.038, 0.052, -0.10, 0.004)])
                g.rigid(lod, "shin_scrap", "METAL", plates, "shin")
                g.rigid(lod, "shin_scrap_rivets", "TRIM", rivets, "shin")
            elif theme == "hueter":
                g.rigid(lod, "shin_ribs", "TRIM", merge(*[shin.plate([(t - 0.018, 0.048, -1.2, 1.2), (t + 0.018, 0.048, -1.2, 1.2)], 0.006, 0.014) for t in (0.40, 0.70)]), "shin")
                hanging_moss(g, lod, "shin_moss", [shin.frame(t, a, 0.044) for t, a in ((0.24, 0.9), (0.30, 1.6), (0.36, -1.2))], 0.070, "shin", ("shin",), True)
            else:
                g.rigid(lod, "shin_mark", "TRIM", EMBLEMS[theme](front, 0.040 if theme == "uhrwerkmonarch" else 0.055), "shin")
            ankle = [(0.86, 0.036, -1.7, 1.7), (0.95, 0.044, -1.8, 1.8)]
            g.rigid(lod, "ankle", "TRIM", shin.plate(ankle, 0.008, 0.008), "shin")
            if heavy:
                g.rigid(lod, "greave_wings", "METAL", shin.plate([(0.10, 0.052, 0.7, 2.3), (0.30, 0.056, 0.6, 2.5), (0.62, 0.044, 0.8, 2.3)], 0.010, 0.010), "shin")
                g.rigid(lod, "greave_wing_rims", "TRIM", rim(shin.plate_grid([(0.10, 0.052, 0.7, 2.3), (0.30, 0.056, 0.6, 2.5), (0.62, 0.044, 0.8, 2.3)], 0.010), 0.012, shin.outward), "shin")
    return build


# ---- shoulders

def cap_height(origin, direction, fallback):
    """How far the modelled shoulder cap reaches from the joint in this direction."""
    reach = []
    for mesh in bpy.data.meshes:
        if mesh.name.split("@")[0] not in ("lames", "inlay") or not mesh.name.endswith("@0"):
            continue
        mesh.calc_loop_triangles()
        for t in mesh.loop_triangles:
            hit = mathutils.geometry.intersect_ray_tri(*(mesh.vertices[k].co for k in t.vertices), mathutils.Vector(direction), mathutils.Vector(origin), True)
            if hit is not None and np.dot(np.array(hit) - origin, direction) > 0:
                reach.append(np.linalg.norm(np.array(hit) - origin))
    return max(reach, default=fallback)


def shoulder_place(g, fit, up=0.60, lift=0.0, forward=0.0):
    """A place on the modelled shoulder cap, `lift` above it; `up` is the angle from the outside to the top."""
    ball = g.ref.joint("upperarm_l")
    normal = unit(OUT * math.cos(up) + UP * math.sin(up) + FRONT * forward)
    across = unit(np.cross(UP, normal))
    return ball + normal * (cap_height(ball, normal, 0.130 * fit.pauldron) + lift), (across, unit(np.cross(normal, across)), normal)


def vesper_shoulders(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.08))
    for lod in NEAR:
        size = fit.pauldron
        g.rigid(lod, "cap_cross", "TRIM", cross(shoulder_place(g, fit, 0.62, 0.004), 0.060 * size), "upperarm", SHOULDER)
        root, (across, along, normal) = shoulder_place(g, fit, 1.05, -0.010)
        fins = [pointed_plate(root + across * z * size, root + across * z * 1.25 * size + (normal * 0.080 + UP * 0.020) * size * h, 0.020 * size, across, 0.008) for z, h in ((-0.050, 0.8), (0.0, 1.1), (0.050, 0.8))]
        g.rigid(lod, "fins", "TRIM", merge(*fins), "upperarm", SHOULDER)


def furnace_shoulders(g, fit):
    square_pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.98))
    for lod in NEAR:
        ball = g.ref.joint("upperarm_l")
        size = fit.pauldron
        for name, lift, tilt, slide, w, h in (("cap_grate", 0.128, 1.05, 0.004, 0.056, 0.036), ("arm_grate", 0.122, 0.22, -0.036, 0.050, 0.030)):
            normal = np.array([math.cos(tilt), math.sin(tilt), 0.0])
            along = np.array([-math.sin(tilt), math.cos(tilt), 0.0])
            grate(g, lod, name, (ball + (normal * lift + along * slide) * size, (FRONT, along, normal)), w * size, h * size, 3, "upperarm", SHOULDER, True)


def tide_shoulders(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.10))
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    for lod in NEAR:
        g.rigid(lod, "cap_anchor", "TRIM", anchor(shoulder_place(g, fit, 0.55, 0.004), 0.050 * size), "upperarm", SHOULDER)
        if lod == 0:
            tassels = []
            for k in range(9):
                a = -1.05 + 2.1 * k / 8
                top = ball + np.array([math.cos(a) * 0.128, -0.022, math.sin(a) * 0.108]) * size
                tassels.append(tube_along([top, top + np.array([0.006, -0.028, 0.0]), top + np.array([0.008, -0.056, 0.0])], 0.0085 * size, 5))
            g.rigid(lod, "tassels", "TRIM", merge(*tassels), "upperarm", SHOULDER)


def one_side(g, lod, name, slot, shape, bone, region, right):
    g.add(lod, name, slot, g.at_distance(shape.mirrored() if right else shape, lod), region, anchor=bone + ("_r" if right else "_l"), anchor_curve=[(0.0, 1.0), (2.5, 1.0)])


def salvage_shoulders(g, fit):
    """Scrap plates on the left, a mantle of red rags on the right."""
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.84))
    for lod in LODS:
        place = shoulder_place(g, fit, 0.95, 0.0)
        s = size
        bent = [patches(shoulder_place(g, fit, up, lift, forward), [(0.0, 0.0, w * s, h * s, turn, 0.0)]) for up, forward, lift, w, h, turn in ((1.00, -0.25, 0.004, 0.066, 0.046, 0.14), (0.55, 0.22, 0.010, 0.068, 0.046, -0.10), (0.05, -0.10, 0.008, 0.062, 0.042, 0.10))]
        plates, rivets = merge(*[pair[0] for pair in bent]), merge(*[pair[1] for pair in bent])
        one_side(g, lod, "scrap_plates", "METAL", plates, "upperarm", SHOULDER, False)
        if lod < 2:
            one_side(g, lod, "scrap_rivets", "TRIM", rivets, "upperarm", SHOULDER, False)
            spike = pointed_plate(place[0] - place[1][2] * 0.030 * s, place[0] + (UP * 0.090 + OUT * 0.030) * s, 0.030 * s, OUT, 0.010)
            one_side(g, lod, "scrap_fin", "METAL", spike, "upperarm", SHOULDER, False)
        strips = []
        for row, (up, length, count) in enumerate(((1.15, 0.12, 5), (0.80, 0.14, 7), (0.42, 0.15, 7))):
            for k in range(count):
                turn = (k - (count - 1) / 2) * 0.36
                normal = unit(OUT * math.cos(up) * math.cos(turn) + UP * math.sin(up) + FRONT * math.sin(turn) * (0.55 + 0.45 * math.cos(up)))
                root = ball + normal * (0.128 + 0.010 * (2 - row)) * s
                down = unit(-UP + normal * 0.40 + FRONT * 0.10 * math.sin(3 * k))
                strips.append(pointed_plate(root, root + down * length * s * (0.85 + 0.25 * math.sin(2.1 * k + row)), 0.026 * s, normal, 0.006))
        one_side(g, lod, "rag_mantle", "CLOTH2", merge(*strips), "upperarm", SHOULDER, True)


def hour_shoulders(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.10))
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    for lod in NEAR:
        g.rigid(lod, "cap_clock", "TRIM", clock(shoulder_place(g, fit, 0.55, 0.004, 0.25), 0.046 * size), "upperarm", SHOULDER)
        sweep = [pointed_plate(ball + np.array([-0.020, 0.098, 0.0]) * size + FRONT * z * size, ball + np.array([0.175, 0.112 - 0.020 * abs(z) * 10, 1.25 * z]) * size, 0.036 * size, unit(UP + OUT * 0.25), 0.012) for z in (-0.060, 0.0, 0.060)]
        g.rigid(lod, "sweep", "METAL", merge(*sweep), "upperarm", SHOULDER)


def verdant_shoulders(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.04))
    size = fit.pauldron
    for lod in NEAR:
        g.rigid(lod, "cap_wheel", "TRIM", wheel(shoulder_place(g, fit, 0.50, 0.004), 0.042 * size), "upperarm", SHOULDER)
        tufts = []
        for k, (up, forward) in enumerate(((1.35, 0.55), (1.30, -0.10), (1.25, -0.60), (0.95, 0.85), (0.90, -0.80), (0.30, 0.75), (0.25, -0.70))):
            tufts.append(shoulder_place(g, fit, up, 0.002, forward))
        hanging_moss(g, lod, "cap_moss", tufts, 0.085 * size, "upperarm", SHOULDER, True)


def reactor_shoulders(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.08))
    size = fit.pauldron
    ball = g.ref.joint("upperarm_l")
    for lod in NEAR:
        g.rigid(lod, "cap_wheel", "TRIM", wheel(shoulder_place(g, fit, 0.50, 0.004), 0.046 * size), "upperarm", SHOULDER)
        arc = [ball + np.array([0.150 * math.cos(0.95), 0.168 * math.sin(0.95) + 0.010, 0.0]) * size + FRONT * z * size for z in (-0.080, -0.040, 0.0, 0.040, 0.080)]
        g.rigid(lod, "cap_coolant", "GLOW", tube_along(arc, 0.010 * size, 6), "upperarm", SHOULDER)
        g.rigid(lod, "cap_clamps", "TRIM", merge(*[tube_along([p - FRONT * 0.007, p + FRONT * 0.007], 0.015 * size, 6) for p in (arc[0], arc[2], arc[4])]), "upperarm", SHOULDER)


# ---- which cloth goes where

DARK_COAT = {**BELTS, "coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "LEATHER", "sleeve_band_high": None, "sleeve_band_low": None, "bracer": "METAL", "apron": None, "apron_trim": None, "embroidery": None}
FACED_COAT = {**DARK_COAT, "lapel": "CLOTH2", "plastron": "LEATHER", "sleeve": "CLOTH", "apron": "CLOTH2"}
MEDIC_COAT = {**FELDSCHER, "tail_trim": "TRIM", "bracer": "METAL", "embroidery": None, "tabard": None, "tabard_trim": None, "tabard_mark": None}
JACKET = {**KLINGE, "bracer": "METAL", "loin_front": None, "loin_front_trim": None, "loin_back": None, "loin_back_trim": None, "rag_front": None, "rag_front_trim": None, "rag_back": None, "rag_back_trim": None,
          "upper_sleeve": "CLOTH", "tail": None, "tail_trim": None, "embroidery": None, "tail_studs": None}
ARMOUR = {**PLATE, "tabard": None, "tabard_trim": None, "tabard_mark": None}
NO_CAPE = {"cape": None, "cape_trim": None}
NO_CREST = {"crest": None, "crest_stone": None}

COATS = {
    "erzbischof": {
        "schuetze": (vesper_schuetze, {**FACED_COAT, "cape": "CLOTH", "coat": "LEATHER", "upper_sleeve": "CLOTH", "lapel": "CLOTH", "collar": "CLOTH", "apron": None, "sash": None, "sash_buckle": None, "bandolier": None, "bandolier_studs": None, "tail": "CLOTH"}),
        "bollwerk": (vesper_bollwerk, {**ARMOUR, **NO_CREST, "cape": "CLOTH2", "cape_trim": "TRIM"}),
        "feldscher": (vesper_feldscher, {**MEDIC_COAT, "coat": "LEATHER", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "lapel": "CLOTH", **NO_COLLAR}),
        "klinge": (vesper_klinge, {**JACKET, "scarf": "CLOTH2", "scarf_end": "CLOTH2", "coat": "LEATHER", "skirt": "LEATHER", "skirt_trim": "TRIM"}),
    },
    "schmiedefuerst": {
        "schuetze": (furnace_schuetze, {**DARK_COAT, "scarf_end": None, "scarf_front": None, "plastron": "LEATHER"}),
        "bollwerk": (furnace_bollwerk, {**ARMOUR, **NO_CAPE, **NO_CREST, **NO_COLLAR}),
        "feldscher": (furnace_feldscher, {**MEDIC_COAT, **NO_COLLAR, "coat": "LEATHER", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "lapel": "LEATHER"}),
        "klinge": (furnace_klinge, {**JACKET, "scarf_end": None, "scarf_front": None, "upper_sleeve": "LEATHER"}),
    },
    "admiral": {
        "schuetze": (tide_schuetze, {**FACED_COAT, "collar": "CLOTH", "sash": None, "sash_buckle": None, "bandolier": None, "bandolier_studs": None}),
        "bollwerk": (tide_bollwerk, {**ARMOUR, **NO_CREST, "cape": "CLOTH", "cape_trim": "TRIM", "shawl": "LEATHER"}),
        "feldscher": (tide_feldscher, {**MEDIC_COAT, "coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "tail": "CLOTH", "lapel": "CLOTH2", "collar": "CLOTH", "book": None, "book_cross": None, "book_strap": None}),
        "klinge": (tide_klinge, {**JACKET, "scarf": "CLOTH2", "scarf_end": None, "scarf_front": None, "coat": "CLOTH"}),
    },
    "schrottbaron": {
        "schuetze": (salvage_schuetze, {**DARK_COAT, "tail_trim": None, "tail_studs": None, "upper_sleeve": "CLOTH", "coat": "CLOTH", "sleeve": "CLOTH"}),
        "bollwerk": (salvage_bollwerk, {**ARMOUR, **NO_CAPE, **NO_CREST, "collar": "METAL"}),
        "feldscher": (salvage_feldscher, {**MEDIC_COAT, "coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "tail": "CLOTH", "tail_trim": None, "lapel": "LEATHER", "collar": "CLOTH"}),
        "klinge": (salvage_klinge, {**JACKET, "scarf": "CLOTH2", "scarf_end": "CLOTH2", "skirt": "LEATHER", "skirt_trim": None}),
    },
    "uhrwerkmonarch": {
        "schuetze": (hour_schuetze, {**FACED_COAT, "coat": "LEATHER", "upper_sleeve": "CLOTH2", "sleeve": "LEATHER", "lapel": "CLOTH", "plastron": "LEATHER", "collar": "CLOTH", "apron": None, "sash": None, "sash_buckle": None, "bandolier": None, "bandolier_studs": None}),
        "bollwerk": (hour_bollwerk, {**ARMOUR, **NO_CAPE, **NO_CREST}),
        "feldscher": (hour_feldscher, {**MEDIC_COAT, **NO_COLLAR, "coat": "CLOTH2", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "bracer": None, "bracer_rim": None, "lapel": "CLOTH"}),
        "klinge": (hour_klinge, {**JACKET, "scarf": "CLOTH", "scarf_end": None, "scarf_front": None, "upper_sleeve": "CLOTH2", "coat": "CLOTH2"}),
    },
    "hueter": {
        "schuetze": (verdant_schuetze, {**DARK_COAT, "scarf": "CLOTH", "scarf_front": None, "coat": "LEATHER", "sleeve": "CLOTH", "plastron": "LEATHER"}),
        "bollwerk": (verdant_bollwerk, {**ARMOUR, **NO_CAPE, **NO_CREST}),
        "feldscher": (verdant_feldscher, {**MEDIC_COAT, **NO_COLLAR, "scarf": "CLOTH", "scarf_end": None, "scarf_front": None, "coat": "LEATHER", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "lapel": "LEATHER", "plastron": "METAL"}),
        "klinge": (verdant_klinge, {**JACKET, "scarf": "CLOTH", "scarf_end": "CLOTH", "scarf_front": None, "coat": "LEATHER"}),
    },
    "reaktorkoloss": {
        "schuetze": (reactor_schuetze, {**DARK_COAT, "plastron": "METAL", "sash": None, "sash_buckle": None, "bandolier": None, "bandolier_studs": None}),
        "bollwerk": (reactor_bollwerk, {**ARMOUR, **NO_CAPE, **NO_CREST, **NO_COLLAR}),
        "feldscher": (reactor_feldscher, {**MEDIC_COAT, "coat": "LEATHER", "upper_sleeve": "LEATHER", "sleeve": "LEATHER", "collar": "CLOTH", "lapel": "CLOTH"}),
        "klinge": (reactor_klinge, {**JACKET, "scarf": None, "scarf_end": None, "scarf_front": None, "upper_sleeve": "LEATHER"}),
    },
}
GILDED = {"lames": "METAL", "inlay": "CLOTH"}
IRON = {"lames": "METAL", "inlay": "METAL"}
SHOULDERS = {
    "erzbischof": (vesper_shoulders, {"lames": "TRIM", "inlay": "CLOTH"}), "schmiedefuerst": (furnace_shoulders, {**themes.COPPER_SHOULDERS, "lames": "METAL"}), "admiral": (tide_shoulders, GILDED),
    "schrottbaron": (salvage_shoulders, {"lames": "LEATHER", "rims": None, "inlay": None, "inlay_rim": None, "crest": None}), "uhrwerkmonarch": (hour_shoulders, IRON),
    "hueter": (verdant_shoulders, IRON), "reaktorkoloss": (reactor_shoulders, IRON)}
SHOULDER_SIZE = {"schuetze": 0.92, "bollwerk": 1.24, "feldscher": 0.82, "klinge": 0.86}
PLATED = {**NO_BUCKLES, "toe_cap": "METAL"}
CLASSES = ("schuetze", "bollwerk", "feldscher", "klinge")
PIECES = ("coat", "trousers", "boots", "pauldrons")


def piece_of(theme, cls, piece, fit):
    heavy = cls == "bollwerk"
    if piece == "coat":
        return (*COATS[theme][cls], fit)
    if piece == "pauldrons":
        make, look = SHOULDERS[theme]
        return make, look, varied(fit, pauldron=fit.pauldron * SHOULDER_SIZE[cls])
    if piece == "boots":
        return boots_for(theme, heavy), {**PLATED, "foot": "METAL" if heavy else "LEATHER", "toe_cap": "TRIM" if theme in ("erzbischof", "uhrwerkmonarch") else "METAL"}, fit
    look = {**LEGS, "knee": "METAL", "knee_wing": "METAL"}
    if theme in ("schmiedefuerst", "reaktorkoloss", "schrottbaron", "hueter"):
        look.update(knee=None, knee_wing=None)
    if heavy or theme in ("uhrwerkmonarch", "erzbischof"):
        look.update(thigh_strap=None, thigh_buckle=None)
    return legs_for(theme, heavy), look, fit


def main():
    entries = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{t}.{c}.{p}" for t in COATS for c in CLASSES for p in PIECES]
    first, step = (int(x) for x in os.environ.get("MM_SHARE", "0/1").split("/"))
    for entry in entries[first::step]:
        theme, cls, piece = entry.split(".")
        for gender, fit in pattern.FITS.items():
            make, look, sized = piece_of(theme, cls, piece, fit)
            g = SetGarment(f"{theme}_{cls}_{piece}_{gender}", gender, look)
            make(g, sized)
            g.export(blend=os.environ.get("MM_BLEND") == "1")


if __name__ == "__main__":
    main()

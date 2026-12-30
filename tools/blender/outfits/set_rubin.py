"""The Rubinglut set of all five classes: engraved black lacquer, crimson cloth, rose gold edges and glowing ruby seams.
schuetze  - flared collar and a long split coat
bollwerk  - heavy breastplate, hip plates, tabard and cape under the largest crescents
feldscher - pearl plates over an ivory coat, tabard and vials
klinge    - violet coat, crescents on the left shoulder only
ronin     - lamellar with an engraved crest, sash, crescents on the left shoulder only

Writes rubin_<class>_{coat,pauldrons}_{m,f} and rubin_{trousers,boots}_{m,f}, which all classes share. Run: python -I set_rubin.py [out_dir]
MM_PIECES=klinge.coat,trousers,... limits it."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import set_classes as classes
import set_heroine as heroine
import set_ronin as ronin
import set_schuetze as pattern
from mm_garment import across, fitted, keep_above, panel
from set_classes import SKIRT, TORSO, cloth_strip, hexagon, varied
from set_kit import chevrons, fields, lamed_gauntlet, DENSITY, FRONT, UP, Limb, SetGarment, Trunk, border, both, buckle, embroidery, merge, reduced, refined, rim
from set_themes import torn_strips

LODS = pattern.LODS
SHOULDER = ("shoulder", "upperarm")
ARM_OPENING = 0.10
PLATE_THICK = 0.009
ART_LIFT = 0.0095


def mirrored_strokes(strokes):
    return strokes + [[(1.0 - u, v) for u, v in line] for line in strokes]


FILIGREE = mirrored_strokes([
    [(0.50, 0.90), (0.42, 0.72), (0.30, 0.62), (0.20, 0.44), (0.24, 0.28), (0.33, 0.30), (0.33, 0.42), (0.27, 0.43)],
    [(0.42, 0.72), (0.40, 0.52), (0.44, 0.36), (0.40, 0.24)], [(0.30, 0.62), (0.18, 0.66), (0.12, 0.54)], [(0.20, 0.44), (0.12, 0.34), (0.14, 0.20)]])
GREAVE_ART = mirrored_strokes([[(0.50, 0.86), (0.36, 0.66), (0.26, 0.46), (0.34, 0.32), (0.41, 0.42)], [(0.36, 0.66), (0.22, 0.72), (0.18, 0.60)]])
COAT_ART = [[(0.20, 0.95), (0.22, 0.78), (0.36, 0.66), (0.50, 0.72), (0.47, 0.83), (0.36, 0.82)], [(0.22, 0.78), (0.17, 0.60), (0.28, 0.48), (0.36, 0.54)],
            [(0.36, 0.66), (0.54, 0.58), (0.64, 0.66)]]
SEAM_PAIR = mirrored_strokes([[(0.08, 0.5), (0.25, 0.5), (0.42, 0.5)]])
SEAM_CHEVRON = mirrored_strokes([[(0.10, 0.30), (0.35, 0.55), (0.50, 0.85)]])


def trunks(g):
    return Trunk(g.ref, 1.0), heroine.chest_trunk(g)


def plate(g, lod, name, chest, stops, dip=0.0, point=0.0, middle=0.0, keel=0.010, art=None):
    """A lacquered plate with a gold edge; `dip` lowers the middle of its upper edge, `point` pulls the middle of its lower edge down."""
    shares = np.linspace(-1.0, 1.0, 29)
    central = np.maximum(1.0 - np.abs(shares) / 0.6, 0.0)
    rows = refined(stops, 5)
    grid = []
    for k, (y, half, ease) in enumerate(rows):
        t = k / (len(rows) - 1)
        grid.append([chest.point(y - (dip * (1.0 - t) ** 2 + point * t ** 2) * c, middle + s * half, ease + keel * (1.0 - abs(s)) ** 1.6) for s, c in zip(shares, central)])
    g.soft(lod, name, "METAL", panel(grid, PLATE_THICK, chest.outward), TORSO)
    if lod < 2:
        g.soft(lod, name + "_rim", "TRIM", rim(grid, 0.011, chest.outward, lift=0.004, thick=0.007), TORSO)
    if not art and lod < 2:
        g.soft(lod, name + "_fields", "METAL", fields(grid, chevrons(2, 0.14, 0.84, 0.10), chest.outward, 0.007), TORSO)
    if art and lod < 2:
        g.soft(lod, name + "_art", "TRIM", embroidery(grid, art, 0.0075, chest.outward, ART_LIFT), TORSO)
    return grid


def seam(g, lod, name, grid, strokes, chest, width=0.008):
    if lod < 2:
        g.soft(lod, name, "GLOW", embroidery(grid, strokes, width, chest.outward, ART_LIFT), TORSO)


def ruby(g, lod, chest, y, ease):
    if lod == 2:
        return
    g.rigid(lod, "ruby_setting", "TRIM", hexagon(chest.frame(y, 0.0, ease), 0.026, 0.038, 0.010), "chest", TORSO, mirrored=False)
    g.rigid(lod, "ruby", "GLOW", hexagon(chest.frame(y, 0.0, ease + 0.010), 0.014, 0.024, 0.008), "chest", TORSO, mirrored=False)


def harness(g, lod, fit, chest, dip=0.03, point=0.05, half=1.10):
    """Engraved chest plate, two overlapping waist plates with glowing seams and a plate over the back."""
    waist = fit.waist
    open_cut = heroine.wears_open_cut(g)
    back_low = heroine.TOP_HEM if open_cut else waist + 0.05
    ribs = 1.32 if open_cut else 1.30
    plate(g, lod, "spineplate", chest, [(1.420, 0.62, 0.032), (ribs, 0.95, 0.036), (back_low, 0.85, 0.030)], 0.02, middle=math.pi, keel=0.004)
    if open_cut:
        plate(g, lod, "chestplate", chest, [(1.410, 0.70, 0.032), (1.355, half * 0.95, 0.036), (1.300, half, 0.036), (heroine.TOP_HEM, half * 0.88, 0.030)], min(dip, 0.030), min(point, 0.040), art=FILIGREE)
        ruby(g, lod, chest, 1.300, 0.052)
        return
    for k, (high, low) in enumerate(((waist + 0.150, waist + 0.092), (waist + 0.100, waist + 0.030))):
        ease = 0.034 - 0.004 * k
        grid = plate(g, lod, f"waistplate{k}", chest, [(high, 1.30, ease), ((high + low) / 2, 1.34, ease + 0.002), (low, 1.36, ease + 0.004)], 0.022, 0.022, keel=0.006)
        seam(g, lod, f"waistseam{k}", grid, SEAM_PAIR, chest)
    plate(g, lod, "chestplate", chest, [(1.420, 0.62, 0.036), (1.350, half * 0.92, 0.042), (1.260, half, 0.045), (1.180, half * 0.86, 0.042)], dip, point, art=FILIGREE)
    ruby(g, lod, chest, 1.262, 0.060)


def vest(g, fit, armoured=False):
    """The sleeveless leather under the plates, long gloves with bracers, belts, a standing collar and rings on the bare arms."""
    ref = g.ref
    open_cut = heroine.wears_open_cut(g)
    if open_cut:
        heroine.armoured_top(g, fit)
        heroine.long_gloves(g)
    under = None if open_cut else fitted(ref, {"pelvis": [keep_above(0.93)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck],
                         "upperarm": [across(ref, "upperarm_l", "forearm_l", ARM_OPENING)]}, lambda p, base: 0.014, snap=0.035)
    glove = fitted(ref, {"forearm": [across(ref, "forearm_l", "hand_l", 0.88, False)], "hand": []}, lambda p, base: 0.006, smooth=6)
    hips, _ = trunks(g)
    fore = Limb(ref, "forearm_l", "hand_l")
    for lod in LODS:
        if not open_cut:
            g.soft(lod, "vest", "LEATHER", reduced(under, DENSITY * fit.coat), TORSO + ("neck", "shoulder", "upperarm"))
            g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 760), ("forearm", "hand"))
        g.soft(lod, "belt", "LEATHER", hips.band(lambda a: fit.waist, 0.060, 0.028), ("pelvis", "spine"))
        if armoured:
            g.rigid(lod, "gauntlet_plate", "METAL", lamed_gauntlet(fore, lod), "forearm")
        else:
            g.soft(lod, "gauntlet", "LEATHER", both(fore.tube([(0.30, 0.016), (0.34, 0.026), (0.84, 0.020), (0.87, 0.012)])), ("forearm",))
        if lod == 2:
            continue
        heroine.arm_rings(g, lod)
        g.soft(lod, "cuff", "TRIM", both(fore.band(0.90, 0.030, 0.019)), ("forearm",))
        if armoured:
            g.rigid(lod, "gauntlet_edge", "TRIM", fore.band(0.22, 0.026, 0.040), "forearm")
        bracer = fore.plate_grid([(0.26, 0.046, 0.8, 2.4), (0.50, 0.040, 0.8, 2.4), (0.82, 0.032, 1.1, 2.1)], 0.012)
        g.rigid(lod, "bracer", "METAL", panel(bracer, 0.008, fore.outward), "forearm")
        g.rigid(lod, "bracer_rim", "TRIM", rim(bracer, 0.009, fore.outward), "forearm")
        g.rigid(lod, "bracer_seam", "GLOW", embroidery(bracer, [[(0.5, 0.18), (0.5, 0.5), (0.5, 0.84)]], 0.008, fore.outward, ART_LIFT), "forearm")
        pattern.collar(g, lod, fit)


def slung_belt(g, lod, fit, hips):
    if lod == 2:
        return
    drop = lambda a: fit.waist - 0.072 - fit.belt_drop * math.sin(a)
    g.soft(lod, "low_belt", "LEATHER", hips.band(drop, 0.044, 0.040), SKIRT, region_y=(0.86, 1.1), anchor="pelvis", anchor_curve=[(0.0, 0.8), (2.0, 0.8)])
    g.soft(lod, "belt_buckle", "TRIM", buckle(hips.frame(fit.waist, 0.0, 0.042), 0.044, 0.036), ("pelvis", "spine"))
    g.soft(lod, "low_buckle", "TRIM", buckle(hips.frame(drop(-0.42), -0.42, 0.054), 0.034, 0.030), ("pelvis",))


def flowing(hips, rows, columns=36, folds=3.5):
    """A coat tail with a few broad, evenly rounded folds that deepen towards the hem."""
    shares = np.linspace(0.0, 1.0, columns + 1)
    widest = np.zeros(columns + 1)
    grid = []
    for first, last, a0, a1, ease in refined(rows, 6):
        angles = a0 + (a1 - a0) * shares
        heights = first + (last - first) * shares ** 1.4
        widest = np.maximum(widest, [float(hips.radius(y, [a])[0]) for y, a in zip(heights, angles)])
        r = widest + ease + 0.16 * max(ease - 0.03, 0.0) * np.cos(2.0 * math.pi * folds * shares)
        grid.append(np.stack([r * np.sin(angles), heights, hips.centre[1] + r * np.cos(angles)], axis=1))
    return np.array(grid)


def split_coat(g, lod, fit, hips, slot, opening=0.64, hem=0.20, rise=0.26):
    """Long tails that open wide in front; their hem falls from the front edge to the back."""
    top = fit.waist - 0.012
    grid = flowing(hips, [(top, top, opening, 3.08, 0.026), (0.86, 0.86, opening + 0.11, 3.06, 0.046), (0.62, 0.58, opening + 0.26, 3.04, 0.080), (hem + rise, hem, opening + 0.44, 3.02, 0.130)])
    binding = dict(region=SKIRT, region_y=(0.62, 1.2), anchor="pelvis", anchor_curve=[(top, 0.0), (0.8, 0.35), (hem, 0.6)])
    g.soft(lod, "coat_tail", slot, both(panel(grid, 0.007, hips.outward)), **binding)
    if lod == 2:
        return
    g.soft(lod, "coat_trim", "TRIM", both(merge(*[border(grid, edge, 0.020, hips.outward) for edge in ("first", "last", "bottom")])), **binding)
    g.soft(lod, "coat_seam", "GLOW", both(embroidery(grid, [[(0.09, v) for v in (0.12, 0.35, 0.60, 0.90)]], 0.009, hips.outward, 0.007)), **binding)
    if lod == 0:
        g.soft(lod, "coat_art", "TRIM", both(embroidery(grid, COAT_ART, 0.013, hips.outward, 0.010)), **binding)


def schuetze_coat(g, fit):
    fit = varied(fit, collar_top=fit.collar_top * 1.35)
    vest(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        harness(g, lod, fit, chest)
        split_coat(g, lod, fit, hips, "CLOTH")
        slung_belt(g, lod, fit, hips)
        if lod < 2:
            pattern.pouches(g, lod, fit, hips)


def bollwerk_coat(g, fit):
    vest(g, fit, armoured=True)
    hips, chest = trunks(g)
    waist = fit.waist
    open_cut = heroine.wears_open_cut(g)
    back_low = heroine.TOP_HEM if open_cut else waist + 0.035
    ribs = 1.32 if open_cut else 1.30
    for lod in LODS:
        plate(g, lod, "spineplate", chest, [(1.430, 0.62, 0.034), (ribs, 0.98, 0.040), (back_low, 0.90, 0.034)], 0.02, middle=math.pi, keel=0.006)
        if open_cut:
            plate(g, lod, "warplate", chest, [(1.415, 0.70, 0.036), (1.355, 1.06, 0.042), (1.300, 1.14, 0.042), (heroine.TOP_HEM, 1.00, 0.034)], 0.03, 0.045, keel=0.014, art=FILIGREE)
            ruby(g, lod, chest, 1.300, 0.062)
        else:
            belly = plate(g, lod, "bellyplate", chest, [(1.150, 1.10, 0.044), (1.100, 1.08, 0.044), (waist + 0.035, 1.05, 0.040)], 0.0, 0.012)
            seam(g, lod, "bellyseam", belly, SEAM_CHEVRON, chest, 0.010)
            plate(g, lod, "warplate", chest, [(1.430, 0.62, 0.046), (1.350, 1.02, 0.056), (1.250, 1.16, 0.060), (1.150, 1.00, 0.052)], 0.02, 0.06, keel=0.020, art=FILIGREE)
            ruby(g, lod, chest, 1.262, 0.084)
        classes.hip_plates(g, lod, fit, hips)
        classes.cape(g, lod, chest)
        torn_strips(g, lod, "long_cloth", "CLOTH", hips, waist - 0.02, [(0.30, 0.95, 0.52, 0.36, -0.022), (-0.95, -0.30, 0.36, 0.52, -0.022)], "TRIM")
        if lod == 2:
            continue
        g.rigid(lod, "belt_plate", "TRIM", hexagon(hips.frame(waist, 0.0, 0.044), 0.052, 0.050, 0.014), "pelvis", ("pelvis", "spine"), mirrored=False)
        cloth_strip(g, lod, "tabard", "CLOTH", "TRIM", hips, [(waist - 0.02, waist - 0.02, -0.34, 0.34, 0.030), (0.80, 0.80, -0.36, 0.36, 0.050), (0.62, 0.62, -0.34, 0.34, 0.070)], 0.10)
        g.rigid(lod, "tabard_stone", "GLOW", hexagon(hips.frame(0.70, 0.0, 0.074), 0.016, 0.034, 0.007), "pelvis", SKIRT, mirrored=False)


def feldscher_coat(g, fit):
    fit = varied(fit, collar_top=fit.collar_top * 1.2)
    vest(g, fit)
    hips, chest = trunks(g)
    waist = fit.waist
    for lod in LODS:
        harness(g, lod, fit, chest, dip=0.055, point=0.03, half=1.0)
        split_coat(g, lod, fit, hips, "CLOTH", opening=0.46, hem=0.16)
        slung_belt(g, lod, fit, hips)
        if lod == 2:
            continue
        cloth_strip(g, lod, "tabard", "CLOTH2", "TRIM", hips, [(waist - 0.03, waist - 0.03, -0.32, 0.32, 0.034), (0.80, 0.80, -0.36, 0.36, 0.052), (0.56, 0.56, -0.34, 0.34, 0.072)], 0.09)
        classes.medic_marks(g, lod, fit, hips)
        classes.vials(g, lod, fit, hips)


def klinge_coat(g, fit):
    vest(g, fit)
    hips, chest = trunks(g)
    top = fit.waist - 0.03
    for lod in LODS:
        harness(g, lod, fit, chest, point=0.075, half=0.92, dip=0.0)
        split_coat(g, lod, fit, hips, "CLOTH2", opening=0.86, hem=0.30, rise=0.14)
        slung_belt(g, lod, fit, hips)
        cloth_strip(g, lod, "loin_front", "CLOTH2", "TRIM", hips, [(top, top, -0.26, 0.26, 0.032), (0.86, 0.86, -0.26, 0.26, 0.044), (0.74, 0.74, -0.20, 0.20, 0.052)], 0.08)


def ronin_coat(g, fit):
    vest(g, varied(fit, collar_top=0.070))
    hips, chest = trunks(g)
    for lod in LODS:
        ronin.robe_skirt(g, lod, fit, hips)
        ronin.cuirass(g, lod, fit, chest)
        ronin.tassets(g, lod, fit, hips)
        ronin.sash(g, lod, fit, hips)
        crest = plate(g, lod, "crestplate", chest, [(1.440, 0.70, 0.040), (1.390, 0.86, 0.046), (1.335, 0.80, 0.050)], 0.012, 0.045, keel=0.012, art=FILIGREE)
        seam(g, lod, "crestseam", crest, [[(0.5, 0.35), (0.5, 0.6), (0.5, 0.85)]], chest, 0.012)


def crescent(root, size, leans, length, width, inset=0.0, steps=14):
    """Rows of a blade that leaves the shoulder at the first lean and curves up to the second, running out into a point."""
    at, rows = np.array(root, float), []
    for k in range(steps + 1):
        t = k / steps
        lean = leans[0] + (leans[1] - leans[0]) * t ** 1.3
        ahead, up = np.array([math.cos(lean), math.sin(lean), 0.0]), np.array([-math.sin(lean), math.cos(lean), 0.0])
        half = width * size * (0.75 + 0.9 * t) * (1.0 - t) ** 0.75 * (1.0 - inset) + 0.0015
        rows.append([at + FRONT * s * half - up * abs(s) ** 1.5 * half * 0.55 for s in (-1.0, -0.6, -0.25, 0.0, 0.25, 0.6, 1.0)])
        at = at + ahead * length * size / steps
    return rows


CRESCENTS = (((0.50, 1.35), 0.30, 0.088, 0.112), ((0.10, 0.95), 0.25, 0.082, 0.086), ((-0.35, 0.50), 0.20, 0.074, 0.048))


def crescents(g, fit, count, one_sided):
    """Lacquered blades with gold edges and a glowing spine, on the collarbone so that a raised arm keeps them off the head."""
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    for lod in LODS:
        edges, blades, spines = [], [], []
        for leans, length, width, lift in CRESCENTS[:count]:
            root = ball + np.array([-0.030 + 0.23 * (0.112 - lift), lift, 0.0]) * size
            up = np.array([-math.sin(leans[0]), math.cos(leans[0]), 0.0])
            away = lambda p, below=root - UP * 0.2: p - below
            edges.append(panel(crescent(root, size, leans, length, width), 0.007, away))
            rows = crescent(root + up * 0.008, size, leans, length * 0.94, width, 0.20)
            blades.append(panel(rows, 0.007, away))
            ridge = [[row[3] + up * 0.010 + FRONT * s * 0.0045 * (1.0 - k / 12.0) for s in (-1, 1)] for k, row in enumerate(rows[2:-2])]
            spines.append(panel(ridge, 0.002, away))
        g.rigid(lod, "crescent_edges", "TRIM", merge(*edges), "shoulder", SHOULDER, mirrored=not one_sided)
        g.rigid(lod, "crescents", "METAL", merge(*blades), "shoulder", SHOULDER, mirrored=not one_sided)
        if lod < 2:
            g.rigid(lod, "crescent_spines", "GLOW", merge(*spines), "shoulder", SHOULDER, mirrored=not one_sided)


SHOULDERS = {"schuetze": (0.92, 3, False), "bollwerk": (1.22, 3, False), "feldscher": (0.84, 2, False), "klinge": (0.94, 3, True), "ronin": (0.98, 3, True)}


def pauldrons_of(cls):
    scale, count, one_sided = SHOULDERS[cls]

    def pauldrons(g, fit):
        sized = varied(fit, pauldron=fit.pauldron * scale)
        pattern.pauldrons(g, sized)
        crescents(g, sized, count, one_sided)

    return pauldrons


def greaves(g, fit):
    """Trousers under engraved thigh plates."""
    classes.bollwerk_greaves(g, fit)
    thigh = Limb(g.ref, "thigh_l", "shin_l")
    cuisse = thigh.plate_grid(classes.cuisse_stations(g, 0.034), 0.012)
    for lod in (0, 1):
        g.rigid(lod, "cuisse_rim", "TRIM", rim(cuisse, 0.010, thigh.outward), "thigh")
        g.rigid(lod, "cuisse_seam", "GLOW", embroidery(cuisse, [[(0.5, 0.20), (0.5, 0.50), (0.5, 0.82)]], 0.008, thigh.outward, 0.004), "thigh")


def boots(g, fit):
    """Tall boots whose engraved shin plate rises to a point over the knee."""
    pattern.boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    grid = np.array(shin.plate_grid([(0.02, 0.040, -1.15, 1.15), (0.18, 0.042, -1.35, 1.35), (0.40, 0.040, -1.45, 1.45), (0.66, 0.032, -1.3, 1.3), (0.88, 0.028, -1.15, 1.15)], 0.016))
    share = 1.0 - np.abs(np.linspace(-1.0, 1.0, grid.shape[1]))
    rise = np.clip(1.0 - np.linspace(0.0, 1.0, len(grid)) / 0.30, 0.0, 1.0)
    grid[:, :, 1] += rise[:, None] * (share[None, :] * 0.085 - 0.015)
    for lod in LODS:
        g.rigid(lod, "greave", "METAL", panel(grid, 0.010, shin.outward), "shin", ("shin", "thigh"))
        if lod == 2:
            continue
        g.rigid(lod, "greave_rim", "TRIM", rim(grid, 0.012, shin.outward, lift=0.003, thick=0.008), "shin", ("shin", "thigh"))
        g.rigid(lod, "greave_gem", "GLOW", hexagon(shin.frame(0.20, 0.0, 0.066), 0.012, 0.030, 0.007), "shin", ("shin",))
        if lod == 0:
            g.rigid(lod, "greave_art", "TRIM", embroidery(grid, GREAVE_ART, 0.0075, shin.outward, 0.0105), "shin", ("shin",))


COAT_LOOK = {"collar": "CLOTH", "pouch": "LEATHER", "pouch_flap": "LEATHER", "small_pouch": None, "small_pouch_trim": None, "low_buckle": "TRIM"}
RONIN_LOOK = {**COAT_LOOK, "breast_frame": None, "shoulder_straps": None, "strap_knots": None, "belt": None, "collar": "CLOTH2"}
COATS = {
    "schuetze": (schuetze_coat, COAT_LOOK),
    "bollwerk": (bollwerk_coat, {**COAT_LOOK, "collar": "METAL"}),
    "feldscher": (feldscher_coat, {**COAT_LOOK, "collar": "CLOTH2"}),
    "klinge": (klinge_coat, {**COAT_LOOK, "collar": "CLOTH2"}),
    "ronin": (ronin_coat, RONIN_LOOK),
}
TROUSERS_LOOK = {"thigh_strap": None, "thigh_buckle": None, "knee_strap": "LEATHER", "knee": "METAL", "cuisse_trim": None}
BOOTS_LOOK = {"turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None, "toe_cap": "TRIM", "foot": "LEATHER", "shaft": "LEATHER"}
SHARED = {"trousers": (greaves, TROUSERS_LOOK), "boots": (boots, BOOTS_LOOK)}


def piece_of(entry):
    if entry in SHARED:
        return SHARED[entry]
    cls, piece = entry.split(".")
    if piece == "coat":
        return COATS[cls]
    return pauldrons_of(cls), {"lames": "METAL", "inlay": "CLOTH2" if cls in ("feldscher", "klinge") else "CLOTH", "crest": "GLOW"}


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{c}.{p}" for c in COATS for p in ("coat", "pauldrons")] + list(SHARED)
    for gender, fit in pattern.FITS.items():
        for entry in wanted:
            make, look = piece_of(entry)
            g = SetGarment(f"rubin_{entry.replace('.', '_')}_{gender}", gender, look)
            make(g, fit)
            g.export()


if __name__ == "__main__":
    main()

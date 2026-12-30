"""Sets of all four classes in the manner of set_schuetze.py, colours and motifs after
docs/concept/rassen_klassen_uebersicht.png:
schuetze  - burgundy long coat with brown leather, see set_schuetze.py
bollwerk  - dark steel plate with brass edges, tabard, hip plates and a cape
feldscher - white long coat with red lapels, belts with glowing vials, light brass plates
klinge    - short dark leather jacket under a heavy red scarf, crossed belts, narrow red cloths, bladed shoulders

Writes set_<class>_{coat,trousers,boots,pauldrons}_{m,f}. Run: python -I set_classes.py [out_dir]"""
import math
import os
import sys
from types import SimpleNamespace

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import cast_badges as cast
import set_heroine as heroine
import set_schuetze as pattern
from set_kit import chevrons, fields, lamed_gauntlet, lamed_tube, mirrored_cells, DENSITY, OUT, UP, FRONT, Limb, SetGarment, Trunk, border, both, box, buckle, cog, crystal, pointed, studs, torn, unit, reduced, gem_plate, loft, merge, refined, rim
from mm_garment import Hole, across, fitted, keep_above, panel

LODS = pattern.LODS
TORSO = ("pelvis", "spine", "chest")
SKIRT = ("pelvis", "spine", "thigh")


def varied(fit, **changes):
    return SimpleNamespace(**{**vars(fit), **changes})


def skirt_binding(top, hem):
    return dict(region=SKIRT, region_y=(0.55, 1.2), anchor="pelvis", anchor_curve=[(top, 0.0), (0.8, 0.35), (hem, 0.6)])


def hexagon(place, half_w, half_h, height, inset=0.5):
    point, (side, up, normal) = place
    outline = [point + side * x * half_w + up * y * half_h for x, y in ((0, 1), (1, 0.45), (1, -0.45), (0, -1), (-1, -0.45), (-1, 0.45))]
    return gem_plate(outline, normal, height, inset)


def cloth_strip(g, lod, name, slot, trim, hips, rows, point=0.06, ragged=False):
    """A narrow hanging cloth in front or at the back, with a trim round its free edges."""
    grid, _ = hips.tail(rows, 2)
    grid = torn(grid, 0.16) if ragged else pointed(grid, point)
    binding = skirt_binding(rows[0][0], rows[-1][0])
    g.soft(lod, name, slot, panel(grid, 0.007, hips.outward), **binding)
    if lod < 2 and not ragged:
        g.soft(lod, name + "_trim", trim, merge(*[border(grid, edge, 0.014, hips.outward) for edge in ("first", "last", "bottom")]), **binding)


BREAST_FIELDS = mirrored_cells([[(0.11, 0.12), (0.47, 0.08), (0.47, 0.37), (0.09, 0.45)], [(0.09, 0.50), (0.47, 0.42), (0.47, 0.57), (0.11, 0.65)], [(0.11, 0.69), (0.47, 0.61), (0.47, 0.74), (0.14, 0.81)],
                                [(0.14, 0.85), (0.47, 0.78), (0.47, 0.92), (0.17, 0.93)]])
TOP_FIELDS = mirrored_cells([[(0.09, 0.16), (0.27, 0.15), (0.33, 0.84), (0.13, 0.84)], [(0.30, 0.15), (0.47, 0.18), (0.47, 0.84), (0.36, 0.84)]])
BACK_FIELDS = mirrored_cells([[(0.10, 0.12), (0.46, 0.10), (0.46, 0.44), (0.12, 0.50)], [(0.12, 0.55), (0.46, 0.49), (0.46, 0.68), (0.13, 0.72)], [(0.13, 0.76), (0.46, 0.73), (0.46, 0.90), (0.15, 0.90)]])


def breastplate(g, lod, fit, chest):
    """A keeled plate in front and a flat one behind, both with a brass edge."""
    open_cut = heroine.wears_open_cut(g)
    front = [(1.470, 0.60, 0.030), (1.40, 0.96, 0.036), (1.31, 1.22, 0.040), (1.22, 1.46, 0.036), (1.13, 1.48, 0.030), (fit.waist + 0.035, 1.46, 0.026)]
    back = [(1.475, 0.66, 0.026), (1.40, 1.02, 0.030), (1.30, 1.36, 0.030), (1.20, 1.76, 0.026), (1.12, 1.78, 0.022), (fit.waist + 0.035, 1.76, 0.018)]
    if open_cut:
        front = [(1.405, 0.80, 0.030), (1.350, 1.04, 0.034), (1.290, 1.10, 0.034), (heroine.TOP_HEM - 0.004, 0.96, 0.026)]
        back = [(1.44, 0.62, 0.028), (1.34, 0.96, 0.030), (heroine.TOP_HEM - 0.004, 0.94, 0.026)]
    for name, rows, middle, keel in (("breast", front, 0.0, 0.020), ("backplate", back, math.pi, 0.006)):
        shares = np.linspace(-1.0, 1.0, 21)
        grid = [[chest.point(y, middle + s * half, ease + keel * (1.0 - abs(s)) ** 1.6) for s in shares] for y, half, ease in refined(rows, 4)]
        g.soft(lod, name, "METAL", panel(grid, 0.010, chest.outward), TORSO)
        if lod < 2:
            cells = (TOP_FIELDS if open_cut else BREAST_FIELDS) if name == "breast" else BACK_FIELDS
            g.soft(lod, name + "_fields", "METAL", fields(grid, cells, chest.outward), TORSO)
        if lod < 2:
            g.soft(lod, name + "_trim", "TRIM", merge(*[border(grid, edge, 0.016, chest.outward) for edge in ("first", "last", "top", "bottom")]), TORSO)
    if lod < 2 and not open_cut:
        strap = crossing(chest, 1.0)
        both_ways = [strap, [[p * np.array([-1.0, 1.0, 1.0]) for p in row][::-1] for row in strap]]
        g.soft(lod, "cross_strap", "LEATHER", merge(*[panel(s, 0.008, chest.outward) for s in both_ways]), TORSO)
        g.soft(lod, "cross_strap_trim", "TRIM", merge(*[border(s, edge, 0.007, chest.outward) for s in both_ways for edge in ("first", "last")]), TORSO)
    if lod == 0:
        crest_y, crest_ease = (1.31, 0.054) if open_cut else (1.27, 0.078)
        g.rigid(lod, "crest", "TRIM", hexagon(chest.frame(crest_y, 0.0, crest_ease), 0.034, 0.048, 0.010), "chest", TORSO, mirrored=False)
        g.rigid(lod, "crest_stone", "GLOW", hexagon(chest.frame(crest_y, 0.0, crest_ease + 0.012), 0.012, 0.020, 0.006), "chest", TORSO, mirrored=False)


def crossing(chest, side):
    """A strap from the left collarbone to the right waist, over the keeled breastplate."""
    rows = []
    stops = refined([(1.440, 0.50), (1.36, 0.30), (1.27, 0.0), (1.18, -0.36), (1.09, -0.78)], 4)
    for y, a in stops:
        lift = 0.052 + 0.020 * max(0.0, 1.0 - abs(a) / 1.0)
        rows.append([chest.point(y + s * 0.012, side * (a + s * 0.105), lift) for s in (-1, 0, 1)])
    return rows


ARM_PLATE = [(0.36, 0.030, -0.5, 3.5), (0.62, 0.032, -0.6, 3.6), (0.90, 0.026, -0.3, 3.3)]


def mail_shirt(g, fit):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", 0.95)
    mail = fitted(ref, {"pelvis": [keep_above(0.90)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck],
                        "upperarm": [], "forearm": [wrist], "hand": [wrist]}, lambda p, base: 0.014)
    glove = fitted(ref, {"forearm": [across(ref, "forearm_l", "hand_l", 0.88, False)], "hand": []}, lambda p, base: 0.006, smooth=6)
    for lod in LODS:
        g.soft(lod, "mail", "LEATHER", reduced(mail, DENSITY * 760), TORSO + ("neck", "shoulder", "upperarm", "forearm"))
        g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 760), ("forearm", "hand"))


def yoke_shell(ref, fit):
    """Steel laid over the shoulder line from chest to back; it ends at the base of the neck and leaves the skin above it free."""
    neckline = Hole((0.0, 0.062), (0.100, 0.096), 1.500, 0.34)
    armhole = across(ref, "upperarm_l", "forearm_l", 0.22)
    return fitted(ref, {"chest": [keep_above(1.36), neckline], "neck": [neckline], "shoulder": [neckline], "upperarm": [armhole]}, lambda p, base: 0.024, smooth=60)


def shoulder_yoke(g, lod, shell):
    g.soft(lod, "yoke", "METAL", reduced(shell, DENSITY * 420), TORSO + ("neck", "shoulder", "upperarm"))


def upper_arm_plates(g, lod, upper, fore):
    g.rigid(lod, "arm_lames", "METAL", lamed_tube(upper, 0.30, 0.90, 1 if lod == 2 else 4, (0.016, 0.014)), "upperarm")
    if lod == 2:
        return
    g.rigid(lod, "elbow_band", "METAL", fore.tube([(-0.02, 0.006), (0.00, 0.020), (0.10, 0.022), (0.13, 0.008)]), "forearm", ("forearm", "upperarm"))
    g.rigid(lod, "arm_plate", "METAL", upper.plate(ARM_PLATE, 0.009, 0.010), "upperarm")
    g.rigid(lod, "arm_plate_rim", "TRIM", rim(upper.plate_grid(ARM_PLATE, 0.010), 0.011, upper.outward), "upperarm")
    g.rigid(lod, "arm_fields", "METAL", fields(upper.plate_grid(ARM_PLATE, 0.010), chevrons(3, 0.10, 0.86, 0.10), upper.outward), "upperarm")
    g.rigid(lod, "elbow", "TRIM", hexagon(fore.frame(0.02, 1.75, 0.022), 0.034, 0.048, 0.022), "forearm", ("forearm", "upperarm"))


BRACER = [(0.24, 0.047, 0.55, 2.55), (0.52, 0.039, 0.70, 2.40), (0.84, 0.030, 1.10, 2.00)]


def bollwerk_plate(g, fit):
    ref = g.ref
    open_cut = heroine.wears_open_cut(g)
    if open_cut:
        heroine.armoured_top(g, fit)
        heroine.long_gloves(g)
    else:
        mail_shirt(g, fit)
    yoke = None if open_cut else yoke_shell(ref, fit)
    hips, chest = Trunk(ref, 1.0), heroine.chest_trunk(g)
    upper, fore = Limb(ref, "upperarm_l", "forearm_l"), Limb(ref, "forearm_l", "hand_l")
    for lod in LODS:
        breastplate(g, lod, fit, chest)
        g.soft(lod, "belt", "LEATHER", hips.band(lambda a: fit.waist, 0.070, 0.030), ("pelvis", "spine"))
        g.rigid(lod, "gauntlet", "METAL", lamed_gauntlet(fore, lod), "forearm")
        hip_plates(g, lod, fit, hips)
        cape(g, lod, chest)
        if not open_cut:
            shoulder_yoke(g, lod, yoke)
            upper_arm_plates(g, lod, upper, fore)
        if lod == 2:
            continue
        if open_cut:
            heroine.arm_rings(g, lod)
        g.rigid(lod, "gauntlet_trim", "TRIM", merge(fore.band(0.22, 0.026, 0.040), fore.band(0.89, 0.024, 0.021)), "forearm")
        g.rigid(lod, "bracer", "TRIM", fore.plate(BRACER, 0.008, 0.016), "forearm")
        if g.look.get("bracer", "TRIM"):
            g.rigid(lod, "bracer_fields", "METAL", fields(fore.plate_grid(BRACER, 0.016), chevrons(3, 0.08, 0.86, 0.10, 0.475, 0.07), fore.outward), "forearm")
        g.rigid(lod, "belt_plate", "TRIM", hexagon(hips.frame(fit.waist, 0.0, 0.044), 0.052, 0.050, 0.014), "pelvis", ("pelvis", "spine"), mirrored=False)
        cloth_strip(g, lod, "tabard", "CLOTH", "TRIM", hips, [(fit.waist - 0.02, fit.waist - 0.02, -0.34, 0.34, 0.030), (0.80, 0.80, -0.36, 0.36, 0.050), (0.62, 0.62, -0.34, 0.34, 0.070)], 0.10)
        if lod == 0:
            g.rigid(lod, "tabard_mark", "TRIM", cog(hips.frame(0.72, 0.0, 0.088), 0.034, 8, 0.004), "pelvis", SKIRT, mirrored=False)


def hip_plates(g, lod, fit, hips):
    """Three overlapping plates over each hip, hanging from the belt."""
    top = fit.waist - 0.015
    binding = skirt_binding(top, 0.70)
    for k, (a0, a1, drop, ease) in enumerate(((0.36, 0.98, 0.22, 0.044), (0.92, 1.72, 0.27, 0.052), (1.64, 2.56, 0.22, 0.044))):
        rows = [(top, top, a0, a1, ease - 0.012), (top - drop * 0.55, top - drop * 0.55, a0, a1, ease), (top - drop, top - drop, a0 + 0.06, a1 - 0.06, ease + 0.016)]
        grid, _ = hips.tail(rows, 2, 0.010)
        grid = pointed(grid, 0.055)
        g.soft(lod, f"hip_plate{k}", "METAL", both(panel(grid, 0.010, hips.outward)), **binding)
        if lod < 2:
            g.soft(lod, f"hip_fields{k}", "METAL", both(fields(grid, chevrons(2, 0.14, 0.84, 0.13, 0.47, 0.05), hips.outward)), **binding)
            g.soft(lod, f"hip_trim{k}", "TRIM", both(merge(*[border(grid, edge, 0.014, hips.outward) for edge in ("first", "last", "bottom")])), **binding)


def cape(g, lod, chest):
    """Hangs from both collarbones down the back; it follows the chest."""
    cols = 24
    rows = [(1.440, 0.72, 0.050), (1.30, 0.92, 0.070), (1.02, 0.98, 0.110), (0.66, 1.02, 0.150), (0.27, 1.06, 0.190)]
    fold = 0.012 * np.cos(np.arange(cols + 1) * math.pi / 2.0)
    widest, grid = 0.0, []
    for y, half, ease in refined(rows, 5):
        angles = np.linspace(math.pi - half, math.pi + half, cols + 1)
        widest = np.maximum(widest, chest.radius(max(y, 1.05), angles))
        r = widest + ease + fold * min(max(ease - 0.05, 0.0) / 0.08, 1.4)
        grid.append(np.stack([r * np.sin(angles), np.full(cols + 1, y), chest.centre[1] + r * np.cos(angles)], axis=1))
    if g.gender == "m":
        grid = torn(grid, 0.20)
    g.rigid(lod, "cape", "CLOTH2", panel(grid, 0.008, chest.outward), "chest", TORSO + ("thigh",), mirrored=False)
    if lod < 2 and g.gender == "f":
        g.rigid(lod, "cape_trim", "TRIM", merge(*[border(grid, edge, 0.020, chest.outward) for edge in ("first", "last", "bottom")]), "chest", TORSO + ("thigh",), mirrored=False)


def cuisse_stations(g, ease):
    if heroine.wears_open_cut(g):
        return heroine.cuisse_stations(ease)
    return [(0.42, ease, -0.9, 1.7), (0.62, ease + 0.004, -1.0, 1.8), (0.86, ease, -0.9, 1.6)]


def bollwerk_greaves(g, fit):
    pattern.trousers(g, fit, heroine.PLATED_LEGGING_TOP)
    thigh = Limb(g.ref, "thigh_l", "shin_l")
    stations = cuisse_stations(g, 0.022)
    edge = stations[0][0]
    closed = not heroine.wears_open_cut(g)
    for lod in (0, 1):
        if closed:
            g.rigid(lod, "thigh_lames", "METAL", lamed_tube(thigh, 0.40, 0.88, 4, (0.012, 0.012), 0.009, 12), "thigh")
        g.rigid(lod, "cuisse", "METAL", thigh.plate(stations, 0.010, 0.012), "thigh")
        g.rigid(lod, "cuisse_fields", "METAL", fields(thigh.plate_grid(stations, 0.012), chevrons(3, 0.12, 0.88, 0.08), thigh.outward), "thigh")
        g.rigid(lod, "cuisse_trim", "TRIM", thigh.plate([(edge - 0.02, 0.030, -0.9, 1.7), (edge + 0.03, 0.031, -0.9, 1.7)], 0.006, 0.012), "thigh")


SHIN_PLATE = [(0.20, 0.036, -1.3, 1.3), (0.34, 0.040, -1.4, 1.4), (0.66, 0.030, -1.3, 1.3), (0.86, 0.026, -1.1, 1.1)]


def plated_boots(g, fit):
    """The buckled boot turned into a sabaton: steel shin plate with a brass ridge, no turned-down cuff."""
    pattern.boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in (0, 1):
        if not heroine.wears_open_cut(g):
            g.rigid(lod, "calf_lames", "METAL", lamed_tube(shin, 0.17, 0.90, 4, (0.026, 0.020), 0.009, 12), "shin")
        g.rigid(lod, "shin_plate", "METAL", shin.plate(SHIN_PLATE, 0.010, 0.018), "shin")
        g.rigid(lod, "shin_fields", "METAL", fields(shin.plate_grid(SHIN_PLATE, 0.018), chevrons(4, 0.09, 0.87, 0.08, 0.475, 0.04), shin.outward), "shin")
        g.rigid(lod, "shin_trim", "TRIM", merge(shin.plate([(0.18, 0.046, -1.3, 1.3), (0.23, 0.048, -1.35, 1.35)], 0.006, 0.014),
                                                shin.plate([(0.83, 0.036, -1.1, 1.1), (0.88, 0.036, -1.1, 1.1)], 0.006, 0.014)), "shin")


def bollwerk_pauldrons(g, fit):
    """Broad steel lames and a standing brass-edged plate that guards the neck."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.24))
    ball = g.ref.joint("upperarm_l")
    for lod in (0, 1):
        x, y, z = ball
        grid = [[(x - 0.045 - 0.010 * k, y + 0.085 + h + 0.018 * (k == 1), z + s * (0.070 - 0.012 * (h > 0.05))) for k, s in enumerate((-1.0, 0.0, 1.0))] for h in (0.0, 0.045, 0.085)]
        side = lambda p: np.tile(OUT, (len(p), 1))
        g.rigid(lod, "neck_guard", "METAL", panel(grid, 0.010, side), "shoulder", ("shoulder", "upperarm"))
        g.rigid(lod, "neck_guard_trim", "TRIM", border(grid[::-1], "top", 0.014, side), "shoulder", ("shoulder", "upperarm"))
    for lod in LODS:
        cast.on_shoulders(g, lod, fit, "bull")


def feldscher_coat(g, fit):
    pattern.coat(g, fit)
    hips = Trunk(g.ref, 1.0)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in (0, 1):
        vials(g, lod, fit, hips)
        cloth_strip(g, lod, "tabard", "CLOTH2", "TRIM", hips, [(fit.waist - 0.03, fit.waist - 0.03, -0.32, 0.32, 0.034), (0.80, 0.80, -0.36, 0.36, 0.052), (0.56, 0.56, -0.34, 0.34, 0.072)], 0.09)
        medic_marks(g, lod, fit, hips)


def vials(g, lod, fit, hips):
    """A leather rack with three glowing vials on the left hip."""
    shelf = [hips.frame(fit.waist - 0.135, a, 0.050) for a in (0.84, 1.20, 1.56)]
    g.rigid(lod, "vial_rack", "LEATHER", merge(*[box(place, (0.040, 0.017, 0.030), 0.1) for place in shelf]), "pelvis", ("pelvis",), mirrored=False)
    for k, angle in enumerate((0.84, 1.20, 1.56)):
        point, axes = hips.frame(fit.waist - 0.088, angle, 0.080)
        g.rigid(lod, f"vial{k}", "GLOW", loft([point + np.outer(np.cos(t), axes[0]) * r + np.outer(np.sin(t), axes[2]) * r + axes[1] * h
                                             for t in [np.arange(6) * math.pi / 3] for r, h in ((0.019, -0.050), (0.022, -0.044), (0.022, 0.036))],
                                             lambda p, c=point: p - c, caps=(True, True)), "pelvis", ("pelvis",), mirrored=False)
        g.rigid(lod, f"vial_cap{k}", "TRIM", merge(box((point + axes[1] * 0.044 - axes[2] * 0.021, axes), (0.021, 0.013, 0.021), 0.25),
                                                  box((point - axes[1] * 0.040 - axes[2] * 0.026, axes), (0.027, 0.010, 0.026), 0.12)), "pelvis", ("pelvis",), mirrored=False)


def medic_marks(g, lod, fit, hips):
    """A leather-bound book with a brass cross on the right hip, and a brass sign on the red cloth."""
    if g.gender == "m":
        point, axes = hips.frame(fit.waist - 0.215, -1.10, 0.052)
        g.rigid(lod, "book", "LEATHER", box((point, axes), (0.056, 0.070, 0.022), 0.06), "pelvis", SKIRT, mirrored=False)
        g.rigid(lod, "book_cross", "TRIM", merge(box((point + axes[2] * 0.043, axes), (0.007, 0.036, 0.003), 0.2), box((point + axes[2] * 0.043 + axes[1] * 0.008, axes), (0.024, 0.007, 0.003), 0.2)), "pelvis", SKIRT, mirrored=False)
        g.rigid(lod, "book_strap", "TRIM", merge(*[box((point + axes[0] * s * 0.050 + axes[1] * t * 0.062 + axes[2] * 0.040, axes), (0.010, 0.010, 0.004), 0.3) for s in (-1, 1) for t in (-1, 1)]), "pelvis", SKIRT, mirrored=False)
    if lod == 0:
        point, axes = hips.frame(0.70, 0.0, 0.088)
        g.rigid(lod, "tabard_mark", "TRIM", merge(cog((point, axes), 0.028, 9, 0.003, 0.60), box((point - axes[1] * 0.055, axes), (0.005, 0.030, 0.002), 0.2), box((point - axes[1] * 0.052, axes), (0.018, 0.005, 0.002), 0.2)), "pelvis", SKIRT, mirrored=False)


def klinge_jacket(g, fit):
    """Dark leather under a heavy red scarf: the men wear torn red rags from the belt, the women a split embroidered skirt."""
    if g.gender == "f":
        g.look = {**g.look, "tail": "CLOTH2", "tail_trim": "TRIM", "embroidery": "TRIM", "tail_studs": "TRIM"}
    pattern.coat(g, fit)
    ref = g.ref
    hips, chest = Trunk(ref, 1.0), heroine.chest_trunk(g)
    top = fit.waist - 0.03
    for lod in LODS:
        scarf(g, lod, fit)
        if g.gender == "m":
            rags = {"rag_front": [(top, top, 0.10, 0.80, 0.034), (0.80, 0.80, 0.16, 0.96, 0.056), (0.44, 0.44, 0.24, 1.04, 0.080)],
                    "rag_back": [(top, top, math.pi - 0.95, math.pi + 0.95, 0.030), (0.78, 0.78, math.pi - 1.0, math.pi + 1.0, 0.052), (0.30, 0.30, math.pi - 1.02, math.pi + 1.02, 0.085)]}
            for name, rows in rags.items():
                cloth_strip(g, lod, name, "CLOTH2", "TRIM", hips, rows, ragged=True)
        else:
            cloth_strip(g, lod, "loin_front", "LEATHER", "TRIM", hips, [(top, top, -0.30, 0.30, 0.032), (0.86, 0.86, -0.30, 0.30, 0.044), (0.76, 0.76, -0.24, 0.24, 0.052)], 0.07)
        if lod == 2:
            continue
        side_panels = [(fit.waist - 0.01, fit.waist - 0.01, 0.62, 2.45, 0.028), (0.88, 0.88, 0.72, 2.38, 0.040), (0.70, 0.76, 0.86, 2.28, 0.054)]
        if g.gender == "m":
            grid, leather = hips.tail(side_panels, 4)
            g.soft(lod, "skirt", "LEATHER", both(leather), **skirt_binding(fit.waist, 0.70))
            g.soft(lod, "skirt_trim", "TRIM", both(merge(border(grid, "bottom", 0.014, hips.outward), border(grid, "first", 0.014, hips.outward))), **skirt_binding(fit.waist, 0.70))
        if g.gender == "m":
            straps(g, lod, chest)


def straps(g, lod, chest):
    """Two belts crossing on the chest, each with a buckle, and throwing knives tucked behind one."""
    strap = [[p + chest.outward(p[None])[0] * -0.09 for p in row] for row in crossing(chest, 1.0)]
    other = [[p * np.array([-1.0, 1.0, 1.0]) + FRONT * 0.004 for p in row][::-1] for row in strap]
    g.soft(lod, "cross_belts", "CLOTH", merge(*[panel(s, 0.009, chest.outward) for s in (strap, other)]), TORSO)
    if lod:
        return
    buckles = []
    for y, a, lean in ((1.20, -0.28, 1.0), (1.335, -0.24, -1.0)):
        point, axes = chest.frame(y, a, 0.062)
        across, along = unit(axes[0] * lean + axes[1]), unit(axes[1] - axes[0] * lean)
        buckles.append(buckle((point, (across, along, axes[2])), 0.026, 0.024))
    g.rigid(lod, "cross_buckles", "TRIM", merge(*buckles), "chest", TORSO, mirrored=False)
    knives = [box(chest.frame(1.175 - 0.040 * k, 0.62 + 0.05 * k, 0.034), (0.010, 0.030, 0.007), 0.3) for k in range(3)]
    g.rigid(lod, "throwing_knives", "METAL", merge(*knives), "spine", TORSO, mirrored=False)


def scarf(g, lod, fit):
    """A heavy cowl of thick folds round the neck; one torn end is thrown forward over the left shoulder, one falls down the back."""
    cx, cz = fit.neck.centre
    top = fit.neck.top
    sides = 30
    angles = np.arange(sides) * 2 * math.pi / sides

    def ring(rx, rz, y, dip):
        crease = 1.0 + 0.030 * np.sin(5.0 * angles + 28.0 * y) * min(max((rx - 0.09) / 0.05, 0.0), 1.0)
        return np.stack([rx * crease * np.sin(angles), y - dip * np.cos(angles) + 0.010 * np.sin(angles), cz + rz * crease * np.cos(angles)], axis=1)

    wide = 1.0 if g.gender == "m" else 0.88
    folds = [(0.076, 0.076, 0.085, 0.010), (0.108, 0.112, 0.074, 0.016), (0.118, 0.122, 0.040, 0.026), (0.106, 0.112, 0.022, 0.026), (0.150, 0.146, 0.016, 0.036),
             (0.164, 0.156, -0.014, 0.046), (0.146, 0.142, -0.034, 0.048), (0.186, 0.166, -0.038, 0.060), (0.196, 0.168, -0.070, 0.072), (0.150, 0.128, -0.086, 0.072)]
    rings = [ring(rx * wide, rz * wide, top + y, dip) for rx, rz, y, dip in refined(folds, 4)]
    centre = np.array([0.0, 0.0, cz])
    g.soft(lod, "scarf", "CLOTH2", loft(rings, lambda p: (p - centre) * np.array([1.0, 0.0, 1.0])), ("neck", "chest", "shoulder"), anchor="chest", anchor_curve=[(0.0, 0.75), (2.5, 0.75)])
    if lod == 2:
        return
    chest = Trunk(g.ref, 1.25, TORSO, 0.06)
    ends = {"scarf_end": [(1.42, 2.50, 3.00, 0.060), (1.28, 2.45, 3.05, 0.052), (1.08, 2.40, 3.03, 0.062), (0.86, 2.46, 2.99, 0.080)],
            "scarf_front": [(1.46, 0.66, 1.30, 0.070), (1.38, 0.62, 1.34, 0.072), (1.27, 0.62, 1.30, 0.066), (1.12, 0.66, 1.18, 0.058)]}
    for name, rows in ends.items():
        grid = [[chest.point(min(max(y, 1.02), 1.40), a, ease + 0.006 * (k % 2)) * np.array([1, 0, 1]) + UP * (y - 0.012 * k) for k, a in enumerate(np.linspace(a0, a1, 9))] for y, a0, a1, ease in refined(rows, 4)]
        g.rigid(lod, name, "CLOTH2", panel(torn(grid, 0.11), 0.009, chest.outward), "chest", TORSO + ("shoulder",), mirrored=False)


def klinge_pauldrons(g, fit):
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.92))


def brass_greaves(g, fit):
    """The women's tall boots: a framed brass shin plate that rises to a point over the knee, ribs and a brass ankle, on dark leather."""
    plated_boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    stations = [(0.02, 0.040, -1.15, 1.15), (0.18, 0.042, -1.35, 1.35), (0.40, 0.040, -1.45, 1.45), (0.66, 0.032, -1.3, 1.3), (0.88, 0.028, -1.15, 1.15)]
    grid = np.array(shin.plate_grid(stations, 0.016))
    share = 1.0 - np.abs(np.linspace(-1.0, 1.0, grid.shape[1]))
    rise = np.clip(1.0 - np.linspace(0.0, 1.0, len(grid)) / 0.30, 0.0, 1.0)
    grid[:, :, 1] += rise[:, None] * (share[None, :] * 0.075 - 0.015)
    for lod in (0, 1):
        g.rigid(lod, "tall_plate", "TRIM", panel(grid, 0.010, shin.outward), "shin", ("shin", "thigh"))
        g.rigid(lod, "tall_plate_rim", "TRIM", rim(grid, 0.014, shin.outward, lift=0.003, thick=0.008), "shin", ("shin", "thigh"))
        g.rigid(lod, "tall_plate_fields", "TRIM", fields(grid, chevrons(4, 0.16, 0.90, 0.12, 0.44, 0.05), shin.outward), "shin", ("shin", "thigh"))
        if lod == 0:
            g.rigid(lod, "tall_plate_ribs", "TRIM", merge(*[shin.plate([(t - 0.012, 0.050, -0.85, 0.85), (t + 0.012, 0.050, -0.85, 0.85)], 0.006, 0.018) for t in (0.24, 0.62)]), "shin", ("shin",))
            point, axes = shin.frame(0.42, 0.0, 0.056)
            g.rigid(lod, "tall_plate_gem", "TRIM", hexagon((point, axes), 0.015, 0.046, 0.008), "shin", ("shin",))


GREAVES_LOOK = {"shin_plate": None, "shin_trim": None, "turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None, "toe_cap": "TRIM"}
STEEL_SHOULDERS = {"lames": "METAL", "inlay": None}
SETS = {
    "bollwerk": {
        "coat": (bollwerk_plate, {}),
        "trousers": (bollwerk_greaves, {"legs": "LEATHER", "thigh_strap": None, "thigh_buckle": None, "knee_strap": "LEATHER"}),
        "boots": (plated_boots, {"toe_cap": "METAL", "turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None}),
        "pauldrons": (bollwerk_pauldrons, STEEL_SHOULDERS),
    },
    "feldscher": {
        "coat": (feldscher_coat, {"coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "sleeve_band_high": "CLOTH2", "sleeve_band_low": None, "plastron": "LEATHER", "lapel": "CLOTH2",
                                  "tail": "CLOTH", "tail_trim": "TRIM", "collar": "CLOTH2", "bandolier": "LEATHER", "small_pouch": None, "small_pouch_trim": None, "hip_cog": None, "hip_cog_hub": None, "apron": None, "apron_trim": None, "belt": "LEATHER", "low_belt": "LEATHER", "sash": "LEATHER",
                                  "pouch": "LEATHER", "pouch_flap": "LEATHER"}),
        "trousers": (pattern.trousers, {"thigh_strap": "LEATHER", "knee_strap": "LEATHER"}),
        "boots": (pattern.boots, {"turned_cuff": "LEATHER", "strap_high": "LEATHER", "strap_low": "LEATHER"}),
        "pauldrons": (pattern.pauldrons, {}),
    },
    "schuetze": {
        "coat": (pattern.coat, {}),
        "trousers": (pattern.trousers, {}),
        "boots": (pattern.boots, {}),
        "pauldrons": (pattern.pauldrons, {}),
    },
    "klinge": {
        "coat": (klinge_jacket, {"upper_sleeve": "CLOTH", "sleeve_band_high": "LEATHER", "sleeve_band_low": "LEATHER", "bracer": "TRIM", "plastron": "LEATHER", "lapel": None, "lapel_trim": None, "clasps": None, "bandolier": None, "bandolier_studs": None, "small_pouch": "LEATHER", "tail_studs": None, "tail": None, "tail_trim": None, "embroidery": None,
                                 "apron": None, "apron_trim": None, "collar": None, "collar_trim": None, "belt": "LEATHER", "low_belt": "LEATHER", "sash": None, "sash_buckle": None,
                                 "pouch": "LEATHER", "pouch_flap": "LEATHER"}),
        "trousers": (pattern.trousers, {"thigh_strap": "LEATHER", "knee_strap": "LEATHER"}),
        "boots": (pattern.boots, {"turned_cuff": "LEATHER", "strap_high": "LEATHER", "strap_low": "LEATHER"}),
        "pauldrons": (klinge_pauldrons, {}),
    },
}


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{c}.{p}" for c in SETS for p in SETS[c]]
    for gender, fit in pattern.FITS.items():
        for entry in wanted:
            cls, piece = entry.split(".")
            make, look = (brass_greaves, GREAVES_LOOK) if piece == "boots" and gender == "f" else SETS[cls][piece]
            g = SetGarment(f"set_{cls}_{piece}_{gender}", gender, look)
            make(g, fit)
            g.export()


if __name__ == "__main__":
    main()

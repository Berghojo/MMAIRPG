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

import set_schuetze as pattern
from set_kit import DENSITY, OUT, UP, FRONT, Limb, SetGarment, Trunk, border, both, box, buckle, crystal, reduced, gem_plate, loft, merge, refined, rim
from mm_garment import across, fitted, keep_above, panel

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


def cloth_strip(g, lod, name, slot, trim, hips, rows):
    """A narrow hanging cloth in front or at the back, with a trim round its free edges."""
    grid, cloth = hips.tail(rows, 2)
    binding = skirt_binding(rows[0][0], rows[-1][0])
    g.soft(lod, name, slot, cloth, **binding)
    if lod < 2:
        g.soft(lod, name + "_trim", trim, merge(*[border(grid, edge, 0.014, hips.outward) for edge in ("first", "last", "bottom")]), **binding)


def breastplate(g, lod, fit, chest):
    """A keeled plate in front and a flat one behind, both with a brass edge."""
    front = [(1.445, 0.52, 0.030), (1.36, 0.92, 0.036), (1.24, 1.08, 0.040), (1.13, 0.92, 0.032), (fit.waist + 0.035, 0.80, 0.026)]
    back = [(1.44, 0.62, 0.030), (1.30, 0.96, 0.034), (1.15, 0.90, 0.030), (fit.waist + 0.035, 0.82, 0.026)]
    for name, rows, middle, keel in (("breast", front, 0.0, 0.020), ("backplate", back, math.pi, 0.006)):
        shares = np.linspace(-1.0, 1.0, 21)
        grid = [[chest.point(y, middle + s * half, ease + keel * (1.0 - abs(s)) ** 1.6) for s in shares] for y, half, ease in refined(rows, 4)]
        g.soft(lod, name, "METAL", panel(grid, 0.010, chest.outward), TORSO)
        if lod < 2:
            g.soft(lod, name + "_trim", "TRIM", merge(*[border(grid, edge, 0.016, chest.outward) for edge in ("first", "last", "top", "bottom")]), TORSO)
    if lod == 0:
        g.rigid(lod, "crest", "TRIM", hexagon(chest.frame(1.27, 0.0, 0.068), 0.030, 0.046, 0.010), "chest", TORSO, mirrored=False)
        g.rigid(lod, "crest_stone", "GLOW", hexagon(chest.frame(1.27, 0.0, 0.080), 0.012, 0.020, 0.006), "chest", TORSO, mirrored=False)


ARM_PLATE = [(0.36, 0.030, -0.5, 3.5), (0.62, 0.032, -0.6, 3.6), (0.90, 0.026, -0.3, 3.3)]


def bollwerk_plate(g, fit):
    ref = g.ref
    wrist = across(ref, "forearm_l", "hand_l", 0.95)
    mail = fitted(ref, {"pelvis": [keep_above(0.90)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck],
                        "upperarm": [], "forearm": [wrist], "hand": [wrist]}, lambda p, base: 0.014)
    glove = fitted(ref, {"forearm": [across(ref, "forearm_l", "hand_l", 0.88, False)], "hand": []}, lambda p, base: 0.006, smooth=6)
    hips, chest = Trunk(ref, 1.0), Trunk(ref, 1.25, TORSO, 0.06)
    upper, fore = Limb(ref, "upperarm_l", "forearm_l"), Limb(ref, "forearm_l", "hand_l")
    for lod in LODS:
        g.soft(lod, "mail", "CLOTH2", reduced(mail, DENSITY * 760), TORSO + ("neck", "shoulder", "upperarm", "forearm"))
        g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 760), ("forearm", "hand"))
        breastplate(g, lod, fit, chest)
        g.soft(lod, "belt", "LEATHER", hips.band(lambda a: fit.waist, 0.070, 0.030), ("pelvis", "spine"))
        g.rigid(lod, "gauntlet", "METAL", fore.tube([(0.20, 0.014), (0.22, 0.040), (0.50, 0.030), (0.90, 0.020), (0.92, 0.010)]), "forearm")
        hip_plates(g, lod, fit, hips)
        cape(g, lod, chest)
        if lod == 2:
            continue
        g.rigid(lod, "arm_plate", "METAL", upper.plate(ARM_PLATE, 0.009, 0.010), "upperarm")
        g.rigid(lod, "arm_plate_rim", "TRIM", rim(upper.plate_grid(ARM_PLATE, 0.010), 0.011, upper.outward), "upperarm")
        g.rigid(lod, "elbow", "TRIM", hexagon(fore.frame(0.02, 1.75, 0.022), 0.034, 0.048, 0.022), "forearm", ("forearm", "upperarm"))
        g.rigid(lod, "gauntlet_trim", "TRIM", merge(fore.band(0.22, 0.026, 0.040), fore.band(0.89, 0.024, 0.021)), "forearm")
        g.rigid(lod, "bracer", "TRIM", fore.plate([(0.30, 0.046, 1.0, 2.1), (0.52, 0.040, 1.0, 2.1), (0.80, 0.032, 1.3, 1.8)], 0.008, 0.012), "forearm")
        pattern.collar(g, lod, fit)
        g.rigid(lod, "belt_plate", "TRIM", hexagon(hips.frame(fit.waist, 0.0, 0.044), 0.052, 0.050, 0.014), "pelvis", ("pelvis", "spine"), mirrored=False)
        cloth_strip(g, lod, "tabard", "CLOTH", "TRIM", hips, [(fit.waist - 0.02, fit.waist - 0.02, -0.30, 0.30, 0.030), (0.80, 0.80, -0.30, 0.30, 0.050), (0.52, 0.52, -0.24, 0.24, 0.075)])


def hip_plates(g, lod, fit, hips):
    """Three overlapping plates over each hip, hanging from the belt."""
    top = fit.waist - 0.015
    binding = skirt_binding(top, 0.70)
    for k, (a0, a1, drop, ease) in enumerate(((0.36, 0.98, 0.22, 0.044), (0.92, 1.72, 0.27, 0.052), (1.64, 2.56, 0.22, 0.044))):
        rows = [(top, top, a0, a1, ease - 0.012), (top - drop * 0.55, top - drop * 0.55, a0, a1, ease), (top - drop, top - drop, a0 + 0.06, a1 - 0.06, ease + 0.016)]
        grid, plate = hips.tail(rows, 2, 0.010)
        g.soft(lod, f"hip_plate{k}", "METAL", both(plate), **binding)
        if lod < 2:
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
    g.rigid(lod, "cape", "CLOTH", panel(grid, 0.008, chest.outward), "chest", TORSO + ("thigh",), mirrored=False)
    if lod < 2:
        g.rigid(lod, "cape_trim", "TRIM", merge(*[border(grid, edge, 0.020, chest.outward) for edge in ("first", "last", "bottom")]), "chest", TORSO + ("thigh",), mirrored=False)


def bollwerk_greaves(g, fit):
    pattern.trousers(g, fit)
    thigh, shin = Limb(g.ref, "thigh_l", "shin_l"), Limb(g.ref, "shin_l", "foot_l")
    for lod in (0, 1):
        g.rigid(lod, "cuisse", "METAL", thigh.plate([(0.42, 0.022, -0.9, 1.7), (0.62, 0.026, -1.0, 1.8), (0.86, 0.022, -0.9, 1.6)], 0.010, 0.012), "thigh")
        g.rigid(lod, "cuisse_trim", "TRIM", thigh.plate([(0.40, 0.030, -0.9, 1.7), (0.45, 0.031, -0.9, 1.7)], 0.006, 0.012), "thigh")


def plated_boots(g, fit):
    """The buckled boot turned into a sabaton: steel shin plate with a brass ridge, no turned-down cuff."""
    pattern.boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in (0, 1):
        g.rigid(lod, "shin_plate", "METAL", shin.plate([(0.20, 0.036, -1.3, 1.3), (0.34, 0.040, -1.4, 1.4), (0.66, 0.030, -1.3, 1.3), (0.86, 0.026, -1.1, 1.1)], 0.010, 0.014), "shin")
        g.rigid(lod, "shin_trim", "TRIM", merge(shin.plate([(0.18, 0.046, -1.3, 1.3), (0.23, 0.048, -1.35, 1.35)], 0.006, 0.014),
                                                shin.plate([(0.83, 0.036, -1.1, 1.1), (0.88, 0.036, -1.1, 1.1)], 0.006, 0.014)), "shin")


def bollwerk_pauldrons(g, fit):
    """Broad steel lames and a standing brass-edged plate that guards the neck."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.42))
    ball = g.ref.joint("upperarm_l")
    for lod in (0, 1):
        x, y, z = ball
        grid = [[(x - 0.045 - 0.010 * k, y + 0.085 + h + 0.018 * (k == 1), z + s * (0.070 - 0.012 * (h > 0.05))) for k, s in enumerate((-1.0, 0.0, 1.0))] for h in (0.0, 0.045, 0.085)]
        side = lambda p: np.tile(OUT, (len(p), 1))
        g.rigid(lod, "neck_guard", "METAL", panel(grid, 0.010, side), "shoulder", ("shoulder", "upperarm"))
        g.rigid(lod, "neck_guard_trim", "TRIM", border(grid[::-1], "top", 0.014, side), "shoulder", ("shoulder", "upperarm"))


def feldscher_coat(g, fit):
    pattern.coat(g, fit)
    hips = Trunk(g.ref, 1.0)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in (0, 1):
        for k, angle in enumerate((0.95, 1.20, 1.45)):
            point, axes = hips.frame(fit.waist - 0.095, angle, 0.058)
            g.rigid(lod, f"vial{k}", "GLOW", loft([point + np.outer(np.cos(t), axes[0]) * r + np.outer(np.sin(t), axes[2]) * r + axes[1] * h
                                                 for t in [np.arange(6) * math.pi / 3] for r, h in ((0.012, -0.040), (0.014, -0.034), (0.014, 0.030))],
                                                 lambda p, c=point: p - c, caps=(True, True)), "pelvis", ("pelvis",), mirrored=False)
            g.rigid(lod, f"vial_cap{k}", "TRIM", merge(box((point + axes[1] * 0.036 - axes[2] * 0.014, axes), (0.016, 0.010, 0.014), 0.2),
                                                      box((point - axes[1] * 0.012 - axes[2] * 0.018, axes), (0.019, 0.007, 0.018), 0.1)), "pelvis", ("pelvis",), mirrored=False)
        cloth_strip(g, lod, "tabard", "CLOTH2", "TRIM", hips, [(fit.waist - 0.03, fit.waist - 0.03, -0.24, 0.24, 0.034), (0.80, 0.80, -0.26, 0.26, 0.052), (0.50, 0.50, -0.20, 0.20, 0.072)])


def klinge_jacket(g, fit):
    pattern.coat(g, fit)
    ref = g.ref
    hips, chest = Trunk(ref, 1.0), Trunk(ref, 1.25, TORSO, 0.06)
    for lod in LODS:
        scarf(g, lod, fit)
        cloth_strip(g, lod, "loin_front", "CLOTH2", "TRIM", hips, [(fit.waist - 0.03, fit.waist - 0.03, -0.26, 0.26, 0.032), (0.82, 0.82, -0.28, 0.28, 0.050), (0.56, 0.62, -0.18, 0.24, 0.070)])
        cloth_strip(g, lod, "loin_back", "CLOTH2", "TRIM", hips, [(fit.waist - 0.03, fit.waist - 0.03, math.pi - 0.42, math.pi + 0.42, 0.030), (0.80, 0.80, math.pi - 0.44, math.pi + 0.44, 0.046), (0.46, 0.54, math.pi - 0.36, math.pi + 0.40, 0.070)])
        if lod == 2:
            continue
        side_panels = [(fit.waist - 0.01, fit.waist - 0.01, 0.62, 2.45, 0.026), (0.90, 0.90, 0.72, 2.38, 0.036), (0.78, 0.84, 0.86, 2.28, 0.046)]
        grid, leather = hips.tail(side_panels, 4)
        g.soft(lod, "skirt", "LEATHER", both(leather), **skirt_binding(fit.waist, 0.78))
        g.soft(lod, "skirt_trim", "TRIM", both(border(grid, "bottom", 0.012, hips.outward)), **skirt_binding(fit.waist, 0.78))
        knives = [box(chest.frame(1.20 - 0.050 * k, 0.62 + 0.05 * k, 0.030), (0.010, 0.030, 0.007), 0.3) for k in range(3)]
        g.rigid(lod, "throwing_knives", "METAL", merge(*knives), "spine", TORSO, mirrored=False)


def scarf(g, lod, fit):
    """A heavy cowl of three thick folds round the neck with one end thrown over the back."""
    cx, cz = fit.neck.centre
    top = fit.neck.top
    sides = 30
    angles = np.arange(sides) * 2 * math.pi / sides

    def ring(rx, rz, y, dip):
        return np.stack([rx * np.sin(angles), y - dip * np.cos(angles), cz + rz * np.cos(angles)], axis=1)

    wide = 1.0 if g.gender == "m" else 0.90
    folds = [(0.076, 0.076, 0.085, 0.010), (0.108, 0.112, 0.074, 0.016), (0.118, 0.122, 0.040, 0.026), (0.106, 0.112, 0.022, 0.026), (0.150, 0.146, 0.016, 0.036),
             (0.164, 0.156, -0.014, 0.046), (0.146, 0.142, -0.034, 0.048), (0.186, 0.166, -0.038, 0.060), (0.196, 0.168, -0.070, 0.072), (0.150, 0.128, -0.086, 0.072)]
    rings = [ring(rx * wide, rz * wide, top + y, dip) for rx, rz, y, dip in refined(folds, 3)]
    centre = np.array([0.0, 0.0, cz])
    g.soft(lod, "scarf", "CLOTH2", loft(rings, lambda p: (p - centre) * np.array([1.0, 0.0, 1.0])), ("neck", "chest", "shoulder"), anchor="chest", anchor_curve=[(0.0, 0.75), (2.5, 0.75)])
    if lod == 2:
        return
    chest = Trunk(g.ref, 1.25, TORSO, 0.06)
    rows = [(1.42, 2.55, 2.95, 0.060), (1.28, 2.50, 3.00, 0.052), (1.08, 2.46, 2.98, 0.062), (0.92, 2.52, 2.94, 0.080)]
    grid = [[chest.point(max(y, 1.02), a, ease) * np.array([1, 0, 1]) + UP * (y - 0.03 * k) for k, a in enumerate(np.linspace(a0, a1, 3))] for y, a0, a1, ease in rows]
    g.rigid(lod, "scarf_end", "CLOTH2", panel(grid, 0.009, chest.outward), "chest", TORSO, mirrored=False)


def klinge_pauldrons(g, fit):
    """Small steel lames with three blades raked outwards."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.95))
    ball = g.ref.joint("upperarm_l")
    for lod in (0, 1):
        blades = []
        for z, length in ((-0.050, 0.075), (0.0, 0.100), (0.050, 0.075)):
            root = ball + np.array([0.060, 0.082, z])
            tip = root + np.array([0.75, 0.66, 0.35 * np.sign(z)]) * length
            ring = [root + v for v in (FRONT * 0.022, UP * 0.007 - OUT * 0.007, -FRONT * 0.022, -UP * 0.007 + OUT * 0.007)]
            middle = (root + tip) / 2
            blades.append(loft([ring, [tip + (p - root) * 0.06 for p in ring]], lambda p, m=middle, d=(tip - root) / np.linalg.norm(tip - root): (p - m) - ((p - m) @ d)[:, None] * d, caps=(True, True)))
        g.rigid(lod, "blades", "METAL", merge(*blades), "upperarm", ("shoulder", "upperarm"))


def brass_greaves(g, fit):
    """The women's tall boots: brass shin plates up to the knee over dark leather."""
    plated_boots(g, fit)


GREAVES_LOOK = {"shin_plate": "TRIM", "turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None, "toe_cap": "TRIM"}
STEEL_SHOULDERS = {"lames": "METAL", "rims": "TRIM", "studs": "TRIM"}
SETS = {
    "bollwerk": {
        "coat": (bollwerk_plate, {"collar": "METAL"}),
        "trousers": (bollwerk_greaves, {"legs": "CLOTH2", "thigh_strap": None, "thigh_buckle": None, "knee_strap": "LEATHER"}),
        "boots": (plated_boots, {"turned_cuff": None, "foot": "METAL", "toe_cap": "METAL", "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None}),
        "pauldrons": (bollwerk_pauldrons, STEEL_SHOULDERS),
    },
    "feldscher": {
        "coat": (feldscher_coat, {"coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "sleeve_band_high": "CLOTH2", "sleeve_band_low": None, "plastron": "LEATHER", "lapel": "CLOTH2",
                                  "tail": "CLOTH", "tail_trim": "CLOTH2", "apron": None, "apron_trim": None, "belt": "LEATHER", "low_belt": "LEATHER", "sash": "LEATHER",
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
        "coat": (klinge_jacket, {"upper_sleeve": "CLOTH", "sleeve_band_high": "LEATHER", "sleeve_band_low": "LEATHER", "bracer": "TRIM", "plastron": "CLOTH", "tail": None, "tail_trim": None, "embroidery": None,
                                 "apron": None, "apron_trim": None, "collar": None, "collar_trim": None, "belt": "LEATHER", "low_belt": "LEATHER", "sash": None, "sash_buckle": None,
                                 "pouch": "LEATHER", "pouch_flap": "LEATHER"}),
        "trousers": (pattern.trousers, {"thigh_strap": "LEATHER", "knee_strap": "LEATHER", "knee": "METAL"}),
        "boots": (plated_boots, {"turned_cuff": None, "strap_high": None, "strap_buckle_high": None, "strap_low": None, "strap_buckle_low": None}),
        "pauldrons": (klinge_pauldrons, STEEL_SHOULDERS),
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

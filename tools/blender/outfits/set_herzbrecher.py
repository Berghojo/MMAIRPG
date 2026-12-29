"""The Herzbrecher set of all five classes: black leather straps on bare skin, silver fittings and one hot colour per class.
Men wear it bare-chested with low trousers, women over a shaped bustier.
schuetze  - open duster with a flared collar, bandolier, crossed gun belts and a holster
bollwerk  - crossed harness with a cog, war belt with leather strips, fur mantle and a lamed left arm
feldscher - white sleeveless long coat, straps with glowing vials, long gloves, glowing veins
klinge    - cowl with torn ends, wrapped waist, knives on the harness, a feathered left shoulder, glowing ink
ronin     - a robe worn off the right shoulder, wrapped waist, black ink on chest and arm, one hanging shoulder shield

Writes herz_<class>_{coat,pauldrons}_{m,f}, herz_{trousers,boots}_{m,f} for all, herz_bollwerk_trousers and herz_ronin_trousers.
Run: python -I set_herzbrecher.py [out_dir]; MM_PIECES=klinge.coat,trousers,... and MM_GENDERS=m limit it."""
import math
import os
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import set_classes as classes
import set_heroine as heroine
import set_ronin as ronin
import set_rubin as rubin
import set_schuetze as pattern
from mm_garment import Cut, across, fitted, keep_above, mm_export, panel
from set_classes import SKIRT, TORSO, cloth_strip, hexagon, skirt_binding, varied
from set_kit import DENSITY, FRONT, OUT, UP, Limb, SetGarment, Trunk, border, both, box, buckle, cog, loft, merge, pointed, reduced, refined, rim, unit
from set_themes import torn_strips
from skin_wear import Edge, OneSided, Opening, Skin, corded_edge, fur, ink, level, slung, through

LODS = pattern.LODS
BODY = TORSO + ("neck", "shoulder")
MENS_WAIST = 0.985
SHOULDER_POINT = (0.100, 1.462)
FLANK_POINT = (-0.165, 1.105)


class HeartGarment(SetGarment):
    """Pieces worn on the left shoulder only are not mirrored while `one_sided` is set."""

    one_sided = False

    def rigid(self, lod, name, slot, half, bone, region=None, mirrored=True):
        super().rigid(lod, name, slot, half, bone, region, mirrored and not self.one_sided)

    def export(self, *args, **more):
        """Tufts and feathers are fine enough as authored; rounding every edge of hundreds of them would only cost triangles."""
        for obj in bpy.data.objects:
            if obj.name.startswith(("fur@", "feathers")) and mm_export.CURVED in obj:
                del obj[mm_export.CURVED]
        return super().export(*args, **more)


def womans(g):
    return g.gender == "f"


def fit_of(gender, fit):
    return varied(fit, waist=MENS_WAIST, collar_top=0.120) if gender == "m" else varied(fit, collar_top=0.105)


# ---- parts of several classes

def coat_shell(g, fit, slot, half_width, arm=0.07, cord=0.0045):
    """A sleeveless coat that stands open in front from collar to belt."""
    front = Opening(through(half_width))
    low = keep_above(fit.waist - 0.03)
    ref = g.ref
    shell = fitted(ref, {"pelvis": [low, front], "spine": [fit.neck, front], "chest": [fit.neck, front], "neck": [fit.neck, front], "shoulder": [fit.neck, front],
                         "upperarm": [across(ref, "upperarm_l", "forearm_l", arm)]}, lambda p, base: 0.017, snap=0.045)
    edge = corded_edge(shell, cord)
    for lod in LODS:
        g.soft(lod, "coat", slot, reduced(shell, DENSITY * fit.coat), BODY + ("upperarm",))
        if lod < 2:
            g.soft(lod, "coat_edge", "TRIM", edge, BODY + ("upperarm",))


LOW_AT_THE_NAPE = 0.80


def high_collar(g, lod, fit, height, flare, gap=0.62, slot="CLOTH", lining="CLOTH2"):
    """A popped collar that leans away from the neck and is lined in the second colour. Hers is low at the nape, where the tied hair falls."""
    hole = fit.neck
    angles = np.linspace(gap, math.pi, 19)
    rows = []
    for t in np.linspace(0.0, 1.0, 6):
        grow = 0.010 + flare * t ** 1.5
        tall = height * t * (1.0 - 0.10 * np.cos(angles)) + 0.022 * t * np.exp(-((angles - gap) / 0.35) ** 2)
        if womans(g):
            tall *= 1.0 - LOW_AT_THE_NAPE * np.clip((angles - 1.45) / 0.85, 0.0, 1.0)
        x = (hole.radii[0] + grow) * np.sin(angles)
        z = hole.centre[1] + (hole.radii[1] + grow) * np.cos(angles)
        x[-1] = 0.0
        rows.append(np.stack([x, hole.top - hole.tilt * (z - hole.centre[1]) - 0.020 + tall, z], axis=1))
    outward = lambda p: np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - hole.centre[1]], axis=1)
    region = ("neck", "chest", "shoulder")
    g.soft(lod, "collar", slot, both(panel(rows, 0.005, outward)), region)
    if lod < 2:
        inside = [row - outward(row) / np.linalg.norm(outward(row), axis=1, keepdims=True) * 0.0065 for row in rows]
        g.soft(lod, "collar_lining", lining, both(panel(inside, 0.002, lambda p: -outward(p))), region)
        g.soft(lod, "collar_edge", "TRIM", both(merge(border(rows, "top", 0.009, outward), border(rows, "first", 0.009, outward))), region)


def bustier(g, lods=LODS, slot="LEATHER"):
    """The women's top: a shaped neckline, a pointed lower edge and seams that follow the ribs."""
    heart = lambda p: 1.372 + 0.020 * np.exp(-((np.abs(p[:, 0]) - 0.085) / 0.045) ** 2) - 0.034 * np.exp(-(p[:, 0] / 0.030) ** 2) * (p[:, 2] > 0.05)
    hem = lambda p: np.where(p[:, 2] > 0.05, 1.215 - 0.045 * np.maximum(1.0 - np.abs(p[:, 0]) / 0.10, 0.0), 1.215)
    cuts = [Edge(heart), Edge(hem, below=False)]
    shell = fitted(g.ref, {"spine": cuts, "chest": cuts}, lambda p, base: 0.007, snap=0.035)
    edge = corded_edge(shell, 0.0040)
    straps = heroine.shoulder_straps(g.ref)
    chest = Trunk(g.ref, 1.25, ("spine", "chest"))
    for lod in lods:
        g.soft(lod, "bustier", slot, reduced(shell, DENSITY * 420), TORSO + ("shoulder",))
        g.soft(lod, "bustier_straps", slot, straps, BODY)
        if lod < 2:
            g.soft(lod, "bustier_edge", "TRIM", edge, TORSO + ("shoulder",))
            g.soft(lod, "bustier_lacing", "TRIM", lacing(chest, np.linspace(1.200, 1.290, 5), 0.10, 0.012), TORSO)


def lacing(trunk, heights, half_angle, ease):
    parts = []
    for low, high in zip(heights, heights[1:]):
        for s in (-1.0, 1.0):
            a, b = trunk.point(low, -s * half_angle, ease), trunk.point(high, s * half_angle, ease)
            up = unit(np.cross(b - a, FRONT)) * 0.0022
            parts.append(panel([[a - up, b - up], [a + up, b + up]], 0.003, lambda p: np.tile(FRONT, (len(p), 1))))
    return merge(*parts)


def strapped(g, lod, name, strap, slot="LEATHER", seam=True):
    g.soft(lod, name, slot, strap.band(), BODY)
    if lod == 0 and seam:
        g.soft(lod, name + "_seam", "TRIM", strap.edging(0.0022), BODY)


def strap_buckle(g, lod, name, strap, angle, half_w=0.022, half_h=None):
    if lod < 2:
        g.soft(lod, name, "TRIM", buckle(strap.frame(angle), half_w, half_h or strap.width * 0.72), BODY)


def crossed_harness(g, lod, width=0.030, ease=0.004):
    left = slung(g.ref, SHOULDER_POINT, FLANK_POINT, width, ease=ease)
    right = slung(g.ref, (-SHOULDER_POINT[0], SHOULDER_POINT[1]), (-FLANK_POINT[0], FLANK_POINT[1]), width, ease=ease + 0.005)
    strapped(g, lod, "harness_a", left)
    strapped(g, lod, "harness_b", right)
    return left, right


def forearms(g, fingers=True, plated=True):
    """Gloves (without fingers for the men), a leather cuff with three small straps and a slim bracer plate."""
    ref = g.ref
    fore = Limb(ref, "forearm_l", "hand_l")
    if womans(g):
        heroine.long_gloves(g)
    else:
        cuts = {"forearm": [across(ref, "forearm_l", "hand_l", 0.30, False)], "hand": [] if fingers else [across(ref, "forearm_l", "hand_l", 1.42)]}
        glove = fitted(ref, cuts, lambda p, base: 0.006, smooth=6)
        for lod in LODS:
            g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 700), ("forearm", "hand"))
    for lod in LODS:
        g.soft(lod, "gauntlet", "LEATHER", both(fore.tube([(0.30, 0.012), (0.33, 0.019), (0.86, 0.015), (0.89, 0.009)])), ("forearm",))
        if lod == 2:
            continue
        g.soft(lod, "gauntlet_straps", "CLOTH2", both(merge(*[fore.band(t, 0.018, 0.017, 0.005) for t in (0.40, 0.58, 0.76)])), ("forearm",))
        g.soft(lod, "gauntlet_buckles", "TRIM", both(merge(*[buckle(fore.frame(t, 0.2, 0.023), 0.013, 0.013) for t in (0.40, 0.58, 0.76)])), ("forearm",))
        if plated:
            grid = fore.plate_grid([(0.24, 0.034, 1.05, 2.15), (0.50, 0.029, 0.95, 2.25), (0.86, 0.024, 1.25, 1.95)], 0.010)
            g.rigid(lod, "bracer", "METAL", panel(grid, 0.006, fore.outward), "forearm")
            g.rigid(lod, "bracer_rim", "TRIM", rim(grid, 0.007, fore.outward), "forearm")


def low_belts(g, lod, fit, hips, leans=(1.0, -1.0)):
    g.soft(lod, "belt", "LEATHER", hips.band(lambda a: fit.waist, 0.046, 0.016, 0.008), ("pelvis", "spine"))
    if lod == 2:
        return
    g.soft(lod, "belt_buckle", "TRIM", buckle(hips.frame(fit.waist, 0.0, 0.026), 0.038, 0.031), ("pelvis", "spine"))
    binding = dict(region_y=(0.80, 1.1), anchor="pelvis", anchor_curve=[(0.0, 0.8), (2.0, 0.8)])
    for k, lean in enumerate(leans):
        drop = lambda a, lean=lean: fit.waist - 0.050 - 0.045 * (1.0 + lean * math.sin(a)) * 0.8
        g.soft(lod, f"slung_belt{k}", "LEATHER", hips.band(drop, 0.032, 0.020 + 0.009 * k, 0.007), SKIRT, **binding)
        g.soft(lod, f"slung_buckle{k}", "TRIM", buckle(hips.frame(drop(0.5 * lean), 0.5 * lean, 0.030 + 0.009 * k), 0.026, 0.023), ("pelvis",))


def waist_wraps(g, lod, trunk, low, high, slot, turns=6):
    """Cloth wound round the bare waist in crossing turns."""
    wide = (high - low) / turns * 1.55
    bands = []
    for k in range(turns):
        y, swing = low + (k + 0.5) * (high - low) / turns, 0.013 * (1 if k % 2 else -1)
        bands.append(trunk.band(lambda a, y=y, s=swing: y + s * math.sin(a + 0.5), wide, 0.006 + 0.0025 * (k % 3), 0.0035))
    g.soft(lod, "waist_wrap", slot, merge(*bands), TORSO)


def upper_arm_straps(g, lod, sides="both"):
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    shape = merge(upper.band(0.52, 0.020, 0.004, 0.005), upper.band(0.62, 0.012, 0.004, 0.005))
    fitting = buckle(upper.frame(0.52, 1.0, 0.010), 0.014, 0.014)
    placed = {"both": both, "left": lambda s: s, "right": lambda s: s.mirrored()}[sides]
    g.soft(lod, "arm_straps", "LEATHER", placed(shape), ("upperarm",))
    if lod < 2:
        g.soft(lod, "arm_buckle", "TRIM", placed(fitting), ("upperarm",))


def on_trunk(g):
    skin, centre = Skin(g.ref, ("pelvis", "spine", "chest", "shoulder", "neck")), Trunk(g.ref, 1.25, TORSO).centre

    def where(angle, y):
        return skin.hit(np.array([0.0, y, centre[1]]), np.array([math.sin(angle), 0.0, math.cos(angle)]))

    return where


def on_arm(g):
    skin, upper = Skin(g.ref, ("shoulder", "upperarm", "forearm")), Limb(g.ref, "upperarm_l", "forearm_l")

    def where(angle, t):
        return skin.hit(upper.centre(t), math.sin(angle) * upper.out + math.cos(angle) * upper.front, 0.15)

    return where


# ---- Schuetze

def cartridges(g, lod, strap, angles):
    loops, shells = [], []
    for angle in angles:
        point, (along, across_strap, normal) = strap.frame(angle, 0.004)
        axes = (along, across_strap, normal)
        shells.append(ronin.cylinder(point + normal * 0.004, axes, 0.0068, -0.027, 0.030, 8))
        loops.append(ronin.cylinder(point + normal * 0.003, axes, 0.0092, -0.012, 0.010, 8))
    g.soft(lod, "cartridges", "TRIM", merge(*shells), TORSO + ("shoulder",))
    g.soft(lod, "cartridge_loops", "LEATHER", merge(*loops), TORSO + ("shoulder",))


def holster(g, lod):
    """A tied-down holster on the left thigh with the grip of a revolver in it."""
    thigh = Limb(g.ref, "thigh_l", "shin_l")
    region = ("thigh",)
    point, (forward, down, normal) = thigh.frame(0.30, 1.45, 0.020)
    down = unit(down + forward * 0.10)

    def ring(at, wide, deep, shift=0.0):
        a = np.arange(10) * 2 * math.pi / 10
        return point + down * at + forward * (np.cos(a)[:, None] * wide + shift) + normal * (0.012 + np.sin(a)[:, None] * deep)

    sheath = loft([ring(-0.045, 0.040, 0.020), ring(-0.020, 0.041, 0.021), ring(0.060, 0.034, 0.018, 0.004), ring(0.135, 0.023, 0.015, 0.008), ring(0.165, 0.018, 0.012, 0.010)], lambda p: p - (point + normal * 0.012 + down * 0.05), caps=(True, True))
    g.soft(lod, "holster", "LEATHER", sheath, region)
    g.soft(lod, "holster_ties", "LEATHER", merge(thigh.band(0.30, 0.026, 0.012, 0.006), thigh.band(0.52, 0.022, 0.012, 0.006)), region)
    if lod == 2:
        return
    g.soft(lod, "holster_rim", "TRIM", loft([ring(-0.048, 0.043, 0.023), ring(-0.034, 0.044, 0.024)], lambda p: p - (point + normal * 0.012 + down * -0.04)), region)
    axes = (unit(np.cross(down, normal)), down, normal)
    g.soft(lod, "revolver", "METAL", merge(box((point - down * 0.062, axes), (0.016, 0.020, 0.012), 0.2), ronin.cylinder(point - down * 0.058 + normal * 0.012, axes, 0.019, -0.016, 0.018, 8)), region)
    stock = [point - down * at + forward * lean + normal * 0.012 for at, lean in ((0.070, -0.004), (0.095, -0.012), (0.120, -0.028), (0.135, -0.046))]
    rings = [centre + (np.cos(t)[:, None] * axes[0] * w + np.sin(t)[:, None] * normal * 0.010) for centre, w in zip(stock, (0.013, 0.014, 0.017, 0.016)) for t in [np.arange(8) * math.pi / 4]]
    g.soft(lod, "revolver_grip", "CLOTH2", loft(rings, lambda p, c=np.mean(stock, axis=0): p - c, caps=(True, True)), region)


def schuetze_coat(g, fit):
    forearms(g, fingers=False)
    if womans(g):
        bustier(g)
    coat_shell(g, fit, "CLOTH", [(0.95, 0.128), (1.10, 0.122), (1.28, 0.132), (1.40, 0.112), (1.50, 0.086)])
    hips = Trunk(g.ref, 1.0)
    bandolier = slung(g.ref, SHOULDER_POINT, FLANK_POINT, 0.046, ease=0.004)
    thin = slung(g.ref, (-SHOULDER_POINT[0], SHOULDER_POINT[1]), (-FLANK_POINT[0], FLANK_POINT[1] - 0.03), 0.020, ease=0.003)
    where = on_arm(g)
    for lod in LODS:
        rubin.split_coat(g, lod, fit, hips, "CLOTH", opening=0.80, hem=0.17, rise=0.20)
        high_collar(g, lod, fit, fit.collar_top, 0.050)
        strapped(g, lod, "thin_strap", thin)
        strapped(g, lod, "bandolier", bandolier)
        low_belts(g, lod, fit, hips)
        holster(g, lod)
        upper_arm_straps(g, lod)
        if lod == 2:
            continue
        cartridges(g, lod, bandolier, np.linspace(-0.95, 0.55, 13))
        strap_buckle(g, lod, "thin_buckle", thin, 0.45, 0.014)


# ---- Bollwerk

def war_belt(g, lod, fit, hips):
    waist = fit.waist
    g.soft(lod, "war_belt", "LEATHER", hips.band(lambda a: waist + 0.018 * math.cos(a) ** 2, 0.108, 0.016, 0.010, 48), ("pelvis", "spine"))
    if lod == 2:
        return
    g.soft(lod, "war_belt_edges", "TRIM", merge(*[hips.band(lambda a, d=d: waist + d + 0.018 * math.cos(a) ** 2, 0.012, 0.025, 0.005, 48) for d in (-0.047, 0.047)]), ("pelvis", "spine"))
    place = hips.frame(waist + 0.018, 0.0, 0.028)
    g.rigid(lod, "belt_cog", "TRIM", cog(place, 0.060, 12, 0.012, 0.55), "pelvis", ("pelvis", "spine"), mirrored=False)
    g.rigid(lod, "belt_stone", "GLOW", hexagon((place[0] + place[1][2] * 0.003, place[1]), 0.024, 0.027, 0.012), "pelvis", ("pelvis", "spine"), mirrored=False)
    plates = [box(hips.frame(waist + 0.018 * math.cos(a) ** 2, a, 0.024), (0.020, 0.032, 0.005), 0.25) for a in (0.62, 0.98, 1.34, 1.70, 2.10, 2.55)]
    g.soft(lod, "belt_plates", "METAL", both(merge(*plates)), ("pelvis", "spine"))


def leather_strips(g, lod, fit, hips):
    """Studded leather strips hanging from the war belt: two rows all round for him, one short row over the hips for her."""
    top = fit.waist - 0.030
    rows = [(4, 0.795, 0.012, 0.62)] if womans(g) else [(9, 0.70, 0.018, 0.0), (8, 0.77, 0.030, 0.17)]
    strips, tips = [], []
    for row, (count, hem, ease, shift) in enumerate(rows):
        for k in range(count):
            a0 = 0.02 + shift + k * 0.345
            a1 = min(a0 + 0.31, math.pi - 0.01)
            if a1 - a0 < 0.12:
                continue
            grid, _ = hips.tail([(top, top, a0, a1, ease), ((top + hem) / 2, (top + hem) / 2, a0, a1, ease + 0.014), (hem, hem, a0 + 0.02, a1 - 0.02, ease + 0.030)], 1)
            grid = pointed(grid, 0.030)
            strips.append(panel(grid, 0.006, hips.outward))
            tips.append(panel(grid[-4:] + hips.outward(grid[-4:].reshape(-1, 3)).reshape(grid[-4:].shape) / 0.2 * 0.003, 0.004, hips.outward))
            for y in (0.35, 0.60):
                p = grid[int(y * (len(grid) - 1)), grid.shape[1] // 2]
                n = unit(hips.outward(p[None])[0])
                tips.append(box((p + n * 0.001, (unit(np.cross(UP, n)), UP, n)), (0.008, 0.008, 0.003), 0.5))
    binding = skirt_binding(top, 0.68)
    g.soft(lod, "strips", "LEATHER", both(merge(*strips)), **binding)
    if lod < 2:
        g.soft(lod, "strip_tips", "METAL", both(merge(*tips)), **binding)


def fur_mantle(g, lod, fit):
    """Thick fur over both shoulders and the back, open over the chest. Its tufts are rooted on the shoulders as seen from above."""
    ref = g.ref
    ball, cz = ref.joint("upperarm_l"), fit.neck.centre[1]
    ground = Skin(ref, ("spine", "chest", "neck", "shoulder", "upperarm"), any_side=True)
    rows, reach = [], []
    inner_rows = 4 if womans(g) else 6
    for t, length in ((1.0, 0.120), (0.80, 0.108), (0.60, 0.096), (0.40, 0.086), (0.20, 0.076), (0.04, 0.066))[:inner_rows]:
        gap = (0.95 if womans(g) else 0.62) + 0.10 * (1.0 - t)
        row = []
        for a in np.linspace(gap, 2 * math.pi - gap, 27):
            x = (0.074 + (ball[0] + 0.030 - 0.074) * t) * math.sin(a)
            z = cz - 0.006 + (0.076 + 0.050 * t) * math.cos(a)
            hit = ground.hit(np.array([x, 1.20, z]), UP, 0.45)
            y = hit[0][1] if hit else 1.36
            outward = unit(np.array([math.sin(a) * 0.80, 0.70, math.cos(a) * 0.80]))
            row.append((np.array([x, max(y, 1.355), z]) + outward * (0.012 + 0.010 * (1.0 - t)), outward, unit(np.array([math.sin(a) * 1.1, -0.80, math.cos(a) * 1.1]))))
        rows.append(row)
        reach.append(length)
    binding = dict(anchor="chest", anchor_curve=[(0.0, 0.55), (2.5, 0.55)])
    if lod == 0:
        between = [[(0.5 * (p[0] + q[0]), unit(p[1] + q[1]), unit(p[2] + q[2])) for p, q in zip(row, row[1:])] for row in rows]
        g.soft(lod, "fur", "CLOTH", merge(fur(rows, reach, 0.050), fur(between, [length * 0.9 for length in reach], 0.050)), BODY, **binding)
    else:
        g.soft(lod, "fur", "CLOTH", fur([row[::2] for row in rows[::2]], [length * 1.25 for length in reach[::2]], 0.120), BODY, **binding)


def lamed_arm(g, lod):
    """Overlapping lames down the left arm, the right one stays bare."""
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    lames, edges = [], []
    for k, t in enumerate(np.linspace(0.22, 0.82, 5)):
        grid = upper.plate_grid([(t, 0.014, -0.35, 3.40), (t + 0.10, 0.021, -0.40, 3.45), (t + 0.19, 0.027, -0.35, 3.40)], 0.004)
        lames.append(panel(grid, 0.006, upper.outward))
        edges.append(border(grid, "bottom", 0.008, upper.outward, 0.004, 0.004))
    g.rigid(lod, "arm_lames", "METAL", merge(*lames), "upperarm", ("upperarm",), mirrored=False)
    if lod < 2:
        g.rigid(lod, "arm_lame_edges", "TRIM", merge(*edges), "upperarm", ("upperarm",), mirrored=False)


def bollwerk_coat(g, fit):
    forearms(g, fingers=False)
    if womans(g):
        bustier(g, slot="METAL")
    hips, chest = Trunk(g.ref, 1.0), Trunk(g.ref, 1.25, TORSO)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in LODS:
        first, second = crossed_harness(g, lod, 0.042)
        rib_strap = level(g.ref, 1.170 if womans(g) else 1.205, 0.034, ease=0.003)
        strapped(g, lod, "rib_strap", rib_strap)
        classes.cape(g, lod, chest)
        fur_mantle(g, lod, fit)
        war_belt(g, lod, fit, hips)
        leather_strips(g, lod, fit, hips)
        lamed_arm(g, lod)
        upper_arm_straps(g, lod, "right")
        loin = [(-0.21, 0.21, 0.60, 0.56, 0.008)] if womans(g) else [(-0.36, 0.02, 0.60, 0.52, 0.010), (-0.02, 0.36, 0.52, 0.60, 0.004)]
        torn_strips(g, lod, "loin", "CLOTH2", hips, fit.waist - 0.03, loin)
        g.rigid(lod, "great_bracer", "METAL", fore.tube([(0.14, 0.018), (0.16, 0.042), (0.48, 0.034), (0.88, 0.022), (0.90, 0.012)]), "forearm")
        if lod == 2:
            continue
        g.rigid(lod, "great_bracer_edges", "TRIM", merge(fore.band(0.165, 0.020, 0.042), fore.band(0.50, 0.014, 0.034), fore.band(0.875, 0.018, 0.023)), "forearm")
        y = 1.334
        place = chest.frame(y, 0.0, 0.020)
        g.rigid(lod, "medallion", "TRIM", merge(cog(place, 0.050, 12, 0.012, 0.60), hexagon(place, 0.034, 0.038, 0.008, 0.8)), "chest", TORSO, mirrored=False)
        g.rigid(lod, "medallion_stone", "GLOW", hexagon((place[0] + place[1][2] * 0.008, place[1]), 0.017, 0.021, 0.010), "chest", TORSO, mirrored=False)
        for name, strap, side in (("buckle_a", first, 1.0), ("buckle_b", second, -1.0)):
            strap_buckle(g, lod, name, strap, 0.95 * side, 0.024)


# ---- Feldscher

def vial_strap(g, lod, strap, angles):
    glass, caps = [], []
    for angle in angles:
        point, axes = strap.frame(angle, 0.010)
        glass.append(ronin.cylinder(point, axes, 0.0115, -0.030, 0.024, 8))
        caps.append(ronin.cylinder(point, axes, 0.0135, 0.022, 0.034, 8))
        caps.append(ronin.cylinder(point, axes, 0.0135, -0.036, -0.028, 8))
    g.soft(lod, "vials", "GLOW", merge(*glass), TORSO + ("shoulder",))
    g.soft(lod, "vial_caps", "TRIM", merge(*caps), TORSO + ("shoulder",))


VEINS = [[(0.30, 1.445), (0.42, 1.405), (0.36, 1.365), (0.50, 1.325), (0.44, 1.285)], [(0.42, 1.405), (0.62, 1.390), (0.72, 1.360)], [(0.36, 1.365), (0.20, 1.345), (0.16, 1.315)],
         [(0.50, 1.325), (0.70, 1.305), (0.78, 1.270)], [(0.44, 1.285), (0.32, 1.255), (0.36, 1.220)]]
ARM_VEINS = [[(1.30, -0.05), (1.55, 0.10), (1.35, 0.24), (1.62, 0.40), (1.48, 0.62)], [(1.55, 0.10), (1.90, 0.20), (2.00, 0.32)], [(1.35, 0.24), (1.00, 0.34), (0.95, 0.46)]]


def lapels(g, lod, fit, chest, half_width, slot="CLOTH2"):
    """Broad folded lapels along the open front."""
    at = through(half_width)
    rows = []
    for y in np.linspace(1.470, fit.waist + 0.02, 12):
        inner = float(at(y))
        r = max(float(chest.radius(min(max(y, 0.98), 1.42), [0.5])[0]), 0.10)
        a0 = math.asin(min(inner / r, 0.95))
        wide = 0.42 * math.sin(math.pi * min(max((y - fit.waist) / (1.50 - fit.waist), 0.04), 0.96)) ** 0.7
        rows.append([chest.point(y, a, 0.024 + 0.004 * math.sin(math.pi * k / 4)) for k, a in enumerate(np.linspace(a0, a0 + wide, 5))])
    g.soft(lod, "lapel", slot, both(panel(rows, 0.004, chest.outward)), TORSO + ("shoulder",))
    if lod < 2:
        g.soft(lod, "lapel_edge", "TRIM", both(border(rows, "last", 0.007, chest.outward)), TORSO + ("shoulder",))


FELDSCHER_FRONT = [(0.95, 0.105), (1.10, 0.105), (1.28, 0.120), (1.40, 0.105), (1.50, 0.084)]


def feldscher_coat(g, fit):
    forearms(g, plated=False)
    if womans(g):
        bustier(g)
    coat_shell(g, fit, "CLOTH", FELDSCHER_FRONT)
    hips, chest = Trunk(g.ref, 1.0), Trunk(g.ref, 1.25, TORSO)
    vials = slung(g.ref, SHOULDER_POINT, FLANK_POINT, 0.040, ease=0.004)
    waist = fit.waist
    trunk_skin, arm_skin = on_trunk(g), on_arm(g)
    for lod in LODS:
        rubin.split_coat(g, lod, fit, hips, "CLOTH", opening=0.62, hem=0.12, rise=0.16)
        high_collar(g, lod, fit, fit.collar_top * 0.95, 0.036)
        lapels(g, lod, fit, chest, FELDSCHER_FRONT)
        strapped(g, lod, "vial_strap", vials)
        for k, y in enumerate((1.150, 1.095) if womans(g) else (1.190, 1.115)):
            strap = level(g.ref, y, 0.024, tilt=0.06 if k else -0.05, ease=0.003)
            strapped(g, lod, f"rib_strap{k}", strap)
            strap_buckle(g, lod, f"rib_buckle{k}", strap, -0.22 + 0.44 * k, 0.017)
        low_belts(g, lod, fit, hips, leans=(1.0,))
        upper_arm_straps(g, lod, "left")
        cloth_strip(g, lod, "tabard", "CLOTH2", "TRIM", hips, [(waist - 0.02, waist - 0.02, -0.26, 0.26, 0.022), (0.80, 0.80, -0.30, 0.30, 0.044), (0.58, 0.58, -0.28, 0.28, 0.064)], 0.09)
        if lod == 2:
            continue
        vial_strap(g, lod, vials, np.linspace(-0.62, 0.42, 6))
        g.soft(lod, "arm_veins", "GLOW", ink(ARM_VEINS, arm_skin, 0.0060).mirrored(), ("upperarm", "shoulder"))
        if not womans(g):
            g.soft(lod, "veins", "GLOW", ink([[(-a, y) for a, y in line] for line in VEINS], trunk_skin, 0.0060), TORSO + ("shoulder", "neck"))


# ---- Klinge

BLADE_INK = [[(-0.18, 1.255), (-0.46, 1.290), (-0.80, 1.285), (-1.05, 1.330)], [(-0.30, 1.205), (-0.62, 1.230), (-0.95, 1.215), (-1.20, 1.250)], [(-0.24, 1.155), (-0.60, 1.172), (-0.98, 1.150), (-1.25, 1.175)]]
ARM_BLADES = [[(0.60, 0.16), (1.30, 0.26), (2.10, 0.20), (2.80, 0.06)], [(0.50, 0.32), (1.25, 0.40), (2.05, 0.34), (2.75, 0.22)]]


def throwing_knives(g, lod, strap, angles):
    blades, grips = [], []
    for angle in angles:
        point, (along, across_strap, normal) = strap.frame(angle, 0.002)
        axes = (along, across_strap, normal)
        outline = [(0.0, -0.062), (0.009, -0.030), (0.009, 0.012), (-0.009, 0.012), (-0.009, -0.030)]
        flat = np.array([point + along * x + across_strap * y for x, y in outline])
        blades.append(loft([flat, flat + normal * 0.005], lambda p, c=flat.mean(axis=0): p - c, caps=(True, True)))
        grips.append(box((point + across_strap * 0.030, axes), (0.0055, 0.018, 0.004), 0.2))
    g.soft(lod, "knives", "METAL", merge(*blades), TORSO + ("shoulder",))
    g.soft(lod, "knife_grips", "CLOTH2", merge(*grips), TORSO + ("shoulder",))


def klinge_coat(g, fit):
    forearms(g, fingers=False)
    if womans(g):
        bustier(g)
    hips, chest = Trunk(g.ref, 1.0), Trunk(g.ref, 1.10, TORSO)
    top = fit.waist - 0.02
    trunk_skin, arm_skin = on_trunk(g), on_arm(g)
    for lod in LODS:
        classes.scarf(g, lod, varied(fit, neck=fit.neck))
        first, second = crossed_harness(g, lod, 0.028)
        waist_wraps(g, lod, chest, fit.waist + 0.012, fit.waist + 0.075, "LEATHER", 3)
        low_belts(g, lod, fit, hips)
        upper_arm_straps(g, lod, "left")
        torn_strips(g, lod, "half_skirt", "CLOTH", hips, top, [(0.45, 1.15, 0.62, 0.40, 0.010), (1.05, 1.85, 0.44, 0.30, 0.018), (1.75, 2.55, 0.34, 0.24, 0.024), (2.45, 3.35, 0.30, 0.46, 0.018)], "TRIM")
        torn_strips(g, lod, "right_rag", "CLOTH2", hips, top, [(-1.30, -0.80, 0.62, 0.74, 0.008), (-2.60, -2.00, 0.50, 0.60, 0.012)])
        if lod == 2:
            continue
        throwing_knives(g, lod, second, np.linspace(-0.72, -0.10, 4) if not womans(g) else np.linspace(-0.95, -0.45, 4))
        strap_buckle(g, lod, "harness_buckle", first, 0.62, 0.018)
        g.soft(lod, "arm_ink", "GLOW", ink(ARM_BLADES, arm_skin, 0.011).mirrored(), ("upperarm", "shoulder"))
        if not womans(g):
            g.soft(lod, "ink", "GLOW", ink(BLADE_INK, trunk_skin, 0.011), TORSO)


# ---- Ronin

DRAGON_INK = [[(-0.16, 1.420), (-0.42, 1.435), (-0.66, 1.400), (-0.62, 1.345), (-0.38, 1.330), (-0.30, 1.365), (-0.44, 1.385)],
              [(-0.66, 1.400), (-0.90, 1.380), (-1.05, 1.330), (-0.92, 1.280), (-0.66, 1.275)], [(-0.62, 1.345), (-0.80, 1.320), (-0.74, 1.300)],
              [(-0.92, 1.280), (-1.05, 1.225), (-0.90, 1.175), (-0.66, 1.170), (-0.58, 1.200)], [(-0.90, 1.175), (-1.00, 1.130), (-0.86, 1.090)]]
DRAGON_ARM = [[(0.70, 0.02), (1.20, 0.08), (1.80, 0.02), (2.40, 0.10), (2.20, 0.22), (1.50, 0.20), (0.90, 0.26), (0.80, 0.38), (1.40, 0.44), (2.10, 0.38), (2.60, 0.46), (2.30, 0.58), (1.50, 0.58), (0.90, 0.66)],
              [(1.80, 0.02), (2.00, 0.12), (1.90, 0.16)], [(1.50, 0.20), (1.40, 0.32), (1.60, 0.35)], [(2.10, 0.38), (2.00, 0.50), (1.80, 0.52)], [(0.70, 0.02), (0.40, 0.12), (0.30, 0.24)], [(0.80, 0.38), (0.45, 0.46), (0.40, 0.58)]]


def ronin_robe(g, fit):
    """The robe covers the left shoulder and arm and falls off the right one."""
    ref = g.ref
    slope = Cut((0.052, 1.470, 0.0), (0.39, -0.215, 0.0))
    side = OneSided(slope)
    low = keep_above(fit.waist - 0.03)
    shell = fitted(ref, {"pelvis": [low, side], "spine": [side], "chest": [side, fit.neck], "neck": [side, fit.neck], "shoulder": [side, fit.neck], "upperarm": [side, across(ref, "upperarm_l", "forearm_l", 0.40)]},
                   lambda p, base: 0.014, snap=0.045)
    edge = corded_edge(shell, 0.0050)
    upper = Limb(ref, "upperarm_l", "forearm_l")
    sleeve = upper.tube([(0.28, 0.016), (0.44, 0.030), (0.62, 0.044), (0.80, 0.054), (0.97, 0.056), (0.96, 0.050)], tilt=0.010)
    for lod in LODS:
        g.soft(lod, "robe", "CLOTH", reduced(shell, DENSITY * fit.coat, False), BODY + ("upperarm",))
        g.soft(lod, "robe_sleeve", "CLOTH", sleeve, ("upperarm",))
        if lod < 2:
            g.soft(lod, "robe_edge", "TRIM", edge, BODY + ("upperarm",))
            g.soft(lod, "sleeve_edge", "TRIM", upper.band(0.96, 0.014, 0.053, 0.005, tilt=0.010), ("upperarm",))


def ronin_coat(g, fit):
    forearms(g, fingers=False, plated=False)
    if womans(g):
        bustier(g, slot="CLOTH2")
    ronin_robe(g, fit)
    hips, trunk = Trunk(g.ref, 1.0), Trunk(g.ref, 1.10, TORSO)
    fore = Limb(g.ref, "forearm_l", "hand_l")
    trunk_skin, arm_skin = on_trunk(g), on_arm(g)
    for lod in LODS:
        waist_wraps(g, lod, trunk, fit.waist + 0.030, fit.waist + (0.090 if womans(g) else 0.125), "CLOTH2", 4 if womans(g) else 6)
        rubin.split_coat(g, lod, fit, hips, "CLOTH", opening=0.95, hem=0.30, rise=0.12)
        ronin.sash(g, lod, varied(fit, waist=fit.waist + 0.004), hips)
        ronin.forearm_guard(g, lod, fore)
        upper_arm_straps(g, lod, "right")
        if lod == 2:
            continue
        cords = [hips.band(lambda a, d=d: fit.waist + d, 0.010, 0.056, 0.006, 48) for d in (-0.008, 0.006)]
        g.soft(lod, "obi_cord", "TRIM", merge(*cords), ("pelvis", "spine"))
        g.soft(lod, "arm_ink", "LEATHER", ink(DRAGON_ARM, arm_skin, 0.013).mirrored(), ("upperarm", "shoulder"))
        if not womans(g):
            g.soft(lod, "ink", "LEATHER", ink(DRAGON_INK, trunk_skin, 0.013), TORSO + ("shoulder",))


# ---- shoulders, trousers, boots

def solo(make):
    def worn(g, fit):
        g.one_sided = True
        make(g, fit)

    return worn


def plain_shoulders(scale):
    return lambda g, fit: pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * scale))


def shoulder_strap(g, lod):
    """Holds a single shoulder plate: a strap across the chest under the other arm."""
    strap = slung(g.ref, (0.118, 1.452), (-0.175, 1.255), 0.024, ease=0.010)
    strapped(g, lod, "shoulder_strap", strap)
    strap_buckle(g, lod, "shoulder_buckle", strap, -0.35, 0.017)


def schuetze_shoulder(g, fit):
    plain_shoulders(1.02)(g, fit)


def bollwerk_shoulder(g, fit):
    """A heavy layered plate with a standing neck guard on the shield arm."""
    classes.bollwerk_pauldrons(g, varied(fit, pauldron=fit.pauldron * 1.10))


def feather_shoulder(g, fit):
    """Black steel feathers in four rows over the left shoulder."""
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    size = fit.pauldron
    region = ("shoulder", "upperarm")
    centre = g.ref.joint("upperarm_l") + np.array([-0.030, -0.030, 0.0])
    for lod in LODS:
        rows, ribs = [], []
        for tier, (lean, reach, length) in enumerate(((1.42, 0.118, 0.135), (1.02, 0.128, 0.125), (0.60, 0.130, 0.115), (0.14, 0.124, 0.100))):
            row = []
            for a in np.linspace(-1.12, 1.12, 7 if tier % 2 else 8):
                normal = unit(np.array([math.sin(lean) * math.cos(a), math.cos(lean) * math.cos(a) ** 0.5, math.sin(a) * 0.95]))
                down = unit(np.array([math.cos(lean) * 1.1 + 0.10, -math.sin(lean) - 0.12, math.sin(a) * 0.30]))
                row.append((centre + normal * reach * size, normal, down))
            rows.append(row)
        lengths = [0.135 * size, 0.125 * size, 0.115 * size, 0.100 * size]
        g.rigid(lod, "feathers", "METAL", fur(rows if lod < 2 else [row[::2] for row in rows], lengths, 0.052 * size if lod < 2 else 0.090 * size), "upperarm", region)
        if lod < 2:
            quills = []
            for tier, (row, length) in enumerate(zip(rows, lengths)):
                for point, normal, down in row:
                    side = unit(np.cross(normal, down))
                    run = [point + down * length * t + normal * (0.0125 + 0.036 * length / 0.13 * t) for t in (0.02, 0.45)]
                    quills.append(panel([[p - side * 0.0022, p + side * 0.0022] for p in run], 0.003, lambda q, o=normal: np.tile(o, (len(q), 1))))
            g.rigid(lod, "quills", "TRIM", merge(*quills), "upperarm", region)
        g.rigid(lod, "shoulder_cap", "LEATHER", upper.plate([(-0.10, 0.010, 0.3, 2.84), (0.05, 0.020, 0.2, 2.94), (0.24, 0.014, 0.3, 2.84)], 0.006, 0.004), "upperarm", region)
        shoulder_strap(g, lod)


def trousers(g, fit):
    """Tight leather with laced sides, thigh straps hanging from the belt and steel knees."""
    pattern.trousers(g, fit)
    if womans(g):
        return
    thigh = Limb(g.ref, "thigh_l", "shin_l")
    for lod in (0, 1):
        laces = []
        for t in np.linspace(0.16, 0.74, 9):
            for s in (-1.0, 1.0):
                a, b = thigh.frame(t, math.pi / 2 - 0.13 * s, 0.013)[0], thigh.frame(t + 0.06, math.pi / 2 + 0.13 * s, 0.013)[0]
                across_lace = unit(np.cross(b - a, OUT)) * 0.0022
                laces.append(panel([[a - across_lace, b - across_lace], [a + across_lace, b + across_lace]], 0.003, lambda p: np.tile(OUT, (len(p), 1))))
        g.soft(lod, "lacing", "TRIM", both(merge(*laces)), ("thigh",))


def greaves(g, fit):
    if womans(g):
        pattern.trousers(g, fit)
    else:
        classes.bollwerk_greaves(g, fit)


def boots(g, fit):
    """Tall buckled boots with a slim shin plate that rises over the knee."""
    rubin.boots(g, fit)


TAIL_LOOK = {"coat_seam": None, "coat_art": None}
RONIN_LOOK = {**TAIL_LOOK, "obi": "LEATHER", "obi_folds": "LEATHER", "obi_knot": "LEATHER", "sash_long": "CLOTH2", "sash_short": "CLOTH2", "glove": "LEATHER"}
COATS = {
    "schuetze": (schuetze_coat, TAIL_LOOK),
    "bollwerk": (bollwerk_coat, {"gauntlet_straps": None, "gauntlet_buckles": None, "bracer": None, "bracer_rim": None}),
    "feldscher": (feldscher_coat, {**TAIL_LOOK, "gauntlet_straps": "CLOTH2"}),
    "klinge": (klinge_coat, {"scarf": "CLOTH", "scarf_end": "CLOTH", "scarf_front": "CLOTH"}),
    "ronin": (ronin_coat, RONIN_LOOK),
}
STEEL = {"lames": "METAL", "inlay": "LEATHER", "crest": "GLOW"}
SHOULDERS = {
    "schuetze": (solo(schuetze_shoulder), STEEL),
    "bollwerk": (solo(bollwerk_shoulder), {**STEEL, "inlay": None, "inlay_rim": None}),
    "feldscher": (plain_shoulders(0.78), {**STEEL, "inlay": "CLOTH2"}),
    "klinge": (solo(feather_shoulder), {}),
    "ronin": (solo(ronin.pauldrons), {"sode_lacing": "CLOTH"}),
}
TROUSERS_LOOK = {"thigh_strap": "LEATHER", "knee_strap": "LEATHER", "knee": "METAL"}
BOOTS_LOOK = {"turned_cuff": None, "greave_art": None, "strap_high": "LEATHER", "strap_low": "LEATHER", "toe_cap": "METAL"}
LEGS = {
    "trousers": (trousers, TROUSERS_LOOK), "bollwerk_trousers": (greaves, TROUSERS_LOOK), "ronin_trousers": (ronin.trousers, {}),
    "boots": (boots, BOOTS_LOOK),
}


def piece_of(entry):
    if entry in LEGS:
        return LEGS[entry]
    cls, piece = entry.split(".")
    return (COATS if piece == "coat" else SHOULDERS)[cls]


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{c}.{p}" for c in COATS for p in ("coat", "pauldrons")] + list(LEGS)
    genders = [x for x in os.environ.get("MM_GENDERS", "m,f").split(",") if x]
    for gender in genders:
        fit = fit_of(gender, pattern.FITS[gender])
        for entry in wanted:
            make, look = piece_of(entry)
            g = HeartGarment(f"herz_{entry.replace('.', '_')}_{gender}", gender, look)
            make(g, fit)
            g.export()


if __name__ == "__main__":
    main()

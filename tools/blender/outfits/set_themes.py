"""Three more sets for every class, each with its own shapes and its own palette (game/content/set_colours.cpp):
kupfer - worker's gear: sand cloth, brown leather, square copper shoulders, gauge and hoses, docs/concept/set_kupfer.png
koenig - court dress: cream and gold, purple cloth, golden feather wings, gears, docs/concept/set_koenigsgold.png
nacht  - black steel: navy and teal cloth, silver edges, pointed steel shoulders, docs/concept/set_nachtstahl.png

Writes <theme>_<class>_{coat,trousers,boots,pauldrons}_{m,f}. Run: python -I set_themes.py [out_dir]
MM_PIECES=nacht.klinge.coat,... limits it."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import cast_badges as cast
import set_classes as classes
import set_heroine as heroine
import set_schuetze as pattern
from set_classes import LODS, TORSO, breastplate, cloth_strip, hexagon, skirt_binding, varied
from mm_garment import panel
from set_kit import FRONT, OUT, UP, Limb, SetGarment, Trunk, border, both, box, gem_plate, loft, merge, rim, unit

BELTS = {"belt": "LEATHER", "low_belt": "LEATHER", "sash": "LEATHER", "pouch": "LEATHER", "pouch_flap": "LEATHER"}
NO_TAILS = {"tail": None, "tail_trim": None, "embroidery": None, "apron": None, "apron_trim": None}
NO_COLLAR = {"collar": None, "collar_trim": None}
NO_BUCKLES = {"turned_cuff": None, "strap_high": None, "strap_low": None, "strap_buckle_high": None, "strap_buckle_low": None}


def gear(place, radius, teeth=10):
    point, (side, up, normal) = place
    outline = []
    for k in range(teeth):
        for step, r in ((0.0, 0.80), (0.22, 1.0), (0.50, 1.0), (0.72, 0.80)):
            a = (k + step) * 2 * math.pi / teeth
            outline.append(point + (math.cos(a) * side + math.sin(a) * up) * radius * r)
    return gem_plate(outline, normal, 0.010, 0.55)


def disc(place, radius, height, sides=16):
    point, (side, up, normal) = place
    a = np.arange(sides) * 2 * math.pi / sides
    return gem_plate(point + (np.cos(a)[:, None] * side + np.sin(a)[:, None] * up) * radius, normal, height, 0.82)


def tube_along(points, radius, sides=7):
    """A hose or cord through `points`."""
    p = np.asarray(points, float)
    ahead = np.gradient(p, axis=0)
    rings = []
    for at, direction in zip(p, ahead):
        d = unit(direction)
        side = unit(np.cross(d, UP if abs(d[1]) < 0.9 else FRONT))
        up = np.cross(side, d)
        a = np.arange(sides) * 2 * math.pi / sides
        rings.append(at + (np.cos(a)[:, None] * side + np.sin(a)[:, None] * up) * radius)
    middle = p.mean(axis=0)
    segments = [loft([r0, r1], lambda q, c=(a0 + a1) / 2, d=unit(a1 - a0): (q - c) - ((q - c) @ d)[:, None] * d) for r0, r1, a0, a1 in zip(rings, rings[1:], p, p[1:])]
    return merge(*segments)


def smooth_path(points, count):
    p = np.asarray(points, float)
    at = np.linspace(0, len(p) - 1, count)
    line = np.stack([np.interp(at, range(len(p)), p[:, k]) for k in range(3)], axis=1)
    for _ in range(3):
        line[1:-1] = (line[:-2] + 2 * line[1:-1] + line[2:]) / 4
    return line


def belt_gear(g, lod, fit, hips, radius=0.050):
    g.rigid(lod, "belt_gear", "TRIM", gear(hips.frame(fit.waist, 0.0, 0.050), radius), "pelvis", ("pelvis", "spine"), mirrored=False)
    if lod == 0:
        g.rigid(lod, "belt_stone", "GLOW", disc(hips.frame(fit.waist, 0.0, 0.062), radius * 0.36, 0.006, 8), "pelvis", ("pelvis", "spine"), mirrored=False)


def belt_vials(g, lod, fit, hips, angles):
    for k, angle in enumerate(angles):
        point, axes = hips.frame(fit.waist - 0.085, angle, 0.060)
        a = np.arange(8) * math.pi / 4
        glass = [point + np.outer(np.cos(a), axes[0]) * r + np.outer(np.sin(a), axes[2]) * r + axes[1] * h for r, h in ((0.012, -0.038), (0.014, -0.032), (0.014, 0.024))]
        g.rigid(lod, f"belt_vial{k}", "GLOW", loft(glass, lambda p, c=point: p - c, caps=(True, True)), "pelvis", ("pelvis",), mirrored=False)
        g.rigid(lod, f"belt_vial_cap{k}", "TRIM", box((point + axes[1] * 0.032 - axes[2] * 0.015, axes), (0.017, 0.011, 0.015), 0.2), "pelvis", ("pelvis",), mirrored=False)


def gauge(g, lod, chest, y, angle, ease):
    place = chest.frame(y, angle, ease)
    g.rigid(lod, "gauge", "TRIM", disc(place, 0.040, 0.016), "chest", TORSO, mirrored=False)
    point, axes = place
    g.rigid(lod, "gauge_face", "GLOW", disc((point + axes[2] * 0.017, axes), 0.026, 0.003), "chest", TORSO, mirrored=False)
    g.rigid(lod, "gauge_needle", "LEATHER", box((point + axes[2] * 0.021, (unit(axes[0] + axes[1]), unit(axes[1] - axes[0]), axes[2])), (0.003, 0.019, 0.002)), "chest", TORSO, mirrored=False)


def hoses(g, lod, chest):
    """Two hoses from the breastplate over the shoulders to the back."""
    points = [chest.point(1.30, 0.62, 0.045), chest.point(1.40, 0.66, 0.075), chest.point(1.46, 1.05, 0.060) + UP * 0.055, chest.point(1.44, 2.20, 0.055) + UP * 0.050, chest.point(1.34, 2.60, 0.055)]
    path = smooth_path(points, 18 if lod == 0 else 10)
    g.rigid(lod, "hose", "LEATHER", tube_along(path, 0.015), "chest", TORSO + ("shoulder",))
    if lod == 0:
        collars = [tube_along(path[k:k + 2], 0.0185) for k in range(1, 16, 3)]
        g.rigid(lod, "hose_rings", "TRIM", merge(*collars), "chest", TORSO + ("shoulder",))


def torn_strips(g, lod, name, slot, hips, top, strips, trim=None):
    """Hanging cloths with slanted, pointed ends. strips: [(from angle, to angle, tip at the first edge, tip at the last edge, ease)]"""
    for k, (a0, a1, y0, y1, ease) in enumerate(strips):
        middle = (top + min(y0, y1)) / 2
        lean = 0.35 * (y1 - y0)
        grid, cloth = hips.tail([(top, top, a0, a1, 0.028 + 0.3 * ease), (middle - lean / 2, middle + lean / 2, a0 - 0.02, a1 + 0.02, 0.045 + ease * 0.6), (y0, y1, a0 + 0.04, a1 - 0.04, 0.060 + ease)], 1 if a1 - a0 < 0.6 else 2)
        binding = skirt_binding(top, min(y0, y1))
        g.soft(lod, f"{name}{k}", slot, cloth, **binding)
        if trim and lod < 2:
            g.soft(lod, f"{name}_trim{k}", trim, merge(*[border(grid, edge, 0.013, hips.outward) for edge in ("first", "last", "bottom")]), **binding)


def shawl(g, lod, fit, slot, reach, torn=0.0, trim=None):
    """A short cape round the shoulders; `torn` cuts its hem into points."""
    cz = fit.neck.centre[1]
    sides = 48
    angles = np.arange(sides) * 2 * math.pi / sides
    ball = g.ref.joint("upperarm_l")
    rows = []
    for t in np.linspace(0.0, 1.0, 9):
        wide = 0.105 + (ball[0] + 0.075 - 0.105) * min(1.0, 1.5 * t) ** 0.85
        deep = 0.105 + 0.075 * min(1.0, 1.4 * t)
        drop = 0.010 + 0.055 * t + reach * max(t - 0.45, 0.0) / 0.55
        jag = torn * max(t - 0.7, 0.0) / 0.3 * np.abs(((angles * 14 / (2 * math.pi)) % 1.0) - 0.5) * 2.0
        fold = 0.008 * t * np.cos(angles * 11)
        rows.append(np.stack([(wide + fold) * np.sin(angles), fit.neck.top - drop + jag - 0.012 * np.cos(angles) * (1 - t), cz + (deep + fold) * np.cos(angles)], axis=1))
    centre = np.array([0.0, 0.0, cz])
    outward = lambda p: (p - centre) * np.array([1.0, 0.0, 1.0]) + UP * 0.05
    region = ("neck", "chest", "shoulder", "spine")
    binding = dict(anchor="chest", anchor_curve=[(0.0, 0.80), (2.5, 0.80)])
    inner = [centre + (row - centre) * np.array([0.955, 1.0, 0.955]) - np.array([0.0, 0.004, 0.0]) for row in rows]
    g.soft(lod, "shawl", slot, merge(loft(rows, outward), loft(inner, lambda p: -outward(p))), region, **binding)
    if trim and lod < 2:
        closed = [np.concatenate([row, row[:1]]) for row in rows]
        g.soft(lod, "shawl_trim", trim, border(closed, "bottom", 0.016, outward), region, **binding)


def pointed_plate(root, tip, width, normal, height):
    along = unit(tip - root)
    side = unit(np.cross(normal, along))
    length = np.linalg.norm(tip - root)
    outline = [root - side * width * 0.55, root + along * length * 0.32 - side * width, tip, root + along * length * 0.32 + side * width, root + side * width * 0.55]
    return gem_plate(outline, normal, height, 0.45)


def square_pauldrons(g, fit):
    """Two solid riveted copper blocks, one capping the shoulder and one hanging over the upper arm."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.78))
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    for lod in LODS:
        blocks, frames, rivets = [], [], []
        for lift, tilt, slide, half_w, half_h, depth in ((0.058, 1.05, 0.004, 0.104, 0.074, 0.062), (0.066, 0.22, -0.036, 0.096, 0.062, 0.052)):
            normal = np.array([math.cos(tilt), math.sin(tilt), 0.0])
            along = np.array([-math.sin(tilt), math.cos(tilt), 0.0])
            axes = (FRONT, along, normal)
            w, h, d = half_w * size, half_h * size, depth * size
            point = ball + (normal * lift + along * slide) * size
            blocks.append(box((point, axes), (w, h, d * 0.5), 0.14))
            face = point + normal * d
            bar = 0.010 * size
            frames += [box((face + along * s * (h * 0.86 - bar) - normal * 0.004, axes), (w * 0.88, bar, 0.006), 0.2) for s in (-1, 1)]
            frames += [box((face + FRONT * s * (w * 0.86 - bar) - normal * 0.004, axes), (bar, h * 0.88, 0.006), 0.2) for s in (-1, 1)]
            for side in (-1.0, 1.0):
                front_axes = (along, normal, FRONT * side)
                at = point + FRONT * side * w * 0.93 + normal * d * 0.12
                frames += [box((at, front_axes), (h * 0.94, 0.008 * size, 0.007), 0.2)]
                rivets += [box((at + along * k * h * 0.62 + normal * 0.026 * size + FRONT * side * 0.002, front_axes), (0.008 * size, 0.008 * size, 0.008), 0.4) for k in (-1, 1)]
            rivets += [box((face + FRONT * sx * w * 0.60 + along * sy * h * 0.52, axes), (0.008 * size, 0.008 * size, 0.005), 0.4) for sx in (-1, 1) for sy in (-1, 1)]
        g.rigid(lod, "blocks", "METAL", merge(*blocks), "upperarm", ("shoulder", "upperarm"))
        g.rigid(lod, "block_frames", "TRIM", merge(*frames), "upperarm", ("shoulder", "upperarm"))
        if lod == 0:
            g.rigid(lod, "rivets", "TRIM", merge(*rivets), "upperarm", ("shoulder", "upperarm"))


def winged_pauldrons(g, fit):
    """Golden lames with a fan of feathers sweeping outwards and a stone in the middle."""
    pattern.pauldrons(g, fit)
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    normal = unit(FRONT * 0.80 + UP * 0.55)
    for lod in LODS:
        feathers, underlay = [], []
        for layer, z in ((feathers, 0.074), (underlay, 0.030), (feathers, -0.070)):
            facing = normal if z > 0 else unit(-FRONT * 0.85 + UP * 0.45)
            for k, (lean, length) in enumerate(((0.60, 0.170), (0.36, 0.200), (0.12, 0.190), (-0.14, 0.160), (-0.42, 0.125))):
                if lod == 2 and k % 2:
                    continue
                root = ball + np.array([-0.030 + 0.012 * k, 0.088 - 0.021 * k, z]) * np.array([size, size, 0.85])
                direction = np.array([math.cos(lean), math.sin(lean), -0.10 * np.sign(z)])
                layer.append(pointed_plate(root, root + direction * length * size, (0.034 if layer is feathers else 0.040) * size, facing, 0.014))
        g.rigid(lod, "feathers", "METAL", merge(*feathers), "upperarm", ("shoulder", "upperarm"))
        g.rigid(lod, "feathers_gold", "TRIM", merge(*underlay), "upperarm", ("shoulder", "upperarm"))
        if lod == 0:
            place = (ball + np.array([-0.020, 0.062, 0.092]) * size, (unit(np.cross(UP, normal)), unit(np.cross(normal, OUT)), normal))
            g.rigid(lod, "shoulder_gear", "TRIM", gear(place, 0.034 * size), "upperarm", ("shoulder", "upperarm"))
            g.rigid(lod, "shoulder_stone", "GLOW", disc((place[0] + normal * 0.012, place[1]), 0.012 * size, 0.005, 8), "upperarm", ("shoulder", "upperarm"))


def ridge_plate(root, tip, width, up, thick, inset=0.0):
    """A roof-shaped plate running to a point: its ridge goes from root to tip, both slopes fall to the front and the back."""
    along = unit(tip - root)
    length = np.linalg.norm(tip - root)
    rows = []
    for t in (inset * 0.5, 0.16, 0.34, 0.62, 1.0 - inset):
        half = width * float(np.interp(t, (0.0, 0.34, 1.0), (0.72, 1.0, 0.03))) * (1.0 - inset)
        rows.append([root + along * length * t + FRONT * s * half - up * abs(s) * half * 0.62 for s in (-1.0, -0.5, 0.0, 0.5, 1.0)])
    middle = root + along * length * 0.4 - up * width
    return panel(rows, thick, lambda p: p - middle)


def spiked_pauldrons(g, fit):
    """Black lames under three stacked, roof-shaped steel plates that run out into points."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.90))
    ball = g.ref.joint("upperarm_l")
    size = fit.pauldron
    for lod in LODS:
        plates, edges = [], []
        for lean, lift, length, width in ((0.24, 0.122, 0.200, 0.098), (-0.14, 0.094, 0.190, 0.094), (-0.58, 0.056, 0.170, 0.046 if heroine.wears_open_cut(g) else 0.082)):
            direction = np.array([math.cos(lean), math.sin(lean), 0.0])
            up = np.array([-math.sin(lean), math.cos(lean), 0.0])
            root = ball + np.array([-0.045, lift, 0.0]) * size
            tip = root + direction * length * size
            edges.append(ridge_plate(root, tip, width * size, up, 0.008))
            plates.append(ridge_plate(root + up * 0.009, tip + up * 0.009, width * size, up, 0.008, 0.13))
        g.rigid(lod, "spike_edges", "TRIM", merge(*edges), "upperarm", ("shoulder", "upperarm"))
        g.rigid(lod, "spike_plates", "METAL", merge(*plates), "upperarm", ("shoulder", "upperarm"))


def trunks(g):
    return Trunk(g.ref, 1.0), heroine.chest_trunk(g)


def kupfer_schuetze(g, fit):
    pattern.coat(g, varied(fit, hem=0.70, slant=0.02, flare=1.0))
    hips, chest = trunks(g)
    for lod in LODS:
        classes.scarf(g, lod, fit)
        if lod < 2:
            belt_vials(g, lod, fit, hips, (0.70, 0.94, 1.18))


def kupfer_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, chest = trunks(g)
    for lod in (0, 1):
        gauge(g, lod, chest, 1.31, 0.30, 0.066)
        hoses(g, lod, chest)
        torn_strips(g, lod, "leather_apron", "LEATHER", hips, fit.waist - 0.02, [(-0.62, 0.62, 0.60, 0.60, 0.02)], "TRIM")


def kupfer_feldscher(g, fit):
    classes.feldscher_coat(g, varied(fit, hem=0.46, slant=0.02))
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH2", 0.035)
        classes.scarf(g, lod, fit)


def kupfer_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.105, torn=0.045)
        torn_strips(g, lod, "rags", "CLOTH", hips, fit.waist - 0.02, [(0.30, 1.05, 0.66, 0.46, 0.012), (1.20, 2.00, 0.62, 0.52, 0.018), (-1.15, -0.35, 0.58, 0.70, 0.012), (-2.10, -1.25, 0.50, 0.64, 0.018)])


def court_tails(g, lod, fit, hips, slot="CLOTH2"):
    """The longer second pair of tails under the coat, ending in points."""
    top = fit.waist - 0.02
    torn_strips(g, lod, "undertail", slot, hips, top, [(0.95, 1.95, fit.hem + 0.10, fit.hem - 0.13, -0.026), (-1.95, -0.95, fit.hem - 0.13, fit.hem + 0.10, -0.026),
                                                       (2.20, 4.08, fit.hem - 0.04, fit.hem - 0.04, -0.020)], "TRIM")


def koenig_schuetze(g, fit):
    pattern.coat(g, varied(fit, slant=0.09))
    hips, _ = trunks(g)
    for lod in LODS:
        court_tails(g, lod, fit, hips)
        if lod < 2:
            cast.on_belt(g, lod, fit, hips, "lion", ease=0.050)


def koenig_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        torn_strips(g, lod, "court_cloth", "CLOTH", hips, fit.waist - 0.02, [(0.34, 1.20, 0.62, 0.46, -0.024), (-1.20, -0.34, 0.46, 0.62, -0.024)], "TRIM")
        if lod < 2:
            cast.on_belt(g, lod, fit, hips, "lion", 0.115, 0.052)


def koenig_feldscher(g, fit):
    classes.feldscher_coat(g, varied(fit, hem=fit.hem - 0.06, slant=0.05))
    hips, _ = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH2", 0.090, trim="TRIM")
        if lod < 2:
            cast.on_belt(g, lod, fit, hips, "lion", ease=0.050)


def koenig_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        court_tails(g, lod, fit, hips)
        torn_strips(g, lod, "over_cloth", "CLOTH", hips, fit.waist - 0.02, [(0.36, 1.10, 0.74, 0.56, 0.040), (-1.10, -0.36, 0.56, 0.74, 0.040)], "TRIM")
        if lod < 2:
            cast.on_belt(g, lod, fit, hips, "lion", ease=0.050)


def nacht_tabard(g, lod, fit, hips):
    top = fit.waist - 0.02
    torn_strips(g, lod, "tabard_teal", "CLOTH2", hips, top, [(-0.34, -0.02, 0.62, 0.54, 0.018), (0.02, 0.34, 0.54, 0.62, 0.018)])


def nacht_schuetze(g, fit):
    pattern.coat(g, varied(fit, collar_top=fit.collar_top * 1.35, slant=0.06, flare=1.35))
    hips, _ = trunks(g)
    for lod in LODS:
        nacht_tabard(g, lod, fit, hips)
        cast.on_belt(g, lod, fit, hips, "skull", 0.080)
        if lod < 2:
            belt_vials(g, lod, fit, hips, (-0.72, -0.52, 0.72, 0.96, 1.20))


def nacht_bollwerk(g, fit):
    classes.bollwerk_plate(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        cast.on_belt(g, lod, fit, hips, "skull", 0.100)
        torn_strips(g, lod, "long_cloth", "CLOTH", hips, fit.waist - 0.02, [(0.30, 0.92, 0.46, 0.38, -0.022), (-0.92, -0.30, 0.38, 0.46, -0.022)], "TRIM")
        torn_strips(g, lod, "side_cloth", "CLOTH2", hips, fit.waist - 0.02, [(1.00, 2.00, 0.42, 0.34, -0.022), (-2.00, -1.00, 0.34, 0.42, -0.022)])


def nacht_feldscher(g, fit):
    classes.feldscher_coat(g, varied(fit, hem=fit.hem - 0.10, slant=0.06, flare=1.2))
    hips, _ = trunks(g)
    for lod in LODS:
        shawl(g, lod, fit, "CLOTH", 0.100, trim="TRIM")
        if lod < 2:
            belt_vials(g, lod, fit, hips, (-0.72, -0.50))


def nacht_klinge(g, fit):
    classes.klinge_jacket(g, fit)
    hips, _ = trunks(g)
    for lod in LODS:
        nacht_tabard(g, lod, fit, hips)
        cast.on_belt(g, lod, fit, hips, "skull", 0.080)
        torn_strips(g, lod, "dark_rags", "CLOTH", hips, fit.waist - 0.02, [(0.40, 1.20, 0.60, 0.40, 0.022), (1.30, 2.20, 0.44, 0.34, 0.026), (-1.20, -0.40, 0.40, 0.60, 0.022), (-2.20, -1.30, 0.34, 0.44, 0.026)])


def copper_boots(g, fit):
    """Work boots under a patinated shin plate, with a thick fur roll below the knee."""
    classes.plated_boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in LODS:
        g.soft(lod, "fur", "CLOTH", both(shin.tube([(0.10, 0.022), (0.11, 0.046), (0.15, 0.058), (0.20, 0.056), (0.23, 0.040), (0.24, 0.018)])), ("shin",))


def pointed_greaves(g, fit):
    """Steel boots whose shin plate rises to a point over the knee."""
    classes.plated_boots(g, fit)
    shin = Limb(g.ref, "shin_l", "foot_l")
    for lod in (0, 1):
        base, (side, _, normal) = shin.frame(0.30, 0.0, 0.046)
        g.rigid(lod, "shin_point", "METAL", pointed_plate(base - UP * 0.070, base + UP * 0.120 + normal * 0.012, 0.046, normal, 0.018), "shin")


JACKET = {**BELTS, **NO_COLLAR, "apron": None, "apron_trim": None}
KLINGE = {**classes.SETS["klinge"]["coat"][1], "skirt": None, "skirt_trim": None, "belt": "LEATHER", "low_belt": "LEATHER"}
FELDSCHER = classes.SETS["feldscher"]["coat"][1]
PLATE = {"collar": "METAL", "mail": "LEATHER"}
LEGS = {"thigh_strap": "LEATHER", "knee_strap": "LEATHER"}
COPPER_SHOULDERS = {"lames": "LEATHER", "rims": None, "inlay": None, "inlay_rim": None}
SILVER_SHOULDERS = {"lames": "METAL", "inlay": "CLOTH2"}
GOLD_SHOULDERS = {"lames": "METAL", "inlay": "CLOTH2"}
STEEL_BOOTS = {**NO_BUCKLES, "toe_cap": "METAL"}
COPPER_BOOTS = {"turned_cuff": None, "strap_high": None, "strap_buckle_high": None, "strap_low": None, "strap_buckle_low": None, "toe_cap": "LEATHER"}

COATS = {
    "kupfer": {
        "schuetze": (kupfer_schuetze, {**JACKET, "upper_sleeve": "CLOTH", "sleeve": "CLOTH", "sleeve_band_high": "CLOTH", "sleeve_band_low": "CLOTH", "plastron": "CLOTH", "tail": "LEATHER", "embroidery": None,
                                       "bracer": "METAL"}),
        "bollwerk": (kupfer_bollwerk, {**PLATE, "cape": None, "cape_trim": None, "crest": None, "crest_stone": None, "tabard": None, "tabard_trim": None, "collar": "LEATHER"}),
        "feldscher": (kupfer_feldscher, {**FELDSCHER, **NO_COLLAR, "lapel": "LEATHER", "tail_trim": "LEATHER", "embroidery": None, "tabard": "LEATHER", "sleeve_band_high": "LEATHER", "bracer": None, "bracer_rim": None}),
        "klinge": (kupfer_klinge, {**KLINGE, "scarf": "CLOTH", "scarf_end": None, "loin_front": "LEATHER", "loin_back": "CLOTH", "loin_front_trim": None, "loin_back_trim": None, "bracer": "METAL"}),
    },
    "koenig": {
        "schuetze": (koenig_schuetze, {**BELTS, "coat": "CLOTH", "upper_sleeve": "CLOTH2", "sleeve": "CLOTH", "sleeve_band_high": "TRIM", "sleeve_band_low": None, "plastron": "CLOTH2", "lapel": "CLOTH", "collar": "CLOTH2",
                                       "apron": "CLOTH2", "bracer": "METAL", "sash": None, "sash_buckle": None}),
        "bollwerk": (koenig_bollwerk, {**PLATE, "tabard": "CLOTH2", "cape": "CLOTH2"}),
        "feldscher": (koenig_feldscher, {**FELDSCHER, "tail_trim": "TRIM", "bracer": "METAL", "sash": None, "sash_buckle": None}),
        "klinge": (koenig_klinge, {**KLINGE, "coat": "CLOTH", "upper_sleeve": "CLOTH2", "bracer": "METAL", "plastron": "CLOTH2"}),
    },
    "nacht": {
        "schuetze": (nacht_schuetze, {**BELTS, "coat": "CLOTH", "upper_sleeve": "CLOTH", "sleeve": "LEATHER", "sleeve_band_high": None, "sleeve_band_low": None, "plastron": "LEATHER", "lapel": "CLOTH", "apron": None, "apron_trim": None,
                                      "bracer": "METAL", "sash": "CLOTH2"}),
        "bollwerk": (nacht_bollwerk, {**PLATE, "cape": None, "cape_trim": None, "crest_stone": "METAL"}),
        "feldscher": (nacht_feldscher, {**FELDSCHER, "tail_trim": "TRIM", "coat": "LEATHER", "sleeve": "LEATHER", "sleeve_band_high": None, "lapel": "CLOTH", **NO_COLLAR, "bracer": "METAL"}),
        "klinge": (nacht_klinge, {**KLINGE, "scarf": "CLOTH", "scarf_end": "CLOTH", "loin_front": None, "loin_front_trim": None, "loin_back": "CLOTH", "loin_back_trim": None, "upper_sleeve": "LEATHER", "plastron": "LEATHER", "bracer": "METAL"}),
    },
}
SHOULDERS = {"kupfer": (square_pauldrons, COPPER_SHOULDERS), "koenig": (winged_pauldrons, GOLD_SHOULDERS), "nacht": (spiked_pauldrons, SILVER_SHOULDERS)}
"""Casting, size, angle to the top, forwards."""
SHOULDER_BADGES = {("koenig", "bollwerk"): ("lion", 0.180, 0.36, 0.75), ("nacht", "bollwerk"): ("skull", 0.140, 0.24, 0.90)}
SHOULDER_SIZE = {"schuetze": 0.90, "bollwerk": 1.22, "feldscher": 0.82, "klinge": 0.86}
BOOTS = {"kupfer": (copper_boots, COPPER_BOOTS), "koenig": (classes.plated_boots, {**STEEL_BOOTS, "foot": "METAL", "shaft": "METAL"}), "nacht": (pointed_greaves, {**STEEL_BOOTS, "foot": "METAL", "shaft": "METAL"})}


def piece_of(theme, cls, piece, fit):
    if piece == "coat":
        return (*COATS[theme][cls], fit)
    if piece == "pauldrons":
        make, look = SHOULDERS[theme]
        if (theme, cls) in SHOULDER_BADGES:
            make = cast.with_badge(make, *SHOULDER_BADGES[theme, cls])
        return make, look, varied(fit, pauldron=fit.pauldron * SHOULDER_SIZE[cls])
    if piece == "boots":
        return (*BOOTS[theme], fit)
    knee = {"knee": "METAL"}
    if cls == "bollwerk":
        return classes.bollwerk_greaves, {**LEGS, **knee, "thigh_strap": None, "thigh_buckle": None}, fit
    return pattern.trousers, {**LEGS, **knee}, fit


def main():
    pieces = ("coat", "trousers", "boots", "pauldrons")
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{t}.{c}.{p}" for t in COATS for c in COATS[t] for p in pieces]
    for gender, fit in pattern.FITS.items():
        for entry in wanted:
            theme, cls, piece = entry.split(".")
            make, look, sized = piece_of(theme, cls, piece, fit)
            g = SetGarment(f"{theme}_{cls}_{piece}_{gender}", gender, look)
            make(g, sized)
            g.export()


if __name__ == "__main__":
    main()

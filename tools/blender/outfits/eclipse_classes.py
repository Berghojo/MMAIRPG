"""Finsternis, a dark Japanese legend for each class; the shared parts are in eclipse.py.
bollwerk  - the oni general: a lacquered cuirass, great shoulder boards, a shrine rope as belt
schuetze  - the tengu hunter: a long sleeveless coat, raven feathers on the shoulders, burning cartridges
feldscher - the shrine priest: a folded robe with stiff shoulder wings, prayer beads, paper seals; hers with wide loose sleeves
klinge    - the shinobi: scales, a torn scarf, everything lopsided
Women wear an armoured top, an obi and open legs with thigh belts; men are closed up and show only their tattooed arms."""
import math
from types import SimpleNamespace

import numpy as np

import set_classes as classes
import set_heroine as heroine
import set_herzbrecher as herz
import set_ronin as ronin
import set_schuetze as pattern
from eclipse import (NEAR, Cut, armoured_top, bead, black_sun, choker, crossed_collar, half_gloves, halter, hip_lines, neckline, obi, on_thigh, open_legs, paper, ray_blades, sash_across,
                     shoulder_boards, talisman, tattoo, tied_guards, twisted_rope, vest, waist_belts, womans)
from mm_garment import panel
from relic_kit import TORSO, diamond, wide_sleeve
from set_classes import LODS, skirt_binding, varied
from set_kit import UP, Limb, Trunk, border, both, merge, refined, rim
from set_themes import pointed_plate, torn_strips, trunks, tube_along

SKIRT = ("pelvis", "spine", "thigh")
WAIST = ("pelvis", "spine")


def left(g):
    return Limb(g.ref, "forearm_l", "hand_l"), Limb(g.ref, "thigh_l", "shin_l"), Limb(g.ref, "shin_l", "foot_l")


def knee_blade(g, lod, high, low, half, size):
    point, (side, up, normal) = left(g)[2].frame(0.0, 0.0, 0.044 if womans(g) else 0.056)
    g.rigid(lod, "knee_blade", "METAL", merge(pointed_plate(point - UP * 0.010, point + UP * high * size, half * size, normal, 0.018), pointed_plate(point + UP * 0.012, point - UP * low * size, half * size * 0.95, normal, 0.018)), "shin", ("shin", "thigh"))
    g.rigid(lod, "knee_ember", "GLOW", diamond((point + normal * 0.017, (side, up, normal)), 0.008 * size, 0.022 * size, 0.007), "shin", ("shin", "thigh"))


def shin_ember(g, lod, ease=0.062):
    g.rigid(lod, "shin_ember", "GLOW", tube_along([left(g)[2].frame(t, 0.0, ease - 0.016 * t)[0] for t in (0.40, 0.58, 0.78)], 0.0042, 5), "shin")


def lacquered_skirt(g, lod, fit, hips, plates, rows, ease=0.034):
    """Hanging rows of lacquer over the hips. plates: [(first angle, last angle, hem)] on the left, mirrored."""
    top = fit.waist - 0.045
    for k, (a0, a1, hem) in enumerate(plates):
        heights = np.linspace(top, hem, rows + 1)
        grids = [ronin.hanging_lame(hips, top, y0, y1 - 0.012, a0 - 0.01 * j, a1 + 0.01 * j, ease + 0.007 * j) for j, (y0, y1) in enumerate(zip(heights, heights[1:]))]
        ronin.lacquer(g, lod, f"kusazuri{k}", grids, hips, mirrored=True, **skirt_binding(top, hem))


def paper_row(g, lod, trunk, places, half, length):
    if lod < 2:
        g.soft(lod, "papers", "CLOTH2", merge(*[paper(trunk.frame(y, a, ease), half, length) for a, y, ease in places]), **skirt_binding(places[0][1], places[0][1] - length))


# ---- Bollwerk: the oni general

ONI_CUT = Cut([[(0.30, 1.325), (0.42, 1.285), (0.30, 1.245)], [(0.95, 1.335), (0.95, 1.245)], [(1.62, 1.320), (1.62, 1.245)], [(2.40, 1.300), (2.40, 1.245)], [(0.14, 1.262), (0.70, 1.268), (1.30, 1.262)]],
              [[(0.60, 1.350), (0.52, 1.322), (0.68, 1.300), (0.60, 1.280)]], hem=lambda p: 1.226 - 0.030 * np.maximum(1.0 - np.abs(p[:, 0]) / 0.09, 0.0) * (p[:, 2] > 0.05))
WAVES = [[(a, t), (a + 0.35, t - 0.055), (a + 0.80, t - 0.020), (a + 0.86, t + 0.045), (a + 0.55, t + 0.060)] for a, t in ((-0.2, 0.48), (0.85, 0.44), (1.9, 0.47), (2.9, 0.52))]
WAVES += [[(a, t), (a + 0.35, t - 0.055), (a + 0.80, t - 0.020), (a + 0.86, t + 0.045), (a + 0.55, t + 0.060)] for a, t in ((-0.7, 0.66), (0.35, 0.63), (1.4, 0.64), (2.4, 0.69))]
WAVES += [[(-0.4, 0.80), (0.6, 0.78), (1.6, 0.80), (2.8, 0.79)], [(-0.4, 0.86), (0.6, 0.84), (1.6, 0.86), (2.8, 0.85)]]


def oni_coat(g, fit):
    if womans(g):
        return oni_heroine(g, fit)
    vest(g, fit, "LEATHER")
    half_gloves(g)
    tied_guards(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        ronin.cuirass(g, lod, fit, chest)
        classes.gorget(g, lod, chest)
        lacquered_skirt(g, lod, fit, hips, ((0.06, 0.72, 0.70), (0.84, 1.52, 0.67), (1.66, 2.34, 0.66), (2.46, 3.08, 0.69)), 5, 0.052)
        torn_strips(g, lod, "loin_cloth", "CLOTH2", hips, fit.waist - 0.03, [(-0.24, 0.24, 0.46, 0.46, 0.056)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH", 0.080, bow=0)
        g.soft(lod, "rope", "TRIM", twisted_rope(hips, lambda a: fit.waist - 0.012 - 0.018 * math.cos(a), 0.062, 0.020), WAIST)
        paper_row(g, lod, hips, [(a, fit.waist - 0.040, 0.082) for a in (-0.78, 0.78, 2.3, -2.3)], 0.017, 0.150)
        black_sun(g, lod, "breast_sun", chest.frame(1.315, 0.0, 0.066), 0.062, "chest", TORSO)
        black_sun(g, lod, "belt_sun", hips.frame(fit.waist - 0.02, 0.0, 0.088), 0.046, "pelvis", WAIST)
        tattoo(g, lod, WAVES)


def oni_heroine(g, fit):
    armoured_top(g, "METAL", ONI_CUT)
    heroine.long_gloves(g)
    tied_guards(g, fit)
    hips = Trunk(g.ref, 1.0)
    for lod in LODS:
        choker(g, lod)
        halter(g, lod, 0.034)
        waist_belts(g, lod, [(1.172, 0.0)], 0.022)
        lacquered_skirt(g, lod, fit, hips, ((0.92, 1.50, 0.815), (1.58, 2.30, 0.775)), 3, 0.026)
        torn_strips(g, lod, "loin_cloth", "CLOTH2", hips, fit.waist - 0.03, [(-0.27, 0.27, 0.50, 0.50, 0.014)], "TRIM")
        torn_strips(g, lod, "back_cloth", "CLOTH", hips, fit.waist - 0.03, [(2.45, 3.13, 0.48, 0.40, 0.020), (-3.13, -2.45, 0.40, 0.48, 0.020)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH", 0.070, bow=0)
        g.soft(lod, "rope", "TRIM", twisted_rope(hips, lambda a: fit.waist - 0.006 - 0.022 * math.cos(a), 0.044, 0.016), WAIST)
        paper_row(g, lod, hips, [(a, fit.waist - 0.034, 0.060) for a in (-0.60, 0.60)], 0.013, 0.120)
        black_sun(g, lod, "belt_sun", hips.frame(fit.waist - 0.02, 0.0, 0.064), 0.038, "pelvis", WAIST)
        if lod < 2:
            heroine.arm_rings(g, lod)


def oni_legs(g, fit):
    hips = Trunk(g.ref, 1.0)
    _, thigh, _ = left(g)
    if womans(g):
        open_legs(g, fit, (0.66, 0.66), ((0.30, 0.0), (0.42, 0.0)))
    else:
        ronin.trousers(g, fit)
    for lod in LODS:
        if womans(g):
            hip_lines(g, lod, (0.75, 1.75), 0.30)
        else:
            rows = [(t, t + 0.135, 0.030 + 0.007 * k) for k, t in enumerate((0.42, 0.55, 0.68))]
            lames = [[(t0, ease, -0.85, 1.75), (t1, ease + 0.012, -0.90, 1.80)] for t0, t1, ease in rows]
            g.rigid(lod, "haidate", "METAL", merge(*[thigh.plate(s, 0.008, 0.006) for s in lames]), "thigh")
            if lod < 2:
                g.rigid(lod, "haidate_edges", "TRIM", merge(*[border(thigh.plate_grid(s, 0.006), "bottom", 0.009, thigh.outward) for s in lames]), "thigh")
    for lod in NEAR:
        knee_blade(g, lod, 0.125, 0.105, 0.046, 0.80 if womans(g) else 1.0)


def oni_boots(g, fit):
    ronin.boots(g, fit)
    shin = left(g)[2]
    for lod in NEAR:
        shin_ember(g, lod)
        stations = [(0.10, 0.050, 0.8, 2.3), (0.30, 0.054, 0.7, 2.5), (0.62, 0.042, 0.9, 2.3)]
        g.rigid(lod, "greave_wings", "METAL", shin.plate(stations, 0.010, 0.010), "shin")
        g.rigid(lod, "greave_wing_rims", "TRIM", rim(shin.plate_grid(stations, 0.010), 0.011, shin.outward), "shin")


def oni_shoulders(g, fit):
    """Great square boards in five rows, a blunt ray over the top edge."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.80))
    size = fit.pauldron
    for lod in LODS:
        shoulder_boards(g, lod, "sode", [(-0.20 + 0.135 * k, -0.045 + 0.135 * k, 0.108 + 0.007 * k) for k in range(5)], 0.135, size * (0.80 if womans(g) else 0.92))
        ray_blades(g, lod, "crest", ((0.92, 0.104, 0.190, 0.060, 0.0), (0.50, 0.104, 0.185, 0.074, 0.0)), size * 0.95)


# ---- Schuetze: the tengu hunter

TENGU_CUT = Cut([[(0.62, 1.325), (0.50, 1.280), (0.34, 1.240)], [(1.10, 1.330), (0.98, 1.245)], [(1.62, 1.320), (1.62, 1.245)], [(2.30, 1.300), (2.40, 1.240)]],
                [[(0.72, 1.300), (0.90, 1.275), (1.08, 1.292), (1.26, 1.268)]], hem=lambda p: 1.232 + 0.030 * np.exp(-(p[:, 0] / 0.05) ** 2) * (p[:, 2] > 0.05), lacing=(1.258, 1.312, 4, 0.20))
PLUMES = []
for start, reach in ((-0.5, 0.0), (0.7, 0.03), (1.9, 0.0), (3.0, 0.04)):
    PLUMES += [[(start, 0.34 + reach), (start + 0.30, 0.50 + reach), (start + 0.42, 0.68 + reach), (start + 0.30, 0.88 + reach)]]
    PLUMES += [[(start + 0.30 + 0.05 * k, 0.50 + reach + 0.10 * k), (start + 0.62 + 0.05 * k, 0.46 + reach + 0.10 * k), (start + 0.80, 0.50 + reach + 0.10 * k)] for k in range(3)]
    PLUMES += [[(start + 0.28 + 0.05 * k, 0.54 + reach + 0.10 * k), (start + 0.02, 0.52 + reach + 0.10 * k), (start - 0.12, 0.58 + reach + 0.10 * k)] for k in range(3)]


def burning_cartridges(g, lod, trunk, path, ease, region):
    if lod == 2:
        return
    shells, caps = [], []
    for a, y in path:
        point, (_, along, _) = trunk.frame(y, a, ease)
        shells.append(tube_along([point - along * 0.020, point + along * 0.018], 0.0072, 6))
        caps.append(tube_along([point + along * 0.016, point + along * 0.028], 0.0078, 6))
    g.soft(lod, "cartridges", "GLOW", merge(*shells), region)
    g.soft(lod, "cartridge_caps", "TRIM", merge(*caps), region)


def tengu_coat(g, fit):
    if womans(g):
        return tengu_heroine(g, fit)
    vest(g, fit, "LEATHER")
    half_gloves(g)
    tied_guards(g, fit, slim=True)
    hips, chest = trunks(g)
    tails = varied(fit, hem=fit.hem - 0.10, slant=-0.10, flare=fit.flare * 1.15)
    for lod in LODS:
        pattern.tails(g, lod, tails, hips, 0.62)
        crossed_collar(g, lod, chest, fit.waist + 0.03)
        rows = [(1.385, 1.325, 0.72, 0.86), (1.325, 1.262, 0.90, 1.05), (1.262, 1.200, 1.05, 1.15)]
        ronin.lacquer(g, lod, "breast", [ronin.lame(chest, top, bottom - 0.012, -(a + b) / 2, (a + b) / 2, 0.042) for top, bottom, a, b in rows], chest, TORSO)
        ronin.lacquer(g, lod, "backplate", [ronin.lame(chest, top, bottom - 0.012, math.pi - (a + b) / 2, math.pi + (a + b) / 2, 0.026) for top, bottom, a, b in rows], chest, TORSO)
        path = sash_across(g, lod, "cartridge_belt", "LEATHER", chest, [(-1.05, 1.405), (-0.62, 1.340), (-0.15, 1.262), (0.35, 1.185), (0.80, 1.120), (1.15, 1.080)], 0.022, 0.066)
        burning_cartridges(g, lod, chest, path[1:-1], 0.080, TORSO)
        torn_strips(g, lod, "robe_front", "CLOTH2", hips, fit.waist - 0.03, [(0.05, 0.62, 0.58, 0.44, -0.002), (-0.62, -0.05, 0.52, 0.66, -0.006)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH", 0.090, bow=0)
        black_sun(g, lod, "belt_sun", hips.frame(fit.waist + 0.036, 0.0, 0.046), 0.046, "pelvis", WAIST)
        tattoo(g, lod, PLUMES)


def tengu_heroine(g, fit):
    armoured_top(g, "LEATHER", TENGU_CUT)
    heroine.long_gloves(g)
    tied_guards(g, fit, slim=True)
    hips = Trunk(g.ref, 1.0)
    tails = varied(fit, hem=fit.hem - 0.14, slant=-0.10, flare=fit.flare * 1.10)
    for lod in LODS:
        choker(g, lod)
        halter(g, lod)
        waist_belts(g, lod, [(1.180, 0.10), (1.150, -0.10)])
        pattern.tails(g, lod, tails, hips, 1.35)
        obi(g, lod, fit, hips, "CLOTH2", 0.064, bow=0.75)
        g.soft(lod, "low_belt", "CLOTH2", hips.band(lambda a: fit.waist - 0.092 - fit.belt_drop * math.sin(a), 0.044, 0.014), WAIST, region_y=(0.86, 1.1), anchor="pelvis", anchor_curve=[(0.0, 0.8), (2.0, 0.8)])
        burning_cartridges(g, lod, hips, [(a, fit.waist - 0.092 - fit.belt_drop * math.sin(a)) for a in np.linspace(-1.70, -0.62, 9)], 0.026, WAIST)
        tattoo(g, lod, PLUMES, sides="right")


def tengu_legs(g, fit):
    hips = Trunk(g.ref, 1.0)
    if womans(g):
        open_legs(g, fit, (0.60, 0.60), ((0.24, 0.010), (0.34, -0.010)))
        for lod in LODS:
            hip_lines(g, lod, (0.62, 1.35), 0.24)
    else:
        ronin.trousers(g, fit)
        _, thigh, _ = left(g)
        for lod in NEAR:
            g.soft(lod, "thigh_belts", "LEATHER", both(merge(*[thigh.band(t, 0.026, 0.026, 0.008) for t in (0.34, 0.44)])), ("thigh",))
    for lod in NEAR:
        knee_blade(g, lod, 0.120, 0.070, 0.038, 0.85 if womans(g) else 1.0)


def tengu_boots(g, fit):
    """Tall boots with claws of raven steel at the heel."""
    ronin.boots(g, fit)
    shin = left(g)[2]
    for lod in NEAR:
        shin_ember(g, lod)
        heel, (side, _, back) = shin.frame(0.90, math.pi, 0.030)
        g.rigid(lod, "spur", "TRIM", merge(*[pointed_plate(heel, heel + back * 0.075 * math.cos(a) + UP * 0.075 * math.sin(a), 0.011, side, 0.005) for a in (-0.35, 0.25, 0.85)]), "shin")


def tengu_shoulders(g, fit):
    herz.feather_shoulder(g, varied(fit, pauldron=fit.pauldron * (1.18 if womans(g) else 1.34)), strap=False)


# ---- Feldscher: the shrine priest

SHRINE_CUT = Cut([[(0.10, 1.262), (0.40, 1.310), (0.70, 1.368)], [(0.18, 1.246), (0.60, 1.290), (0.98, 1.352)], [(1.62, 1.320), (1.62, 1.245)], [(2.40, 1.300), (2.44, 1.245)]],
                 [[(0.80, 1.262), (1.00, 1.278), (1.20, 1.262), (1.40, 1.276)]])
LOTUS = [[(-0.6, t), (0.8, t + 0.012), (2.2, t), (3.6, t + 0.012)] for t in (0.40, 0.46, 0.88)]
for middle in (0.35, 1.57, 2.80):
    for lean in (-0.42, -0.20, 0.0, 0.20, 0.42):
        LOTUS += [[(middle + lean * 0.3, 0.80), (middle + lean * 1.3 + 0.09, 0.69), (middle + lean * 1.1, 0.56 + 0.10 * abs(lean))], [(middle + lean * 0.3, 0.80), (middle + lean * 1.3 - 0.09, 0.69), (middle + lean * 1.1, 0.56 + 0.10 * abs(lean))]]


def prayer_beads(g, lod, chest, ease, drop):
    """A long chain of heavy beads round neck and breast, every fifth one burning."""
    if lod == 2:
        return
    path = refined([(-0.95, 1.468), (-0.78, 1.420), (-0.52, drop + 0.075), (-0.22, drop + 0.012), (0.0, drop), (0.22, drop + 0.012), (0.52, drop + 0.075), (0.78, 1.420), (0.95, 1.468)], 3)
    dark, bright = [], []
    for k, (a, y) in enumerate(path):
        (bright if k % 5 == 2 else dark).append(bead(chest.point(y, a, ease), 0.0135 if k != len(path) // 2 else 0.021))
    region = TORSO + ("shoulder", "neck")
    g.soft(lod, "beads", "TRIM", merge(*dark), region)
    g.soft(lod, "burning_beads", "GLOW", merge(*bright), region)


def shrine_coat(g, fit):
    if womans(g):
        return shrine_heroine(g, fit)
    vest(g, fit)
    half_gloves(g)
    tied_guards(g, fit)
    hips, chest = trunks(g)
    for lod in LODS:
        crossed_collar(g, lod, chest, fit.waist + 0.03)
        side = [(1.440, 0.46, 0.86, 0.036), (1.320, 0.44, 0.92, 0.040), (1.200, 0.40, 0.90, 0.040), (1.080, 0.36, 0.86, 0.040)]
        stole = [[chest.point(y, a, ease) for a in np.linspace(a0, a1, 7)] for y, a0, a1, ease in refined(side, 4)]
        g.soft(lod, "stole", "METAL", both(panel(stole, 0.008, chest.outward)), TORSO + ("shoulder",))
        if lod < 2:
            g.soft(lod, "stole_rim", "TRIM", both(rim(stole, 0.010, chest.outward)), TORSO + ("shoulder",))
        prayer_beads(g, lod, chest, 0.066, 1.165)
        torn_strips(g, lod, "robe", "CLOTH", hips, fit.waist - 0.03, [(0.30, 1.55, 0.36, 0.30, 0.018), (1.50, 3.10, 0.28, 0.34, 0.024), (-1.55, -0.30, 0.30, 0.36, 0.018), (-3.10, -1.50, 0.34, 0.28, 0.024)], "TRIM")
        torn_strips(g, lod, "long_stole", "CLOTH2", hips, fit.waist - 0.02, [(-0.36, 0.36, 0.34, 0.34, 0.034)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH2", 0.100, bow=0)
        g.soft(lod, "rope", "TRIM", twisted_rope(hips, lambda a: fit.waist + 0.040, 0.050, 0.017), WAIST)
        paper_row(g, lod, hips, [(a, fit.waist + 0.020, 0.074) for a in (-1.10, 1.10, 2.4, -2.4)], 0.018, 0.180)
        for k, (y, half) in enumerate(((0.80, 0.044), (0.62, 0.036))):
            talisman(g, lod, f"seal{k}", hips.frame(y, 0.0, 0.112 + 0.012 * k), half, half * 1.9, "pelvis", SKIRT)
        black_sun(g, lod, "belt_sun", hips.frame(fit.waist + 0.040, 0.0, 0.070), 0.050, "pelvis", WAIST)
        tattoo(g, lod, LOTUS)


def shrine_heroine(g, fit):
    armoured_top(g, "CLOTH2", SHRINE_CUT)
    heroine.long_gloves(g)
    hips, chest = Trunk(g.ref, 1.0), Trunk(g.ref, 1.25, TORSO)
    fore = left(g)[0]
    for lod in LODS:
        choker(g, lod)
        halter(g, lod, 0.022)
        waist_belts(g, lod, [(1.170, 0.0)], 0.014)
        wide_sleeve(g, lod, fore)
        torn_strips(g, lod, "side_robe", "CLOTH", hips, fit.waist - 0.03, [(1.15, 2.05, 0.34, 0.24, 0.020), (2.00, 3.10, 0.24, 0.30, 0.028), (-2.05, -1.15, 0.24, 0.34, 0.020), (-3.10, -2.00, 0.30, 0.24, 0.028)], "TRIM")
        torn_strips(g, lod, "long_stole", "CLOTH2", hips, fit.waist - 0.02, [(-0.25, 0.25, 0.40, 0.40, 0.016)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH2", 0.086, bow=1.10)
        paper_row(g, lod, hips, [(a, fit.waist - 0.004, 0.044) for a in (-0.72, 0.72)], 0.014, 0.150)
        talisman(g, lod, "seal", hips.frame(0.76, 0.0, 0.078), 0.032, 0.062, "pelvis", SKIRT)
        prayer_beads(g, lod, chest, 0.024, 1.330)
        if lod < 2:
            g.soft(lod, "sleeve_clasp", "TRIM", both(fore.band(0.03, 0.020, 0.022)), ("forearm", "upperarm"))


def shrine_legs(g, fit):
    hips = Trunk(g.ref, 1.0)
    if womans(g):
        open_legs(g, fit, (0.54, 0.54), ((0.32, 0.0),))
        for lod in LODS:
            hip_lines(g, lod, (0.70, 1.20), 0.32)
            tattoo(g, lod, [[(a, t - 0.05) for a, t in line] for line in LOTUS[3:13]], ("thigh",), on_thigh(g), "left")
    else:
        ronin.trousers(g, fit)
    for lod in NEAR:
        knee_blade(g, lod, 0.085, 0.100, 0.034, 0.80 if womans(g) else 0.95)


def shrine_boots(g, fit):
    """Quiet boots: three narrow lames over the shin, fire between them."""
    pattern.boots(g, fit)
    shin = left(g)[2]
    for lod in NEAR:
        lames = [[(t - 0.10, 0.040, -1.15, 1.15), (t, 0.046, -1.25, 1.25), (t + 0.11, 0.036, -1.10, 1.10)] for t in (0.32, 0.51, 0.70)]
        g.rigid(lod, "shin_lames", "METAL", merge(*[shin.plate(s, 0.008, 0.012) for s in lames]), "shin")
        g.rigid(lod, "shin_lame_edges", "TRIM", merge(*[border(shin.plate_grid(s, 0.012), "bottom", 0.009, shin.outward) for s in lames]), "shin")
        g.rigid(lod, "shin_glow", "GLOW", merge(*[shin.plate([(t, 0.038, -1.0, 1.0), (t + 0.016, 0.038, -1.0, 1.0)], 0.004, 0.010) for t in (0.415, 0.605)]), "shin")


def shrine_shoulders(g, fit):
    """Stiff cloth wings like those of a court robe, paper seals hanging from their edge."""
    pattern.pauldrons(g, varied(fit, pauldron=fit.pauldron * 0.86))
    size, ball = fit.pauldron, g.ref.joint("upperarm_l")
    for lod in LODS:
        ray_blades(g, lod, "wing", ((0.20, 0.128, 0.300, 0.150, 0.0), (-0.16, 0.108, 0.250, 0.135, 0.0)), size, slot="CLOTH")
        if lod < 2:
            papers = [paper((ball + np.array([0.075, 0.075, z]) * size, (np.array([0.0, 0.0, 1.0]), UP, np.array([1.0, 0.0, 0.0]))), 0.013 * size, 0.135 * size) for z in (-0.075, 0.065)]
            g.rigid(lod, "wing_papers", "CLOTH2", merge(*papers), "upperarm", ("shoulder", "upperarm"))


# ---- Klinge: the shinobi

SHADOW_CUT = Cut([[(0.06, 1.300), (0.46, 1.290), (0.55, 1.345)], [(0.10, 1.262), (0.60, 1.262), (1.00, 1.335)], [(1.62, 1.315), (1.62, 1.245)], [(2.40, 1.300), (2.60, 1.245)]],
                 [[(0.70, 1.335), (0.84, 1.310), (0.74, 1.285), (0.94, 1.268)]], neck=lambda p: neckline(p) - 0.022 * np.exp(-(p[:, 0] / 0.022) ** 2) * (p[:, 2] > 0.05),
                 hem=lambda p: 1.222 + 0.55 * np.clip(np.abs(p[:, 0]) - 0.02, 0.0, 0.05) * (p[:, 2] > 0.05))


def scale_rows(trunk, rows, half_w, up, down):
    """Overlapping pointed scales. rows: [(height, distance from the body, count, first angle, last angle)]"""
    scales = []
    for y, ease, count, a0, a1 in rows:
        for a in np.linspace(a0, a1, count):
            point, (_, along, normal) = trunk.frame(y, a, ease)
            scales.append(pointed_plate(point + along * up, point - along * down, half_w, normal, 0.010))
    return merge(*scales)


def forearm_blades(g, lod):
    if lod == 2:
        return
    fore = left(g)[0]
    blades = []
    for t in (0.30, 0.52, 0.74):
        root, (side, _, out) = fore.frame(t, 1.55, 0.034)
        blades.append(pointed_plate(root, root - fore.axis * 0.105 + out * 0.050, 0.017, side, 0.007))
    g.rigid(lod, "forearm_blades", "METAL", merge(*blades), "forearm", ("forearm", "upperarm"))


def shadow_coat(g, fit):
    if womans(g):
        return shadow_heroine(g, fit)
    vest(g, fit, "LEATHER")
    half_gloves(g)
    tied_guards(g, fit, slim=True)
    hips, chest = trunks(g)
    for lod in LODS:
        classes.scarf(g, lod, fit)
        dense = lod < 2
        body = [(y, 0.034, (13 if k % 2 else 12) if dense else 6, -1.75 + 0.13 * (k % 2), 1.75 - 0.13 * (k % 2)) for k, y in enumerate(np.linspace(1.375, 1.120, 6 if dense else 4))]
        g.soft(lod, "scales", "METAL", scale_rows(chest, body, 0.040 if dense else 0.075, 0.028, 0.042 if dense else 0.075), TORSO)
        spine = [(y, 0.030, 5 if dense else 3, math.pi - 0.70, math.pi + 0.70) for y in np.linspace(1.370, 1.120, 6 if dense else 3)]
        g.soft(lod, "back_scales", "METAL", scale_rows(chest, spine, 0.042 if dense else 0.080, 0.028, 0.042 if dense else 0.080), TORSO)
        sash_across(g, lod, "knife_belt", "LEATHER", chest, [(1.00, 1.420), (0.60, 1.345), (0.15, 1.265), (-0.35, 1.185), (-0.80, 1.120), (-1.15, 1.080)], 0.017, 0.058)
        torn_strips(g, lod, "shadow_cloth", "CLOTH", hips, fit.waist - 0.03, [(0.25, 1.30, 0.62, 0.28, 0.020), (1.25, 2.50, 0.26, 0.46, 0.030), (-0.62, -0.25, 0.60, 0.72, 0.014), (2.45, 3.30, 0.44, 0.60, 0.022)], "TRIM")
        scales = [(fit.waist - 0.050 - 0.062 * k, 0.044 + 0.013 * k, 6 if dense else 3, -2.70, -0.70 - 0.12 * (k % 2)) for k in range(3)]
        g.soft(lod, "hip_scales", "METAL", scale_rows(hips, scales, 0.044 if dense else 0.080, 0.046, 0.066), **skirt_binding(fit.waist, 0.70))
        obi(g, lod, fit, hips, "CLOTH2", 0.088, bow=0)
        forearm_blades(g, lod)
        black_sun(g, lod, "belt_sun", hips.frame(fit.waist + 0.038, 0.42, 0.046), 0.042, "pelvis", WAIST)
        tattoo(g, lod, herz.DRAGON_ARM)


def shadow_heroine(g, fit):
    armoured_top(g, "LEATHER", SHADOW_CUT)
    heroine.long_gloves(g)
    tied_guards(g, fit, slim=True)
    hips = Trunk(g.ref, 1.0)
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    for lod in LODS:
        classes.scarf(g, lod, fit)
        waist_belts(g, lod, [(1.176, 0.16), (1.140, -0.14), (1.112, 0.10)], 0.014)
        torn_strips(g, lod, "shadow_cloth", "CLOTH", hips, fit.waist - 0.03, [(1.05, 1.75, 0.66, 0.30, 0.016), (1.70, 2.80, 0.28, 0.42, 0.024), (-0.20, 0.24, 0.56, 0.46, 0.010)], "TRIM")
        obi(g, lod, fit, hips, "CLOTH2", 0.058, bow=0.60)
        dense = lod < 2
        scales = [(fit.waist - 0.040 - 0.050 * k, 0.026 + 0.008 * k, 5 if dense else 3, -2.10 + 0.12 * (k % 2), -1.00) for k in range(2)]
        g.soft(lod, "hip_scales", "METAL", scale_rows(hips, scales, 0.036, 0.034, 0.052), **skirt_binding(fit.waist, 0.74))
        forearm_blades(g, lod)
        tattoo(g, lod, herz.DRAGON_ARM, sides="right")
        if dense:
            g.soft(lod, "arm_binding", "LEATHER", merge(*[upper.band(t, 0.012, 0.005, 0.005, tilt=0.016 * s) for t, s in ((0.44, 1), (0.54, -1), (0.64, 1))]), ("upperarm",))


def shadow_legs(g, fit):
    hips = Trunk(g.ref, 1.0)
    if womans(g):
        open_legs(g, fit, (0.50, 0.84), ((0.22, 0.016), (0.30, -0.016), (0.40, 0.012)))
        for lod in LODS:
            hip_lines(g, lod, (0.70, 1.60), 0.22)
    else:
        pattern.trousers(g, fit)
        _, thigh, shin = left(g)
        for lod in NEAR:
            g.soft(lod, "leg_wraps", "CLOTH2", both(merge(*[shin.band(t, 0.030, 0.014, 0.005, tilt=0.010 * s) for t, s in ((0.10, 1), (0.17, -1), (0.24, 1))])), ("shin",))
    for lod in NEAR:
        knee_blade(g, lod, 0.150, 0.060, 0.030, 0.85 if womans(g) else 1.0)


def shadow_boots(g, fit):
    """Light boots with blades that sweep back from the calf."""
    ronin.boots(g, fit)
    shin = left(g)[2]
    for lod in NEAR:
        shin_ember(g, lod)
        fins = [pointed_plate(shin.frame(t, a, 0.030)[0], shin.frame(t - 0.24, a * 1.10, 0.080)[0], 0.018, shin.frame(t, a, 0.0)[1][0], 0.007) for t in (0.34, 0.54) for a in (2.35, -2.35)]
        g.rigid(lod, "calf_blades", "TRIM", merge(*fins), "shin")


def shadow_shoulders(g, fit):
    """Boards and a tall crescent on the left, one small plate on the right: the sword arm stays free."""
    size = fit.pauldron
    for lod in LODS:
        shoulder_boards(g, lod, "left_board", [(-0.18 + 0.12 * k, -0.045 + 0.12 * k, 0.098 + 0.007 * k) for k in range(4)], 0.105, size, right=False)
        ray_blades(g, lod, "crescent", ((1.12, 0.088, 0.270, 0.050, 0.24), (0.66, 0.092, 0.215, 0.060, 0.20)), size, right=False)
        shoulder_boards(g, lod, "right_board", [(-0.16, -0.02, 0.092), (-0.04, 0.10, 0.098)], 0.085, size, right=True)


COMMON = {"obi_cord": "TRIM", "shoulder_straps": None, "strap_knots": None}
CUTS = {
    "bollwerk": SimpleNamespace(coat=oni_coat, look={**COMMON, "breast_frame": "TRIM"}, legs=oni_legs, boots=oni_boots, shoulders=oni_shoulders),
    "schuetze": SimpleNamespace(coat=tengu_coat, look={**COMMON, "tail": "CLOTH", "embroidery": None}, legs=tengu_legs, boots=tengu_boots, shoulders=tengu_shoulders),
    "feldscher": SimpleNamespace(coat=shrine_coat, look=COMMON, legs=shrine_legs, boots=shrine_boots, shoulders=shrine_shoulders),
    "klinge": SimpleNamespace(coat=shadow_coat, look={**COMMON, "scarf_front": None}, legs=shadow_legs, boots=shadow_boots, shoulders=shadow_shoulders),
}

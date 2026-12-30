"""Shared parts of the Finsternis collection: black lacquer with rose gold edges and embers in its seams, after the armour of samurai,
shinobi, shrine priests and tengu under a dying sun. Women fight in an armoured top, a wide obi and open legs with thigh belts, men in
closed armour that leaves only the tattooed arms bare. eclipse_classes.py cuts them for each class; relic_sets.py exports them."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import set_heroine as heroine
import set_ronin as ronin
from mm_garment import Mesh, across, fitted, keep_above, panel
from relic_kit import SHOULDER, TORSO, diamond, moved, one_side
from set_classes import LODS, skirt_binding
from set_kit import DENSITY, FRONT, UP, Limb, Trunk, border, both, box, loft, merge, reduced, refined, unit
from set_themes import disc, pointed_plate, ridge_plate, tube_along
from skin_wear import FAR_INSIDE, Edge, Skin, corded_edge, ink, level, slung
from set_herzbrecher import on_arm, on_trunk

NEAR = (0, 1)
BODY = TORSO + ("shoulder",)


def womans(g):
    return heroine.wears_open_cut(g)


# ---- the sign of the collection

def eclipse(place, size):
    """A black sun inside a thin ring with four long and four short rays."""
    rays = []
    point, (across, along, normal) = place
    for k in range(8):
        a = k * math.pi / 4
        way = across * math.sin(a) + along * math.cos(a)
        rays.append(pointed_plate(point + way * size * 0.62, point + way * size * (1.30 if k % 4 == 0 else 1.02 if k % 2 == 0 else 0.86), size * 0.10, normal, 0.005))
    circle = np.linspace(0, 2 * math.pi, 25)
    ring = tube_along([point + (across * math.sin(a) + along * math.cos(a)) * size * 0.58 + normal * 0.004 for a in circle], size * 0.075, 5)
    return merge(ring, *rays)


def black_sun(g, lod, name, place, size, bone, region, mirrored=False):
    """The sign with its burning edge: glow behind a dark disc."""
    if lod == 2:
        return
    g.rigid(lod, name + "_fire", "GLOW", disc(place, size * 0.52, 0.006, 20), bone, region, mirrored)
    g.rigid(lod, name + "_disc", "LEATHER", disc(moved(place, out=0.002), size * 0.40, 0.010, 20), bone, region, mirrored)
    g.rigid(lod, name + "_rays", "TRIM", eclipse(place, size), bone, region, mirrored)


# ---- hers: top, short guard and thigh belts

class Window:
    """Leaves an oval of skin open. Seen from the side (`flank`) it spans z and y, seen from the front x and y."""

    def __init__(self, centre, half, flank=True, side=1.0):
        self.centre, self.half, self.flank, self.side = np.asarray(centre, float), np.asarray(half, float), flank, side

    def mirrored(self):
        return Window(self.centre, self.half, self.flank, -self.side)

    def flat(self, p):
        return np.stack([p[:, 2] if self.flank else p[:, 0], p[:, 1]], axis=1) - self.centre

    def distance(self, p):
        seen = self.side * p[:, 0] > 0.05 if self.flank else p[:, 2] > 0.05
        return np.where(seen, (np.linalg.norm(self.flat(p) / self.half, axis=1) - 1.0) * self.half.min(), FAR_INSIDE)

    def project(self, p):
        q = np.array(p, float)
        flat = self.flat(q[None])[0]
        flat = self.centre + flat / max(np.linalg.norm(flat / self.half), 1e-6)
        q[2 if self.flank else 0], q[1] = flat
        return q


NECKLINE, UNDER_BUST = 1.372, 1.232


def neckline(p):
    cups = 0.022 * np.exp(-((np.abs(p[:, 0]) - 0.085) / 0.045) ** 2)
    plunge = 0.050 * np.exp(-(p[:, 0] / 0.030) ** 2) * (p[:, 2] > 0.05)
    return NECKLINE + cups - plunge - 0.050 * (p[:, 2] < 0.0)


def under_bust(p):
    return np.full(len(p), UNDER_BUST)


class Cut:
    """What makes one top differ from the next: its edges, the openings in it, and the ribs and embers that follow them."""

    def __init__(self, bones, embers, neck=neckline, hem=under_bust, windows=(), lacing=None):
        self.neck, self.hem, self.windows, self.bones, self.embers, self.lacing = neck, hem, windows, bones, embers, lacing


def on_both_sides(lines):
    return [[(s * a, y) for a, y in line] for line in lines for s in (-1.0, 1.0)]


def armoured_top(g, slot, cut):
    edges = [Edge(cut.neck), Edge(cut.hem, below=False), *cut.windows]
    shell = fitted(g.ref, {"spine": edges, "chest": edges, "pelvis": edges}, lambda p, base: 0.0085, snap=0.030)
    cord = corded_edge(shell, 0.0042)
    trunk, where = Trunk(g.ref, 1.25, TORSO), on_trunk(g)
    for lod in LODS:
        g.soft(lod, "top", slot, reduced(shell, DENSITY * 620), BODY)
        if lod == 2:
            continue
        g.soft(lod, "top_edge", "TRIM", cord, BODY)
        g.soft(lod, "top_ribs", "TRIM", ink(on_both_sides(cut.bones), where, 0.011, 0.0108), BODY)
        g.soft(lod, "top_embers", "GLOW", ink(on_both_sides(cut.embers), where, 0.0065, 0.0112), BODY)
        if cut.lacing:
            low, high, count, half = cut.lacing
            g.soft(lod, "top_lacing", "GLOW", laces(trunk, np.linspace(low, high, count), half, 0.012), TORSO)


def laces(trunk, heights, half_angle, ease):
    lines = []
    for low, high in zip(heights, heights[1:]):
        for s in (-1.0, 1.0):
            lines.append(tube_along([trunk.point(low, -s * half_angle, ease), trunk.point((low + high) / 2, 0.0, ease), trunk.point(high, s * half_angle, ease)], 0.0024, 4))
    return merge(*lines)


def choker(g, lod):
    band = level(g.ref, 1.520, 0.020, ease=0.003, bones=("neck", "chest", "head"), columns=40)
    region = ("neck", "chest", "shoulder")
    g.soft(lod, "choker", "LEATHER", band.band(), region)
    if lod < 2:
        g.soft(lod, "choker_edge", "TRIM", band.edging(0.0024), region)
        g.soft(lod, "choker_stone", "GLOW", diamond(band.frame(0.0, 0.001), 0.009, 0.014, 0.007), region)


def halter(g, lod, width=0.026):
    """Two broad belts cross over the collarbones and hold the top at the choker; two more cross over the back."""
    for name, high, low, ease in (("halter_a", (0.062, 1.500), (-0.150, 1.300), 0.004), ("halter_b", (-0.062, 1.500), (0.150, 1.300), 0.009)):
        strap = slung(g.ref, high, low, width, ease=ease)
        g.soft(lod, name, "LEATHER", strap.band(), BODY + ("neck",))
        if lod < 2:
            g.soft(lod, name + "_edge", "TRIM", strap.edging(0.0020), BODY + ("neck",))


def waist_belts(g, lod, heights, width=0.018):
    """Belts round the bare waist; heights: [(height, tilt)]"""
    straps = [level(g.ref, y, width, tilt, ease=0.004 + 0.003 * k) for k, (y, tilt) in enumerate(heights)]
    g.soft(lod, "waist_belts", "LEATHER", merge(*[s.band() for s in straps]), TORSO)
    if lod < 2:
        g.soft(lod, "waist_belt_edges", "TRIM", merge(*[s.edging(0.0018) for s in straps]), TORSO)
        g.soft(lod, "waist_belt_stones", "GLOW", merge(*[diamond(s.frame(0.0, 0.002), 0.008, 0.012, 0.006) for s in straps]), TORSO)


def leg_line(p):
    side = np.maximum(np.abs(p[:, 0]) - 0.050, 0.0)
    return 0.798 + side * np.where(p[:, 2] > 0.0, 0.95, 0.38)


def open_legs(g, fit, tops, belts):
    """High cut armoured shorts, long boots stockings and thigh belts that hang from the hip belt. tops: where the stockings end, left and right."""
    ref = g.ref
    waist = Edge(lambda p: fit.waist - 0.036 - 0.020 * (p[:, 2] > 0.0) * np.maximum(1.0 - np.abs(p[:, 0]) / 0.12, 0.0))
    cuts = [waist, Edge(leg_line, below=False)]
    shorts = fitted(ref, {"spine": [waist], "pelvis": cuts, "thigh": cuts}, lambda p, base: 0.010, snap=0.030)
    cord = corded_edge(shorts, 0.0038)
    thigh = Limb(ref, "thigh_l", "shin_l")
    ankle = across(ref, "shin_l", "foot_l", 0.72)
    region = ("pelvis", "spine", "thigh", "shin")
    stockings = [fitted(ref, {"thigh": [across(ref, "thigh_l", "shin_l", top, False)], "shin": [ankle]}, lambda p, base: 0.009, snap=0.035) for top in tops]
    for lod in LODS:
        g.soft(lod, "legs", "LEATHER", reduced(shorts, DENSITY * 620), region)
        for name, stocking, s in zip(("left", "right"), stockings, (1.0, -1.0)):
            g.soft(lod, "stocking_" + name, "LEATHER", one_half(reduced(stocking, DENSITY * 420), s), region)
        hems = [thigh.band(top + 0.015, 0.022, 0.011, 0.006) for top in tops]
        g.soft(lod, "stocking_hems", "TRIM", merge(hems[0], hems[1].mirrored()), ("thigh",))
        g.soft(lod, "thigh_belts", "LEATHER", both(merge(*[thigh.band(t, 0.024, 0.011, 0.005, tilt) for t, tilt in belts])), ("thigh",))
        if lod == 2:
            continue
        g.soft(lod, "legs_edge", "TRIM", cord, region)
        g.soft(lod, "thigh_belt_rings", "TRIM", both(merge(*[ring_of(thigh.frame(t, a, 0.019), 0.013) for t, _ in belts for a in (0.75, 1.75)])), ("thigh",))


def one_half(shape, side):
    """Keeps the triangles on one side of the body."""
    faces = shape.f[shape.v[shape.f].mean(axis=1)[:, 0] * side > 0.0]
    used, renumbered = np.unique(faces, return_inverse=True)
    return Mesh(shape.v[used], renumbered.reshape(faces.shape))


def ring_of(place, radius, thick=0.0030):
    point, (across_, along, _) = place
    a = np.linspace(0, 2 * math.pi, 13)
    return tube_along([point + (across_ * math.cos(t) + along * math.sin(t)) * radius for t in a], thick, 5)


def hip_lines(g, lod, angles, low):
    """Straps that run from the hip belt down to the upper thigh belt, close on the skin."""
    if lod < 2:
        lines = [[(a, -0.10), (a + 0.05, low * 0.45), (a, low)] for a in angles]
        g.soft(lod, "hip_lines", "LEATHER", both(ink(lines, on_thigh(g), 0.024, 0.0075)), ("pelvis", "thigh"))
        g.soft(lod, "hip_line_edges", "TRIM", both(ink(lines, on_thigh(g), 0.007, 0.0095)), ("pelvis", "thigh"))


def obi(g, lod, fit, trunk, slot="CLOTH2", height=0.085, bow=1.0):
    """A wide folded sash with a cord; hers is tied behind in a great bow."""
    y = fit.waist + 0.040
    region = ("pelvis", "spine")
    g.soft(lod, "obi", slot, trunk.band(lambda a: y, height, 0.016, 0.010), region)
    if lod < 2:
        g.soft(lod, "obi_folds", slot, merge(*[trunk.band(lambda a, d=d: y + d * height + 0.004 * math.sin(2 * a), height * 0.24, 0.025, 0.007) for d in (-0.30, 0.02, 0.32)]), region)
        g.soft(lod, "obi_cord", "TRIM", trunk.band(lambda a: y - 0.002, 0.010, 0.034, 0.006), region)
    if not bow:
        return
    knot, (side, up, back) = trunk.frame(y, math.pi, 0.044)
    loops = []
    for s in (-1.0, 1.0):
        loops.append(panel([[knot + side * s * u + up * (0.020 + v * (0.030 + 0.26 * u) * bow) + back * (0.012 + 0.045 * math.sin(math.pi * min(u / (0.150 * bow), 1.0)) * (1 - v * v * 0.6)) for v in np.linspace(-1, 1, 7)] for u in np.linspace(0.008, 0.150 * bow, 7)],
                          0.007, lambda p: np.tile(back, (len(p), 1))))
    ends = [panel([[knot + side * (s * (0.030 + 0.10 * t) + v * (0.026 + 0.016 * t)) - up * (0.42 * t * bow + 0.02) + back * (0.020 + 0.050 * t + 0.006 * math.cos(3 * v)) for v in np.linspace(-1, 1, 5)] for t in np.linspace(0, 1, 8)],
                  0.006, lambda p: np.tile(back, (len(p), 1))) for s in (-1.0, 1.0)]
    g.rigid(lod, "obi_bow", slot, merge(*loops), "spine", region, mirrored=False)
    g.soft(lod, "obi_ends", slot, merge(*ends), **skirt_binding(fit.waist, 0.60))
    g.rigid(lod, "obi_knot", "TRIM", box((knot + back * 0.018, (side, up, back)), (0.020, 0.034, 0.022), 0.3), "spine", region, mirrored=False)


def choker(g, lod):
    band = level(g.ref, 1.520, 0.020, ease=0.003, bones=("neck", "chest", "head"), columns=40)
    region = ("neck", "chest", "shoulder")
    g.soft(lod, "choker", "LEATHER", band.band(), region)
    if lod < 2:
        g.soft(lod, "choker_edge", "TRIM", band.edging(0.0024), region)
        g.soft(lod, "choker_stone", "GLOW", diamond(band.frame(0.0, 0.001), 0.009, 0.014, 0.007), region)


# ---- his: closed vest over bare tattooed arms

def vest(g, fit, slot="CLOTH"):
    """Closed from the neck to the hips and cut off at the shoulder."""
    ref = g.ref
    shell = fitted(ref, {"pelvis": [keep_above(0.92)], "spine": [fit.neck], "chest": [fit.neck], "neck": [fit.neck], "shoulder": [fit.neck], "upperarm": [across(ref, "upperarm_l", "forearm_l", 0.08)]},
                   lambda p, base: 0.013, snap=0.040)
    cord = corded_edge(shell, 0.0045)
    region = TORSO + ("neck", "shoulder", "upperarm")
    for lod in LODS:
        g.soft(lod, "vest", slot, reduced(shell, DENSITY * 640), region)
        if lod < 2:
            g.soft(lod, "vest_edge", "TRIM", cord, region)


def half_gloves(g):
    glove = fitted(g.ref, {"forearm": [across(g.ref, "forearm_l", "hand_l", 0.16, False)], "hand": [across(g.ref, "forearm_l", "hand_l", 1.42)]}, lambda p, base: 0.006, smooth=6)
    for lod in LODS:
        g.soft(lod, "glove", "LEATHER", reduced(glove, DENSITY * 700), ("forearm", "hand"))


def sash_across(g, lod, name, slot, chest, stops, half, ease, edge="TRIM"):
    """A folded cloth or belt over the chest along (angle, height) stops."""
    path = refined(stops, 4)
    rows = [[chest.point(y + dy, a, ease) for a, y in path] for dy in np.linspace(half, -half, 4)]
    g.soft(lod, name, slot, panel(rows, 0.008, chest.outward), TORSO + ("shoulder", "neck"))
    if lod < 2 and edge:
        g.soft(lod, name + "_edge", edge, merge(border(rows, "top", 0.007, chest.outward), border(rows, "bottom", 0.007, chest.outward)), TORSO + ("shoulder", "neck"))
    return path


def crossed_collar(g, lod, chest, waist, slot="CLOTH2", ease=0.030):
    """The robe is folded left over right like a kimono."""
    for name, s, lift in (("collar_under", -1.0, 0.0), ("collar_over", 1.0, 0.008)):
        sash_across(g, lod, name, slot, chest, [(s * 0.50, 1.462), (s * 0.40, 1.405), (s * 0.20, 1.320), (-s * 0.10, 1.220), (-s * 0.42, 1.120), (-s * 0.66, waist)], 0.026, ease + lift)


# ---- tattoos

INK, INK_FIRE = 0.017, 0.0055


def tattoo(g, lod, lines, bones=("shoulder", "upperarm"), where=None, sides="both"):
    """Black brush lines with an ember burning in the middle of each."""
    if lod == 2:
        return
    where = where or on_arm(g)
    placed = {"both": both, "left": lambda s: s, "right": lambda s: s.mirrored()}[sides]
    g.soft(lod, "ink_" + sides + bones[-1], "LEATHER", placed(ink(lines, where, INK, 0.0036)), bones)
    g.soft(lod, "ink_fire_" + sides + bones[-1], "GLOW", placed(ink(lines, where, INK_FIRE, 0.0050)), bones)


def on_thigh(g):
    skin, limb = Skin(g.ref, ("pelvis", "thigh", "shin")), Limb(g.ref, "thigh_l", "shin_l")
    return lambda angle, t: skin.hit(limb.centre(t), math.sin(angle) * limb.out + math.cos(angle) * limb.front, 0.20)


# ---- ropes, beads, paper and lacquer

def twisted_rope(trunk, height, ease, radius, turns=13, sides=117):
    """Two strands wound round each other, the holy rope of a shrine."""
    strands = []
    for phase in (0.0, math.pi):
        path = []
        for k in range(sides + 1):
            a = 2 * math.pi * k / sides
            twist = turns * a + phase
            point, (_, up, out) = trunk.frame(height(a), a, ease)
            path.append(point + (up * math.sin(twist) + out * math.cos(twist)) * radius * 0.62)
        strands.append(tube_along(path, radius * 0.72, 5))
    return merge(*strands)


def paper(place, half, length, folds=4):
    """A folded zigzag paper strip as it hangs from a shrine's rope."""
    point, (side, up, out) = place
    step = length / folds
    leaves = []
    for k in range(folds):
        shift = half * 0.75 * (k % 2) + half * 0.35 * k
        top = point - up * step * k + side * shift + out * 0.004 * (k % 2)
        leaves.append(panel([[top + side * x * half - up * (y * step * 1.25 + 0.4 * half * (x + 1) / 2) + out * 0.006 * y for x in (-1, 1)] for y in (0, 0.5, 1)], 0.003, lambda p: np.tile(out, (len(p), 1))))
    return merge(*leaves)


def bead(point, radius, sides=8):
    turns = np.arange(sides) * 2 * math.pi / sides
    rows = [point + radius * (np.outer(np.cos(turns), OUTWARD) * math.sin(b) + np.outer(np.sin(turns), FRONT) * math.sin(b) + UP * math.cos(b)) for b in (0.35, 0.95, 1.57, 2.19, 2.79)]
    return loft(rows, lambda p: p - point, caps=(True, True))


OUTWARD = np.array([1.0, 0.0, 0.0])


def talisman(g, lod, name, place, half_w, half_h, bone, region):
    """A paper seal: a cloth strip with three burning strokes."""
    if lod == 2:
        return
    point, (side, up, out) = place
    g.rigid(lod, name, "CLOTH2", box((point, (side, up, out)), (half_w, half_h, 0.003), 0.12), bone, region, mirrored=False)
    marks = [box((point + up * half_h * y + side * half_w * x + out * 0.0035, (side, up, out)), (half_w * w, half_h * h, 0.0015), 0.1) for x, y, w, h in ((0, 0.60, 0.62, 0.05), (0, 0.10, 0.10, 0.62), (0, -0.05, 0.50, 0.05), (0, -0.62, 0.66, 0.05))]
    g.rigid(lod, name + "_mark", "GLOW", merge(*marks), bone, region, mirrored=False)


def shoulder_boards(g, lod, name, rows, half, size, right=None):
    """Lacquered boards that hang from the shoulder over the outer arm. rows: [(from, to along the arm, distance)]"""
    upper = Limb(g.ref, "upperarm_l", "forearm_l")
    boards, edges = [], []
    for k, (t0, t1, stand) in enumerate(rows):
        grid = []
        for t in np.linspace(t0, t1, 4):
            lean = stand + 0.016 * (t - t0) / (t1 - t0)
            wide = half * (1.0 + 0.05 * k)
            grid.append([upper.centre(t) + (upper.out * (lean - 0.42 * z * z * half) + upper.front * z * wide) * size for z in np.linspace(-1, 1, 11)])
        boards.append(panel(grid, 0.008, upper.outward))
        edges.append(border(grid, "bottom", 0.009, upper.outward))
        edges += [border(grid, edge, 0.008, upper.outward) for edge in ("first", "last")]
    for part, slot, shapes in (("", "METAL", boards), ("_edges", "TRIM", edges)):
        if part and lod == 2:
            continue
        if right is None:
            g.rigid(lod, name + part, slot, merge(*shapes), "upperarm", SHOULDER)
        else:
            one_side(g, lod, name + part, slot, merge(*shapes), "upperarm", SHOULDER, right)


def ray_blades(g, lod, name, blades, size, right=None, slot="METAL"):
    """Roof shaped blades on the shoulder with an ember along each ridge. blades: [(lean, lift, length, width, sweep to the back)]"""
    ball = g.ref.joint("upperarm_l")
    plates, edges, embers = [], [], []
    for lean, lift, length, width, sweep in blades:
        way = unit(np.array([math.cos(lean), math.sin(lean), -sweep]))
        up = unit(np.array([-math.sin(lean), math.cos(lean), 0.0]))
        root = ball + np.array([-0.040, lift, 0.0]) * size
        tip = root + way * length * size
        edges.append(ridge_plate(root, tip, width * size, up, 0.008))
        plates.append(ridge_plate(root + up * 0.009, tip + up * 0.009, width * size, up, 0.008, 0.13))
        embers.append(tube_along([root + way * length * size * t + up * (0.019 - 0.006 * t) for t in (0.14, 0.40, 0.66)], 0.0040 * size, 5))
    for part, dye, shapes in (("edges", "TRIM", edges), ("plates", slot, plates), ("embers", "GLOW", embers)):
        if part == "embers" and lod == 2:
            continue
        if right is None:
            g.rigid(lod, f"{name}_{part}", dye, merge(*shapes), "upperarm", SHOULDER)
        else:
            one_side(g, lod, f"{name}_{part}", dye, merge(*shapes), "upperarm", SHOULDER, right)


def tied_guards(g, fit, slim=False):
    """Forearm guards of black lacquer bound with cords."""
    fore = Limb(g.ref, "forearm_l", "hand_l")
    for lod in LODS:
        ronin.forearm_guard(g, lod, fore)
        if lod < 2:
            g.soft(lod, "guard_cords", "CLOTH2", both(merge(*[fore.band(t, 0.013, 0.012 if slim else 0.016, 0.005) for t in ((0.34, 0.80) if slim else (0.30, 0.56, 0.84))])), ("forearm",))
            g.rigid(lod, "guard_ember", "GLOW", tube_along([fore.frame(t, 1.55, 0.044 - 0.014 * t)[0] for t in (0.32, 0.52, 0.76)], 0.0038, 5), "forearm")

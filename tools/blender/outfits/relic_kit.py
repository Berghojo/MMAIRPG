"""Motifs of the legendary collections (docs/concept/legendaer_*.png): emblems, glowing grates, lanterns, chains,
vines and leaves, riveted patches. Everything sits on a place = (point, (across, along, outward))."""
import math

import numpy as np

from mm_garment import panel
from set_kit import FRONT, OUT, UP, border, both, box, cog, gem_plate, loft, merge, refined, unit
from set_themes import disc, pointed_plate, smooth_path, tube_along

TORSO = ("pelvis", "spine", "chest")
SKIRT = ("pelvis", "spine", "thigh")
SHOULDER = ("shoulder", "upperarm")


def moved(place, across=0.0, along=0.0, out=0.0):
    point, axes = place
    return point + axes[0] * across + axes[1] * along + axes[2] * out, axes


def turned(place, angle):
    point, (across, along, normal) = place
    c, s = math.cos(angle), math.sin(angle)
    return point, (across * c + along * s, along * c - across * s, normal)


def diamond(place, half_w, half_h, height):
    point, (across, along, normal) = place
    return gem_plate([point + across * x * half_w + along * y * half_h for x, y in ((0, 1), (1, 0), (0, -1), (-1, 0))], normal, height, 0.4)


def cross(place, size):
    """A gothic cross with pointed ends, taller than wide."""
    thick = 0.0035
    parts = [box(moved(place, 0, -0.12 * size), (0.055 * size, 0.74 * size, thick), 0.25), box(moved(place, 0, 0.26 * size), (0.36 * size, 0.055 * size, thick), 0.25)]
    for x, y in ((0.0, 0.70), (0.0, -0.94), (0.42, 0.26), (-0.42, 0.26)):
        parts.append(diamond(moved(place, x * size, y * size), 0.12 * size, 0.17 * size, 0.008))
    return merge(*parts)


def anchor(place, size):
    point, (across, along, normal) = place
    at = lambda x, y: point + across * x * size + along * y * size + normal * 0.004
    arms = [at(0.62 * math.sin(a), -0.28 - 0.52 * math.cos(a)) for a in np.linspace(-1.35, 1.35, 9)]
    ring = [at(0.15 * math.cos(a), 0.80 + 0.15 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 9)]
    parts = [box(moved(place, 0, -0.08 * size), (0.065 * size, 0.70 * size, 0.004), 0.25), box(moved(place, 0, 0.42 * size), (0.34 * size, 0.055 * size, 0.004), 0.25),
             tube_along(arms, 0.065 * size, 5), tube_along(ring, 0.045 * size, 5)]
    for side in (-1, 1):
        parts.append(diamond(moved(place, side * 0.62 * size, -0.30 * size), 0.15 * size, 0.20 * size, 0.008))
    return merge(*parts)


def wheel(place, size):
    """A cog with a raised boss: the badge of scrap yard, moor and reactor."""
    return merge(cog(place, size, 10, 0.008, 0.55), disc(moved(place, out=0.002), size * 0.34, 0.012, 8))


def clock(place, size):
    ring = cog(place, size, 12, 0.006, 0.76)
    hands = [box(moved(turned(place, a), 0, l * size * 0.5, 0.003), (0.05 * size, l * size * 0.5, 0.003), 0.3) for a, l in ((0.0, 0.66), (-1.05, 0.46))]
    ticks = [box(moved(turned(place, k * math.pi / 2), 0, 0.62 * size, 0.001), (0.035 * size, 0.10 * size, 0.003), 0.3) for k in range(4)]
    return merge(ring, disc(moved(place, out=0.002), size * 0.14, 0.008, 8), *hands, *ticks)


def sprig(place, size):
    """Three embroidered leaves on a stem."""
    parts = [box(moved(place, 0, -0.35 * size), (0.03 * size, 0.55 * size, 0.003), 0.3)]
    for angle, length, y in ((0.0, 0.62, 0.15), (0.85, 0.46, -0.10), (-0.85, 0.46, -0.10), (0.85, 0.40, -0.45), (-0.85, 0.40, -0.45)):
        root, axes = turned(moved(place, 0, y * size), angle)
        parts.append(pointed_plate(root, root + axes[1] * length * size, 0.10 * size, axes[2], 0.005))
    return merge(*parts)


EMBLEMS = {"erzbischof": cross, "admiral": anchor, "schrottbaron": wheel, "uhrwerkmonarch": clock, "hueter": sprig, "reaktorkoloss": wheel, "schmiedefuerst": wheel}


def grate(g, lod, name, place, half_w, half_h, bars, bone, region, mirrored):
    """A furnace window: glowing slots between forged bars in a riveted frame."""
    g.rigid(lod, name + "_fire", "GLOW", box(place, (half_w * 0.90, half_h * 0.90, 0.0035), 0.05), bone, region, mirrored)
    edge = 0.16 * min(half_w, half_h) + 0.003
    frame = [box(moved(place, 0, s * (half_h - edge * 0.5)), (half_w, edge, 0.008), 0.3) for s in (-1, 1)]
    frame += [box(moved(place, s * (half_w - edge * 0.5)), (edge, half_h, 0.008), 0.3) for s in (-1, 1)]
    frame += [box(moved(place, half_w * (2 * (k + 1) / (bars + 1) - 1)), (0.10 * half_w, half_h * 0.92, 0.007), 0.3) for k in range(bars)]
    g.rigid(lod, name + "_frame", "TRIM", merge(*frame), bone, region, mirrored)


def lantern_parts(top, axes, size):
    """(glass, brass) of a small caged lantern hanging from `top`."""
    across, along, normal = axes
    a = np.arange(8) * math.pi / 4

    def rings(profile):
        return [top + along * y * size + np.outer(np.cos(a), across) * r * size + np.outer(np.sin(a), normal) * r * size for r, y in profile]

    middle = top - along * 0.55 * size
    glass = loft(rings([(0.20, -0.80), (0.25, -0.70), (0.25, -0.34), (0.20, -0.26)]), lambda p: p - middle, caps=(True, True))
    cap = loft(rings([(0.32, -0.28), (0.30, -0.22), (0.12, -0.08), (0.05, 0.0)]), lambda p: p - middle, caps=(True, True))
    base = loft(rings([(0.05, -0.94), (0.24, -0.86), (0.30, -0.80), (0.30, -0.75)]), lambda p: p - middle, caps=(True, True))
    bars = [tube_along([top + along * y * size + (across * math.cos(b) + normal * math.sin(b)) * r * size for r, y in ((0.28, -0.80), (0.30, -0.52), (0.28, -0.24))], 0.022 * size, 4) for b in a[::2]]
    return glass, merge(cap, base, *bars)


def lantern(g, lod, name, top, axes, size, bone, region, mirrored=False):
    glass, brass = lantern_parts(top, axes, size)
    g.rigid(lod, name + "_glass", "GLOW", glass, bone, region, mirrored)
    g.rigid(lod, name + "_brass", "TRIM", brass, bone, region, mirrored)


def chain(start, end, sag, outward, links=11):
    """A slack chain of flat links between two points."""
    parts = []
    line = [start + (end - start) * t - UP * sag * math.sin(math.pi * t) + outward * 0.020 * math.sin(math.pi * t) for t in np.linspace(0, 1, links + 1)]
    for k, (a, b) in enumerate(zip(line, line[1:])):
        ahead = unit(b - a)
        side = unit(np.cross(ahead, outward))
        flat = np.cross(side, ahead)
        across = side if k % 2 else unit(side + flat)
        ring = [(a + b) / 2 + ahead * math.cos(t) * np.linalg.norm(b - a) * 0.66 + across * math.sin(t) * 0.0085 for t in np.linspace(0, 2 * math.pi, 7)]
        parts.append(tube_along(ring, 0.0032, 4))
    return merge(*parts)


def leaf(root, tip, width, normal):
    along = unit(tip - root)
    side = unit(np.cross(normal, along))
    length = np.linalg.norm(tip - root)
    rows = [[root + along * t * length + side * s * w * width + normal * (0.10 * length * math.sin(math.pi * t) + (0.18 * w * width if s == 0 else 0.0)) for s in (-1, 0, 1)]
            for t, w in ((0.0, 0.18), (0.30, 1.0), (0.65, 0.72), (1.0, 0.05))]
    return panel(rows, 0.004, lambda p: np.tile(normal, (len(p), 1)))


def moss(places, size, droop=0.9):
    """Tufts of leaves that lie over an edge: per place three leaves falling down and to the sides."""
    parts = []
    for k, place in enumerate(places):
        point, (across, along, normal) = place
        for lean, length in ((-0.75, 0.80), (0.10, 1.0), (0.80, 0.72)):
            lean += 0.22 * math.sin(2.4 * k)
            way = unit(-along * droop * math.cos(lean) + across * math.sin(lean) + normal * 0.28)
            parts.append(leaf(point + normal * 0.004, point + way * size * length * (0.85 + 0.25 * math.sin(1.7 * k)), size * 0.26, normal))
    return merge(*parts)


def patches(place, spec):
    """Scrap plates riveted over each other. spec: [(across, along, half width, half height, turn, out)] -> (plates, rivets)"""
    plates, rivets = [], []
    for x, y, w, h, turn, out in spec:
        at = turned(moved(place, x, y, out), turn)
        plates.append(box(at, (w, h, 0.005), 0.10))
        rivets += [box(moved(at, sx * w * 0.74, sy * h * 0.74, 0.008), (0.0055, 0.0055, 0.004), 0.4) for sx in (-1, 1) for sy in (-1, 1)]
    return merge(*plates), merge(*rivets)


def vine(points, radius, turns=5):
    """Two woody strands twisted round each other."""
    path = smooth_path(points, 6 * turns + 1)
    ahead = np.gradient(path, axis=0)
    strands = []
    for phase in (0.0, math.pi):
        line = []
        for k, (p, d) in enumerate(zip(path, ahead)):
            side = unit(np.cross(unit(d), FRONT if abs(unit(d)[2]) < 0.8 else UP))
            up = np.cross(side, unit(d))
            a = phase + 2 * math.pi * turns * k / (len(path) - 1)
            line.append(p + (side * math.cos(a) + up * math.sin(a)) * radius * 0.75)
        strands.append(tube_along(line, radius * 0.62, 5))
    return merge(*strands)


def wide_sleeve(g, lod, fore):
    """A bell sleeve that opens towards the hand, lined in violet."""
    bell = [(0.02, 0.022), (0.34, 0.040), (0.62, 0.066), (0.84, 0.090)]
    grid = [fore.ring(t, ease) for t, ease in bell]
    g.soft(lod, "bell", "CLOTH", both(loft(grid, fore.outward)), ("forearm",))
    inner = [fore.ring(t, ease - 0.004) for t, ease in bell[1:]]
    g.soft(lod, "bell_lining", "CLOTH2", both(loft(inner, lambda p: -fore.outward(p))), ("forearm",))
    if lod < 2:
        g.soft(lod, "bell_trim", "TRIM", both(fore.tube([(0.805, 0.088), (0.812, 0.097), (0.850, 0.101), (0.856, 0.090)])), ("forearm",))


def one_side(g, lod, name, slot, shape, bone, region, right):
    g.add(lod, name, slot, g.at_distance(shape.mirrored() if right else shape, lod), region, anchor=bone + ("_r" if right else "_l"), anchor_curve=[(0.0, 1.0), (2.5, 1.0)])

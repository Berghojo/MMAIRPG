"""Shared tools of the civilian hairstyles: locks laid over a skull, waves, curls, braids with brass cuffs and the flat
crown that fits under a hat. Coordinates are millimetres from the nose tip, as in carved.py."""
import math

import numpy as np

from carved import HEAD_MIDDLE, both_sides
from carved_dwarves import ring
from mm_clay import Clay, braid, curve_points, lock

LOW, HIGH = (-135, -90, -250), (135, 200, 30)
LONG_LOW, LONG_HIGH = (-150, -250, -285), (150, 200, 40)
BRIM_HEIGHT, BRIM_SLOPE, UNDER_BRIM, FLARE = 68.0, 0.22, 4.5, 1.6


def hair_clay(long=False, cell=1.5):
    return Clay(LONG_LOW if long else LOW, LONG_HIGH if long else HIGH, cell)


def brim_height(z):
    return BRIM_HEIGHT + BRIM_SLOPE * (z + 100)


def skull_distance(skull, x, y, z, thickness):
    """Roughly the distance to the skull grown by `thickness`, everywhere on the grid."""
    nearest = None
    for centre, radii in skull.eggs:
        grown = radii + thickness
        q = [(v - c) / r for v, c, r in zip((x, y, z), centre, grown)]
        length = np.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2)
        slope = np.sqrt((q[0] / grown[0]) ** 2 + (q[1] / grown[1]) ** 2 + (q[2] / grown[2]) ** 2)
        away = length * (length - 1.0) / np.maximum(slope, 1e-6)
        nearest = away if nearest is None else np.minimum(nearest, away)
    return nearest


def under_hat(clay, skull):
    """Presses everything above the brim flat onto the skull; below the brim the lengths flare out again."""
    _, x, y, z = clay.everywhere()
    below = np.maximum(brim_height(z) - y, 0)
    clay.d = np.maximum(clay.d, skull_distance(skull, x, y, z, UNDER_BRIM) - FLARE * below).astype(np.float32)


def strands(clay, skull, paths, widths, heights, out=3.0, lift=None, mirror=True, ridge=0.75):
    """Locks lying on the skull along roughly given points."""
    lift = lift or [0] * len(paths[0])
    for points in paths:
        for side in (both_sides(points) if mirror else (points,)):
            lock(clay, [(*skull.onto(p, out + up), w, h) for p, up, w, h in zip(side, lift, widths, heights)], HEAD_MIDDLE, ridge=ridge)


def falls(clay, paths, widths, heights, facing=HEAD_MIDDLE, mirror=True, ridge=0.75):
    """Free hanging locks through the given points."""
    for points in paths:
        for side in (both_sides(points) if mirror else (points,)):
            lock(clay, [(*p, w, h) for p, w, h in zip(side, widths, heights)], facing, ridge=ridge)


def waved(points, sway, waves, phase=0.0, towards=(1.0, 0.0, 0.35), steps=4):
    """The path with a sideways swing that grows from nothing at the root; returns (points, share along the path)."""
    line = curve_points(points, steps * 2)
    share = np.linspace(0, 1, len(line))
    towards = np.array(towards, float) / np.linalg.norm(towards)
    swing = sway * np.sin(share * waves * 2 * math.pi + phase) * np.clip(share * 3, 0, 1)
    return line + swing[:, None] * towards, share


def wave_lock(clay, points, width, sway, waves, phase=0.0, towards=(1.0, 0.0, 0.35), facing=HEAD_MIDDLE, flat=0.62):
    """A wavy blade that is fullest after a third of its length and ends in a point."""
    line, share = waved(points, sway, waves, phase, towards)
    widths = np.interp(share, (0, 0.3, 0.75, 1), (width * 0.55, width, width * 0.8, 1.2))
    lock(clay, [(*p, w, w * flat) for p, w in zip(line, widths)], facing, steps=2)


def wave_pair(clay, points, width, sway, waves, phase=0.0, towards=(1.0, 0.0, 0.35), facing=HEAD_MIDDLE):
    for side in (1, -1):
        wave_lock(clay, [(side * x, y, z) for x, y, z in points], width, sway, waves, phase + (0 if side > 0 else 1.3),
                  (side * towards[0], towards[1], towards[2]), facing)


def curl(clay, centre, out, radius, width, turn=0.0, coils=1.15):
    """A ring of hair standing on the head: a tight spiral around the axis `out`."""
    centre, out = np.array(centre, float), np.array(out, float)
    out /= np.linalg.norm(out)
    first = np.cross(out, (0.0, 1.0, 0.0) if abs(out[1]) < 0.9 else (1.0, 0.0, 0.0))
    first /= np.linalg.norm(first)
    second = np.cross(out, first)
    path = []
    for k in range(9):
        share = k / 8
        angle = turn + share * coils * 2 * math.pi
        reach = radius * (1.0 - 0.45 * share)
        p = centre + (first * math.cos(angle) + second * math.sin(angle)) * reach + out * radius * 0.55 * share
        thick = width * (1.0 - 0.6 * share)
        path.append((*p, thick, thick * 0.85))
    lock(clay, path, centre - out * 40, k=0.5, steps=3, ridge=0.55)


def plait(clay, path, start, end, pads, facing=HEAD_MIDDLE, depth=0.72, tuft=0.0, tuft_way=(0.0, -1.0, 0.0)):
    """A braid along `path`, optionally ending in a tuft `tuft` mm long."""
    braid(clay, path, (start, end), pads, facing, depth)
    if not tuft:
        return
    tip, way = np.array(path[-1], float), np.array(tuft_way, float) / np.linalg.norm(tuft_way)
    lock(clay, [(*(tip - way * 3), end * 0.45, end * 0.45), (*(tip + way * tuft * 0.35), end * 0.8, end * 0.7), (*(tip + way * tuft), 1.0, 1.0)], facing, ridge=0.6)


def on_skull(skull, points, out):
    return [tuple(skull.onto(p, out)) for p in points]


def cuffs(*bands):
    """Brass cuffs, each given as (middle, way, radius, height)."""
    low = np.min([np.array(m, float) - r - h for m, _, r, h in bands], axis=0) - 4
    high = np.max([np.array(m, float) + r + h for m, _, r, h in bands], axis=0) + 4
    low[0] = min(low[0], -24)
    clay = Clay(low, high, 1.0)
    for middle, way, radius, height in bands:
        ring(clay, middle, way, radius, height)
    return clay

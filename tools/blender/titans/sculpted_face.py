"""The form of a real face for masks: how far the CC0 head sculpt (bodies/sources/README.md) reaches out at an angle and a height."""

import functools
import math
import os

import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bodies", "sources", "male.npz")
CHIN, CROWN = 1.462, 1.684
ANGLES, HEIGHTS = 73, 60
WIDEST = 1.75
EGG = 9


@functools.lru_cache(None)
def outline():
    data = np.load(SOURCE)
    points, faces = data["points"].astype(float), data["faces"].astype(int)
    head = points[:, 1] > CHIN - 0.06
    tree = BVHTree.FromPolygons([(x, -z, y) for x, y, z in points.tolist()], faces[head[faces].all(axis=1)].tolist())
    brow = points[(points[:, 1] > 1.57) & (points[:, 1] < 1.60)]
    middle = (brow[:, 2].max() + brow[:, 2].min()) / 2
    table = np.zeros((HEIGHTS, ANGLES))
    for j in range(HEIGHTS):
        y = CHIN + (CROWN - CHIN) * (j + 0.5) / HEIGHTS
        for i in range(ANGLES):
            a = WIDEST * (2 * i / (ANGLES - 1) - 1)
            way = Vector((math.sin(a), -math.cos(a), 0))
            hit = tree.ray_cast(Vector((0, -middle, y)) + way * 0.4, -way)
            table[j, i] = 0.4 - hit[3] if hit[0] else 0.0
    return (table + table[:, ::-1]) / 2


def softened(table, reach):
    """Pressed like sheet metal: lips, lids and ears vanish, brow, cheekbones, nose and chin stay."""
    steps = np.arange(-3 * reach, 3 * reach + 1)
    bell = np.exp(-steps ** 2 / (2 * reach ** 2))
    bell /= bell.sum()
    padded = np.pad(table, 3 * reach, mode="edge")
    for axis in (0, 1):
        padded = np.apply_along_axis(lambda line: np.convolve(line, bell, mode="same"), axis, padded)
    return padded[3 * reach:-3 * reach, 3 * reach:-3 * reach]


@functools.lru_cache(None)
def pressed(reach, relief):
    form, ground = softened(outline(), reach), softened(outline(), EGG)
    return (ground + (form - ground) * relief) / (CROWN - CHIN)


def face_reach(a, share, reach=2, relief=1.0):
    """Distance from the axis of the head in head heights; `share` runs from the chin (0) to the crown (1),
    `relief` above 1 deepens brow, nose and cheekbones."""
    table = pressed(reach, relief)
    y = min(HEIGHTS - 1.001, max(0.0, share * HEIGHTS - 0.5))
    x = min(ANGLES - 1.001, max(0.0, (a / WIDEST + 1) / 2 * (ANGLES - 1)))
    j, i = int(y), int(x)
    v, u = y - j, x - i
    return (table[j, i] * (1 - u) + table[j, i + 1] * u) * (1 - v) + (table[j + 1, i] * (1 - u) + table[j + 1, i + 1] * u) * v

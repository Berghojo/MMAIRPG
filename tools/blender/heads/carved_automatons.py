"""Automatons: smooth bronze skulls with narrow glowing eyes after docs/concept/koerper_ruestungsbasis.png."""


import numpy as np

from carved import Skull
from mm_clay import Clay, curve_points, polygon_distance

SKULL = Skull(((0, 66, -106), (66, 80, 80)), ((0, 76, -84), (60, 68, 66)))
EYE = (34, 44, -46)


def outside(x, y, z):
    return np.broadcast_to(np.abs(x) > 30, np.broadcast_shapes(x.shape, y.shape, z.shape))


def front(limit):
    return lambda x, y, z: np.broadcast_to(z > limit, np.broadcast_shapes(x.shape, y.shape, z.shape))


def disc(clay, middle, radius, half, how="add", k=0.4):
    clay.carve(lambda x, y, z: np.maximum(np.sqrt((y - middle[1]) ** 2 + (z - middle[2]) ** 2) - radius, np.abs(x - middle[0]) - half),
               np.array(middle) - (half + 4, radius + 4, radius + 4), np.array(middle) + (half + 4, radius + 4, radius + 4), how, k)


def ear_disc(clay, x, radius):
    c = (x, 24, -122)
    disc(clay, (x - 6, 24, -122), radius + 3, 8)
    disc(clay, (x + 2, 24, -122), radius, 7)
    disc(clay, (x + 9, 24, -122), radius * 0.80, 3, "cut")
    disc(clay, (x + 5, 24, -122), radius * 0.62, 5)
    disc(clay, (x + 9, 24, -122), radius * 0.38, 4)
    disc(clay, (x + 13, 24, -122), radius * 0.18, 3, "cut")
    return c


def rivet(clay, x, y, r=2.4, view="front"):
    """A round head on the surface seen from the front (x, y) or the side (z, y)."""
    grid = clay.axes
    if view == "front":
        i, j = np.argmin(np.abs(grid[0] - x)), np.argmin(np.abs(grid[1] - y))
        line = clay.d[i, j]
        k = np.nonzero(line < 0)[0]
        if len(k):
            clay.ball((x, y, grid[2][k[-1]]), r, "add", 0.5)
    else:
        k, j = np.argmin(np.abs(grid[2] - x)), np.argmin(np.abs(grid[1] - y))
        i = np.nonzero(clay.d[:, j, k] < 0)[0]
        if len(i):
            clay.ball((grid[0][i[-1]], y, x), r, "add", 0.5)


DOME = ((0, 50, -92), (67, 72, 82))
EYE_SLIT = [(17, 34), (22, 40), (33, 44.5), (46, 46), (51, 42), (44, 35), (30, 31)]


def smooth_head(cheek, jaw, chin_height):
    """A polished dome over a fitted lower mask: no ornament, only the seams where the plates meet."""
    clay = Clay((-7, -150, -240), (125, 175, 45), 1.0)
    clay.ball(*DOME, "add", 0)
    clay.rod((0, 12, -78), (0, chin_height, -50), cheek, jaw, "add", 16)
    clay.soften(3.0)
    clay.rod((0, 46, -17), (0, 6, -9), 4.5, 7.0, "add", 7)
    clay.carve(lambda x, y, z: np.maximum(polygon_distance(EYE_SLIT, x, y), -70 - z), (6, 20, -72), (66, 58, 20), "cut", 1.0)
    face = front(-112)
    clay.ridge([(9, 40), (20, 50), (38, 57), (56, 58), (66, 50)], 5.0, 1.8, where=face)
    clay.groove([(9, 28), (22, 20), (42, 22), (64, 30)], 2.4, 2.8, where=face)
    clay.groove([(22, 20), (16, -8), (22, -34), (16, -62)], 2.0, 1.8, where=face)
    clay.groove([(0, -34), (11, -35)], 2.4, 3.0, where=face)
    clay.groove([(-88, 124), (-84, 84), (-92, 52)], 2.4, 2.6, "side", outside)
    clay.groove([(-150, 40), (-120, 46), (-92, 52)], 2.4, 2.6, "side", outside)
    ear_disc(clay, 66, 22)
    return clay


def mask_head():
    return smooth_head(cheek=49, jaw=23, chin_height=-52)


def plated_head():
    return smooth_head(cheek=54, jaw=31, chin_height=-46)


def eyes_almond():
    clay = Clay((6, 22, -76), (66, 56, -10), 1.0)
    clay.ball(DOME[0], [r - 5.5 for r in DOME[1]], "add", 0)
    clay.carve(lambda x, y, z: polygon_distance(EYE_SLIT, x, y) - 2.5, how="keep", k=0)
    clay.carve(lambda x, y, z: -70 - z, how="keep", k=0)
    return clay


def neck_works():
    """Pipes and pistons between collar and skull."""
    clay = Clay((-7, -160, -190), (60, 20, -50), 1.5)
    clay.rod((0, 10, -112), (0, -150, -124), 15, 15, "add", 0)
    for y in range(-140, -20, 14):
        clay.rod((0, y, -115 - (y + 30) * -0.05), (0, y + 5, -115 - (y + 30) * -0.05), 18, 18, "add", 0.5)
    for x, z, r in ((27, -96, 7), (34, -124, 8), (22, -150, 7)):
        clay.rod((x, 6, z), (x, -150, z - 6), r * 0.62, r * 0.62, "add", 0)
        clay.rod((x, 0, z), (x, -52, z - 2), r, r, "add", 0.4)
        clay.rod((x, -92, z - 4), (x, -150, z - 6), r, r, "add", 0.4)
        clay.rod((x, -56, z - 2), (x, -61, z - 2), r + 2.2, r + 2.2, "add", 0.4)
        clay.rod((x, -88, z - 4), (x, -93, z - 4), r + 2.2, r + 2.2, "add", 0.4)
    clay.carve(lambda x, y, z: np.maximum(np.maximum(np.abs(np.hypot(x, (z + 124) * 0.9) - 44) - 6, np.abs(y + 140) - 9), 0 * x), how="add", k=0.6)
    return clay

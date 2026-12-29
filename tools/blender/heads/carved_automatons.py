"""Automatons: smooth bronze skulls with narrow glowing eyes after docs/concept/koerper_ruestungsbasis.png."""


import numpy as np

from carve_kit import block, lips, nose
from carved import HUMAN_SKULL, Skull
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


DOME = ((0, 62, -114), (70, 84, 92))
EYE_BALL = ((35, 42, -51), 18.5)
EYE_SLIT = [(18, 38), (25, 44.5), (35, 47.5), (46, 47), (54, 42), (46, 36), (35, 33), (25, 34)]


def cast_face(jaw):
    """A bronze likeness of a face: brow, straight nose, closed lips and a firm chin on a smooth skull; `jaw` widens the lower half."""
    outline = [(0, 114), (40, 110), (62, 96), (69, 70), (70, 28), (67 * jaw, 2), (59 * jaw, -26), (47 * jaw, -50), (33 * jaw, -68), (20 * jaw, -76), (0, -77)]
    side = [(-60, 124), (-34, 110), (-17, 86), (-9, 62), (-5, -58), (-10, -74), (-28, -79), (-92, -44), (-122, -6), (-152, 60), (-110, 124)]
    relief = [(112, (-38, -39, -43, -51, -64, -82, -110)), (84, (-24, -25, -28, -35, -49, -68, -96)),
              (64, (-13, -12, -13, -18, -32, -54, -88)), (54, (-15, -15, -17, -22, -36, -56, -88)),
              (42, (-20, -29, -39, -42, -47, -60, -86)), (28, (-20, -26, -31, -32, -37, -53, -80)),
              (18, (-20, -23, -25, -26, -33, -49, -79)), (0, (-20, -22, -26, -32, -45, -62, -87)),
              (-14, (-19, -21, -29, -42, -58, -75, -94)), (-28, (-16, -19, -30, -47, -66, -82, -100)),
              (-46, (-20, -23, -33, -50, -69, -86, -104)), (-60, (-13, -17, -30, -51, -71, -89, -108)),
              (-74, (-13, -18, -34, -56, -76, -95, -114)), (-80, (-19, -24, -40, -60, -80, -99, -118))]
    clay = block(outline, side, relief, (*HUMAN_SKULL.eggs, DOME), [((0, -10, -128), (0, -40, -132), 40, 34)], softness=4.0, cell=1.0)
    nose(clay, [(58, -14), (46, -17), (36, -13), (22, -7.5), (9, -2.2), (1, -2.4), (-5, -5)], [(58, 7), (46, 4.4), (22, 4.0), (8, 5.0), (-5, 4.8)], 0.50, (-12.5, -19),
         ((10.4, -6, -17), (4.6, 5.0, 7.6)), ((5.4, -14, -14), (7.0, -10, -16), 1.6))
    lips(clay, [(0, -31.4, -16.0, 2.2), (6, -31, -16.4, 2.4), (25, -34.4, -29.4, 1.1)], [(0, -38, -16.6, 3.6), (10, -37.6, -18.8, 3.2), (23, -35.4, -28.6, 1.3)],
         [(0, -34.4, -13.0), (10, -34.4, -15.4), (27, -35.4, -29.6)], 1.3)
    return clay


def smooth_head(jaw):
    """A polished skull over a cast face: no ornament, only the seams where the plates meet."""
    clay = cast_face(jaw)
    clay.carve(lambda x, y, z: np.maximum(polygon_distance(EYE_SLIT, x, y), -74 - z), (6, 20, -76), (66, 60, 20), "cut", 1.4)
    clay.groove([(-22, 22), (-60, 18), (-104, 20)], 2.0, 1.8, "side", outside)
    clay.groove([(-40, 104), (-78, 112), (-126, 110), (-176, 84), (-198, 54)], 2.2, 2.0, "side", outside)
    clay.groove([(-44, 62), (-84, 74), (-126, 74), (-168, 56), (-188, 26)], 2.2, 2.0, "side", outside)
    ear_disc(clay, 66, 24)
    return clay


def mask_head():
    return smooth_head(jaw=0.92)


def plated_head():
    return smooth_head(jaw=1.0)


def eyes_almond():
    clay = Clay((6, 22, -80), (66, 60, -10), 1.0)
    clay.ball(*EYE_BALL, "add", 0)
    clay.carve(lambda x, y, z: polygon_distance(EYE_SLIT, x, y) - 2.5, how="keep", k=0)
    clay.carve(lambda x, y, z: -73 - z, how="keep", k=0)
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

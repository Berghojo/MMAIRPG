"""Automatons: a chased mask with almond eyes, and a riveted head with round lamps and a box jaw."""


import numpy as np

from carve_kit import block, nose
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


def mask_head():
    outline = [(0, 116), (38, 112), (60, 96), (66, 70), (68, 28), (64, 0), (56, -28), (42, -56), (26, -78), (12, -86), (0, -87)]
    side = [(-60, 122), (-30, 108), (-14, 82), (-9, 62), (-5, -60), (-11, -86), (-30, -88), (-104, -52), (-112, 0), (-140, 40), (-150, 70), (-110, 122)]
    relief = [(112, (-34, -35, -39, -47, -61, -80, -110)), (84, (-20, -21, -24, -31, -45, -66, -96)),
              (64, (-10, -12, -15, -20, -34, -56, -88)), (57, (-16, -19, -25, -30, -41, -59, -88)),
              (44, (-20, -28, -39, -41, -46, -60, -86)), (31, (-20, -26, -33, -34, -39, -54, -80)),
              (22, (-21, -23, -24, -25, -31, -47, -78)), (0, (-21, -22, -26, -34, -48, -65, -90)),
              (-14, (-20, -21, -27, -39, -54, -72, -96)), (-28, (-17, -19, -28, -42, -59, -77, -100)),
              (-46, (-21, -23, -32, -47, -65, -85, -108)), (-62, (-15, -19, -31, -50, -69, -89, -112)),
              (-82, (-15, -21, -36, -57, -76, -96, -118)), (-90, (-21, -27, -42, -62, -80, -100, -120))]
    clay = block(outline, side, relief, SKULL.eggs, [], cell=1.0, softness=2.2)
    nose(clay, [(60, -10), (34, -7), (8, 0), (1, 0), (-4, -2)], [(60, 7), (34, 3.4), (8, 4.2), (-4, 5)], 0.60, (-12, -19),
         ((9, -6, -17), (4, 5, 8)), ((5, -14, -10), (6, -13, -12), 0.8))
    opening = [(17, 39), (25, 48), (36, 51), (54, 49), (46, 39), (32, 35)]
    clay.carve(lambda x, y, z: np.maximum(polygon_distance(opening, x, y), -62 - z), (8, 25, -64), (66, 62, 20), "cut", 0.5)
    for a, b in zip([(0, -30, -15), (8, -28.6, -16.5), (24, -34, -29)], [(8, -28.6, -16.5), (24, -34, -29)]):
        clay.rod(a, b, 3.0, 1.6, "add", 1.2)
    clay.rod((0, -39, -15), (17, -36.5, -23), 4.0, 2.0, "add", 1.2)
    clay.rod((0, -34.4, -10), (10, -34.0, -13), 1.4, 1.3, "cut", 0.4)
    clay.rod((10, -34.0, -13), (27, -35.4, -30), 1.3, 1.0, "cut", 0.4)
    face = front(-112)
    clay.ridge([(0, 60), (14, 66), (34, 70), (52, 66), (66, 52)], 4.5, 2.4, where=face)
    clay.groove([(50, 34), (44, 20), (47, -14), (38, -46), (28, -70)], 2.6, 2.6, where=face)
    clay.groove([(0, -56), (16, -58), (24, -72)], 2.4, 2.4, where=face)
    clay.groove([(62, 30), (50, 34)], 2.6, 2.6, where=face)
    clay.groove([(-104, 118), (-96, 90), (-92, 62), (-96, 46)], 3.0, 3.5, "side", outside)
    clay.groove([(-104, 160), (-104, 118)], 3.0, 3.5, "side")
    clay.groove([(-150, 40), (-108, 50), (-92, 62)], 3.0, 3.5, "side", outside)
    for line, width in (([(0, 130), (3, 118), (9, 108), (5, 100), (0, 96)], 3.2), ([(0, 112), (0, 74)], 3.4),
                        ([(0, 78), (10, 84), (20, 94), (22, 106), (14, 110), (10, 103), (15, 99)], 2.8),
                        ([(12, 82), (26, 84), (38, 94), (38, 106), (30, 108), (28, 100), (33, 98)], 2.6),
                        ([(26, 82), (42, 80), (52, 88), (50, 96), (44, 94)], 2.4), ([(20, 108), (18, 120), (8, 128)], 2.4)):
        clay.ridge([tuple(p) for p in curve_points(line, 6)], width, 1.7, where=front(-100))
    for x, y in ((56, 14), (52, -20), (40, -54)):
        rivet(clay, x, y, 2.6)
    for z, y in ((-124, 100), (-136, 74), (-112, 108)):
        rivet(clay, z, y, 2.6, "side")
    ear_disc(clay, 68, 24)
    return clay


def eyes_almond():
    clay = Clay((8, 25, -70), (64, 62, -30), 1.0)
    clay.carve(lambda x, y, z: np.maximum(np.maximum(np.abs(x - 34) - 18.5, np.abs(y - 43) - 11), z + 41 + 0.25 * np.maximum(x - 20, 0)), how="add", k=0)
    clay.carve(lambda x, y, z: -62 - z, how="keep", k=0)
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


def plated_head():
    outline = [(0, 116), (38, 112), (60, 96), (68, 70), (71, 30), (68, 4), (58, -18), (50, -42), (44, -70), (24, -76), (0, -76)]
    side = [(-60, 122), (-30, 108), (-14, 82), (-9, 62), (-8, -30), (-12, -76), (-40, -78), (-96, -44), (-112, 0), (-140, 40), (-150, 70), (-110, 122)]
    relief = [(112, (-34, -35, -39, -47, -61, -80, -110)), (84, (-19, -20, -25, -32, -46, -66, -96)),
              (66, (-6, -8, -13, -20, -34, -56, -88)), (59, (-10, -14, -24, -30, -41, -58, -88)),
              (44, (-10, -17, -34, -38, -44, -58, -86)), (28, (-8, -15, -30, -33, -39, -54, -80)),
              (12, (-7, -13, -25, -31, -42, -58, -84)), (-8, (-8, -13, -26, -38, -52, -68, -90)),
              (-22, (-11, -16, -30, -44, -60, -78, -100)), (-30, (-13, -14, -18, -40, -62, -82, -104)),
              (-60, (-13, -14, -18, -42, -66, -86, -108)), (-78, (-17, -18, -24, -48, -70, -90, -112))]
    clay = block(outline, side, relief, SKULL.eggs, [], cell=1.0, softness=1.8)
    clay.carve(lambda x, y, z: np.maximum(np.hypot(x - EYE[0], y - EYE[1]) - 13, -62 - z), (10, 25, -64), (60, 62, 20), "cut", 0.5)
    clay.carve(lambda x, y, z: np.maximum(np.abs(np.hypot(x - EYE[0], y - EYE[1]) - 15) - 2.6, np.abs(z + 33 + 0.35 * (x - 34)) - 6), (8, 20, -60), (66, 66, 10), "add", 0.6)
    face = front(-112)
    brow = [(0, 58), (16, 60), (34, 65), (52, 62), (68, 48)]
    clay.ridge(brow, 7, 3.2, where=face)
    clay.groove([(0, 72), (20, 76), (44, 80), (66, 66)], 2.2, 2.6, where=face)
    clay.groove([(20, 27), (17, 6), (22, -22), (46, -26), (62, -8)], 2.2, 2.8, where=face)
    clay.groove([(22, -22), (24, -76)], 2.4, 3.2, where=face)
    clay.groove([(0, -28), (22, -28)], 3.2, 5.0, where=face)
    clay.ridge([(0, -52), (23, -52)], 3.0, 1.6, where=face)
    band = lambda x, y, z: np.broadcast_to((np.abs(x) < 200) & (y > 74), np.broadcast_shapes(x.shape, y.shape, z.shape))
    w, x, y, z = clay.everywhere()
    raised = np.maximum(np.maximum(np.abs(x) - 11, clay.d - 3.4), np.where(band(x, y, z), -1e3, 1e3))
    clay.d = np.minimum(clay.d, raised)
    clay.groove([(-96, 150), (-90, 100), (-86, 74), (-94, 52)], 2.6, 3.2, "side", outside)
    clay.groove([(-152, 46), (-118, 54), (-94, 52)], 2.6, 3.2, "side", outside)
    for x, y in ((0, 84), (0, 98), (26, 86), (44, 90), (58, 56), (56, 12), (44, -8), (34, -36), (34, -66), (10, -40), (10, -66)):
        rivet(clay, x, y, 2.7)
    for z, y in ((-108, 66), (-124, 64), (-104, 90), (-108, 112), (-134, 96), (-70, 92), (-76, 8), (-84, -14)):
        rivet(clay, z, y, 2.7, "side")
    ear_disc(clay, 71, 26)
    return clay


def eyes_round():
    clay = Clay((10, 22, -80), (60, 68, -20), 1.0)
    clay.ball((EYE[0], EYE[1], -50), (13.6, 13.6, 14), "add", 0)
    return clay

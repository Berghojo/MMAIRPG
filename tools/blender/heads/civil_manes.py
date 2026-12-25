"""Ratfolk manes of docs/concept/frisuren_ratte_automat.png: brushed-back tuft, central crest, braided, shaggy,
side-swept and tied back. The great ears, whiskers and muzzle stay clear."""
import numpy as np

from carved_ratfolk import EAR_MIDDLE, SKULL, ear_frame
from civil_kit import hair_clay, plait, wave_lock
from mm_clay import lock

FUR_MIDDLE = (0, 30, -130)
PELT_OVER_CROWN_FUR = 6.0


def ears_free(clay):
    side, up, facing = ear_frame()
    for mirror in (1, -1):
        flip = np.array((mirror, 1, 1))
        clay.ball(EAR_MIDDLE * flip, (44, 44, 17), "cut", 1.5, turn=(side * flip, up * flip, facing * flip))
        clay.rod(np.array((52, 60, -138)) * flip, (EAR_MIDDLE - facing * 4) * flip, 14, 16, "cut", 1.0)


def pelt(clay, thickness, front=82.0):
    """A layer of longer fur from between the brows over the back of the skull, with a ragged front edge."""
    for centre, radii in SKULL.eggs:
        clay.ball(centre, radii + thickness + PELT_OVER_CROWN_FUR, "add", 4)

    def below_hairline(x, y, z):
        edge = np.interp(z, (-200, -150, -112, -92, -70, 20), (4, 14, 44, 66, front, front + 20))
        ragged = 9.0 * np.abs(np.sin(x / 8.0)) * np.clip((z + 112) / 30, 0, 1)
        return (y - edge - ragged) * 0.8

    clay.carve(below_hairline, how="cut", k=2.0)


def tufts(clay, paths, wide, high, mirror=True):
    for points in paths:
        for side in ((points, [(-x, y, z) for x, y, z in points]) if mirror and any(p[0] for p in points) else (points,)):
            lock(clay, [(*p, w, h) for p, w, h in zip(side, (wide * 0.55, wide, 0.7), (high * 0.7, high, 0.7))], FUR_MIDDLE, ridge=0.7)


def tuft(hat):
    """A short shock of fur brushed back between the ears."""
    clay = hair_clay(long=True)
    pelt(clay, 3.0)
    tufts(clay, ([(0, 88, -74), (0, 134, -96), (0, 128, -156)], [(10, 88, -76), (16, 126, -100), (20, 118, -152)], [(20, 86, -84), (28, 114, -110), (30, 100, -162)],
                 [(0, 100, -98), (4, 136, -128), (6, 116, -186)], [(14, 98, -106), (20, 126, -144), (18, 96, -196)], [(30, 82, -112), (36, 100, -150), (32, 72, -192)],
                 [(8, 96, -138), (10, 112, -176), (10, 72, -212)], [(26, 84, -150), (30, 88, -188), (26, 48, -210)], [(4, 76, -172), (6, 68, -206), (4, 30, -212)]), 11, 7)
    ears_free(clay)
    return clay


def crest(hat):
    """A tall ridge of spikes from the brow that runs down the neck as a long mane."""
    clay = hair_clay(long=True)
    pelt(clay, 3.0)
    for y0, z0, y1, z1, wide in ((86, -70, 142, -74, 13), (96, -86, 170, -94, 15), (100, -104, 188, -126, 17), (100, -124, 186, -164, 18),
                                 (94, -144, 168, -200, 18), (80, -162, 136, -226, 18), (62, -176, 92, -240, 17), (40, -184, 48, -242, 17)):
        for x, lean in ((0, 0), (9, 1), (-9, -1)):
            lock(clay, [(x, y0 - 10, z0, wide * 0.7, 8), (x + lean * 4, (y0 + y1) / 2 - abs(x), (z0 + z1) / 2, wide * 0.7, 8),
                        (x * 1.5 + lean * 6, y1 - abs(x) * 3, z1 + x * 0.3, 0.7, 0.7)], (x - 60 if x <= 0 else x + 60, y0, z0), ridge=0.7)
    for x, z, length in ((0, -200, -112), (16, -194, -96), (-16, -194, -100), (32, -180, -74), (-32, -180, -78), (44, -162, -50), (-44, -162, -54)):
        wave_lock(clay, [(x * 0.3, 70, -176), (x * 0.8, 30, z - 8), (x, -20, z - 12), (x * 1.1, length + 30, z - 10), (x * 1.25, length, z + 2)], 14, 5, 1.2, x * 0.1,
                  (1.0, 0.0, 0.3), FUR_MIDDLE)
    ears_free(clay)
    return clay


def braided(hat):
    """Fur combed back, two thin braids with brass bands hanging on each side."""
    clay = hair_clay(long=True)
    pelt(clay, 3.5)
    tufts(clay, ([(0, 92, -74), (0, 122, -110), (0, 100, -178)], [(12, 92, -78), (18, 118, -114), (20, 88, -184)], [(26, 86, -90), (32, 102, -126), (30, 68, -192)],
                 [(0, 100, -120), (0, 108, -172), (0, 56, -212)], [(20, 90, -134), (22, 88, -184), (18, 36, -210)], [(38, 64, -146), (40, 52, -184), (30, 8, -202)],
                 [(44, 34, -146), (44, 16, -178), (34, -16, -188)]), 12, 7)
    for side in (1, -1):
        clay.rod((side * 34, 40, -160), (side * 56, 16, -112), 12, 9, "add", 5)
        plait(clay, [(side * 52, 22, -124), (side * 68, -14, -84), (side * 68, -58, -60), (side * 66, -104, -50), (side * 64, -136, -44)], 11, 8, 11, (0, -40, -130), tuft=20.0)
        plait(clay, [(side * 40, 14, -164), (side * 56, -24, -122), (side * 50, -60, -76), (side * 42, -100, -52), (side * 40, -126, -46)], 9, 7, 11, (0, -40, -150), tuft=18.0)
    ears_free(clay)
    return clay


def shaggy(hat):
    """A wild mane of crooked locks falling to the shoulders."""
    clay = hair_clay(long=True)
    pelt(clay, 5.0)
    clay.ball((0, -6, -186), (52, 66, 24), "add", 10)
    tufts(clay, ([(0, 90, -72), (6, 130, -92), (16, 108, -140)], [(16, 90, -78), (30, 126, -106), (50, 98, -138)], [(4, 100, -108), (-8, 138, -132), (4, 108, -188)],
                 [(22, 94, -118), (30, 124, -158), (44, 84, -196)], [(10, 98, -142), (20, 118, -188), (12, 66, -222)]), 14, 8)
    for number, points in enumerate((
            [(20, 96, -100), (44, 100, -134), (52, 66, -188), (62, 20, -200), (58, -30, -204), (74, -76, -196)],
            [(0, 98, -130), (6, 98, -184), (0, 56, -218), (10, 4, -214), (-2, -50, -218), (10, -108, -208)],
            [(18, 90, -144), (30, 76, -200), (22, 32, -216), (38, -16, -212), (28, -70, -214), (40, -120, -200)],
            [(36, 74, -144), (50, 48, -184), (48, 8, -200), (64, -36, -190), (58, -84, -192), (72, -114, -178)],
            [(40, 52, -130), (56, 22, -156), (68, -14, -160), (64, -46, -144), (82, -72, -132), (86, -96, -112)],
            [(34, 46, -110), (54, 16, -106), (58, -18, -92), (76, -44, -90), (70, -76, -68), (84, -100, -56)])):
        for side in (1, -1):
            wave_lock(clay, [(side * x, y - (7 if side < 0 else 0), z) for x, y, z in points], 15, 9, 2.0, number * 1.7 + (0 if side > 0 else 2.0), (side, 0.0, 0.4), FUR_MIDDLE)
    ears_free(clay)
    return clay


def side(hat):
    """Long fur swept from one side across the brow and falling past the other cheek."""
    clay = hair_clay(long=True)
    pelt(clay, 3.5)
    for points, widths in (
            ([(34, 82, -92), (8, 124, -68), (-30, 116, -58), (-52, 82, -60), (-58, 48, -76)], [7, 17, 18, 12, 1]),
            ([(36, 82, -104), (10, 136, -92), (-34, 130, -80), (-62, 90, -88), (-68, 40, -100), (-64, 0, -98)], [8, 17, 19, 16, 10, 1]),
            ([(38, 78, -124), (14, 132, -124), (-30, 132, -112), (-62, 90, -124), (-66, 34, -140), (-58, -26, -142), (-62, -74, -124)], [8, 17, 19, 17, 15, 10, 1]),
            ([(36, 78, -148), (10, 120, -160), (-28, 112, -162), (-54, 66, -172), (-52, 10, -184), (-42, -44, -188), (-46, -96, -180)], [8, 16, 18, 17, 15, 10, 1]),
            ([(30, 74, -168), (6, 98, -190), (-20, 74, -206), (-30, 24, -212), (-22, -30, -210), (-24, -92, -204)], [8, 16, 18, 16, 10, 1]),
            ([(32, 80, -136), (42, 76, -176), (30, 40, -204), (14, -6, -208), (6, -56, -204)], [7, 14, 16, 12, 1]),
            ([(32, 90, -88), (48, 92, -122), (48, 60, -176), (38, 26, -196), (34, -10, -192)], [6, 11, 13, 9, 1])):
        lock(clay, [(*p, w, w * 0.6) for p, w in zip(points, widths)], FUR_MIDDLE)
    ears_free(clay)
    return clay


def tied(hat):
    """Fur drawn up into a top knot with a brass ring and tied again in the neck."""
    clay = hair_clay(long=True)
    pelt(clay, 3.0)
    knot = np.array((0.0, 36.0, -200.0) if hat else (0.0, 122.0, -140.0))
    for points in ([(0, 88, -74), (0, 106, -100)], [(14, 90, -80), (14, 108, -108)], [(28, 84, -94), (22, 102, -120)], [(38, 66, -136), (22, 92, -146)],
                   [(36, 40, -166), (16, 82, -172)], [(16, 30, -188), (10, 76, -182)]):
        for mirror in (1, -1):
            lock(clay, [(*(np.array(p) * (mirror, 1, 1)), w, h) for p, w, h in zip([*points, tuple(knot)], (7, 11, 6), (4, 7, 5))], FUR_MIDDLE)
    if not hat:
        clay.ball(knot, (17, 15, 17), "add", 3)
        for x, back in ((0, 0), (12, 6), (-12, 6)):
            lock(clay, [(0, 124, -140, 10, 9), (x * 0.6, 158, -150 - back, 17, 11), (x, 152, -192 - back, 15, 9), (x * 1.3, 118, -222, 10, 6), (x * 1.5, 80, -228, 1, 1)], (0, 100, -170))
    tail = np.array((0.0, 36.0, -200.0))
    for points in ([(3, 90, -160), (4, 64, -196)], [(22, 80, -156), (14, 56, -192)], [(36, 54, -166), (18, 40, -194)]):
        for mirror in (1, -1):
            lock(clay, [(*(np.array(p) * (mirror, 1, 1)), w, h) for p, w, h in zip([*points, tuple(tail)], (8, 12, 7), (5, 7, 6))], FUR_MIDDLE)
    for x, sway, phase in ((0, 5, 0.0), (15, 8, 1.8), (-15, 8, 3.6)):
        wave_lock(clay, [(0, 34, -204), (x, 12, -224), (x * 1.5, -30, -222), (x * 1.6, -76, -210), (x * 1.2, -124, -198)], 17, sway, 1.4, phase, (1.0, 0.0, 0.3), (0, -30, -160))
    ears_free(clay)
    return clay


def braid_bands(hat):
    return [((s * x, y, z), (s * -0.1, -1, 0.15), r, 8) for s in (1, -1) for x, y, z, r in ((65, -128, -46, 10.0), (41, -118, -47, 9.0), (68, -40, -70, 12.0))]


def knot_bands(hat):
    low = ((0, 28, -212), (0, -0.7, -0.7), 16.0, 9)
    return [low] if hat else [low, ((0, 136, -142), (0, 1, -0.25), 19.0, 12)]


STYLES = {"mane_r_tuft": (tuft, False), "mane_r_crest": (crest, True), "mane_r_braided": (braided, True, braid_bands), "mane_r_shaggy": (shaggy, True),
          "mane_r_side": (side, True), "mane_r_tied": (tied, True, knot_bands)}

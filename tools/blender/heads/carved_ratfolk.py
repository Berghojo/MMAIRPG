"""Ratfolk: long muzzle, great round ears, whiskers and two front teeth."""
import numpy as np

from carve_kit import eye
from carved import HEAD_MIDDLE, Skull, both_sides, laid, lid_lines, rows
from front_paint import FrontPaint
from mm_clay import Clay, lock

SKULL = Skull(((0, 44, -122), (62, 54, 68)),)
EYE = ((35, 36, -72), 14.0)
WOMAN_LIDS = ([(22, 33), (27, 41), (34, 45.5), (43, 44), (50, 38)], [(22, 33), (28, 29.6), (35, 28.2), (43, 30.5), (50, 38)])
MAN_LIDS = ([(22, 32), (27, 39.4), (34, 44), (43, 43.4), (50, 38)], [(22, 32), (28, 28.8), (35, 27.6), (43, 30), (50, 38)])
EAR_MIDDLE, EAR_FACING = np.array([78.0, 80.0, -136.0]), np.array([0.60, 0.02, 0.80])


def ear_frame():
    n = EAR_FACING / np.linalg.norm(EAR_FACING)
    side = np.cross([0, 1, 0], n)
    side /= np.linalg.norm(side)
    return side, np.cross(n, side), n


def muzzle(brow, lids, tufts):
    clay = Clay((-7, -150, -240), (135, 145, 30), 1.5)
    clay.ball(*SKULL.eggs[0], "add", 4)
    clay.rod((0, 24, -98), (0, 0, -22), 48, 17, "add", 10)
    clay.rod((0, 32, -70), (0, 5, -10), 15, 7, "add", 8)
    clay.ball((36, 8, -98), (30, 32, 40), "add", 14)
    clay.ball((11, -8, -24), (13, 11, 18), "add", 6)
    clay.rod((0, -22, -96), (0, -25, -30), 26, 9, "add", 8)
    clay.rod((0, -14, -130), (0, -170, -146), 50, 54, "add", 16)
    clay.ball((0, 1, -5), (9.5, 7, 8), "add", 1.5)
    clay.soften(1.5)
    for a, b in brow:
        clay.rod(a, b, 6.0, 5.0, "add", 6)
    for a, b in (((0, -17, -8), (13, -20, -18)), ((13, -20, -18), (26, -17, -42)), ((26, -17, -42), (38, -10, -64))):
        clay.rod(a, b, 1.4, 1.1, "cut", 1.0)
    clay.rod((0, -5, 2), (0, -17, -4), 1.0, 1.0, "cut", 0.8)
    clay.rod((6, 1, 3), (9, 3, -4), 2.0, 1.2, "cut", 0.8)
    eye(clay, *EYE, *lids, 2.2)
    axes = ear_frame()
    clay.rod((48, 58, -140), EAR_MIDDLE - axes[2] * 4, 17, 14, "add", 8)
    clay.ball(EAR_MIDDLE, (41, 41, 8), "add", 3, turn=axes)
    clay.ball(EAR_MIDDLE + axes[2] * 8, (36, 36, 9.5), "cut", 1.5, turn=axes)
    for points, wide, high in tufts:
        lock(clay, rows(points, [wide * 0.4, wide, 0.8], [high * 0.5, high, 0.8]), (0, points[0][1] * 0.4, -120), k=1.2)
    return clay


CHEEK_FUR = [([(48, 26, -88), (62, 14, -104), (74, 0, -126)], 9, 5), ([(48, 8, -84), (62, -8, -102), (72, -26, -122)], 10, 5),
             ([(44, -8, -84), (54, -26, -100), (60, -46, -118)], 10, 5), ([(32, -20, -82), (38, -38, -98), (40, -58, -114)], 10, 5),
             ([(14, -28, -82), (16, -46, -92), (15, -66, -104)], 9, 4)]
CROWN_FUR = [([(0, 74, -72), (0, 100, -84), (0, 118, -110)], 10, 6), ([(12, 72, -72), (19, 98, -92), (24, 112, -120)], 10, 6),
             ([(28, 66, -78), (38, 88, -100), (44, 100, -128)], 10, 6), ([(6, 90, -98), (9, 112, -120), (10, 118, -150)], 12, 6),
             ([(24, 84, -110), (31, 100, -138), (34, 98, -168)], 12, 6), ([(0, 92, -132), (0, 104, -162), (0, 92, -196)], 12, 6),
             ([(22, 80, -148), (28, 82, -178), (28, 62, -206)], 12, 6), ([(46, 50, -160), (54, 44, -182), (54, 20, -204)], 12, 6),
             ([(10, 70, -176), (12, 60, -202), (10, 32, -216)], 12, 6)]


def rat_woman():
    return muzzle([((13, 52, -56), (32, 55, -64)), ((32, 55, -64), (50, 46, -86))], WOMAN_LIDS, CHEEK_FUR)


def rat_man():
    return muzzle([((12, 49, -52), (30, 54, -61)), ((30, 54, -61), (52, 47, -84))], MAN_LIDS, CHEEK_FUR + CROWN_FUR)


def fur_shading(p):
    p.tint(p.spot((0, 20), (16, 40)), (1.22, 1.18, 1.16))
    p.tint(p.spot((0, -20), (40, 18)), (1.30, 1.26, 1.22))
    p.tint(p.spot((34, 6), (30, 18)), (1.16, 1.12, 1.10))
    p.tint(p.spot((35, 38), (22, 16)), (0.55, 0.50, 0.52))
    for i in range(26):
        y, x = 66 - i * 6.4, 10 + (i * 17) % 52
        p.tint(p.stroke([(x, y), (x + 5, y - 5), (x + 8, y - 12)], [0.4, 1.6, 0.2], 0.4), (0.80, 0.78, 0.80) if i % 2 else (1.22, 1.20, 1.18))


def paint_rat_woman():
    p = FrontPaint()
    fur_shading(p)
    lid_lines(p, *WOMAN_LIDS, 2.4, 3.0)
    return p


def paint_rat_man():
    p = FrontPaint()
    fur_shading(p)
    lid_lines(p, *MAN_LIDS, 2.2, 1.0)
    p.tint(p.shape([(13, 50), (30, 54), (52, 50), (52, 55), (28, 59), (12, 55)], 1.6), (0.72, 0.69, 0.72))
    return p


def pink_parts():
    clay = Clay((-7, 20, -190), (135, 130, 20), 1.5)
    axes = ear_frame()
    clay.ball(EAR_MIDDLE + axes[2] * 1.2, (36.5, 36.5, 3.0), "add", 0, turn=axes)
    return clay


def nose_tip():
    clay = Clay((-7, -14, -24), (20, 16, 12), 0.75)
    clay.ball((0, 1.2, -4.6), (10.2, 7.4, 8.4), "add", 0)
    clay.rod((6, 1, 4), (9.5, 3, -4), 2.2, 1.2, "cut", 0.6)
    clay.rod((0, -8, 4), (0, 0, 5), 0.9, 0.6, "cut", 0.6)
    return clay


def teeth():
    clay = Clay((-7, -48, -30), (14, -8, 6), 0.75)
    clay.carve(lambda x, y, z: np.maximum(np.maximum(np.abs(x - 4.4) - 3.7 - 0.02 * (y + 40), np.abs(z + 9 + 0.18 * (y + 20)) - 2.2), np.abs(y + 20.5) - 5.5), how="add", k=0)
    clay.soften(0.7)
    return clay


def whiskers():
    clay = Clay((8, -60, -90), (110, 40, 0), 0.75)
    for start, middle, end in (((18, 0, -20), (56, 12, -36), (98, 6, -58)), ((20, -5, -22), (58, 0, -40), (100, -12, -62)),
                               ((20, -10, -24), (56, -12, -42), (92, -32, -62)), ((18, -13, -22), (46, -24, -38), (74, -48, -52))):
        lock(clay, [(*start, 0.9, 0.9), (*middle, 0.8, 0.8), (*end, 0.45, 0.45)], HEAD_MIDDLE, k=0, ridge=0)
    return clay


def hair_tuft_tail():
    """Dark tuft over the brow, hair drawn back between the ears into a low tail."""
    clay = Clay((-80, -140, -290), (80, 160, -10), 1.5)
    for points, widths, heights in (
            ([(0, 72, -66), (0, 104, -58), (0, 118, -90), (0, 110, -146), (0, 78, -186)], [5, 13, 16, 16, 6], [5, 11, 12, 11, 6]),
            ([(8, 72, -68), (18, 98, -64), (24, 110, -96), (24, 102, -148), (10, 74, -188)], [5, 12, 15, 16, 6], [5, 10, 11, 11, 6]),
            ([(20, 70, -72), (34, 88, -80), (40, 96, -112), (38, 84, -156), (12, 66, -190)], [5, 11, 14, 15, 6], [5, 9, 10, 10, 6]),
            ([(30, 60, -150), (42, 52, -168), (36, 50, -186), (10, 60, -196)], [5, 13, 13, 6], [5, 9, 9, 6]),
            ([(0, 66, -190), (6, 80, -214), (10, 50, -236), (12, -10, -238), (8, -70, -222), (4, -122, -208)], [8, 15, 18, 18, 15, 1.5], [7, 11, 12, 12, 10, 2]),
            ([(6, 62, -188), (22, 58, -208), (28, 16, -222), (26, -40, -216), (18, -100, -204)], [7, 13, 16, 14, 1.5], [6, 10, 11, 9, 2])):
        for side in (both_sides(points) if any(p[0] for p in points) else (points,)):
            lock(clay, rows(side, widths, heights), (0, 40, -130))
    clay.rod((0, 66, -184), (0, 66, -198), 13, 14, "add", 1)
    return clay

"""Dwarves: broad faces, heavy noses, thick braids with brass rings."""
import numpy as np

import borrowed_heads
from carved import (HEAD_MIDDLE, Skull, beard_shell, both_sides, common_shading, gentle_brow, laid, lashes, lid_lines, socket, lip_colour, rows, womans_lips)
from front_paint import FrontPaint
from mm_clay import Clay, braid, lock

SKULL = Skull(((0, 58, -112), (74, 78, 86)), ((0, 64, -86), (68, 66, 69)))
WOMAN_LIDS, MAN_LIDS = borrowed_heads.DWARF_WOMAN.lids(), borrowed_heads.DWARF_MAN.lids()
WOMAN_EYE, MAN_EYE = borrowed_heads.DWARF_WOMAN.ball(), borrowed_heads.DWARF_MAN.ball()


def dwarf_woman():
    return borrowed_heads.dwarf_woman(SKULL)


def dwarf_man():
    return borrowed_heads.dwarf_man(SKULL)


def paint_dwarf_woman():
    p = FrontPaint()
    common_shading(p, 41, 1.5, soft=True)
    p.tint(p.spot((44, 4), (26, 20)), (1.05, 0.88, 0.85))
    p.tint(p.spot((0, 0), (15, 11)), (1.05, 0.88, 0.85))
    p.freckles((24, 13), (46, 20), 90, 1.15, (0.66, 0.47, 0.40))
    lid_lines(p, *WOMAN_LIDS, 3.4, 2.0)
    lashes(p, WOMAN_LIDS[0])
    socket(p, 41)
    womans_lips(p)
    gentle_brow(p, 41)
    return p


def paint_dwarf_man():
    p = FrontPaint()
    common_shading(p, 38, 2.0)
    p.tint(p.spot((46, 6), (26, 18)), (1.06, 0.84, 0.80))
    p.tint(p.spot((0, 0), (22, 15)), (1.06, 0.80, 0.75))
    for height, reach in ((72, 24), (80, 32)):
        p.tint(p.stroke([(0, height), (reach * 0.6, height + 2.5), (reach, height - 0.5)], [1.4, 1.6, 0.3], 0.5), (0.70, 0.54, 0.50))
    lid_lines(p, *MAN_LIDS, 3.0, 0.0)
    socket(p, 38)
    lip_colour(p, (-31, -30.4), -44, (27, -36.6), (0.84, 0.52, 0.46), 1.2)
    p.brow([(8, 45.0), (8, 57.0), (28, 64.0), (44, 66.5), (66, 52.0), (56, 48.5), (42, 53.0), (26, 49.5)], 0.35)
    return p


def bushy_brows():
    clay = Clay((-7, 35, -80), (85, 85, 30), 1.0)
    lock(clay, [(7, 51, -14, 5.0, 3), (24, 56, -15, 6.5, 4.5), (42, 57, -23, 6.5, 4.5), (56, 52, -36, 5, 3.5), (67, 44, -52, 0.8, 0.8)], (30, 40, -70), k=0.5)
    return clay


FACE = [(0, 104), (22, 100), (46, 88), (62, 66), (70, 36), (76, 10), (100, 6), (100, -90), (0, -90)]
NAPE = [(-60, 8), (-112, 8), (-122, 44), (-152, 46), (-160, -8), (-190, -36), (-240, -36)]


def hair_parted_braids():
    """Thick hair from a middle parting, two heavy braids before the shoulders."""
    clay = Clay((-150, -190, -270), (150, 180, 40), 1.5)
    SKULL.cap(clay, 9.0, FACE, NAPE)
    clay.ball((0, 0, -178), (74, 84, 34), "add", 8)
    for points, widths, heights in (
            ([(3, 104, -30), (26, 114, -26), (54, 98, -40), (76, 66, -66), (86, 30, -92), (88, 0, -104)], [7, 15, 18, 17, 14, 5], [6, 11, 13, 12, 10, 5]),
            ([(4, 114, -38), (32, 130, -48), (64, 116, -74), (86, 78, -106), (94, 36, -132), (92, 0, -140)], [7, 15, 18, 18, 15, 5], [6, 10, 12, 12, 10, 5]),
            ([(4, 124, -54), (28, 144, -84), (58, 134, -122), (78, 100, -156), (86, 50, -172), (82, 0, -172)], [7, 15, 18, 18, 16, 5], [6, 10, 11, 12, 10, 5]),
            ([(4, 130, -80), (22, 148, -124), (42, 134, -168), (56, 94, -200), (62, 40, -208), (58, -14, -200)], [7, 15, 18, 18, 16, 4], [6, 10, 11, 12, 10, 5]),
            ([(2, 126, -120), (8, 136, -170), (16, 102, -208), (22, 50, -220), (22, -10, -214), (18, -60, -200)], [7, 14, 18, 18, 16, 2], [6, 9, 11, 11, 10, 2]),
            ([(52, 20, -196), (52, -20, -206), (44, -60, -198), (38, -96, -186)], [9, 17, 15, 1.5], [7, 10, 9, 2]),
            ([(80, 10, -160), (80, -30, -172), (68, -66, -170), (58, -100, -160)], [9, 17, 15, 1.5], [7, 10, 9, 2])):
        for side in both_sides(points):
            lock(clay, rows(side, widths, heights), HEAD_MIDDLE)
    for side in (1, -1):
        braid(clay, [(side * 86, 4, -118), (side * 90, -34, -104), (side * 84, -74, -72), (side * 78, -112, -48)], (21, 17), 4, (side * 60, -50, -130))
        lock(clay, [(side * 78, -122, -42, 7, 7), (side * 77, -140, -36, 13, 11), (side * 74, -170, -34, 1, 1)], (side * 70, -140, -90), ridge=0.6)
    return clay


def ring(clay, middle, way, radius, height):
    way = np.array(way, float) / np.linalg.norm(way)
    middle = np.array(middle, float)
    for scale, grow in ((1.0, 0.0), (0.42, 1.8)):
        for end in ((-1, 1) if grow else (0,)):
            c = middle + way * end * height * 0.36
            half = height / 2 * (scale if grow else 1.0) * (0.5 if grow else 1)

            def tube(x, y, z, c=c, half=half, r=radius + grow):
                q = (x - c[0], y - c[1], z - c[2])
                along = q[0] * way[0] + q[1] * way[1] + q[2] * way[2]
                out = np.sqrt(np.maximum(q[0] ** 2 + q[1] ** 2 + q[2] ** 2 - along ** 2, 0))
                return np.maximum(out - r, np.abs(along) - half)

            reach = radius + height
            clay.carve(tube, middle - reach, middle + reach, "add", 0.4)


def rings_woman():
    clay = Clay((40, -150, -90), (115, -85, 0), 1.0)
    ring(clay, (78, -113, -47), (-6, -38, 20), 15.0, 15)
    return clay


def rings_man():
    clay = Clay((-7, -240, -70), (90, -80, 70), 1.0)
    ring(clay, (56, -112, -13), (-2, -40, 4), 12.0, 13)
    ring(clay, (0, -170, 6), (0, -40, -4), 16.5, 15)
    return clay


def hair_slicked_mane():
    """Combed back over the crown in thick strands to a full mane in the neck."""
    clay = Clay((-150, -150, -285), (150, 180, 40), 1.5)
    clay.ball((0, 0, -176), (76, 88, 36), "add", 8)
    SKULL.cap(clay, 8.0, [(0, 92), (26, 92), (50, 88), (62, 66), (68, 40), (78, 16), (100, 10), (100, -90), (0, -90)], NAPE)
    for points, widths, heights in (
            ([(0, 98, -32), (0, 134, -46), (0, 148, -100), (0, 126, -170), (0, 80, -210)], [8, 14, 17, 17, 5], [6, 10, 11, 11, 5]),
            ([(17, 98, -34), (24, 130, -50), (30, 142, -104), (32, 118, -172), (32, 74, -208)], [8, 13, 16, 17, 5], [6, 10, 11, 11, 5]),
            ([(34, 96, -40), (46, 120, -58), (56, 126, -108), (58, 100, -170), (54, 60, -202)], [8, 13, 16, 17, 5], [6, 10, 11, 11, 5]),
            ([(50, 88, -50), (64, 102, -74), (74, 100, -118), (76, 72, -166), (68, 36, -194)], [8, 13, 16, 17, 5], [6, 9, 11, 11, 5]),
            ([(62, 68, -66), (76, 74, -92), (84, 66, -132), (84, 34, -168), (74, 0, -186)], [7, 12, 15, 16, 5], [6, 8, 10, 11, 5]),
            ([(0, 96, -204), (0, 40, -232), (0, -20, -226), (0, -84, -206)], [9, 18, 18, 2], [7, 12, 11, 2]),
            ([(26, 90, -202), (30, 34, -228), (28, -26, -220), (24, -90, -200)], [9, 18, 18, 2], [7, 12, 11, 2]),
            ([(52, 70, -192), (60, 18, -212), (56, -38, -204), (48, -92, -186)], [9, 18, 18, 2], [7, 12, 11, 2]),
            ([(72, 40, -178), (84, -6, -186), (78, -50, -180), (68, -96, -164)], [9, 17, 17, 2], [7, 12, 11, 2]),
            ([(84, 14, -160), (92, -26, -154), (86, -62, -146), (76, -98, -134)], [8, 14, 13, 2], [6, 10, 9, 2])):
        for side in (both_sides(points) if points[0][0] else (points,)):
            lock(clay, rows(side, widths, heights), HEAD_MIDDLE)
    return clay


def beard_braided():
    """Moustache wings, a great braid under the chin and a thin braid on either side."""
    clay = Clay((-125, -235, -170), (125, 60, 70), 1.5)
    beard_shell(clay, dwarf_man(), 11, [(0, -18), (20, -20), (40, -14), (56, 0), (66, 20), (69, 66), (100, 88), (100, -140), (0, -140)],
                [[(0, -30), (14, -30), (24, -36), (14, -42), (0, -43)]], (-104, 0.40), -118)
    clay.soften(1.5)
    for points, widths, heights in (
            ([(74, 58, -84), (81, 14, -84), (84, -24, -84), (74, -64, -70)], [4, 11, 15, 6], [3, 8, 10, 5]),
            ([(62, 4, -62), (72, -20, -62), (70, -54, -54), (58, -90, -34)], [4, 14, 17, 7], [4, 9, 11, 6]),
            ([(50, -12, -44), (56, -36, -38), (50, -68, -26), (34, -104, -8)], [4, 13, 17, 7], [4, 9, 11, 6]),
            ([(36, -40, -28), (38, -60, -18), (30, -88, -6), (16, -116, 4)], [5, 12, 16, 7], [4, 8, 11, 6]),
            ([(14, -46, -14), (16, -64, -6), (12, -90, 4), (6, -120, 6)], [5, 11, 15, 7], [4, 8, 10, 6]),
            ([(76, -40, -96), (72, -76, -86), (52, -106, -56)], [8, 16, 6], [6, 10, 5]),
            ([(1, -20, 2), (14, -22, 10), (32, -36, 0), (52, -56, -20), (66, -64, -36), (76, -54, -50)], [6, 12, 14, 11, 6, 1], [6, 11, 11, 9, 5, 1]),
            ([(2, -16, -2), (18, -14, 0), (38, -26, -12), (56, -44, -28)], [4, 8, 9, 1], [4, 8, 7, 1])):
        for side in both_sides(points):
            lock(clay, rows(side, widths, heights), (0, -30, -90))
    clay.ball((0, -80, -40), (52, 44, 34), "add", 3)
    braid(clay, [(0, -66, 0), (0, -100, 10), (0, -134, 12), (0, -168, 8)], (31, 18), 4, (0, -110, -80), 0.62)
    lock(clay, [(0, -172, 6, 12, 10), (0, -190, 5, 17, 13), (0, -228, 0, 2, 2)], (0, -190, -60), ridge=0.6)
    for side in (1, -1):
        braid(clay, [(side * 66, -44, -46), (side * 62, -76, -26), (side * 57, -108, -14)], (16, 12), 3, (side * 40, -70, -90))
        lock(clay, [(side * 56, -116, -13, 7, 7), (side * 55, -132, -11, 11, 9), (side * 52, -158, -12, 1, 1)], (side * 45, -130, -60), ridge=0.6)
    return clay



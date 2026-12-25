"""Elven hairstyles of docs/concept/frisuren_mensch_elf_zwerg.png: long and straight, braided half-up, angular short,
swept back with braids, braided crown bun, long side braid. The long ears stay free."""
import numpy as np

from carved import ELF_FACE, ELF_NAPE, ELF_SKULL, HEAD_MIDDLE
from civil_kit import falls, hair_clay, on_skull, plait, strands, wave_lock, wave_pair
from mm_clay import lock

SKULL = ELF_SKULL


def ears_free(clay):
    for side in (1, -1):
        clay.rod((side * 72, 20, -121), (side * 164, 98, -159), 19, 9, "cut", 1.0)


def parted_crown(clay, reach):
    """From a middle parting over the temples down to `reach` mm behind the ears."""
    for points in ([(5, 118, -34), (28, 128, -48), (56, 106, -74), (72, 70, -96), reach],
                   [(5, 130, -52), (30, 146, -74), (62, 122, -102), (76, 84, -130), (72, 40, -152)],
                   [(5, 138, -84), (28, 154, -108), (58, 134, -140), (70, 92, -166), (62, 44, -180)],
                   [(4, 140, -118), (20, 146, -150), (38, 122, -184), (46, 78, -200), (40, 34, -202)],
                   [(3, 134, -150), (8, 126, -184), (14, 94, -204), (16, 56, -212), (14, 20, -210)]):
        strands(clay, SKULL, (points,), [6, 13, 14, 12, 7], [4, 8, 8, 7, 5], 2.0)


def long_back(clay, length, sway=0.0, width=19.0):
    """The curtain behind the shoulders."""
    for x, z, phase in ((6, -224, 0.0), (26, -220, 2.0), (46, -212, 4.0), (60, -196, 1.0)):
        path = [(x * 0.6, 108, -188), (x, 60, z + 4), (x * 1.06, -20, z - 6), (x * 1.1, -100, z - 12), (x * 1.1, -180, z - 16), (x, length, z - 12)]
        wave_pair(clay, path, width, sway, 1.8, phase, (1.0, 0.0, 0.3), (0, 20, -130))


def long_straight(hat):
    """Sleek and straight from a middle parting, a broad lock in front of each shoulder."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 5.0, ELF_FACE, ELF_NAPE)
    clay.ball((0, -40, -198), (50, 130, 18), "add", 8)
    parted_crown(clay, (74, 20, -112))
    long_back(clay, -238)
    falls(clay, ([(8, 120, -30), (46, 108, -40), (68, 70, -70), (71, 14, -82), (68, -60, -72), (68, -140, -62), (66, -228, -48)],),
          [6, 14, 18, 17, 18, 17, 1.2], [4, 8, 8, 7, 7, 6, 1])
    falls(clay, ([(14, 120, -40), (54, 108, -60), (72, 66, -96), (70, 10, -104), (66, -50, -96), (64, -130, -82), (58, -206, -62)],),
          [6, 14, 17, 16, 17, 16, 1.2], [4, 8, 8, 7, 7, 6, 1])
    ears_free(clay)
    return clay


def temple_braids(clay, hat):
    """Two braids from the temples to a meeting point at the back of the head."""
    height = -6 if hat else 0
    for side in (1, -1):
        path = on_skull(SKULL, [(side * x, y + height, z) for x, y, z in ((24, 120, -34), (58, 100, -66), (72, 74, -112), (64, 58, -166), (36, 54, -200), (4, 50, -210))],
                        4.0 if hat else 9.0)
        plait(clay, path, 10.5, 8.5, 9)


def half_up(hat):
    """The upper hair braided back from the temples, the rest falling in long soft waves."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 4.5, ELF_FACE, ELF_NAPE)
    clay.ball((0, -40, -196), (52, 120, 20), "add", 8)
    parted_crown(clay, (70, 36, -122))
    long_back(clay, -222, 9.0)
    temple_braids(clay, hat)
    for side in (1, -1):
        wave_lock(clay, [(side * 10, 122, -28), (side * 52, 100, -40), (side * 70, 52, -68), (side * 72, -6, -74), (side * 70, -70, -62), (side * 68, -136, -52), (side * 64, -196, -46)],
                  10.0, 10.0, 1.9, 0.0 if side > 0 else 2.2, (side, 0.0, 0.35))
        wave_lock(clay, [(side * 40, 112, -50), (side * 68, 76, -90), (side * 72, 6, -102), (side * 68, -64, -94), (side * 62, -130, -84), (side * 56, -188, -70)],
                  11.0, 8.0, 1.8, 1.0, (side, 0.0, 0.35))
    ears_free(clay)
    return clay


def angular(hat):
    """Short pointed layers swept across the brow, clipped close behind."""
    clay = hair_clay()
    SKULL.cap(clay, 4.0, ELF_FACE, ELF_NAPE)
    for points, widths, heights in (
            ([(-34, 116, -44), (-16, 142, -20), (20, 134, -12), (50, 108, -26), (72, 66, -40)], [7, 16, 17, 10, 0.6], [5, 10, 9, 6, 0.6]),
            ([(-40, 122, -56), (-20, 154, -40), (24, 152, -30), (60, 122, -44), (80, 84, -58)], [7, 16, 17, 11, 0.6], [5, 10, 9, 6, 0.6]),
            ([(-44, 122, -86), (-20, 158, -66), (28, 160, -60), (64, 134, -70), (86, 104, -86)], [7, 15, 16, 10, 0.6], [5, 9, 9, 6, 0.6]),
            ([(-40, 124, -40), (-26, 134, -16), (2, 118, -10), (22, 94, -16), (36, 76, -24)], [6, 13, 12, 8, 0.6], [4, 8, 7, 4, 0.6]),
            ([(-30, 128, -110), (-4, 160, -100), (36, 152, -112), (66, 122, -136), (84, 100, -164)], [7, 15, 16, 10, 0.6], [5, 9, 9, 6, 0.6]),
            ([(-20, 130, -138), (0, 154, -146), (26, 136, -176), (44, 108, -204), (50, 84, -224)], [7, 15, 14, 9, 0.6], [5, 9, 8, 5, 0.6]),
            ([(-38, 116, -44), (-62, 112, -50), (-76, 86, -72), (-78, 56, -92), (-76, 30, -96)], [6, 13, 12, 8, 0.6], [4, 7, 7, 4, 0.6]),
            ([(-42, 122, -74), (-70, 108, -92), (-78, 78, -126), (-72, 52, -156), (-62, 30, -178)], [6, 13, 13, 9, 0.6], [4, 7, 7, 4, 0.6]),
            ([(-36, 128, -106), (-58, 120, -142), (-60, 86, -182), (-48, 54, -200), (-34, 26, -208)], [6, 13, 13, 9, 0.6], [4, 7, 7, 4, 0.6]),
            ([(-6, 134, -142), (-18, 114, -190), (-14, 76, -212), (-6, 38, -214), (2, 6, -206)], [7, 14, 14, 9, 0.6], [5, 8, 8, 5, 0.6]),
            ([(18, 130, -146), (38, 104, -186), (40, 70, -200), (30, 36, -208), (22, 6, -200)], [7, 14, 13, 9, 0.6], [5, 8, 7, 4, 0.6]),
            ([(52, 114, -90), (72, 90, -120), (74, 64, -160), (62, 36, -190), (48, 6, -196)], [6, 13, 13, 9, 0.6], [4, 7, 7, 4, 0.6])):
        lock(clay, [(*p, w, h) for p, w, h in zip(points, widths, heights)], HEAD_MIDDLE)
    falls(clay, ([(62, 70, -66), (68, 34, -76), (66, 6, -72), (62, -22, -58)],), [7, 8, 6, 0.6], [4, 5, 4, 0.6])
    falls(clay, ([(40, 30, -182), (38, -6, -188), (26, -36, -180), (20, -56, -168)],), [9, 10, 7, 0.6], [6, 6, 4, 0.6])
    ears_free(clay)
    return clay


def swept_braids(hat):
    """A high sweep back from the brow, two braids along each side and straight hair to the shoulder blades."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 5.0, ELF_FACE, ELF_NAPE)
    clay.ball((0, -40, -198), (50, 120, 18), "add", 8)
    for points, widths, heights in (
            ([(8, 112, -28), (10, 150, -20), (10, 172, -62), (8, 158, -130), (6, 118, -188)], [8, 17, 20, 17, 6], [6, 12, 12, 10, 6]),
            ([(28, 108, -32), (36, 140, -28), (36, 162, -72), (30, 148, -136), (20, 108, -192)], [8, 16, 18, 16, 6], [6, 11, 11, 9, 6]),
            ([(-14, 112, -30), (-18, 148, -22), (-20, 168, -68), (-18, 152, -134), (-12, 110, -190)], [8, 16, 19, 16, 6], [6, 11, 11, 9, 6]),
            ([(-34, 104, -36), (-46, 132, -36), (-50, 144, -80), (-42, 132, -140), (-30, 98, -188)], [7, 14, 17, 15, 6], [5, 9, 10, 8, 6])):
        lock(clay, [(*p, w, h) for p, w, h in zip(points, widths, heights)], HEAD_MIDDLE)
    for side in (1, -1):
        for points, out in ((((34, 104, -38), (62, 92, -66), (76, 76, -112), (70, 66, -160), (40, 66, -198), (10, 66, -208)), 8.0),
                            (((46, 94, -44), (68, 72, -76), (80, 56, -116), (72, 40, -166), (50, 24, -190)), 7.0)):
            path = on_skull(SKULL, [(side * x, y, z) for x, y, z in points], out - (4 if hat else 0))
            plait(clay, path, 10.5, 8.5, 9)
        plait(clay, [(side * 58, 36, -180), (side * 56, -20, -202), (side * 66, -90, -150), (side * 70, -150, -84), (side * 66, -186, -66)], 12.0, 8.0, 9,
              (0, -40, -150), tuft=24.0)
    long_back(clay, -214, 3.0)
    ears_free(clay)
    return clay


def crown_bun(hat):
    """A thick braid wound round the head and into a tall knot at the back, loose strands at the temples."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 4.5, ELF_FACE, ELF_NAPE)
    parted_crown(clay, (70, 36, -122))
    drop = 0 if hat else 1
    centre = np.array((0.0, 126.0, -194.0) if drop else (0.0, 10.0, -214.0))
    size = 1.18 if drop else 0.8
    clay.ball(centre, (34 * size, 32 * size, 28 * size), "add", 3)
    for radius, depth, start in ((40, 0, 0.0), (26, -18, 0.6), (11, -30, 1.2)):
        turn = np.linspace(start, start + 2 * np.pi, 9)
        ring_path = [tuple(centre + np.array((radius * np.sin(a), radius * 0.95 * np.cos(a), depth)) * size) for a in turn]
        plait(clay, ring_path, 13 * size, 13 * size, int(9 + radius // 6), tuple(centre + (0, 0, 20)), 0.66)
    if not hat:
        for side in (1, -1):
            path = on_skull(SKULL, [(side * x, y, z) for x, y, z in ((8, 132, -36), (52, 114, -60), (72, 86, -106), (58, 86, -160), (26, 104, -186))], 9.0)
            plait(clay, path, 11.0, 10.0, 9)
    for side in (1, -1):
        wave_lock(clay, [(side * 26, 112, -28), (side * 58, 86, -46), (side * 70, 36, -70), (side * 68, -20, -72), (side * 64, -72, -62), (side * 60, -112, -56)],
                  6.5, 7.0, 1.5, 0.0 if side > 0 else 2.2, (side, 0.0, 0.35))
    ears_free(clay)
    return clay


def side_braid(hat):
    """A deep side sweep over the brow and one heavy braid over the left shoulder."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 5.0, ELF_FACE, ELF_NAPE)
    for points, widths, heights in (
            ([(-30, 118, -36), (4, 138, -20), (42, 120, -20), (66, 88, -38), (76, 48, -66), (72, 12, -100)], [7, 17, 20, 18, 14, 8], [5, 11, 11, 10, 8, 5]),
            ([(-30, 128, -52), (6, 154, -46), (50, 134, -52), (76, 96, -74), (84, 50, -110), (72, 8, -130)], [7, 17, 20, 18, 15, 8], [5, 10, 11, 10, 8, 5]),
            ([(-32, 132, -82), (2, 158, -86), (46, 144, -100), (74, 108, -128), (80, 56, -156), (64, 4, -160)], [7, 17, 19, 18, 15, 8], [5, 10, 10, 10, 8, 5]),
            ([(-30, 130, -116), (0, 148, -138), (34, 128, -172), (54, 82, -196), (56, 30, -192), (52, -8, -170)], [7, 16, 19, 18, 15, 8], [5, 9, 10, 10, 8, 5]),
            ([(-32, 126, -38), (-56, 112, -44), (-72, 82, -68), (-76, 40, -102), (-60, 4, -160), (-20, -20, -200)], [6, 13, 14, 13, 13, 9], [4, 8, 8, 8, 8, 6]),
            ([(-34, 130, -70), (-62, 118, -94), (-76, 82, -130), (-66, 40, -176), (-32, 6, -206), (12, -20, -206)], [6, 13, 15, 14, 14, 10], [4, 8, 9, 8, 8, 7]),
            ([(-28, 132, -110), (-44, 116, -164), (-38, 76, -200), (-12, 40, -214), (16, 6, -208), (40, -22, -186)], [6, 14, 16, 15, 14, 10], [4, 8, 9, 9, 8, 7])):
        lock(clay, [(*p, w, h) for p, w, h in zip(points, widths, heights)], HEAD_MIDDLE)
    falls(clay, ([(22, -26, -196), (52, -34, -176), (66, -44, -140), (72, -52, -106)],), [18, 22, 22, 18], [13, 16, 16, 13], (0, -30, -140), False)
    plait(clay, [(50, 20, -156), (72, -34, -116), (78, -92, -74), (76, -150, -56), (68, -206, -34), (64, -236, -28)], 28, 17, 10, (0, -110, -130), 0.7, tuft=32.0)
    wave_lock(clay, [(-24, 118, -26), (-54, 90, -42), (-68, 46, -68), (-68, -10, -72), (-62, -60, -60), (-58, -100, -52)], 6.5, 6.0, 1.4, 1.0, (-1, 0.0, 0.35))
    ears_free(clay)
    return clay


def braid_cuffs(hat):
    return [((side * 68, -188, -64), (side * -0.1, -1, 0.3), 8.0, 9) for side in (1, -1)]


def side_braid_cuffs(hat):
    return [((65, -228, -30), (-0.3, -1, 0.2), 18.0, 11)]


STYLES = {"hair_e_long_straight": (long_straight, True), "hair_e_half_up": (half_up, True), "hair_e_angular": (angular, False),
          "hair_e_swept_braids": (swept_braids, True, braid_cuffs), "hair_e_crown_bun": (crown_bun, True), "hair_e_side_braid": (side_braid, True, side_braid_cuffs)}

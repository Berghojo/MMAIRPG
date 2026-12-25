"""Human hairstyles of docs/concept/frisuren_mensch_elf_zwerg.png: swept back, side crop, high bun, shoulder waves, high
ponytail, curls. `hat` gives the variant for headgear: what sits high moves to the nape or is left out."""
import numpy as np

from carved import HEAD_MIDDLE, HUMAN_SKULL
from carved_styles import MAN_FACE, MAN_NAPE, WOMAN_FACE, WOMAN_NAPE
from civil_kit import curl, falls, hair_clay, strands, wave_lock
from mm_clay import lock

SKULL = HUMAN_SKULL


def short_sides(clay):
    strands(clay, SKULL, ([(62, 72, -66), (71, 58, -88), (72, 34, -98)], [(66, 90, -90), (74, 68, -116), (72, 42, -130)],
                          [(66, 76, -138), (70, 46, -160), (62, 10, -170)], [(56, 84, -172), (56, 40, -188), (44, -6, -186)],
                          [(34, 96, -190), (34, 40, -202), (24, -10, -194)], [(10, 98, -196), (10, 40, -206), (6, -12, -198)]),
            [6, 11, 2], [3, 6, 1.5], 0.8)


def swept_short(hat):
    """A quiff combed up from the brow and back over the crown, short sides."""
    clay = hair_clay()
    SKULL.cap(clay, 4.0, MAN_FACE, MAN_NAPE)
    short_sides(clay)
    falls(clay, ([(6, 106, -30), (10, 138, -20), (-6, 156, -48), (-22, 150, -100), (-24, 122, -168)],), [8, 15, 18, 15, 2], [6, 11, 13, 10, 2], mirror=False)
    falls(clay, ([(24, 104, -32), (32, 134, -22), (18, 156, -54), (6, 150, -112), (4, 112, -188)],), [8, 15, 17, 15, 2], [6, 10, 12, 10, 2], mirror=False)
    falls(clay, ([(40, 100, -38), (54, 122, -34), (48, 142, -70), (36, 132, -126), (26, 96, -186)],), [7, 13, 16, 13, 2], [5, 9, 11, 9, 2], mirror=False)
    falls(clay, ([(-12, 106, -30), (-14, 134, -22), (-32, 146, -52), (-44, 130, -104), (-44, 100, -162)],), [7, 14, 17, 13, 2], [5, 10, 11, 9, 2], mirror=False)
    falls(clay, ([(-32, 102, -36), (-46, 118, -38), (-58, 116, -74), (-64, 100, -118), (-62, 76, -160)],), [6, 12, 14, 11, 2], [5, 8, 9, 7, 2], mirror=False)
    strands(clay, SKULL, ([(50, 98, -48), (66, 88, -90), (68, 60, -154)],), [6, 12, 2], [4, 7, 2], 3.0, mirror=False)
    return clay


def side_crop(hat):
    """A pixie cut: deep side parting, one sweeping fringe over the brow, pointed locks before the ears."""
    clay = hair_clay()
    SKULL.cap(clay, 5.0, WOMAN_FACE, WOMAN_NAPE)
    for points, widths, heights in (
            ([(30, 118, -38), (4, 134, -18), (-34, 118, -20), (-60, 88, -36), (-72, 54, -62)], [6, 16, 18, 13, 1.5], [6, 11, 11, 9, 1.5]),
            ([(32, 126, -48), (2, 148, -40), (-40, 138, -40), (-70, 104, -58), (-80, 62, -92)], [7, 16, 19, 15, 2], [6, 10, 11, 9, 2]),
            ([(28, 116, -36), (6, 122, -18), (-16, 110, -18), (-32, 88, -20), (-46, 68, -30)], [5, 11, 11, 8, 0.8], [5, 8, 7, 5, 0.8]),
            ([(32, 134, -64), (-6, 160, -70), (-48, 146, -76), (-76, 110, -98), (-82, 62, -124)], [7, 16, 19, 15, 2], [5, 10, 11, 9, 2]),
            ([(34, 136, -92), (0, 158, -108), (-42, 144, -122), (-70, 108, -148), (-74, 56, -166)], [7, 16, 18, 14, 2], [5, 9, 10, 9, 2]),
            ([(32, 122, -40), (48, 122, -30), (62, 100, -42), (70, 72, -64), (70, 46, -78)], [5, 11, 12, 9, 1], [5, 8, 8, 6, 1]),
            ([(36, 132, -68), (62, 124, -70), (76, 96, -92), (80, 62, -112), (76, 34, -126)], [6, 13, 14, 11, 2], [5, 8, 9, 7, 2]),
            ([(32, 136, -100), (58, 126, -122), (72, 96, -146), (72, 56, -166), (60, 24, -180)], [6, 14, 15, 12, 2], [5, 8, 9, 8, 2]),
            ([(24, 138, -130), (30, 130, -172), (30, 92, -204), (26, 46, -210), (18, 10, -200)], [7, 15, 16, 12, 2], [5, 9, 9, 8, 2]),
            ([(2, 138, -134), (-12, 126, -178), (-14, 88, -208), (-10, 40, -212), (-4, 2, -202)], [7, 15, 16, 12, 2], [5, 9, 9, 8, 2])):
        lock(clay, [(*p, w, h) for p, w, h in zip(points, widths, heights)], HEAD_MIDDLE)
    falls(clay, ([(60, 80, -68), (70, 48, -68), (68, 20, -62), (58, -6, -52)],), [6, 8, 6, 0.8], [4, 5, 4, 0.8])
    falls(clay, ([(48, 40, -172), (46, 6, -184), (34, -28, -178), (26, -44, -166)],), [9, 11, 8, 1], [6, 6, 4, 1])
    return clay


def temple_strands(clay):
    for side in (1, -1):
        wave_lock(clay, [(side * 22, 112, -26), (side * 60, 82, -42), (side * 71, 36, -66), (side * 68, -16, -68), (side * 64, -62, -52), (side * 62, -92, -48)],
                  7.0, 5.0, 1.6, 0.0 if side > 0 else 2.0, (side, 0.0, 0.35))


def drawn_back(clay, tie):
    for points in ([(3, 118, -36), (8, 148, -86), (5, 142, -148)], [(22, 114, -40), (32, 140, -90), (20, 138, -152)], [(42, 102, -48), (52, 122, -98), (32, 130, -158)],
                   [(55, 84, -56), (66, 100, -106), (40, 118, -166)], [(62, 62, -70), (72, 74, -118), (44, 104, -174)], [(66, 40, -100), (72, 50, -138), (42, 88, -182)],
                   [(62, 20, -140), (60, 38, -166), (32, 76, -190)], [(44, -10, -168), (42, 30, -188), (20, 74, -200)], [(18, -14, -178), (16, 30, -202), (8, 70, -204)]):
        strands(clay, SKULL, ([*points, (points[0][0] * 0.08, *tie)],), [7, 13, 11, 4], [4.5, 8, 7, 5], 1.2)


def bun(hat):
    """Drawn into a knot at the back of the crown (under a hat: in the nape), two loose waves at the temples."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 4.0, WOMAN_FACE, WOMAN_NAPE)
    drawn_back(clay, (8, -200) if hat else (114, -180))
    centre = np.array((0.0, 0.0, -216.0) if hat else (0.0, 128.0, -188.0))
    size = 0.82 if hat else 1.0
    clay.ball(centre, (29 * size, 25 * size, 25 * size), "add", 2)
    for twist, lift in ((1, 0.0), (-1, 9.0)):
        ring_path = [(-28, -8, 6, 7), (-24, 16, 2, 12), (0, 26, 0, 13), (25, 14, -4, 13), (23, -12, -6, 10), (2, -20, -4, 4)]
        lock(clay, [(*(centre + np.array((twist * x, y * twist + lift * 0.4, z - lift)) * size), w * size, w * size * 0.85) for x, y, z, w in ring_path],
             tuple(centre + (0, 0, 14)))
    temple_strands(clay)
    return clay


def waves(hat):
    """Thick shoulder-long hair in heavy waves from a parting left of the middle."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 8.0, MAN_FACE, MAN_NAPE)
    clay.ball((0, -20, -186), (66, 92, 30), "add", 10)
    for side in (1, -1):
        clay.ball((side * 66, -26, -130), (26, 74, 40), "add", 12)
    for points, width, sway, phase in (
            ([(16, 120, -34), (-14, 152, -26), (-56, 136, -40), (-86, 92, -64), (-90, 30, -86), (-92, -40, -84), (-88, -108, -78), (-78, -158, -62)], 21, 13, 0.0),
            ([(18, 122, -36), (46, 150, -32), (74, 124, -46), (90, 72, -72), (88, 10, -86), (94, -52, -82), (86, -112, -72), (72, -160, -58)], 21, 13, 2.1),
            ([(14, 142, -66), (-30, 166, -72), (-72, 140, -92), (-94, 80, -112), (-96, 14, -122), (-98, -56, -122), (-88, -120, -112), (-68, -170, -104)], 23, 15, 1.0),
            ([(18, 142, -68), (54, 162, -78), (82, 126, -96), (96, 66, -114), (92, 0, -122), (100, -64, -118), (84, -124, -110), (62, -170, -104)], 23, 15, 3.3),
            ([(10, 146, -102), (-30, 164, -116), (-66, 132, -140), (-86, 72, -158), (-86, 4, -168), (-90, -66, -166), (-72, -132, -170), (-48, -182, -176)], 24, 14, 2.6),
            ([(14, 148, -104), (48, 158, -122), (74, 124, -146), (88, 62, -160), (86, -8, -168), (86, -78, -168), (68, -136, -176), (40, -180, -186)], 24, 14, 4.7),
            ([(8, 146, -132), (-22, 144, -178), (-48, 98, -208), (-56, 30, -216), (-52, -36, -220), (-58, -96, -218), (-40, -146, -222), (-26, -188, -222)], 25, 12, 0.6),
            ([(12, 148, -134), (32, 140, -180), (52, 92, -210), (52, 22, -220), (58, -42, -222), (46, -102, -220), (34, -150, -222), (20, -190, -224)], 25, 12, 3.9),
            ([(2, 144, -144), (-4, 120, -194), (0, 64, -224), (4, 0, -232), (-4, -62, -232), (4, -112, -230), (-2, -156, -228), (0, -196, -226)], 25, 12, 5.2)):
        wave_lock(clay, points, width, sway, 1.7, phase, (1.0, 0.0, 0.4))
    wave_lock(clay, [(14, 118, -30), (-18, 124, -14), (-52, 100, -18), (-70, 68, -36), (-78, 26, -56), (-78, -26, -54)], 14, 8, 1.4, 0.4)
    wave_lock(clay, [(20, 120, -34), (46, 124, -20), (66, 96, -26), (76, 60, -44), (82, 16, -58), (80, -30, -56)], 12, 8, 1.4, 2.4)
    return clay


def high_pony(hat):
    """Combed up into a tail held by a brass cuff (under a hat: tied in the nape), loose waves at the temples."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 4.5, WOMAN_FACE, WOMAN_NAPE)
    drawn_back(clay, (6, -200) if hat else (130, -184))
    temple_strands(clay)
    root = (0, 6, -206) if hat else (0, 134, -192)
    spine = ([(0, 6, -204), (0, 8, -228), (0, -30, -250), (0, -84, -256), (0, -140, -258), (0, -196, -262)] if hat else
             [(0, 136, -190), (0, 176, -222), (0, 152, -256), (0, 76, -268), (0, -36, -262), (0, -156, -262)])
    clay.ball(root, (19, 19, 19), "add", 2)
    for across, deep, width, sway, phase in ((0, 0, 27, 12, 0.0), (32, 4, 23, 15, 1.6), (-32, 4, 23, 15, 3.4), (18, -12, 22, 13, 4.6), (-18, -12, 22, 13, 2.4), (0, 12, 20, 12, 5.4)):
        shares = np.linspace(0, 1, len(spine))
        path = [(x + across * min(1.0, share * 2.2), y - abs(across) * share * 0.6, z + deep * min(1.0, share * 2)) for (x, y, z), share in zip(spine, shares)]
        wave_lock(clay, path, width, sway, 1.8, phase, (1.0, 0.0, 0.5), (0, path[2][1], -190))
    return clay


def curls(hat):
    """A short mop of curls, fuller on top and falling onto the brow."""
    clay = hair_clay()
    SKULL.cap(clay, 6.0, MAN_FACE, MAN_NAPE)
    golden = np.pi * (3 - np.sqrt(5))
    count = 78
    for k in range(count):
        high = 1 - 1.55 * (k + 0.5) / count
        round_ = np.sqrt(max(0.0, 1 - high * high))
        way = np.array((round_ * np.cos(k * golden), high, round_ * np.sin(k * golden)))
        base = SKULL.onto(HEAD_MIDDLE + way * 100, 0.0)
        x, y, z = base
        bare_face = z > -96 and y < 112 - 0.012 * x * x
        behind_ear = abs(x) > 52 and y < 40 and z < -96
        low_nape = y < 2 - min(0.0, z + 160) * 0.3
        if bare_face or low_nape or behind_ear:
            continue
        top = np.clip((y - 40) / 80, 0, 1)
        curl(clay, SKULL.onto(base, 7.0 + 9.0 * top), base - HEAD_MIDDLE, 11.0 + 3.0 * top, 6.6 + 1.2 * top, turn=k * 2.4)
    for x, y, z, radius in ((-32, 108, -24, 12), (-6, 114, -16, 13), (21, 110, -19, 12), (44, 99, -34, 11), (-52, 94, -40, 11)):
        curl(clay, (x, y, z), (x * 0.2, 0.3, 1.0), radius, 6.6, turn=x * 0.1)
    return clay


def bun_cuffs(hat):
    return [((0, 4, -210), (0, -0.3, 1), 15.0, 8)] if hat else [((0, 118, -180), (0, 1, -0.9), 20.0, 9)]


def pony_cuffs(hat):
    return [((0, 8, -222), (0, 0.1, -1), 20.0, 12)] if hat else [((0, 150, -204), (0, 1, -1), 20.0, 12)]


STYLES = {"hair_h_swept_short": (swept_short, False), "hair_h_side_crop": (side_crop, False), "hair_h_bun": (bun, True, bun_cuffs),
          "hair_h_waves": (waves, True), "hair_h_high_pony": (high_pony, True, pony_cuffs), "hair_h_curls": (curls, False)}

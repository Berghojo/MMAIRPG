"""Dwarven hairstyles of docs/concept/frisuren_mensch_elf_zwerg.png: short textured, shaved sides with a braided crest,
thick swept back, twin braids, braided crown, tied-back curls; braids held by brass cuffs."""
import numpy as np

from carved import HEAD_MIDDLE
from carved_dwarves import FACE, NAPE, SKULL
from civil_kit import falls, hair_clay, on_skull, plait, strands, wave_lock, wave_pair
from mm_clay import lock


def short_sides(clay, out=2.0):
    strands(clay, SKULL, ([(68, 66, -68), (78, 54, -90), (80, 32, -100)], [(72, 84, -92), (80, 64, -118), (78, 38, -132)],
                          [(70, 70, -140), (74, 44, -162), (66, 10, -172)], [(58, 80, -174), (58, 40, -190), (46, -4, -188)],
                          [(34, 94, -192), (34, 40, -204), (26, -8, -196)], [(10, 96, -198), (10, 40, -208), (6, -10, -200)]),
            [6, 11, 2], [3, 6, 1.5], out)


def textured(hat):
    """Short sides, a tousled top brushed up into points."""
    clay = hair_clay()
    SKULL.cap(clay, 4.0, FACE, NAPE)
    short_sides(clay)
    for x, z, lean, lift in ((-44, -44, -10, 16), (-22, -34, -6, 24), (2, -30, 6, 28), (26, -36, 10, 24), (48, -48, 14, 14),
                             (-52, -78, -12, 14), (-30, -68, -4, 24), (-6, -62, 2, 28), (18, -70, 8, 26), (42, -76, 12, 20), (56, -96, 16, 10),
                             (-46, -110, -8, 14), (-22, -102, -6, 22), (4, -98, 0, 24), (30, -108, 8, 20),
                             (-32, -138, -10, 14), (-6, -134, 0, 18), (22, -140, 8, 14), (-18, -166, -4, 10), (12, -168, 6, 10)):
        root = SKULL.onto((x, 170, z), 1.0)
        middle = SKULL.onto((x + lean * 0.5, 170, z - 12), 9.0 + lift * 0.6)
        tip = SKULL.onto((x + lean * 2.0, 170, z - 34), 4.0) + (lean * 0.8, lift * 1.5, 0)
        lock(clay, [(*root, 7, 5), (*middle, 11, 8), (*tip, 0.8, 0.8)], HEAD_MIDDLE)
    for x, lean in ((-34, -8), (-12, -4), (10, 4), (32, 8)):
        root = SKULL.onto((x, 104, -20), 1.0)
        lock(clay, [(*root, 7, 5), (*(root + (lean * 0.6, 24, 8)), 9, 7), (*(root + (lean * 2.0, 48, -4)), 0.8, 0.8)], HEAD_MIDDLE)
    return clay


def crest_path(hat):
    top = [(0, 108, -28), (0, 138, -60), (0, 146, -112), (0, 128, -162), (0, 92, -196)]
    if hat:
        top = [(0, 24, -214), (0, -10, -222)]
    return top + [(0, 40, -218), (0, -10, -224), (6, -66, -232), (10, -122, -250), (8, -176, -266)]


def crest_braid(hat):
    """Shaved sides, a braid running from the brow over the crown and down the back."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 1.6, FACE, NAPE)
    path = crest_path(hat)
    if hat:
        path = path[1:]
        strands(clay, SKULL, ([(0, 70, -200), (0, 30, -206), (0, 0, -212)],), [10, 16, 12], [5, 9, 8], 2.0, mirror=False)
    else:
        path = list(path)
        strands(clay, SKULL, ([(20, 108, -36), (30, 150, -70), (30, 150, -130), (20, 112, -186), (10, 60, -208)],), [6, 11, 13, 11, 3], [4, 8, 9, 7, 3], 2.0)
    plait(clay, path, 27, 17, 9 if hat else 15, (0, 30, -110), 0.75, tuft=34.0)
    return clay


def crest_cuffs(hat):
    bands = [((7, -86, -237), (0.08, -1, -0.24), 23.0, 10), ((8, -172, -264), (-0.04, -1, -0.3), 18.0, 11)]
    return bands if hat else bands + [((0, 90, -206), (0, -1, -0.45), 26.0, 10)]


def swept_thick(hat):
    """A heavy mane combed back from the brow, thick waves to the shoulders."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 8.0, FACE, NAPE)
    clay.ball((0, 10, -188), (72, 72, 36), "add", 10)
    for points, width, sway, phase in (
            ([(2, 106, -26), (4, 156, -22), (4, 178, -66), (2, 166, -134), (4, 122, -198), (6, 60, -228), (0, -30, -236), (4, -130, -234)], 25, 5, 0.0),
            ([(26, 104, -28), (36, 150, -26), (40, 170, -74), (38, 150, -144), (40, 106, -198), (44, 44, -226), (36, -46, -234), (40, -134, -228)], 23, 7, 1.7),
            ([(-22, 104, -28), (-30, 150, -26), (-36, 170, -74), (-34, 150, -144), (-36, 106, -198), (-42, 44, -226), (-36, -48, -234), (-38, -138, -228)], 23, 7, 3.4),
            ([(46, 96, -36), (64, 136, -46), (76, 140, -94), (74, 112, -154), (74, 62, -190), (76, 6, -206), (66, -60, -218), (64, -140, -216)], 22, 9, 4.4),
            ([(-44, 98, -36), (-62, 136, -46), (-76, 140, -94), (-74, 112, -154), (-74, 62, -190), (-76, 6, -206), (-66, -62, -218), (-62, -144, -216)], 22, 9, 0.8),
            ([(60, 78, -52), (80, 98, -76), (92, 80, -122), (90, 40, -158), (92, -10, -168), (86, -54, -176), (88, -96, -168)], 19, 10, 2.5),
            ([(-60, 78, -52), (-80, 98, -76), (-92, 80, -122), (-90, 40, -158), (-92, -10, -168), (-86, -54, -176), (-88, -96, -168)], 19, 10, 5.0)):
        wave_lock(clay, points, width, sway, 1.8, phase, (1.0, 0.0, 0.5))
    return clay


def twin_braids(hat):
    """Parted in the middle, two heavy braids lying on the chest."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 7.0, FACE, NAPE)
    for points in ([(3, 114, -30), (36, 126, -34), (66, 100, -54), (80, 60, -82), (84, 16, -96)], [(3, 128, -52), (40, 140, -66), (70, 112, -94), (86, 66, -120), (86, 14, -126)],
                   [(3, 136, -86), (36, 144, -108), (64, 118, -142), (78, 70, -160), (80, 14, -150)], [(3, 134, -122), (30, 130, -156), (50, 94, -190), (62, 44, -196), (70, 2, -164)],
                   [(3, 124, -154), (18, 106, -194), (30, 62, -210), (42, 24, -206), (58, -6, -180)]):
        strands(clay, SKULL, (points,), [8, 16, 17, 16, 9], [5, 10, 11, 10, 7], 4.0)
    wave_pair(clay, [(8, 116, -24), (40, 106, -28), (62, 80, -42), (72, 44, -58), (78, 6, -68), (80, -24, -76)], 11, 5.0, 1.5, 0.0)
    for side in (1, -1):
        clay.ball((side * 76, -6, -112), (20, 30, 34), "add", 8)
        plait(clay, [(side * 78, 8, -100), (side * 82, -46, -72), (side * 76, -100, -44), (side * 66, -152, -16), (side * 58, -196, 6)], 25, 19, 9,
              (side * 40, -90, -130), 0.75, tuft=36.0)
    return clay


def twin_cuffs(hat):
    return [((side * 58.5, -190, 3), (side * -0.2, -1, 0.5), 20.0, 13) for side in (1, -1)]


def crown(hat):
    """A thick braid laid round the head like a crown and a braided knot on top."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 5.0, FACE, NAPE)
    for points in ([(8, 112, -30), (12, 146, -62), (8, 140, -130)], [(32, 108, -34), (44, 138, -70), (30, 128, -150)], [(54, 92, -44), (68, 112, -86), (46, 104, -172)],
                   [(70, 66, -66), (82, 72, -112), (60, 76, -182)], [(70, 36, -104), (76, 38, -146), (46, 46, -196)], [(58, 4, -160), (44, 22, -194), (22, 40, -208)],
                   [(22, -10, -184), (16, 20, -204), (8, 46, -210)]):
        strands(clay, SKULL, (points,), [7, 14, 10], [5, 9, 7], 2.0)
    if hat:
        centre = np.array((0.0, -4.0, -214.0))
        clay.ball(centre, (30, 24, 22), "add", 3)
        for radius, depth in ((25, 0), (11, -16)):
            turn = np.linspace(0, 2 * np.pi, 9)
            plait(clay, [tuple(centre + (radius * np.sin(a), radius * 0.85 * np.cos(a), depth)) for a in turn], 12, 12, 9 if radius > 20 else 5, tuple(centre + (0, 0, 20)))
        return clay
    around = [(0, 118, -26), (50, 106, -44), (80, 86, -96), (68, 70, -176), (0, 66, -214), (-68, 70, -176), (-80, 86, -96), (-50, 106, -44), (0, 118, -26)]
    plait(clay, on_skull(SKULL, around, 11.0), 17, 17, 30, HEAD_MIDDLE)
    centre = np.array((0.0, 140.0, -150.0))
    clay.ball(centre, (40, 28, 44), "add", 4)
    for radius, height in ((33, 4), (17, 24)):
        turn = np.linspace(0, 2 * np.pi, 9)
        plait(clay, [tuple(centre + (radius * np.sin(a), height + 0.25 * radius * np.cos(a), radius * np.cos(a))) for a in turn], 15, 15,
              14 if radius > 20 else 8, tuple(centre - (0, 30, 0)))
    falls(clay, ([(62, 72, -62), (76, 36, -72), (74, 2, -80), (68, -24, -72)],), [5, 7, 5, 0.8], [3, 5, 3, 0.8])
    return clay


def tied_curls(hat):
    """Combed back into a full tail of heavy curls held by a brass band, loose curls at the temples."""
    clay = hair_clay(long=True)
    SKULL.cap(clay, 6.0, FACE, NAPE)
    tie = (0, 8, -208) if hat else (0, 118, -188)
    for points in ([(3, 114, -30), (6, 156, -74), (4, 150, -138)], [(28, 110, -34), (38, 150, -80), (22, 140, -148)], [(52, 96, -46), (66, 122, -90), (38, 120, -160)],
                   [(70, 72, -66), (82, 80, -112), (52, 92, -174)], [(72, 40, -100), (78, 46, -142), (50, 66, -188)], [(64, 4, -154), (54, 26, -186), (32, 50, -202)],
                   [(30, -12, -182), (22, 18, -204), (12, 48, -208)]):
        strands(clay, SKULL, ([*points, (points[0][0] * 0.08, *tie[1:])],), [8, 15, 13, 5], [5, 10, 9, 5], 2.0)
    spine = ([(0, 8, -206), (0, 14, -232), (0, -20, -250), (0, -66, -254), (0, -110, -256), (0, -150, -256)] if hat else
             [(0, 118, -186), (0, 160, -214), (0, 134, -248), (0, 72, -258), (0, 2, -256), (0, -76, -256)])
    clay.ball(spine[0], (24, 24, 24), "add", 3)
    for across, deep, width, sway, phase in ((0, -8, 27, 9, 0.0), (30, 4, 22, 12, 1.6), (-30, 4, 22, 12, 3.4), (16, -20, 20, 11, 4.6), (-16, -20, 20, 11, 2.4)):
        shares = np.linspace(0, 1, len(spine))
        path = [(x + across * min(1.0, share * 2.2), y - abs(across) * share * 0.7, z + deep * min(1.0, share * 2)) for (x, y, z), share in zip(spine, shares)]
        wave_lock(clay, path, width, sway, 2.2, phase, (1.0, 0.0, 0.6), (0, path[2][1], -180))
    for side in (1, -1):
        wave_lock(clay, [(side * 30, 108, -24), (side * 62, 88, -38), (side * 78, 46, -60), (side * 80, -2, -66), (side * 76, -40, -62), (side * 72, -70, -60)],
                  8.0, 7.0, 1.7, 0.0 if side > 0 else 2.0, (side, 0.0, 0.35))
    return clay


def curl_cuffs(hat):
    return [((0, 12, -224), (0, 0.2, -1), 27.0, 12)] if hat else [((0, 138, -200), (0, 1, -0.8), 27.0, 12)]


STYLES = {"hair_d_textured": (textured, False), "hair_d_crest_braid": (crest_braid, True, crest_cuffs), "hair_d_swept_thick": (swept_thick, True),
          "hair_d_twin_braids": (twin_braids, True, twin_cuffs), "hair_d_crown": (crown, True), "hair_d_tied_curls": (tied_curls, True, curl_cuffs)}

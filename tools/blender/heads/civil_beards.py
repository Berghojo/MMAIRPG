"""The four beards of the dwarf row in docs/concept/frisuren_mensch_elf_zwerg.png: short and full, long, braided with
brass cuffs, and a great moustache. Carved on the man's head over both the human and the dwarf face, so the shell covers
either one after the loader has moved it to the chin."""
from carved import HEAD_MIDDLE, beard_shell, both_sides, human_man, rows
from carved_dwarves import dwarf_man
from civil_kit import cuffs, plait, wave_pair
from mm_clay import Clay, lock

BEHIND_CHIN = (0, -40, -90)
FACE_OUTLINE = [(0, -18), (20, -20), (40, -15), (55, -6), (63, 6), (68, 18), (100, 24), (100, -140), (0, -140)]
BROAD_JAW = [(0, -18), (20, -20), (40, -18), (55, -15), (66, -8), (72, 10), (76, 24), (100, 26), (100, -140), (0, -140)]
"""The dwarf's broad cheeks only carry the shell low down: higher up it would stand off the man's face as a slab."""
LIPS_BARE = [[(0, -30), (13, -30), (23, -36), (14, -43), (0, -44)]]


def shell(thickness, low=(-106, 0.40), back=-112):
    clay = Clay((-125, -270, -170), (125, 60, 70), 1.4)
    for head, outline in ((human_man(), FACE_OUTLINE), (dwarf_man(), BROAD_JAW)):
        beard_shell(clay, head, thickness, outline, LIPS_BARE, low, back)
    clay.soften(1.4)
    return clay


def pairs(clay, locks, facing=(0, -30, -90)):
    for points, widths, heights in locks:
        for side in (both_sides(points) if any(p[0] for p in points) else (points,)):
            lock(clay, rows(side, widths, heights), facing)


def moustache(clay, reach=1.0):
    pairs(clay, (([(1, -20, 2), (14, -22, 11), (32 * reach, -34, 1), (50 * reach, -50, -18), (62 * reach, -54, -36), (70 * reach, -44, -46)], [6, 12, 13, 10, 6, 0.8], [6, 10, 10, 8, 5, 0.8]),
                 ([(2, -17, -2), (18, -15, 0), (36, -24, -14), (50, -38, -30)], [4, 8, 8, 0.8], [4, 7, 6, 0.8])), HEAD_MIDDLE)


def jaw_locks(clay, drop):
    pairs(clay, (([(72, 48, -88), (78, 10, -86), (78, -28, -82), (66, -62 - drop * 0.3, -68)], [3, 9, 12, 2], [2, 6, 8, 2]),
                 ([(62, 0, -64), (70, -28, -56), (64, -62, -44), (48, -92 - drop * 0.5, -32)], [4, 12, 14, 2], [3, 8, 9, 2]),
                 ([(48, -16, -44), (54, -44, -34), (46, -76, -22), (30, -106 - drop * 0.7, -10)], [4, 12, 15, 2], [3, 8, 10, 2]),
                 ([(32, -42, -28), (34, -66, -14), (26, -94 - drop * 0.4, -6), (14, -118 - drop, -4)], [5, 12, 15, 2], [4, 8, 10, 2]),
                 ([(10, -48, -14), (12, -70, -2), (9, -98 - drop * 0.4, 2), (4, -124 - drop, -4)], [5, 11, 14, 2], [4, 8, 9, 2]),
                 ([(74, -36, -98), (70, -68, -88), (52, -98 - drop * 0.3, -62)], [7, 13, 2], [5, 9, 2])))


def short():
    """A compact full beard cut round under the chin, with a heavy moustache."""
    clay = shell(8.0, (-106, 0.40))
    jaw_locks(clay, 0)
    moustache(clay, 0.85)
    return clay


def long():
    """A broad beard falling in heavy waves over the chest."""
    clay = shell(10.0)
    clay.ball((0, -92, -34), (50, 46, 32), "add", 5)
    clay.ball((0, -140, -14), (40, 52, 24), "add", 8)
    jaw_locks(clay, 24)
    for points, width, sway, phase in (
            ([(52, -40, -44), (56, -84, -22), (46, -130, -6), (34, -178, 2)], 17, 6, 0.0),
            ([(32, -58, -18), (36, -104, 0), (30, -152, 10), (18, -212, 8)], 19, 7, 2.0),
            ([(12, -62, -6), (14, -112, 10), (10, -168, 18), (3, -240, 10)], 19, 6, 4.0),
            ([(62, -24, -72), (66, -66, -54), (54, -108, -34), (46, -146, -24)], 15, 6, 1.0)):
        wave_pair(clay, points, width, sway, 1.5, phase, (1.0, 0.0, 0.4), BEHIND_CHIN)
    moustache(clay, 1.1)
    return clay


def braided():
    """A full beard ending in three braids held by brass cuffs."""
    clay = shell(10.0)
    jaw_locks(clay, 6)
    clay.ball((0, -88, -34), (50, 40, 32), "add", 4)
    plait(clay, [(0, -78, -6), (0, -108, 8), (0, -142, 14), (0, -178, 14)], 24, 18, 5, (0, -120, -80), 0.66, tuft=40.0)
    for side in (1, -1):
        plait(clay, [(side * 40, -66, -24), (side * 43, -96, -6), (side * 44, -128, 2), (side * 44, -156, 4)], 17, 13, 4, (side * 25, -100, -90), 0.7, tuft=28.0)
    moustache(clay)
    return clay


def braided_cuffs():
    return cuffs(((0, -180, 14), (0, -1, 0.0), 19.0, 14), *(((side * 44, -158, 4), (0, -1, 0.05), 14.0, 12) for side in (1, -1)))


def handlebar():
    """A great moustache with the ends swung out and up."""
    clay = Clay((-7, -80, -90), (90, 24, 34), 1.0)
    for points, widths, heights in (([(0, -19, -4), (13, -22, 0), (29, -32, -10), (46, -39, -20), (62, -34, -28), (70, -18, -32)], [7, 11, 11, 8, 5, 0.8], [6, 8, 8, 6, 4, 0.8]),
                                    ([(1, -27, -7), (15, -31, -5), (30, -42, -16), (44, -48, -26), (56, -46, -34)], [4, 8, 7, 4, 0.8], [4, 6, 5, 3, 0.8]),
                                    ([(2, -16, -8), (16, -14, -8), (32, -22, -18), (44, -28, -30)], [3, 6, 5, 0.8], [3, 5, 4, 0.8])):
        lock(clay, rows(points, widths, heights), HEAD_MIDDLE)
    return clay


STYLES = {"beard_c_short": [(short, None)], "beard_c_long": [(long, None)], "beard_c_braided": [(braided, braided_cuffs)], "beard_c_moustache": [(handlebar, None)]}

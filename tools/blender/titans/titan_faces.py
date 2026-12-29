"""Aetherion's head from the digital clay of the heroes' heads: a stern old face with its own painting, hair, brows and a beard of single strands.
Authored in millimetres from the nose tip (x outward, y up, z forward)."""
import math
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
for folder in ("tools/blender", "tools/blender/heads"):
    sys.path.insert(0, os.path.join(ROOT, folder))
from carve_kit import block, ear, eye, lips, nose  # noqa: E402
from carved import HUMAN_SKULL, common_shading, lid_lines, socket  # noqa: E402
from front_paint import FrontPaint  # noqa: E402
from mm_clay import Clay, lock  # noqa: E402

MIDDLE = np.array([0.0, 40.0, -105.0])
EYE = ((34, 40, -51), 16.5)
LIDS = ([(19, 38.0), (25, 41.0), (33, 41.6), (43, 40.4), (52, 37.0)], [(19, 38.0), (27, 35.2), (35, 34.2), (44, 34.8), (52, 37.0)])
EAR = [(-116, 2), (-122, -12), (-130, -14), (-140, 0), (-152, 30), (-153, 48), (-143, 58), (-126, 53), (-117, 36)]
EAR_HOLLOW = [(-122, 14), (-129, 2), (-143, 28), (-146, 45), (-136, 49), (-126, 41)]
SKIN = np.array((0.74, 0.52, 0.42))


def old_face():
    outline = [(0, 114), (40, 110), (62, 96), (69, 70), (73, 30), (74, 4), (70, -28), (62, -56), (44, -82), (26, -95), (0, -97)]
    side = [(-60, 120), (-32, 108), (-14, 84), (-6, 60), (-5, -60), (-9, -94), (-30, -98), (-112, -66), (-132, -20), (-152, 60), (-110, 120)]
    relief = [(112, (-34, -35, -39, -47, -61, -80, -110)), (84, (-20, -21, -24, -31, -45, -64, -96)), (66, (-9, -8, -9, -15, -28, -52, -87)),
              (55, (-12, -10, -12, -18, -32, -54, -87)), (42, (-20, -30, -43, -45, -49, -62, -86)), (28, (-20, -27, -35, -37, -39, -52, -79)),
              (16, (-20, -24, -28, -26, -30, -46, -77)), (0, (-20, -22, -28, -36, -46, -61, -87)), (-14, (-19, -21, -29, -44, -59, -74, -94)),
              (-28, (-16, -19, -28, -45, -63, -79, -99)), (-46, (-21, -23, -31, -46, -63, -81, -102)), (-62, (-14, -17, -28, -45, -64, -84, -106)),
              (-88, (-13, -16, -30, -50, -70, -92, -114)), (-98, (-19, -23, -36, -56, -76, -98, -118))]
    clay = block(outline, side, relief, HUMAN_SKULL.eggs, [((0, -40, -128), (0, -170, -148), 58, 64)], softness=2.4, cell=1.25)
    nose(clay, [(58, -12), (47, -17), (38, -11), (28, -5.5), (12, -0.8), (1, -1.6), (-7, -5)], [(58, 7.5), (46, 4.6), (28, 5.0), (8, 5.4), (-7, 4.6)], 0.52, (-14, -19),
         ((11.8, -7, -17), (6.0, 6.4, 9.0)), ((6.0, -15.5, -14), (8, -10, -16), 2.3))
    eye(clay, *EYE, *LIDS, 2.6)
    for a, b, ra, rb in (((11, 52, -15), (30, 55.5, -18), 5.6, 6.2), ((30, 55.5, -18), (52, 50.5, -40), 6.2, 4.2)):
        clay.rod(a, b, ra, rb, "add", 5.0)
    clay.rod((22, 29.5, -35), (48, 29.0, -44), 2.6, 1.8, "add", 2.2)
    clay.rod((36, 14, -28), (58, 20, -53), 4.0, 3.5, "add", 14.0)
    clay.rod((18, -4, -23), (31, -22, -31), 3.2, 3.0, "add", 5.0)
    lips(clay, [(0, -32.4, -16.2, 1.8), (6, -32, -16.6, 2.0), (27, -36.6, -31, 1.0)], [(0, -39, -17.2, 3.4), (10, -38.6, -19.2, 3.0), (25, -37.4, -30, 1.2)],
         [(0, -35.4, -13.2), (10, -35.6, -15.6), (29, -37.8, -31)])
    ear(clay, EAR, EAR_HOLLOW, 73, (0.42, 0.04), 8.0)
    wrinkles(clay)
    clay.soften(0.7)
    return clay


def wrinkles(clay):
    front = lambda x, y, z: (z > -78) & (x > -8)
    for line, wide, deep in (([(5.5, 48), (6.6, 56), (5.8, 66)], 2.0, 2.2), ([(11, 57), (12.5, 66)], 1.3, 1.1), ([(0, 74), (18, 76), (40, 73), (56, 66)], 1.9, 1.7), ([(0, 85), (20, 87), (44, 83)], 1.7, 1.5),
                             ([(14, -3), (22, -13), (30, -27), (35, -40)], 1.8, 1.3), ([(20, 33), (30, 28.0), (42, 27.6), (52, 31)], 1.4, 1.6), ([(23, 24.5), (34, 20.5), (46, 22)], 1.2, 1.0),
                             ([(55, 39), (66, 45)], 1.2, 1.3), ([(56, 36.5), (69, 36)], 1.2, 1.4), ([(55, 34), (67, 27)], 1.2, 1.2), ([(53, 31), (62, 19)], 1.0, 0.9), ([(0, 44.5), (8, 46.5)], 1.6, 1.4), ([(20, 45.8), (33, 48.2), (47, 46.0), (54, 41.5)], 1.2, 1.6)):
        clay.groove(line, wide, deep, "front", front)


def paint_face(path):
    """The painting on the front view; the finished texture multiplies it into the skin colour."""
    p = FrontPaint()
    common_shading(p, 40, 1.3)
    lid_lines(p, *LIDS, 2.4, -0.6)
    socket(p, 40)
    p.tint(p.spot((0, 0), (17, 17)), (1.02, 0.88, 0.85))
    p.tint(p.spot((42, 6), (26, 19)), (1.02, 0.89, 0.86))
    p.tint(p.spot((34, 28), (20, 8)), (0.86, 0.68, 0.68))
    dark = (0.66, 0.50, 0.46)
    for line, widths in (([(5.5, 48), (6.6, 56), (5.8, 66)], [0.8, 2.0, 0.5]), ([(0, 74), (18, 76), (40, 73), (56, 66)], [1.8, 1.8, 1.5, 0.3]), ([(0, 85), (20, 87), (44, 83)], [1.6, 1.6, 0.4]),
                         ([(14, -3), (22, -13), (30, -27), (35, -40)], [0.6, 1.3, 1.2, 0.4]), ([(20, 33), (30, 28), (42, 27.6), (52, 31)], [0.4, 1.5, 1.5, 0.4]),
                         ([(23, 24.5), (34, 20.5), (46, 22)], [0.3, 1.1, 0.3]), ([(55, 39), (66, 45)], [1.2, 0.2]), ([(56, 36.5), (69, 36)], [1.2, 0.2]), ([(55, 34), (67, 27)], [1.1, 0.2])):
        p.tint(p.stroke(line, widths, 0.5), dark)
    p.freckles((36, 24), (34, 60), 22, 1.0, (0.88, 0.76, 0.72))
    p.paint(p.shape([(0, -31), (8, -30.4), (28, -37), (12, -42), (0, -42.5)], 0.6), (0.72, 0.50, 0.47))
    p.deepen(40, 97, 0.75)
    grain = np.random.default_rng(9).normal(0, 1, p.hair.shape)
    pores = np.asarray(Image.fromarray(((grain * 24) + 128).clip(0, 255).astype(np.uint8)).resize(p.hair.shape[::-1]), np.float32) / 128
    colour = np.clip(p.colour * SKIN * (0.94 + 0.06 * pores)[..., None], 0, 1)
    colour[:6, -6:] = SKIN * 0.86
    Image.fromarray((colour * 255).astype(np.uint8)).resize((512, 1024), Image.LANCZOS).save(path)
    return p


def strands(clay, rows, facing, ridge=0.8):
    for points, widths, heights in rows:
        lock(clay, [(*q, w, h) for q, w, h in zip(points, widths, heights)], facing, k=0.4, steps=5, ridge=ridge)


def beard():
    """A full beard to the breast: a core and four layers of strands that part, cross and curl, under a swept moustache."""
    clay = Clay((-95, -262, -120), (95, 6, 50), 1.5)
    for centre, radii in (((0, -84, -48), (56, 40, 42)), ((0, -122, -32), (44, 58, 28)), ((0, -178, -20), (24, 50, 16))):
        clay.ball(centre, radii, "add", 10)
    for s in (-1, 1):
        clay.rod((s * 71, 2, -92), (s * 60, -52, -70), 5, 15, "add", 8)
    rows = []
    for layer, (count, reach, low, out, wide) in enumerate(((17, 1.0, 118, 0, 6.4), (15, 0.86, 168, 6, 6.8), (13, 0.66, 214, 12, 6.8), (9, 0.42, 252, 17, 6.4))):
        for k in range(count):
            u = 2 * k / (count - 1) - 1
            sway = math.sin(k * 2.4 + layer * 1.3)
            curl = math.sin(k * 1.7 + layer * 2.1)
            a = u * 1.42 * reach
            root = np.array((math.sin(a) * 70, -38 - 22 * math.cos(a) - 8 * layer + 38 * abs(math.sin(a)) ** 3, -100 + math.cos(a) * (72 + out)))
            end_y = -low + 46 * u * u + 9 * curl
            swing = np.array((math.sin(a) * 1.0, 0, math.cos(a)))
            line = [root]
            for t, belly, side in ((0.28, 10, 1.0), (0.55, 9, -1.0), (0.8, 5, 0.8), (1.0, 2, 1.6)):
                x = root[0] * (1 - 0.62 * t ** 1.4) + sway * side * (4 + 5 * t)
                line.append(np.array((x, root[1] + (end_y - root[1]) * t, root[2])) + swing * (belly + 5 * layer * (1 - t)) + np.array((0, 0, 14 * t + 3 * curl * t)))
            rows.append((line, [wide * w for w in (0.6, 1.0, 0.95, 0.7, 0.08)], [wide * w for w in (0.5, 0.8, 0.75, 0.5, 0.06)]))
    strands(clay, rows, (0, -110, -70))
    for k in range(11):
        x = (k - 5) * 5.0
        rows.append(([(x, -43 - 0.02 * x * x, -20 - 0.02 * x * x), (x * 1.15, -58, -9 - 0.02 * x * x), (x * 1.25 + 3 * math.sin(k * 2.0), -86, 2 - 0.02 * x * x), (x * 1.1, -124 + 6 * math.sin(k * 1.7), 6)], [3.0, 5.0, 5.0, 0.4], [2.6, 4.4, 4.4, 0.4]))
    strands(clay, rows[-11:], (0, -90, -70))
    fine = []
    for k in range(46):
        u = 2 * ((k * 0.6180339887) % 1.0) - 1
        top = -62 - 100 * ((k * 0.7548776662) % 1.0)
        x, long = u * (58 - 0.17 * abs(top + 60)), 46 + 26 * ((k * 0.41) % 1.0)
        z = -104 + 104 * math.sqrt(max(0.0, 1 - (x / 78) ** 2)) + 0.12 * -top
        bend = 5 * math.sin(k * 2.0)
        fine.append(([(x, top, z - 4), (x * 0.96 + bend, top - long * 0.35, z + 5), (x * 0.86 - bend, top - long * 0.7, z + 6), (x * 0.74 + bend, top - long, z + 5)], [1.2, 2.5, 2.1, 0.2], [1.2, 2.4, 1.9, 0.2]))
    strands(clay, fine, (0, -110, -70))
    for s in (-1, 1):
        for x0, y0, x1, y1, tip, wide in ((0, -20, 30, -44, (44, -58, -14), 6.6), (2, -21, 52, -52, (76, -40, -34), 6.4), (3, -25, 46, -62, (66, -62, -30), 6.0), (2, -29, 36, -68, (50, -82, -14), 5.6), (4, -18, 50, -42, (78, -28, -44), 4.6), (1, -33, 24, -66, (32, -88, 2), 4.6)):
            strands(clay, [([(s * x0, y0, 0), (s * (x0 + 14), y0 - 3, 8), (s * (x0 + x1) * 0.62, (y0 + y1) / 2 - 3, 4), (s * x1, y1, -14), (s * tip[0], tip[1], tip[2])], [wide * 0.7, wide, wide, wide * 0.8, 0.4], [wide * 0.7, wide, wide * 0.9, wide * 0.7, 0.4])], (0, -30, -80))
    return clay


def brows():
    clay = Clay((-75, 30, -75), (75, 86, 15), 1.0)
    for s in (-1, 1):
        for k in range(13):
            t = k / 12
            x, y, z = 9 + 45 * t, 53 + 8.5 * math.sin(t * 2.5) - 3 * t, np.interp(t, (0, 0.45, 1), (-8.5, -10.5, -36))
            long = 13 - 3 * t
            rise = 0.75 - 1.1 * t
            strands(clay, [([(s * (x - 3), y - 4 + 2 * (k % 2), z - 2), (s * (x + long * 0.4), y + long * rise * 0.45, z + 3.0), (s * (x + long), y + long * rise * 0.75, z - 1 - 8 * t)], [1.7, 3.0, 0.3], [2.0, 3.6, 0.3])], (0, 50, -80))
    return clay


def side_hair():
    """Grey hair combed back from the temples over the ears down to the collar."""
    clay = Clay((-108, -72, -225), (108, 92, -40), 1.5)
    clay.ball((0, 40, -128), (76, 62, 72), "add", 6)
    clay.carve(lambda x, y, z: z + 104 - 0.35 * (y - 40), (-108, -72, -225), (108, 92, -40), "cut", 3)
    rows = []
    for s in (-1, 1):
        for k in range(9):
            y = 84 - 12.5 * k
            wave = 5 * math.sin(k * 2.2)
            start = -76 if y > 34 else -118 - 0.25 * (34 - y)
            rows.append(([(s * 66, y - 4, start), (s * 78, y - 6 + wave * 0.4, start - 24), (s * 80, y - 18 + wave, -142 - 2 * k), (s * 62, y - 32, -186), (s * 34, y - 42 - wave, -208)], [2.0, 6.6, 7.2, 6.4, 0.6], [1.6, 4.6, 5.4, 4.6, 0.6]))
            rows.append(([(s * 69, y - 9, start - 6), (s * 81, y - 12, start - 30), (s * 83, y - 22 - wave, -150 - 2 * k), (s * 70, y - 38, -190)], [0.8, 2.4, 2.6, 0.3], [0.8, 2.6, 2.6, 0.3]))
        rows.append(([(s * 71, 62, -82), (s * 75, 30, -90), (s * 74, 2, -92), (s * 70, -22, -88)], [4, 8, 7, 3], [2.5, 4.5, 4.0, 2.0]))
        for k in range(7):
            a = 0.3 + 0.42 * k
            rows.append(([(s * math.sin(a) * 74, 20, -128 - math.cos(a) * 74), (s * math.sin(a) * 82, -22, -130 - math.cos(a) * 78), (s * math.sin(a) * 78, -60 - 4 * math.sin(k * 2.0), -132 - math.cos(a) * 74)], [7, 9, 0.6], [5, 6, 0.6]))
    strands(clay, rows, (0, 30, -120))
    return clay

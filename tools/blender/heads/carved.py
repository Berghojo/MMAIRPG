"""The ten heads of docs/concept/koepfe_{frauen,maenner}.png, carved from scratch."""
import math

import numpy as np

import borrowed_heads
from front_paint import FrontPaint
from mm_clay import Clay, braid, curve_points, lock, mirrored, polygon_distance

HEAD_MIDDLE = np.array([0.0, 55.0, -105.0])


def human_woman():
    return borrowed_heads.human_woman(HUMAN_SKULL)


SHADING = 0.5


def common_shading(p, eye, nose_width=1.0, soft=False):
    """Large soft masses every face shares: warm cheeks and nose, cool jaw, darker sides. The heads bring
    their own forms along, so only `SHADING` of it is laid on. `soft`: a young woman's even skin."""
    lined = lambda colour: tuple(1 + (c - 1) * (0.4 if soft else 1.0) for c in colour)
    p.tint(p.spot((38, 6), (28, 22)), (1.03, 0.95, 0.93))
    p.tint(p.spot((0, 0), (11 * nose_width, 11)), (1.04, 0.92, 0.90))
    p.tint(p.spot((14, eye + 6), (12, 13)), (0.80, 0.68, 0.66))
    p.tint(p.spot((0, -46), (24, 7)), (0.88, 0.80, 0.78))
    p.tint(p.spot((0, eye - 20), (5.0 * nose_width, 40)), (1.14, 1.11, 1.09))
    p.tint(p.spot((38, 16), (26, 16)), (1.05, 1.04, 1.03))
    p.tint(p.spot((0, -64), (18, 11)), (1.07, 1.05, 1.04))
    shadow = (0.74, 0.58, 0.52)
    flank = [(4.5, eye - 5), (5, 14), (7, -2), (9, -9), (14, -7), (12, 6), (9, eye - 10)]
    p.tint(p.shape([(x * nose_width, y) for x, y in flank], 2.0), lined((0.82, 0.69, 0.64)))
    underside = [(0, -5.5), (5, -7), (10, -9.5), (9, -16), (4, -20), (0, -20)]
    p.tint(p.shape([(x * nose_width, y) for x, y in underside], 0.9), lined((0.86, 0.74, 0.69)))
    nostril = [(2.6, -9.6), (5.0, -9.0), (7.4, -9.8)]
    p.tint(p.stroke([(x * nose_width, y) for x, y in nostril], [0.6, 1.2, 0.4], 0.6), lined((0.62, 0.46, 0.43)))
    p.tint(p.shape([(0, -43), (15, -42), (18, -46), (8, -49), (0, -49)], 1.6), (0.94, 0.89, 0.87) if soft else (0.80, 0.66, 0.61))
    p.tint(p.shape([(62, 40), (58, 14), (40, -16), (36, -44), (50, -56), (80, -30), (80, 44)], 8.0), (0.91, 0.82, 0.78))
    p.tint(p.shape([(48, 112), (54, 82), (60, 58), (80, 52), (80, 118)], 6.0), (0.82, 0.70, 0.65))
    p.tint(p.shape([(0, -96), (36, -84), (56, -62), (80, -40), (80, -105), (0, -105)], 4.0), (0.72, 0.57, 0.52))
    p.colour = 1 + (p.colour - 1) * SHADING


def lid_lines(p, upper, lower, weight, wing):
    """Dark edge of the upper lid drawn out at the outer corner, fold above it, thin lower edge."""
    ink = (0.17, 0.09, 0.07)
    over = [(x, y + 0.35 * weight) for x, y in upper]
    end = upper[-1]
    p.paint(p.stroke(over + [(end[0] + 6, end[1] + wing)], [weight * w for w in (0.6, 1.0, 1.1, 1.15, 1.2, 0.2)]), ink)
    p.tint(p.stroke([(x + 0.5, y + 6.4) for x, y in upper[1:]] + [(end[0] + 4, end[1] + 3.5)], [0.6, 1.4, 1.5, 1.1, 0.2], 0.4), (0.45, 0.32, 0.29))
    p.tint(p.stroke([(x, y - 0.4) for x, y in lower], [0.5, 0.9, 1.0, 1.1, 0.8], 0.3), (0.50, 0.34, 0.32))


def lashes(p, upper):
    """Dense dark lashes along the upper lid, longest at the outer corner, over a soft shadow."""
    p.tint(p.stroke([(x, y + 2.6) for x, y in upper] + [(upper[-1][0] + 5, upper[-1][1] + 3)], [1.0, 3.0, 4.2, 4.8, 4.6, 1.0], 1.3), (0.62, 0.46, 0.42))
    for (x, y), out, up in zip(upper_edge(upper, 19), np.linspace(-0.6, 5.6, 19), np.linspace(3.2, 4.4, 19)):
        p.paint(p.stroke([(x, y), (x + out * 0.4, y + up * 0.65), (x + out, y + up)], [0.95, 0.6, 0.1], 0.12), (0.10, 0.05, 0.04))


def upper_edge(upper, count):
    xs, ys = zip(*upper)
    across = np.linspace(xs[1], xs[-1], count)
    return list(zip(across, np.interp(across, xs, ys)))


TAUPE = (0.20, 0.20, 0.21)


def gentle_brow(p, eye, soft=1.1, taupe=False):
    """A natural brow above the socket: level at its root, a low arch, a thin end; `taupe` darkens the brows of silver hair."""
    outline = [(x, eye + y) for x, y in ((13, 15.0), (14, 19.8), (29, 22.4), (45, 23.4), (62, 15.6), (46, 19.4), (29, 17.2))]
    if taupe:
        p.brow_tone = TAUPE
    p.brow(outline, soft)


def socket(p, eye):
    """The hollow between brow and eyeball and beside the root of the nose."""
    p.tint(p.spot((17, eye + 6), (8, 11)), (0.82, 0.72, 0.68))
    p.tint(p.stroke([(18, eye + 9), (32, eye + 13), (50, eye + 10)], [3.0, 3.2, 1.6], 2.0), (0.80, 0.66, 0.61))
    p.tint(p.stroke([(7, eye + 6), (6.5, eye - 6), (7, eye - 18)], [2.2, 1.8, 0.6], 1.6), (0.86, 0.75, 0.70))


def lip_colour(p, upper, lower, corner, colour, line=1.3, ink=(0.22, 0.11, 0.10), upper_shade=0.86):
    middle = -32.6 if corner is None else corner[1] + 0.8
    p.paint(p.shape([(0, upper[0]), (3, upper[0] + 0.5), (7, upper[1]), (15, (upper[1] + corner[1]) / 2 + 0.9), corner, (0, middle)], 0.7), [c * upper_shade for c in colour])
    p.paint(p.shape([(0, middle), corner, (19, (lower + corner[1]) / 2 - 0.6), (12, lower + 1.3), (6, lower + 0.2), (0, lower)], 0.9), colour)
    p.tint(p.spot((0, lower + 3.2), (10, 2.6)), (1.16, 1.15, 1.13))
    p.paint(p.stroke([(0, middle), (10, middle + 0.3), corner, (corner[0] + 1.6, corner[1] - 0.6)], [line, line, line * 0.8, 0.2], 0.2), ink)


ROSY = (0.88, 0.53, 0.56)


def womans_lips(p, colour=ROSY):
    """Full soft lips that stay full out to the corners; the mouth line lies where the lips of these heads are cut."""
    corner, middle = (24.5, -32.6), -31.8
    p.paint(p.shape([(0, -24.6), (3, -24.0), (7, -22.8), (13, -24.0), (19, -27.2), (23, -30.8), corner, (0, middle)], 1.1), [c * 0.93 for c in colour])
    p.paint(p.shape([(0, middle), corner, (22, -36.4), (17, -40.4), (11, -42.9), (5, -43.6), (0, -43.6)], 1.2), colour)
    p.tint(p.spot((7, -38.4), (11, 4.0)), (1.14, 1.16, 1.16))
    p.tint(p.spot((0, -47.0), (12, 2.8)), (0.88, 0.80, 0.78))
    p.paint(p.stroke([(0, middle), (10, middle + 0.3), corner], [0.7, 0.8, 0.3], 0.3), (0.46, 0.19, 0.21))


WOMAN_LIDS = borrowed_heads.HUMAN_WOMAN.lids()


def paint_human_woman():
    p = FrontPaint()
    common_shading(p, 44, 0.8, soft=True)
    lid_lines(p, *WOMAN_LIDS, 3.4, 2.0)
    lashes(p, WOMAN_LIDS[0])
    socket(p, 44)
    womans_lips(p)
    gentle_brow(p, 44)
    return p


class Skull:
    """The bare head as a few egg shapes: the head is built on it and hair is laid out over it."""

    def __init__(self, *eggs):
        self.eggs = [(np.array(c, float), np.array(r, float)) for c, r in eggs]

    def onto(self, point, out):
        """The point where the ray from the middle of the head through `point` leaves the skull, `out` mm further."""
        way = np.array(point, float) - HEAD_MIDDLE
        way /= np.linalg.norm(way)
        reach = 0.0
        for c, r in self.eggs:
            a, b = way / r, (HEAD_MIDDLE - c) / r
            half, square = a @ b, a @ a
            root = half * half - square * (b @ b - 1)
            if root > 0:
                reach = max(reach, (-half + math.sqrt(root)) / square)
        return HEAD_MIDDLE + way * (reach + out)

    def cap(self, clay, thickness, face, nape):
        """A hair cap `thickness` mm over the skull. `face`: front outline (half) of what stays bare before the ears, `nape`:
        [(z, y)] lower edge from the ear backwards."""
        for c, r in self.eggs:
            clay.ball(c, r + thickness, "add", 14)
        opening = mirrored(face)
        nz, ny = zip(*sorted(nape))
        clay.carve(lambda x, y, z: np.maximum(polygon_distance(opening, x, y), -100 - z), how="cut", k=1.5)
        clay.carve(lambda x, y, z: (y - np.interp(z, nz, ny)) * 0.8 * np.ones_like(x), how="cut", k=1.5)


HUMAN_SKULL = Skull(((0, 62, -112), (69, 82, 86)), ((0, 72, -86), (62, 70, 70)))


def laid(clay, skull, points, widths, heights, out=3.0, lift=None, ridge=0.75):
    """A lock lying on the skull, its points given roughly and pushed onto the surface."""
    lift = lift or [0] * len(points)
    lock(clay, [(*skull.onto(p, out + l), w, h) for p, l, w, h in zip(points, lift, widths, heights)], HEAD_MIDDLE, ridge=ridge)


def both_sides(points):
    return points, [(-x, *rest) for x, *rest in points]


def hair_ponytail_high():
    """Combed back to a high tail, a fringe swept to one side and a loose strand before each ear."""
    skull = HUMAN_SKULL
    clay = Clay((-125, -200, -275), (125, 190, 30), 1.5)
    skull.cap(clay, 4.0, [(0, 112), (30, 108), (52, 88), (62, 62), (66, 30), (90, 10), (90, -90), (0, -90)],
              [(-60, 25), (-120, 22), (-128, 40), (-150, 40), (-158, 0), (-190, -14), (-240, -14)])
    knot = (0, 126, -196)
    for points in ([(8, 122, -40), (12, 150, -90), (8, 146, -150)], [(26, 116, -42), (34, 142, -92), (22, 142, -152)],
                   [(44, 102, -48), (54, 124, -98), (34, 134, -158)], [(57, 82, -58), (68, 100, -108), (42, 122, -164)],
                   [(63, 60, -72), (74, 74, -118), (46, 108, -172)], [(68, 42, -100), (74, 52, -136), (44, 92, -180)],
                   [(64, 26, -140), (62, 40, -164), (36, 82, -190)], [(48, -6, -160), (46, 30, -186), (22, 80, -200)],
                   [(22, -10, -176), (20, 30, -200), (8, 84, -204)]):
        for side in both_sides(points):
            laid(clay, skull, [*side, (side[0][0] * 0.05, knot[1] - 4, knot[2] + 8)], [6, 11.5, 10, 4], [4.5, 8.0, 7.5, 5], 1.5)
    for points, widths, heights in (
            ([(-4, 118, -34), (24, 120, -22), (58, 98, -36), (78, 66, -72), (84, 46, -104)], [8, 15, 15, 10, 1.5], [6, 10, 10, 7, 2]),
            ([(-6, 126, -42), (30, 134, -36), (68, 110, -58), (82, 80, -96), (80, 66, -126)], [8, 14, 15, 10, 2], [6, 10, 9, 6, 2]),
            ([(0, 113, -31), (24, 104, -17), (48, 82, -24), (66, 58, -48), (71, 46, -64)], [6, 11, 10, 5, 1], [5, 8, 7, 4, 1]),
            ([(-6, 118, -36), (-28, 122, -34), (-56, 102, -48), (-74, 72, -80), (-78, 52, -108)], [7, 11, 12, 9, 2], [5, 8, 8, 6, 2])):
        lock(clay, [(-x, y, z, w, h) for (x, y, z), w, h in zip(points, widths, heights)], HEAD_MIDDLE)
    for side in (1, -1):
        lock(clay, [(side * x, y, z, w, h) for x, y, z, w, h in ((66, 78, -72, 6, 4), (75, 46, -84, 7, 5), (76, 8, -90, 6.5, 4.5), (71, -26, -88, 5, 3.5), (64, -56, -82, 0.8, 0.8))], HEAD_MIDDLE)
    clay.rod((0, 120, -188), (0, 131, -204), 17, 17, "add", 0.5)
    for points, widths in (
            ([(0, 132, -200), (0, 162, -222), (0, 142, -250), (4, 76, -260), (8, -30, -246), (6, -128, -236)], [9, 20, 25, 23, 18, 2]),
            ([(6, 130, -200), (22, 156, -212), (30, 128, -236), (30, 50, -244), (26, -50, -232), (18, -146, -226)], [8, 17, 20, 19, 14, 2]),
            ([(-6, 130, -200), (-22, 156, -212), (-32, 126, -236), (-32, 42, -242), (-26, -66, -232), (-20, -172, -230)], [8, 17, 20, 19, 14, 2]),
            ([(0, 126, -198), (14, 134, -210), (18, 98, -220), (18, 26, -220), (14, -58, -212), (4, -132, -208)], [8, 15, 18, 16, 10, 2]),
            ([(0, 126, -198), (-14, 134, -210), (-20, 92, -220), (-18, 16, -220), (-14, -72, -214), (-6, -154, -212)], [8, 15, 18, 16, 10, 2])):
        lock(clay, [(*p, w, w * 0.62) for p, w in zip(points, widths)], (0, 60, -222))
    return clay


def human_man():
    return borrowed_heads.human_man(HUMAN_SKULL)


MAN_LIDS = borrowed_heads.HUMAN_MAN.lids()


def paint_human_man():
    p = FrontPaint()
    common_shading(p, 42, 1.25)
    lid_lines(p, *MAN_LIDS, 3.2, 0.2)
    socket(p, 42)
    lip_colour(p, (-29.6, -29.0), -41, (28, -35.2), (0.86, 0.56, 0.50), 1.2)
    p.brow([(11, 47.6), (12, 56.6), (30, 60.0), (46, 62.6), (62, 54.0), (45, 54.8), (28, 51.2)], 0.7)
    p.tint(p.stroke([(5, 52), (7, 60)], [0.4, 1.4], 0.5), (0.66, 0.54, 0.52))
    return p


def rows(points, widths, heights):
    return [(*p, w, h) for p, w, h in zip(points, widths, heights)]


def hair_combed_back():
    """Short textured hair combed up from the forehead and back, thick chips over the crown, short nape."""
    skull = HUMAN_SKULL
    clay = Clay((-125, -90, -245), (125, 190, 30), 1.5)
    skull.cap(clay, 6.0, [(0, 104), (24, 110), (46, 100), (60, 76), (63, 44), (69, 12), (90, 6), (90, -90), (0, -90)],
              [(-60, 8), (-112, 8), (-122, 48), (-152, 50), (-158, -4), (-190, -28), (-240, -28)])
    for points, widths, heights in (
            ([(-8, 108, -30), (0, 138, -14), (22, 152, -34), (40, 144, -80), (46, 128, -124)], [7, 14, 17, 15, 2], [5, 11, 12, 9, 2]),
            ([(-4, 112, -34), (-20, 140, -20), (-36, 146, -46), (-48, 134, -92), (-52, 116, -132)], [7, 13, 16, 14, 2], [5, 10, 11, 9, 2]),
            ([(22, 112, -34), (42, 128, -30), (60, 124, -58), (68, 108, -98), (70, 92, -132)], [6, 12, 14, 12, 2], [5, 9, 10, 8, 2]),
            ([(-26, 112, -36), (-46, 122, -36), (-62, 114, -64), (-70, 98, -104), (-72, 80, -136)], [6, 12, 14, 12, 2], [5, 9, 9, 8, 2]),
            ([(-14, 112, -30), (-24, 104, -20), (-32, 92, -24), (-34, 80, -32)], [4, 7, 5, 0.8], [4, 5, 4, 1])):
        lock(clay, rows(points, widths, heights), HEAD_MIDDLE)
    for row, (lift, size) in enumerate(((9, 15), (7, 14), (5, 13))):
        shift = 9 * (row % 2)
        for x0 in (-54, -36, -18, 0, 18, 36, 54):
            x = x0 + shift
            z0, z1 = (-60, -128) if row == 0 else (-104, -176) if row == 1 else (-146, -206)
            if row == 0 and abs(x) > 50:
                continue
            height = lambda z: 200 if z > -150 else 110
            laid(clay, skull, [(x, 160, z0), (x * 1.06, 160 if row < 2 else 90, (z0 + z1) / 2), (x * 1.08 + 5, height(z1) if row < 2 else 30, z1)],
                 [6, size, 1.5], [4, 8, 2], lift * 0.3, [0, lift, lift + 2])
    for points in ([(62, 74, -66), (73, 70, -96), (76, 60, -134), (72, 40, -168)], [(63, 50, -74), (71, 38, -88), (72, 14, -96), (71, 0, -98)],
                   [(66, 96, -80), (74, 86, -116), (72, 64, -160), (62, 36, -190)], [(70, 40, -146), (70, 18, -160), (60, -10, -172), (54, -30, -172)],
                   [(62, 60, -176), (56, 24, -192), (42, -10, -192), (38, -36, -182)], [(38, 84, -196), (32, 36, -206), (22, -8, -200), (18, -38, -188)],
                   [(12, 96, -200), (8, 40, -208), (0, -6, -202), (0, -40, -190)]):
        for side in both_sides(points):
            lock(clay, rows(side, [7, 12, 11, 1.5], [5, 8, 6, 1.5]), HEAD_MIDDLE)
    return clay


SIDEBURN_RUNS_OUT = 26.0


def beard_shell(clay, head, thickness, outline, holes, low, back):
    """A layer over the skin inside the front outline, without the holes; `low`: height of its lower edge under the chin and how
    much it climbs per mm backwards, `back`: how far it reaches towards the ear."""
    w, x, y, z = clay.everywhere()
    points = np.stack([c.ravel() for c in np.broadcast_arrays(x, y, z)], 1)
    away = head.sample(np.stack([np.abs(points[:, 0]), points[:, 1], points[:, 2]], 1)).reshape(clay.d.shape)
    thinning = np.clip((points[:, 2].reshape(clay.d.shape) - back) / SIDEBURN_RUNS_OUT, 0, 1)
    shape = np.maximum(np.maximum(away - thickness * thinning ** 0.6, -away - 6), polygon_distance(mirrored(outline), x, y))
    for hole in holes:
        shape = np.maximum(shape, -polygon_distance(mirrored(hole) if hole[0][0] == 0 else hole, x, y))
    shape = np.maximum(shape, back - z)
    shape = np.maximum(shape, -(y - low[0] + low[1] * (z + 20)))
    slant = back + 14 + 0.30 * (y + 20)
    shape = np.maximum(shape, (slant - z) * 0.9)
    clay.apply(w, shape, "add", 0)


def beard_trimmed():
    """A short full beard cut in planes along the jaw, moustache and chin tuft."""
    clay = Clay((-7, -130, -160), (100, 60, 30), 1.2)
    beard_shell(clay, human_man(), 5.5, [(0, -16), (12, -17), (25, -26), (32, -40), (33, -52), (40, -44), (52, -18), (62, 0), (66, 26), (66, 62), (85, 84), (85, -120), (0, -120)],
                [[(0, -25), (12, -24), (30, -34), (24, -43), (12, -42), (0, -42)]], (-99, 0.42), -110)
    clay.soften(1.0)
    for points, widths, heights in (
            ([(1, -18, -10), (14, -21, -13), (28, -32, -26), (34, -50, -34)], [3, 5.5, 5, 2], [2.5, 4, 3.5, 1]),
            ([(3, -46, -14), (5, -62, -8), (6, -84, -7), (3, -98, -18)], [3, 6, 8, 2], [3, 4, 5, 2]),
            ([(16, -60, -18), (18, -78, -14), (15, -98, -22)], [3, 8, 2], [2, 4.5, 2]),
            ([(32, -56, -34), (32, -76, -34), (26, -94, -36)], [3, 9, 2], [2, 4.5, 2]),
            ([(47, -34, -50), (48, -62, -56), (40, -86, -58)], [3, 9, 2], [2, 4.5, 2]),
            ([(60, -4, -70), (62, -40, -78), (54, -72, -80)], [3, 9, 2], [2, 4.5, 2]),
            ([(70, 52, -90), (71, 18, -92), (69, -16, -98), (62, -52, -100)], [2, 7, 9, 2], [1.5, 4, 4, 2])):
        lock(clay, rows(points, widths, heights), HEAD_MIDDLE)
    return clay


ELF_SKULL = Skull(((0, 64, -110), (66, 82, 85)), ((0, 74, -86), (60, 70, 69)))
ELF_WOMAN_LIDS = borrowed_heads.ELF_WOMAN.lids()
ELF_MAN_LIDS = borrowed_heads.ELF_MAN.lids()


def long_ear(clay, tip, x=66):
    """A leaf-shaped ear drawn out to `tip` (x, y, z)."""
    root = np.array([x, 24.0, -124.0])
    way = np.array(tip, float) - root
    for start, wide, thick, depth in (((0, 0, 0), 15.0, 3.6, 0), ):
        lock(clay, [(x, 0, -118, 5, 4), (x + 5, 12, -122, 13, 5), (*(root + way * 0.28), 18.5, 5.4), (*(root + way * 0.60), 12, 3.8), (*tip, 0.8, 0.8)],
             lambda q: q - np.array([1.0, 0.0, 0.75]), k=1.5, ridge=0.35)
    inner = [root + way * t + np.array([4.6, 0, 3.4]) for t in (0.0, 0.22, 0.45, 0.72)]
    for a, b, ra, rb in zip(inner, inner[1:], (5.0, 7.0, 4.6), (7.0, 4.6, 1.2)):
        clay.rod(a, b, ra, rb, "cut", 1.2)


ELF_WOMAN_EAR, ELF_MAN_EAR = (118, 90, -154), (130, 94, -158)


def elf_woman():
    clay = borrowed_heads.elf_woman(ELF_SKULL)
    long_ear(clay, ELF_WOMAN_EAR, 62)
    return clay


def elf_man():
    clay = borrowed_heads.elf_man(ELF_SKULL)
    long_ear(clay, ELF_MAN_EAR, 62)
    return clay


def paint_elf_woman():
    p = FrontPaint()
    common_shading(p, 45, 0.8, soft=True)
    lid_lines(p, *ELF_WOMAN_LIDS, 3.6, 2.6)
    lashes(p, ELF_WOMAN_LIDS[0])
    socket(p, 45)
    womans_lips(p, (0.86, 0.48, 0.50))
    p.tint(p.stroke([(19, 53), (32, 57.5), (50, 54.5)], [3.0, 6.0, 3.5], 2.2), (0.72, 0.58, 0.54))
    gentle_brow(p, 45, taupe=True)
    return p


def paint_elf_man():
    p = FrontPaint()
    common_shading(p, 44, 1.12)
    lid_lines(p, *ELF_MAN_LIDS, 3.2, 0.8)
    socket(p, 44)
    lip_colour(p, (-29.2, -28.6), -41.6, (26, -35.0), (0.86, 0.60, 0.56), 1.2)
    p.brow([(11, 50.0), (12, 58.0), (30, 62.6), (46, 66.0), (61, 58.6), (45, 58.6), (28, 54.4)], 0.8)
    return p


ELF_FACE = [(0, 116), (24, 112), (44, 98), (57, 74), (62, 40), (66, 14), (90, 10), (90, -90), (0, -90)]
ELF_NAPE = [(-60, 14), (-110, 14), (-120, 40), (-148, 44), (-156, 0), (-190, -30), (-240, -30)]


def elf_crown(clay, skull, tie):
    """Hair drawn from a middle parting over the temples to the back of the head."""
    for points in ([(6, 120, -36), (26, 134, -66), (40, 126, -118), (24, 104, -176)], [(5, 126, -46), (18, 146, -84), (24, 138, -140), (14, 108, -188)],
                   [(22, 114, -40), (46, 112, -66), (60, 100, -118), (38, 84, -178)], [(44, 98, -50), (62, 88, -82), (68, 76, -130), (46, 64, -184)]):
        for side in both_sides(points):
            laid(clay, skull, [*side, (side[0][0] * 0.05, *tie)], [5, 12, 13, 12, 3], [4, 8, 8, 7, 4], 1.5)


def hair_long_swept():
    """Long hair swept back from a high parting, falling behind the shoulders."""
    skull = ELF_SKULL
    clay = Clay((-125, -190, -275), (125, 190, 30), 1.5)
    skull.cap(clay, 5.0, ELF_FACE, ELF_NAPE)
    clay.ball((0, -30, -180), (54, 130, 24), "add", 8)
    for points, widths, heights in (
            ([(2, 114, -32), (18, 136, -20), (44, 132, -46), (62, 108, -92), (66, 78, -140)], [6, 13, 16, 14, 4], [5, 10, 11, 9, 4]),
            ([(-2, 114, -32), (-20, 134, -22), (-46, 126, -48), (-62, 102, -94), (-66, 74, -140)], [6, 13, 16, 14, 4], [5, 10, 11, 9, 4]),
            ([(4, 124, -46), (14, 150, -70), (24, 146, -126), (26, 110, -184)], [6, 14, 16, 8], [5, 9, 9, 6]),
            ([(-4, 124, -46), (-14, 150, -70), (-24, 146, -126), (-26, 110, -184)], [6, 14, 16, 8], [5, 9, 9, 6])):
        lock(clay, rows(points, widths, heights), HEAD_MIDDLE)
    for points in ([(64, 74, -74), (73, 68, -106), (70, 42, -154), (64, -40, -164), (58, -100, -158), (52, -150, -152)],
                   [(58, 96, -130), (64, 50, -170), (54, -10, -188), (48, -70, -184), (42, -124, -178), (38, -176, -172)],
                   [(34, 112, -178), (38, 50, -204), (32, -14, -206), (28, -76, -200), (24, -134, -192), (20, -184, -186)],
                   [(10, 116, -190), (12, 50, -214), (12, -14, -214), (8, -80, -208), (6, -140, -200), (2, -188, -192)]):
        for side in both_sides(points):
            lock(clay, rows(side, [8, 15, 17, 17, 13, 2], [6, 10, 10, 9, 7, 2]), (0, -10, -130))
    for side in (1, -1):
        clay.rod((side * 70, 21, -122), tuple(np.array(ELF_MAN_EAR) * (side * 1.08, 1.03, 1.0)), 17, 8, "cut", 1.0)
        lock(clay, [(side * x, *rest) for x, *rest in ((40, 112, -46, 5, 4), (64, 88, -66, 10, 7), (72, 40, -86, 10, 6), (74, -14, -92, 9, 6), (72, -74, -86, 7, 5), (66, -130, -80, 1, 1))], HEAD_MIDDLE)
    return clay



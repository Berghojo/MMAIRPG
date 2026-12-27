"""Nine automaton heads: the six of the automaton row in docs/concept/frisuren_ratte_automat.png (skull faceplate,
porcelain, heavy visor, angular brass mask, gear crown, engraved mask) and three of gesichter_ratte_automat.png (round
goggles, twin gauges, stacked lenses). Each is a dark core with the common neck joint, plates in the METAL slot, brass
fittings in TRIM and separate optics in GLOW."""
import numpy as np

import carved_automatons as a
from mm_clay import Clay, Relief, curve_points, mirrored, polygon_distance, polyline_distance

SKIN, METAL, TRIM, GLOW = 0, 4, 5, 7
FIXED = 0
CHIN = 82
COLUMNS = (0, 14, 28, 42, 56, 68, 82)
CORE_TRIANGLES, PLATE_TRIANGLES = (4800, 1500, 280), (8400, 2400, 420)
TRIM_TRIANGLES, GLOW_TRIANGLES, NECK_TRIANGLES = (3200, 960, 170), (1000, 320, 70), (2800, 720, 110)


def grid(low=(-7, -105, -205), high=(105, 185, 45), cell=1.2):
    return Clay(low, high, cell)


def shell(clay, outline, depths, thickness=7.0, k=0.4):
    """A plate that follows a table of depths inside its front outline."""
    surface = Relief(COLUMNS, depths)
    front = mirrored(outline)

    def plate(x, y, z):
        over = z - surface(x, y)
        return np.maximum(polygon_distance(front, x, y), np.maximum(over, -over - thickness) * 0.8)

    clay.carve(plate, how="add", k=k)


def box(clay, middle, half, how="add", bevel=4.0, k=0.3):
    middle, half = np.array(middle, float), np.array(half, float)

    def solid(x, y, z):
        q = [np.abs(v - m) - h for v, m, h in zip((x, y, z), middle, half)]
        q = [np.broadcast_to(c, np.broadcast_shapes(x.shape, y.shape, z.shape)) for c in q]
        corner = (q[0] + q[1] + q[2] + 2 * bevel) / np.sqrt(3)
        edges = np.maximum(np.maximum(q[0] + q[1], q[1] + q[2]), q[0] + q[2])
        return np.maximum(np.maximum(np.maximum(q[0], q[1]), q[2]), np.maximum((edges + bevel) / np.sqrt(2), corner))

    clay.carve(solid, middle - half - 6, middle + half + 6, how, k)


def hole(clay, outline, deepest=-75.0):

    def opening(x, y, z):
        return np.maximum(polygon_distance(outline, np.abs(x), y), deepest - z)

    clay.carve(opening, how="cut", k=0.3)


def circle(centre, radius, corners=20):
    turn = np.linspace(0, 2 * np.pi, corners, endpoint=False)
    return [(centre[0] + radius * np.cos(t), centre[1] + radius * np.sin(t)) for t in turn]


def ring_front(clay, centre, radius, tube, z):
    """A ring facing forwards."""
    def torus(x, y, zz):
        return np.hypot(np.hypot(x - centre[0], y - centre[1]) - radius, zz - z) - tube

    clay.carve(torus, (centre[0] - radius - 8, centre[1] - radius - 8, z - 10), (centre[0] + radius + 8, centre[1] + radius + 8, z + 10), "add", 0.4)


def drum(clay, centre, radius, back, front, how="add"):
    """A flat-ended round block facing forwards."""
    def solid(x, y, z):
        return np.maximum(np.hypot(x - centre[0], y - centre[1]) - radius, np.maximum(back - z, z - front))

    reach = radius + 6
    clay.carve(solid, (centre[0] - reach, centre[1] - reach, back - 6), (centre[0] + reach, centre[1] + reach, front + 6), how, 0.4)


def lens(clay, centre, radius, depth):
    clay.ball(centre, (radius, radius, depth), "add", 0)


def strap(clay, points, thick=4.0, wide=1.0, k=0.3):
    path = curve_points(points, 6)
    for start, end in zip(path, path[1:]):
        clay.rod(start, end, thick, thick, "add", k, wide)


def over_the_top(clay, x, thick=5.0):
    strap(clay, [(x, 82, -46), (x, 112, -66), (x, 119, -108), (x, 106, -150), (x, 72, -173), (x, 30, -176)], thick)


def pins(clay, places, radius=3.2):
    for place in places:
        clay.ball(place, radius, "add", 0.4)


def core():
    """The dark works behind the plates."""
    clay = grid(cell=1.5)
    clay.ball((0, 56, -118), (54, 66, 60), "add", 0)
    clay.ball((0, 6, -98), (44, 42, 44), "add", 8)
    clay.rod((0, -40, -92), (0, -54, -60), 24, 14, "add", 6)
    for y in (6, 34, 62, 90):
        clay.groove([(-170, y), (-60, y)], 3.0, 3.0, "side")
    clay.groove([(0, 150), (0, -60)], 3.0, 3.0)
    return clay


def neck_rods():
    clay = grid((-7, -155, -175), (60, 30, -40), 1.2)
    for x, z, top in ((13, -88, -20), (38, -112, 4), (16, -148, 0)):
        clay.rod((x, top, z), (x * 0.9, -150, z - 8), 4.4, 4.4, "add", 0)
        for y in (top - 18, top - 70):
            clay.rod((x * 0.98, y, z - 3), (x * 0.97, y - 12, z - 4), 7.0, 7.0, "add", 0.4)
    return clay


def hubs(clay, x=64, radius=28):
    a.ear_disc(clay, x, radius)


def brass_frame(extra=None, hub_radius=28, straps=(22,)):
    def build():
        clay = grid((-7, -105, -210), (105, 200, 45), 1.2)
        hubs(clay, 58, hub_radius)
        strap(clay, [(58, 46, -138), (44, 46, -166), (22, 46, -176), (0, 46, -179)], 5.0)
        pins(clay, ((24, 46, -182), (42, 46, -172)), 4.0)
        for x in straps:
            over_the_top(clay, x)
        strap(clay, [(62, 42, -112), (64, 66, -92), (54, 92, -56), (30, 108, -38), (0, 112, -34)], 4.5)
        if extra:
            extra(clay)
        return clay

    return build


SKULL_DEPTHS = [(120, (-42, -43, -47, -55, -70, -90, -120)), (88, (-24, -25, -30, -40, -56, -76, -100)), (62, (-14, -15, -18, -28, -46, -66, -92)),
                (44, (-20, -26, -30, -34, -44, -64, -90)), (12, (-12, -15, -22, -32, -46, -66, -92)), (-16, (-14, -16, -24, -38, -54, -72, -96)),
                (-50, (-10, -12, -22, -40, -60, -80, -104)), (-86, (-18, -22, -34, -52, -72, -92, -116))]


def riveted_plate():
    clay = grid()
    shell(clay, [(0, 116), (30, 112), (54, 96), (64, 66), (64, 34), (58, 14), (40, 2), (34, -16), (32, -44), (36, -66), (26, -82), (0, -86)], SKULL_DEPTHS, 8.0)
    hole(clay, circle((29, 42), 19))
    hole(clay, [(-1, 18), (8, 2), (6, -6), (-1, -2)])
    clay.groove([(0, -34), (34, -34)], 3.4, 9.0)
    for x in (4, 14, 24):
        clay.groove([(x, -16), (x, -54)], 2.8, 7.0)
    clay.groove([(0, 118), (0, 66), (10, 56)], 2.4, 3.0)
    clay.groove([(22, 68), (44, 74), (60, 62)], 2.4, 3.0)
    clay.ridge([(6, 58), (24, 66), (44, 62), (58, 48)], 6.0, 3.0, where=a.front(-80))
    clay.ridge([(14, 18), (36, 16), (56, 30)], 5.0, 2.6, where=a.front(-80))
    for x, y in ((10, 92), (40, 84), (56, 52), (26, -70), (8, -76), (48, 16)):
        a.rivet(clay, x, y, 3.0)
    return clay


def skull_eyes():
    clay = grid((8, 18, -75), (52, 68, -15), 1.0)
    lens(clay, (29, 42, -44), 11.5, 10)
    return clay


def skull_fittings(clay):
    ring_front(clay, (29, 42), 19.5, 3.4, -30)


PORCELAIN_DEPTHS = [(118, (-40, -41, -46, -55, -70, -92, -120)), (86, (-22, -23, -28, -38, -54, -76, -100)), (60, (-15, -16, -20, -30, -46, -66, -92)),
                    (44, (-18, -25, -32, -34, -46, -64, -90)), (20, (-12, -19, -24, -32, -46, -64, -90)), (0, (-7, -17, -24, -36, -52, -70, -96)),
                    (-32, (-12, -17, -28, -44, -62, -80, -104)), (-58, (-12, -18, -32, -52, -70, -90, -112)), (-82, (-18, -26, -42, -62, -82, -100, -118))]
ALMOND = [(12, 38), (20, 47), (32, 50), (47, 49), (40, 40), (27, 36)]


def porcelain_plate():
    clay = grid((-80, -105, -140), (80, 135, 40), 1.0)
    shell(clay, [(0, 114), (30, 108), (52, 90), (60, 62), (60, 28), (55, -8), (42, -44), (24, -72), (10, -83), (0, -84)], PORCELAIN_DEPTHS, 6.0)
    hole(clay, ALMOND)
    clay.rod((0, 52, -20), (0, 4, -4), 4.0, 7.0, "add", 5)
    clay.ball((0, 2, -8), (9, 7, 9), "add", 3)
    clay.rod((0, -26, -13), (15, -31, -24), 4.2, 1.6, "add", 2)
    clay.rod((0, -39, -14), (12, -35, -22), 4.6, 1.8, "add", 2)
    clay.groove([(0, -32), (17, -32)], 2.0, 4.0)
    for line in ([(-44, 96), (-30, 84), (-32, 74), (-18, 62)], [(-30, 84), (-12, 90), (-6, 106)], [(24, 100), (30, 80), (48, 70), (60, 72)],
                 [(34, 22), (30, 6), (42, -8), (40, -28)], [(30, 6), (16, -2)], [(-40, 24), (-48, 6), (-34, -18), (-36, -40), (-20, -54)],
                 [(-34, -18), (-16, -18)], [(10, -50), (22, -60), (20, -74)]):
        w, x, y, z = clay.everywhere()
        crack = polyline_distance(line, x, y) - 0.7
        clay.d = np.maximum(clay.d, -np.maximum(crack, -clay.d - 1.8))
    return clay


def almond_eyes():
    clay = grid((6, 26, -60), (54, 60, -10), 1.0)
    shell(clay, [(10, 38), (19, 49), (33, 52), (50, 50), (42, 38), (26, 34), (10, 38)], [(62, (-28, -28, -30, -36, -46, -58, -70)), (20, (-28, -28, -32, -38, -48, -60, -72))], 9.0)
    return clay


def porcelain_fittings(clay):
    strap(clay, [(0, 116, -38), (12, 96, -22), (0, 78, -15)], 2.6)
    strap(clay, [(62, 34, -100), (56, -8, -76), (40, -46, -56), (20, -76, -38)], 4.0)
    pins(clay, ((0, 78, -14),), 4.0)


def visor_plate():
    clay = grid((-7, -105, -190), (105, 160, 40))
    box(clay, (0, 80, -76), (58, 30, 52), bevel=16)
    box(clay, (0, 114, -100), (34, 12, 46), bevel=8)
    box(clay, (0, 41, -40), (60, 13, 24), bevel=6)
    box(clay, (0, -14, -46), (48, 38, 30), bevel=12)
    box(clay, (0, -58, -46), (30, 20, 24), bevel=8)
    box(clay, (52, 8, -76), (10, 42, 24), bevel=4)
    hole(clay, [(10, 33), (10, 49), (50, 50), (49, 34)], -34.0)
    for x in (0, 13):
        clay.groove([(x, -16), (x, -62)], 5.0, 10.0)
    clay.groove([(0, 62), (62, 62)], 3.0, 3.0)
    clay.groove([(0, 20), (62, 20)], 3.0, 3.0)
    clay.ridge([(4, 55), (58, 55)], 5.0, 3.0, where=a.front(-60))
    for x, y in ((10, 102), (44, 98), (52, 70), (20, 70), (40, 10), (40, -34), (22, -70), (54, 40)):
        a.rivet(clay, x, y, 3.4)
    for z, y in ((-50, 90), (-84, 100), (-116, 90), (-60, 64)):
        a.rivet(clay, z, y, 3.4, "side")
    return clay


def slit_eyes():
    clay = grid((6, 26, -60), (56, 56, -12), 1.0)
    box(clay, (30, 41.5, -32), (19.5, 6.5, 6), bevel=2)
    return clay


def visor_fittings(clay):
    strap(clay, [(48, 112, -128), (66, 96, -132), (68, 60, -140), (66, 30, -130)], 8.0)
    strap(clay, [(52, -24, -90), (62, -70, -96), (40, -96, -100), (24, -128, -112)], 7.0)
    box(clay, (64, 88, -132), (12, 8, 14), bevel=3)


BRASS_DEPTHS = [(146, (-52, -60, -74, -90, -106, -124, -140)), (116, (-28, -38, -52, -68, -86, -104, -124)), (78, (-12, -22, -34, -48, -66, -86, -108)),
                (52, (-6, -16, -28, -38, -54, -74, -98)), (38, (-10, -24, -34, -38, -52, -72, -96)), (10, (-2, -16, -30, -42, -56, -76, -98)),
                (-30, (-8, -20, -36, -50, -68, -88, -108)), (-92, (-22, -40, -58, -76, -92, -108, -126))]


def brass_plate():
    clay = grid()
    shell(clay, [(0, 138), (26, 128), (48, 106), (64, 76), (66, 48), (56, 14), (44, -8), (30, -44), (14, -76), (0, -92)], BRASS_DEPTHS, 8.0)
    hole(clay, [(10, 34), (22, 40), (38, 47), (52, 53), (48, 39), (36, 31), (20, 30)])
    clay.ridge([(0, 140), (0, 56)], 7.0, 4.0)
    clay.ridge([(0, 52), (0, -88)], 3.0, 3.0)
    clay.ridge([(4, 44), (20, 50), (40, 57), (62, 62)], 7.0, 4.0, where=a.front(-90))
    clay.groove([(10, 20), (32, 16), (48, -4)], 2.6, 4.0)
    clay.groove([(16, 16), (10, -30), (4, -62)], 2.4, 3.0)
    for x, y in ((52, 80), (40, 2), (10, 108)):
        a.rivet(clay, x, y, 3.0)
    return clay


def brass_eyes():
    clay = grid((6, 24, -60), (58, 60, -8), 1.0)
    shell(clay, [(9, 33), (22, 42), (38, 49), (54, 55), (50, 38), (36, 29), (19, 28), (9, 33)],
          [(62, (-22, -22, -32, -44, -56, -66, -76)), (20, (-18, -22, -36, -44, -58, -68, -78))], 10.0)
    return clay


def gear(clay, centre, outer, hub, teeth, thick=6.0, spokes=6):
    """A toothed wheel facing forwards."""
    def wheel(x, y, z):
        dx, dy = x - centre[0], y - centre[1]
        r, turn = np.hypot(dx, dy), np.arctan2(dx, dy)
        rim = outer + np.clip(np.cos(turn * teeth) * 9, -3.2, 3.2)
        ring = np.maximum(r - rim, outer - 11 - r)
        inner = r - hub
        spoke = np.maximum(r - outer + 8, (np.abs(np.sin(turn * spokes / 2)) * r) - 3.0)
        flat = np.minimum(np.minimum(ring, inner), spoke)
        return np.maximum(flat, np.abs(z - centre[2]) - thick)

    reach = outer + 8
    clay.carve(wheel, (centre[0] - reach, centre[1] - reach, centre[2] - thick - 3), (centre[0] + reach, centre[1] + reach, centre[2] + thick + 3), "add", 0.3)


def crown_arch(clay, centre=(0.0, 58.0, -96.0), radius=94.0):
    def arch(x, y, z):
        dx, dy = x - centre[0], y - centre[1]
        r, turn = np.hypot(dx, dy), np.arctan2(dx, dy)
        teeth = np.clip(np.cos(turn * 17) * 16, -5.0, 5.0)
        band = np.maximum(r - radius - teeth, radius - 16 - r)
        return np.maximum(np.maximum(band, np.abs(z - centre[2]) - 8.0), 34.0 - y)

    clay.carve(arch, (-7, 30, centre[2] - 14), (115, centre[1] + radius + 10, centre[2] + 14), "add", 0.3)


def gearcrown_plate():
    clay = grid()
    shell(clay, [(0, 14), (20, 20), (44, 14), (50, -4), (38, -20), (34, -44), (34, -70), (24, -82), (0, -84)], SKULL_DEPTHS, 8.0)
    shell(clay, [(0, 68), (24, 70), (56, 66), (64, 46), (58, 22), (40, 16), (12, 18), (0, 26)], SKULL_DEPTHS, 8.0)
    hole(clay, circle((30, 42), 17))
    hole(clay, [(-1, 16), (7, 2), (5, -5), (-1, -1)])
    clay.groove([(0, -40), (36, -40)], 3.0, 9.0)
    for x in (5, 15, 25):
        clay.groove([(x, -26), (x, -56)], 2.6, 7.0)
    for x, y in ((50, 62), (8, 62), (28, -72), (40, 2)):
        a.rivet(clay, x, y, 3.0)
    return clay


def goggle_optics():
    clay = grid((8, 18, -60), (54, 68, 10), 1.0)
    lens(clay, (30, 42, -18), 12.5, 9)
    return clay


def gearcrown_fittings(clay):
    ring_front(clay, (30, 42), 18.0, 6.0, -20)
    ring_front(clay, (30, 42), 14.0, 3.0, -12)
    clay.rod((30, 42, -46), (30, 42, -20), 17, 17, "add", 0)
    clay.rod((30, 42, -44), (30, 42, -8), 12, 12, "cut", 0)
    crown_arch(clay)
    gear(clay, (0, 98, -44), 27, 9, 12)
    gear(clay, (28, 118, -66), 15, 6, 9, 4.0, 4)
    strap(clay, [(0, 70, -22), (34, 74, -34), (60, 66, -66), (70, 56, -100), (60, 52, -150)], 5.0)


ENGRAVED_DEPTHS = [(172, (-40, -52, -66, -84, -102, -122, -140)), (116, (-22, -32, -46, -62, -82, -102, -124)), (78, (-12, -22, -34, -46, -64, -84, -108)),
                   (52, (-8, -17, -28, -38, -52, -72, -96)), (38, (-12, -24, -34, -38, -50, -70, -94)), (10, (-4, -18, -30, -42, -54, -74, -96)),
                   (-30, (-10, -22, -38, -52, -70, -88, -108)), (-96, (-24, -44, -62, -80, -96, -112, -128))]
SCROLLS = ([(4, 92), (12, 106), (22, 112), (28, 104), (22, 96), (18, 102)], [(10, 78), (28, 82), (40, 96), (42, 112), (34, 116), (32, 108), (37, 106)],
           [(30, 68), (46, 74), (56, 90), (58, 108)], [(4, 124), (8, 140), (2, 156)], [(12, 62), (32, 62), (48, 56), (58, 62)],
           [(8, -4), (16, -24), (12, -44), (4, -52)], [(36, 14), (44, 2), (38, -12), (30, -10), (32, -2)])


def engraved_plate():
    clay = grid((-7, -110, -200), (105, 190, 45))
    shell(clay, [(0, 168), (10, 138), (26, 120), (46, 122), (78, 132), (72, 92), (68, 58), (58, 20), (44, -8), (28, -46), (12, -80), (0, -100)], ENGRAVED_DEPTHS, 8.0)
    hole(clay, [(10, 34), (20, 41), (36, 47), (54, 54), (48, 38), (34, 31), (19, 30)])
    for line in SCROLLS:
        clay.ridge([tuple(p) for p in curve_points(line, 6)], 4.2, 2.6, where=a.front(-110))
    clay.ridge([(0, 164), (8, 136), (26, 116), (48, 118), (72, 128)], 6.0, 3.0, where=a.front(-130))
    clay.ridge([(66, 66), (54, 20), (40, -8), (24, -46), (8, -84), (0, -94)], 6.0, 3.0, where=a.front(-110))
    clay.ridge([(0, 60), (0, -6)], 5.0, 4.0)
    return clay


def engraved_eyes():
    clay = grid((6, 24, -60), (60, 62, -8), 1.0)
    shell(clay, [(9, 33), (20, 43), (36, 49), (56, 56), (50, 37), (34, 29), (18, 28), (9, 33)],
          [(62, (-22, -24, -32, -42, -54, -64, -74)), (20, (-18, -24, -34, -42, -56, -66, -76))], 10.0)
    return clay


GOGGLE_DEPTHS = [(124, (-44, -45, -50, -58, -72, -92, -118)), (92, (-22, -23, -28, -38, -54, -74, -100)), (58, (-12, -13, -17, -27, -44, -64, -92)),
                 (20, (-12, -14, -20, -32, -48, -68, -94)), (-20, (-10, -13, -22, -36, -54, -74, -98)), (-86, (-22, -26, -36, -52, -72, -92, -116))]


def goggle_plate():
    clay = grid()
    shell(clay, [(0, 122), (30, 116), (54, 98), (64, 68), (64, 24), (54, -6), (40, -30), (30, -58), (20, -74), (0, -78)], GOGGLE_DEPTHS, 8.0)
    hole(clay, circle((31, 42), 20))
    clay.groove([(0, 130), (0, -2)], 2.6, 3.0)
    for x in (0, 11, 22):
        clay.groove([(x, -34), (x, -58)], 4.4, 8.0)
    clay.groove([(14, 14), (36, -8), (44, -24)], 2.6, 3.0)
    clay.groove([(0, 76), (34, 80), (62, 66)], 2.6, 3.0)
    for x, y in ((8, 90), (36, 98), (56, 44), (44, 4), (10, -70), (8, 6)):
        a.rivet(clay, x, y, 3.0)
    return clay


def goggle_fittings(clay):
    ring_front(clay, (31, 42), 20.0, 6.0, -18)
    ring_front(clay, (31, 42), 15.0, 3.0, -11)


def gauge_plate():
    clay = grid((-7, -105, -190), (105, 165, 40))
    box(clay, (0, 56, -66), (62, 36, 44), bevel=5)
    box(clay, (0, 101, -84), (50, 9, 40), bevel=4)
    box(clay, (0, 122, -92), (22, 13, 22), bevel=4)
    box(clay, (0, -4, -46), (38, 26, 26), bevel=8)
    box(clay, (0, -52, -46), (25, 24, 22), bevel=6)
    box(clay, (54, 6, -92), (11, 34, 24), bevel=4)
    hole(clay, circle((30, 52), 20), -30.0)
    for x in (0, 12):
        clay.groove([(x, -34), (x, -62)], 5.0, 9.0)
    clay.groove([(0, 24), (62, 24)], 3.0, 3.0)
    for x, y in ((8, 84), (55, 84), (55, 26), (8, 26), (28, 10), (28, -16), (18, -68), (12, 101), (38, 101)):
        a.rivet(clay, x, y, 3.2)
    return clay


def gauge_faces():
    clay = grid((8, 28, -50), (56, 78, -6), 1.0)
    drum(clay, (30, 52), 19, -36, -27)
    return clay


def gauge_fittings(clay):
    ring_front(clay, (30, 52), 20.5, 4.0, -22)
    strap(clay, [(30, 40, -22), (38, 60, -22)], 2.6)
    pins(clay, ((30, 40, -20),), 3.4)
    for turn in np.linspace(-1.1, 1.1, 5):
        strap(clay, [(30 + 13 * np.sin(turn), 48 + 13 * np.cos(turn), -23), (30 + 17 * np.sin(turn), 48 + 17 * np.cos(turn), -23)], 2.2)


def lens_plate():
    clay = grid((-60, -105, -190), (105, 170, 45))
    box(clay, (0, 66, -52), (40, 34, 38), bevel=6)
    box(clay, (0, -20, -46), (36, 34, 36), bevel=6)
    box(clay, (0, 22, -76), (28, 24, 28), bevel=5)
    box(clay, (0, 108, -92), (30, 16, 34), bevel=6)
    box(clay, (44, 30, -90), (16, 56, 26), bevel=5)
    box(clay, (-44, 30, -90), (16, 56, 26), bevel=5)
    box(clay, (0, -62, -60), (20, 16, 20), bevel=4)
    for y in (66, -20):
        drum(clay, (0, y), 27, -44, 2)
        drum(clay, (0, y), 19, -24, 20, "cut")
    for x in (-30, 30):
        for y in (92, 40, 6, -46):
            clay.ball((x, y, -13 if y > 20 else -9), 3.4, "add", 0.4)
    return clay


def lens_optics():
    clay = grid((-30, -55, -45), (30, 100, 15), 1.0)
    for y in (66, -20):
        lens(clay, (0, y, -22), 15.0, 12)
    return clay


def lens_fittings(clay):
    for y in (66, -20):
        ring_front(clay, (0, y), 22.0, 4.0, 2)
    strap(clay, [(48, 84, -104), (58, 60, -124), (58, 0, -124), (40, -50, -110)], 6.0)


HEADS = {
    "auto_riveted": (riveted_plate, skull_eyes, brass_frame(skull_fittings)),
    "auto_porcelain": (porcelain_plate, almond_eyes, brass_frame(porcelain_fittings, 27, (30,))),
    "auto_visor": (visor_plate, slit_eyes, brass_frame(visor_fittings, 29, ())),
    "auto_brass": (brass_plate, brass_eyes, brass_frame(None, 28, (26, 46))),
    "auto_gearcrown": (gearcrown_plate, goggle_optics, brass_frame(gearcrown_fittings, 28, ())),
    "auto_engraved": (engraved_plate, engraved_eyes, brass_frame(None, 27, (34,))),
    "auto_goggle": (goggle_plate, goggle_optics, brass_frame(goggle_fittings)),
    "auto_gauge": (gauge_plate, gauge_faces, brass_frame(gauge_fittings, 28, ())),
    "auto_lens": (lens_plate, lens_optics, brass_frame(lens_fittings, 24, ())),
}


def entry(plate, optics, fittings):
    return dict(chin=CHIN, skin=core, budgets=CORE_TRIANGLES,
                parts=[(METAL, FIXED, a.neck_works, NECK_TRIANGLES), (METAL, FIXED, plate, PLATE_TRIANGLES), (TRIM, FIXED, fittings, TRIM_TRIANGLES),
                       (TRIM, FIXED, neck_rods, TRIM_TRIANGLES), (GLOW, FIXED, optics, GLOW_TRIANGLES)])

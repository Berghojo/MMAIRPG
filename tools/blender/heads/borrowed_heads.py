"""The human, elf and dwarf heads: two realistic CC0 heads (sources/README.md) laid into the clay. Eyes, nose, mouth and chin stay where
their sculptor put them: the face is only scaled as a whole. Above the brows the skull is fitted under our hair and hats, and the
paintings, drawn for the older heads, are looked up where their features lie (`on_painting`). `Look` holds what tells the peoples apart."""
import os

import numpy as np

from mm_clay import Clay

SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sources")
CELL, REACH, NEIGHBOURS = 1.0, 9.0, 4
SCALE, WIDER = 1.08, 1.10
"""Millimetres of ours per millimetre of the source; heads.py widens every finished head by `WIDER`."""
BROW, SOURCE_HALF_MOUTH = 58.0, 26.0
FACE_FORWARD, NOSE_STRETCH, SKULL_BACK = 21.0, 0.22, 15.0
"""Mirrors CARVED_DEPTH in game/content/carved_head.cpp: the engine deepens every carved head, so the clay is kept that much flatter."""
SOURCE_BALL = 12.0


def smooth(low, high, x):
    t = np.clip((x - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def deepened(z):
    return z + FACE_FORWARD * smooth(-112, -68, z) + NOSE_STRETCH * np.maximum(z + 30, 0) - SKULL_BACK * (1 - smooth(-178, -112, z))


FLAT = np.linspace(-320, 40, 3601)
DEEP = deepened(FLAT) - deepened(np.zeros(1))


def flattened(z):
    return np.interp(z * SCALE, DEEP, FLAT)


SOURCES_MEASURED = {
    "woman": ((33.0, 30.6, -46.0), ([(21.7, 28.9), (26, 33.0), (31, 35.4), (37.5, 35.3), (45, 30.8)], [(21.7, 28.9), (26, 27.0), (31.5, 26.1), (38, 26.4), (45, 30.8)]),
              (-80.0, -38.0, -17.0, 0.0), 137.5),
    "man": ((33.0, 33.8, -42.4), ([(22, 31.0), (26, 34.0), (31, 37.2), (37, 36.5), (45.5, 32.4)], [(22, 31.0), (26, 30.0), (32, 27.8), (38, 28.6), (45.5, 32.4)]),
            (-82.0, -38.0, -17.0, 0.0), 144.5),
}
"""Per source head: eye centre, lids from the inner to the outer corner, heights of chin, lips, nose base and nose tip, crown."""


def rounded_heights(rows):
    """The height map through the key points without a kink at them."""
    ys = np.linspace(-220, 220, 881)
    bent = np.interp(ys, *zip(*rows))
    kernel = np.exp(-0.5 * (np.arange(-24, 25) / 9.0) ** 2)
    padded = np.pad(bent, 24, mode="reflect", reflect_type="odd")
    return list(zip(ys, np.convolve(padded, kernel / kernel.sum(), "valid")))


WOMANS_EYE, NOSE_SLIMNESS = 1.28, 0.66
UPPER_LIP_GAIN, LOWER_LIP_GAIN, LIP_FULLNESS, SMILE = 2.4, 2.6, 2.4, 1.8
JAW_CORNER, HOLLOW_CHEEK, CHIN_FORWARD = 7.0, 4.0, 5.0
SHORTER_CHIN = 7.0
EYE_NARROWED, EYE_TILT = 0.83, 0.09
"""A woman's almond eye: how high the opening stays, how much its outer corner climbs."""
PAINTED_LIPS = (-42.6, -24.6)
SEAM_BELOW_CHIN = 14.0
"""The neck seam runs from below the chin to the ear; these heads have a lower jaw corner than a straight line from the chin leaves room for."""


class Look:
    """`source`: which head; `eye_height`, `crown`: where its eyes and crown come to lie; `painted`: heights of chin, lips, nose base and nose
    tip in the painting; `widths`: [(source y, factor)] of the face, `behind`: factor of the skull behind it, which has to stay under our hair,
    `gentle`: a woman's features on the same bones (`soften_features`)."""

    def __init__(self, source, eye_height, crown, painted, widths=((0, 1.0),), ears=True, behind=0.91, gentle=False):
        self.source, self.widths, self.ears, self.behind = source, sorted(widths), ears, behind
        self.gentle, self.eye_size = gentle, WOMANS_EYE if gentle else 1.0
        self.eye, self.opening, features, top = SOURCES_MEASURED[source]
        self.lift = eye_height - self.eye[1] * SCALE
        lower_face = [(features[0], self.height(features[0]) + SHORTER_CHIN), (features[2], self.height(features[2]) + SHORTER_CHIN * 0.45), (features[3], self.height(features[3]) + SHORTER_CHIN * 0.4)] if gentle else []
        self.heights = rounded_heights([(-220, self.height(-220)), *lower_face, (BROW, self.height(BROW)), (top, crown), (220, crown + 220 - top)])
        self.features = [float(np.interp(y, *zip(*self.heights))) for y in features]
        self.painted = painted
        self.target = (round(self.eye[0] * SCALE / WIDER, 2), eye_height)
        self.ball_z = float(flattened(self.eye[2] + SOURCE_BALL)) - SOURCE_BALL * SCALE * self.eye_size

    def height(self, y):
        return y * SCALE + self.lift

    def chin(self):
        return round(-self.features[0], 1)

    def mouth(self):
        return round(self.features[1] - 0.6 + (SMILE if self.gentle else 0.0), 1), SOURCE_HALF_MOUTH

    def canvas_place(self, canvas, points):
        """Front projection; around the side of the head it runs out onto the blank edge of the canvas."""
        uv = canvas.uv(self.on_painting(points) * (1, 1, 0))
        turned = 1 - smooth(-106, -76, points[:, 2])
        uv[:, 0] += (0.995 - uv[:, 0]) * turned
        return uv

    def on_painting(self, points):
        """The points where the painting shows what lies there on this head."""
        eye = self.target[1]
        chin, lips, base, tip = self.features
        rims, painted_rims = ((lips - 8.5 - LOWER_LIP_GAIN, lips + 11 + UPPER_LIP_GAIN), PAINTED_LIPS) if self.gentle else ((lips, lips), (self.painted[1],) * 2)
        ours = [chin - 60, chin, rims[0], lips, rims[1], base, tip, eye - 15, eye + 200]
        theirs = [self.painted[0] - 60, self.painted[0], painted_rims[0], self.painted[1], painted_rims[1], *self.painted[2:], eye - 15, eye + 200]
        return np.stack([points[:, 0], np.interp(points[:, 1], ours, theirs), points[:, 2]], 1)

    def ball(self):
        return (*self.target, round(self.ball_z, 2)), round(SOURCE_BALL * SCALE * self.eye_size * 0.985, 2)

    def lids(self):
        def moved(points):
            rows = np.array([(x, y, self.eye[2] + SOURCE_BALL) for x, y in points], float)
            return [(float(x), float(y)) for x, y, _ in self(rows)]
        return moved(self.opening[0]), moved(self.opening[1])

    def __call__(self, points):
        x, y, z = points.T
        side = np.where(x < 0, -1.0, 1.0)
        source_y, our_y = zip(*self.heights)
        out = np.stack([np.abs(x), np.interp(y, source_y, our_y), flattened(z)], 1)
        out[:, 0] *= SCALE / WIDER
        fall_y, fall_f = zip(*self.widths)
        front = smooth(-125, -70, out[:, 2])
        out[:, 0] *= self.behind + (np.interp(y, fall_y, fall_f) - self.behind) * front
        away = np.hypot(np.abs(x) - self.eye[0], (y - self.eye[1]) * 1.15)
        near = (1 - smooth(14, 27, away)) * smooth(-85, -65, z)
        grown = np.stack([self.target[0] + (np.abs(x) - self.eye[0]) * self.eye_size * SCALE / WIDER,
                          self.target[1] + (y - self.eye[1]) * self.eye_size * SCALE, self.ball_z + (z - self.eye[2]) * self.eye_size * SCALE], 1)
        if self.gentle:
            grown = self.almond(grown)
        out += (grown - out) * near[:, None]
        if self.gentle:
            self.soften_features(out)
        else:
            self.harden_features(out)
        out[:, 0] *= side
        return out

    def almond(self, p):
        """Narrows the opening and lifts its outer corner; every point keeps its distance from the middle of the eyeball."""
        middle = np.array([*self.target, self.ball_z])
        way = p - middle
        before = way[:, 1].copy()
        lids = 1 - smooth(12, 26, np.hypot(way[:, 0] * 0.8, before))
        way[:, 1] += (before * (EYE_NARROWED - 1) + EYE_TILT * way[:, 0]) * lids
        way[:, 2] += (before ** 2 - way[:, 1] ** 2) * way[:, 2] / (2 * np.maximum(way[:, 2] ** 2, (0.8 * SOURCE_BALL) ** 2))
        return middle + way

    def harden_features(self, p):
        """Square jaw with a marked corner, broad chin pushed forward, high cheekbones over hollow cheeks, a straight brow, a slim nose."""
        chin, lips, base, tip = self.features
        eye = self.target[1]
        x, y, z = p.T.copy()
        surface = smooth(-62, -44, z)
        front = lambda across, height, wide, tall: np.exp(-((x - across) / wide) ** 2 - ((y - height) / tall) ** 2) * surface
        side = lambda height, depth, tall, deep: np.exp(-((y - height) / tall) ** 2 - ((z - depth) / deep) ** 2) * smooth(25, 45, x)
        p[:, 0] += JAW_CORNER * side(lips - 18, -88, 19, 26) + 3.0 * side(eye - 25, -62, 10, 24) - HOLLOW_CHEEK * side(lips + 8, -58, 13, 20)
        p[:, 0] *= 1 + 0.16 * np.exp(-((y - chin - 9) / 13) ** 2) * smooth(6, 20, x) * smooth(-80, -55, z)
        p[:, 2] += CHIN_FORWARD * front(0, chin + 10, 24, 13) + 1.6 * front(13, chin + 9, 8, 9)
        p[:, 2] -= 1.6 * front(0, lips - 14, 20, 5) + 1.2 * front(0, chin + 9, 3, 7)
        p[:, 2] += 2.2 * front(27, eye + 15, 20, 6)
        nose = (1 - smooth(13, 27, x)) * smooth(base - 9, base + 1, y) * (1 - smooth(tip + 26, tip + 40, y)) * surface
        p[:, 0] *= 1 - 0.14 * nose

    def soften_features(self, p):
        """Slim short nose with a hollow bridge, full lips set back between nose and chin, upright brow without a ridge, round cheeks."""
        chin, lips, base, tip = self.features
        eye = self.target[1]
        bump = lambda height, tall, wide: np.exp(-((y - height) / tall) ** 2 - (x / wide) ** 2)
        x, y, z = p.T.copy()
        surface = smooth(-62, -44, z)
        nose = (1 - smooth(12, 26, x)) * smooth(base - 9, base + 1, y) * (1 - smooth(tip + 26, tip + 40, y)) * surface
        p[:, 0] *= 1 - (1 - NOSE_SLIMNESS) * nose
        end = np.exp(-(x / 14) ** 2 - ((y - tip) / 12) ** 2) * smooth(-30, -16, z)
        p[:, 1] += 2.6 * end
        p[:, 2] -= 4.2 * end
        p[:, 2] += (5.0 * bump(eye + 38, 17, 44) + 4.0 * bump(chin + 9, 11, 16) - 4.0 * bump(lips, 13, 26) - 2.6 * bump(tip + 17, 10, 9)) * surface
        across = (1 - smooth(15, 29, x)) * surface
        above, below = np.maximum(y - lips, 0), np.maximum(lips - y, 0)
        p[:, 1] += UPPER_LIP_GAIN * smooth(0, 10, above) * (1 - smooth(11, 19, above)) * across
        p[:, 1] -= LOWER_LIP_GAIN * smooth(0, 8, below) * (1 - smooth(10, 36, below)) * across
        p[:, 1] += SMILE * np.exp(-((x - 26) / 9) ** 2 - ((y - lips) / 9) ** 2) * surface
        fullness = np.exp(-((y - lips - 6) / 4.5) ** 2) + 1.15 * np.exp(-((lips - y - 7) / 5) ** 2)
        p[:, 2] += LIP_FULLNESS * fullness * np.exp(-(x / 17) ** 2) * surface
        p[:, 2] += 0.6 * np.exp(-((lips - y - 18) / 6) ** 2 - (x / 20) ** 2) * surface
        p[:, 2] -= 3.8 * np.exp(-((y - eye - 14) / 10) ** 2) * (1 - smooth(28, 58, x)) * surface
        p[:, 2] += 2.6 * np.exp(-((x - 40) / 15) ** 2 - ((y - lips - 6) / 17) ** 2) * surface
        p[:, 2] += 1.8 * np.exp(-((x - 36) / 15) ** 2 - ((y - eye + 27) / 17) ** 2) * surface


def smoothed(clay, spots, reach=2.2):
    """Rounds the creases away inside the spots [(x, y, radius x, radius y)] on the front of a woman's face."""
    soft = clay.copy()
    soft.soften(reach)
    window, x, y, z = clay.everywhere()
    share = np.zeros(clay.d.shape)
    for centre_x, centre_y, across, up in spots:
        away = np.hypot((np.abs(x) - centre_x) / across, (y - centre_y) / up) + 0 * z
        share = np.maximum(share, 1 - smooth(0.6, 1.3, away))
    clay.d = (clay.d + (soft.d - clay.d) * share * smooth(-64, -44, z)).astype(np.float32)


def keep_under_hair(clay, skull, depth=2.0):
    """Trims the scalp above and behind the ears to `depth` mm below our own skull, on which all hair is laid."""
    bald = Clay(clay.low, [axis[-1] for axis in clay.axes], clay.cell)
    for centre, radii in skull.eggs:
        bald.ball(centre, np.array(radii) - depth, "add", 14)
    window, x, y, z = clay.everywhere()
    scalp = np.maximum(smooth(62, 72, y + 0 * z) * smooth(-78, -92, z), smooth(4, 16, y + 0 * z) * smooth(-158, -168, z))
    trimmed = np.maximum(clay.d, bald.d[tuple(slice(0, n) for n in clay.d.shape)])
    clay.d = (clay.d + (trimmed - clay.d) * scalp).astype(np.float32)


def without_ear(points, normals, low=(-28, -168), high=(58, -90), rim=9.0):
    """Replaces the ear between `low` and `high` (y, z) by a smooth patch through the skin around it."""
    from scipy.spatial import cKDTree
    y, z = points[:, 1], points[:, 2]
    beside = lambda more: (points[:, 0] > 40) & (y > low[0] - more) & (y < high[0] + more) & (z > low[1] - more) & (z < high[1] + more)
    ear = beside(0)
    around = beside(rim) & ~ear
    middle, reach = (np.array(low) + high) / 2, (np.array(high) - low) / 2
    terms = lambda v, w: np.stack([v ** a * w ** b for a in range(4) for b in range(4 - a)], 1)
    place = lambda rows: ((rows - middle) / reach).T
    curve = np.linalg.lstsq(terms(*place(points[around][:, 1:])), points[around][:, 0], rcond=None)[0]
    left = points[around][:, 0] - terms(*place(points[around][:, 1:])) @ curve
    rim_tree = cKDTree(points[around][:, 1:])
    rows = np.stack([c.ravel() for c in np.meshgrid(np.arange(low[0], high[0], 0.8), np.arange(low[1], high[1], 0.8))], 1)

    def across(at):
        far, near = rim_tree.query(at, k=24)
        weight = 1 / (far + 1.0) ** 2
        return terms(*place(at)) @ curve + (left[near] * weight).sum(1) / weight.sum(1)

    slope = np.stack([across(rows + step) - across(rows - step) for step in ((0.5, 0), (0, 0.5))], 1)
    patch_normals = np.column_stack([np.ones(len(rows)), -slope])
    patch_normals /= np.linalg.norm(patch_normals, axis=1)[:, None]
    return np.concatenate([points[~ear], np.column_stack([across(rows), rows])]), np.concatenate([normals[~ear], patch_normals])


def without_mouth_inside(points, normals):
    """Leaves out the hollow mouth of the source: the chin in front of it is too thin for the clay and breaks open."""
    x, y, z = points.T
    inside = (np.abs(x) < 34) & (y > -75) & (y < -8) & (z > -80) & (z < -12) & (normals[:, 2] < -0.15)
    return points[~inside], normals[~inside]


def laid_head(look, skull, neck, high):
    """The warped source as a signed distance, closed by our skull above and our neck below."""
    from scipy.spatial import cKDTree
    data = np.load(os.path.join(SOURCES, f"head_{look.source}.npz"))
    points, normals = without_mouth_inside(data["points"] / 100.0, data["normals"] / 127.0)
    if not look.ears:
        points, normals = without_ear(points, normals)
    step = 0.05
    moved = look(points)
    turn = np.stack([(look(points + step * axis) - look(points - step * axis)) / (2 * step) for axis in np.eye(3)], axis=2)
    normals = np.linalg.solve(np.transpose(turn, (0, 2, 1)), normals[..., None])[..., 0]
    normals /= np.maximum(np.linalg.norm(normals, axis=1), 1e-6)[:, None]
    points = np.concatenate([moved, moved * (-1, 1, 1)])
    normals = np.concatenate([normals, normals * (-1, 1, 1)])
    clay = Clay((-7, -150, -240), high, CELL)
    grid = np.stack([c.ravel() for c in np.meshgrid(*clay.axes, indexing="ij")], 1)
    tree = cKDTree(points)
    coarse = tuple(slice(None, None, 4) for _ in range(3))
    shape = clay.d.shape
    index = np.arange(len(grid)).reshape(shape)
    rough = np.full(shape, 1e3, np.float32)
    knots = grid[index[coarse].ravel()]
    far, closest = tree.query(knots, workers=4)
    reach = far.reshape(index[coarse].shape)
    outside = (((knots - points[closest]) * normals[closest]).sum(1) > 0).reshape(reach.shape)
    for block in np.argwhere(reach < REACH + 4 * CELL * 1.8):
        rough[tuple(slice(b * 4, b * 4 + 4) for b in block)] = 0
    near = np.flatnonzero(rough.ravel() == 0)
    distance, nearest = tree.query(grid[near], k=NEIGHBOURS, workers=4)
    weight = 1 / (distance + 0.15) ** 2
    weight /= weight.sum(1)[:, None]
    away = ((grid[near][:, None] - points[nearest]) * normals[nearest]).sum(2)
    signed = (away * weight).sum(1)
    blend = smooth(1.5, 3.5, distance[:, 0])
    field = np.repeat(np.repeat(np.repeat(np.where(outside, 30.0, -30.0), 4, 0), 4, 1), 4, 2)[tuple(slice(0, n) for n in shape)].astype(np.float32).ravel()
    field[near] = signed * (1 - blend) + np.sign(signed) * distance[:, 0] * blend
    clay.d = field.reshape(shape)
    if look.gentle:
        lips, base = look.features[1:3]
        eye_x, eye_y = look.target
        smoothed(clay, [(11, base + 4, 8, 8), (eye_x + 1, eye_y - 17, 24, 11), (11, eye_y - 10, 7, 9), (0, lips - 17, 17, 7)])
    keep_under_hair(clay, skull)
    for centre, radii in skull.eggs:
        clay.ball(np.array(centre) - (0, 0, 2), np.array(radii) - 3, "add", 6)
    low = clay.window((-1e3, -1e3, -1e3), (1e3, -104, 1e3))
    clay.d[low[0]] = 1e3
    for a, b, ra, rb in neck:
        clay.rod(a, b, ra, rb, "add", 5)
    return clay


HUMAN_WOMAN = Look("woman", 44, 145, (-82, -32.6, -12, 0), [(-80, 0.80), (-50, 0.86), (-20, 0.93), (5, 0.98)], gentle=True)
HUMAN_MAN = Look("man", 42, 146, (-94, -34.6, -13, 0))
ELF_WOMAN = Look("woman", 45, 145, (-87, -32.6, -11, 0), [(-80, 0.77), (-55, 0.83), (-30, 0.90), (5, 0.98), (45, 0.98)], ears=False, behind=0.88, gentle=True)
ELF_MAN = Look("man", 44, 146, (-98, -34.6, -12, 0), [(-82, 0.86), (-55, 0.92), (-30, 0.95), (5, 0.98), (45, 0.98)], ears=False, behind=0.88)
DWARF_WOMAN = Look("woman", 41, 137, (-79, -33.2, -12.5, 0), [(-80, 0.90), (-45, 0.99), (0, 1.07), (30, 1.07), (70, 1.06)], behind=0.98, gentle=True)
DWARF_MAN = Look("man", 38, 136, (-87, -36, -15, 0), [(-82, 1.24), (-45, 1.22), (0, 1.17), (30, 1.12), (70, 1.08)], behind=1.0)


def human_woman(skull):
    return laid_head(HUMAN_WOMAN, skull, [((0, -40, -128), (0, -170, -150), 47, 52)], (125, 175, 45))


def human_man(skull):
    return laid_head(HUMAN_MAN, skull, [((0, -40, -128), (0, -170, -148), 60, 66)], (125, 175, 45))


EAR_ROOM = (168, 175, 45)


def elf_woman(skull):
    return laid_head(ELF_WOMAN, skull, [((0, -40, -126), (0, -170, -148), 45, 50)], EAR_ROOM)


def elf_man(skull):
    return laid_head(ELF_MAN, skull, [((0, -40, -128), (0, -170, -148), 54, 60)], EAR_ROOM)


def dwarf_woman(skull):
    clay = laid_head(DWARF_WOMAN, skull, [((0, -40, -128), (0, -170, -150), 58, 66)], (125, 175, 45))
    clay.ball((0, DWARF_WOMAN.features[3] - 1, -11), (10, 9, 11), "add", 4)
    return clay


def dwarf_man(skull):
    clay = laid_head(DWARF_MAN, skull, [((0, -40, -128), (0, -170, -148), 68, 78)], (125, 175, 45))
    tip = DWARF_MAN.features[3]
    clay.ball((0, tip - 1, -9), (14, 11.5, 13), "add", 5)
    clay.ball((13, tip - 6, -17), (7, 7, 9), "add", 4)
    for a, b in (((8, 53, -20), (30, 56, -23)), ((30, 56, -23), (52, 51, -40))):
        clay.rod(a, b, 6.0, 5.5, "add", 6)
    return clay

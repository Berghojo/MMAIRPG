"""Parts of a carved face: every head sets its own measurements (millimetres from the nose tip, left half)."""
import numpy as np

from mm_clay import Clay, Relief, mirrored, polygon_distance

COLUMNS = (0, 12, 24, 36, 50, 62, 74)


def block(outline, side, relief, cranium, neck, softness=4.0, cell=1.5, high=(125, 175, 45), low=(-7, -150, -240)):
    """The rough head: front and side outline, the planes of the face, the skull behind it and the neck."""
    clay = Clay(low, high, cell)
    planes = Relief(COLUMNS, relief)
    front = mirrored(outline)

    def face(x, y, z):
        shape = np.maximum(polygon_distance(front, x, y), (z - planes(x, y)) * 0.8)
        return np.maximum(shape, polygon_distance(side, z, y))

    clay.carve(face, k=0)
    for centre, radii in cranium:
        clay.ball(centre, radii, "add", 14)
    clay.soften(softness)
    for a, b, ra, rb in neck:
        clay.rod(a, b, ra, rb, "add", 5)
    return clay


def nose(clay, ridge, half_width, slope, under, wing, nostril, k=2.5):
    """`ridge`: [(y, z)] down to the tip, `half_width`: [(y, mm)] of the ridge's flat, `slope`: sideways run per mm of depth,
    `under`: (y, z) where the underside meets the lip."""
    ry, rz = zip(*sorted(ridge))
    wy, ww = zip(*sorted(half_width))
    tip_y, tip_z = ridge[-1]
    fall = np.array([under[1] - tip_z, under[0] - tip_y], float)
    normal = np.array([-fall[1], fall[0]]) / np.hypot(*fall)
    if normal[1] > 0:
        normal = -normal

    def wedge(x, y, z):
        top = z - np.interp(y, ry, rz)
        flank = (np.abs(x) - np.interp(y, wy, ww) - slope * np.maximum(-top, 0)) / np.hypot(1, slope)
        floor = (z - tip_z) * normal[0] + (y - tip_y) * normal[1]
        return np.maximum(np.maximum(top, flank), np.maximum(floor, y - ry[-1]))

    clay.carve(wedge, (-7, under[0] - 8, -45), (40, ry[-1] + 6, 40), "add", k)
    clay.ball(wing[0], wing[1], "add", 2.0)
    clay.rod(nostril[0], nostril[1], nostril[2], nostril[2] * 0.6, "cut", 1.0)


def eye(clay, centre, radius, upper, lower, lid=2.2):
    """Lids as a shell over the eyeball with the opening between the edges `upper` and `lower` ([(x, y)] from the inner to the
    outer corner)."""
    clay.ball(centre, radius + lid, "add", 1.6)
    opening = list(upper) + list(reversed(lower))[1:-1]
    clay.carve(lambda x, y, z: np.maximum(polygon_distance(opening, x, y), centre[2] - 4 - z), (4, centre[1] - 25, centre[2] - 8),
               (90, centre[1] + 25, 45), "cut", 0.4)


def lips(clay, upper, lower, line, line_depth=1.1):
    """Bars (x, y, z, radius) from the middle to the corner, and the groove between them."""
    for bar in (upper, lower):
        for a, b in zip(bar, bar[1:]):
            clay.rod(a[:3], b[:3], a[3], b[3], "add", 1.6)
    for a, b in zip(line, line[1:]):
        clay.rod(a, b, line_depth, line_depth * 0.8, "cut", 0.5)


def ear(clay, outline, inner, x, tilt, thickness=7.0, lobe=None):
    """A slab with the outline [(z, y)], standing off the head by `tilt` mm per mm backwards from the first point's z, hollowed
    along `inner`."""
    zs = [p[0] for p in outline]
    ys = [p[1] for p in outline]
    front = max(zs)
    low, high = (x - 20, min(ys) - 5, min(zs) - 5), (124, max(ys) + 5, front + 5)
    surface = lambda z, y: x + (front - z) * tilt[0] + (y - np.mean(ys)) * tilt[1]
    clay.carve(lambda px, py, pz: np.maximum(polygon_distance(outline, pz, py), np.abs(px - surface(pz, py)) - thickness / 2), low, high, "add", 1.5)
    clay.carve(lambda px, py, pz: np.maximum(polygon_distance(inner, pz, py), surface(pz, py) + 0.6 - px), low, high, "cut", 1.2)

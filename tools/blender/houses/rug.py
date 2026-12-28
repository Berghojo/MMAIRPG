"""The parlour rug (furniture/rug.glb): red field with an octagon medallion, zigzag border between brass threads,
knotted fringe on both ends and one soft fold. All fields are cut from one sheet, so nothing overlaps or flickers.

Run: python -I tools/blender/houses/rug.py   (MM_PREVIEW=<dir> adds renders)
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from house_kit import KIT_DIR, TEX_DIR, UP, Mesh, triangulate, write_glb, write_material_textures  # noqa: E402
from mmworld.textures import MATERIALS  # noqa: E402

RED, CREAM, BRASS = "fabric_red", "fabric_cream", "brass"
CREAM_TEXTURE = "plaster_cream"
HALF_X, HALF_Z, FRINGE_X = 1.16, 0.78, 1.24
EDGE, THREAD, BORDER, INNER = (HALF_X, HALF_Z), (1.11, 0.73), (1.08, 0.70), (0.93, 0.55)
FIELD = (0.90, 0.52)
LONG_TEETH, SHORT_TEETH = 4, 2
TASSELS = 8
WRINKLE = ((-FRINGE_X, 0.010), (-0.52, 0.024), (FRINGE_X, 0.012))


def height(x):
    for (xa, ya), (xb, yb) in zip(WRINKLE, WRINKLE[1:]):
        if x <= xb:
            return ya + (yb - ya) * (x - xa) / (xb - xa)
    return WRINKLE[-1][1]


def clip(points, low, high):
    for limit, sign in ((low, 1.0), (high, -1.0)):
        out = []
        for a, b in zip(points, points[1:] + points[:1]):
            da, db = sign * (a[0] - limit), sign * (b[0] - limit)
            if da >= 0:
                out.append(a)
            if da * db < 0:
                t = da / (da - db)
                out.append((limit, a[1] + (b[1] - a[1]) * t))
        points = out
        if not points:
            break
    return points


def lay(m, mat, points):
    """A flat shape [(x, z)] cut along the wrinkle and laid onto it."""
    for (xa, _), (xb, _) in zip(WRINKLE, WRINKLE[1:]):
        piece = clip(list(points), xa, xb)
        if len(piece) >= 3:
            m.poly(mat, [(x, height(x), z) for x, z in piece], facing=UP)


def corners(half):
    x, z = half
    return [(-x, -z), (x, -z), (x, z), (-x, z)]


def ring(m, mat, outer, inner):
    a, b = corners(outer), corners(inner)
    for k in range(4):
        n = (k + 1) % 4
        lay(m, mat, [a[k], a[n], b[n], b[k]])


def zigzag(m):
    a, b = corners(BORDER), corners(INNER)
    for k in range(4):
        n = (k + 1) % 4
        teeth = LONG_TEETH if k % 2 == 0 else SHORT_TEETH

        def mix(p, q, t):
            return (p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t)
        for i in range(teeth):
            outer0, outer1 = mix(a[k], a[n], i / teeth), mix(a[k], a[n], (i + 1) / teeth)
            inner0, inner1 = mix(b[k], b[n], i / teeth), mix(b[k], b[n], (i + 1) / teeth)
            tip = mix(outer0, outer1, 0.5)
            lay(m, RED, [inner0, inner1, tip])
            lay(m, CREAM, [outer0, tip, inner0])
            lay(m, CREAM, [tip, outer1, inner1])


def field(m):
    fx, fz = FIELD
    for half in (1.0, -1.0):
        shape = [(half * fx, 0.0), (half * fx, half * fz), (-half * fx, half * fz), (-half * fx, 0.0),
                 (-half * 0.46, 0.0), (-half * 0.46, half * 0.13), (-half * 0.22, half * 0.33), (half * 0.22, half * 0.33),
                 (half * 0.46, half * 0.13), (half * 0.46, 0.0)]
        for tri in triangulate(shape):
            lay(m, RED, [shape[i] for i in tri])
    diamond = [(0.30, 0.0), (0.0, 0.21), (-0.30, 0.0), (0.0, -0.21)]
    heart = [(0.11, 0.0), (0.0, 0.08), (-0.11, 0.0), (0.0, -0.08)]
    lay(m, RED, heart)
    for k in range(4):
        lay(m, BRASS, [diamond[k], diamond[(k + 1) % 4], heart[(k + 1) % 4], heart[k]])
    for k in range(4):
        tip, following = diamond[k], diamond[(k + 1) % 4]
        sign_x, sign_z = (1 if k in (0, 3) else -1), (1 if k in (0, 1) else -1)
        flank = [(sign_x * 0.46, 0.0), (sign_x * 0.46, sign_z * 0.13), (sign_x * 0.22, sign_z * 0.33), (0.0, sign_z * 0.33)]
        shape = flank + ([following, tip] if k % 2 == 0 else [tip, following])
        for tri in triangulate(shape):
            lay(m, CREAM, [shape[i] for i in tri])


def fringe(m):
    step = 2 * (HALF_Z - 0.02) / TASSELS
    for side in (-1, 1):
        for k in range(TASSELS):
            z = -HALF_Z + 0.02 + step * (k + 0.5)
            reach = FRINGE_X - (0.015 if k % 3 == 1 else 0.0)
            lay(m, CREAM, [(side * HALF_X, z - step * 0.32), (side * reach, z), (side * HALF_X, z + step * 0.32)])


def rug():
    m = Mesh()
    ring(m, RED, EDGE, THREAD)
    ring(m, BRASS, THREAD, BORDER)
    zigzag(m)
    ring(m, BRASS, INNER, FIELD)
    field(m)
    fringe(m)
    return m


def main():
    textures = write_material_textures(TEX_DIR, names=[RED, BRASS, CREAM_TEXTURE])
    textures[CREAM] = textures[CREAM_TEXTURE]
    MATERIALS[CREAM] = dict(MATERIALS[CREAM_TEXTURE], double_sided=True)
    path = os.path.join(KIT_DIR, "furniture", "rug.glb")
    print(f"furniture/rug: {write_glb(path, rug(), TEX_DIR, textures)} triangles")
    if os.environ.get("MM_PREVIEW"):
        import house_preview
        house_preview.compare([path], os.environ["MM_PREVIEW"], "rug", flat=True)


if __name__ == "__main__":
    main()

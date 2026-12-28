"""Shared shapes for the hand-modelled house pieces (chimneys.py, dormers.py, shopfronts.py), in kit space: Y up, front +Z.

Every face is wound towards an explicit outward direction, so hidden sides can simply be left out. The pieces are written
with the kit's own mesh and GLB writer, so their UVs and materials match the neighbouring generated walls.

MM_PREVIEW=<dir> renders each written piece beside the committed version (git HEAD), once from 3 m and once from 30 m.
"""

import math
import os
import sys

TOOLS = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, TOOLS)

import fit_masonry  # noqa: E402
from mmworld import ASSETS, TEX_DIR, kit  # noqa: E402,F401
from mmworld.glb import write_glb  # noqa: E402
from mmworld.mesh import Mesh  # noqa: E402,F401
from mmworld.textures import write_material_textures  # noqa: E402

KIT_DIR = os.path.join(ASSETS, "models", "env", "kit")
FRONT, BACK = (0, 0, 1), (0, 0, -1)
LEFT, RIGHT = (-1, 0, 0), (1, 0, 0)
UP, DOWN = (0, 1, 0), (0, -1, 0)


def face(m, mat, points, outward):
    m.poly(mat, points, facing=outward)


def box(m, mat, x0, x1, y0, y1, z0, z1, faces="xXyYzZ"):
    m.box(mat, (x0, y0, z0), (x1, y1, z1), faces=faces)


def _area(pts):
    return 0.5 * sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(pts, pts[1:] + pts[:1]))


def _inside(p, a, b, c):
    def side(u, v):
        return (v[0] - u[0]) * (p[1] - u[1]) - (v[1] - u[1]) * (p[0] - u[0])
    s = (side(a, b), side(b, c), side(c, a))
    return all(v > 1e-9 for v in s) or all(v < -1e-9 for v in s)


def triangulate(pts):
    """Ear clipping of a simple polygon given as 2D points; returns index triples."""
    order = list(range(len(pts)))
    if _area(pts) < 0:
        order.reverse()
    out = []
    while len(order) > 3:
        for k in range(len(order)):
            i, j, n = order[k - 1], order[k], order[(k + 1) % len(order)]
            a, b, c = pts[i], pts[j], pts[n]
            if (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) <= 1e-10:
                continue
            if any(_inside(pts[o], a, b, c) for o in order if o not in (i, j, n)):
                continue
            out.append((i, j, n))
            del order[k]
            break
        else:
            del order[1]
    out.append(tuple(order))
    return out


def outward_edges(pts):
    """Each edge of a closed 2D outline with its outward normal."""
    turn = 1.0 if _area(pts) > 0 else -1.0
    for a, b in zip(pts, pts[1:] + pts[:1]):
        yield a, b, (turn * (b[1] - a[1]), -turn * (b[0] - a[0]))


def prism(m, mat, outline, z0, z1, back=False, skip=()):
    """Outline [(x, y)] extruded from z0 to z1: front, sides and optionally the back; `skip` names edge numbers left open."""
    for tri in triangulate(outline):
        face(m, mat, [(outline[i][0], outline[i][1], z1) for i in tri], FRONT)
        if back:
            face(m, mat, [(outline[i][0], outline[i][1], z0) for i in tri], BACK)
    for k, (a, b, n) in enumerate(outward_edges(outline)):
        if k not in skip:
            face(m, mat, ((a[0], a[1], z0), (b[0], b[1], z0), (b[0], b[1], z1), (a[0], a[1], z1)), (n[0], n[1], 0))


def side_prism(m, mat, outline, x0, x1, skip=()):
    """Outline [(z, y)] extruded along x, closed at both ends: brackets, mouldings, hoods."""
    for tri in triangulate(outline):
        face(m, mat, [(x0, outline[i][1], outline[i][0]) for i in tri], LEFT)
        face(m, mat, [(x1, outline[i][1], outline[i][0]) for i in tri], RIGHT)
    for k, (a, b, n) in enumerate(outward_edges(outline)):
        if k not in skip:
            face(m, mat, ((x0, a[1], a[0]), (x1, a[1], a[0]), (x1, b[1], b[0]), (x0, b[1], b[0])), (0, n[1], n[0]))


def moulding(m, mat, profile, x0, x1, z_wall=0.0):
    """Horizontal moulding along x from a profile [(reach, y)] running upwards, closed against the wall plane."""
    outline = [(z_wall, profile[0][1])] + list(profile) + [(z_wall, profile[-1][1])]
    outline = [p for k, p in enumerate(outline) if p != outline[k - 1]]
    side_prism(m, mat, outline, x0, x1, skip=(len(outline) - 1,))


def band(m, mat, inner, outer, z0, z1, ends=True):
    """Ring segment between two curves [(x, y)] of equal length, e.g. an archivolt: front, soffit, top and ends."""
    cx = 0.5 * (inner[0][0] + inner[-1][0])
    cy = min(inner[0][1], inner[-1][1]) - 1.0
    for k in range(len(inner) - 1):
        a, b, c, d = inner[k], inner[k + 1], outer[k + 1], outer[k]
        face(m, mat, [(p[0], p[1], z1) for p in (a, b, c, d)], FRONT)
        for p, q, sign in ((a, b, -1.0), (d, c, 1.0)):
            nx, ny = -(q[1] - p[1]), q[0] - p[0]
            if nx * ((p[0] + q[0]) / 2 - cx) + ny * ((p[1] + q[1]) / 2 - cy) < 0:
                nx, ny = -nx, -ny
            face(m, mat, ((p[0], p[1], z0), (q[0], q[1], z0), (q[0], q[1], z1), (p[0], p[1], z1)), (nx * sign, ny * sign, 0))
    if ends:
        for k, way in ((0, -1.0), (-1, 1.0)):
            a, d = inner[k], outer[k]
            step = inner[1 if k == 0 else -2]
            face(m, mat, ((a[0], a[1], z0), (d[0], d[1], z0), (d[0], d[1], z1), (a[0], a[1], z1)),
                 ((a[0] - step[0]), (a[1] - step[1]), 0))


def arc(cx, width, spring, rise, steps, pointed=False):
    """Curve from the left springing to the right one."""
    pts = []
    for k in range(steps + 1):
        t = k / steps
        if pointed:
            u = abs(2 * t - 1)
            pts.append((cx - width / 2 + width * t, spring + rise * (1 - u ** 1.8)))
        else:
            a = math.pi * (1 - t)
            pts.append((cx + math.cos(a) * width / 2, spring + math.sin(a) * rise))
    return pts


def turned(m, mat, cx, cz, sections, sides, phase=None, cap=True, squash=1.0):
    """Faceted turned body from [(radius, y)] bottom to top."""
    phase = math.pi / sides if phase is None else phase
    ring = [(math.sin(phase + 2 * math.pi * k / sides), math.cos(phase + 2 * math.pi * k / sides)) for k in range(sides)]

    def at(r, y, k):
        return (cx + ring[k % sides][0] * r, y, cz + ring[k % sides][1] * r * squash)

    for (r0, y0), (r1, y1) in zip(sections, sections[1:]):
        for k in range(sides):
            mid = (ring[k][0] + ring[(k + 1) % sides][0], ring[k][1] + ring[(k + 1) % sides][1])
            out = (mid[0] * 0.5 * (y1 - y0), r0 - r1, mid[1] * 0.5 * (y1 - y0))
            pts = [at(r0, y0, k), at(r0, y0, k + 1), at(r1, y1, k + 1), at(r1, y1, k)]
            face(m, mat, pts[:3] if r1 <= 1e-4 else [pts[0], pts[2], pts[3]] if r0 <= 1e-4 else pts, out)
    if cap and sections[-1][0] > 1e-4:
        face(m, mat, [at(sections[-1][0], sections[-1][1], k) for k in range(sides)], UP)


def frustum(m, mat, low, high, cap=True, under=False):
    """Between two rectangles (x0, x1, y, z0, z1): sloped weatherings, hoppers, tapering caps."""
    def corners(r):
        x0, x1, y, z0, z1 = r
        return [(x0, y, z1), (x1, y, z1), (x1, y, z0), (x0, y, z0)]
    a, b = corners(low), corners(high)
    rise = high[2] - low[2]
    for k, (nx, nz, run) in enumerate(((0, 1, low[4] - high[4]), (1, 0, low[1] - high[1]), (0, -1, high[3] - low[3]), (-1, 0, high[0] - low[0]))):
        n = (k + 1) % 4
        face(m, mat, (a[k], a[n], b[n], b[k]), (nx * rise, run, nz * rise))
    if cap:
        face(m, mat, b, UP)
    if under:
        face(m, mat, a, DOWN)


def bar(m, mat, a, b, width, z0, z1):
    """Flat strip in the facade plane from a (x, y) to b, `width` wide, standing from z0 to z1."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    length = math.hypot(dx, dy)
    nx, ny = -dy / length * width / 2, dx / length * width / 2
    prism(m, mat, [(a[0] + nx, a[1] + ny), (a[0] - nx, a[1] - ny), (b[0] - nx, b[1] - ny), (b[0] + nx, b[1] + ny)], z0, z1)


def write_pieces(pieces):
    """pieces: {(style, name): Mesh}. Writes the GLBs, prints triangle counts and renders previews on request."""
    used = sorted({mat for mesh in pieces.values() for mat in mesh.parts})
    textures = write_material_textures(TEX_DIR, names=used)
    paths = []
    for (style, name), mesh in pieces.items():
        path = os.path.join(KIT_DIR, style, f"{name}.glb")
        print(f"{style}/{name}: {write_glb(path, mesh, TEX_DIR, textures)} triangles, {len(mesh.parts)} materials")
        fit_masonry.refit(path)
        paths.append(path)
    if os.environ.get("MM_PREVIEW"):
        import house_preview
        house_preview.compare(paths, os.environ["MM_PREVIEW"])

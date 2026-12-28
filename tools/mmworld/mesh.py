"""Mesh building for authored world geometry: flat-shaded hard-surface pieces with world-scale UVs.

Coordinates are engine metres (+Y up, right-handed, CCW front faces). Every face gets UVs from its own
tangent frame (u along the face's horizontal direction, v up the face) divided by the material's tile size,
so texel density is the same everywhere and walls of any orientation tile seamlessly.
"""

import math

import numpy as np

from .masonry import BONDS, fit_quad
from .textures import MATERIALS

UP = np.array([0.0, 1.0, 0.0])


def v3(x, y=None, z=None):
    if y is None:
        return np.asarray(x, dtype=np.float64)
    return np.array([x, y, z], dtype=np.float64)


def normalize(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-12 else v


def face_frame(n):
    n = normalize(n)
    if abs(n[1]) > 0.999:
        t = np.array([1.0, 0.0, 0.0])
        b = np.array([0.0, 0.0, -1.0]) if n[1] > 0 else np.array([0.0, 0.0, 1.0])
        return t, b
    t = normalize(np.cross(UP, n))
    b = np.cross(n, t)
    if b[1] < 0:
        t, b = -t, -b
    return t, b


class Part:
    __slots__ = ("pos", "nrm", "uv", "idx")

    def __init__(self):
        self.pos, self.nrm, self.uv, self.idx = [], [], [], []

    def count(self):
        return len(self.pos)


class Mesh:
    def __init__(self, fits_masonry=False):
        self.parts = {}
        self.fits_masonry = fits_masonry

    def part(self, mat):
        if mat not in MATERIALS:
            raise KeyError(f"unknown material {mat}")
        if mat not in self.parts:
            self.parts[mat] = Part()
        return self.parts[mat]

    def triangles(self):
        return sum(len(p.idx) // 3 for p in self.parts.values())

    def poly(self, mat, pts, uv_origin=None, flip=False, facing=None):
        pts = [(float(q[0]), float(q[1]), float(q[2])) for q in pts]
        if flip:
            pts = pts[::-1]
        count = len(pts)
        if count < 3:
            return
        nx = ny = nz = 0.0
        for i in range(count):
            ax, ay, az = pts[i]
            bx, by, bz = pts[(i + 1) % count]
            nx += ay * bz - az * by
            ny += az * bx - ax * bz
            nz += ax * by - ay * bx
        ln = math.sqrt(nx * nx + ny * ny + nz * nz)
        if ln < 1e-9:
            return
        nx, ny, nz = nx / ln, ny / ln, nz / ln
        if facing is not None and nx * facing[0] + ny * facing[1] + nz * facing[2] < 0:
            pts = pts[::-1]
            nx, ny, nz = -nx, -ny, -nz
        if abs(ny) > 0.999:
            tx, ty, tz = 1.0, 0.0, 0.0
            bx, by, bz = (0.0, 0.0, -1.0) if ny > 0 else (0.0, 0.0, 1.0)
        else:
            tl = math.sqrt(nz * nz + nx * nx)
            tx, ty, tz = nz / tl, 0.0, -nx / tl
            bx, by, bz = ny * tz - nz * ty, nz * tx - nx * tz, nx * ty - ny * tx
            if by < 0:
                tx, ty, tz, bx, by, bz = -tx, -ty, -tz, -bx, -by, -bz
        inv = 1.0 / MATERIALS[mat]["tile"]
        ox, oy, oz = (0.0, 0.0, 0.0) if uv_origin is None else (float(uv_origin[0]), float(uv_origin[1]), float(uv_origin[2]))
        p = self.part(mat)
        base = len(p.pos)
        n = (nx, ny, nz)
        fitted = fit_quad(mat, pts, (tx, ty, tz), (bx, by, bz)) if self.fits_masonry and mat in BONDS and uv_origin is None else None
        if fitted:
            p.uv.extend(fitted)
        for qx, qy, qz in pts:
            dx, dy, dz = qx - ox, qy - oy, qz - oz
            p.pos.append((qx, qy, qz))
            p.nrm.append(n)
            if fitted:
                continue
            p.uv.append(((dx * tx + dy * ty + dz * tz) * inv, -(dx * bx + dy * by + dz * bz) * inv))
        idx = p.idx
        for i in range(1, count - 1):
            idx.extend((base, base + i, base + i + 1))

    def quad(self, mat, a, b, c, d, uv_origin=None, facing=None):
        self.poly(mat, [a, b, c, d], uv_origin, facing=facing)

    def smooth_grid(self, mat, verts, normals, rows, cols, uvs=None):
        p = self.part(mat)
        base = p.count()
        tile = MATERIALS[mat]["tile"]
        for k in range(rows * cols):
            q = verts[k]
            p.pos.append(np.asarray(q, np.float64))
            p.nrm.append(np.asarray(normals[k], np.float64))
            p.uv.append(uvs[k] if uvs is not None else (q[0] / tile, q[2] / tile))
        for r in range(rows - 1):
            for c in range(cols - 1):
                i0 = base + r * cols + c
                i1, i2, i3 = i0 + 1, i0 + cols + 1, i0 + cols
                p.idx.extend((i0, i3, i2, i0, i2, i1))

    def raw(self, mat, verts, normals, uvs, idx):
        p = self.part(mat)
        base = p.count()
        p.pos.extend(np.asarray(v, np.float64) for v in verts)
        p.nrm.extend(np.asarray(n, np.float64) for n in normals)
        p.uv.extend(tuple(u) for u in uvs)
        p.idx.extend(base + i for i in idx)

    def obox(self, mat, centre, size, yaw=0.0, faces="xXyYzZ", pitch=0.0):
        c = v3(centre)
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        cy, sy = math.cos(yaw), math.sin(yaw)
        cp, sp = math.cos(pitch), math.sin(pitch)

        def P(x, y, z):
            y1, z1 = y * cp - z * sp, y * sp + z * cp
            return c + np.array([x * cy + z1 * sy, y1, -x * sy + z1 * cy])

        corners = {}
        for ix, x in ((0, -hx), (1, hx)):
            for iy, y in ((0, -hy), (1, hy)):
                for iz, z in ((0, -hz), (1, hz)):
                    corners[(ix, iy, iz)] = P(x, y, z)
        k = corners
        if "Z" in faces:
            self.quad(mat, k[0, 0, 1], k[1, 0, 1], k[1, 1, 1], k[0, 1, 1])
        if "z" in faces:
            self.quad(mat, k[1, 0, 0], k[0, 0, 0], k[0, 1, 0], k[1, 1, 0])
        if "X" in faces:
            self.quad(mat, k[1, 0, 1], k[1, 0, 0], k[1, 1, 0], k[1, 1, 1])
        if "x" in faces:
            self.quad(mat, k[0, 0, 0], k[0, 0, 1], k[0, 1, 1], k[0, 1, 0])
        if "Y" in faces:
            self.quad(mat, k[0, 1, 1], k[1, 1, 1], k[1, 1, 0], k[0, 1, 0])
        if "y" in faces:
            self.quad(mat, k[0, 0, 0], k[1, 0, 0], k[1, 0, 1], k[0, 0, 1])

    def box(self, mat, lo, hi, faces="xXyYzZ"):
        lo, hi = v3(lo), v3(hi)
        self.obox(mat, (lo + hi) / 2, hi - lo, 0.0, faces)

    def segment_box(self, mat, a, b, width, height, faces="xXyYzZ", y_offset=0.0):
        a, b = v3(a), v3(b)
        d = b - a
        horiz = math.hypot(d[0], d[2])
        if horiz < 1e-6:
            return
        yaw = math.atan2(d[0], d[2])
        pitch = -math.atan2(d[1], horiz)
        length = math.sqrt(horiz * horiz + d[1] * d[1])
        mid = (a + b) / 2 + np.array([0, y_offset, 0])
        self.obox(mat, mid, (width, height, length), yaw, faces, pitch)

    def cylinder(self, mat, base, radius, height, segs=12, top_radius=None, caps=True, smooth=True):
        base = v3(base)
        rt = radius if top_radius is None else top_radius
        p = self.part(mat)
        tile = MATERIALS[mat]["tile"]
        circ = 2 * math.pi * max(radius, rt)
        start = p.count()
        slope = (radius - rt) / max(height, 1e-6)
        for s in range(segs + 1):
            a = 2 * math.pi * s / segs
            ca, sa = math.cos(a), math.sin(a)
            n = normalize(np.array([sa, slope, ca]))
            for r, y in ((radius, 0.0), (rt, height)):
                p.pos.append(base + np.array([sa * r, y, ca * r]))
                p.nrm.append(n)
                p.uv.append((s / segs * circ / tile, -y / tile))
        for s in range(segs):
            i = start + s * 2
            p.idx.extend((i, i + 2, i + 3, i, i + 3, i + 1))
        if caps:
            for r, y, up in ((rt, height, True), (radius, 0.0, False)):
                if r <= 1e-4:
                    continue
                ring = [base + np.array([math.sin(2 * math.pi * s / segs) * r, y, math.cos(2 * math.pi * s / segs) * r]) for s in range(segs)]
                self.poly(mat, ring if up else ring[::-1])

    def cone(self, mat, base, radius, height, segs=12):
        self.cylinder(mat, base, radius, height, segs, top_radius=0.0)

    def dome(self, mat, centre, radius, height=None, segs=16, rings=6, flip=False):
        c = v3(centre)
        h = radius if height is None else height
        p = self.part(mat)
        tile = MATERIALS[mat]["tile"]
        start = p.count()
        for r in range(rings + 1):
            phi = 0.5 * math.pi * r / rings
            cr, sr = math.cos(phi), math.sin(phi)
            for s in range(segs + 1):
                a = 2 * math.pi * s / segs
                q = c + np.array([math.sin(a) * cr * radius, sr * h, math.cos(a) * cr * radius])
                p.pos.append(q)
                p.nrm.append(normalize(np.array([math.sin(a) * cr / radius, sr / h, math.cos(a) * cr / radius])))
                p.uv.append((s / segs * 2 * math.pi * radius / tile, -r / rings * h * 1.6 / tile))
        for r in range(rings):
            for s in range(segs):
                i0 = start + r * (segs + 1) + s
                i1, i2, i3 = i0 + 1, i0 + segs + 2, i0 + segs + 1
                p.idx.extend((i0, i2, i1, i0, i3, i2) if flip else (i0, i1, i2, i0, i2, i3))

    def ellipsoid(self, mat, centre, rx, ry, rz, segs=18, rings=10):
        c = v3(centre)
        p = self.part(mat)
        tile = MATERIALS[mat]["tile"]
        start = p.count()
        for r in range(rings + 1):
            th = math.pi * r / rings
            for s in range(segs + 1):
                ph = 2 * math.pi * s / segs
                d = np.array([math.sin(th) * math.cos(ph), math.sin(th) * math.sin(ph), math.cos(th)])
                p.pos.append(c + d * np.array([rx, ry, rz]))
                p.nrm.append(normalize(d / np.array([rx, ry, rz])))
                p.uv.append((s / segs * 2 * math.pi * max(rx, ry) / tile, r / rings * math.pi * rz / tile))
        for r in range(rings):
            for s in range(segs):
                i0 = start + r * (segs + 1) + s
                i1, i2, i3 = i0 + 1, i0 + segs + 2, i0 + segs + 1
                p.idx.extend((i0, i2, i1, i0, i3, i2))

    def prism(self, mat, outline, y0, y1, top=True, bottom=False, sides=True):
        pts = upward_outline([v3(q[0], 0, q[1]) for q in outline])
        n = len(pts)
        if sides:
            for i in range(n):
                a, b = pts[i], pts[(i + 1) % n]
                self.quad(mat, a + [0, y0, 0], b + [0, y0, 0], b + [0, y1, 0], a + [0, y1, 0])
        if top:
            self.poly(mat, [q + [0, y1, 0] for q in pts])
        if bottom:
            self.poly(mat, [q + [0, y0, 0] for q in pts][::-1])

    def merge(self, other, matrix=None):
        for mat, src in other.parts.items():
            dst = self.part(mat)
            base = dst.count()
            if matrix is None:
                dst.pos.extend(src.pos)
                dst.nrm.extend(src.nrm)
            else:
                rot, off = matrix[:3, :3], matrix[:3, 3]
                if src.pos:
                    dst.pos.extend(map(tuple, (np.asarray(src.pos) @ rot.T + off).tolist()))
                    dst.nrm.extend(map(tuple, (np.asarray(src.nrm) @ rot.T).tolist()))
            dst.uv.extend(src.uv)
            dst.idx.extend(base + i for i in src.idx)


def upward_outline(pts):
    ny = 0.0
    for i in range(len(pts)):
        a, b = pts[i], pts[(i + 1) % len(pts)]
        ny += a[2] * b[0] - a[0] * b[2]
    return pts if ny > 0 else pts[::-1]


def yaw_matrix(yaw, offset=(0.0, 0.0, 0.0)):
    c, s = math.cos(yaw), math.sin(yaw)
    m = np.eye(4)
    m[:3, :3] = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    m[:3, 3] = offset
    return m

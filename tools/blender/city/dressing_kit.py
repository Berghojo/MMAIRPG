"""Small solid shapes for the dressed street props: staves, sacks, ropes, leaves, lumps, cloth and ring stones.
Every shape is closed (or cut from a double-sided cloth material) and is placed by the piece script that uses it."""

import math

from city_kit import Piece

import bmesh
from mathutils import Euler, Matrix, Vector

LEAF_TURN = math.pi * (3.0 - math.sqrt(5.0))


class Dressed(Piece):
    def solid(self, mat, low, high, smooth=False):
        bm = self._bm(mat)
        a = [bm.verts.new(p) for p in low]
        b = [bm.verts.new(p) for p in high]
        faces = [bm.faces.new(a[::-1]), bm.faces.new(b)]
        for k in range(len(a)):
            n = (k + 1) % len(a)
            faces.append(bm.faces.new((a[k], a[n], b[n], b[k])))
        for face in faces[2:]:
            face.smooth = smooth

    def arc_block(self, mat, center, inner, outer, height, start, end, steps=4, chamfer=0.02):
        x, y, z = center

        def loop(angle):
            ca, sa = math.cos(angle), math.sin(angle)
            section = ((inner, chamfer), (inner + chamfer, 0.0), (outer - chamfer, 0.0), (outer, chamfer),
                       (outer, height - chamfer), (outer - chamfer, height), (inner + chamfer, height), (inner, height - chamfer))
            return [(x + ca * r, y + sa * r, z + h) for r, h in section]

        bm = self._bm(mat)
        rings = [[bm.verts.new(p) for p in loop(start + (end - start) * k / steps)] for k in range(steps + 1)]
        for a, b in zip(rings[:-1], rings[1:]):
            for k in range(8):
                bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
        bm.faces.new(rings[0][::-1])
        bm.faces.new(rings[-1])

    def tube(self, mat, points, radius, sides=6, closed=False, taper=1.0):
        points = [Vector(p) for p in points]
        count = len(points)
        bm = self._bm(mat)
        rings, side = [], None
        for i, p in enumerate(points):
            before = points[i - 1] if closed or i > 0 else p
            after = points[(i + 1) % count] if closed or i < count - 1 else p
            way = (after - before).normalized()
            if side is None:
                side = way.orthogonal().normalized()
            else:
                side = (side - way * side.dot(way)).normalized()
            other = way.cross(side)
            r = radius * (1.0 + (taper - 1.0) * i / max(1, count - 1))
            rings.append([bm.verts.new(p + side * math.cos(2 * math.pi * k / sides) * r + other * math.sin(2 * math.pi * k / sides) * r)
                          for k in range(sides)])
        pairs = list(zip(rings[:-1], rings[1:]))
        if closed:
            first, last = rings[0], rings[-1]
            shift = min(range(sides), key=lambda s: sum((last[k].co - first[(k + s) % sides].co).length for k in range(sides)))
            pairs.append((last, [first[(k + shift) % sides] for k in range(sides)]))
        for a, b in pairs:
            for k in range(sides):
                face = bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
                face.smooth = True
        if not closed:
            bm.faces.new(rings[0][::-1])
            bm.faces.new(rings[-1])

    def loop_rope(self, mat, center, radius, thick, tilt=(0.0, 0.0, 0.0), squash=1.0, segs=20, sides=5):
        turn = Euler(tilt, "XYZ").to_matrix()
        self.tube(mat, [Vector(center) + turn @ Vector((math.cos(a) * radius, math.sin(a) * radius * squash, 0.0))
                        for a in (2 * math.pi * k / segs for k in range(segs))], thick, sides, closed=True)

    def coil(self, mat, center, radius, thick, turns, segs=16):
        x, y, z = center
        for k in range(turns):
            self.loop_rope(mat, (x + 0.012 * (k % 2), y - 0.008 * (k % 3), z + thick * (1.0 + 1.7 * k)),
                           radius - 0.008 * k, thick, segs=segs)

    def lump(self, mat, center, size, turn=(0.0, 0.0, 0.0), detail=1):
        bm = self._bm(mat)
        matrix = Matrix.Translation(center) @ Euler(turn, "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((*size, 1.0))
        bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=0.5, matrix=matrix)

    def ball(self, mat, center, size, turn=(0.0, 0.0, 0.0), detail=3):
        bm = self._bm(mat)
        matrix = Matrix.Translation(center) @ Euler(turn, "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((*size, 1.0))
        made = bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=0.5, matrix=matrix)
        for vert in made["verts"]:
            for face in vert.link_faces:
                face.smooth = True

    def turned(self, mat, center, profile, segs=14, squash=1.0, yaw=0.0, lean=(0.0, 0.0), smooth=True):
        bm = self._bm(mat)
        base = Vector(center)
        turn = Euler((lean[0], lean[1], yaw), "XYZ").to_matrix()
        rings = []
        for r, z in profile:
            rings.append([bm.verts.new(base + turn @ Vector((math.cos(2 * math.pi * k / segs) * r,
                                                            math.sin(2 * math.pi * k / segs) * r * squash, z)))
                          for k in range(segs)])
        for a, b in zip(rings[:-1], rings[1:]):
            for k in range(segs):
                face = bm.faces.new((a[k], a[(k + 1) % segs], b[(k + 1) % segs], b[k]))
                face.smooth = smooth
        bm.faces.new(rings[0][::-1])
        bm.faces.new(rings[-1])

    def sack(self, mat, center, radius, height, yaw=0.0, lean=(0.0, 0.0), tie="straw"):
        r, h = radius, height
        self.turned(mat, center, ((r * 0.62, 0.0), (r * 0.96, h * 0.07), (r * 1.06, h * 0.26), (r * 0.98, h * 0.52),
                                  (r * 0.74, h * 0.74), (r * 0.30, h * 0.86), (r * 0.24, h * 0.90), (r * 0.40, h), (r * 0.16, h * 0.96)),
                    segs=12, squash=0.74, yaw=yaw, lean=lean)
        turn = Euler((lean[0], lean[1], yaw), "XYZ").to_matrix()
        neck = Vector(center) + turn @ Vector((0.0, 0.0, h * 0.89))
        self.loop_rope(tie, tuple(neck), r * 0.28, 0.018, tilt=(lean[0], lean[1], yaw), squash=0.8, segs=10, sides=4)

    def leaf(self, mat, root, toward, length, width, thick=0.012):
        root, way = Vector(root), Vector(toward).normalized()
        side = way.cross(Vector((0, 0, 1)))
        side = side.normalized() if side.length > 1e-3 else Vector((1, 0, 0))
        up = side.cross(way).normalized()
        bm = self._bm(mat)
        tail, tip = bm.verts.new(root), bm.verts.new(root + way * length)
        mid = root + way * length * 0.45
        left, right = bm.verts.new(mid - side * width / 2), bm.verts.new(mid + side * width / 2)
        top, under = bm.verts.new(mid + up * thick), bm.verts.new(mid - up * thick)
        for a, b in ((tail, left), (left, tip), (tip, right), (right, tail)):
            bm.faces.new((a, b, top))
            bm.faces.new((b, a, under))

    def leaf_ball(self, mat, center, radii, leaves, length, width, lift=0.35, start=0.0):
        x, y, z = center
        rx, ry, rz = radii
        self.ball(mat, center, (rx * 1.7, ry * 1.7, rz * 1.7), detail=2)
        for k in range(leaves):
            h = 1.0 - 1.75 * (k + 0.5) / leaves
            ring = math.sqrt(max(0.0, 1.0 - h * h))
            a = k * LEAF_TURN + start
            out = Vector((math.cos(a) * ring, math.sin(a) * ring, h))
            at = Vector((x + out.x * rx * 0.86, y + out.y * ry * 0.86, z + out.z * rz * 0.86))
            twist = Vector((-math.sin(a), math.cos(a), 0.0)) * (0.7 if k % 2 else -0.5)
            self.leaf(mat, at, out * 0.75 + twist + Vector((0, 0, lift)), length, width)

    def bloom(self, petals, heart, center, radius, count=6, tip=0.35, start=0.0):
        x, y, z = center
        for k in range(count):
            a = 2 * math.pi * k / count + start
            way = (math.cos(a), math.sin(a), tip)
            self.leaf(petals, center, way, radius, radius * 0.72, radius * 0.1)
        self.lump(heart, (x, y, z + radius * 0.16), (radius * 0.55, radius * 0.55, radius * 0.45))

    def cloth(self, mat, rows):
        bm = self._bm(mat)
        grid = [[bm.verts.new(p) for p in row] for row in rows]
        for a, b in zip(grid[:-1], grid[1:]):
            for k in range(len(a) - 1):
                face = bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
                face.smooth = True

    def stave_barrel(self, base, radius, height, staves=14, wood=("planks_dark", "timber"), hoop="iron", lid=True, yaw=0.0):
        x, y, z = base
        belly = ((0.84, 0.0), (0.95, 0.2), (1.0, 0.5), (0.95, 0.8), (0.84, 1.0))
        step = 2 * math.pi / staves
        for k in range(staves):
            mat = wood[1] if k % 5 == 3 else wood[0]
            a0, a1 = yaw + k * step + 0.012, yaw + (k + 1) * step - 0.012
            bm = self._bm(mat)
            proud = 0.012 if k % 3 == 0 else 0.0
            rings = []
            for f, h in belly:
                r = radius * f + proud
                rings.append([bm.verts.new((x + math.cos(a) * q, y + math.sin(a) * q, z + h * height))
                              for a, q in ((a0, r - 0.035), (a0, r), (a1, r), (a1, r - 0.035))])
            for low, high in zip(rings[:-1], rings[1:]):
                for i in range(4):
                    bm.faces.new((low[i], low[(i + 1) % 4], high[(i + 1) % 4], high[i]))
            bm.faces.new(rings[0][::-1])
            bm.faces.new(rings[-1])
        for frac in (0.07, 0.27, 0.73, 0.93):
            r = radius * (0.84 + 0.16 * math.sin(math.pi * min(0.95, max(0.05, frac)))) + 0.014
            self.turned(hoop, (x, y, z + height * frac - 0.028), ((r - 0.01, 0.0), (r, 0.008), (r, 0.048), (r - 0.01, 0.056)),
                        segs=staves * 2, smooth=False)
            for n in (1, 2):
                a = yaw + n * 2.3 + frac * 5.0
                self.lump(hoop, (x + math.cos(a) * r, y + math.sin(a) * r, z + height * frac), (0.03, 0.03, 0.03))
        if lid:
            inner = radius * 0.80
            for k in range(5):
                u = -inner + inner * 2 * (k + 0.5) / 5
                half = math.sqrt(max(0.0, inner * inner - u * u)) + 0.01
                self.box(wood[k % 2], (x + u * math.cos(yaw), y + u * math.sin(yaw), z + height - 0.05),
                         (inner * 0.4 - 0.008, half * 2, 0.03), rot=(0, 0, yaw))

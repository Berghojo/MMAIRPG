"""The builder's basic shapes at close-up quality for everything seen from walking distance: rounder cylinders, domes and
arches, chamfered blocks and beams, lathe profiles that curve through their authored points. The scripts of the pieces
keep their numbers; footprints and heights stay the same."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

import blender_hero_assets as hero  # noqa: E402
import bmesh  # noqa: E402
from mathutils import Euler, Matrix, Vector  # noqa: E402

import mm_detail  # noqa: E402

CHORD = 0.12
MOST_SEGMENTS = 96
CHAMFER_SHARE, WIDEST_CHAMFER, THINNEST_BLOCK = 0.07, 0.035, 0.05
FACETED_BELOW = 7
SMOOTH_TURN = math.radians(40.0)
STEPS = 2


def round_segments(segments, radius):
    if segments < FACETED_BELOW:
        return segments
    wanted = max(segments * 2, min(segments * 3, math.ceil(2 * math.pi * abs(radius) / CHORD)))
    return max(segments, min(MOST_SEGMENTS, wanted))


def smooth_line(points, steps=STEPS, turn=SMOOTH_TURN):
    """The line with in-between points on its gentle bends; corners sharper than `turn` stay corners."""
    points = [Vector(p) for p in points]
    last = len(points) - 1
    if last < 2:
        return points
    gentle = [0 < i < last and 1e-3 < mm_detail.turn(points[i - 1], points[i], points[i + 1]) < turn for i in range(last + 1)]
    out = []
    for i in range(last):
        start, end = points[i], points[i + 1]
        out.append(start)
        if gentle[i] or gentle[i + 1]:
            before = points[i - 1] if gentle[i] else start - (end - start)
            after = points[i + 2] if gentle[i + 1] else end + (end - start)
            out += [mm_detail.curve_point(before, start, end, after, k / steps) for k in range(1, steps)]
    return [*out, points[-1]]


def chamfer_of(size):
    return min(CHAMFER_SHARE * min(size), WIDEST_CHAMFER) if min(size) >= THINNEST_BLOCK else 0.0


class FineBuilder(hero.Builder):
    def box(self, mat, center, size, rot=(0.0, 0.0, 0.0), bevel=0.0):
        size = tuple(abs(s) for s in size)
        matrix = Matrix.Translation(center) @ Euler(rot, "XYZ").to_matrix().to_4x4()
        self.block(mat, matrix, size, bevel or chamfer_of(size), 3 if bevel else 1)

    def block(self, mat, matrix, size, bevel, segments):
        bm = self._bm(mat)
        verts = bmesh.ops.create_cube(bm, size=1.0, matrix=matrix @ Matrix.Diagonal((*size, 1.0)))["verts"]
        if bevel > 0.0:
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=segments, affect="EDGES", clamp_overlap=True)

    def beam(self, mat, p0, p1, w, h=None):
        h = w if h is None else h
        start, end = Vector(p0), Vector(p1)
        way = end - start
        if way.length < 1e-4:
            return
        size = (abs(w), abs(h), way.length)
        matrix = Matrix.Translation((start + end) * 0.5) @ way.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        self.block(mat, matrix, size, chamfer_of(size), 1)

    def cyl(self, mat, base, r_bot, r_top, h, segs=16, rot=(0.0, 0.0, 0.0), smooth=True):
        if smooth:
            segs = round_segments(segs, max(abs(r_bot), abs(r_top)))
        super().cyl(mat, base, r_bot, r_top, h, segs, rot, smooth)

    def lathe(self, mat, center, profile_rz, segs=24, smooth=True):
        if smooth:
            segs = round_segments(segs, max(r for r, _ in profile_rz))
            profile_rz = [(max(p.x, 0.0), p.y) for p in smooth_line([(r, z, 0.0) for r, z in profile_rz])]
        super().lathe(mat, center, profile_rz, segs, smooth)

    def torus_ring(self, mat, center, major_r, minor_r, segs=36, tube_segs=10, rot=(0.0, 0.0, 0.0)):
        super().torus_ring(mat, center, major_r, minor_r, round_segments(segs, major_r), max(8, min(16, tube_segs * 2)), rot)

    def arch(self, mat, center, span, rise, depth, thick, segs=12, rot_z=0.0, pointed=False):
        super().arch(mat, center, span, rise, depth, thick, segs * 2, rot_z, pointed)

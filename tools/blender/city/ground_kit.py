"""Flat things lying on the paving: single leaves, sheets of paper, stalks. Shared by the litter pieces of this folder."""

import math

from mathutils import Vector

LIFT = 0.012


def _face_up(bm, verts):
    face = bm.faces.new(verts)
    face.normal_update()
    if face.normal.z < 0.0:
        face.normal_flip()


def lying_leaf(piece, mat, x, y, length, turn, tilt=0.0, broad=0.36, curl=0.18):
    """A five pointed outline on the ground, its tips curled up."""
    bm = piece._bm(mat)
    way = Vector((math.cos(turn), math.sin(turn), 0.0))
    side = Vector((-way.y, way.x, 0.0))
    at = Vector((x, y, LIFT))
    up = Vector((0.0, 0.0, 1.0))
    spine = [at - way * length * 0.5 + up * length * curl, at, at + way * length * 0.5 + up * length * curl * 1.3]
    flanks = [at + side * s * length * broad - way * length * 0.06 + up * length * (curl * 0.8 + s * tilt) for s in (-1.0, 1.0)]
    points = [bm.verts.new(p) for p in (*spine, *flanks)]
    for flank in (points[3], points[4]):
        _face_up(bm, (points[0], points[1], flank))
        _face_up(bm, (points[1], points[2], flank))


def sheet(piece, mat, x, y, width, depth, turn, lifted=0.03):
    """A sheet of paper with one corner standing off the ground."""
    bm = piece._bm(mat)
    c, s = math.cos(turn), math.sin(turn)
    corners = [(-width / 2, -depth / 2, 0.0), (width / 2, -depth / 2, 0.0), (width / 2, depth / 2, lifted), (-width / 2, depth / 2, lifted * 0.2)]
    _face_up(bm, [bm.verts.new((x + px * c - py * s, y + px * s + py * c, LIFT + h)) for px, py, h in corners])


def stalk(piece, mat, x, y, length, turn, thick=0.006, lift=0.0):
    bm = piece._bm(mat)
    way = Vector((math.cos(turn), math.sin(turn), 0.0)) * length / 2
    side = Vector((-math.sin(turn), math.cos(turn), 0.0)) * thick
    at = Vector((x, y, LIFT + lift))
    _face_up(bm, [bm.verts.new(q) for q in (at - way - side, at + way - side, at + way + side + Vector((0, 0, 0.01)), at - way + side)])


def windrow(count, half_length, depth, wander=(0.0, 0.31, -0.22, 0.12, -0.38, 0.24, -0.08)):
    """Places blown against a wall: dense at the wall (positive y), thinning towards the street and both ends."""
    golden = 0.6180339887
    for k in range(count):
        along = ((k * golden) % 1.0) * 2.0 - 1.0
        share = ((k * golden * golden * 1.7 + 0.13) % 1.0) ** 1.8
        reach = 1.0 - 0.75 * along * along
        yield along * half_length + wander[k % len(wander)] * 0.2, depth * (0.5 - share * reach), k * 2.399963

"""Plant shapes shared by the tree pieces: tapered limbs, serrated conifer boughs and leaf sprigs.

The sheets are open and single layered; their materials are double sided.
"""

import math

from mathutils import Vector

UP = Vector((0.0, 0.0, 1.0))
GOLDEN_ANGLE = math.pi * (3.0 - math.sqrt(5.0))
NOTCH_WIDTH = 0.42
TOOTH_REACH = 0.11
LEAFLETS = ((0.0, 1.0), (0.85, 0.82), (-0.85, 0.82), (1.75, 0.62), (-1.75, 0.62))
LEAF_WAIST, LEAF_HALF_WIDTH, LEAF_STEM, LEAF_CUP = 0.5, 0.23, 0.12, 0.16
CLUSTER_DEPTHS = (1.0, 0.78, 0.94, 0.66, 0.88, 1.0, 0.72)
CLUSTER_SIZES = (1.0, 0.84, 1.12, 0.92, 0.78)
CLUSTER_ROLLS = (0.0, 2.1, 4.4, 1.2, 3.3, 5.5)


def _face(bm, verts, smooth=False):
    face = bm.faces.new(verts)
    face.smooth = smooth


def _frame(way):
    side = way.cross(UP)
    if side.length < 1e-4:
        side = Vector((1.0, 0.0, 0.0))
    side.normalize()
    return side, side.cross(way).normalized()


def limb(piece, mat, points, radii, segs=7):
    """A closed tapered tube through the points."""
    bm = piece._bm(mat)
    points = [Vector(q) for q in points]
    rings = []
    side = None
    for i, at in enumerate(points):
        way = (points[min(i + 1, len(points) - 1)] - points[max(i - 1, 0)]).normalized()
        if side is None:
            side = _frame(way)[0]
        side = (side - way * side.dot(way)).normalized()
        other = way.cross(side)
        rings.append([bm.verts.new(at + (side * math.cos(a) + other * math.sin(a)) * radii[i])
                      for a in (2.0 * math.pi * k / segs for k in range(segs))])
    for low, high in zip(rings[:-1], rings[1:]):
        for k in range(segs):
            n = (k + 1) % segs
            _face(bm, (low[k], low[n], high[n], high[k]), True)
    _face(bm, rings[0][::-1])
    _face(bm, rings[-1])


def bough(piece, mat, root, azimuth, length, width, rise, droop, curl, segments=4, fold=0.34):
    """A conifer bough: a serrated fan along a spine that sags and lifts again at its tip."""
    bm = piece._bm(mat)
    root = Vector(root)
    way = Vector((math.cos(azimuth), math.sin(azimuth), 0.0))
    side = Vector((-way.y, way.x, 0.0))

    def spine(t):
        return root + way * length * t + UP * (rise * t - droop * t * t + curl * t ** 4)

    def half(t):
        return width * (1.0 - t) ** 0.6 * min(1.0, 0.45 + 2.2 * t)

    def edge(t, sign, share, reach):
        wide = half(t) * share
        return spine(t) + side * sign * wide + way * reach - UP * wide * fold

    spines = [bm.verts.new(spine(k / segments)) for k in range(segments + 1)]
    for sign in (-1.0, 1.0):
        notches = [bm.verts.new(edge(k / segments, sign, NOTCH_WIDTH, 0.0)) for k in range(segments)]
        notches.append(spines[segments])
        for k in range(segments):
            tooth = bm.verts.new(edge((k + 0.45) / segments, sign, 1.0, length * TOOTH_REACH))
            _face(bm, (spines[k], notches[k], tooth))
            _face(bm, (spines[k], tooth, spines[k + 1]))
            if k + 1 < segments:
                _face(bm, (spines[k + 1], tooth, notches[k + 1]))


def leaf(piece, mat, base, way, normal, length, half_width=LEAF_HALF_WIDTH):
    """One folded leaf from `base` towards `way`, facing `normal`."""
    bm = piece._bm(mat)
    base, way = Vector(base), Vector(way).normalized()
    normal = Vector(normal)
    normal = (normal - way * normal.dot(way)).normalized()
    side = way.cross(normal)
    waist = base + way * length * LEAF_WAIST + normal * length * LEAF_CUP
    start = bm.verts.new(base)
    tip = bm.verts.new(base + way * length)
    for sign in (-1.0, 1.0):
        flank = bm.verts.new(waist + side * sign * length * half_width - normal * length * LEAF_CUP * 0.6)
        middle = bm.verts.new(waist)
        _face(bm, (start, flank, middle))
        _face(bm, (middle, flank, tip))


def blade(piece, mat, base, way, normal, length, half_width):
    """A two triangle leaf folded along its midrib."""
    bm = piece._bm(mat)
    base, way = Vector(base), Vector(way).normalized()
    normal = Vector(normal)
    normal = (normal - way * normal.dot(way)).normalized()
    side = way.cross(normal)
    waist = base + way * length * LEAF_WAIST - normal * length * LEAF_CUP
    start = bm.verts.new(base)
    tip = bm.verts.new(base + way * length)
    for sign in (-1.0, 1.0):
        _face(bm, (start, bm.verts.new(waist + side * sign * length * half_width), tip))


def sprig(piece, mat, center, normal, size, roll):
    """Five leaves spread from one stalk."""
    normal = Vector(normal).normalized()
    side, other = _frame(normal)
    center = Vector(center)
    for turn, scale in LEAFLETS:
        way = side * math.cos(roll + turn) + other * math.sin(roll + turn)
        blade(piece, mat, center + way * size * LEAF_STEM, way - normal * 0.25, normal, size * scale * 0.72, 0.34)


def cluster(piece, mat, center, radii, count, size, phase=0.0, lowest=-0.55):
    """Sprigs over an ellipsoid crown, set at authored depths so that the outline breaks up."""
    center, radii = Vector(center), Vector(radii)
    for i in range(count):
        height = 1.0 - (1.0 - lowest) * (i + 0.5) / count
        ring = math.sqrt(max(0.0, 1.0 - height * height))
        angle = i * GOLDEN_ANGLE + phase
        unit = Vector((math.cos(angle) * ring, math.sin(angle) * ring, height))
        depth = CLUSTER_DEPTHS[i % len(CLUSTER_DEPTHS)]
        reach = Vector([unit[k] * max(radii[k] - size * 0.55, 0.1) * depth for k in range(3)])
        sprig(piece, mat, center + reach, unit + UP * 0.45, size * CLUSTER_SIZES[i % len(CLUSTER_SIZES)],
              CLUSTER_ROLLS[i % len(CLUSTER_ROLLS)] + angle)


CORE_SHARE = 0.62


def crown(piece, mat, center, radii, count, size, phase=0.0, lowest=-0.6):
    """A leaf crown around a small dark core, so that sky shows at the rim but not through the middle."""
    x, y, z = center
    reach = min(radii[0], radii[1]) * CORE_SHARE
    piece.dome(mat, (x, y, z), reach, radii[2] * CORE_SHARE, segs=6, rings=2)
    piece.dome(mat, (x, y, z), reach, -radii[2] * CORE_SHARE * 0.6, segs=6, rings=1)
    cluster(piece, mat, center, radii, count, size, phase, lowest)

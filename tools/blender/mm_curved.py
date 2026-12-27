"""Curved subdivision for the close-up level: edges whose surface or line bends away from them by more than FINEST_BEND get
a vertex in the middle, flat parts stay as they are. Authored vertices never move, new ones follow the curvature given by
the normals at both ends of their edge. Hard edges and openings stay sharp lines and only curve along themselves."""
import math

import numpy as np

HARD_EDGE = math.cos(math.radians(40.0))
STRAIGHT_ON = math.cos(math.radians(50.0))
MOST_BULGE = 0.16
FINEST_BEND = 0.0003
ROLLED_FROM = math.radians(60.0)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def edge_table(faces):
    """Unique edges, the edge of every triangle side (01, 12, 20) and up to two triangles per edge (-1: open)."""
    sides = np.sort(np.stack([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]], axis=1).reshape(-1, 2), axis=1)
    edges, side_edge, uses = np.unique(sides, axis=0, return_inverse=True, return_counts=True)
    side_edge = side_edge.reshape(-1)
    owner = np.repeat(np.arange(len(faces)), 3)
    order = np.argsort(side_edge, kind="stable")
    first = np.concatenate([[0], np.cumsum(uses)[:-1]])
    adjacent = np.full((len(edges), 2), -1)
    adjacent[:, 0] = owner[order[first]]
    paired = uses == 2
    adjacent[paired, 1] = owner[order[first[paired] + 1]]
    return edges, side_edge.reshape(-1, 3), adjacent, uses


def line_tangents(points, edges, sharp):
    """Direction in which the line of hard edges runs through each end of every edge; zero where lines cross or turn a corner."""
    count = np.bincount(edges[sharp].ravel(), minlength=len(points))
    other = np.zeros((len(points), 2), int)
    filled = np.zeros(len(points), int)
    for a, b in edges[sharp]:
        for here, there in ((a, b), (b, a)):
            if filled[here] < 2:
                other[here, filled[here]] = there
            filled[here] += 1
    tangents = np.zeros((len(edges), 2, 3))
    for end in (0, 1):
        here, there = edges[:, end], edges[:, 1 - end]
        beyond = np.where(other[here, 0] == there, other[here, 1], other[here, 0])
        ahead, behind = unit(points[there] - points[here]), unit(points[here] - points[beyond])
        runs_on = sharp & (count[here] == 2) & ((ahead * behind).sum(axis=1) > STRAIGHT_ON)
        tangents[:, end] = np.where(runs_on[:, None], unit(ahead + behind), ahead)
    return tangents


def corner_normals(points, faces):
    a, b, c = (points[faces[:, k]] for k in range(3))
    return np.cross(b - a, c - a)


def smooth_normals(points, faces, weighted, edges, side_edge, adjacent, sharp):
    """Per triangle corner: the area-weighted normal of all triangles reachable round the vertex without crossing a hard edge."""
    parent = np.arange(len(faces) * 3)

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    corner_of = {}
    for t, face in enumerate(faces.tolist()):
        for k, v in enumerate(face):
            corner_of[(t, v)] = 3 * t + k
    for e in np.nonzero(~sharp)[0].tolist():
        s, t = adjacent[e]
        for v in edges[e].tolist():
            a, b = find(corner_of[(s, v)]), find(corner_of[(t, v)])
            if a != b:
                parent[a] = b
    group = np.array([find(x) for x in range(len(parent))])
    total = np.zeros((len(parent), 3))
    np.add.at(total, group, np.repeat(weighted, 3, axis=0))
    return unit(total[group]).reshape(-1, 3, 3)


def curved(points, faces, finest=FINEST_BEND):
    points, faces = np.asarray(points, float), np.asarray(faces, int)
    proper = (faces[:, 0] != faces[:, 1]) & (faces[:, 1] != faces[:, 2]) & (faces[:, 2] != faces[:, 0])
    faces = faces[proper]
    if not len(faces):
        return points, faces
    weighted = corner_normals(points, faces)
    flat = unit(weighted)
    edges, side_edge, adjacent, uses = edge_table(faces)
    bend = (flat[adjacent[:, 0]] * flat[adjacent[:, 1]]).sum(axis=1)
    sharp = (uses != 2) | (bend < HARD_EDGE)
    corners = smooth_normals(points, faces, weighted, edges, side_edge, adjacent, sharp)
    a, b = points[edges[:, 0]], points[edges[:, 1]]
    way = b - a
    length = np.linalg.norm(way, axis=1, keepdims=True)
    owner = adjacent[:, 0]
    owned = faces[owner]
    normal = [corners[owner, np.argmax(owned == edges[:, [end]], axis=1)] for end in (0, 1)]
    over_surface = -((way * normal[0]).sum(axis=1, keepdims=True) * normal[0] - (way * normal[1]).sum(axis=1, keepdims=True) * normal[1]) / 8
    tangents = line_tangents(points, edges, sharp)
    along_line = (tangents[:, 0] + tangents[:, 1]) * length / 8
    offset = np.where(sharp[:, None], along_line, over_surface)
    size = np.linalg.norm(offset, axis=1, keepdims=True)
    offset *= np.minimum(1.0, MOST_BULGE * length / np.maximum(size, 1e-12))
    split = np.linalg.norm(offset, axis=1) > finest
    index = np.where(split, len(points) + np.cumsum(split) - 1, -1)
    middles = ((a + b) / 2 + offset)[split]
    points = np.concatenate([points, middles])
    return points, divided(points, faces, index[side_edge])


def divided(points, faces, middle):
    """Triangles cut at the middle vertices of their sides 01, 12, 20 (-1: side stays whole)."""
    cuts = (middle >= 0).sum(axis=1)
    out = [faces[cuts == 0]]
    i, j, k, ij, jk, ki = np.concatenate([faces, middle], axis=1)[cuts == 3].T
    out += [np.stack(t, axis=1) for t in ((i, ij, ki), (ij, j, jk), (ki, jk, k), (ij, jk, ki))]
    for wanted, lead in ((1, middle >= 0), (2, middle < 0)):
        chosen = np.nonzero(cuts == wanted)[0]
        first = np.argmax(lead[chosen], axis=1)
        turned = (first[:, None] + np.arange(3)) % 3
        i, j, k = np.take_along_axis(faces[chosen], turned, axis=1).T
        ij, jk, ki = np.take_along_axis(middle[chosen], turned, axis=1).T
        if wanted == 1:
            out += [np.stack(t, axis=1) for t in ((i, ij, k), (ij, j, k))]
            continue
        out.append(np.stack((jk, k, ki), axis=1))
        shorter = np.linalg.norm(points[i] - points[jk], axis=1) < np.linalg.norm(points[j] - points[ki], axis=1)
        out += [np.stack((i, j, jk), axis=1)[shorter], np.stack((i, jk, ki), axis=1)[shorter],
                np.stack((i, j, ki), axis=1)[~shorter], np.stack((j, jk, ki), axis=1)[~shorter]]
    return np.concatenate(out)


def curved_bmesh(bm, finest=FINEST_BEND):
    """The same for a bmesh piece; leaves a triangulated one behind."""
    import bmesh
    bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.verts.index_update()
    points, faces = curved([v.co[:] for v in bm.verts], [[v.index for v in f.verts] for f in bm.faces], finest)
    bm.clear()
    verts = [bm.verts.new(p) for p in points]
    for f in faces.tolist():
        bm.faces.new([verts[x] for x in f])
    return bm


def rolled_edges(points, faces, width):
    """The mesh with its hard edges of 60 degrees and more rounded off over `width` metres."""
    import bmesh
    bm = bmesh.new()
    verts = [bm.verts.new(p) for p in points]
    for f in np.asarray(faces).tolist():
        if bm.faces.get([verts[x] for x in f]) is None:
            bm.faces.new([verts[x] for x in f])
    bm.normal_update()
    hard = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.0) > ROLLED_FROM]
    if hard:
        bmesh.ops.bevel(bm, geom=hard, offset=width, segments=2, profile=0.5, affect="EDGES", clamp_overlap=True)
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
        bmesh.ops.dissolve_degenerate(bm, dist=1e-6, edges=list(bm.edges))
        bmesh.ops.triangulate(bm, faces=list(bm.faces))
    bm.verts.index_update()
    out = np.array([v.co[:] for v in bm.verts]), np.array([[v.index for v in f.verts] for f in bm.faces])
    bm.free()
    return out

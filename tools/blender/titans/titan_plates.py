"""Plates cut to any outline and hammered onto a curved body, with a bevel or a moulded frame along the edge."""
import math

from mathutils import Vector

FRAME = ((-0.16, 0.0), (-0.16, 0.72), (0.02, 1.0), (0.34, 1.0), (0.42, 0.78), (0.70, 0.78), (0.78, 1.0), (0.98, 0.9), (1.1, 0.45), (1.1, 0.0))


def finely(outline, step):
    line = []
    for (x0, y0), (x1, y1) in zip(outline, outline[1:] + outline[:1]):
        count = max(1, math.ceil(math.hypot(x1 - x0, y1 - y0) / step))
        line += [(x0 + (x1 - x0) * k / count, y0 + (y1 - y0) * k / count) for k in range(count)]
    return line


def inset(line, by):
    """The outline moved inwards by `by`, corners mitred."""
    area = sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(line, line[1:] + line[:1]))
    turn, moved = 1 if area > 0 else -1, []
    for k, (x, y) in enumerate(line):
        normals = []
        for (ax, ay), (bx, by_) in ((line[k - 1], (x, y)), ((x, y), line[(k + 1) % len(line)])):
            length = math.hypot(bx - ax, by_ - ay) or 1.0
            normals.append((-(by_ - ay) / length * turn, (bx - ax) / length * turn))
        nx, ny = normals[0][0] + normals[1][0], normals[0][1] + normals[1][1]
        share = 2 / max(nx * nx + ny * ny, 0.9)
        moved.append((x + nx * share * by, y + ny * share * by))
    return moved


def cutout(titan, mat, surface, radius, outline, thick, trim=None, rim=0.4, lift=0.0, step=0.5, bevel=0.12, bolts=0):
    """`outline`: [(angle, height)] on `surface(angle, height, out)`; `radius` turns angles into metres."""
    import bmesh

    line = finely([(a * radius, z) for a, z in outline], step)
    onto = lambda q, out: Vector(surface(q[0] / radius, q[1], lift + out))
    top = inset(line, bevel)
    flat = bmesh.new()
    ring = [flat.verts.new((x, y, 0)) for x, y in top]
    edges = [flat.edges.new((ring[k - 1], ring[k])) for k in range(len(ring))]
    bmesh.ops.triangle_fill(flat, edges=edges, use_beauty=True)
    for axis in (0, 1):
        values = [q[axis] for q in top]
        for k in range(math.floor(min(values) / step), math.ceil(max(values) / step) + 1):
            at, way = [0, 0, 0], [0, 0, 0]
            at[axis], way[axis] = k * step, 1
            bmesh.ops.bisect_plane(flat, geom=flat.verts[:] + flat.edges[:] + flat.faces[:], plane_co=at, plane_no=way, dist=1e-4)
    bm = titan._bm(mat)
    made = {v: bm.verts.new(onto((v.co.x, v.co.y), thick)) for v in flat.verts}
    for face in flat.faces:
        bm.faces.new([made[v] for v in face.verts]).smooth = True
    flat.free()
    walls = [[bm.verts.new(onto(q, out)) for q in shape] for shape, out in ((top, thick), (line, thick - bevel), (line, -0.3))]
    for a, b in zip(walls, walls[1:]):
        for k in range(len(line)):
            bm.faces.new((a[k - 1], a[k], b[k], b[k - 1]))
    if trim:
        frame, high = titan._bm(trim), thick + rim * 0.42
        rings = [[frame.verts.new(onto(q, high * h if h else -0.3)) for q in inset(line, rim * x)] for x, h in FRAME]
        for a, b in zip(rings, rings[1:]):
            for k in range(len(line)):
                frame.faces.new((a[k - 1], a[k], b[k], b[k - 1]))
        middle = inset(line, rim * 0.56)
        every = max(1, round(len(middle) / bolts)) if bolts else 0
        for k in range(0, len(middle), every) if every else ():
            q, out = onto(middle[k], high * 0.8), onto(middle[k], high + 1) - onto(middle[k], high)
            titan.bolt(trim, q, out, rim * 0.62)

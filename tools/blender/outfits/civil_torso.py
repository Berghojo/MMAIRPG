"""Pieces shared by the civilian tops: the shell of a shirt, jacket or coat with its front opening, collars, lapels,
plackets, buttons, pockets, cuffs and stripes."""
import bmesh

from civil_kit import (FRONT, UP, LOD_INFLATE, Mesh, Surface, across, both, disc_studs, grid_mesh, body_radius, keep_above, math,
                       merge, np, panel, pick, radial)

SHELL_TARGETS = (1900, 520, 130)


def top_shell(g, key, neck, hem, sleeve_to=0.93, torso_ease=0.007, arm_ease=0.008, bulge=None, smooth=30):
    """Body and sleeves from the neck hole down to `hem`; sleeve_to is the share of the forearm the sleeve covers,
    negative for a sleeve ending that far along the upper arm, None for no sleeves."""
    ref = g.ref
    rules = {"pelvis": [keep_above(hem)], "spine": [keep_above(hem), neck], "chest": [keep_above(hem), neck], "neck": [neck],
             "shoulder": [neck]}
    if sleeve_to is None:
        rules["upperarm"] = [across(ref, "upperarm_l", "forearm_l", 0.10)]
    elif sleeve_to < 0:
        rules["upperarm"] = [across(ref, "upperarm_l", "forearm_l", -sleeve_to)]
    else:
        wrist = across(ref, "forearm_l", "hand_l", sleeve_to)
        rules.update({"upperarm": [], "forearm": [wrist], "hand": [wrist]})

    def ease(p, base):
        out = np.where(np.isin(base, ("upperarm", "forearm", "hand")), arm_ease, torso_ease).astype(float)
        return out + bulge(p, base) if bulge else out

    return g.shell(key, rules, ease, smooth)


def opened(shell, half, centre_z, top=10.0):
    """The shell slit open down the front, `half(y)` wide either side of the middle."""
    corners = shell.v[shell.f]
    middle = corners.mean(axis=1)
    width = np.array([half(y) for y in middle[:, 1]])
    gone = (middle[:, 2] > centre_z) & (np.abs(middle[:, 0]) < width) & (middle[:, 1] < top)
    faces = shell.f[~gone]
    used = np.unique(faces)
    remap = np.full(len(shell.v), -1)
    remap[used] = np.arange(len(used))
    out = Mesh(shell.v[used].copy(), remap[faces])
    rim = np.unique(out.boundary_edges())
    for i in rim:
        x, y, z = out.v[i]
        if z > centre_z and abs(x) < half(y) + 0.022 and y < top:
            out.v[i, 0] = math.copysign(half(y), x if x != 0 else 1.0)
    return out


def full_surface(g, key, shell):
    return g.cached(("surface", key), lambda: Surface(shell.v, shell.f))


def interp(table):
    ys, values = zip(*sorted(table))
    return lambda y: float(np.interp(y, ys, values))


def neck_ring(g, hole, angle, grow, drop=0.0):
    """A point round the neck: at the height of the neck hole, just off the skin of the neck."""
    z = hole.radii[1] * math.cos(angle)
    y = hole.top - hole.tilt * z - drop
    skin = g.body(("neck", "head", "chest", "shoulder"))
    centre = np.array([0.0, y, neck_middle(g, min(y, hole.top))])
    direction = np.array([hole.radii[0] * math.sin(angle), 0.0, hole.radii[1] * math.cos(angle)])
    limit = np.linalg.norm(direction)
    direction /= limit
    hit = skin.tree.ray_cast(tuple(centre), tuple(direction))[0]
    reach = limit if hit is None else min(limit + 0.02, np.linalg.norm(np.array(hit) - centre) + 0.009)
    point = centre + direction * (reach + grow)
    if abs(angle - math.pi) < 1e-6:
        point[0] = 0.0
    return point


def neck_middle(g, y):
    def make():
        points = g.ref.slice(y, ("neck", "head", "chest"))
        near = points[np.abs(points[:, 0]) < 0.025]
        return (near[:, 1].min() + near[:, 1].max()) / 2 if len(near) else g.fit.neck.centre[1]
    return g.cached(("neck", round(float(y), 3)), make)


def fold_collar(g, lod, surface, hole, slot, gap=0.20, stand=0.022, fold=0.040, tip=0.025, lift=0.007, piping=None):
    """A turned-down collar: a stand up from the neck hole, the flap laid back onto the cloth, pointed in front."""
    cols = pick(lod, 12, 7, 4)
    angles = np.linspace(gap, math.pi, cols + 1)
    rows = [[], [], []]
    for a in angles:
        near = max(0.0, 1.0 - (a - gap) / 0.9)
        rows[0].append(neck_ring(g, hole, a, 0.000, 0.012))
        rows[1].append(neck_ring(g, hole, a, 0.006, -stand * (1.0 - 0.45 * near)))
        flap = neck_ring(g, hole, a, 0.012 + fold, fold * 0.9 + tip * near)
        rows[2].append(surface.nearest(flap, lift + LOD_INFLATE[lod])[0])
    if lod == 2:
        rows = [rows[0], rows[2]]
    shape = grid_mesh(rows, radial(hole.centre[1]), 0.004, rimless=lod == 2)
    g.soft(lod, slot, both(shape), ("neck", "chest", "shoulder"))
    if piping and lod == 0:
        edge = np.array(rows[2])
        out = radial(hole.centre[1])(edge)
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
        strip = panel([edge + out * 0.004, edge + (np.array(rows[1]) - edge) * 0.2 + out * 0.005], 0.002, radial(hole.centre[1]))
        g.soft(lod, piping, both(strip), ("neck", "chest", "shoulder"))


def stand_collar(g, lod, hole, slot, gap=0.30, height=0.045, flare=0.012, piping=None):
    cols = pick(lod, 12, 7, 4)
    angles = np.linspace(gap, math.pi, cols + 1)
    rows = []
    for t in pick(lod, (0.0, 0.5, 1.0), (0.0, 1.0), (0.0, 1.0)):
        row = []
        for a in angles:
            back = 0.55 + 0.45 * (1.0 - math.cos(a)) / 2
            p = neck_ring(g, hole, a, 0.004 + flare * t * t, 0.014)
            p[1] += height * t * back
            row.append(p)
        rows.append(row)
    g.soft(lod, slot, both(grid_mesh(rows, radial(hole.centre[1]), 0.005, rimless=lod == 2)), ("neck", "chest", "shoulder"))
    if piping and lod == 0:
        edge = np.array(rows[-1])
        out = radial(hole.centre[1])(edge)
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
        strip = panel([edge + out * 0.003 + UP * 0.003, edge + out * 0.004 - UP * 0.009], 0.002, radial(hole.centre[1]))
        g.soft(lod, piping, both(strip), ("neck", "chest", "shoulder"))


def facing(g, lod, surface, slot, inner, width, y_top, y_bottom, lift=0.006, rows=10, thickness=0.004, region=None, piping=None):
    """A strip down the left front beginning at x = inner(y), width(share down) wide, mirrored: lapels and plackets."""
    n = pick(lod, rows, max(4, rows // 2), 2)
    grid = []
    lifted = lift + LOD_INFLATE[lod]
    for t in np.linspace(0.0, 1.0, n + 1):
        y = y_top + (y_bottom - y_top) * t
        x0 = inner(y)
        w = width(t)
        grid.append([surface.front(x0 + w * s, y, lifted + 0.002 * math.sin(math.pi * s))[0] for s in pick(lod, (0.0, 0.5, 1.0), (0.0, 1.0), (0.0, 1.0))])
    shape = grid_mesh(grid, lambda p: np.tile(FRONT, (len(p), 1)), thickness, rimless=lod == 2)
    g.soft(lod, slot, both(shape), region or ("pelvis", "spine", "chest", "neck", "shoulder"))
    if piping and lod == 0:
        edge = np.array([row[-1] for row in grid])
        strip = panel(np.stack([edge - np.array([0.004, 0, 0]) + FRONT * 0.004, edge + np.array([0.006, 0, 0]) + FRONT * 0.004], axis=1), 0.002,
                      lambda p: np.tile(FRONT, (len(p), 1)))
        g.soft(lod, piping, both(strip), region or ("pelvis", "spine", "chest", "neck", "shoulder"))


def buttons(g, lod, surface, slot, xs, ys, lift=0.011, radius=0.009, region=("pelvis", "spine", "chest")):
    if lod == 2:
        return
    points, normals = [], []
    for x in xs:
        for y in ys:
            p, n = surface.front(x, y, lift + LOD_INFLATE[lod])
            points.append(p)
            normals.append(n)
    g.soft(lod, slot, disc_studs(points, normals, radius, 0.006, pick(lod, 6, 4, 4)), region)


def pocket(g, lod, surface, slot, x, y, w, h, lift=0.006, flap=None, both_sides=True, button=None, region=("pelvis", "spine", "chest")):
    if lod == 2:
        return
    shape = surface.patch(x, y, w, h, lift + LOD_INFLATE[lod], pick(lod, 2, 1, 1), pick(lod, 2, 1, 1), thickness=0.004)
    g.soft(lod, slot, both(shape) if both_sides else shape, region)
    if flap:
        top = surface.patch(x, y + h / 2 - h * 0.12, w * 1.06, h * 0.30, lift + 0.003 + LOD_INFLATE[lod], 1, pick(lod, 2, 1, 1), thickness=0.004)
        g.soft(lod, flap, both(top) if both_sides else top, region)
    if button and lod == 0:
        buttons(g, lod, surface, button, (x, -x) if both_sides else (x,), (y + h * 0.30,), lift + 0.008, 0.005, region)


def cuffs(g, lod, slot, t, width, ease, thick=0.006, bone="forearm"):
    if lod == 2:
        return
    limb = g.fore(pick(lod, 14, 8, 6)) if bone == "forearm" else g.arm(pick(lod, 14, 8, 6))
    g.pair(lod, slot, limb.band(t, width, ease, thick), bone, ("upperarm", "forearm"))


def striped(shell, edges):
    """Cuts the shell at the given heights and returns (the even bands, the odd bands)."""
    bm = bmesh.new()
    verts = [bm.verts.new(tuple(p)) for p in shell.v]
    for f in shell.f:
        try:
            bm.faces.new([verts[i] for i in f])
        except ValueError:
            pass
    for y in edges:
        geom = bm.faces[:] + bm.edges[:] + bm.verts[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, y, 0), plane_no=(0, 1, 0))
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.verts.ensure_lookup_table()
    bm.verts.index_update()
    v = np.array([p.co[:] for p in bm.verts])
    f = np.array([[p.index for p in face.verts] for face in bm.faces])
    bm.free()
    band = np.searchsorted(np.sort(edges), v[f].mean(axis=1)[:, 1]) % 2
    parts = []
    for wanted in (0, 1):
        faces = f[band == wanted]
        used = np.unique(faces)
        remap = np.full(len(v), -1)
        remap[used] = np.arange(len(used))
        parts.append(Mesh(v[used], remap[faces]))
    return parts

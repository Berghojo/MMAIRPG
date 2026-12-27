import math
import os
import sys

import bpy
import bmesh
import mathutils

import mm_detail as detail
from mm_export import ROLES, SLOTS, export

PREVIEW_COLOURS = {
    "SKIN": ((0.62, 0.42, 0.33), 0.5, 0.0),
    "CLOTH": ((0.18, 0.14, 0.11), 0.85, 0.0),
    "CLOTH2": ((0.28, 0.2, 0.13), 0.8, 0.0),
    "LEATHER": ((0.26, 0.09, 0.04), 0.45, 0.0),
    "METAL": ((0.07, 0.07, 0.075), 0.4, 1.0),
    "TRIM": ((0.78, 0.52, 0.22), 0.3, 1.0),
    "EYES": ((0.9, 0.9, 0.9), 0.2, 0.0),
    "GLOW": ((1.0, 0.42, 0.08), 0.4, 0.0),
    "HAIR": ((0.1, 0.07, 0.05), 0.6, 0.0),
    "FLESH": ((0.5, 0.2, 0.2), 0.5, 0.0),
    "LIPS": ((0.5, 0.25, 0.25), 0.5, 0.0),
    "LASH": ((0.02, 0.02, 0.02), 0.8, 0.0),
    "PRIMARY": ((0.12, 0.1, 0.09), 0.35, 1.0),
    "ACCENT": ((0.78, 0.52, 0.22), 0.3, 1.0),
    "STRAP": ((0.26, 0.12, 0.06), 0.6, 0.0),
    "REFERENCE": ((0.6, 0.5, 0.45), 0.7, 0.0),
}
GLOW_STRENGTH = 6.0
WELD_DISTANCE = 1e-6
ENGINE_CREASE_DEGREES = 40.0
NOMINAL_LIMB_RADIUS = 0.05
BOX_EDGE_SEGMENTS = 3
FEWEST_ROUND_PIPE = 5
SLAB_EDGE_SHARE = 0.3
RIM_BULGE = 0.32


def new_scene(lod_count):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for level in range(lod_count):
        bpy.context.scene.collection.children.link(bpy.data.collections.new(f"LOD{level}"))
    detail.model_level(0)


def material(slot):
    if slot not in SLOTS and slot not in ROLES and slot != "REFERENCE":
        raise SystemExit(f"{slot} is not an engine slot {SLOTS} or role {list(ROLES)}")
    found = bpy.data.materials.get(slot)
    if found:
        return found
    colour, roughness, metallic = PREVIEW_COLOURS[slot]
    made = bpy.data.materials.new(slot)
    made.diffuse_color = (*colour, 1.0)
    made.use_nodes = True
    shader = made.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*colour, 1.0)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    if slot == "GLOW":
        shader.inputs["Emission Color"].default_value = (*colour, 1.0)
        shader.inputs["Emission Strength"].default_value = GLOW_STRENGTH
    return made


def vec(v):
    return mathutils.Vector(v)


def translate(x, y, z):
    return mathutils.Matrix.Translation((x, y, z))


def scale(x, y, z):
    return mathutils.Matrix.Diagonal((x, y, z, 1.0))


def rotate(degrees, axis):
    return mathutils.Matrix.Rotation(math.radians(degrees), 4, axis)


def frame(origin, direction):
    z = vec(direction).normalized()
    helper = vec((0, 1, 0)) if abs(z.y) < 0.9 else vec((1, 0, 0))
    x = helper.cross(z).normalized()
    y = z.cross(x)
    m = mathutils.Matrix.Identity(4)
    for row in range(3):
        m[row][0], m[row][1], m[row][2], m[row][3] = x[row], y[row], z[row], origin[row]
    return m


def lathe(profile, segments, matrix=None, rounded=None):
    """Revolves (radius, z) pairs around local +Z; a radius of 0 closes the end in one pole. Few segments mean facets
    unless `rounded` says otherwise."""
    if rounded is None:
        rounded = segments >= detail.FACETED_BELOW
    segments = detail.round_segments(segments, max(radius for radius, _ in profile), rounded)
    profile = detail.profile(profile, rounded)
    bm = bmesh.new()
    rings = []
    for radius, z in profile:
        if radius <= 0:
            rings.append([bm.verts.new((0, 0, z))])
            continue
        ring = []
        for k in range(segments):
            a = 2 * math.pi * k / segments
            ring.append(bm.verts.new((radius * math.cos(a), radius * math.sin(a), z)))
        rings.append(ring)
    for below, above in zip(rings, rings[1:]):
        if len(below) == 1 and len(above) == 1:
            continue
        for k in range(segments):
            n = (k + 1) % segments
            if len(below) == 1:
                bm.faces.new((below[0], above[n], above[k]))
            elif len(above) == 1:
                bm.faces.new((below[k], below[n], above[0]))
            else:
                bm.faces.new((below[k], below[n], above[n], above[k]))
    if len(rings[0]) > 1:
        bm.faces.new(list(reversed(rings[0])))
    if len(rings[-1]) > 1:
        bm.faces.new(rings[-1])
    return place(bm, matrix)


def tube(radius, z0, z1, segments, bevel=0.0, matrix=None):
    b = min(bevel, radius * 0.5, abs(z1 - z0) * 0.4)
    if b > 0:
        profile = [(0, z0), (radius - b, z0), (radius, z0 + b), (radius, z1 - b), (radius - b, z1), (0, z1)]
    else:
        profile = [(0, z0), (radius, z0), (radius, z1), (0, z1)]
    return lathe(profile, segments, matrix)


def ring(outer, inner, z0, z1, segments, matrix=None):
    """A band with a hole (collar, scope ring): outer wall, inner wall, flat ends."""
    segments = detail.round_segments(segments, outer)
    section = [(outer, z0), (outer, z1), (inner, z1), (inner, z0)]
    if segments >= detail.FACETED_BELOW:
        section = detail.outline(section)
    bm = bmesh.new()
    loops = []
    for radius, z in section:
        loops.append([bm.verts.new((radius * math.cos(2 * math.pi * k / segments),
                                    radius * math.sin(2 * math.pi * k / segments), z)) for k in range(segments)])
    for i in range(len(loops)):
        a, b = loops[i], loops[(i + 1) % len(loops)]
        for k in range(segments):
            n = (k + 1) % segments
            bm.faces.new((a[k], a[n], b[n], b[k]))
    return place(bm, matrix)


def box(center, half, bevel=0.0, segments=1, matrix=None):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=2.0)
    bmesh.ops.scale(bm, vec=vec(half), verts=bm.verts)
    bmesh.ops.translate(bm, vec=vec(center), verts=bm.verts)
    if detail.near():
        bevel = bevel if bevel > 0 else min(detail.CHAMFER_SHARE * min(half), detail.WIDEST_CHAMFER)
        segments = max(segments, BOX_EDGE_SEGMENTS)
    if bevel > 0 and segments > 0:
        bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=segments, profile=0.5,
                        affect="EDGES", clamp_overlap=True)
    return place(bm, matrix)


def slab(outline, half_thickness, bevel=0.0, segments=1, matrix=None):
    """Extrudes a side outline given as (z, y) pairs across X (a stock, a guard plate, a blade)."""
    outline = detail.outline(outline)
    if detail.near():
        segments = max(segments, BOX_EDGE_SEGMENTS)
    bm = bmesh.new()
    front = [bm.verts.new((half_thickness, y, z)) for z, y in outline]
    back = [bm.verts.new((-half_thickness, y, z)) for z, y in outline]
    if signed_area(outline) > 0:
        front.reverse()
        back.reverse()
    count = len(front)
    bm.faces.new(front)
    bm.faces.new(list(reversed(back)))
    for k in range(count):
        n = (k + 1) % count
        bm.faces.new((back[k], back[n], front[n], front[k]))
    if detail.near() and bevel <= 0:
        bevel = min(SLAB_EDGE_SHARE * half_thickness, detail.WIDEST_CHAMFER)
    if bevel > 0 and segments > 0:
        rims = [e for e in bm.edges if abs(e.verts[0].co.x - e.verts[1].co.x) < 1e-9]
        bmesh.ops.bevel(bm, geom=rims, offset=bevel, segments=segments, profile=0.5, affect="EDGES",
                        clamp_overlap=True)
    return place(bm, matrix)


def signed_area(outline):
    return 0.5 * sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(outline, outline[1:] + outline[:1]))


def sweep(radius, path, segments, matrix=None, closed=False):
    """A round tube along a polyline (pipes, hoses, rims): capped at both ends, or a ring when `closed`."""
    segments = detail.round_segments(segments, radius, segments >= FEWEST_ROUND_PIPE)
    path = detail.smoothed(path, closed)
    bm = bmesh.new()
    loops = []
    points = [vec(p) for p in path]
    count = len(points)
    for i, p in enumerate(points):
        if closed:
            ahead = points[(i + 1) % count] - points[(i - 1) % count]
        else:
            ahead = points[min(i + 1, count - 1)] - points[max(i - 1, 0)]
        m = frame(p, ahead)
        loops.append([bm.verts.new(m @ vec((radius * math.cos(2 * math.pi * k / segments),
                                             radius * math.sin(2 * math.pi * k / segments), 0)))
                      for k in range(segments)])
    pairs = list(zip(loops, loops[1:] + loops[:1])) if closed else list(zip(loops, loops[1:]))
    for a, b in pairs:
        offset = nearest_rotation(a, b) if closed or detail.near() else 0
        for k in range(segments):
            n = (k + 1) % segments
            bm.faces.new((a[k], a[n], b[(n + offset) % segments], b[(k + offset) % segments]))
    if not closed:
        bm.faces.new(list(reversed(loops[0])))
        bm.faces.new(loops[-1])
    if signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return place(bm, matrix)


def nearest_rotation(a, b):
    """Index shift of loop b whose vertices lie closest to loop a's (frames twist where a closed path meets itself)."""
    segments = len(a)
    return min(range(segments), key=lambda shift: sum((a[k].co - b[(k + shift) % segments].co).length
                                                      for k in range(segments)))


def blade(outline, holes=(), half_thickness=0.004, matrix=None):
    """A flat plate from a side outline of (z, y) pairs with punched holes, extruded across X by a thickness that may
    vary over the outline (a wedge from spine to edge): half_thickness is a number or a function of (z, y)."""
    thickness = half_thickness if callable(half_thickness) else (lambda z, y: half_thickness)
    loops = [detail.outline(outline)] + [detail.outline(hole) for hole in holes]
    if detail.near() and callable(half_thickness):
        return place(ground_blade(loops, [corner for loop in (outline, *holes) for corner in loop], half_thickness), matrix)
    bm = bmesh.new()
    front, back = [], []
    for loop in loops:
        front.append([bm.verts.new((thickness(z, y), y, z)) for z, y in loop])
        back.append([bm.verts.new((-thickness(z, y), y, z)) for z, y in loop])
    flat_front = [v for loop in front for v in loop]
    flat_back = [v for loop in back for v in loop]
    for a, b, c in mathutils.geometry.tessellate_polygon([[(z, y, 0.0) for z, y in loop] for loop in loops]):
        bm.faces.new((flat_front[a], flat_front[b], flat_front[c]))
        bm.faces.new((flat_back[c], flat_back[b], flat_back[a]))
    for f, b in zip(front, back):
        count = len(f)
        for k in range(count):
            n = (k + 1) % count
            bm.faces.new((f[k], b[k], b[n], f[n]))
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    if signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return place(bm, matrix)


def ground_blade(loops, corners, half_thickness):
    from mm_blade import flanks
    points, heights, faces, rim = flanks(loops, corners, half_thickness)
    bm = bmesh.new()
    front, back = ([bm.verts.new((side * h, y, z)) for (z, y), h in zip(points, heights)] for side in (1, -1))
    for a, b, c in faces.tolist():
        bm.faces.new((front[a], front[b], front[c]))
        bm.faces.new((back[c], back[b], back[a]))
    for a, b in rim:
        bm.faces.new((front[b], front[a], back[a], back[b]))
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    if signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return bm


def limb_point(angle, y, height):
    """Bone-local point `height` above the nominal limb (a cylinder of NOMINAL_LIMB_RADIUS on the bone's Y axis) at
    `angle` radians from the front (+Z) towards the outside (+X); the engine moves it onto the body's real limb."""
    radius = NOMINAL_LIMB_RADIUS + height
    return (radius * math.sin(angle), y, radius * math.cos(angle))


def limb_normal(angle):
    return (math.sin(angle), 0.0, math.cos(angle))


def deform(piece, warp):
    """Moves every vertex of a piece through warp(Vector) -> Vector (bending a flat plate onto a curved board)."""
    for v in piece.verts:
        v.co = vec(warp(v.co.copy()))
    return piece


def shell(surface, nu, nv, thickness, matrix=None):
    """A plate of `thickness` on surface(u, v) -> (point, outward normal) over [0, 1]^2: outer and inner skin plus rim."""
    if detail.near():
        nu, nv = nu * detail.SHELL_FACTOR, nv * detail.SHELL_FACTOR
    bm = bmesh.new()
    inner, outer = [], []
    for j in range(nv + 1):
        inner_row, outer_row = [], []
        for i in range(nu + 1):
            point, normal = surface(i / nu, j / nv)
            point, normal = vec(point), vec(normal).normalized()
            inner_row.append(bm.verts.new(point))
            outer_row.append(bm.verts.new(point + normal * thickness))
        inner.append(inner_row)
        outer.append(outer_row)
    for j in range(nv):
        for i in range(nu):
            bm.faces.new((outer[j][i], outer[j][i + 1], outer[j + 1][i + 1], outer[j + 1][i]))
            bm.faces.new((inner[j][i], inner[j + 1][i], inner[j + 1][i + 1], inner[j][i + 1]))
    border = [(0, i) for i in range(nu)] + [(j, nu) for j in range(nv)] + \
             [(nv, i) for i in range(nu, 0, -1)] + [(j, 0) for j in range(nv, 0, -1)]
    rounded = [rolled_edge(bm, inner, outer, j, i, thickness) for j, i in border] if detail.near() else None
    for k, (j, i) in enumerate(border):
        n = (k + 1) % len(border)
        nj, ni = border[n]
        if rounded:
            bm.faces.new((inner[j][i], inner[nj][ni], rounded[n], rounded[k]))
            bm.faces.new((rounded[k], rounded[n], outer[nj][ni], outer[j][i]))
        else:
            bm.faces.new((inner[j][i], inner[nj][ni], outer[nj][ni], outer[j][i]))
    if signed_volume(bm) < 0:
        bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return place(bm, matrix)


def rolled_edge(bm, inner, outer, j, i, thickness):
    """The middle vertex of a plate's rim, pushed away from the plate so the edge reads as rolled instead of sawn."""
    rows, columns = len(inner) - 1, len(inner[0]) - 1
    middle = (inner[j][i].co + outer[j][i].co) * 0.5
    inside = inner[min(max(j, 1), rows - 1)][min(max(i, 1), columns - 1)].co - inner[j][i].co
    if inside.length > 1e-9:
        middle -= inside.normalized() * (thickness * RIM_BULGE)
    return bm.verts.new(middle)


def signed_volume(bm):
    total = 0.0
    for face in bm.calc_loop_triangles():
        a, b, c = (loop.vert.co for loop in face)
        total += a.dot(b.cross(c)) / 6.0
    return total


def place(bm, matrix):
    if matrix is not None:
        bm.transform(matrix)
    return bm


def merge(pieces):
    joined = bmesh.new()
    mesh = bpy.data.meshes.new("merge")
    for piece in pieces:
        piece.to_mesh(mesh)
        joined.from_mesh(mesh)
        piece.free()
    bpy.data.meshes.remove(mesh)
    return joined


class Model:
    """One LOD of a hand-modelled asset: named objects in the LODn collection, one material slot each."""

    def __init__(self, lod):
        self.lod = lod
        detail.model_level(lod)
        self.collection = bpy.data.collections[f"LOD{lod}"]

    def add(self, name, slot, pieces, motion=None, pivot=(0, 0, 0), axis=(0, 0, 1), amount=0.0):
        pieces = pieces if isinstance(pieces, list) else [pieces]
        bm = merge(pieces)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=WELD_DISTANCE)
        mesh = bpy.data.meshes.new(f"{name}@{self.lod}")
        bm.to_mesh(mesh)
        bm.free()
        mesh.shade_smooth()
        crease = math.radians(ENGINE_CREASE_DEGREES)
        if hasattr(mesh, "set_sharp_from_angle"):
            mesh.set_sharp_from_angle(angle=crease)
        else:
            mesh.use_auto_smooth = True
            mesh.auto_smooth_angle = crease
        obj = bpy.data.objects.new(f"{name}@{self.lod}", mesh)
        obj.data.materials.append(material(slot))
        self.collection.objects.link(obj)
        if motion:
            placement = frame(pivot, axis)
            mesh.transform(placement.inverted())
            obj.matrix_world = placement
            obj["mm_part"] = name
            obj["mm_motion"] = motion
            obj["mm_amount"] = amount
        return obj

    def vent(self, name, position, direction, size):
        if self.lod != 0:
            return
        empty = bpy.data.objects.new(name, None)
        empty.matrix_world = frame(position, direction)
        empty["mm_vent"] = size
        empty.empty_display_size = size
        self.collection.objects.link(empty)


def reference_body(obj_path, bone):
    """The body exported by `mm_charview --body-obj` in the local frame of `bone` (from its .frames file), as a
    render-only guide in a REFERENCE collection that the exporter ignores."""
    frames = {}
    for line in open(obj_path + ".frames"):
        fields = line.split()
        values = [float(x) for x in fields[2:]]
        frames[fields[0]] = mathutils.Matrix((values[0:4], values[4:8], values[8:12], (0, 0, 0, 1)))
    into_bone = frames[bone].inverted()
    positions, faces = [], []
    for line in open(obj_path):
        if line.startswith("v "):
            positions.append(into_bone @ vec([float(x) for x in line.split()[1:4]]))
        elif line.startswith("f "):
            faces.append([int(corner.split("/")[0]) - 1 for corner in line.split()[1:]])
    mesh = bpy.data.meshes.new("reference_body")
    mesh.from_pydata(positions, [], faces)
    mesh.shade_smooth()
    obj = bpy.data.objects.new("reference_body", mesh)
    obj.data.materials.append(material("REFERENCE"))
    collection = bpy.data.collections.new("REFERENCE")
    bpy.context.scene.collection.children.link(collection)
    collection.objects.link(obj)
    return obj


def preview(path, lod=0, views=((1.6, -0.2, 0.55), (0.0, 0.3, 1.6)), target=(0, 0, 0.4), lens=50, size=(960, 540)):
    """Cycles CPU renders of one LOD from each view position, written next to path (name_lodN_viewK.png)."""
    scene = bpy.context.scene
    for collection in scene.collection.children:
        if collection.name.startswith("LOD"):
            collection.hide_render = collection.name != f"LOD{lod}"
    world = bpy.data.worlds.new("studio")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.35, 0.36, 0.38, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.6
    scene.world = world
    sun = bpy.data.objects.new("key", bpy.data.lights.new("key", "SUN"))
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(40), math.radians(25), math.radians(-30))
    scene.collection.objects.link(sun)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = lens
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.render.resolution_x, scene.render.resolution_y = size
    stem, _ = os.path.splitext(path)
    written = []
    for k, eye in enumerate(views):
        camera.matrix_world = look_at(vec(eye), vec(target))
        scene.render.filepath = f"{stem}_lod{lod}_view{k}.png"
        bpy.ops.render.render(write_still=True)
        written.append(scene.render.filepath)
    bpy.data.objects.remove(camera)
    bpy.data.objects.remove(sun)
    for collection in scene.collection.children:
        collection.hide_render = False
    return written


def look_at(eye, target):
    forward = (target - eye).normalized()
    m = frame(eye, -forward)
    up = vec((0, 1, 0))
    x = up.cross(-forward)
    if x.length < 1e-6:
        return m
    x.normalize()
    y = (-forward).cross(x)
    for row in range(3):
        m[row][0], m[row][1], m[row][2] = x[row], y[row], -forward[row]
    return m


def closed_volume_report():
    """Signed volume per closed mesh object: negative means inward-facing triangles (open hair strips are marked mm_open)."""
    report = []
    for obj in bpy.data.objects:
        if obj.type != "MESH" or obj.data.get("mm_open"):
            continue
        mesh = obj.data
        mesh.calc_loop_triangles()
        volume = 0.0
        for tri in mesh.loop_triangles:
            a, b, c = (mesh.vertices[i].co for i in tri.vertices)
            volume += a.dot(b.cross(c)) / 6.0
        report.append((obj.name, volume))
    return report


def save_and_export(blend_path, asset_path):
    inward = [(name, v) for name, v in closed_volume_report() if v < 0]
    if inward:
        raise SystemExit(f"inward-facing meshes: {inward}")
    os.makedirs(os.path.dirname(blend_path), exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=blend_path, compress=True)
    return export(asset_path)


def arguments():
    if "--" in sys.argv:
        return sys.argv[sys.argv.index("--") + 1:]
    if os.path.basename(sys.argv[0]).lower().startswith("blender"):
        return []
    return sys.argv[1:]

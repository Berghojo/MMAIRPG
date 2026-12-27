import re
import struct
import sys

import bpy
import mathutils

from mm_curved import curved, rolled_edges

MAGIC = b"MMMA"
PLAIN_VERSION, TEXTURED_VERSION = 1, 2
STRIP_LAYER = "strip"
CURVED = "mm_curved"
NO_STRIP = (-1.0, -1.0)
SLOTS = ["SKIN", "CLOTH", "CLOTH2", "LEATHER", "METAL", "TRIM", "EYES", "GLOW", "HAIR", "FLESH", "LIPS", "LASH"]
ROLES = {"PRIMARY": 0xF0, "ACCENT": 0xF1, "STRAP": 0xF2}
MOTIONS = {"none": 0, "piston": 1, "spin": 2, "needle": 3}
LOD_COLLECTION = re.compile(r"^LOD(\d+)$")


def lod_collections():
    found = []
    for collection in bpy.data.collections:
        match = LOD_COLLECTION.match(collection.name)
        if match:
            found.append((int(match.group(1)), collection))
    found.sort(key=lambda item: item[0])
    levels = [level for level, _ in found]
    if levels != list(range(len(levels))):
        raise SystemExit(f"LOD collections must be LOD0..LODn without gaps, found {levels}")
    return [collection for _, collection in found]


def part_key(obj):
    return obj.get("mm_part", obj.name.split("@")[0])


def is_moving(obj):
    return obj.get("mm_motion", "none") != "none"


def triangles_by_slot(obj, depsgraph, into_frame):
    evaluated = obj.evaluated_get(depsgraph)
    mesh = evaluated.to_mesh()
    mesh.calc_loop_triangles()
    matrix = into_frame @ obj.matrix_world
    positions = [matrix @ v.co for v in mesh.vertices]
    if CURVED in obj:
        by_slot = {slot_code(obj, obj.material_slots[0].material): refined_triangles(mesh, positions, obj[CURVED])}
        evaluated.to_mesh_clear()
        return by_slot
    strips = mesh.uv_layers.get(STRIP_LAYER)
    by_slot = {}
    for tri in mesh.loop_triangles:
        material = obj.material_slots[tri.material_index].material if obj.material_slots else None
        if material is None:
            raise SystemExit(f"{obj.name}: face without material (material name = engine slot)")
        by_slot.setdefault(slot_code(obj, material), []).append(tuple(
            (positions[i], tuple(strips.data[loop].uv) if strips else None) for i, loop in zip(tri.vertices, tri.loops)))
    evaluated.to_mesh_clear()
    return by_slot


def refined_triangles(mesh, positions, edge_width):
    """The object is a cage: its smooth surface with rolled hard edges is what the engine gets."""
    points, faces = curved([p[:] for p in positions], [tri.vertices[:] for tri in mesh.loop_triangles])
    points, faces = rolled_edges(points, faces, edge_width)
    corners = [(mathutils.Vector(p), None) for p in points.tolist()]
    return [tuple(corners[i] for i in face) for face in faces.tolist()]


def slot_code(obj, material):
    name = material.name.split(".")[0]
    if name in ROLES:
        return ROLES[name]
    if name not in SLOTS:
        raise SystemExit(f"{obj.name}: material {material.name} is neither an engine slot {SLOTS} nor a role {list(ROLES)}")
    return SLOTS.index(name)


class Soup:
    def __init__(self):
        self.positions = []
        self.texture = []
        self.textured = False
        self.indices = []
        self.lookup = {}

    def add_triangle(self, corners):
        for p, uv in corners:
            place = (round(p.x, 6), round(p.y, 6), round(p.z, 6))
            key = (place, uv)
            index = self.lookup.get(key)
            if index is None:
                index = len(self.positions)
                self.lookup[key] = index
                self.positions.append(place)
                self.texture.append(uv or NO_STRIP)
                self.textured |= uv is not None
            self.indices.append(index)

    def triangles(self):
        return len(self.indices) // 3


class Part:
    def __init__(self, slot, motion=0, pivot=(0, 0, 0), axis=(0, 0, 1), amount=0.0):
        self.slot = slot
        self.motion = motion
        self.pivot = pivot
        self.axis = axis
        self.amount = amount
        self.lods = {}

    def soup(self, lod):
        return self.lods.setdefault(lod, Soup())


def moving_part(obj, slot):
    pivot = obj.matrix_world.translation
    axis = (obj.matrix_world.to_3x3() @ mathutils.Vector((0, 0, 1))).normalized()
    motion = MOTIONS[obj["mm_motion"]]
    return Part(slot, motion, tuple(pivot), tuple(axis), float(obj.get("mm_amount", 0.0)))


def collect(collections):
    depsgraph = bpy.context.evaluated_depsgraph_get()
    identity = mathutils.Matrix.Identity(4)
    static_parts = {}
    moving_parts = {}
    vents = []
    for lod, collection in enumerate(collections):
        for obj in collection.all_objects:
            if obj.type == "EMPTY" and "mm_vent" in obj:
                if lod == 0:
                    direction = (obj.matrix_world.to_3x3() @ mathutils.Vector((0, 0, 1))).normalized()
                    vents.append((tuple(obj.matrix_world.translation), tuple(direction), float(obj["mm_vent"])))
                continue
            if obj.type != "MESH" or obj.hide_render:
                continue
            for slot, tris in triangles_by_slot(obj, depsgraph, identity).items():
                if is_moving(obj):
                    key = (part_key(obj), slot)
                    if key not in moving_parts:
                        if lod != 0:
                            raise SystemExit(f"moving part {key} must exist in LOD0")
                        moving_parts[key] = moving_part(obj, slot)
                    target = moving_parts[key].soup(lod)
                else:
                    target = static_parts.setdefault(slot, Part(slot)).soup(lod)
                for corners in tris:
                    target.add_triangle(corners)
    return list(static_parts.values()) + list(moving_parts.values()), vents


def write(path, parts, vents, lod_count):
    out = bytearray(MAGIC)
    textured = any(soup.textured for part in parts for soup in part.lods.values())
    out += struct.pack("<III", TEXTURED_VERSION if textured else PLAIN_VERSION, lod_count, len(parts))
    for part in parts:
        out += struct.pack("<BB", part.slot, part.motion)
        out += struct.pack("<7f", *part.pivot, *part.axis, part.amount)
        for lod in range(lod_count):
            soup = part.lods.get(lod, Soup())
            out += struct.pack("<I", len(soup.positions))
            for p in soup.positions:
                out += struct.pack("<3f", *p)
            out += struct.pack("<I", len(soup.indices))
            out += struct.pack(f"<{len(soup.indices)}I", *soup.indices)
            if textured:
                out += struct.pack("<I", len(soup.texture) if soup.textured else 0)
                for uv in soup.texture if soup.textured else ():
                    out += struct.pack("<2f", *uv)
    out += struct.pack("<I", len(vents))
    for position, direction, size in vents:
        out += struct.pack("<7f", *position, *direction, size)
    with open(path, "wb") as f:
        f.write(out)


def triangle_counts(parts, lod_count):
    return [sum(part.lods[lod].triangles() for part in parts if lod in part.lods) for lod in range(lod_count)]


def export(path):
    collections = lod_collections()
    if not collections:
        raise SystemExit("no LOD0 collection")
    parts, vents = collect(collections)
    write(path, parts, vents, len(collections))
    counts = triangle_counts(parts, len(collections))
    print(f"{path}: {len(parts)} parts, {len(vents)} vents, triangles per LOD {counts}")
    return counts


if __name__ == "__main__":
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    blend, target = arguments
    bpy.ops.wm.open_mainfile(filepath=blend)
    export(target)

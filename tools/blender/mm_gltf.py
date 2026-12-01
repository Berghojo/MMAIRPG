"""glTF export for the glb/PBR client path (assets/models/armor/**, assets/models/weapons/*.glb).

The client loads hand-authored .glb files: skinned armour in the bind pose of assets/models/bodies/human_{m,f}.glb
(joints named like the 19 HumanoidRig bones, joint index = bone index), rigid weapons in the hand frame. This module
reads a body glb as the fit reference (skeleton, skin weights, surface), fits Blender geometry onto it, and writes
glb files with embedded PBR textures, tiling UVs, baked vertex AO (COLOR_0 alpha) and skin weights.

Fitting: bone-local pieces authored like tools/blender/armour/*.py (+X outward, +Z forward, y along the bone) are
moved into the bind pose (`Fitter.rigid`) or wrapped onto the body surface by rays (`Fitter.limb`, `Fitter.torso`),
the way game/content/armour_assets.cpp wraps `.mmm` pieces onto a loft.
"""
import importlib.util
import io
import json
import math
import os
import struct

import bpy
import bmesh
import mathutils
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
MODELS = os.path.join(ROOT, "assets", "models")
NOMINAL_LIMB_RADIUS = 0.05
TORSO_RADIUS = 0.16
AO_RAYS = 14
AO_DISTANCE = 0.05
AO_STRENGTH = 0.75

BONES = ["pelvis", "spine", "chest", "neck", "head", "shoulder_l", "upperarm_l", "forearm_l", "hand_l", "thigh_l",
         "shin_l", "foot_l", "shoulder_r", "upperarm_r", "forearm_r", "hand_r", "thigh_r", "shin_r", "foot_r"]
BONE_INDEX = {name: i for i, name in enumerate(BONES)}
BODY_REGIONS = {"torso": 1, "upper_arms": 2, "forearms": 4, "hands": 8, "thighs": 16, "shins": 32, "feet": 64, "scalp": 128}

TILE_METRES = {"plate": 0.5, "trim": 0.4, "leather": 0.35, "cloth": 0.25, "glow": 0.3, "weapon": 0.5}
KINDS = {"plate": "plate", "trim": "trim", "leather": "leather", "cloth": "cloth", "glow": "glow"}

PALETTES = {
    "schuetze": {"cloth": (118, 42, 32), "cloth2": (52, 42, 38), "leather": (82, 52, 34), "plate": (74, 62, 54), "trim": (214, 168, 86), "glow": (90, 195, 255)},
    "bollwerk": {"cloth": (48, 42, 38), "cloth2": (36, 36, 40), "leather": (64, 46, 34), "plate": (82, 74, 66), "trim": (222, 178, 92), "glow": (255, 178, 72)},
    "feldscher": {"cloth": (212, 204, 188), "cloth2": (132, 32, 28), "leather": (92, 58, 38), "plate": (88, 78, 68), "trim": (214, 172, 88), "glow": (95, 210, 255)},
    "klinge": {"cloth": (44, 38, 40), "cloth2": (138, 28, 26), "leather": (66, 44, 34), "plate": (70, 64, 66), "trim": (205, 162, 82), "glow": (95, 195, 255)},
}
SLOT_KIND = {"PRIMARY": "plate", "METAL": "plate", "ACCENT": "trim", "TRIM": "trim", "STRAP": "leather", "LEATHER": "leather",
             "CLOTH": "cloth", "CLOTH2": "cloth", "GLOW": "glow"}
KIND_SURFACE = {"plate": (0.88, 0.34), "trim": (0.95, 0.26), "leather": (0.0, 0.48), "cloth": (0.0, 0.78), "glow": (0.0, 0.5)}

_texture_module = None


def texture_module():
    global _texture_module
    if _texture_module is None:
        path = os.path.join(ROOT, "tools", "build_custom_assets.py")
        spec = importlib.util.spec_from_file_location("build_custom_assets", path)
        _texture_module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(_texture_module)
    return _texture_module


class GlbBody:
    """A body glb as the fit reference: bind-pose surface, skin weights, joint frames, joint nodes."""

    def __init__(self, path):
        data = open(path, "rb").read()
        json_len = struct.unpack("<I", data[12:16])[0]
        self.json = json.loads(data[20:20 + json_len])
        self.bin = data[28 + json_len:]
        j = self.json
        self.joint_nodes = [dict(j["nodes"][i]) for i in j["skins"][0]["joints"]]
        ibm = self.accessor(j["skins"][0]["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
        self.bone_world = [np.linalg.inv(m) for m in ibm]
        self.prims = []
        for node in j["nodes"]:
            if "mesh" not in node:
                continue
            for prim in j["meshes"][node["mesh"]]["primitives"]:
                a = prim["attributes"]
                self.prims.append({
                    "name": node.get("name", ""),
                    "material": j["materials"][prim["material"]]["name"],
                    "pos": self.accessor(a["POSITION"]), "nrm": self.accessor(a["NORMAL"]),
                    "joints": self.accessor(a["JOINTS_0"]).astype(np.int32), "weights": self.accessor(a["WEIGHTS_0"]),
                    "idx": self.accessor(prim["indices"]).astype(np.int64).reshape(-1, 3),
                })
        self.pos = np.concatenate([p["pos"] for p in self.prims])
        self.joints = np.concatenate([p["joints"] for p in self.prims])
        self.weights = np.concatenate([p["weights"] for p in self.prims])
        self.dominant = self.joints[np.arange(len(self.joints)), self.weights.argmax(axis=1)]
        offset, tris = 0, []
        for p in self.prims:
            tris.append(p["idx"] + offset)
            offset += len(p["pos"])
        self.tris = np.concatenate(tris)
        self.kd = KDTree(len(self.pos))
        for i, p in enumerate(self.pos):
            self.kd.insert(p.tolist(), i)
        self.kd.balance()
        self._bvh = {}

    def accessor(self, index):
        acc = self.json["accessors"][index]
        view = self.json["bufferViews"][acc["bufferView"]]
        dtype = {5126: np.float32, 5121: np.uint8, 5123: np.uint16, 5125: np.uint32}[acc["componentType"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}[acc["type"]]
        start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        raw = np.frombuffer(self.bin, dtype=dtype, count=acc["count"] * width, offset=start)
        return raw.reshape(acc["count"], width) if width > 1 else raw

    def bvh(self, bones):
        """Surface of the triangles whose corners are all weighted mainly to `bones` (names)."""
        key = tuple(bones)
        if key not in self._bvh:
            wanted = {BONE_INDEX[b] for b in bones}
            keep = np.array([all(int(self.dominant[v]) in wanted for v in tri) for tri in self.tris])
            tris = self.tris[keep]
            self._bvh[key] = BVHTree.FromPolygons([mathutils.Vector(p.tolist()) for p in self.pos], [tuple(int(i) for i in t) for t in tris])
        return self._bvh[key]

    def matrix(self, bone):
        return mathutils.Matrix(self.bone_world[BONE_INDEX[bone]].tolist())

    def nearest_weights(self, point):
        _, index, _ = self.kd.find(point)
        return self.joints[index], self.weights[index]


def mirror_bone(bone):
    return bone[:-1] + ("r" if bone.endswith("l") else "l")


class Fitter:
    """Moves bone-local nominal geometry into the bind pose or onto the body surface."""

    def __init__(self, body, over=0.004):
        self.body, self.over = body, over

    def rigid(self, bone, scale=1.0):
        m = self.body.matrix(bone)
        return lambda p: m @ (p * scale)

    def limb(self, bone, axis_flip=False, over=None, bones=None):
        """Wrap around a limb: nominal (angle, y along the bone, height over radius 0.05) -> over the real surface."""
        body, over = self.body, self.over if over is None else over
        m = body.matrix(bone)
        tree = body.bvh(bones or [bone])

        def fit(p):
            angle = math.atan2(p.x, p.z)
            height = math.hypot(p.x, p.z) - NOMINAL_LIMB_RADIUS
            axis = m @ mathutils.Vector((0.0, p.y, 0.0))
            outward = (m.to_3x3() @ mathutils.Vector((math.sin(angle), 0.0, math.cos(angle)))).normalized()
            hit = tree.ray_cast(axis + outward * 0.3, -outward, 0.3)
            radius = (hit[0] - axis).dot(outward) if hit[0] is not None else NOMINAL_LIMB_RADIUS
            return axis + outward * (radius + over + height)
        return fit

    def torso(self, y_ref, bones=("pelvis", "spine", "chest", "neck"), over=None, centre=None):
        """Wrap around the trunk about a vertical axis through the chest: nominal radius TORSO_RADIUS, y relative to y_ref."""
        body, over = self.body, self.over if over is None else over
        chest = body.matrix("chest").translation
        cx, cz = (chest.x, chest.z) if centre is None else centre
        tree = body.bvh(list(bones))

        def fit(p):
            angle = math.atan2(p.x, p.z)
            height = math.hypot(p.x, p.z) - TORSO_RADIUS
            axis = mathutils.Vector((cx, y_ref + p.y, cz))
            outward = mathutils.Vector((math.sin(angle), 0.0, math.cos(angle)))
            hit = tree.ray_cast(axis + outward * 0.3, -outward, 0.3)
            radius = (hit[0] - axis).dot(outward) if hit[0] is not None else 0.13
            return axis + outward * (radius + over + height)
        return fit


class Garment:
    """An armour glb under construction: fitted meshes by material kind, then skin, UVs, AO, textures."""

    def __init__(self, cls, body, name=""):
        self.cls, self.body, self.name = cls, body, name
        self.parts = []

    def add(self, pieces, slot, fit, bone=None, skin_bones=None):
        """pieces: bmesh list in nominal space; fit: Vector -> Vector; bone: rigid single-bone binding (else weights
        copied from the nearest body vertex)."""
        for bm in pieces if isinstance(pieces, list) else [pieces]:
            for v in bm.verts:
                v.co = fit(v.co.copy())
            self.parts.append((bm, slot, bone))

    def add_body_shell(self, regions, slot, over):
        """A garment skin: the body primitives of `regions` pushed out along their normals (covers what the item hides)."""
        bm = bmesh.new()
        for prim in self.body.prims:
            if prim["name"] not in regions:
                continue
            verts = [bm.verts.new((p + n * over).tolist()) for p, n in zip(prim["pos"], prim["nrm"])]
            for tri in prim["idx"]:
                try:
                    bm.faces.new([verts[i] for i in tri])
                except ValueError:
                    pass
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        self.parts.append((bm, slot, None))

    def save(self, path, hide_mask=0, ao=True):
        collected = {}
        for bm, slot, bone in self.parts:
            kind = SLOT_KIND[slot]
            collected.setdefault(kind, []).append((bm, bone))
        prims = []
        for kind, items in collected.items():
            prims.append(build_primitive(self, kind, items, ao))
        write_glb(path, self.body, prims, self.cls, hide_mask)
        for bm, _, _ in self.parts:
            bm.free()
        self.parts = []


def mesh_loops(bm):
    """(positions, normals, face index) per triangle corner of a bmesh, normals from the 40 degree crease rule."""
    mesh = bpy.data.meshes.new("export")
    bm.to_mesh(mesh)
    mesh.shade_smooth()
    mesh.set_sharp_from_angle(angle=math.radians(40.0))
    mesh.calc_loop_triangles()
    normals = [n.vector.copy() for n in mesh.corner_normals]
    out = []
    for tri in mesh.loop_triangles:
        out.append([(mesh.vertices[mesh.loops[l].vertex_index].co.copy(), normals[l]) for l in tri.loops])
    bpy.data.meshes.remove(mesh)
    return out


def triplanar_uv(point, normal, tile):
    ax, ay, az = abs(normal.x), abs(normal.y), abs(normal.z)
    if ay >= ax and ay >= az:
        return (point.x / tile, point.z / tile)
    if ax >= az:
        return (point.z / tile, point.y / tile)
    return (point.x / tile, point.y / tile)


def build_primitive(garment, kind, items, ao):
    body = garment.body
    tris, bindings = [], []
    for bm, bone in items:
        for tri in mesh_loops(bm):
            tris.append(tri)
            bindings.append(bone)
    tree = None
    if ao and tris:
        cloud = [c[0] for tri in tris for c in tri]
        faces = [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(tris))]
        tree = BVHTree.FromPolygons(cloud, faces)
    body_tree = body.bvh(BONES)
    directions = fibonacci_hemisphere(AO_RAYS)
    cache, pos, nrm, uv, col, jnt, wgt, idx = {}, [], [], [], [], [], [], []
    tile = TILE_METRES[kind]
    for tri, bone in zip(tris, bindings):
        face_normal = (tri[1][0] - tri[0][0]).cross(tri[2][0] - tri[0][0])
        face_normal = face_normal.normalized() if face_normal.length > 1e-12 else mathutils.Vector((0, 1, 0))
        corners = []
        for point, normal in tri:
            key = (round(point.x, 6), round(point.y, 6), round(point.z, 6), round(normal.x, 3), round(normal.y, 3), round(normal.z, 3),
                   round(abs(face_normal.x) * 4), round(abs(face_normal.y) * 4))
            if key not in cache:
                cache[key] = len(pos)
                pos.append(tuple(point))
                nrm.append(tuple(normal.normalized()) if normal.length > 1e-9 else (0.0, 1.0, 0.0))
                uv.append(triplanar_uv(point, face_normal, tile))
                occlusion = ambient(point, normal, tree, body_tree, directions) if ao else 1.0
                col.append((1.0, 1.0, 1.0, occlusion))
                if bone is None:
                    joints, weights = body.nearest_weights(point)
                else:
                    joints, weights = np.array([BONE_INDEX[bone], 0, 0, 0]), np.array([1.0, 0, 0, 0])
                jnt.append(tuple(int(j) for j in joints))
                wgt.append(tuple(float(w) for w in weights))
            corners.append(cache[key])
        idx.extend(corners)
    return {"kind": kind, "pos": pos, "nrm": nrm, "uv": uv, "col": col, "jnt": jnt, "wgt": wgt, "idx": idx}


def fibonacci_hemisphere(count):
    out = []
    golden = math.pi * (3.0 - math.sqrt(5.0))
    for k in range(count):
        z = (k + 0.5) / count
        r = math.sqrt(1.0 - z * z)
        a = golden * k
        out.append((r * math.cos(a), r * math.sin(a), z))
    return out


def ambient(point, normal, tree, body_tree, directions):
    n = normal.normalized() if normal.length > 1e-9 else mathutils.Vector((0, 1, 0))
    helper = mathutils.Vector((0, 1, 0)) if abs(n.y) < 0.9 else mathutils.Vector((1, 0, 0))
    t = helper.cross(n).normalized()
    b = n.cross(t)
    origin = point + n * 0.0015
    blocked = 0
    for x, y, z in directions:
        d = t * x + b * y + n * z
        if (tree and tree.ray_cast(origin, d, AO_DISTANCE)[0] is not None) or body_tree.ray_cast(origin, d, AO_DISTANCE)[0] is not None:
            blocked += 1
    return 1.0 - AO_STRENGTH * blocked / len(directions)


def png_bytes(rgba):
    from PIL import Image
    image = Image.fromarray(np.clip(rgba, 0, 255).astype(np.uint8), "RGBA")
    buffer = io.BytesIO()
    image.save(buffer, format="PNG", optimize=True)
    return buffer.getvalue()


_sets = {}


def material_set(cls, kind):
    if (cls, kind) not in _sets:
        _sets[(cls, kind)] = make_material_set(cls, kind)
    return _sets[(cls, kind)]


def make_material_set(cls, kind):
    palette = PALETTES[cls]
    tex = texture_module()
    base = palette[kind if kind in palette else "plate"]
    return tex.make_pbr_tex_set(KINDS[kind], base, palette["trim"], palette["cloth2"], size=256)


def write_glb(path, body, prims, cls, hide_mask):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    blob = bytearray()
    views, accessors, images, textures, materials = [], [], [], [], []

    def add_blob(raw, target=None):
        while len(blob) % 4:
            blob.append(0)
        view = {"buffer": 0, "byteOffset": len(blob), "byteLength": len(raw)}
        if target:
            view["target"] = target
        blob.extend(raw)
        views.append(view)
        return len(views) - 1

    def add_acc(arr, ctype, atype, target=None, minmax=False):
        acc = {"bufferView": add_blob(arr.tobytes(), target), "componentType": ctype, "count": int(len(arr)), "type": atype}
        if minmax and len(arr):
            acc["min"] = [float(x) for x in arr.min(axis=0)]
            acc["max"] = [float(x) for x in arr.max(axis=0)]
        accessors.append(acc)
        return len(accessors) - 1

    def add_png(raw):
        if raw is None:
            return None
        images.append({"bufferView": add_blob(raw), "mimeType": "image/png"})
        textures.append({"source": len(images) - 1})
        return len(textures) - 1

    nodes = [dict(n) for n in body.joint_nodes]
    skin = {"joints": list(range(len(nodes))), "inverseBindMatrices": add_acc(
        np.array([np.linalg.inv(m).T for m in body.bone_world], dtype=np.float32), 5126, "MAT4")}
    meshes, scene_nodes = [], [0]
    for prim in prims:
        kind = prim["kind"]
        tex = material_set(cls, kind)
        bc, nm, orm, em, dye = (add_png(tex[k]) for k in ("bc", "nm", "orm", "em", "dye"))
        metallic, roughness = KIND_SURFACE[kind]
        material = {"name": f"{cls}_{kind}", "pbrMetallicRoughness": {
            "baseColorFactor": [1.0, 1.0, 1.0, 1.0], "metallicFactor": metallic, "roughnessFactor": roughness,
            "baseColorTexture": {"index": bc}, "metallicRoughnessTexture": {"index": orm}},
            "normalTexture": {"index": nm, "scale": 1.0}, "occlusionTexture": {"index": orm, "strength": 1.0},
            "alphaMode": "OPAQUE", "doubleSided": False, "extras": {"shadingModel": "standard", "hideBodyMask": int(hide_mask)}}
        if em is not None:
            material["emissiveTexture"] = {"index": em}
            material["emissiveFactor"] = [2.2, 2.5, 3.2]
        if dye is not None:
            material["extras"]["dyeMaskTexture"] = dye
        materials.append(material)
        attrs = {
            "POSITION": add_acc(np.array(prim["pos"], dtype=np.float32), 5126, "VEC3", 34962, True),
            "NORMAL": add_acc(np.array(prim["nrm"], dtype=np.float32), 5126, "VEC3", 34962),
            "TEXCOORD_0": add_acc(np.array(prim["uv"], dtype=np.float32), 5126, "VEC2", 34962),
            "COLOR_0": add_acc(np.array(prim["col"], dtype=np.float32), 5126, "VEC4", 34962),
            "JOINTS_0": add_acc(np.array(prim["jnt"], dtype=np.uint8), 5121, "VEC4", 34962),
            "WEIGHTS_0": add_acc(np.array(prim["wgt"], dtype=np.float32), 5126, "VEC4", 34962),
        }
        index = add_acc(np.array(prim["idx"], dtype=np.uint32), 5125, "SCALAR", 34963)
        meshes.append({"primitives": [{"attributes": attrs, "indices": index, "material": len(materials) - 1}]})
        nodes.append({"name": f"{cls}_{kind}", "mesh": len(meshes) - 1, "skin": 0})
        scene_nodes.append(len(nodes) - 1)
    gltf = {"asset": {"version": "2.0", "generator": "MMAIRPG Blender armour (tools/blender/mm_gltf.py)"}, "scene": 0,
            "scenes": [{"nodes": scene_nodes}], "nodes": nodes, "meshes": meshes, "materials": materials, "textures": textures,
            "images": images, "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(blob)}], "skins": [skin]}
    pack(path, gltf, blob)


def pack(path, gltf, blob):
    text = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    text += b" " * (-len(text) % 4)
    blob.extend(b"\0" * (-len(blob) % 4))
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(blob)))
        f.write(struct.pack("<II", len(text), 0x4E4F534A) + text)
        f.write(struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))


class Capture:
    """Stands in for mm_kit.Model: records the (slot, bmesh pieces) a piece script builds instead of writing a scene."""

    def __init__(self, lod):
        self.out = []

    def add(self, name, slot, pieces, **_):
        self.out.append((slot, pieces if isinstance(pieces, list) else [pieces]))

    def vent(self, *_):
        pass


def capture(script, lod=0):
    """Runs the LODn builder of tools/blender/armour/<script>.py with a Capture model; returns [(slot, [bmesh])]."""
    path = os.path.join(ROOT, "tools", "blender", "armour", script + ".py")
    spec = importlib.util.spec_from_file_location("piece_" + script, path)
    module = importlib.util.module_from_spec(spec)
    import sys
    sys.path.insert(0, os.path.dirname(path))
    sys.path.insert(0, os.path.dirname(os.path.dirname(path)))
    spec.loader.exec_module(module)
    holder = []

    class Model(Capture):
        def __init__(self, level):
            super().__init__(level)
            holder.append(self)

    module.Model = Model
    module.build(lod)
    return holder[0].out if holder else []


def mirror_x(parts):
    for _, pieces in parts:
        for bm in pieces:
            bmesh.ops.scale(bm, vec=(-1.0, 1.0, 1.0), verts=bm.verts)
            bmesh.ops.reverse_faces(bm, faces=list(bm.faces))
    return parts

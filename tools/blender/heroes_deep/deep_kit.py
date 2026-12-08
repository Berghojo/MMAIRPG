"""Blender 4.0.2 deep-modeling kit for hero characters (.blend -> skinned PBR .glb).

All geometry is built as genuine Blender meshes (bmesh + Subdivision Surface + Solidify + Bevel +
Armature skinning), saved as editable .blend files, and exported via Blender's native glTF 2.0
exporter with embedded stylized skin/face, hair, and burnished dark-baroque PBR textures.
"""
import io
import math
import os

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector
from PIL import Image
from scipy.spatial import cKDTree

CANONICAL_BONES = [
    ("pelvis", None),
    ("spine", "pelvis"),
    ("chest", "spine"),
    ("neck", "chest"),
    ("head", "neck"),
    ("shoulder_l", "chest"),
    ("upperarm_l", "shoulder_l"),
    ("forearm_l", "upperarm_l"),
    ("hand_l", "forearm_l"),
    ("thigh_l", "pelvis"),
    ("shin_l", "thigh_l"),
    ("foot_l", "shin_l"),
    ("shoulder_r", "chest"),
    ("upperarm_r", "shoulder_r"),
    ("forearm_r", "upperarm_r"),
    ("hand_r", "forearm_r"),
    ("thigh_r", "pelvis"),
    ("shin_r", "thigh_r"),
    ("foot_r", "shin_r"),
]


def to_bl(p):
    """Engine Y-up (x=left, y=up, z=front) -> Blender Z-up (x=left, y=-front, z=up)."""
    return Vector((float(p[0]), -float(p[2]), float(p[1])))


def to_bl_dir(d):
    v = Vector((float(d[0]), -float(d[2]), float(d[1])))
    return v.normalized() if v.length > 1e-6 else Vector((0.0, -1.0, 0.0))


def from_bl(v):
    """Blender Z-up -> Engine Y-up."""
    return np.array([float(v[0]), float(v[2]), -float(v[1])], dtype=np.float32)


def smoothstep_np(e0, e1, x):
    d = e1 - e0
    if np.isscalar(d):
        if abs(d) < 1e-8:
            return np.where(x >= e1, 1.0, 0.0).astype(np.float32)
        t = np.clip((x - e0) / d, 0.0, 1.0)
        return (t * t * (3.0 - 2.0 * t)).astype(np.float32)
    zero = np.abs(d) < 1e-8
    safe_d = np.where(zero, 1.0, d)
    t = np.clip((x - e0) / safe_d, 0.0, 1.0)
    return np.where(zero, np.where(x >= e1, 1.0, 0.0), t * t * (3.0 - 2.0 * t)).astype(np.float32)


def sstep_f(e0, e1, x):
    d = e1 - e0
    if abs(d) < 1e-8:
        return 1.0 if x >= e1 else 0.0
    t = max(0.0, min(1.0, (x - e0) / d))
    return t * t * (3.0 - 2.0 * t)


class RefBody:
    """Reference MakeHuman bind-pose body + UVs + rig joints + skin weights in engine Y-up space."""

    def __init__(self, obj_path):
        verts, uvs, faces, face_uvs = [], [], [], []
        for line in open(obj_path):
            if line.startswith("v "):
                verts.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("vt "):
                uvs.append([float(x) for x in line.split()[1:3]])
            elif line.startswith("f "):
                toks = line.split()[1:4]
                vi, ti = [], []
                for tok in toks:
                    sp = tok.split("/")
                    vi.append(int(sp[0]) - 1)
                    ti.append(int(sp[1]) - 1 if len(sp) > 1 and sp[1] else int(sp[0]) - 1)
                faces.append(vi)
                face_uvs.append(ti)
        self.v = np.asarray(verts, dtype=np.float32)
        self.uv = np.asarray(uvs, dtype=np.float32) if uvs else np.zeros((len(verts), 2), dtype=np.float32)
        self.f = np.asarray(faces, dtype=np.int32)
        self.f_uv = np.asarray(face_uvs, dtype=np.int32)

        a, b, c = self.v[self.f[:, 0]], self.v[self.f[:, 1]], self.v[self.f[:, 2]]
        fn = np.cross(b - a, c - a)
        vn = np.zeros_like(self.v)
        for k in range(3):
            np.add.at(vn, self.f[:, k], fn)
        self.n = vn / np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-8)

        self.bones = {}
        self.bone_idx = {}
        self.idx_to_bone = {}
        for line in open(obj_path + ".bones"):
            parts = line.split()
            idx = int(parts[1])
            pos = np.array([float(x) for x in parts[2:5]], dtype=np.float32)
            self.bones[parts[0]] = pos
            self.bone_idx[parts[0]] = idx
            self.idx_to_bone[idx] = parts[0]

        wraw = np.loadtxt(obj_path + ".weights", dtype=np.float32)
        self.j_idx = wraw[:, 0::2].astype(np.uint8)
        self.j_w = wraw[:, 1::2]
        ws = np.maximum(self.j_w.sum(axis=1, keepdims=True), 1e-6)
        self.j_w /= ws
        self.tree = cKDTree(self.v)
        self._build_torso_slices()

    def update_vertices(self, new_v):
        self.v = np.asarray(new_v, dtype=np.float32).copy()
        a, b, c = self.v[self.f[:, 0]], self.v[self.f[:, 1]], self.v[self.f[:, 2]]
        fn = np.cross(b - a, c - a)
        vn = np.zeros_like(self.v)
        for k in range(3):
            np.add.at(vn, self.f[:, k], fn)
        self.n = vn / np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-8)
        self.tree = cKDTree(self.v)
        self._build_torso_slices()

    def joint(self, name):
        return self.bones[name].copy()

    def _build_torso_slices(self):
        torso_ids = [self.bone_idx[n] for n in ("pelvis", "spine", "chest", "neck", "shoulder_l", "shoulder_r")]
        tmask = np.isin(self.j_idx[:, 0], torso_ids)
        arm_x_lim = abs(float(self.bones["upperarm_l"][0])) * 0.94
        tmask &= np.abs(self.v[:, 0]) < arm_x_lim
        tv = self.v[tmask]
        self.torso_y0 = float(self.bones["pelvis"][1] - 0.14)
        self.torso_y1 = float(self.bones["neck"][1] + 0.02)
        self.torso_v = tv
        ys = np.linspace(self.torso_y0, self.torso_y1, 56)
        czs = []
        for y in ys:
            band = tv[np.abs(tv[:, 1] - y) < 0.024]
            czs.append(float(0.5 * (band[:, 2].min() + band[:, 2].max())) if len(band) else float(self.bones["spine"][2]))
        self._slice_y = ys
        self._slice_cz = np.asarray(czs, dtype=np.float32)

    def torso_center_z(self, y):
        return float(np.interp(y, self._slice_y, self._slice_cz))

    def torso_surface(self, y, az, lift=0.008):
        cz = self.torso_center_z(y)
        dx, dz = math.sin(az), math.cos(az)
        band = self.torso_v[np.abs(self.torso_v[:, 1] - y) < 0.020]
        if len(band) < 6:
            band = self.torso_v[np.abs(self.torso_v[:, 1] - y) < 0.05]
        rx = band[:, 0]
        rz = band[:, 2] - cz
        ang = np.arctan2(rx, rz)
        diff = np.abs(np.arctan2(np.sin(ang - az), np.cos(ang - az)))
        k = min(10, len(band))
        nearest = np.argpartition(diff, k - 1)[:k]
        w = np.exp(-((diff[nearest] / 0.14) ** 2)) + 1e-5
        r_vals = np.hypot(rx[nearest], rz[nearest])
        r = 0.50 * float(np.sum(r_vals * w) / np.sum(w)) + 0.50 * float(np.percentile(r_vals, 85))
        p = np.array([dx * (r + lift), y, cz + dz * (r + lift)], dtype=np.float32)
        n = np.array([dx, 0.0, dz], dtype=np.float32)
        return p, n

    def limb_frame(self, bone_a, bone_b, side=1.0):
        a = self.joint(bone_a)
        b = self.joint(bone_b)
        ay = b - a
        L = float(np.linalg.norm(ay))
        ay = ay / max(L, 1e-6)
        az = np.array([0.0, 0.0, 1.0], dtype=np.float32) - ay[2] * ay
        az /= max(float(np.linalg.norm(az)), 1e-6)
        ax = np.cross(ay, az)
        if ax[0] * side < 0:
            ax = -ax
        ax /= max(float(np.linalg.norm(ax)), 1e-6)
        return a, L, ax, ay, az

    def limb_surface(self, bone_a, bone_b, t, az, lift=0.006, side=1.0, filter_bones=None):
        a, L, ax, ay, az_v = self.limb_frame(bone_a, bone_b, side)
        if filter_bones is None:
            filter_bones = (bone_a,)
        ids = [self.bone_idx[bn] for bn in filter_bones]
        mask = (np.isin(self.j_idx, ids) & (self.j_w > 0.15)).any(axis=1)
        lv = self.v[mask]
        if len(lv) < 8:
            lv = self.v
        rel = lv - a
        proj = rel @ ay
        target = t * L
        band = rel[np.abs(proj - target) < max(0.032, L * 0.12)]
        if len(band) < 6:
            band = rel[np.abs(proj - target) < max(0.08, L * 0.28)]
        if len(band) < 6:
            order = np.argsort(np.abs(proj - target))[:min(16, len(rel))]
            band = rel[order]
        lx = band @ ax
        lz = band @ az_v
        ang = np.arctan2(lx, lz)
        diff = np.abs(np.arctan2(np.sin(ang - az), np.cos(ang - az)))
        k = min(8, len(band))
        nearest = np.argpartition(diff, k - 1)[:k]
        w = np.exp(-((diff[nearest] / 0.22) ** 2)) + 1e-5
        r_vals = np.hypot(lx[nearest], lz[nearest])
        r = 0.45 * float(np.sum(r_vals * w) / np.sum(w)) + 0.55 * float(np.percentile(r_vals, 85))
        dir_n = ax * math.sin(az) + az_v * math.cos(az)
        p = a + ay * target + dir_n * (r + lift)
        return p.astype(np.float32), dir_n.astype(np.float32)


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def create_armature(body):
    """Creates a Blender Armature matching HumanoidRig exact bind-pose joints (in Blender Z-up)."""
    arm_data = bpy.data.armatures.new("HeroRig")
    arm_obj = bpy.data.objects.new("HeroRig", arm_data)
    bpy.context.collection.objects.link(arm_obj)
    bpy.context.view_layer.objects.active = arm_obj
    bpy.ops.object.mode_set(mode="EDIT")
    ebones = arm_data.edit_bones
    created = {}
    for name, parent in CANONICAL_BONES:
        b = ebones.new(name)
        head = to_bl(body.joint(name))
        b.head = head
        b.tail = head + Vector((0.0, 0.0, 0.08))
        if parent and parent in created:
            b.parent = created[parent]
        created[name] = b
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm_obj


def assign_weights_from_body(obj, body, rigid_bone=None, smooth_k=5):
    """Binds a Blender mesh object to the canonical rig via vertex groups + Armature modifier."""
    for bn, _ in CANONICAL_BONES:
        if bn not in obj.vertex_groups:
            obj.vertex_groups.new(name=bn)
    mesh = obj.data
    n = len(mesh.vertices)
    if rigid_bone is not None:
        vg = obj.vertex_groups[rigid_bone]
        vg.add(list(range(n)), 1.0, "REPLACE")
        return
    pts = np.array([from_bl(obj.matrix_world @ v.co) for v in mesh.vertices], dtype=np.float32)
    dists, idxs = body.tree.query(pts, k=smooth_k)
    inv = 1.0 / np.maximum(dists, 1e-4)
    inv /= inv.sum(axis=1, keepdims=True)
    for vi in range(n):
        acc = {}
        for ki in range(smooth_k):
            wk = float(inv[vi, ki])
            bi_row = body.j_idx[idxs[vi, ki]]
            bw_row = body.j_w[idxs[vi, ki]]
            for c in range(4):
                if bw_row[c] > 1e-4:
                    b = int(bi_row[c])
                    acc[b] = acc.get(b, 0.0) + wk * float(bw_row[c])
        top = sorted(acc.items(), key=lambda x: -x[1])[:4]
        tot = sum(w for _, w in top)
        for b, w in top:
            bn = body.idx_to_bone.get(b, "pelvis")
            obj.vertex_groups[bn].add([vi], w / max(tot, 1e-6), "REPLACE")


def parent_to_armature(obj, arm_obj):
    obj.parent = arm_obj
    mod = obj.modifiers.new(name="Armature", type="ARMATURE")
    mod.object = arm_obj


def finalize_mesh_modifiers(obj):
    """Applies non-Armature modeling modifiers cleanly, triangulates for clean glTF tangents, and enables smooth shading."""
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    tri = obj.modifiers.new("Triangulate", "TRIANGULATE")
    tri.quad_method = "BEAUTY"
    for mod in list(obj.modifiers):
        if mod.type != "ARMATURE":
            bpy.ops.object.modifier_apply(modifier=mod.name)
    mesh = obj.data
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    mesh.update()
    obj.select_set(False)


# ---------------------------------------------------------------------------- High-Res PBR Texture & Material Library

def _fbm(size, octaves=5, base=4, seed=42):
    rng = np.random.default_rng(seed)
    acc = np.zeros((size, size), dtype=np.float32)
    amp, norm = 1.0, 0.0
    for k in range(octaves):
        freq = base * (1 << k)
        grid = rng.uniform(-1.0, 1.0, (freq, freq)).astype(np.float32)
        im = Image.fromarray(((grid * 0.5 + 0.5) * 255.0).astype(np.uint8)).resize((size, size), Image.Resampling.BICUBIC)
        acc += (np.asarray(im, dtype=np.float32) / 127.5 - 1.0) * amp
        norm += amp
        amp *= 0.52
    return acc / max(norm, 1e-6)


def _normal_from_height(h, strength=7.5):
    dx = np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)
    dy = np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)
    nx = -dx * strength
    ny = dy * strength
    nz = np.ones_like(h)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    rgb = np.stack([nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5], axis=-1)
    return np.clip(rgb * 255.0, 0, 255).astype(np.uint8)


def _pack_image(name, arr, colorspace="sRGB"):
    import tempfile
    mode = "RGBA" if arr.shape[2] == 4 else "RGB"
    fd, tmp_path = tempfile.mkstemp(prefix=f"mm_{name}_", suffix=".png")
    os.close(fd)
    try:
        Image.fromarray(arr[::-1], mode=mode).save(tmp_path, format="PNG", compress_level=6)
        img = bpy.data.images.load(tmp_path)
        img.name = name
        img.colorspace_settings.name = colorspace
        img.pack()
    finally:
        if os.path.exists(tmp_path):
            os.remove(tmp_path)
    return img


def make_pbr_material(name, bc_arr, nrm_arr, orm_arr, em_arr=None, em_strength=1.0, double_sided=False, alpha_clip=False, alpha_threshold=0.36):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    mat.use_backface_culling = not double_sided
    if alpha_clip:
        mat.blend_method = "CLIP"
        mat.alpha_threshold = float(alpha_threshold)
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    # BaseColor
    bc_img = _pack_image(f"{name}_bc", bc_arr, "sRGB")
    t_bc = nt.nodes.new("ShaderNodeTexImage")
    t_bc.image = bc_img
    nt.links.new(t_bc.outputs["Color"], bsdf.inputs["Base Color"])
    if alpha_clip:
        nt.links.new(t_bc.outputs["Alpha"], bsdf.inputs["Alpha"])

    # Normal
    nm_img = _pack_image(f"{name}_nm", nrm_arr, "Non-Color")
    t_nm = nt.nodes.new("ShaderNodeTexImage")
    t_nm.image = nm_img
    n_map = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(t_nm.outputs["Color"], n_map.inputs["Color"])
    nt.links.new(n_map.outputs["Normal"], bsdf.inputs["Normal"])

    # ORM (R=AO, G=Roughness, B=Metallic) — standard glTF ORM packing!
    orm_img = _pack_image(f"{name}_orm", orm_arr, "Non-Color")
    t_orm = nt.nodes.new("ShaderNodeTexImage")
    t_orm.image = orm_img
    sep = nt.nodes.new("ShaderNodeSeparateColor")
    nt.links.new(t_orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs["Green"], bsdf.inputs["Roughness"])
    nt.links.new(sep.outputs["Blue"], bsdf.inputs["Metallic"])

    # glTF AO hook via glTF Material Output node group
    gltf_ng = bpy.data.node_groups.get("glTF Material Output")
    if gltf_ng is None:
        gltf_ng = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
        gltf_ng.interface.new_socket("Occlusion", in_out="INPUT", socket_type="NodeSocketFloat")
    ao_node = nt.nodes.new("ShaderNodeGroup")
    ao_node.node_tree = gltf_ng
    nt.links.new(sep.outputs["Red"], ao_node.inputs["Occlusion"])

    if em_arr is not None:
        em_img = _pack_image(f"{name}_em", em_arr, "sRGB")
        t_em = nt.nodes.new("ShaderNodeTexImage")
        t_em.image = em_img
        nt.links.new(t_em.outputs["Color"], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = em_strength
    return mat


def build_hero_material_library(size=1024):
    """Creates burnished dark-baroque PBR materials tuned for Option 1 readability (no crushed blacks!)."""
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    n1 = _fbm(size, octaves=5, base=4, seed=19)
    n2 = _fbm(size, octaves=5, base=16, seed=57)
    n3 = _fbm(size, octaves=4, base=32, seed=91)

    u4 = xx * 4.0 * 2.0 * math.pi
    v4 = yy * 4.0 * 2.0 * math.pi
    wx = u4 + 0.72 * np.sin(v4) + 0.28 * np.sin(2.0 * v4 - u4)
    wy = v4 + 0.72 * np.sin(u4) - 0.28 * np.sin(2.0 * u4 + v4)
    ogee = 0.5 + 0.5 * np.cos(wx) * np.cos(wy)
    vine = np.exp(-((np.sin(wx * 0.5 + 0.65 * np.cos(wy)) * np.cos(wy * 0.5 - 0.65 * np.sin(wx))) / 0.16) ** 2)
    fleur = np.clip(np.cos(u4) * np.cos(v4), 0.0, 1.0) ** 2.2
    rosette = smoothstep_np(0.45, 0.85, np.clip(0.5 + 0.5 * np.cos(u4 * 2.0) * np.cos(v4 * 2.0), 0.0, 1.0)) * fleur
    scroll = np.clip(0.55 * vine + 0.35 * smoothstep_np(0.58, 0.84, ogee) + 0.30 * rosette, 0.0, 1.0)
    scroll_edge = np.exp(-((scroll - 0.52) / 0.09) ** 2)

    u8 = xx * 8.0 * 2.0 * math.pi
    v8 = yy * 8.0 * 2.0 * math.pi
    fine = smoothstep_np(0.66, 0.86, np.clip(0.5 + 0.5 * np.cos(u8 + 1.15 * np.sin(v8)) * np.cos(v8 - 1.15 * np.sin(u8)), 0.0, 1.0))

    su = np.abs(np.sin(xx * 2.0 * math.pi))
    seam = np.exp(-((su) / 0.018) ** 2)
    stitch = np.exp(-((su - 0.042) / 0.008) ** 2) * smoothstep_np(0.15, 0.45, np.sin(yy * 48.0 * 2.0 * math.pi))

    mats = {}

    def pack_mat(key, albedo, ao, rough, metal, height, nstr=7.5, em=None, em_s=1.0, double_sided=False):
        bc = np.clip(albedo * 255.0, 0, 255).astype(np.uint8)
        nrm = _normal_from_height(height, nstr)
        orm = np.stack([np.clip(ao * 255.0, 0, 255), np.clip(rough * 255.0, 0, 255), np.clip(metal * 255.0, 0, 255)], axis=-1).astype(np.uint8)
        mats[key] = make_pbr_material(key, bc, nrm, orm, em, em_s, double_sided=double_sided)

    # 1. Burnished Dark Gunmetal-Bronze Armor (high contrast against antique gold trim, zero muddy olive!)
    hammer = n1 * 0.45 + n2 * 0.38 + n3 * 0.17
    engrave = np.clip(smoothstep_np(0.56, 0.84, scroll) * 0.68 + fine * 0.24, 0.0, 1.0)
    inlay = smoothstep_np(0.78, 0.93, scroll) * 0.46
    patina = np.clip(smoothstep_np(0.50, 0.86, n1 * 0.5 + 0.5) * 0.34 + scroll_edge * 0.36, 0.0, 1.0)
    h_bz = np.clip(0.50 + 0.10 * hammer - 0.24 * engrave + 0.15 * inlay + 0.07 * scroll_edge, 0.0, 1.0)
    c_bz = np.array([0.26, 0.22, 0.18], dtype=np.float32)[None, None, :] * (0.82 + 0.36 * (0.5 + 0.5 * hammer[..., None]))
    c_worn = np.array([0.52, 0.43, 0.31], dtype=np.float32)[None, None, :]
    c_inlay = np.array([0.86, 0.67, 0.30], dtype=np.float32)[None, None, :]
    alb_bz = c_bz * (1.0 - 0.48 * engrave[..., None])
    alb_bz = alb_bz * (1.0 - patina[..., None]) + c_worn * patina[..., None]
    alb_bz = alb_bz * (1.0 - inlay[..., None]) + c_inlay * inlay[..., None]
    pack_mat("burnished_bronze", alb_bz, np.clip(0.88 - 0.40 * engrave + 0.10 * inlay, 0.30, 1.0),
             np.clip(0.30 - 0.10 * patina - 0.08 * inlay + 0.22 * engrave, 0.15, 0.66),
             np.clip(0.82 - 0.18 * engrave + 0.12 * inlay, 0.52, 0.96), h_bz, 9.2)

    # 2. Gleaming Antique Gold Filigree Trim (high-contrast bright burnished gold edges!)
    rel = np.clip(0.65 * smoothstep_np(0.36, 0.76, scroll) + 0.35 * fine, 0.0, 1.0)
    h_gd = np.clip(0.30 + 0.56 * rel + 0.06 * n2, 0.0, 1.0)
    alb_gd = np.array([0.62, 0.44, 0.17], dtype=np.float32)[None, None, :] * (1.0 - rel[..., None]) + \
             np.array([0.98, 0.79, 0.35], dtype=np.float32)[None, None, :] * rel[..., None]
    alb_gd *= 0.94 + 0.12 * (0.5 + 0.5 * n1[..., None])
    pack_mat("antique_gold", alb_gd, np.clip(0.62 + 0.38 * rel, 0.48, 1.0),
             np.clip(0.30 - 0.14 * rel + 0.04 * n3, 0.14, 0.46),
             np.clip(0.88 + 0.10 * rel, 0.80, 0.98), h_gd, 9.5)

    # 3. Deep Weathered Espresso-Oxblood Leather Coat (rich dark mahogany, NEVER bright orange!)
    pebble = n3 * 0.50 + n2 * 0.35 + n1 * 0.15
    crease = 0.5 + 0.5 * n1
    tooled = smoothstep_np(0.60, 0.88, scroll) * 0.30
    h_ox = np.clip(0.48 + 0.14 * pebble - 0.18 * seam + 0.12 * stitch - 0.12 * tooled, 0.0, 1.0)
    alb_ox = np.array([0.21, 0.082, 0.055], dtype=np.float32)[None, None, :] + \
             np.array([0.11, 0.055, 0.036], dtype=np.float32)[None, None, :] * (0.55 * crease[..., None] + 0.25 * (0.5 + 0.5 * pebble[..., None]))
    alb_ox *= (1.0 - 0.34 * seam[..., None] - 0.20 * tooled[..., None])
    alb_ox = alb_ox * (1.0 - 0.65 * stitch[..., None]) + np.array([0.78, 0.60, 0.30], dtype=np.float32)[None, None, :] * (0.65 * stitch[..., None])
    pack_mat("oxblood_leather", alb_ox, np.clip(0.82 + 0.16 * crease - 0.36 * seam, 0.38, 1.0),
             np.clip(0.56 - 0.12 * crease + 0.12 * seam + 0.08 * n3, 0.36, 0.82),
             np.full((size, size), 0.06, dtype=np.float32), h_ox, 7.2, double_sided=True)

    # 4. Dark Espresso Saddle / Harness Leather (belts, straps, pouches, hat, thigh-highs)
    h_sd = np.clip(0.48 + 0.13 * pebble - 0.18 * seam + 0.12 * stitch, 0.0, 1.0)
    alb_sd = np.array([0.17, 0.105, 0.072], dtype=np.float32)[None, None, :] + \
             np.array([0.11, 0.072, 0.048], dtype=np.float32)[None, None, :] * (0.55 * crease[..., None] + 0.25 * (0.5 + 0.5 * pebble[..., None]))
    alb_sd *= (1.0 - 0.34 * seam[..., None])
    alb_sd = alb_sd * (1.0 - 0.60 * stitch[..., None]) + np.array([0.72, 0.54, 0.28], dtype=np.float32)[None, None, :] * (0.60 * stitch[..., None])
    pack_mat("harness_leather", alb_sd, np.clip(0.80 + 0.18 * crease - 0.34 * seam, 0.36, 1.0),
             np.clip(0.52 - 0.12 * crease + 0.10 * seam + 0.08 * n3, 0.34, 0.78),
             np.full((size, size), 0.06, dtype=np.float32), h_sd, 6.8)

    # 5. Deep Crimson Brocade Damask Lining
    twill = 0.045 * np.sin((xx * 140.0 + yy * 140.0 * np.where(np.sin(xx * 24.0 * math.pi) > 0, 1.0, -1.0)) * 2.0 * math.pi)
    motif = np.clip(0.72 * smoothstep_np(0.44, 0.80, scroll) + 0.28 * rosette, 0.0, 1.0)
    h_cr = np.clip(0.44 + 0.26 * motif + twill + 0.06 * n1, 0.0, 1.0)
    alb_cr = np.array([0.30, 0.055, 0.048], dtype=np.float32)[None, None, :] + \
             np.array([0.18, 0.048, 0.036], dtype=np.float32)[None, None, :] * motif[..., None]
    alb_cr = alb_cr * (1.0 - 0.24 * rosette[..., None]) + np.array([0.84, 0.64, 0.28], dtype=np.float32)[None, None, :] * (0.24 * rosette[..., None])
    pack_mat("crimson_brocade", alb_cr, np.clip(0.78 + 0.22 * motif, 0.46, 1.0),
             np.clip(0.76 - 0.18 * motif + 0.05 * n3, 0.50, 0.92),
             np.clip(0.04 + 0.22 * rosette, 0.04, 0.26), h_cr, 6.2, double_sided=True)

    # 6. Dark Gunmetal Cloth / Under-Tunic
    h_dc = np.clip(0.44 + 0.22 * motif + twill + 0.06 * n1, 0.0, 1.0)
    alb_dc = np.array([0.13, 0.12, 0.115], dtype=np.float32)[None, None, :] + \
             np.array([0.08, 0.075, 0.07], dtype=np.float32)[None, None, :] * motif[..., None]
    pack_mat("dark_cloth", alb_dc, np.clip(0.78 + 0.20 * motif, 0.46, 1.0),
             np.clip(0.80 - 0.12 * motif + 0.06 * n3, 0.56, 0.94),
             np.full((size, size), 0.03, dtype=np.float32), h_dc, 5.8, double_sided=True)

    # 7. Rich Sapphire-Cyan Glowing Aether Crystal / Vials (saturated cyan, NEVER blown out white!)
    core = np.clip(0.45 + 0.55 * np.sin(xx * math.pi) * (0.7 + 0.3 * np.cos(yy * math.pi * 4.0 + n1 * 2.5)), 0.0, 1.0)
    alb_gl = np.stack([0.06 + 0.22 * core, 0.58 + 0.34 * core, 0.92 + 0.08 * core], axis=-1)
    em_gl = np.clip(np.stack([0.04 + 0.18 * core, 0.56 + 0.34 * core, 0.96 + 0.04 * core], axis=-1) * 255.0, 0, 255).astype(np.uint8)
    pack_mat("aether_glow", alb_gl, np.ones((size, size), dtype=np.float32),
             np.full((size, size), 0.12, dtype=np.float32), np.zeros((size, size), dtype=np.float32),
             core * 0.5, 2.0, em=em_gl, em_s=1.45)

    # 7b. Dark Glossy Optical Teal-Cyan Goggle Glass (steampunk optical lenses, NOT white circles!)
    g_rad = np.hypot((xx - 0.5) * 2.0, (yy - 0.5) * 2.0)
    g_glint = np.exp(-(((xx - 0.36) ** 2 + (yy - 0.36) ** 2) / 0.018))
    alb_gg = np.stack([0.05 + 0.18 * g_glint, 0.24 + 0.36 * np.clip(1.0 - g_rad * 0.6, 0.0, 1.0) + 0.24 * g_glint,
                       0.34 + 0.44 * np.clip(1.0 - g_rad * 0.5, 0.0, 1.0) + 0.22 * g_glint], axis=-1)
    em_gg = np.clip(alb_gg * 0.42 * 255.0, 0, 255).astype(np.uint8)
    pack_mat("goggle_glass", np.clip(alb_gg, 0.0, 1.0), np.ones((size, size), dtype=np.float32),
             np.full((size, size), 0.08, dtype=np.float32), np.full((size, size), 0.15, dtype=np.float32),
             np.full((size, size), 0.5, dtype=np.float32), 1.0, em=em_gg, em_s=0.45)

    # 8. Rich Dark Espresso-Chestnut Layered Hair (name contains "hair" -> GlbShadingModel::Hair!)
    strand_u = np.sin(xx * 95.0 * 2.0 * math.pi + 1.8 * n1) * 0.5 + 0.5
    strand_fine = np.sin(xx * 240.0 * 2.0 * math.pi + 2.4 * n2) * 0.5 + 0.5
    root_tip = np.clip(0.68 + 0.32 * smoothstep_np(0.05, 0.85, yy), 0.0, 1.0)
    h_hr = np.clip(0.35 + 0.42 * strand_u + 0.23 * strand_fine, 0.0, 1.0)
    base_hr = np.array([0.11, 0.062, 0.040], dtype=np.float32)[None, None, :]
    hi_hr = np.array([0.30, 0.175, 0.100], dtype=np.float32)[None, None, :]
    alb_hr = (base_hr + (hi_hr - base_hr) * (0.55 * strand_u[..., None] + 0.25 * strand_fine[..., None])) * root_tip[..., None]
    pack_mat("hero_hair_chestnut", alb_hr, np.clip(0.58 + 0.42 * strand_u * root_tip, 0.36, 1.0),
             np.clip(0.54 - 0.12 * strand_u, 0.36, 0.68), np.zeros((size, size), dtype=np.float32), h_hr, 8.0, double_sided=True)

    # 9. Glossy Stylized RPG Iris / Eyes (larger rich dark-amber/hazel iris, deep limbal ring, warm upper shadow)
    rx = (xx - 0.5) * 2.0
    ry = (yy - 0.5) * 2.0
    rr = np.hypot(rx, ry)
    ang = np.arctan2(ry, rx)
    sclera = np.array([0.86, 0.83, 0.81], dtype=np.float32)[None, None, :] * (1.0 - 0.24 * smoothstep_np(0.68, 1.0, rr)[..., None])
    iris_f = 0.5 + 0.5 * np.sin(ang * 34.0 + n2 * 4.5)
    iris_inner = np.array([0.56, 0.34, 0.14], dtype=np.float32)[None, None, :]
    iris_outer = np.array([0.16, 0.095, 0.050], dtype=np.float32)[None, None, :]
    iris_col = iris_outer + (iris_inner - iris_outer) * (0.50 + 0.50 * iris_f[..., None]) * smoothstep_np(0.54, 0.22, rr)[..., None]
    in_iris = smoothstep_np(0.56, 0.49, rr)
    limbal = np.exp(-((rr - 0.50) / 0.052) ** 2)
    pupil = smoothstep_np(0.22, 0.17, rr)
    upper_sh = smoothstep_np(-0.12, 0.44, -ry) * 0.36
    catch1 = np.exp(-(((rx + 0.15) ** 2 + (ry + 0.13) ** 2) / 0.007))
    catch2 = np.exp(-(((rx - 0.16) ** 2 + (ry - 0.17) ** 2) / 0.0025)) * 0.55
    alb_eye = sclera * (1.0 - in_iris[..., None]) + iris_col * in_iris[..., None]
    alb_eye *= (1.0 - 0.72 * limbal[..., None]) * (1.0 - 0.94 * pupil[..., None]) * (1.0 - upper_sh[..., None])
    alb_eye = np.clip(alb_eye + (catch1 + catch2)[..., None] * 1.05, 0.0, 1.0)
    pack_mat("hero_eyes", alb_eye, np.ones((size, size), dtype=np.float32),
             np.full((size, size), 0.08, dtype=np.float32), np.zeros((size, size), dtype=np.float32),
             np.full((size, size), 0.5, dtype=np.float32), 1.0)

    return mats


def detect_face_landmarks(body, sculpted_v):
    """Detects sub-millimeter-accurate 3D eye-socket boundary loops, nose tip, and mouth center from sculpted_v."""
    from collections import Counter
    head_j = body.joint("head")
    neck_j = body.joint("neck")
    fmask = (sculpted_v[:, 2] > head_j[2] + 0.02) & (sculpted_v[:, 1] > head_j[1] - 0.08)
    fv = sculpted_v[fmask]
    nose_p = fv[np.argmax(fv[:, 2] - np.abs(fv[:, 0]) * 3.0)].copy()

    ec = Counter()
    for ti in range(len(body.f)):
        a, b, c = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        for u, w in ((a, b), (b, c), (c, a)):
            ec[(u, w) if u < w else (w, u)] += 1
    bverts = set()
    for (u, w), cnt in ec.items():
        if cnt == 1 and sculpted_v[u, 1] > neck_j[1] and sculpted_v[u, 2] > head_j[2] + 0.01:
            bverts.add(u)
            bverts.add(w)
    bv = sculpted_v[list(bverts)] if bverts else np.zeros((0, 3), dtype=np.float32)

    l_eye = bv[(bv[:, 0] > 0.008) & (bv[:, 1] > nose_p[1] + 0.004)] if len(bv) else np.zeros((0, 3), dtype=np.float32)
    r_eye = bv[(bv[:, 0] < -0.008) & (bv[:, 1] > nose_p[1] + 0.004)] if len(bv) else np.zeros((0, 3), dtype=np.float32)

    if len(l_eye) >= 6 and len(r_eye) >= 6:
        eye_l = l_eye.mean(axis=0).astype(np.float32)
        eye_r = r_eye.mean(axis=0).astype(np.float32)
        eye_x = 0.5 * (abs(float(eye_l[0])) + abs(float(eye_r[0])))
        eye_y = 0.5 * (float(eye_l[1]) + float(eye_r[1]))
        eye_z = 0.5 * (float(eye_l[2]) + float(eye_r[2]))
        eye_w = float(l_eye[:, 0].max() - l_eye[:, 0].min())
        eye_h = float(l_eye[:, 1].max() - l_eye[:, 1].min())
    else:
        eye_x = 0.030
        eye_y = float(nose_p[1]) + 0.030
        eye_z = float(nose_p[2]) - 0.032
        eye_w, eye_h = 0.025, 0.010
        eye_l = np.array([eye_x, eye_y, eye_z], dtype=np.float32)
        eye_r = np.array([-eye_x, eye_y, eye_z], dtype=np.float32)

    mid_lip = fv[(np.abs(fv[:, 0]) < 0.008) & (fv[:, 1] < nose_p[1] - 0.015) & (fv[:, 1] > nose_p[1] - 0.050) & (fv[:, 2] > nose_p[2] - 0.025)]
    if len(mid_lip) >= 4:
        mouth_y = float(np.median(mid_lip[:, 1]))
        mouth_z = float(np.max(mid_lip[:, 2]))
    else:
        mouth_y = float(nose_p[1]) - 0.028
        mouth_z = float(nose_p[2]) - 0.009

    return {
        "nose": nose_p,
        "eye_l": eye_l,
        "eye_r": eye_r,
        "eye_x": eye_x,
        "eye_y": eye_y,
        "eye_z": eye_z,
        "eye_w": eye_w,
        "eye_h": eye_h,
        "l_eye_verts": l_eye,
        "r_eye_verts": r_eye,
        "mouth_y": mouth_y,
        "mouth_z": mouth_z,
    }


def sculpt_stylized_hero_anatomy(body, female=True, heavy=False):
    """True 3D sculptural remodel of MakeHuman base into Option 1 stylized RPG 8.5-9.5 head hero face & body.

    Updates body.v / body.n / body.tree / torso slices directly so ALL armor conforms to the sculpted hero!
    """
    v = body.v.copy()
    lm0 = detect_face_landmarks(body, v)
    head_j = body.joint("head")
    neck_j = body.joint("neck")
    chest_j = body.joint("chest")
    pelvis_j = body.joint("pelvis")

    h_idx = body.bone_idx["head"]
    n_idx = body.bone_idx["neck"]
    hw = np.where(body.j_idx == h_idx, body.j_w, 0.0).sum(axis=1)
    nw = np.where(body.j_idx == n_idx, body.j_w, 0.0).sum(axis=1)
    head_w = np.clip(hw + 0.45 * nw, 0.0, 1.0)
    ax = np.abs(v[:, 0])

    # 1. TRUE 3D Stylized RPG Facial Sculpting (using exact pre-scale face landmarks!)
    ex, ey, ez = lm0["eye_x"], lm0["eye_y"], lm0["eye_z"]
    ny, nz = float(lm0["nose"][1]), float(lm0["nose"][2])
    my, mz = lm0["mouth_y"], lm0["mouth_z"]
    front_face = smoothstep_np(head_j[2] + 0.015, head_j[2] + 0.055, v[:, 2]) * head_w

    if female:
        # 1a. Larger, bright upturned stylized almond RPG eyes (open vertically so irises shine!)
        eye_mask = np.exp(-(((ax - ex) / 0.017) ** 2 + ((v[:, 1] - ey) / 0.012) ** 2)) * front_face
        outer_canth = smoothstep_np(ex - 0.002, ex + 0.015, ax) * eye_mask
        v[:, 1] += 0.0026 * outer_canth
        up_lid = smoothstep_np(ey + 0.0005, ey + 0.0055, v[:, 1]) * eye_mask
        lo_lid = smoothstep_np(ey - 0.0005, ey - 0.0055, v[:, 1]) * eye_mask
        v[:, 1] += 0.0026 * up_lid - 0.0010 * lo_lid

        # 1b. Slender delicate RPG nose bridge & refined nostrils + slight delicate tip lift
        nose_w = np.exp(-((ax / 0.022) ** 2 + ((v[:, 1] - (ny + 0.008)) / 0.022) ** 2)) * front_face
        v[:, 0] *= (1.0 - 0.25 * nose_w)
        nose_tip = np.exp(-((ax / 0.011) ** 2 + ((v[:, 1] - ny) / 0.009) ** 2)) * front_face
        v[:, 1] += 0.0022 * nose_tip
        v[:, 2] += 0.0016 * nose_tip

        # 1c. Youthful shorter midface + smooth graceful Korean-MMO oval cheek-to-jaw contour (ZERO gaunt hollow!)
        lower_lift = smoothstep_np(ny + 0.004, ny - 0.018, v[:, 1]) * smoothstep_np(my - 0.068, my - 0.036, v[:, 1]) * front_face
        v[:, 1] += 0.0036 * lower_lift
        cheek_hi = np.exp(-(((ax - 0.038) / 0.028) ** 2 + ((v[:, 1] - (ey - 0.025)) / 0.024) ** 2)) * front_face
        v[:, 2] += 0.0024 * cheek_hi
        lower_cheek_fill = np.exp(-(((ax - 0.044) / 0.022) ** 2 + ((v[:, 1] - (my + 0.006)) / 0.022) ** 2)) * front_face
        v[:, 2] += 0.0028 * lower_cheek_fill
        v[:, 0] += np.sign(v[:, 0]) * 0.0016 * lower_cheek_fill
        jaw_slim = np.exp(-(((v[:, 1] - (my - 0.026)) / 0.038) ** 2)) * smoothstep_np(0.016, 0.056, ax) * front_face
        v[:, 0] *= (1.0 - 0.042 * jaw_slim)
        chin_refine = np.exp(-((ax / 0.022) ** 2 + ((v[:, 1] - (my - 0.035)) / 0.015) ** 2)) * front_face
        v[:, 1] += 0.0028 * chin_refine
        v[:, 2] += 0.0022 * chin_refine

        # 1d. Softly CLOSED fuller sculpted 3D cupid's-bow lips with gentle confident corner lift!
        lip_zone = np.exp(-((ax / 0.021) ** 2 + ((v[:, 1] - my) / 0.010) ** 2)) * front_face
        v[:, 2] += 0.0026 * lip_zone
        lip_close_u = np.exp(-((ax / 0.020) ** 2 + ((v[:, 1] - (my + 0.0030)) / 0.0038) ** 2)) * front_face
        lip_close_l = np.exp(-((ax / 0.020) ** 2 + ((v[:, 1] - (my - 0.0030)) / 0.0038) ** 2)) * front_face
        v[:, 1] += -0.0018 * lip_close_u + 0.0018 * lip_close_l
        lip_corner = np.exp(-(((ax - 0.021) / 0.008) ** 2 + ((v[:, 1] - my) / 0.007) ** 2)) * front_face
        v[:, 1] += 0.0018 * lip_corner

        # 1e. Slender graceful neck with soft organic neck-to-shoulder slope
        neck_m = np.exp(-(((v[:, 1] - (float(neck_j[1]) + 0.045)) / 0.048) ** 2)) * (ax < 0.085)
        v[:, 0] *= (1.0 - 0.08 * neck_m)
        trap_f = np.exp(-(((ax - 0.078) / 0.046) ** 2 + ((v[:, 1] - (float(neck_j[1]) - 0.018)) / 0.032) ** 2))
        v[:, 1] += 0.0050 * trap_f
    else:
        # Male Heroic Veteran Face: fierce furrowed brow ridge, hooded intense eyes, chiseled cheeks, square jaw!
        brow_ridge = np.exp(-((ax / 0.052) ** 2 + ((v[:, 1] - (ey + 0.015)) / 0.011) ** 2)) * front_face
        inner_brow = np.exp(-((ax / 0.026) ** 2 + ((v[:, 1] - (ey + 0.014)) / 0.012) ** 2)) * front_face
        v[:, 2] += 0.0062 * brow_ridge
        v[:, 1] -= 0.0036 * inner_brow

        eye_mask = np.exp(-(((ax - ex) / 0.016) ** 2 + ((v[:, 1] - ey) / 0.011) ** 2)) * front_face
        up_lid = smoothstep_np(ey + 0.0005, ey + 0.0055, v[:, 1]) * eye_mask
        lo_lid = smoothstep_np(ey - 0.0005, ey - 0.0055, v[:, 1]) * eye_mask
        v[:, 1] -= 0.0018 * up_lid
        v[:, 1] += 0.0012 * lo_lid

        bridge = np.exp(-((ax / 0.012) ** 2 + ((v[:, 1] - (ny + 0.018)) / 0.016) ** 2)) * front_face
        v[:, 2] += 0.0028 * bridge
        cheek_hol = np.exp(-(((ax - 0.046) / 0.018) ** 2 + ((v[:, 1] - (my + 0.014)) / 0.018) ** 2)) * front_face
        v[:, 2] -= 0.0035 * cheek_hol

        jaw_sq = np.exp(-(((v[:, 1] - (my - 0.016)) / 0.022) ** 2)) * smoothstep_np(0.024, 0.052, ax) * front_face
        v[:, 0] *= (1.0 + 0.09 * jaw_sq)
        chin_str = np.exp(-((ax / 0.028) ** 2 + ((v[:, 1] - (my - 0.036)) / 0.017) ** 2)) * front_face
        v[:, 2] += 0.0055 * chin_str

    # 2. TRUE 8.5–9.5 Head Scale + Upright Neck/Chin Tuck
    pivot = np.array([0.0, float(neck_j[1]) + 0.015, float(neck_j[2]) + 0.010], dtype=np.float32)
    h_scale = 0.865 if female else (0.855 if heavy else 0.895)
    sc = 1.0 - (1.0 - h_scale) * head_w[:, None]
    v = pivot[None, :] + (v - pivot[None, :]) * sc

    pitch = math.radians(-4.2 if female else -4.8)
    cp, sp = math.cos(pitch), math.sin(pitch)
    rel_h = v - pivot[None, :]
    rot_y = rel_h[:, 1] * cp - rel_h[:, 2] * sp
    rot_z = rel_h[:, 1] * sp + rel_h[:, 2] * cp
    v[:, 1] = pivot[1] + rel_h[:, 1] * (1.0 - head_w) + rot_y * head_w
    v[:, 2] = pivot[2] + rel_h[:, 2] * (1.0 - head_w) + rot_z * head_w - 0.010 * head_w
    if not female and heavy:
        v[:, 1] -= 0.014 * head_w

    # 3. TRUE 8.5-Head Heroic Body Remodeling (matching docs/concept/schuetze_body_slots.png!)
    ax2 = np.abs(v[:, 0])
    torso_x = smoothstep_np(0.26, 0.18, ax2)
    if female:
        # 3a. Fuller, high sculpted heroic bust with natural rounded teardrop volume & cleavage!
        bust_y = float(chest_j[1]) + 0.148
        bust_z = float(chest_j[2]) + 0.095
        breast_l = np.exp(-(((v[:, 0] - 0.080) / 0.068) ** 2 + ((v[:, 1] - bust_y) / 0.062) ** 2))
        breast_r = np.exp(-(((v[:, 0] + 0.080) / 0.068) ** 2 + ((v[:, 1] - bust_y) / 0.062) ** 2))
        breast_m = np.clip(breast_l + breast_r, 0.0, 1.0) * smoothstep_np(bust_z - 0.04, bust_z + 0.04, v[:, 2]) * torso_x
        v[:, 2] += 0.024 * breast_m
        v[:, 1] += 0.008 * breast_m
        v[:, 0] -= np.sign(v[:, 0]) * 0.004 * breast_m

        # 3b. Smooth natural athletic hourglass waist (-9.5% width with gentle rib-to-hip transition!)
        waist_y = 0.5 * (float(pelvis_j[1]) + float(chest_j[1])) + 0.030
        waist_m = np.exp(-(((v[:, 1] - waist_y) / 0.125) ** 2)) * torso_x
        v[:, 0] *= (1.0 - 0.095 * waist_m)
        cz_w = float(body.torso_center_z(waist_y))
        v[:, 2] = cz_w + (v[:, 2] - cz_w) * (1.0 - 0.055 * waist_m)

        # 3c. Athletic sculpted hips & fuller glutes + sleeker tapered lower calves/ankles
        hip_y = float(pelvis_j[1]) - 0.065
        hip_m = np.exp(-(((v[:, 1] - hip_y) / 0.090) ** 2)) * smoothstep_np(0.28, 0.18, ax2)
        v[:, 0] *= (1.0 + 0.036 * hip_m)
        glute_m = hip_m * smoothstep_np(0.05, -0.02, v[:, 2])
        v[:, 2] -= 0.011 * glute_m

        foot_y = float(body.joint("foot_l")[1])
        ankle_m = np.exp(-(((v[:, 1] - (foot_y + 0.10)) / 0.11) ** 2))
        for s_leg in (-1.0, 1.0):
            leg_cx = s_leg * float(body.joint("foot_l")[0])
            lm_s = ankle_m * ((v[:, 0] * s_leg) > 0.02)
            v[:, 0] = np.where(lm_s > 1e-4, leg_cx + (v[:, 0] - leg_cx) * (1.0 - 0.08 * lm_s), v[:, 0])
    else:
        # Clean athletic Greek-god V-taper Male Body (strong obliques, NO pinched hourglass waist!)
        chest_y = float(chest_j[1]) + 0.12
        ch_m = np.exp(-(((v[:, 1] - chest_y) / 0.15) ** 2)) * smoothstep_np(0.32, 0.22, ax2)
        v[:, 0] *= (1.0 + (0.08 if heavy else 0.015) * ch_m)
        v[:, 2] += (0.016 if heavy else 0.008) * ch_m * smoothstep_np(0.02, 0.14, v[:, 2])

        waist_y = 0.5 * (float(pelvis_j[1]) + float(chest_j[1])) + 0.015
        waist_m = np.exp(-(((v[:, 1] - waist_y) / 0.120) ** 2)) * torso_x
        v[:, 0] *= (1.0 + 0.032 * waist_m)

        if heavy:
            th_y = 0.5 * (float(pelvis_j[1]) + float(body.joint("shin_l")[1]))
            th_m = np.exp(-(((v[:, 1] - th_y) / 0.18) ** 2))
            for s_leg in (-1.0, 1.0):
                leg_cx = s_leg * float(body.joint("thigh_l")[0])
                lm_s = th_m * ((v[:, 0] * s_leg) > 0.02)
                v[:, 0] = np.where(lm_s > 1e-4, leg_cx + (v[:, 0] - leg_cx) * (1.0 + 0.08 * lm_s), v[:, 0])

    # Commit sculpted geometry directly into body so ALL subsequent armor conforms to this heroic anatomy!
    body.update_vertices(v)
    lm_new = detect_face_landmarks(body, body.v)
    return body.v, body.n, body.tree, lm_new


def build_eyes_and_lashes_from_landmarks(body, lm, mats, arm_obj, prefix="Hero", female=True):
    """Places 3D glossy eyeballs flush inside the real sculpted eye sockets with confident iris-hooded gaze + lashes."""
    eye_bm = bmesh.new()
    uv_e = eye_bm.loops.layers.uv.new("UVMap")
    r_eye = 0.0110 if female else 0.0106
    for sx, ec in ((1.0, lm["eye_l"]), (-1.0, lm["eye_r"])):
        # Seat eyeball slightly deeper so sclera never clips outer lids; lift iris slightly for confident RPG gaze!
        center_eng = np.array([float(ec[0]), float(ec[1]) + 0.0004, float(ec[2]) - r_eye * 0.78], dtype=np.float32)
        c_bl = to_bl(center_eng)
        res = bmesh.ops.create_uvsphere(eye_bm, u_segments=22, v_segments=14, radius=r_eye)
        for vert in res["verts"]:
            p_loc = vert.co.copy()
            u = 0.5 + p_loc.x / (r_eye * 1.24)
            v = 0.5 + (p_loc.z - r_eye * 0.08) / (r_eye * 1.24)
            vert.co += c_bl
            for lp in vert.link_loops:
                lp[uv_e].uv = (max(0.01, min(0.99, u)), max(0.01, min(0.99, v)))
    create_mesh_object(f"{prefix}_Eyes", eye_bm, mats["hero_eyes"], arm_obj, body, rigid_bone="head")

    # Lush sculpted dark upper eyelash / winged eyeliner rim tracing exact sculpted upper eyelid!
    lash_bm = bmesh.new()
    for sx, ev in ((1.0, lm["l_eye_verts"]), (-1.0, lm["r_eye_verts"])):
        if len(ev) >= 8:
            ec = ev.mean(axis=0)
            up_v = ev[ev[:, 1] >= ec[1] - 0.0005]
            order = np.argsort(up_v[:, 0] * sx)
            up_v = up_v[order]
            idxs = np.linspace(0, len(up_v) - 1, 7).astype(int)
            ctrl = []
            for ki, idx in enumerate(idxs):
                t = ki / 6.0
                p = up_v[idx].copy()
                p[2] += 0.0010
                p[1] += 0.0004 + (0.0018 * ((t - 0.65) / 0.35) ** 2 if female and t > 0.65 else 0.0)
                if female and ki == 6:
                    p[0] += sx * 0.0018
                ctrl.append(tuple(p))
        else:
            ex, ey, ez = sx * lm["eye_x"], lm["eye_y"], lm["eye_z"]
            ctrl = [(ex + sx * (-0.011 + 0.024 * k / 6.0), ey + 0.004 + 0.002 * math.sin(math.pi * k / 6.0), ez + 0.002) for k in range(7)]
        w_base = 0.0018 if female else 0.0012
        add_hair_ribbon_to_bm(lash_bm, ctrl, lambda t, wb=w_base: wb * (0.65 + 0.75 * t), lambda t: 0.0011, segs=8)
    create_mesh_object(f"{prefix}_Lashes", lash_bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")


def bake_stylized_skin_material(body, sculpted_v, lm=None, female=True, size=1024):
    """Paints matte-satin stylized Option 1 RPG face & athletic body shading aligned to exact 3D sculpted landmarks."""
    if lm is None:
        lm = detect_face_landmarks(body, sculpted_v)

    px_map = np.zeros((size, size), dtype=np.float32)
    py_map = np.zeros((size, size), dtype=np.float32)
    pz_map = np.zeros((size, size), dtype=np.float32)
    wt_map = np.zeros((size, size), dtype=np.float32)

    uvs = body.uv
    f_v = body.f
    f_u = body.f_uv
    for ti in range(len(f_v)):
        p0, p1, p2 = sculpted_v[f_v[ti, 0]], sculpted_v[f_v[ti, 1]], sculpted_v[f_v[ti, 2]]
        u0, u1, u2 = uvs[f_u[ti, 0]], uvs[f_u[ti, 1]], uvs[f_u[ti, 2]]
        x0, y0 = u0[0] * (size - 1), u0[1] * (size - 1)
        x1, y1 = u1[0] * (size - 1), u1[1] * (size - 1)
        x2, y2 = u2[0] * (size - 1), u2[1] * (size - 1)
        ix0 = max(0, int(math.floor(min(x0, x1, x2))))
        ix1 = min(size - 1, int(math.ceil(max(x0, x1, x2))))
        iy0 = max(0, int(math.floor(min(y0, y1, y2))))
        iy1 = min(size - 1, int(math.ceil(max(y0, y1, y2))))
        if ix1 < ix0 or iy1 < iy0:
            continue
        det = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(det) < 1e-6:
            continue
        inv_d = 1.0 / det
        gy, gx = np.mgrid[iy0:iy1 + 1, ix0:ix1 + 1].astype(np.float32)
        l0 = ((y1 - y2) * (gx - x2) + (x2 - x1) * (gy - y2)) * inv_d
        l1 = ((y2 - y0) * (gx - x2) + (x0 - x2) * (gy - y2)) * inv_d
        l2 = 1.0 - l0 - l1
        inside = (l0 >= -0.02) & (l1 >= -0.02) & (l2 >= -0.02)
        if not inside.any():
            continue
        sub_y = iy0 + np.where(inside)[0]
        sub_x = ix0 + np.where(inside)[1]
        a0, a1, a2 = l0[inside], l1[inside], l2[inside]
        px_map[sub_y, sub_x] = a0 * p0[0] + a1 * p1[0] + a2 * p2[0]
        py_map[sub_y, sub_x] = a0 * p0[1] + a1 * p1[1] + a2 * p2[1]
        pz_map[sub_y, sub_x] = a0 * p0[2] + a1 * p1[2] + a2 * p2[2]
        wt_map[sub_y, sub_x] = 1.0

    for _ in range(4):
        empty = wt_map < 0.5
        if not empty.any():
            break
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            sw = np.roll(np.roll(wt_map, dy, axis=0), dx, axis=1)
            fill = empty & (sw > 0.5)
            if fill.any():
                px_map[fill] = np.roll(np.roll(px_map, dy, axis=0), dx, axis=1)[fill]
                py_map[fill] = np.roll(np.roll(py_map, dy, axis=0), dx, axis=1)[fill]
                pz_map[fill] = np.roll(np.roll(pz_map, dy, axis=0), dx, axis=1)[fill]
                wt_map[fill] = 1.0
                empty = wt_map < 0.5

    head_j = body.joint("head")
    nose_p = lm["nose"]
    ny0 = float(nose_p[1])
    eye_y = lm["eye_y"]
    eye_x = lm["eye_x"]
    mouth_y = lm["mouth_y"]
    neck_y = float(body.joint("neck")[1])
    chest_y = float(body.joint("chest")[1])
    pelvis_y = float(body.joint("pelvis")[1])

    n_soft = _fbm(size, octaves=4, base=8, seed=13)
    n_pore = _fbm(size, octaves=3, base=48, seed=71)
    # Warm sunlit porcelain-peach (female) / weathered bronze-tan (male) Option 1 skin palette
    base_skin = np.array([0.90, 0.72, 0.60], dtype=np.float32) if female else np.array([0.79, 0.58, 0.45], dtype=np.float32)
    alb = np.broadcast_to(base_skin[None, None, :], (size, size, 3)).copy()
    alb *= (0.985 + 0.025 * n_soft[..., None] + 0.008 * n_pore[..., None])

    is_face = (pz_map > head_j[2] + 0.020) & (py_map > head_j[1] - 0.11)
    ax = np.abs(px_map)

    # Warm peach-rose cheekbone blush + delicate warm nose-tip tint
    cheek_d = np.hypot((ax - (eye_x + 0.009)) / 0.020, (py_map - (eye_y - 0.021)) / 0.014)
    blush = np.exp(-cheek_d ** 2) * is_face * (0.28 if female else 0.14)
    blush_col = np.array([0.90, 0.47, 0.39], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - blush[..., None]) + blush_col * blush[..., None]

    # Sculpted facial depth: soft delicate contour on female, chiseled cheek hollows on male
    jaw_sh = np.exp(-(((py_map - (mouth_y - 0.016)) / 0.022) ** 2)) * smoothstep_np(0.032, 0.058, ax) * is_face * (0.04 if female else 0.20)
    alb *= (1.0 - jaw_sh[..., None])

    # Delicate luminous nose-bridge & cheekbone highlight (Option 1 painterly light!)
    nose_hi = np.exp(-((ax / 0.0045) ** 2 + ((py_map - (ny0 + 0.012)) / 0.020) ** 2)) * is_face * 0.12
    cheek_hi = np.exp(-(((ax - (eye_x + 0.010)) / 0.015) ** 2 + ((py_map - (eye_y - 0.013)) / 0.008) ** 2)) * is_face * (0.10 if female else 0.06)
    alb = np.clip(alb + (nose_hi + cheek_hi)[..., None] * np.array([0.14, 0.12, 0.10], dtype=np.float32), 0.0, 1.0)

    # Eyebrows: sleek high-arched feminine brows OR fierce low-angled heavy veteran male brows!
    if female:
        brow_arch = eye_y + 0.0148 + 0.0046 * np.sin(np.clip((ax - 0.011) / 0.032, 0.0, 1.0) * math.pi)
        brow_h = 0.0020
        brow_m = np.exp(-((py_map - brow_arch) / brow_h) ** 2) * smoothstep_np(0.009, 0.014, ax) * smoothstep_np(0.048, 0.040, ax) * is_face
    else:
        brow_arch = eye_y + 0.0095 + 0.0028 * np.clip((ax - 0.010) / 0.034, 0.0, 1.0)
        brow_h = 0.0038
        brow_m = np.exp(-((py_map - brow_arch) / brow_h) ** 2) * smoothstep_np(0.007, 0.012, ax) * smoothstep_np(0.049, 0.041, ax) * is_face
    brow_col = np.array([0.11, 0.065, 0.045], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - 0.90 * brow_m[..., None]) + brow_col * (0.90 * brow_m[..., None])

    # Delicate side-of-nose bridge shading so nose reads refined and three-dimensional
    nose_side_sh = np.exp(-(((ax - 0.0095) / 0.0048) ** 2 + ((py_map - (ny0 + 0.012)) / 0.018) ** 2)) * is_face * (0.10 if female else 0.14)
    alb *= (1.0 - nose_side_sh[..., None])

    # Deep warm eye-socket crease + smoky bronze eyeshadow + crisp dark winged eyeliner
    lid_y = eye_y + lm["eye_h"] * 0.44 + 0.0014 * np.sin(np.clip((ax - (eye_x - 0.012)) / 0.025, 0.0, 1.0) * math.pi)
    crease_m = np.exp(-(((py_map - (lid_y + 0.0052)) / 0.0024) ** 2 + ((ax - eye_x) / 0.015) ** 2)) * is_face * (0.42 if female else 0.50)
    shadow_m = np.exp(-(((py_map - (lid_y + 0.0030)) / 0.0065) ** 2 + ((ax - eye_x) / 0.016) ** 2)) * is_face * (0.46 if female else 0.34)
    shadow_col = np.array([0.32, 0.18, 0.14], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - np.clip(shadow_m + crease_m * 0.5, 0.0, 0.8)[..., None]) + shadow_col * np.clip(shadow_m + crease_m * 0.5, 0.0, 0.8)[..., None]

    liner_u = np.exp(-(((py_map - lid_y) / 0.0020) ** 2 + ((ax - (eye_x + 0.0012)) / 0.0145) ** 2)) * is_face * (0.92 if female else 0.62)
    liner_l = np.exp(-(((py_map - (eye_y - lm["eye_h"] * 0.48)) / 0.0016) ** 2 + ((ax - eye_x) / 0.0125) ** 2)) * is_face * (0.36 if female else 0.30)
    liner_m = np.clip(liner_u + liner_l, 0.0, 1.0)
    liner_col = np.array([0.05, 0.035, 0.035], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - liner_m[..., None]) + liner_col * liner_m[..., None]

    # Male rugged dark veteran jawline beard blend (blends seamlessly into sculpted 3D beard!)
    if not female:
        cheek_line = (mouth_y + 0.012) + 0.28 * ax
        jaw_beard = smoothstep_np(cheek_line + 0.008, cheek_line - 0.006, py_map) * smoothstep_np(mouth_y - 0.064, mouth_y - 0.032, py_map) * smoothstep_np(0.068, 0.044, ax) * is_face
        mustache = np.exp(-(((py_map - (mouth_y + 0.0085)) / 0.0045) ** 2 + (ax / 0.024) ** 2.4)) * is_face * 0.85
        beard_m = np.clip(jaw_beard * 0.52 + mustache * 0.60, 0.0, 0.72) * (0.72 + 0.28 * (0.5 + 0.5 * n_pore))
        alb = alb * (1.0 - beard_m[..., None]) + np.array([0.14, 0.095, 0.072], dtype=np.float32)[None, None, :] * beard_m[..., None]

    # Sculpted Option 1 RPG lips (lush satin rose-coral for female, resolute matte natural for male)
    lip_w = 0.0195 if female else 0.021
    bow = 0.0018 * np.cos(np.clip(ax / lip_w, 0.0, 1.0) * math.pi * 2.0)
    upper_lip = np.exp(-(((py_map - (mouth_y + 0.0032 + bow)) / 0.0040) ** 2 + (ax / lip_w) ** 2.4)) * is_face
    lower_lip = np.exp(-(((py_map - (mouth_y - 0.0040)) / 0.0052) ** 2 + (ax / (lip_w * 0.90)) ** 2.2)) * is_face
    part_line = np.exp(-(((py_map - mouth_y) / 0.0011) ** 2 + (ax / (lip_w * 0.96)) ** 2.6)) * is_face * 0.36
    lip_m = np.clip(upper_lip * 0.94 + lower_lip * 1.00, 0.0, 1.0)
    lip_col = np.array([0.78, 0.33, 0.32], dtype=np.float32)[None, None, :] if female else np.array([0.52, 0.32, 0.27], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - (0.82 if female else 0.52) * lip_m[..., None]) + lip_col * ((0.82 if female else 0.52) * lip_m[..., None])
    alb *= (1.0 - part_line[..., None])

    # Painterly athletic body shading matching schuetze_body_slots.png (soft organic anatomical tone — ZERO harsh grid lines!)
    is_front_torso = (pz_map > 0.02) & (py_map > pelvis_y - 0.16) & (py_map < neck_y + 0.04) & (ax < 0.26)
    is_back_torso = (pz_map < -0.02) & (py_map > pelvis_y - 0.18) & (py_map < neck_y + 0.04) & (ax < 0.26)
    clav_sh = np.exp(-(((py_map - (neck_y - 0.032)) / 0.014) ** 2)) * smoothstep_np(0.018, 0.080, ax) * smoothstep_np(0.165, 0.105, ax) * is_front_torso * (0.14 if female else 0.18)
    clav_hi = np.exp(-(((py_map - (neck_y - 0.020)) / 0.008) ** 2)) * smoothstep_np(0.020, 0.075, ax) * smoothstep_np(0.155, 0.100, ax) * is_front_torso * (0.08 if female else 0.10)
    cleave_sh = np.exp(-((ax / 0.018) ** 2 + ((py_map - (chest_y + 0.140)) / 0.056) ** 2)) * is_front_torso * (0.26 if female else 0.14)
    bust_hi = (np.exp(-(((ax - 0.084) / 0.052) ** 2 + ((py_map - (chest_y + 0.162)) / 0.034) ** 2))) * is_front_torso * (0.10 if female else 0.10)
    ab_line = np.exp(-((ax / 0.014) ** 2)) * smoothstep_np(pelvis_y - 0.01, pelvis_y + 0.06, py_map) * smoothstep_np(chest_y + 0.06, chest_y - 0.01, py_map) * is_front_torso * (0.12 if female else 0.12)
    oblique_sh = np.exp(-(((ax - (0.062 if female else 0.080)) / 0.024) ** 2)) * smoothstep_np(pelvis_y - 0.01, pelvis_y + 0.06, py_map) * smoothstep_np(chest_y + 0.05, chest_y - 0.01, py_map) * is_front_torso * (0.11 if female else 0.12)
    navel_y = pelvis_y + 0.042
    navel_sh = np.exp(-((ax / 0.0075) ** 2 + ((py_map - navel_y) / 0.0095) ** 2)) * is_front_torso * 0.24
    spine_sh = np.exp(-((ax / 0.016) ** 2)) * smoothstep_np(pelvis_y - 0.08, pelvis_y + 0.02, py_map) * smoothstep_np(neck_y, neck_y - 0.06, py_map) * is_back_torso * (0.16 if female else 0.20)

    extra_sh = np.zeros((size, size), dtype=np.float32)
    extra_hi = np.zeros((size, size), dtype=np.float32)
    if not female:
        # Soft organic Greek-god shading: curved under-pec shadow + gentle sculpted oval ab domes (NO tic-tac-toe lines!)
        pec_y = chest_y + 0.142
        pec_arc = (pec_y - 0.054) + 0.016 * np.clip((ax - 0.09) / 0.09, 0.0, 1.0) ** 2
        under_pec = np.exp(-(((py_map - pec_arc) / 0.016) ** 2)) * smoothstep_np(0.016, 0.052, ax) * smoothstep_np(0.195, 0.130, ax) * is_front_torso * 0.18
        ab_top = chest_y + 0.036
        ab_caps = np.zeros((size, size), dtype=np.float32)
        ab_rims = np.zeros((size, size), dtype=np.float32)
        for k in range(3):
            ay = ab_top - k * 0.066
            d_oval = np.hypot((ax - 0.038) / 0.028, (py_map - ay) / 0.024)
            ab_caps += np.exp(-(d_oval ** 2)) * is_front_torso * 0.085
            ab_rims += np.exp(-(((d_oval - 1.15) / 0.42) ** 2)) * is_front_torso * 0.055
        v_cut = np.exp(-(((py_map - (pelvis_y - 0.012 + 0.48 * (ax - 0.065))) / 0.018) ** 2)) * smoothstep_np(0.048, 0.082, ax) * smoothstep_np(0.160, 0.115, ax) * is_front_torso * 0.11
        kn_y = float(body.joint("shin_l")[1])
        th_x = float(body.joint("thigh_l")[0])
        is_front_leg = (pz_map > 0.01) & (py_map > kn_y - 0.02) & (py_map < pelvis_y - 0.08)
        quad_sh = np.exp(-(((ax - (th_x + 0.044)) / 0.022) ** 2 + ((py_map - (kn_y + 0.16)) / 0.12) ** 2)) * is_front_leg * 0.12
        quad_hi = np.exp(-(((ax - th_x) / 0.036) ** 2 + ((py_map - (kn_y + 0.19)) / 0.12) ** 2)) * is_front_leg * 0.09
        extra_sh = np.clip(under_pec + ab_rims + v_cut + quad_sh, 0.0, 0.28)
        extra_hi = np.clip(ab_caps + quad_hi, 0.0, 0.16)

    body_sh = np.clip(clav_sh + cleave_sh + ab_line + oblique_sh + navel_sh + spine_sh + extra_sh, 0.0, 0.42)
    alb *= (1.0 - body_sh[..., None])
    alb = np.clip(alb + (clav_hi + bust_hi + extra_hi)[..., None] * np.array([0.14, 0.11, 0.09], dtype=np.float32), 0.0, 1.0)

    # Matte-satin painterly skin roughness (0.62-0.70 kills plastic mannequin gloss!) + glossy satin lower lip
    ao = np.clip(0.95 - 0.16 * clav_sh - 0.22 * cleave_sh - 0.14 * ab_line - 0.16 * shadow_m - 0.20 * navel_sh - 0.12 * jaw_sh - 0.16 * extra_sh, 0.50, 1.0)
    rough = np.clip(0.64 - 0.30 * lower_lip - 0.08 * nose_hi - 0.06 * cheek_hi + 0.04 * n_soft, 0.28, 0.74)
    metal = np.zeros((size, size), dtype=np.float32)
    h_sk = np.clip(0.50 + 0.012 * n_soft + 0.008 * n_pore - 0.16 * navel_sh - 0.10 * extra_sh + 0.12 * extra_hi, 0.0, 1.0)

    bc = np.clip(alb * 255.0, 0, 255).astype(np.uint8)
    nrm = _normal_from_height(h_sk, 1.5)
    orm = np.stack([np.clip(ao * 255.0, 0, 255), np.clip(rough * 255.0, 0, 255), np.clip(metal * 255.0, 0, 255)], axis=-1).astype(np.uint8)
    return make_pbr_material("hero_stylized_skin", bc, nrm, orm)


def snap_to_surface(tree, verts, normals, pt_eng, lift=0.004):
    """Projects a 3D engine-space point cleanly onto the sculpted body surface + lift along exact normal."""
    _, idx = tree.query(np.asarray(pt_eng, dtype=np.float32))
    p = verts[idx]
    n = normals[idx]
    return (p + n * lift).astype(np.float32), n.astype(np.float32)


def neck_surface(body, sculpted_v, y, az, lift=0.005):
    """Samples strictly the neck cylinder (excluding wide shoulders!) so chokers hug the neck with zero gaps."""
    nj = body.joint("neck")
    mask = (np.abs(sculpted_v[:, 0]) < 0.082) & (np.abs(sculpted_v[:, 1] - y) < 0.022)
    band = sculpted_v[mask]
    if len(band) < 6:
        band = sculpted_v[(np.abs(sculpted_v[:, 0]) < 0.095) & (np.abs(sculpted_v[:, 1] - y) < 0.045)]
    cz = float(0.5 * (band[:, 2].min() + band[:, 2].max())) if len(band) else float(nj[2])
    dx, dz = math.sin(az), math.cos(az)
    rx = band[:, 0]
    rz = band[:, 2] - cz
    ang = np.arctan2(rx, rz)
    diff = np.abs(np.arctan2(np.sin(ang - az), np.cos(ang - az)))
    k = min(8, len(band))
    nearest = np.argpartition(diff, k - 1)[:k]
    r = float(np.percentile(np.hypot(rx[nearest], rz[nearest]), 75))
    return np.array([dx * (r + lift), y, cz + dz * (r + lift)], dtype=np.float32), np.array([dx, 0.0, dz], dtype=np.float32)


def assign_coattail_weights(obj, body, y_belt, y_knee):
    """Smoothly binds split coat tails to pelvis + left/right thigh + shin so kneeling & running drape naturally."""
    for bn, _ in CANONICAL_BONES:
        if bn not in obj.vertex_groups:
            obj.vertex_groups.new(name=bn)
    pel_vg = obj.vertex_groups["pelvis"]
    tl_vg = obj.vertex_groups["thigh_l"]
    tr_vg = obj.vertex_groups["thigh_r"]
    sl_vg = obj.vertex_groups["shin_l"]
    sr_vg = obj.vertex_groups["shin_r"]
    for v in obj.data.vertices:
        p = from_bl(obj.matrix_world @ v.co)
        t_down = sstep_f(y_belt - 0.02, y_knee + 0.05, p[1])
        t_low = sstep_f(y_knee + 0.14, y_knee - 0.18, p[1])
        side_w = sstep_f(0.02, 0.11, abs(float(p[0])))
        w_leg = t_down * (0.28 + 0.58 * side_w)
        w_pel = max(0.12, 1.0 - w_leg)
        w_th = w_leg * (1.0 - 0.45 * t_low)
        w_sh = w_leg * (0.45 * t_low)
        tot = w_pel + w_th + w_sh
        pel_vg.add([v.index], w_pel / tot, "REPLACE")
        if p[0] >= 0.0:
            tl_vg.add([v.index], w_th / tot, "REPLACE")
            if w_sh > 1e-4:
                sl_vg.add([v.index], w_sh / tot, "REPLACE")
        else:
            tr_vg.add([v.index], w_th / tot, "REPLACE")
            if w_sh > 1e-4:
                sr_vg.add([v.index], w_sh / tot, "REPLACE")


# ---------------------------------------------------------------------------- Genuine Blender BMesh Modeling Builders

def create_mesh_object(name, bm, material, arm_obj, body, rigid_bone=None, solidify=0.0, bevel=0.0, subsurf=0):
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(material)

    if solidify > 0.0:
        m = obj.modifiers.new("Solidify", "SOLIDIFY")
        m.thickness = solidify
        m.offset = 1.0
        m.use_even_offset = True
    if bevel > 0.0:
        m = obj.modifiers.new("Bevel", "BEVEL")
        m.width = bevel
        m.segments = 2
        m.limit_method = "ANGLE"
        m.angle_limit = math.radians(32.0)
    if subsurf > 0:
        m = obj.modifiers.new("Subsurf", "SUBSURF")
        m.levels = subsurf
        m.render_levels = subsurf

    finalize_mesh_modifiers(obj)
    assign_weights_from_body(obj, body, rigid_bone=rigid_bone)
    parent_to_armature(obj, arm_obj)
    return obj


def build_uv_grid_bmesh(surf_fn, u_segs, v_segs, u_closed=False, uv_scale=(1.0, 1.0)):
    """Builds a clean quad bmesh grid with UVs in Blender Z-up space from a surface evaluator (engine Y-up)."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    nu = u_segs if u_closed else u_segs + 1
    nv = v_segs + 1
    grid = []
    for iv in range(nv):
        v = iv / v_segs
        row = []
        for iu in range(nu):
            u = iu / u_segs
            res = surf_fn(u, v)
            p = res[0] if (isinstance(res, tuple) and len(res) == 2) else res
            row.append(bm.verts.new(to_bl(p)))
        grid.append(row)
    bm.verts.ensure_lookup_table()
    for iv in range(v_segs):
        v0, v1 = iv / v_segs, (iv + 1) / v_segs
        for iu in range(u_segs):
            iu1 = (iu + 1) % nu if u_closed else iu + 1
            u0, u1 = iu / u_segs, (iu + 1) / u_segs
            try:
                f = bm.faces.new((grid[iv][iu], grid[iv][iu1], grid[iv + 1][iu1], grid[iv + 1][iu]))
                f.loops[0][uv_layer].uv = (u0 * uv_scale[0], v0 * uv_scale[1])
                f.loops[1][uv_layer].uv = (u1 * uv_scale[0], v0 * uv_scale[1])
                f.loops[2][uv_layer].uv = (u1 * uv_scale[0], v1 * uv_scale[1])
                f.loops[3][uv_layer].uv = (u0 * uv_scale[0], v1 * uv_scale[1])
            except ValueError:
                pass
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def add_trim_curve(name, pts_eng, radius, material, arm_obj, body, rigid_bone=None, closed=False, bevel_res=2):
    """Creates a real beveled 3D antique-gold trim molding via Blender Curve -> Mesh."""
    cdata = bpy.data.curves.new(name + "_crv", type="CURVE")
    cdata.dimensions = "3D"
    cdata.bevel_depth = radius
    cdata.bevel_resolution = bevel_res
    cdata.use_fill_caps = not closed
    sp = cdata.splines.new("POLY")
    sp.use_cyclic_u = closed
    sp.points.add(len(pts_eng) - 1)
    for i, p in enumerate(pts_eng):
        v = to_bl(p)
        sp.points[i].co = (v.x, v.y, v.z, 1.0)
    cobj = bpy.data.objects.new(name, cdata)
    bpy.context.collection.objects.link(cobj)
    bpy.context.view_layer.objects.active = cobj
    cobj.select_set(True)
    bpy.ops.object.convert(target="MESH")
    obj = bpy.context.active_object
    # Clean box/cylindrical UVs for metallic filigree texture
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for lp in f.loops:
            co = lp.vert.co
            lp[uv_layer].uv = ((co.x + co.y) * 8.0, co.z * 8.0)
    bm.to_mesh(obj.data)
    bm.free()
    obj.data.materials.append(material)
    obj.data.polygons.foreach_set("use_smooth", [True] * len(obj.data.polygons))
    obj.select_set(False)
    assign_weights_from_body(obj, body, rigid_bone=rigid_bone)
    parent_to_armature(obj, arm_obj)
    return obj


def _basis_from_normal_bl(n_bl):
    n = n_bl.normalized()
    ref = Vector((0.0, 0.0, 1.0)) if abs(n.z) < 0.9 else Vector((1.0, 0.0, 0.0))
    t = ref.cross(n).normalized()
    b = n.cross(t).normalized()
    return Matrix((
        (t.x, b.x, n.x, 0.0),
        (t.y, b.y, n.y, 0.0),
        (t.z, b.z, n.z, 0.0),
        (0.0, 0.0, 0.0, 1.0),
    ))


def add_3d_cog_medallion(bm, pos_eng, normal_eng, radius=0.032, depth=0.010, teeth=10):
    """Appends a real 3D toothed steampunk brass cogwheel medallion into bm."""
    p = to_bl(pos_eng)
    M = Matrix.Translation(p) @ _basis_from_normal_bl(to_bl_dir(normal_eng))
    uv_layer = bm.loops.layers.uv.verify()
    n_seg = teeth * 2
    r_in = radius * 0.78
    r_out = radius * 1.08
    r_hub = radius * 0.36
    ring_b, ring_t = [], []
    for k in range(n_seg):
        a = 2.0 * math.pi * k / n_seg
        r = r_out if (k % 2 == 0) else r_in
        ca, sa = math.cos(a), math.sin(a)
        ring_b.append(bm.verts.new(M @ Vector((r * ca, r * sa, 0.0))))
        ring_t.append(bm.verts.new(M @ Vector((r * ca, r * sa, depth))))
    ctr_t = bm.verts.new(M @ Vector((0.0, 0.0, depth * 1.35)))
    for k in range(n_seg):
        kn = (k + 1) % n_seg
        for verts in ((ring_b[k], ring_b[kn], ring_t[kn], ring_t[k]), (ring_t[k], ring_t[kn], ctr_t)):
            try:
                f = bm.faces.new(verts)
                for lp in f.loops:
                    lp[uv_layer].uv = (lp.vert.co.x * 10.0, lp.vert.co.z * 10.0)
            except ValueError:
                pass
    # Raised inner hub dome
    res = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=r_hub)
    for v in res["verts"]:
        v.co = M @ Vector((v.co.x, v.co.y, v.co.z * 0.55 + depth))


def add_3d_spike(bm, pos_eng, normal_eng, radius=0.008, height=0.028, sides=6):
    """Appends a crisp faceted Gothic armor spike / pyramid stud into bm."""
    p = to_bl(pos_eng)
    M = Matrix.Translation(p) @ _basis_from_normal_bl(to_bl_dir(normal_eng))
    uv_layer = bm.loops.layers.uv.verify()
    ring = [bm.verts.new(M @ Vector((radius * math.cos(2.0 * math.pi * k / sides), radius * math.sin(2.0 * math.pi * k / sides), 0.0))) for k in range(sides)]
    tip = bm.verts.new(M @ Vector((0.0, 0.0, height)))
    for k in range(sides):
        kn = (k + 1) % sides
        try:
            f = bm.faces.new((ring[k], ring[kn], tip))
            for lp in f.loops:
                lp[uv_layer].uv = (k / sides, 1.0 if lp.vert == tip else 0.0)
        except ValueError:
            pass


def add_3d_buckle(bm, pos_eng, normal_eng, width=0.026, height=0.022, thick=0.0045):
    """Appends a sculpted 3D rectangular metal strap buckle with center prong."""
    p = to_bl(pos_eng)
    M = Matrix.Translation(p) @ _basis_from_normal_bl(to_bl_dir(normal_eng))
    uv_layer = bm.loops.layers.uv.verify()
    hw, hh, bar = width * 0.5, height * 0.5, thick
    bars = [
        ((0.0, hh, bar * 0.5), (width, bar, bar)),
        ((0.0, -hh, bar * 0.5), (width, bar, bar)),
        ((hw, 0.0, bar * 0.5), (bar, height + bar, bar)),
        ((-hw, 0.0, bar * 0.5), (bar, height + bar, bar)),
        ((0.0, 0.0, bar * 0.6), (width * 0.85, bar * 0.7, bar * 0.7)),
    ]
    for (cx, cy, cz), (sx, sy, sz) in bars:
        res = bmesh.ops.create_cube(bm, size=1.0)
        for v in res["verts"]:
            v.co = M @ Vector((v.co.x * sx + cx, v.co.y * sy + cy, v.co.z * sz + cz))
        for f in set(f for v in res["verts"] for f in v.link_faces):
            for lp in f.loops:
                lp[uv_layer].uv = (lp.vert.co.x * 12.0, lp.vert.co.z * 12.0)


def add_3d_pouch(bm_leather, bm_gold, pos_eng, normal_eng, width=0.068, height=0.088, depth=0.036):
    """Appends a sculpted 3D steampunk leather belt pouch with beveled flap & brass clasp."""
    p = to_bl(pos_eng)
    M = Matrix.Translation(p) @ _basis_from_normal_bl(to_bl_dir(normal_eng))
    uv_l = bm_leather.loops.layers.uv.verify()
    # Main pouch body
    res = bmesh.ops.create_cube(bm_leather, size=1.0)
    for v in res["verts"]:
        v.co = M @ Vector((v.co.x * width, v.co.y * height, (v.co.z + 0.5) * depth))
    for f in set(f for v in res["verts"] for f in v.link_faces):
        for lp in f.loops:
            lp[uv_l].uv = ((lp.vert.co.x + lp.vert.co.y) * 6.0, lp.vert.co.z * 6.0)
    # Overlapping curved top flap
    res2 = bmesh.ops.create_cube(bm_leather, size=1.0)
    for v in res2["verts"]:
        v.co = M @ Vector((v.co.x * width * 1.08, v.co.y * height * 0.44 + height * 0.28, (v.co.z + 0.5) * depth * 1.15))
    for f in set(f for v in res2["verts"] for f in v.link_faces):
        for lp in f.loops:
            lp[uv_l].uv = ((lp.vert.co.x + lp.vert.co.y) * 6.0, lp.vert.co.z * 6.0)
    # Brass clasp stud on flap
    add_3d_spike(bm_gold, from_bl(M @ Vector((0.0, height * 0.14, depth * 1.15))), normal_eng, radius=0.008, height=0.008, sides=8)


def add_hair_ribbon_to_bm(bm, ctrl_pts_eng, width_fn, thick_fn, segs=14):
    """Appends a sculpted multi-faceted curved hair strand ribbon with root-to-tip UVs into bm."""
    uv_layer = bm.loops.layers.uv.verify()
    pts = [np.asarray(p, dtype=np.float32) for p in ctrl_pts_eng]
    n = len(pts)

    def eval_catmull(t):
        s = t * (n - 1)
        i = min(n - 2, max(0, int(s)))
        u = s - i
        p0 = pts[max(0, i - 1)]
        p1 = pts[i]
        p2 = pts[min(n - 1, i + 1)]
        p3 = pts[min(n - 1, i + 2)]
        u2, u3 = u * u, u * u * u
        return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u2 + (-p0 + 3 * p1 - 3 * p2 + p3) * u3)

    # 6-point diamond/lenticular cross-section for sculpted light-catching hair lock volume
    prof = [(-1.0, 0.0), (-0.45, 0.85), (0.0, 1.0), (0.45, 0.85), (1.0, 0.0), (0.0, -0.45)]
    rings = []
    for k in range(segs + 1):
        t = k / segs
        p = eval_catmull(t)
        p_n = eval_catmull(min(1.0, t + 0.02))
        p_p = eval_catmull(max(0.0, t - 0.02))
        tang = p_n - p_p
        tang /= max(float(np.linalg.norm(tang)), 1e-6)
        up_ref = np.array([0.0, 0.0, 1.0], dtype=np.float32) if abs(tang[2]) < 0.85 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
        side = np.cross(tang, up_ref)
        side /= max(float(np.linalg.norm(side)), 1e-6)
        out = np.cross(side, tang)
        out /= max(float(np.linalg.norm(out)), 1e-6)
        w = width_fn(t)
        th = thick_fn(t)
        ring = [bm.verts.new(to_bl(p + side * (px * w) + out * (py * th))) for px, py in prof]
        rings.append((t, ring))

    m = len(prof)
    for k in range(segs):
        t0, r0 = rings[k]
        t1, r1 = rings[k + 1]
        for j in range(m):
            jn = (j + 1) % m
            try:
                f = bm.faces.new((r0[j], r0[jn], r1[jn], r1[j]))
                f.loops[0][uv_layer].uv = (j / m, t0)
                f.loops[1][uv_layer].uv = ((j + 1) / m, t0)
                f.loops[2][uv_layer].uv = ((j + 1) / m, t1)
                f.loops[3][uv_layer].uv = (j / m, t1)
            except ValueError:
                pass


def recess_covered_extremities(body, sculpted_v, sculpted_n, recess_hands=True, recess_feet=True):
    """Subtly recesses hidden bare-skin vertices inside gloves/boots so zero skin ever clips through armor."""
    v = sculpted_v.copy()
    if recess_feet:
        for ft in ("foot_l", "foot_r"):
            f_id = body.bone_idx[ft]
            fw = np.where(body.j_idx == f_id, body.j_w, 0.0).sum(axis=1)
            m = fw > 0.25
            v[m] -= sculpted_n[m] * (0.008 * np.clip((fw[m] - 0.25) / 0.50, 0.0, 1.0)[:, None])
    if recess_hands:
        for hd in ("hand_l", "hand_r"):
            h_id = body.bone_idx[hd]
            hw = np.where(body.j_idx == h_id, body.j_w, 0.0).sum(axis=1)
            m = hw > 0.25
            v[m] -= sculpted_n[m] * (0.004 * np.clip((hw[m] - 0.25) / 0.50, 0.0, 1.0)[:, None])
    return v


def build_sculpted_armored_boot(prefix, body, side, s, mats, arm_obj, heeled=True, heavy=False):
    """Sculpts a genuine Gothic armored sabaton/heeled boot enclosing the foot cleanly (ZERO bare toe outlines!)."""
    ft = f"foot_{side}"
    sh = f"shin_{side}"
    f_id = body.bone_idx[ft]
    fv_mask = (np.where(body.j_idx == f_id, body.j_w, 0.0).sum(axis=1) > 0.18) & ((body.v[:, 0] * s) > 0.01)
    fv = body.v[fv_mask]
    ft_j = body.joint(ft)

    cx = float(np.median(fv[:, 0]))
    hw = max(0.048, 0.5 * float(fv[:, 0].max() - fv[:, 0].min()) + (0.016 if heavy else 0.008))
    y_floor = float(fv[:, 1].min())
    y_ankle = float(ft_j[1]) + 0.025
    z_back = float(fv[:, 2].min()) - (0.018 if heavy else 0.012)
    z_front = float(fv[:, 2].max()) + (0.030 if heavy else 0.022)
    L = z_front - z_back

    # 1. Sculpted streamlined Gothic boot upper shell (pointed almond armored toe, high sculpted instep, snug heel!)
    def boot_fn(u, v):
        # v=0 back heel -> v=1 pointed armored toe tip; u wraps around cross-section (0=bottom sole, 0.5=top instep ridge)
        ang = 2.0 * math.pi * u
        sa, ca = math.sin(ang), math.cos(ang)  # ca=-1 sole bottom, ca=+1 top instep ridge
        z = z_back + L * v
        # Sleek width profile: snug heel -> full ball of foot -> Gothic pointed toe tip!
        w_prof = 0.66 + 0.44 * math.sin(math.pi * min(1.0, v / 0.82)) * (1.0 - 0.15 * v)
        if v > 0.72:
            t_tip = (v - 0.72) / 0.28
            w_prof *= max(0.12, math.cos(t_tip * math.pi * 0.47) ** 0.85)
        w = hw * w_prof
        # Height profile: rises to ankle at back, slopes gracefully down over instep to low pointed toe box!
        h_top = (y_ankle - y_floor) * ((1.0 - v) ** 1.45) + (0.062 if heavy else 0.046) * (1.0 - 0.70 * (v ** 1.8))
        if v > 0.82:
            h_top *= max(0.16, 1.0 - ((v - 0.82) / 0.18) ** 1.3 * 0.78)
        # Heel arch cutout on sole when heeled=True
        sole_lift = (0.022 * math.sin(math.pi * max(0.0, min(1.0, (v - 0.24) / 0.42))) if heeled else 0.002)
        y_bot = y_floor + sole_lift
        # Crisp Gothic dorsal ridge along top of instep
        ridge = (0.012 if heavy else 0.008) * (max(0.0, ca) ** 3.0) * math.sin(math.pi * v)
        if ca >= 0.0:
            y = y_bot + (y_floor + h_top - y_bot) * (0.28 + 0.72 * (ca ** 0.75)) + ridge
        else:
            y = y_bot + (y_floor + h_top - y_bot) * 0.28 * (1.0 + ca)
        x = cx + w * sa
        return np.array([x, y, z], dtype=np.float32), np.array([sa, ca, 0.2], dtype=np.float32)

    bm_boot = build_uv_grid_bmesh(boot_fn, 24, 16, u_closed=True, uv_scale=(1.6, 1.4))
    # Watertight cap on both heel and pointed toe tip
    open_edges = [e for e in bm_boot.edges if len(e.link_faces) == 1]
    if open_edges:
        bmesh.ops.holes_fill(bm_boot, edges=open_edges, sides=0)
    bmesh.ops.recalc_face_normals(bm_boot, faces=bm_boot.faces)
    create_mesh_object(f"{prefix}_Sabaton_{side}", bm_boot, mats["burnished_bronze"], arm_obj, body, rigid_bone=ft, bevel=0.0016)

    # 2. Sculpted Sole + Combat Heel Block (sleek heeled arch for female, heavy armored sole for tank!)
    sole_bm = bmesh.new()
    uv_s = sole_bm.loops.layers.uv.new("UVMap")
    # Heel block
    heel_h = 0.048 if heeled else 0.024
    heel_w = hw * (0.85 if heeled else 1.30)
    heel_d = 0.042 if heeled else 0.072
    res_h = bmesh.ops.create_cube(sole_bm, size=1.0)
    for vert in res_h["verts"]:
        vert.co = to_bl((cx + vert.co.x * heel_w, y_floor + heel_h * 0.5 + vert.co.z * heel_h, z_back + heel_d * 0.5 + 0.010 + vert.co.y * heel_d))
    # Front sole platform
    res_f = bmesh.ops.create_cube(sole_bm, size=1.0)
    for vert in res_f["verts"]:
        vert.co = to_bl((cx + vert.co.x * (hw * 1.45), y_floor + 0.009 + vert.co.z * 0.018, z_back + L * 0.72 + vert.co.y * (L * 0.44)))
    for f in sole_bm.faces:
        for lp in f.loops:
            lp[uv_s].uv = (lp.vert.co.x * 6.0, lp.vert.co.y * 6.0)
    create_mesh_object(f"{prefix}_BootSole_{side}", sole_bm, mats["harness_leather"], arm_obj, body, rigid_bone=ft, bevel=0.002)

    # 3. Gleaming Antique-Gold Gothic Instep Lame Bands & Central Toe Keel!
    add_trim_curve(f"{prefix}_SabatonKeel_{side}", [boot_fn(0.0, 0.14 + 0.82 * k / 12.0)[0] + np.array([0.0, 0.004, 0.0], dtype=np.float32) for k in range(13)],
                   0.0048 if heavy else 0.0038, mats["antique_gold"], arm_obj, body, rigid_bone=ft)
    for v_lame in (0.36, 0.58, 0.78):
        pts_l = [boot_fn(-0.24 + 0.48 * k / 12.0, v_lame)[0] + np.array([0.0, 0.004, 0.0], dtype=np.float32) for k in range(13)]
        add_trim_curve(f"{prefix}_SabatonLame{v_lame:.2f}_{side}", pts_l, 0.0046 if heavy else 0.0034, mats["antique_gold"], arm_obj, body, rigid_bone=ft)


def save_and_export_hero(blend_path, glb_path):
    """Saves editable .blend and exports native Blender skinned PBR .glb (Y-up, embedded PNG textures)."""
    os.makedirs(os.path.dirname(os.path.abspath(blend_path)), exist_ok=True)
    os.makedirs(os.path.dirname(os.path.abspath(glb_path)), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(blend_path))
    bpy.ops.export_scene.gltf(
        filepath=os.path.abspath(glb_path),
        export_format="GLB",
        export_yup=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_image_format="AUTO",
        export_skins=True,
        export_all_influences=False,
        export_apply=False,
        export_animations=False,
    )
    sz = os.path.getsize(glb_path) // 1024
    tris = sum(len(o.data.polygons) * 2 for o in bpy.data.objects if o.type == "MESH")
    print(f"[DEEP HERO] Saved {blend_path} + exported {glb_path} (~{tris} tris, {sz} KB)")

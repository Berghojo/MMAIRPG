"""Exports a garment modelled with mm_garment as a skinned glb for the client's glb/PBR path: fitted to the client
body (assets/models/bodies/human_{m,f}.glb, through the reference glb_reference.py writes), skinned with the blended
weights of the nearest body vertices of the bones each piece binds to, unwrapped by arc length round the bone it
follows so the tiling fabric sets lie straight (one repeat per TILE_METRES), vertex AO in COLOR_0 green, written by
tools/blender/mm_gltf.py.

Fabric sets: plain canvas, twill and leather without the hem bands and stitch rows the generic armour sets paint
into every repeat, so a coat tiled across a metre stays one cloth, and a plain brass trim. Dye mask channels follow
items.cpp pieceChannels: 0 the garment's main material, 1 trim, 2 the second cloth, 3 leather."""
import math
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

import bpy
import mathutils
from mathutils.bvhtree import BVHTree

import mm_gltf

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
SKIN = 4
SOFTNESS = 0.01
TEXTURE = 256
SLOT_KIND = {"CLOTH": "cloth", "CLOTH2": "cloth2", "LEATHER": "leather", "STRAP": "leather", "TRIM": "trim",
             "ACCENT": "trim", "METAL": "plate", "PRIMARY": "plate"}
TORSO_BONES = ("pelvis", "spine", "chest", "neck", "head", "shoulder_l", "shoulder_r")
LIMB_CHILD = {"upperarm": "forearm", "forearm": "hand", "hand": None, "thigh": "shin", "shin": "foot", "foot": None}
LIMB_PARENT = {"hand": "forearm", "foot": "shin"}
FABRIC = {"cloth": ("canvas", 0.25, (0.0, 0.82)), "cloth2": ("twill", 0.2, (0.0, 0.74)),
          "leather": ("leather", 0.35, (0.0, 0.52)), "trim": ("brass", 0.3, (1.0, 0.42))}
BODY = {"scalp": 1, "torso": 2, "upper_arms": 4, "forearms": 8, "hands": 16, "thighs": 32, "shins": 64, "feet": 128}
DYE_CHANNEL = {"trim": 1, "cloth": 2, "cloth2": 2, "leather": 3}
TOWN = {"cloth": (128, 116, 98), "cloth2": (64, 60, 56), "leather": (84, 58, 40), "plate": (84, 78, 70),
        "trim": (176, 142, 88), "glow": (90, 195, 255)}

mm_gltf.PALETTES.setdefault("town", TOWN)
for _kind, (_name, _tile, _surface) in FABRIC.items():
    mm_gltf.TILE_METRES[_kind] = _tile
    mm_gltf.KIND_SURFACE[_kind] = _surface
    mm_gltf.KINDS[_kind] = _kind


def body_glb(gender):
    return os.path.join(ROOT, "assets", "models", "bodies", f"human_{gender}.glb")


def periodic_noise(rng, size, cutoff, power=1.5):
    """Tileable noise: random spectrum below `cutoff` cycles per tile, falling off with `power`, unit variance."""
    k = np.fft.fftfreq(size) * size
    radius = np.sqrt(k[:, None] ** 2 + k[None, :] ** 2)
    spectrum = rng.standard_normal((size, size)) + 1j * rng.standard_normal((size, size))
    spectrum *= np.where((radius > 0) & (radius <= cutoff), 1.0 / np.maximum(radius, 1.0) ** power, 0.0)
    field = np.real(np.fft.ifft2(spectrum))
    return field / max(field.std(), 1e-9)


def periodic_normal(h, strength):
    gx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5
    gy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5
    n = np.stack([-gx * strength, -gy * strength, np.ones_like(h)], axis=-1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    rgba = np.full(h.shape + (4,), 255.0)
    rgba[..., :3] = (n * 0.5 + 0.5) * 255.0
    return rgba


def fabric_maps(kind, base, channel, size=TEXTURE, seed=7):
    """(base colour, height, ambient, roughness, dye) arrays of one fabric repeat, dyed through mask `channel`."""
    rng = np.random.default_rng(seed + sum(map(ord, kind)))
    y, x = np.mgrid[0:size, 0:size] / float(size)
    mottle = periodic_noise(rng, size, 6, 1.2)
    slub = periodic_noise(rng, size, 40, 0.8)
    if kind == "canvas":
        threads = 64
        warp = 0.5 + 0.5 * np.cos(2 * math.pi * threads * x)
        weft = 0.5 + 0.5 * np.cos(2 * math.pi * threads * y)
        over = (np.floor(threads * x) + np.floor(threads * y)) % 2
        h = np.where(over > 0, warp, weft) * 0.8 + slub * 0.08
        shade = 0.94 + 0.05 * h + 0.05 * mottle
        rough = 0.85 - 0.06 * h
    elif kind == "twill":
        threads = 64
        diagonal = (threads * (x + y)) % 1.0
        ridge = 0.5 + 0.5 * np.cos(2 * math.pi * diagonal)
        weft = 0.5 + 0.5 * np.cos(2 * math.pi * threads * y)
        h = ridge * 0.75 + weft * 0.2 + slub * 0.06
        shade = 0.9 + 0.09 * ridge + 0.05 * mottle
        rough = 0.78 - 0.08 * ridge
    elif kind == "brass":
        brushed = periodic_noise(rng, size, 60, 0.3)
        h = mottle * 0.3 + brushed * 0.05
        shade = 0.95 + 0.06 * mottle + 0.02 * brushed
        rough = 0.42 + 0.1 * mottle
    else:
        pores = periodic_noise(rng, size, 90, 0.4)
        creases = np.abs(periodic_noise(rng, size, 14, 1.4))
        crease = np.clip(1.0 - creases * 2.2, 0.0, 1.0) ** 3
        h = pores * 0.12 - crease * 0.9 + mottle * 0.25
        shade = 0.93 + 0.06 * mottle - 0.12 * crease
        rough = 0.5 + 0.08 * mottle + 0.15 * crease
    colour = np.clip(np.array(base, float)[None, None, :] * shade[..., None], 0, 255)
    ambient = np.clip(1.0 - 0.25 * (h.max() - h) / max(np.ptp(h), 1e-9), 0.7, 1.0)
    dye = np.zeros((size, size, 4))
    dye[..., channel] = 255.0
    return colour, h, ambient, rough, dye


def fabric_set(cls, kind, main):
    """A glb material set (bc, nm, orm, em, dye as PNG bytes) for one fabric in the class palette; `main` is the kind
    the item's own colour dyes."""
    palette = mm_gltf.PALETTES[cls]
    base = palette.get(kind, palette["cloth"])
    channel = 0 if kind == main else DYE_CHANNEL[kind]
    colour, h, ambient, rough, dye = fabric_maps(FABRIC[kind][0], base, channel)
    bc = np.full(h.shape + (4,), 255.0)
    bc[..., :3] = colour
    orm = np.full(h.shape + (4,), 255.0)
    orm[..., 0] = ambient * 255.0
    orm[..., 1] = np.clip(rough, 0.04, 1.0) * 255.0
    orm[..., 2] = 255.0 if kind == "trim" else 0.0
    strength = {"leather": 1.6, "trim": 0.8}.get(kind, 1.2)
    return {"bc": mm_gltf.png_bytes(bc), "nm": mm_gltf.png_bytes(periodic_normal(h * 6.0, strength)),
            "orm": mm_gltf.png_bytes(orm), "em": None, "dye": mm_gltf.png_bytes(dye)}


def install_fabrics(cls, main):
    for kind in FABRIC:
        mm_gltf._sets[(cls, kind)] = fabric_set(cls, kind, main)


def object_triangles(obj):
    """Positions (V x 3), corner triangles (T x 3 vertex indices) and corner normals (T x 3 x 3) of a mesh object."""
    mesh = obj.data
    mesh.calc_loop_triangles()
    count = len(mesh.loop_triangles)
    co = np.zeros(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", co)
    verts = np.zeros(count * 3, dtype=np.int32)
    loops = np.zeros(count * 3, dtype=np.int32)
    mesh.loop_triangles.foreach_get("vertices", verts)
    mesh.loop_triangles.foreach_get("loops", loops)
    normals = np.zeros(len(mesh.loops) * 3)
    mesh.corner_normals.foreach_get("vector", normals)
    normals = normals.reshape(-1, 3)
    return co.reshape(-1, 3), verts.reshape(-1, 3), normals[loops].reshape(-1, 3, 3)


class Skinner:
    """Glb skin weights for garment vertices from the reference body's weights."""

    def __init__(self, ref):
        self.ref = ref
        self.joints = len(ref.bone_names)

    def weights(self, obj, points):
        region = tuple(obj["mm_region"].split(","))
        region_y = tuple(obj["mm_region_y"]) if "mm_region_y" in obj else None
        tree, indices = self.ref.tree(region, region_y)
        dense = np.zeros((len(points), self.joints))
        nearest = np.zeros(len(points), int)
        for i, p in enumerate(points):
            found = tree.find_n(p, SKIN)
            welded = [indices[k] for _, k, _ in found]
            share = np.array([1.0 / (d + SOFTNESS) ** 2 for _, _, d in found])
            share /= share.sum()
            for s, k in zip(share, welded):
                np.add.at(dense[i], self.ref.skin_index[k], s * self.ref.skin_weight[k])
            nearest[i] = welded[0]
        if "mm_anchor" in obj:
            curve = np.array(obj["mm_anchor_curve"], float).reshape(-1, 2)
            order = np.argsort(curve[:, 0])
            anchor = np.clip(np.interp(points[:, 1], curve[order, 0], curve[order, 1]), 0.0, 1.0)
            dense *= (1.0 - anchor)[:, None]
            dense[:, self.ref.bone_index(obj["mm_anchor"])] += anchor
        order = np.argsort(-dense, axis=1, kind="stable")[:, :4]
        top = np.take_along_axis(dense, order, axis=1)
        top /= np.maximum(top.sum(axis=1, keepdims=True), 1e-9)
        return order, top, nearest


class Unwrap:
    """Arc-length cylinder unwrap round the bone a triangle follows: torso pieces round the vertical through the
    body's centre with the seam at the back, limb pieces round the limb's bone axis."""

    def __init__(self, ref):
        self.axes = {}
        for name in ref.bone_names:
            base = name[:-2] if name.endswith(("_l", "_r")) else name
            if name in TORSO_BONES or base not in LIMB_CHILD:
                origin = np.zeros(3)
                axis = np.array([0.0, -1.0, 0.0])
            else:
                side = name[-2:]
                head = LIMB_PARENT.get(base, base)
                origin = ref.joint(head + side)
                axis = ref.joint(LIMB_CHILD[head] + side) - origin
                axis /= np.linalg.norm(axis)
            forward = np.array([0.0, 0.0, 1.0]) - axis * axis[2]
            forward /= np.linalg.norm(forward)
            self.axes[name] = (origin, axis, forward, np.cross(axis, forward))

    def triangle(self, bone, corners, tile):
        origin, axis, forward, side = self.axes[bone]
        rel = corners - origin
        along = rel @ axis
        radial = rel - along[:, None] * axis
        angle = np.arctan2(radial @ side, radial @ forward)
        if angle.max() - angle.min() > math.pi:
            angle = np.where(angle < 0, angle + 2 * math.pi, angle)
        radius = np.maximum(np.linalg.norm(radial, axis=1), 0.02)
        return np.stack([angle * radius / tile, along / tile], axis=1)


def collect(garment, lod=0):
    """Per material kind: (position, normal, uv, joints, weights) of every triangle corner in the LOD."""
    ref = garment.ref
    skinner, unwrap = Skinner(ref), Unwrap(ref)
    kinds = {}
    for obj in sorted(bpy.data.collections[f"LOD{lod}"].objects, key=lambda o: o.name):
        if obj.type != "MESH" or obj.hide_render:
            continue
        kind = SLOT_KIND[obj["mm_slot"]]
        tile = mm_gltf.TILE_METRES[kind]
        co, tris, normals = object_triangles(obj)
        joints, weights, nearest = skinner.weights(obj, co)
        out = kinds.setdefault(kind, [])
        for t, corners in enumerate(tris):
            names, counts = np.unique(ref.dominant[nearest[corners]], return_counts=True)
            uv = unwrap.triangle(names[np.argmax(counts)], co[corners], tile)
            for c, v in enumerate(corners):
                out.append((co[v], normals[t, c], uv[c], joints[v], weights[v]))
    return kinds


def primitives(body, kinds):
    """mm_gltf primitives with shared vertices and baked vertex AO against the garment itself and the body."""
    every = [c[0] for k in sorted(kinds) for c in kinds[k]]
    tree = BVHTree.FromPolygons([mathutils.Vector(p) for p in every], [(i, i + 1, i + 2) for i in range(0, len(every), 3)])
    body_tree = body.bvh(mm_gltf.BONES)
    directions = mm_gltf.fibonacci_hemisphere(mm_gltf.AO_RAYS)
    prims = []
    for kind in sorted(kinds):
        cache, prim = {}, {"kind": kind, "pos": [], "nrm": [], "uv": [], "col": [], "jnt": [], "wgt": [], "idx": []}
        for p, n, uv, j, w in kinds[kind]:
            n = n / max(np.linalg.norm(n), 1e-9)
            key = tuple(np.round(p, 6)) + tuple(np.round(n, 3)) + tuple(np.round(uv, 4))
            if key not in cache:
                cache[key] = len(prim["pos"])
                occlusion = mm_gltf.ambient(mathutils.Vector(p), mathutils.Vector(n), tree, body_tree, directions)
                prim["pos"].append(tuple(float(x) for x in p))
                prim["nrm"].append(tuple(float(x) for x in n))
                prim["uv"].append(tuple(float(x) for x in uv))
                prim["col"].append((1.0, occlusion, 1.0, 1.0))
                prim["jnt"].append(tuple(int(x) for x in j))
                prim["wgt"].append(tuple(float(x) for x in w))
            prim["idx"].append(cache[key])
        prims.append(prim)
    return prims


def export_glb(garment, path, cls, hide_mask=(), main="cloth", lod=0):
    """Writes LOD `lod` of the garment as a skinned glb hiding the body regions `hide_mask` (names of BODY, the bits
    of custom_character.hpp BodyRegionBits); returns its triangle count."""
    install_fabrics(cls, main)
    body = mm_gltf.GlbBody(body_glb(garment.gender))
    prims = primitives(body, collect(garment, lod))
    mm_gltf.write_glb(path, body, prims, cls, sum(BODY[r] for r in hide_mask))
    count = sum(len(p["idx"]) // 3 for p in prims)
    print(f"{path}: {count} triangles, kinds {[p['kind'] for p in prims]}")
    return count


GLB_LOD = {"ratio": 0.3, "rows": 18, "cols": 14, "ring": 32, "collar": (4, 12)}
OUT = os.path.join(ROOT, "assets", "models", "outfits")


def export_both(slug, cls, hide_mask, make, main="cloth", out_dir=OUT):
    """Models the garment on both client bodies (make(garment, fit_key, lods)) and writes <slug>_{m,f}.glb."""
    from mm_garment import Garment, glb_reference_path
    counts = {}
    for gender in ("m", "f"):
        g = Garment(slug, gender, 1, glb_reference_path(gender))
        make(g, f"glb_{gender}", [GLB_LOD])
        counts[gender] = export_glb(g, os.path.join(out_dir, f"{slug}_{gender}.glb"), cls, hide_mask, main)
    return counts

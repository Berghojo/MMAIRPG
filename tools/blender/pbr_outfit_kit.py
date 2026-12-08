"""UV-mapped PBR outfit/armour builder + procedural dark-baroque PBR texture baker + binary .glb exporter.

Builds form-fitted, cohesive, UV-mapped skinned .glb outfits directly against the engine's re-sculpted
reference bodies (`build/outfit_reference/body_{m,f}.obj`), baking crisp 1024px BaseColor, Normal,
ORM (AO/Roughness/Metallic), and Emissive textures directly into the .glb for Renderer::pbrItems.
"""
import io
import json
import math
import os
import struct

import numpy as np
from PIL import Image
from scipy.spatial import cKDTree

CANONICAL_BONES = [
    "pelvis", "spine", "chest", "neck", "head",
    "shoulder_l", "upperarm_l", "forearm_l", "hand_l",
    "thigh_l", "shin_l", "foot_l",
    "shoulder_r", "upperarm_r", "forearm_r", "hand_r",
    "thigh_r", "shin_r", "foot_r",
]


def smoothstep(e0, e1, x):
    denom = e1 - e0
    if abs(denom) < 1e-8:
        return np.where(x >= e1, 1.0, 0.0).astype(np.float32)
    t = np.clip((x - e0) / denom, 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def sstep_f(e0, e1, x):
    denom = e1 - e0
    if abs(denom) < 1e-8:
        return 1.0 if x >= e1 else 0.0
    t = max(0.0, min(1.0, (x - e0) / denom))
    return t * t * (3.0 - 2.0 * t)


class RefBody:
    """Reference MakeHuman bind-pose body + skeleton + skin weights for form-fitting outfits."""

    def __init__(self, obj_path):
        verts, faces = [], []
        for line in open(obj_path):
            if line.startswith("v "):
                verts.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("f "):
                faces.append([int(tok.split("/")[0]) - 1 for tok in line.split()[1:4]])
        self.v = np.asarray(verts, dtype=np.float32)
        self.f = np.asarray(faces, dtype=np.int32)
        a, b, c = self.v[self.f[:, 0]], self.v[self.f[:, 1]], self.v[self.f[:, 2]]
        fn = np.cross(b - a, c - a)
        vn = np.zeros_like(self.v)
        for k in range(3):
            np.add.at(vn, self.f[:, k], fn)
        self.n = vn / np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-8)

        self.bones = {}
        self.bone_idx = {}
        for line in open(obj_path + ".bones"):
            parts = line.split()
            idx = int(parts[1])
            pos = np.array([float(x) for x in parts[2:5]], dtype=np.float32)
            self.bones[parts[0]] = pos
            self.bone_idx[parts[0]] = idx

        wraw = np.loadtxt(obj_path + ".weights", dtype=np.float32)
        self.j_idx = wraw[:, 0::2].astype(np.uint8)
        self.j_w = wraw[:, 1::2]
        ws = np.maximum(self.j_w.sum(axis=1, keepdims=True), 1e-6)
        self.j_w /= ws
        self.tree = cKDTree(self.v)

        # Build torso radial lookup table (y bands -> front/back/side surface)
        self._build_torso_slices()

    def joint(self, name):
        return self.bones[name].copy()

    def _build_torso_slices(self):
        torso_ids = [self.bone_idx[n] for n in ("pelvis", "spine", "chest", "neck", "shoulder_l", "shoulder_r")]
        tmask = np.isin(self.j_idx[:, 0], torso_ids)
        arm_x_lim = abs(float(self.bones["upperarm_l"][0])) * 0.86
        tmask &= (np.abs(self.v[:, 0]) < arm_x_lim)
        tv = self.v[tmask]
        self.torso_y0 = float(self.bones["pelvis"][1] - 0.14)
        self.torso_y1 = float(self.bones["neck"][1] + 0.02)
        self.torso_v = tv
        ys = np.linspace(self.torso_y0, self.torso_y1, 48)
        czs = []
        for y in ys:
            band = tv[np.abs(tv[:, 1] - y) < 0.025]
            czs.append(float(0.5 * (band[:, 2].min() + band[:, 2].max())) if len(band) else float(self.bones["spine"][2]))
        self._slice_y = ys
        self._slice_cz = np.asarray(czs, dtype=np.float32)

    def torso_center_z(self, y):
        return float(np.interp(y, self._slice_y, self._slice_cz))

    def project_surface(self, pt, lift=0.005):
        """Snaps an arbitrary 3D point onto the nearest reference body skin surface + lift along outward normal."""
        q = np.asarray(pt, dtype=np.float32)
        _, idxs = self.tree.query(q, k=6)
        p_surf = self.v[idxs].mean(axis=0)
        n_surf = self.n[idxs].mean(axis=0)
        n_surf = n_surf / max(float(np.linalg.norm(n_surf)), 1e-6)
        return (p_surf + n_surf * lift).astype(np.float32), n_surf.astype(np.float32)

    def torso_surface(self, y, az, lift=0.008):
        """Returns (point, normal) on the torso skin at height y and angle az (0 = front +Z, pi/2 = left +X)."""
        cz = self.torso_center_z(y)
        dx, dz = math.sin(az), math.cos(az)
        # Cast ray outward from torso centerline through nearby torso vertices
        band = self.torso_v[np.abs(self.torso_v[:, 1] - y) < 0.022]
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
        # Use weighted upper envelope so we hug bust/pectorals cleanly without sinking
        r = float(np.sum(r_vals * w) / np.sum(w))
        r_max = float(np.percentile(r_vals, 85))
        r = 0.55 * r + 0.45 * r_max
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
        """Returns (point, normal) on a limb (thigh, shin, upperarm, forearm) at fraction t in [0..1], angle az."""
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
        r = 0.50 * float(np.sum(r_vals * w) / np.sum(w)) + 0.50 * float(np.percentile(r_vals, 85))
        dir_n = ax * math.sin(az) + az_v * math.cos(az)
        p = a + ay * target + dir_n * (r + lift)
        return p.astype(np.float32), dir_n.astype(np.float32)

    def transfer_weights(self, verts, rigid_bone=None, smooth_k=6):
        n = len(verts)
        if rigid_bone is not None:
            bi = self.bone_idx[rigid_bone]
            ji = np.zeros((n, 4), dtype=np.uint8)
            jw = np.zeros((n, 4), dtype=np.float32)
            ji[:, 0] = bi
            jw[:, 0] = 1.0
            return ji, jw
        dists, idxs = self.tree.query(verts, k=smooth_k)
        if smooth_k == 1:
            return self.j_idx[idxs].copy(), self.j_w[idxs].copy()
        inv = 1.0 / np.maximum(dists, 1e-4)
        inv /= inv.sum(axis=1, keepdims=True)
        ji = np.zeros((n, 4), dtype=np.uint8)
        jw = np.zeros((n, 4), dtype=np.float32)
        for vi in range(n):
            acc = {}
            for ki in range(smooth_k):
                wk = float(inv[vi, ki])
                bi_row = self.j_idx[idxs[vi, ki]]
                bw_row = self.j_w[idxs[vi, ki]]
                for c in range(4):
                    if bw_row[c] > 1e-4:
                        b = int(bi_row[c])
                        acc[b] = acc.get(b, 0.0) + wk * float(bw_row[c])
            top = sorted(acc.items(), key=lambda x: -x[1])[:4]
            tot = sum(v for _, v in top)
            for c, (b, v) in enumerate(top):
                ji[vi, c] = b
                jw[vi, c] = v / max(tot, 1e-6)
        return ji, jw


# ---------------------------------------------------------------------------- Procedural Dark-Baroque PBR Textures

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


def _normal_from_height(h, strength=6.0):
    dx = np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)
    dy = np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)
    nx = -dx * strength
    ny = dy * strength
    nz = np.ones_like(h)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz + 1e-8)
    rgb = np.stack([nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5], axis=-1)
    return np.clip(rgb * 255.0, 0, 255).astype(np.uint8)


def _png_bytes(arr, mode="RGB"):
    buf = io.BytesIO()
    Image.fromarray(arr, mode=mode).save(buf, format="PNG", compress_level=6)
    return buf.getvalue()


def make_baroque_material_pack(kind, size=1024):
    """Generates rich 1024px seamless dark-baroque PBR texture PNGs: (base_png, normal_png, orm_png, emissive_png_or_None, factors)."""
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    n1 = _fbm(size, octaves=5, base=4, seed=17 + hash(kind) % 97)
    n2 = _fbm(size, octaves=5, base=16, seed=53 + hash(kind) % 97)
    n3 = _fbm(size, octaves=4, base=32, seed=89 + hash(kind) % 97)

    # Seamless periodic Baroque Ogee + Acanthus S-Scroll Damask (tiles 4x4 cleanly across [0,1])
    u4 = xx * 4.0 * 2.0 * math.pi
    v4 = yy * 4.0 * 2.0 * math.pi
    wx = u4 + 0.72 * np.sin(v4) + 0.28 * np.sin(2.0 * v4 - u4)
    wy = v4 + 0.72 * np.sin(u4) - 0.28 * np.sin(2.0 * u4 + v4)
    ogee = 0.5 + 0.5 * np.cos(wx) * np.cos(wy)
    acanthus_vine = np.exp(-((np.sin(wx * 0.5 + 0.65 * np.cos(wy)) * np.cos(wy * 0.5 - 0.65 * np.sin(wx))) / 0.16) ** 2)
    fleur = np.clip(np.cos(u4) * np.cos(v4), 0.0, 1.0) ** 2.2
    rosette = smoothstep(0.45, 0.85, np.clip(0.5 + 0.5 * np.cos(u4 * 2.0) * np.cos(v4 * 2.0), 0.0, 1.0)) * fleur
    scroll = np.clip(0.55 * acanthus_vine + 0.35 * smoothstep(0.58, 0.84, ogee) + 0.30 * rosette, 0.0, 1.0)
    scroll_edge = np.exp(-((scroll - 0.52) / 0.09) ** 2)

    # Fine periodic filigree vine for metal trim & engraved armor plates
    u8 = xx * 8.0 * 2.0 * math.pi
    v8 = yy * 8.0 * 2.0 * math.pi
    fine_scroll = np.clip(0.5 + 0.5 * np.cos(u8 + 1.15 * np.sin(v8)) * np.cos(v8 - 1.15 * np.sin(u8)), 0.0, 1.0)
    fine_filigree = smoothstep(0.66, 0.86, fine_scroll)

    # Periodic leather panel seams + saddle stitching (2 panels per tile, seamless)
    su = np.abs(np.sin(xx * 2.0 * math.pi))
    seam_groove = np.exp(-((su) / 0.018) ** 2)
    stitch_line = np.exp(-((su - 0.042) / 0.008) ** 2) * smoothstep(0.15, 0.45, np.sin(yy * 48.0 * 2.0 * math.pi))

    emissive_png = None
    factors = {"metallic": 1.0, "roughness": 1.0, "doubleSided": False}

    if kind == "dark_bronze":
        hammer = n1 * 0.45 + n2 * 0.38 + n3 * 0.17
        engrave = np.clip(smoothstep(0.56, 0.82, scroll) * 0.65 + fine_filigree * 0.25, 0.0, 1.0)
        inlay_gold = smoothstep(0.76, 0.92, scroll) * 0.48
        edge_patina = np.clip(smoothstep(0.52, 0.86, n1 * 0.5 + 0.5) * 0.32 + scroll_edge * 0.28, 0.0, 1.0)
        height = np.clip(0.50 + 0.10 * hammer - 0.22 * engrave + 0.12 * inlay_gold + 0.05 * scroll_edge, 0.0, 1.0)
        steel_col = np.array([0.26, 0.225, 0.185], dtype=np.float32)[None, None, :] * (0.82 + 0.34 * (0.5 + 0.5 * hammer[..., None]))
        worn_col = np.array([0.54, 0.43, 0.28], dtype=np.float32)[None, None, :]
        gold_inlay = np.array([0.74, 0.56, 0.25], dtype=np.float32)[None, None, :]
        albedo = steel_col * (1.0 - 0.46 * engrave[..., None])
        albedo = albedo * (1.0 - edge_patina[..., None]) + worn_col * edge_patina[..., None]
        albedo = albedo * (1.0 - inlay_gold[..., None]) + gold_inlay * inlay_gold[..., None]
        ao = np.clip(0.88 - 0.42 * engrave + 0.12 * inlay_gold + 0.06 * hammer, 0.28, 1.0)
        rough = np.clip(0.30 - 0.09 * edge_patina - 0.07 * inlay_gold + 0.24 * engrave + 0.06 * n3, 0.14, 0.72)
        metal = np.clip(0.90 - 0.26 * engrave + 0.08 * inlay_gold, 0.45, 0.98)
        normal = _normal_from_height(height, 8.8)

    elif kind == "antique_gold":
        relief = np.clip(0.65 * smoothstep(0.42, 0.78, scroll) + 0.35 * fine_filigree, 0.0, 1.0)
        brush = 0.04 * np.sin(xx * size * 0.35 + n2 * 4.0)
        height = np.clip(0.26 + 0.60 * relief + 0.06 * n2 + brush, 0.0, 1.0)
        dark_patina = np.array([0.28, 0.19, 0.08], dtype=np.float32)[None, None, :]
        bright_gold = np.array([0.85, 0.65, 0.27], dtype=np.float32)[None, None, :]
        albedo = dark_patina * (1.0 - relief[..., None]) + bright_gold * relief[..., None]
        albedo *= 0.92 + 0.16 * (0.5 + 0.5 * n1[..., None])
        ao = np.clip(0.42 + 0.58 * relief, 0.30, 1.0)
        rough = np.clip(0.44 - 0.24 * relief + 0.05 * n3, 0.16, 0.66)
        metal = np.clip(0.84 + 0.15 * relief, 0.70, 1.0)
        normal = _normal_from_height(height, 9.2)

    elif kind in ("oxblood_coat", "dark_leather", "saddle_leather"):
        pebble = n3 * 0.50 + n2 * 0.35 + n1 * 0.15
        crease = 0.5 + 0.5 * n1
        tooled = smoothstep(0.62, 0.88, scroll) * 0.24
        height = np.clip(0.48 + 0.14 * pebble - 0.18 * seam_groove + 0.12 * stitch_line - 0.09 * tooled, 0.0, 1.0)
        if kind == "oxblood_coat":
            base_c = np.array([0.33, 0.14, 0.082], dtype=np.float32)[None, None, :]
            hi_c = np.array([0.48, 0.23, 0.135], dtype=np.float32)[None, None, :]
            thread_c = np.array([0.64, 0.48, 0.26], dtype=np.float32)[None, None, :]
        elif kind == "saddle_leather":
            base_c = np.array([0.38, 0.21, 0.105], dtype=np.float32)[None, None, :]
            hi_c = np.array([0.55, 0.34, 0.185], dtype=np.float32)[None, None, :]
            thread_c = np.array([0.74, 0.58, 0.34], dtype=np.float32)[None, None, :]
        else:
            base_c = np.array([0.135, 0.112, 0.098], dtype=np.float32)[None, None, :]
            hi_c = np.array([0.235, 0.190, 0.165], dtype=np.float32)[None, None, :]
            thread_c = np.array([0.42, 0.34, 0.24], dtype=np.float32)[None, None, :]
        albedo = base_c + (hi_c - base_c) * (0.52 * crease[..., None] + 0.26 * (0.5 + 0.5 * pebble[..., None]))
        albedo *= (1.0 - 0.32 * seam_groove[..., None] - 0.18 * tooled[..., None])
        albedo = albedo * (1.0 - 0.65 * stitch_line[..., None]) + thread_c * (0.65 * stitch_line[..., None])
        ao = np.clip(0.80 + 0.18 * crease - 0.38 * seam_groove - 0.16 * tooled, 0.36, 1.0)
        rough = np.clip(0.68 - 0.12 * crease + 0.12 * seam_groove + 0.09 * n3, 0.44, 0.88)
        metal = np.full((size, size), 0.03, dtype=np.float32)
        normal = _normal_from_height(height, 6.4)

    elif kind == "oxblood_leather":
        u_q = xx * 6.0 + yy * 6.0
        v_q = xx * 6.0 - yy * 6.0
        dq = np.minimum(np.abs(u_q - np.round(u_q)), np.abs(v_q - np.round(v_q)))
        puff = np.clip(1.0 - np.exp(-dq * 10.5), 0.0, 1.0)
        stitch_q = np.exp(-((dq - 0.025) / 0.012) ** 2) * smoothstep(0.1, 0.5, np.sin((u_q + v_q) * 14.0 * math.pi))
        grain = n3 * 0.48 + n2 * 0.35 + n1 * 0.17
        height = np.clip(0.36 + 0.28 * puff + 0.10 * grain + 0.06 * stitch_q, 0.0, 1.0)
        base_c = np.array([0.33, 0.145, 0.088], dtype=np.float32)[None, None, :]
        hi_c = np.array([0.48, 0.24, 0.145], dtype=np.float32)[None, None, :]
        thread_c = np.array([0.66, 0.49, 0.26], dtype=np.float32)[None, None, :]
        albedo = base_c * (0.74 + 0.26 * puff[..., None]) + (hi_c - base_c) * np.clip(0.40 * puff[..., None] + 0.20 * n1[..., None], 0.0, 1.0)
        albedo = albedo * (1.0 - 0.55 * stitch_q[..., None]) + thread_c * (0.55 * stitch_q[..., None])
        ao = np.clip(0.52 + 0.48 * puff, 0.38, 1.0)
        rough = np.clip(0.66 - 0.14 * puff + 0.08 * n3, 0.44, 0.86)
        metal = np.full((size, size), 0.04, dtype=np.float32)
        normal = _normal_from_height(height, 6.8)

    elif kind in ("crimson_brocade", "ivory_brocade", "dark_cloth"):
        # Authentic diagonal herringbone twill weave + Baroque floral damask scrollwork
        twill = 0.045 * np.sin((xx * 140.0 + yy * 140.0 * np.where(np.sin(xx * 24.0 * math.pi) > 0, 1.0, -1.0)) * 2.0 * math.pi)
        warp = 0.030 * np.cos(xx * 180.0 * 2.0 * math.pi) * np.cos(yy * 180.0 * 2.0 * math.pi)
        motif = np.clip(0.72 * smoothstep(0.44, 0.80, scroll) + 0.28 * rosette, 0.0, 1.0)
        height = np.clip(0.44 + 0.26 * motif + twill + warp + 0.06 * n1, 0.0, 1.0)
        if kind == "crimson_brocade":
            c0 = np.array([0.35, 0.060, 0.052], dtype=np.float32)[None, None, :]
            c1 = np.array([0.58, 0.115, 0.095], dtype=np.float32)[None, None, :]
            gold_thread = np.array([0.74, 0.55, 0.26], dtype=np.float32)[None, None, :]
            albedo = c0 + (c1 - c0) * (0.68 * motif[..., None] + 0.32 * (0.5 + 0.5 * n1[..., None]))
            albedo = albedo * (1.0 - 0.20 * rosette[..., None]) + gold_thread * (0.20 * rosette[..., None])
        elif kind == "ivory_brocade":
            c0 = np.array([0.74, 0.70, 0.62], dtype=np.float32)[None, None, :]
            c1 = np.array([0.88, 0.85, 0.78], dtype=np.float32)[None, None, :]
            gold_thread = np.array([0.78, 0.66, 0.44], dtype=np.float32)[None, None, :]
            albedo = c0 + (c1 - c0) * (0.65 * motif[..., None] + 0.35 * (0.5 + 0.5 * n1[..., None]))
            albedo = albedo * (1.0 - 0.14 * rosette[..., None]) + gold_thread * (0.14 * rosette[..., None])
        else:
            c0 = np.array([0.105, 0.102, 0.112], dtype=np.float32)[None, None, :]
            c1 = np.array([0.195, 0.185, 0.198], dtype=np.float32)[None, None, :]
            albedo = c0 + (c1 - c0) * (0.68 * motif[..., None] + 0.32 * (0.5 + 0.5 * n1[..., None]))
        ao = np.clip(0.74 + 0.26 * motif + 0.07 * n1 - 0.08 * scroll_edge, 0.44, 1.0)
        rough = np.clip(0.84 - 0.16 * motif + 0.05 * n3, 0.58, 0.96)
        metal = np.clip(0.02 + 0.18 * rosette * (1.0 if kind != "dark_cloth" else 0.0), 0.02, 0.22)
        normal = _normal_from_height(height, 6.2)
        factors["doubleSided"] = True

    elif kind == "aether_glow":
        core = np.clip(0.55 + 0.45 * np.sin(xx * math.pi) * (0.7 + 0.3 * np.cos(yy * math.pi * 4.0 + n1 * 2.5)), 0.0, 1.0)
        albedo = np.stack([0.28 + 0.58 * core, 0.78 + 0.20 * core, 0.98 + 0.02 * core], axis=-1)
        ao = np.ones((size, size), dtype=np.float32)
        rough = np.full((size, size), 0.14, dtype=np.float32)
        metal = np.zeros((size, size), dtype=np.float32)
        normal = _normal_from_height(core * 0.5, 2.0)
        em = np.clip(albedo * (0.65 + 0.35 * core[..., None]) * 255.0, 0, 255).astype(np.uint8)
        emissive_png = _png_bytes(em, "RGB")
        factors["emissiveFactor"] = [1.8, 3.6, 4.6]
    elif kind == "ivory_plate":
        hammer = n1 * 0.40 + n2 * 0.40 + n3 * 0.20
        engrave = np.clip(smoothstep(0.68, 0.90, scroll) * 0.48 + fine_filigree * 0.18, 0.0, 1.0)
        height = np.clip(0.50 + 0.07 * hammer - 0.16 * engrave, 0.0, 1.0)
        enamel = np.array([0.82, 0.78, 0.70], dtype=np.float32)[None, None, :] * (0.90 + 0.15 * (0.5 + 0.5 * hammer[..., None]))
        gold_etch = np.array([0.74, 0.58, 0.28], dtype=np.float32)[None, None, :]
        albedo = enamel * (1.0 - 0.28 * engrave[..., None]) + gold_etch * (0.16 * engrave[..., None])
        ao = np.clip(0.88 - 0.34 * engrave, 0.40, 1.0)
        rough = np.clip(0.36 + 0.16 * engrave + 0.06 * n3, 0.20, 0.68)
        metal = np.clip(0.10 + 0.25 * engrave, 0.10, 0.38)
        normal = _normal_from_height(height, 7.2)
    elif kind == "crimson_enamel":
        hammer = n1 * 0.38 + n2 * 0.42 + n3 * 0.20
        engrave = smoothstep(0.72, 0.92, scroll) * 0.32
        height = np.clip(0.52 + 0.09 * hammer - 0.10 * engrave, 0.0, 1.0)
        albedo = np.array([0.62, 0.088, 0.078], dtype=np.float32)[None, None, :] * (0.86 + 0.24 * (0.5 + 0.5 * hammer[..., None])) * (1.0 - 0.25 * engrave[..., None])
        ao = np.clip(0.86 + 0.12 * hammer - 0.24 * engrave, 0.42, 1.0)
        rough = np.clip(0.30 + 0.12 * engrave + 0.07 * n3, 0.18, 0.58)
        metal = np.full((size, size), 0.14, dtype=np.float32)
        normal = _normal_from_height(height, 5.8)
    elif kind == "steel_plate":
        hammer = n1 * 0.45 + n2 * 0.38 + n3 * 0.17
        engrave = np.clip(smoothstep(0.60, 0.85, scroll) * 0.56 + fine_filigree * 0.24, 0.0, 1.0)
        height = np.clip(0.46 + 0.10 * hammer - 0.20 * engrave + 0.04 * scroll_edge, 0.0, 1.0)
        steel_col = np.array([0.19, 0.20, 0.22], dtype=np.float32)[None, None, :] * (0.82 + 0.34 * (0.5 + 0.5 * hammer[..., None]))
        edge_hi = np.array([0.40, 0.42, 0.46], dtype=np.float32)[None, None, :]
        albedo = steel_col * (1.0 - 0.42 * engrave[..., None])
        albedo = albedo * (1.0 - 0.28 * scroll_edge[..., None]) + edge_hi * (0.28 * scroll_edge[..., None])
        ao = np.clip(0.88 - 0.40 * engrave + 0.07 * hammer, 0.26, 1.0)
        rough = np.clip(0.32 - 0.08 * scroll_edge + 0.22 * engrave + 0.07 * n3, 0.16, 0.74)
        metal = np.clip(0.90 - 0.28 * engrave, 0.42, 0.98)
        normal = _normal_from_height(height, 8.6)
    else:
        raise ValueError(f"Unknown PBR material kind: {kind}")

    base_rgb = np.clip(albedo * 255.0, 0, 255).astype(np.uint8)
    alpha = np.full((size, size, 1), 255, dtype=np.uint8)
    base_png = _png_bytes(np.concatenate([base_rgb, alpha], axis=-1), "RGBA")
    normal_png = _png_bytes(normal, "RGB")
    orm = np.stack([np.clip(ao * 255.0, 0, 255), np.clip(rough * 255.0, 0, 255), np.clip(metal * 255.0, 0, 255)], axis=-1).astype(np.uint8)
    orm_png = _png_bytes(orm, "RGB")
    return base_png, normal_png, orm_png, emissive_png, factors


# ---------------------------------------------------------------------------- UV-Mapped Mesh Geometry Builder

class PbrPart:
    def __init__(self, material_kind, rigid_bone=None, double_sided=False):
        self.material_kind = material_kind
        self.rigid_bone = rigid_bone
        self.double_sided = double_sided
        self.pos = []
        self.uv = []
        self.ao = []
        self.idx = []

    def add_mesh(self, verts, uvs, tris, aos=None):
        base = len(self.pos)
        self.pos.extend(verts)
        self.uv.extend(uvs)
        if aos is None:
            self.ao.extend([1.0] * len(verts))
        else:
            self.ao.extend(aos)
        for a, b, c in tris:
            self.idx.append((base + a, base + b, base + c))

    def add_shell(self, surf_fn, u_segs, v_segs, thickness=0.005, u_closed=False, uv_scale=(1.0, 1.0), edge_ao=0.68):
        """Solid UV-mapped thickened shell (outer + inner + beveled side walls) with clean edge AO."""
        nu = u_segs if u_closed else u_segs + 1
        nv = v_segs + 1
        outer_p, outer_n, uvs, aos = [], [], [], []
        for iv in range(nv):
            v = iv / v_segs
            for iu in range(nu):
                u = iu / u_segs
                p, n = surf_fn(u, v)
                p = np.asarray(p, dtype=np.float32)
                n = np.asarray(n, dtype=np.float32)
                nl = float(np.linalg.norm(n))
                n = n / max(nl, 1e-6)
                outer_p.append(p + n * thickness)
                outer_n.append(n)
                uvs.append((u * uv_scale[0], v * uv_scale[1]))
                ed = min(v, 1.0 - v) if u_closed else min(u, 1.0 - u, v, 1.0 - v)
                aos.append(edge_ao + (1.0 - edge_ao) * sstep_f(0.0, 0.14, ed))
        inner_p = [outer_p[k] - outer_n[k] * thickness for k in range(len(outer_p))]
        inner_ao = [a * 0.55 for a in aos]
        n_ring = nu * nv
        verts = outer_p + inner_p
        all_uvs = uvs + uvs
        all_aos = aos + inner_ao
        tris = []

        def oid(iu, iv):
            return iv * nu + (iu % nu)

        def iid(iu, iv):
            return n_ring + iv * nu + (iu % nu)

        for iv in range(v_segs):
            for iu in range(u_segs):
                a, b, c, d = oid(iu, iv), oid(iu + 1, iv), oid(iu + 1, iv + 1), oid(iu, iv + 1)
                tris.append((a, b, c))
                tris.append((a, c, d))
                ia, ib, ic, id_ = iid(iu, iv), iid(iu + 1, iv), iid(iu + 1, iv + 1), iid(iu, iv + 1)
                tris.append((ia, ic, ib))
                tris.append((ia, id_, ic))
        # Stitch boundary rims cleanly
        for iu in range(u_segs):
            for iv, flip in ((0, False), (v_segs, True)):
                a, b, ia, ib = oid(iu, iv), oid(iu + 1, iv), iid(iu, iv), iid(iu + 1, iv)
                if flip:
                    tris.extend([(a, ib, b), (a, ia, ib)])
                else:
                    tris.extend([(a, b, ib), (a, ib, ia)])
        if not u_closed:
            for iv in range(v_segs):
                for iu, flip in ((0, True), (u_segs, False)):
                    a, b, ia, ib = oid(iu, iv), oid(iu, iv + 1), iid(iu, iv), iid(iu, iv + 1)
                    if flip:
                        tris.extend([(a, ib, b), (a, ia, ib)])
                    else:
                        tris.extend([(a, b, ib), (a, ib, ia)])
        self.add_mesh(verts, all_uvs, tris, all_aos)

    def add_sweep(self, radius, points, sides=8, closed=False, uv_repeat=2.0):
        pts = [np.asarray(p, dtype=np.float32) for p in points]
        m = len(pts)
        if m < 2:
            return
        verts, uvs, aos, tris = [], [], [], []
        prev_up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
        for i in range(m):
            if closed:
                tan = pts[(i + 1) % m] - pts[(i - 1) % m]
            elif i == 0:
                tan = pts[1] - pts[0]
            elif i == m - 1:
                tan = pts[-1] - pts[-2]
            else:
                tan = pts[i + 1] - pts[i - 1]
            tan = tan / max(float(np.linalg.norm(tan)), 1e-6)
            up = prev_up - tan * float(np.dot(prev_up, tan))
            if float(np.linalg.norm(up)) < 1e-4:
                alt = np.array([1.0, 0.0, 0.0], dtype=np.float32)
                up = alt - tan * float(np.dot(alt, tan))
            up = up / max(float(np.linalg.norm(up)), 1e-6)
            prev_up = up
            side = np.cross(tan, up)
            v_coord = (i / max(1, m - 1)) * uv_repeat
            for k in range(sides):
                ang = 2.0 * math.pi * k / sides
                off = (up * math.cos(ang) + side * math.sin(ang)) * radius
                verts.append(pts[i] + off)
                uvs.append((k / sides, v_coord))
                aos.append(0.92)
        segs = m if closed else m - 1
        for i in range(segs):
            i1 = (i + 1) % m
            for k in range(sides):
                k1 = (k + 1) % sides
                a, b = i * sides + k, i * sides + k1
                c, d = i1 * sides + k1, i1 * sides + k
                tris.append((a, b, c))
                tris.append((a, c, d))
        self.add_mesh(verts, uvs, tris, aos)

    def add_box(self, center, half, basis=None):
        c = np.asarray(center, dtype=np.float32)
        h = np.asarray(half, dtype=np.float32)
        R = np.eye(3, dtype=np.float32) if basis is None else np.asarray(basis, dtype=np.float32)
        # 6 faces with clean per-face UVs (0..1) so filigree/leather borders frame every face!
        faces = [
            ((0, 0, 1), [(1, -1, 1), (1, 1, 1), (-1, 1, 1), (-1, -1, 1)]),
            ((0, 0, -1), [(-1, -1, -1), (-1, 1, -1), (1, 1, -1), (1, -1, -1)]),
            ((1, 0, 0), [(1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)]),
            ((-1, 0, 0), [(-1, -1, 1), (-1, 1, 1), (-1, 1, -1), (-1, -1, -1)]),
            ((0, 1, 0), [(-1, 1, 1), (1, 1, 1), (1, 1, -1), (-1, 1, -1)]),
            ((0, -1, 0), [(-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)]),
        ]
        verts, uvs, tris = [], [], []
        for _, corners in faces:
            b = len(verts)
            for (sx, sy, sz), uv in zip(corners, [(0, 0), (0, 1), (1, 1), (1, 0)]):
                local = np.array([sx * h[0], sy * h[1], sz * h[2]], dtype=np.float32)
                verts.append(c + R @ local)
                uvs.append(uv)
            tris.append((b, b + 1, b + 2))
            tris.append((b, b + 2, b + 3))
        self.add_mesh(verts, uvs, tris)

    def add_rivet(self, pos, normal, radius=0.0045, height=0.0032, sides=6):
        n = np.asarray(normal, dtype=np.float32)
        n = n / max(float(np.linalg.norm(n)), 1e-6)
        up = np.array([0.0, 1.0, 0.0], dtype=np.float32) if abs(n[1]) < 0.9 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
        tx = np.cross(up, n)
        tx /= max(float(np.linalg.norm(tx)), 1e-6)
        ty = np.cross(n, tx)
        p = np.asarray(pos, dtype=np.float32)
        verts, uvs, tris = [p + n * height], [(0.5, 0.5)], []
        for k in range(sides):
            ang = 2.0 * math.pi * k / sides
            verts.append(p + (tx * math.cos(ang) + ty * math.sin(ang)) * radius)
            uvs.append((0.5 + 0.45 * math.cos(ang), 0.5 + 0.45 * math.sin(ang)))
        for k in range(sides):
            tris.append((0, 1 + k, 1 + (k + 1) % sides))
        self.add_mesh(verts, uvs, tris)


def _compute_normals_tangents(pos, uv, idx):
    v = np.asarray(pos, dtype=np.float32)
    t = np.asarray(uv, dtype=np.float32)
    f = np.asarray(idx, dtype=np.int32)
    p0, p1, p2 = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    u0, u1, u2 = t[f[:, 0]], t[f[:, 1]], t[f[:, 2]]
    e1, e2 = p1 - p0, p2 - p0
    fn = np.cross(e1, e2)
    vn = np.zeros_like(v)
    for k in range(3):
        np.add.at(vn, f[:, k], fn)
    vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-8)

    du1, dv1 = u1[:, 0] - u0[:, 0], u1[:, 1] - u0[:, 1]
    du2, dv2 = u2[:, 0] - u0[:, 0], u2[:, 1] - u0[:, 1]
    det = du1 * dv2 - du2 * dv1
    inv_det = np.where(np.abs(det) > 1e-8, 1.0 / np.where(np.abs(det) > 1e-8, det, 1.0), 0.0)
    tan_f = (e1 * dv2[:, None] - e2 * dv1[:, None]) * inv_det[:, None]
    vt = np.zeros_like(v)
    for k in range(3):
        np.add.at(vt, f[:, k], tan_f)
    # Gram-Schmidt orthogonalize
    vt = vt - vn * np.sum(vt * vn, axis=1, keepdims=True)
    tl = np.linalg.norm(vt, axis=1, keepdims=True)
    fallback = np.where(np.abs(vn[:, 1:2]) < 0.9, np.array([[0.0, 1.0, 0.0]], dtype=np.float32), np.array([[1.0, 0.0, 0.0]], dtype=np.float32))
    fallback = np.cross(fallback, vn)
    fallback /= np.maximum(np.linalg.norm(fallback, axis=1, keepdims=True), 1e-8)
    vt = np.where(tl > 1e-6, vt / np.maximum(tl, 1e-6), fallback)
    tangents = np.concatenate([vt, np.ones((len(v), 1), dtype=np.float32)], axis=1)
    return vn.astype(np.float32), tangents.astype(np.float32)


def export_glb(path, parts, body, tex_size=1024):
    """Exports list[PbrPart] into a binary glTF 2.0 .glb with embedded 4-map PBR textures & canonical skinning."""
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    bin_chunks = bytearray()
    buffer_views = []
    accessors = []
    images = []
    textures = []
    materials = []

    def add_bv(raw_bytes, target=None):
        pad = (4 - (len(bin_chunks) % 4)) % 4
        if pad:
            bin_chunks.extend(b"\x00" * pad)
        offset = len(bin_chunks)
        bin_chunks.extend(raw_bytes)
        bv = {"buffer": 0, "byteOffset": offset, "byteLength": len(raw_bytes)}
        if target is not None:
            bv["target"] = target
        idx = len(buffer_views)
        buffer_views.append(bv)
        return idx

    def add_acc(arr, comp_type, acc_type, target=None, min_max=False):
        raw = np.ascontiguousarray(arr).tobytes()
        bv = add_bv(raw, target)
        acc = {"bufferView": bv, "componentType": comp_type, "count": len(arr), "type": acc_type}
        if min_max and len(arr):
            acc["min"] = [float(x) for x in arr.min(axis=0)]
            acc["max"] = [float(x) for x in arr.max(axis=0)]
        idx = len(accessors)
        accessors.append(acc)
        return idx

    def add_img_tex(png_bytes):
        bv = add_bv(png_bytes)
        img_i = len(images)
        images.append({"bufferView": bv, "mimeType": "image/png"})
        tex_i = len(textures)
        textures.append({"sampler": 0, "source": img_i})
        return tex_i

    # Deduplicate PBR materials by (material_kind, double_sided)
    mat_cache = {}
    for p in parts:
        key = (p.material_kind, p.double_sided)
        if key in mat_cache:
            continue
        base_png, nrm_png, orm_png, em_png, factors = make_baroque_material_pack(p.material_kind, tex_size)
        bc_t = add_img_tex(base_png)
        nm_t = add_img_tex(nrm_png)
        orm_t = add_img_tex(orm_png)
        mat_def = {
            "name": p.material_kind,
            "pbrMetallicRoughness": {
                "baseColorTexture": {"index": bc_t},
                "metallicRoughnessTexture": {"index": orm_t},
                "metallicFactor": factors.get("metallic", 1.0),
                "roughnessFactor": factors.get("roughness", 1.0),
            },
            "normalTexture": {"index": nm_t, "scale": 1.0},
            "occlusionTexture": {"index": orm_t, "strength": 1.0},
            "doubleSided": bool(p.double_sided or factors.get("doubleSided", False)),
        }
        if em_png is not None:
            em_t = add_img_tex(em_png)
            mat_def["emissiveTexture"] = {"index": em_t}
            mat_def["emissiveFactor"] = factors.get("emissiveFactor", [1.0, 1.0, 1.0])
        mat_cache[key] = len(materials)
        materials.append(mat_def)

    # Group parts sharing (material_kind, double_sided) into clean primitives
    primitives = []
    total_tris = 0
    for p in parts:
        if not p.idx:
            continue
        v = np.asarray(p.pos, dtype=np.float32)
        uv = np.asarray(p.uv, dtype=np.float32)
        ao = np.asarray(p.ao, dtype=np.float32)
        f = np.asarray(p.idx, dtype=np.uint32).reshape(-1)
        vn, vt = _compute_normals_tangents(v, uv, p.idx)
        ji, jw = body.transfer_weights(v, rigid_bone=p.rigid_bone)
        col = np.stack([np.ones_like(ao), ao, np.ones_like(ao), np.ones_like(ao)], axis=1).astype(np.float32)

        attrs = {
            "POSITION": add_acc(v, 5126, "VEC3", 34962, min_max=True),
            "NORMAL": add_acc(vn, 5126, "VEC3", 34962),
            "TANGENT": add_acc(vt, 5126, "VEC4", 34962),
            "TEXCOORD_0": add_acc(uv, 5126, "VEC2", 34962),
            "COLOR_0": add_acc(col, 5126, "VEC4", 34962),
            "JOINTS_0": add_acc(ji, 5121, "VEC4", 34962),
            "WEIGHTS_0": add_acc(jw, 5126, "VEC4", 34962),
        }
        idx_acc = add_acc(f, 5125, "SCALAR", 34963)
        primitives.append({
            "attributes": attrs,
            "indices": idx_acc,
            "material": mat_cache[(p.material_kind, p.double_sided)],
        })
        total_tris += len(p.idx)

    # Skeleton nodes in exact body.bone_idx order (0..N-1) + mesh node (N)
    joint_names = [name for name, _ in sorted(body.bone_idx.items(), key=lambda kv: kv[1])]
    nodes = [{"name": b} for b in joint_names]
    nodes.append({"name": "outfit_mesh", "mesh": 0, "skin": 0})
    ibm = np.tile(np.eye(4, dtype=np.float32), (len(joint_names), 1, 1))
    ibm_acc = add_acc(ibm, 5126, "MAT4")

    gltf = {
        "asset": {"version": "2.0", "generator": "mm_pbr_outfit_kit"},
        "scene": 0,
        "scenes": [{"nodes": [len(joint_names)]}],
        "nodes": nodes,
        "skins": [{"joints": list(range(len(joint_names))), "inverseBindMatrices": ibm_acc}],
        "meshes": [{"name": "outfit", "primitives": primitives}],
        "materials": materials,
        "textures": textures,
        "images": images,
        "samplers": [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}],
        "accessors": accessors,
        "bufferViews": buffer_views,
        "buffers": [{"byteLength": len(bin_chunks)}],
    }
    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    jpad = (4 - (len(json_bytes) % 4)) % 4
    json_bytes += b" " * jpad
    bpad = (4 - (len(bin_chunks) % 4)) % 4
    bin_chunks.extend(b"\x00" * bpad)

    total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_chunks)
    with open(path, "wb") as fp:
        fp.write(struct.pack("<4sII", b"glTF", 2, total_len))
        fp.write(struct.pack("<I4s", len(json_bytes), b"JSON"))
        fp.write(json_bytes)
        fp.write(struct.pack("<I4s", len(bin_chunks), b"BIN\x00"))
        fp.write(bin_chunks)
    print(f"{path}: {len(primitives)} PBR primitives, {total_tris} tris, {total_len / 1024:.0f} KB")

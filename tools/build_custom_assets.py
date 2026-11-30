#!/usr/bin/env python3
"""Generates stylized custom glTF 2.0 (.glb) bodies, modular gender-specific class-locked armor,
hair cards, weapons, street walker, and raid bosses with embedded UV-mapped PBR PNG textures."""
import io
import json
import math
import os
import struct
import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ASSETS = os.path.join(ROOT, "assets", "models")

PELVIS, SPINE, CHEST, NECK, HEAD = 0, 1, 2, 3, 4
SHOULDER_L, UPPERARM_L, FOREARM_L, HAND_L = 5, 6, 7, 8
THIGH_L, SHIN_L, FOOT_L = 9, 10, 11
SHOULDER_R, UPPERARM_R, FOREARM_R, HAND_R = 12, 13, 14, 15
THIGH_R, SHIN_R, FOOT_R = 16, 17, 18

BONE_SPECS = [
    ("pelvis",      -1, (0.0, 1.00, 0.0),  0.0),
    ("spine",        0, (0.0, 0.12, 0.0),  0.0),
    ("chest",        1, (0.0, 0.20, 0.0),  0.0),
    ("neck",         2, (0.0, 0.24, 0.0),  0.0),
    ("head",         3, (0.0, 0.08, 0.0),  0.0),
    ("shoulder_l",   2, (0.19, 0.19, 0.0), 0.0),
    ("upperarm_l",   5, (0.03, 0.00, 0.0), +0.42),
    ("forearm_l",    6, (0.0, -0.29, 0.0), 0.0),
    ("hand_l",       7, (0.0, -0.26, 0.0), 0.0),
    ("thigh_l",      0, (0.10, -0.05, 0.0), +0.05),
    ("shin_l",       9, (0.0, -0.44, 0.0), 0.0),
    ("foot_l",      10, (0.0, -0.43, 0.0), -0.05),
    ("shoulder_r",   2, (-0.19, 0.19, 0.0), 0.0),
    ("upperarm_r",  12, (-0.03, 0.00, 0.0), -0.42),
    ("forearm_r",   13, (0.0, -0.29, 0.0), 0.0),
    ("hand_r",      14, (0.0, -0.26, 0.0), 0.0),
    ("thigh_r",      0, (-0.10, -0.05, 0.0), -0.05),
    ("shin_r",      16, (0.0, -0.44, 0.0), 0.0),
    ("foot_r",      17, (0.0, -0.43, 0.0), +0.05),
]

def rot_z(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[0, 0], m[0, 1], m[1, 0], m[1, 1] = c, -s, s, c
    return m

def rot_x(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[1, 1], m[1, 2], m[2, 1], m[2, 2] = c, -s, s, c
    return m

def rot_y(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[0, 0], m[0, 2], m[2, 0], m[2, 2] = c, s, -s, c
    return m

def trans_m(x, y, z):
    m = np.eye(4, dtype=np.float32)
    m[0, 3], m[1, 3], m[2, 3] = x, y, z
    return m

def compute_bind_bones():
    world = []
    for _, p, off, rz in BONE_SPECS:
        loc = trans_m(*off) @ rot_z(rz)
        world.append((world[p] @ loc) if p >= 0 else loc)
    return world

BIND_BONES = compute_bind_bones()

def xf_pt(mat, p):
    return (mat @ np.array([p[0], p[1], p[2], 1.0], dtype=np.float32))[:3]

def xf_dir(mat, d):
    return mat[:3, :3] @ np.asarray(d, dtype=np.float32)

def png_bytes_from_rgba(arr):
    img = Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGBA")
    buf = io.BytesIO()
    img.save(buf, format="PNG", optimize=True)
    return buf.getvalue()

def height_to_normal_rgba(h, strength=3.0):
    gy, gx = np.gradient(h.astype(np.float32))
    nx = -gx * strength
    ny = -gy * strength
    nz = np.ones_like(nx)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz)
    nx /= ln; ny /= ln; nz /= ln
    rgba = np.zeros((h.shape[0], h.shape[1], 4), dtype=np.uint8)
    rgba[..., 0] = np.clip((nx * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 1] = np.clip((ny * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 2] = np.clip((nz * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 3] = 255
    return png_bytes_from_rgba(rgba)

def make_pbr_tex_set(kind, base_rgb, trim_rgb=(205, 165, 84), accent_rgb=(90, 26, 22), size=256):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    u, v = x * math.pi * 2.0, y * math.pi * 2.0
    n1 = np.sin(u * 6.0) * np.cos(v * 6.0) * 0.5 + np.sin(u * 13.0 + v * 7.0) * 0.25
    n2 = np.sin(u * 24.0 - v * 19.0) * 0.15 + np.cos(u * 31.0 + v * 29.0) * 0.10

    bc = np.zeros((size, size, 4), dtype=np.float32)
    bc[..., :3] = base_rgb
    bc[..., 3] = 255.0
    h = np.zeros((size, size), dtype=np.float32)
    orm = np.zeros((size, size, 4), dtype=np.float32)
    orm[..., 0] = 235.0
    orm[..., 1] = 140.0
    orm[..., 2] = 0.0
    orm[..., 3] = 255.0
    em = np.zeros((size, size, 4), dtype=np.float32)
    em[..., 3] = 255.0
    dye = np.zeros((size, size, 4), dtype=np.float32)

    if kind == "skin":
        pores = np.sin(u * 40.0) * np.cos(v * 40.0) * 0.04 + n1 * 0.03
        bc[..., 0] = np.clip(base_rgb[0] * (1.0 + pores) - np.abs(y - 0.5) * 14.0, 0, 255)
        bc[..., 1] = np.clip(base_rgb[1] * (1.0 + pores * 0.8) - np.abs(y - 0.5) * 16.0, 0, 255)
        bc[..., 2] = np.clip(base_rgb[2] * (1.0 + pores * 0.7) - np.abs(y - 0.5) * 14.0, 0, 255)
        h = pores * 1.4
        orm[..., 0] = 235.0 - np.abs(n1) * 15.0
        orm[..., 1] = 128.0 + n2 * 18.0
        orm[..., 2] = 0.0
    elif kind == "eyes":
        dx = x - 0.5; dy = y - 0.5
        r = np.sqrt(dx * dx + dy * dy)
        iris = (r < 0.28).astype(np.float32)
        pupil = (r < 0.11).astype(np.float32)
        bc[..., :3] = (232, 224, 214)
        bc[..., 0] = bc[..., 0] * (1 - iris) + base_rgb[0] * iris * (1 - pupil) + 12.0 * pupil
        bc[..., 1] = bc[..., 1] * (1 - iris) + base_rgb[1] * iris * (1 - pupil) + 12.0 * pupil
        bc[..., 2] = bc[..., 2] * (1 - iris) + base_rgb[2] * iris * (1 - pupil) + 16.0 * pupil
        orm[..., 1] = 28.0
    elif kind == "hair":
        strands = 0.5 + 0.5 * np.sin(x * 160.0 + np.sin(y * 12.0) * 2.5)
        strands2 = 0.5 + 0.5 * np.sin(x * 95.0 - np.cos(y * 9.0) * 1.8)
        comb = 0.65 * strands + 0.35 * strands2
        tip_alpha = np.clip((1.0 - np.maximum(y - 0.62, 0.0) / 0.38) * (0.45 + 0.85 * comb), 0.0, 1.0)
        root_shade = 0.65 + 0.45 * np.sin(y * math.pi)
        bc[..., 0] = np.clip(base_rgb[0] * root_shade * (0.78 + 0.36 * comb), 0, 255)
        bc[..., 1] = np.clip(base_rgb[1] * root_shade * (0.78 + 0.36 * comb), 0, 255)
        bc[..., 2] = np.clip(base_rgb[2] * root_shade * (0.78 + 0.36 * comb), 0, 255)
        bc[..., 3] = np.clip(tip_alpha * 255.0, 0, 255)
        h = comb * 1.8
        orm[..., 0] = 175.0 + comb * 70.0
        orm[..., 1] = 110.0 + (1.0 - comb) * 45.0
    elif kind in ("plate", "trim", "weapon"):
        border = ((x < 0.07) | (x > 0.93) | (y < 0.07) | (y > 0.93)).astype(np.float32)
        filigree = ((np.abs(np.sin(u * 4.0) * np.sin(v * 4.0)) > 0.72) & (border < 0.5)).astype(np.float32) * 0.45
        rivet_grid = np.exp(-((np.mod(x * 8.0, 1.0) - 0.5) ** 2 + (np.mod(y * 8.0, 1.0) - 0.5) ** 2) * 85.0)
        rivets = rivet_grid * ((y < 0.12) | (y > 0.88) | (x < 0.12) | (x > 0.88)).astype(np.float32)
        wear = np.clip(border * 0.8 + filigree + rivets * 0.9, 0.0, 1.0)
        brushed = np.sin(x * 180.0 + n1 * 4.0) * 0.06
        metal_col = np.array(base_rgb, dtype=np.float32)[None, None, :] * (0.92 + brushed + n1 * 0.08)[..., None]
        trim_col = np.array(trim_rgb, dtype=np.float32)[None, None, :] * (0.95 + brushed * 0.5)[..., None]
        bc[..., :3] = metal_col * (1.0 - wear)[..., None] + trim_col * wear[..., None]
        h = wear * 2.2 + brushed * 1.5 + rivets * 2.0 + n2 * 0.6
        orm[..., 0] = 200.0 + wear * 50.0 - np.abs(n1) * 28.0
        orm[..., 1] = np.clip((92.0 - wear * 34.0 + n2 * 24.0) if kind != "trim" else 68.0 + n2 * 18.0, 28, 220)
        orm[..., 2] = 235.0
        dye[..., 0] = np.clip((1.0 - wear) * 255.0, 0, 255)
        dye[..., 1] = np.clip(wear * 255.0, 0, 255)
    elif kind == "leather":
        grain = np.sin(u * 18.0 + n1 * 2.5) * np.cos(v * 18.0 - n2 * 2.0) * 0.12
        stitch = (((np.abs(x - 0.09) < 0.012) | (np.abs(x - 0.91) < 0.012)) & (np.sin(y * 95.0) > 0.2)).astype(np.float32)
        quilt = (np.abs(np.sin((x + y) * 14.0)) < 0.08) | (np.abs(np.sin((x - y) * 14.0)) < 0.08)
        crease = quilt.astype(np.float32) * 0.35
        bc[..., :3] = np.array(base_rgb, dtype=np.float32)[None, None, :] * (0.94 + grain - crease * 0.22)[..., None] + np.array(trim_rgb, dtype=np.float32)[None, None, :] * (stitch * 0.55)[..., None]
        h = grain * 1.4 - crease * 1.5 + stitch * 1.2
        orm[..., 0] = 225.0 - crease * 75.0
        orm[..., 1] = 128.0 + n1 * 20.0 + crease * 25.0
        orm[..., 2] = stitch * 120.0
        dye[..., 3] = np.clip((1.0 - stitch) * 255.0, 0, 255)
        dye[..., 1] = np.clip(stitch * 255.0, 0, 255)
    elif kind == "cloth":
        weave = (np.sin(x * 190.0) * 0.5 + np.sin(y * 190.0) * 0.5) * 0.06
        hem = ((y < 0.09) | (y > 0.91)).astype(np.float32)
        emb = hem * (0.5 + 0.5 * np.sin(x * 55.0))
        bc[..., :3] = np.array(base_rgb, dtype=np.float32)[None, None, :] * ((0.95 + weave + n1 * 0.08) * (1.0 - hem * 0.7))[..., None] + np.array(accent_rgb, dtype=np.float32)[None, None, :] * (hem * 0.7)[..., None] + np.array(trim_rgb, dtype=np.float32)[None, None, :] * (emb * 0.35)[..., None]
        h = weave * 1.6 + hem * 1.0 + emb * 1.2
        orm[..., 0] = 225.0 - np.abs(n1) * 20.0
        orm[..., 1] = 198.0 - emb * 95.0
        orm[..., 2] = emb * 210.0
        dye[..., 0] = np.clip((1.0 - hem) * 255.0, 0, 255)
        dye[..., 2] = np.clip(hem * (1.0 - emb) * 255.0, 0, 255)
        dye[..., 1] = np.clip(emb * 255.0, 0, 255)
    elif kind == "glow":
        pulse = 0.78 + 0.22 * np.sin(u * 4.0) * np.cos(v * 4.0)
        bc[..., :3] = np.array(base_rgb, dtype=np.float32)[None, None, :] * pulse[..., None]
        em[..., :3] = np.array(base_rgb, dtype=np.float32)[None, None, :] * pulse[..., None]
        orm[..., 1] = 52.0

    return {
        "bc": png_bytes_from_rgba(bc),
        "nm": height_to_normal_rgba(h, 2.8),
        "orm": png_bytes_from_rgba(orm),
        "em": png_bytes_from_rgba(em) if kind == "glow" else None,
        "dye": png_bytes_from_rgba(dye) if kind in ("plate", "trim", "leather", "cloth") else None,
    }

TEX_CACHE = {}
def get_tex_set(key, kind, base_rgb, trim_rgb=(205, 165, 84), accent_rgb=(90, 26, 22)):
    k = (key, kind, tuple(base_rgb), tuple(trim_rgb), tuple(accent_rgb))
    if k not in TEX_CACHE:
        TEX_CACHE[k] = make_pbr_tex_set(kind, base_rgb, trim_rgb, accent_rgb, size=128)
    return TEX_CACHE[k]

class GlbWriter:
    def __init__(self, skinned=True):
        self.skinned = skinned
        self.primitives = []
        self.materials = {}
        self.mat_order = []

    def ensure_mat(self, name, kind, base_rgb, trim_rgb=(205, 165, 84), accent_rgb=(90, 26, 22),
                   alpha_mode="OPAQUE", double_sided=False, shading_model="standard", hide_mask=0,
                   metallic=0.0, roughness=1.0, emissive=(0.0, 0.0, 0.0)):
        if name not in self.materials:
            tex = get_tex_set(name, kind, base_rgb, trim_rgb, accent_rgb)
            self.materials[name] = {
                "idx": len(self.mat_order),
                "name": name,
                "tex": tex,
                "alphaMode": alpha_mode,
                "doubleSided": double_sided,
                "shadingModel": shading_model,
                "hideBodyMask": hide_mask,
                "metallic": metallic,
                "roughness": roughness,
                "emissive": emissive,
            }
            self.mat_order.append(name)
        return self.materials[name]

    def new_prim(self, mat_name, body_region=""):
        prim = {"mat": mat_name, "region": body_region, "pos": [], "nrm": [], "uv": [], "col": [], "jnt": [], "wgt": [], "idx": []}
        self.primitives.append(prim)
        return prim

    @staticmethod
    def add_vert(pr, p, n, uv, ao=1.0, jnt=(0, 0, 0, 0), wgt=(1.0, 0.0, 0.0, 0.0)):
        idx = len(pr["pos"])
        nv = np.asarray(n, dtype=np.float32)
        ln = float(np.linalg.norm(nv))
        nv = (nv / ln) if ln > 1e-7 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        pr["pos"].append(np.asarray(p, dtype=np.float32))
        pr["nrm"].append(nv)
        pr["uv"].append(np.asarray(uv, dtype=np.float32))
        pr["col"].append(np.array([1.0, 1.0, 1.0, float(ao)], dtype=np.float32))
        pr["jnt"].append(tuple(int(x) for x in jnt))
        pr["wgt"].append(tuple(float(x) for x in wgt))
        return idx

    def add_loft(self, pr, rings, segs=16, cap_bottom=True, cap_top=True, skin_fn=None, ao_fn=None):
        n_rings = len(rings)
        grid = []
        for ri, ring in enumerate(rings):
            v_coord = float(ri) / max(1, n_rings - 1)
            row = []
            cx, cy, cz, rx, rz, tilt = ring
            for si in range(segs + 1):
                u_coord = float(si) / float(segs)
                ang = 2.0 * math.pi * u_coord
                ca, sa = math.cos(ang), math.sin(ang)
                px = cx + rx * sa
                pz = cz + rz * ca
                py = cy + tilt * ca
                nx = sa / max(rx, 1e-4)
                nz = ca / max(rz, 1e-4)
                ny = 0.0
                jnt, wgt = skin_fn((px, py, pz)) if skin_fn else ((0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
                ao = ao_fn((px, py, pz)) if ao_fn else 1.0
                row.append(self.add_vert(pr, (px, py, pz), (nx, ny, nz), (u_coord, v_coord), ao, jnt, wgt))
            grid.append(row)
        for ri in range(n_rings - 1):
            for si in range(segs):
                a, b = grid[ri][si], grid[ri][si + 1]
                c, d = grid[ri + 1][si + 1], grid[ri + 1][si]
                pr["idx"].extend([a, b, c, a, c, d])
        if cap_bottom and n_rings > 0:
            cx, cy, cz, _, _, _ = rings[0]
            jnt, wgt = skin_fn((cx, cy, cz)) if skin_fn else ((0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
            cidx = self.add_vert(pr, (cx, cy, cz), (0, -1, 0), (0.5, 0.0), 0.85, jnt, wgt)
            for si in range(segs):
                pr["idx"].extend([cidx, grid[0][si + 1], grid[0][si]])
        if cap_top and n_rings > 0:
            cx, cy, cz, _, _, _ = rings[-1]
            jnt, wgt = skin_fn((cx, cy, cz)) if skin_fn else ((0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
            cidx = self.add_vert(pr, (cx, cy, cz), (0, 1, 0), (0.5, 1.0), 0.95, jnt, wgt)
            for si in range(segs):
                pr["idx"].extend([cidx, grid[-1][si], grid[-1][si + 1]])

    def add_tube(self, pr, bone_idx, y0, y1, r0, r1, segs=12, z_scale=1.0, x_off=0.0, z_off=0.0,
                 cap0=True, cap1=True, skin_fn=None):
        bm = BIND_BONES[bone_idx]
        steps = 4
        rings = []
        for k in range(steps + 1):
            t = float(k) / steps
            y = y0 + (y1 - y0) * t
            r = r0 + (r1 - r0) * t
            rings.append((x_off, y, z_off, r, r * z_scale))
        grid = []
        for ri, (cx, cy, cz, rx, rz) in enumerate(rings):
            v_coord = float(ri) / steps
            row = []
            for si in range(segs + 1):
                u_coord = float(si) / segs
                ang = 2.0 * math.pi * u_coord
                lp = (cx + rx * math.sin(ang), cy, cz + rz * math.cos(ang))
                ln = (math.sin(ang) / max(rx, 1e-4), 0.0, math.cos(ang) / max(rz, 1e-4))
                wp = xf_pt(bm, lp)
                wn = xf_dir(bm, ln)
                if skin_fn:
                    jnt, wgt = skin_fn(wp, bone_idx)
                else:
                    jnt, wgt = ((bone_idx, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
                row.append(self.add_vert(pr, wp, wn, (u_coord, v_coord), 0.96, jnt, wgt))
            grid.append(row)
        for ri in range(steps):
            for si in range(segs):
                a, b = grid[ri][si], grid[ri][si + 1]
                c, d = grid[ri + 1][si + 1], grid[ri + 1][si]
                pr["idx"].extend([a, b, c, a, c, d])
        if cap0:
            wp = xf_pt(bm, (x_off, y0, z_off))
            wn = xf_dir(bm, (0, -1, 0))
            jnt, wgt = skin_fn(wp, bone_idx) if skin_fn else ((bone_idx, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
            ci = self.add_vert(pr, wp, wn, (0.5, 0.0), 0.85, jnt, wgt)
            for si in range(segs):
                pr["idx"].extend([ci, grid[0][si + 1], grid[0][si]])
        if cap1:
            wp = xf_pt(bm, (x_off, y1, z_off))
            wn = xf_dir(bm, (0, 1, 0))
            jnt, wgt = skin_fn(wp, bone_idx) if skin_fn else ((bone_idx, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
            ci = self.add_vert(pr, wp, wn, (0.5, 1.0), 0.95, jnt, wgt)
            for si in range(segs):
                pr["idx"].extend([ci, grid[-1][si], grid[-1][si + 1]])

    def add_box(self, pr, center, size, rot=None, bone=None, ao=0.95, skin_fn=None):
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        bm = BIND_BONES[bone] if bone is not None else np.eye(4, dtype=np.float32)
        rm = rot if rot is not None else np.eye(4, dtype=np.float32)
        xf = bm @ trans_m(*center) @ rm
        faces = [
            ((0, 0, 1),  ((-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz))),
            ((0, 0, -1), ((hx, -hy, -hz), (-hx, -hy, -hz), (-hx, hy, -hz), (hx, hy, -hz))),
            ((1, 0, 0),  ((hx, -hy, hz), (hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz))),
            ((-1, 0, 0), ((-hx, -hy, -hz), (-hx, -hy, hz), (-hx, hy, hz), (-hx, hy, -hz))),
            ((0, 1, 0),  ((-hx, hy, hz), (hx, hy, hz), (hx, hy, -hz), (-hx, hy, -hz))),
            ((0, -1, 0), ((-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz), (-hx, -hy, hz))),
        ]
        uvs = ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0))
        for n, pts in faces:
            wn = xf_dir(xf, n)
            base = len(pr["pos"])
            for pt, uv in zip(pts, uvs):
                wp = xf_pt(xf, pt)
                if skin_fn:
                    jnt, wgt = skin_fn(wp)
                elif bone is not None:
                    jnt, wgt = (bone, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)
                else:
                    jnt, wgt = (0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)
                self.add_vert(pr, wp, wn, uv, ao, jnt, wgt)
            pr["idx"].extend([base, base + 1, base + 2, base, base + 2, base + 3])

    def add_sphere(self, pr, center, radii, segs=16, rings=10, bone=None, ao=0.96, skin_fn=None):
        bm = BIND_BONES[bone] if bone is not None else np.eye(4, dtype=np.float32)
        rx, ry, rz = radii
        cx, cy, cz = center
        grid = []
        for r in range(rings + 1):
            v_c = float(r) / rings
            phi = math.pi * v_c
            sp, cp = math.sin(phi), math.cos(phi)
            row = []
            for s in range(segs + 1):
                u_c = float(s) / segs
                th = 2.0 * math.pi * u_c
                lx, ly, lz = rx * sp * math.sin(th), ry * cp, rz * sp * math.cos(th)
                wp = xf_pt(bm, (cx + lx, cy + ly, cz + lz))
                wn = xf_dir(bm, (lx / max(rx * rx, 1e-5), ly / max(ry * ry, 1e-5), lz / max(rz * rz, 1e-5)))
                if skin_fn:
                    jnt, wgt = skin_fn(wp)
                elif bone is not None:
                    jnt, wgt = (bone, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)
                else:
                    jnt, wgt = (0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)
                row.append(self.add_vert(pr, wp, wn, (u_c, v_c), ao, jnt, wgt))
            grid.append(row)
        for r in range(rings):
            for s in range(segs):
                a, b = grid[r][s], grid[r][s + 1]
                c, d = grid[r + 1][s + 1], grid[r + 1][s]
                pr["idx"].extend([a, c, b, a, d, c])

    def add_card(self, pr, pts_row_a, pts_row_b, bone=HEAD, ao=0.92):
        bm = BIND_BONES[bone]
        n_seg = len(pts_row_a) - 1
        row_a_idx, row_b_idx = [], []
        for k in range(n_seg + 1):
            u = float(k) / max(1, n_seg)
            pa, pb = pts_row_a[k], pts_row_b[k]
            edge = np.asarray(pb) - np.asarray(pa)
            fwd = np.array([0, 0, 1], dtype=np.float32) if k == n_seg else (np.asarray(pts_row_a[k + 1]) - np.asarray(pa))
            n = np.cross(fwd, edge)
            if np.linalg.norm(n) < 1e-6:
                n = np.array([0.0, 0.0, 1.0], dtype=np.float32)
            row_a_idx.append(self.add_vert(pr, xf_pt(bm, pa), xf_dir(bm, n), (0.15, u), ao, (bone, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)))
            row_b_idx.append(self.add_vert(pr, xf_pt(bm, pb), xf_dir(bm, n), (0.85, u), ao, (bone, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)))
        for k in range(n_seg):
            a, b = row_a_idx[k], row_b_idx[k]
            c, d = row_b_idx[k + 1], row_a_idx[k + 1]
            pr["idx"].extend([a, b, c, a, c, d])

    def save_glb(self, path):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        bin_buf = bytearray()
        buffer_views = []
        accessors = []
        images = []
        textures = []
        materials = []

        def add_blob(raw_bytes, target=None):
            while len(bin_buf) % 4 != 0:
                bin_buf.append(0)
            off = len(bin_buf)
            bin_buf.extend(raw_bytes)
            bv = {"buffer": 0, "byteOffset": off, "byteLength": len(raw_bytes)}
            if target is not None:
                bv["target"] = target
            idx = len(buffer_views)
            buffer_views.append(bv)
            return idx

        def add_acc(arr, ctype, atype, target=None, minmax=False):
            bv = add_blob(arr.tobytes(), target)
            acc = {"bufferView": bv, "componentType": ctype, "count": int(len(arr)), "type": atype}
            if minmax and len(arr) > 0:
                acc["min"] = [float(x) for x in arr.min(axis=0)]
                acc["max"] = [float(x) for x in arr.max(axis=0)]
            idx = len(accessors)
            accessors.append(acc)
            return idx

        def add_png_tex(png_data):
            if png_data is None:
                return None
            bv = add_blob(png_data)
            img_idx = len(images)
            images.append({"bufferView": bv, "mimeType": "image/png"})
            tex_idx = len(textures)
            textures.append({"source": img_idx})
            return tex_idx

        for mname in self.mat_order:
            m = self.materials[mname]
            t = m["tex"]
            bc_t = add_png_tex(t["bc"])
            nm_t = add_png_tex(t["nm"])
            orm_t = add_png_tex(t["orm"])
            em_t = add_png_tex(t["em"])
            dye_t = add_png_tex(t["dye"])
            mat_obj = {
                "name": m["name"],
                "pbrMetallicRoughness": {
                    "baseColorFactor": [1.0, 1.0, 1.0, 1.0],
                    "metallicFactor": float(m["metallic"]),
                    "roughnessFactor": float(m["roughness"]),
                    "baseColorTexture": {"index": bc_t},
                    "metallicRoughnessTexture": {"index": orm_t},
                },
                "normalTexture": {"index": nm_t, "scale": 1.0},
                "occlusionTexture": {"index": orm_t, "strength": 1.0},
                "alphaMode": m["alphaMode"],
                "doubleSided": m["doubleSided"],
                "extras": {
                    "shadingModel": m["shadingModel"],
                    "hideBodyMask": int(m["hideBodyMask"]),
                },
            }
            if m["alphaMode"] == "MASK":
                mat_obj["alphaCutoff"] = 0.48
            if em_t is not None:
                mat_obj["emissiveTexture"] = {"index": em_t}
                mat_obj["emissiveFactor"] = list(m["emissive"])
            if dye_t is not None:
                mat_obj["extras"]["dyeMaskTexture"] = dye_t
            materials.append(mat_obj)

        nodes = []
        meshes = []
        skin_idx = None
        if self.skinned:
            joint_nodes = []
            for bi, (bname, parent, off, rz) in enumerate(BONE_SPECS):
                q = (0.0, 0.0, math.sin(rz * 0.5), math.cos(rz * 0.5))
                nd = {"name": bname, "translation": [float(off[0]), float(off[1]), float(off[2])], "rotation": [float(q[0]), float(q[1]), float(q[2]), float(q[3])]}
                joint_nodes.append(nd)
            for bi, (_, parent, _, _) in enumerate(BONE_SPECS):
                if parent >= 0:
                    joint_nodes[parent].setdefault("children", []).append(bi)
            nodes.extend(joint_nodes)
            ibms = np.array([np.linalg.inv(bm).T for bm in BIND_BONES], dtype=np.float32)
            ibm_acc = add_acc(ibms, 5126, "MAT4")
            skins = [{"joints": list(range(len(BONE_SPECS))), "inverseBindMatrices": ibm_acc}]
            skin_idx = 0
        else:
            skins = []

        scene_nodes = [0] if self.skinned else []
        for pr in self.primitives:
            if not pr["idx"]:
                continue
            pos = np.array(pr["pos"], dtype=np.float32)
            nrm = np.array(pr["nrm"], dtype=np.float32)
            uv = np.array(pr["uv"], dtype=np.float32)
            col = np.array(pr["col"], dtype=np.float32)
            idx = np.array(pr["idx"], dtype=np.uint32)
            attrs = {
                "POSITION": add_acc(pos, 5126, "VEC3", 34962, True),
                "NORMAL": add_acc(nrm, 5126, "VEC3", 34962),
                "TEXCOORD_0": add_acc(uv, 5126, "VEC2", 34962),
                "COLOR_0": add_acc(col, 5126, "VEC4", 34962),
            }
            if self.skinned:
                jnt = np.array(pr["jnt"], dtype=np.uint8)
                wgt = np.array(pr["wgt"], dtype=np.float32)
                attrs["JOINTS_0"] = add_acc(jnt, 5121, "VEC4", 34962)
                attrs["WEIGHTS_0"] = add_acc(wgt, 5126, "VEC4", 34962)
            idx_acc = add_acc(idx, 5125, "SCALAR", 34963)
            mesh_idx = len(meshes)
            meshes.append({"primitives": [{"attributes": attrs, "indices": idx_acc, "material": self.materials[pr["mat"]]["idx"]}]})
            node = {"name": pr["region"] or pr["mat"], "mesh": mesh_idx}
            if skin_idx is not None:
                node["skin"] = skin_idx
            if pr["region"]:
                node["extras"] = {"bodyRegion": pr["region"]}
            node_idx = len(nodes)
            nodes.append(node)
            scene_nodes.append(node_idx)

        gltf = {
            "asset": {"version": "2.0", "generator": "MMAIRPG Custom Asset Author"},
            "scene": 0,
            "scenes": [{"nodes": scene_nodes}],
            "nodes": nodes,
            "meshes": meshes,
            "materials": materials,
            "textures": textures,
            "images": images,
            "accessors": accessors,
            "bufferViews": buffer_views,
            "buffers": [{"byteLength": len(bin_buf)}],
        }
        if skins:
            gltf["skins"] = skins

        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "
        while len(bin_buf) % 4 != 0:
            bin_buf.append(0)
        total = 12 + 8 + len(json_bytes) + 8 + len(bin_buf)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total))
            f.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
            f.write(json_bytes)
            f.write(struct.pack("<II", len(bin_buf), 0x004E4942))
            f.write(bin_buf)

def pair_skin(b0, b1, w1):
    w1 = max(0.0, min(1.0, float(w1)))
    return ((b0, b1, 0, 0), (1.0 - w1, w1, 0.0, 0.0))

def torso_skin(p):
    y = p[1]
    if y < 1.00:
        return pair_skin(PELVIS, SPINE, 0.0)
    if y < 1.12:
        return pair_skin(PELVIS, SPINE, (y - 1.00) / 0.12)
    if y < 1.32:
        return pair_skin(SPINE, CHEST, (y - 1.12) / 0.20)
    if y < 1.56:
        return pair_skin(CHEST, NECK, (y - 1.32) / 0.24)
    return pair_skin(NECK, HEAD, min(1.0, (y - 1.56) / 0.08))

def skirt_skin(p):
    y = p[1]
    if y >= 1.01:
        return torso_skin(p)
    t_leg = min(1.0, max(0.0, (1.01 - y) / 0.38)) * 0.55
    side = min(1.0, max(0.0, abs(p[0]) / 0.09))
    return pair_skin(PELVIS, THIGH_L if p[0] >= 0 else THIGH_R, t_leg * side)

def build_human_body(female):
    w = GlbWriter(skinned=True)
    skin_rgb = (224, 178, 152) if female else (206, 160, 134)
    w.ensure_mat("skin", "skin", skin_rgb, shading_model="skin", roughness=0.58)
    w.ensure_mat("eyes", "eyes", (78, 128, 175) if female else (96, 138, 165), shading_model="skin", roughness=0.14)
    w.ensure_mat("underwear", "cloth", (34, 30, 32), (170, 135, 70), (24, 20, 22), roughness=0.82)

    s_w = 0.88 if female else 1.12
    # Head + neck + eyes (always visible)
    pr_head = w.new_prim("skin", "head")
    w.add_tube(pr_head, NECK, -0.02, 0.10, 0.052 if female else 0.064, 0.048 if female else 0.060, segs=12)
    w.add_sphere(pr_head, (0.0, 0.095, 0.008), (0.082 if female else 0.090, 0.105, 0.095), segs=18, rings=12, bone=HEAD)
    w.add_box(pr_head, (0.0, 0.088, 0.096), (0.020, 0.036, 0.022), bone=HEAD)
    pr_eyes = w.new_prim("eyes", "eyes")
    for sx in (-0.031, 0.031):
        w.add_sphere(pr_eyes, (sx, 0.102, 0.080), (0.014, 0.014, 0.014), segs=10, rings=8, bone=HEAD)

    pr_scalp = w.new_prim("skin", "scalp")
    w.add_sphere(pr_scalp, (0.0, 0.125, -0.005), (0.081 if female else 0.088, 0.082, 0.092), segs=14, rings=8, bone=HEAD)

    # Torso + underwear
    pr_torso = w.new_prim("skin", "torso")
    rings = [
        (0.0, 0.94, 0.0, 0.145 if female else 0.140, 0.102, 0.0),
        (0.0, 1.03, 0.0, 0.156 if female else 0.148, 0.108, 0.0),
        (0.0, 1.16, 0.0, 0.112 if female else 0.138, 0.088 if female else 0.102, 0.0),
        (0.0, 1.32, 0.008, 0.136 if female else 0.168, 0.102 if female else 0.116, 0.0),
        (0.0, 1.46, 0.0, 0.155 if female else 0.195, 0.098 if female else 0.118, 0.0),
        (0.0, 1.56, -0.004, 0.092 if female else 0.115, 0.072, 0.0),
    ]
    w.add_loft(pr_torso, rings, segs=18, skin_fn=torso_skin)
    if female:
        for sx in (-0.062, 0.062):
            w.add_sphere(pr_torso, (sx, 1.37, 0.092), (0.058, 0.056, 0.056), segs=14, rings=10, skin_fn=torso_skin)

    # Arms, forearms, hands
    pr_ua = w.new_prim("skin", "upper_arms")
    pr_fa = w.new_prim("skin", "forearms")
    pr_ha = w.new_prim("skin", "hands")
    for ua, fa, ha in ((UPPERARM_L, FOREARM_L, HAND_L), (UPPERARM_R, FOREARM_R, HAND_R)):
        w.add_tube(pr_ua, ua, -0.29, 0.02, 0.042 * s_w, 0.054 * s_w, segs=12)
        w.add_tube(pr_fa, fa, -0.26, 0.01, 0.031 * s_w, 0.042 * s_w, segs=12)
        w.add_box(pr_ha, (0.0, -0.055, 0.0), (0.042 * s_w, 0.105, 0.028 * s_w), bone=ha)

    # Thighs, shins, feet
    pr_th = w.new_prim("skin", "thighs")
    pr_sh = w.new_prim("skin", "shins")
    pr_ft = w.new_prim("skin", "feet")
    for th, sh, ft in ((THIGH_L, SHIN_L, FOOT_L), (THIGH_R, SHIN_R, FOOT_R)):
        w.add_tube(pr_th, th, -0.44, 0.02, 0.054 * (1.06 if female else 1.02), 0.088 * (1.08 if female else 1.02), segs=14)
        w.add_tube(pr_sh, sh, -0.43, 0.01, 0.036, 0.052, segs=12)
        w.add_box(pr_ft, (0.0, -0.045, 0.048), (0.072, 0.055, 0.185), bone=ft)

    # Minimal underwear wrap
    pr_uw = w.new_prim("underwear", "torso")
    w.add_loft(pr_uw, [(0.0, 0.94, 0.0, 0.150 if female else 0.144, 0.106, 0.0),
                       (0.0, 1.04, 0.0, 0.159 if female else 0.151, 0.110, 0.0)], segs=16, cap_bottom=False, cap_top=False, skin_fn=torso_skin)

    w.save_glb(os.path.join(ASSETS, "bodies", "human_f.glb" if female else "human_m.glb"))

def build_nonhuman_body(name, skin_rgb, metallic=0.0):
    w = GlbWriter(skinned=True)
    kind = "plate" if metallic > 0.5 else "skin"
    w.ensure_mat(name, kind, skin_rgb, (195, 152, 72), metallic=metallic, roughness=0.42 if metallic > 0.5 else 0.65)
    w.ensure_mat("eyes", "glow", (110, 210, 255), emissive=(1.6, 2.2, 3.0))
    pr = w.new_prim(name, "body")
    w.add_sphere(pr, (0.0, 0.09, 0.01), (0.09, 0.10, 0.10), segs=14, rings=10, bone=HEAD)
    for sx in (-0.032, 0.032):
        w.add_sphere(w.new_prim("eyes", "eyes"), (sx, 0.10, 0.085), (0.014, 0.014, 0.014), segs=8, rings=6, bone=HEAD)
    w.add_loft(pr, [(0.0, 0.94, 0.0, 0.15, 0.11, 0.0), (0.0, 1.25, 0.0, 0.16, 0.12, 0.0), (0.0, 1.50, 0.0, 0.19, 0.12, 0.0)], segs=16, skin_fn=torso_skin)
    for ua, fa, ha in ((UPPERARM_L, FOREARM_L, HAND_L), (UPPERARM_R, FOREARM_R, HAND_R)):
        w.add_tube(pr, ua, -0.29, 0.02, 0.048, 0.058)
        w.add_tube(pr, fa, -0.26, 0.01, 0.036, 0.048)
        w.add_box(pr, (0, -0.05, 0), (0.05, 0.11, 0.04), bone=ha)
    for th, sh, ft in ((THIGH_L, SHIN_L, FOOT_L), (THIGH_R, SHIN_R, FOOT_R)):
        w.add_tube(pr, th, -0.44, 0.02, 0.06, 0.09)
        w.add_tube(pr, sh, -0.43, 0.01, 0.042, 0.058)
        w.add_box(pr, (0, -0.045, 0.05), (0.08, 0.06, 0.19), bone=ft)
    w.save_glb(os.path.join(ASSETS, "bodies", f"{name}.glb"))

def add_armor_piece_geometry(w, cls, slot, slug, female):
    # Class palettes matching docs/concept/classes_turnaround_all.png
    palettes = {
        "schuetze":  {"cloth": (118, 42, 32),  "cloth2": (52, 42, 38), "leather": (82, 52, 34), "plate": (74, 62, 54), "trim": (214, 168, 86), "glow": (90, 195, 255)},
        "bollwerk":  {"cloth": (48, 42, 38),   "cloth2": (36, 36, 40), "leather": (64, 46, 34), "plate": (82, 74, 66), "trim": (222, 178, 92), "glow": (255, 178, 72)},
        "feldscher": {"cloth": (212, 204, 188),"cloth2": (132, 32, 28),"leather": (92, 58, 38), "plate": (88, 78, 68), "trim": (214, 172, 88), "glow": (95, 210, 255)},
        "klinge":    {"cloth": (44, 38, 40),   "cloth2": (138, 28, 26),"leather": (66, 44, 34), "plate": (70, 64, 66), "trim": (205, 162, 82), "glow": (95, 195, 255)},
    }[cls]

    m_cloth = w.ensure_mat(f"{cls}_cloth", "cloth", palettes["cloth"], palettes["trim"], palettes["cloth2"], roughness=0.78)
    m_leather = w.ensure_mat(f"{cls}_leather", "leather", palettes["leather"], palettes["trim"], palettes["cloth2"], roughness=0.48)
    m_plate = w.ensure_mat(f"{cls}_plate", "plate", palettes["plate"], palettes["trim"], palettes["cloth2"], metallic=0.88, roughness=0.34)
    m_trim = w.ensure_mat(f"{cls}_trim", "trim", palettes["trim"], palettes["trim"], metallic=0.95, roughness=0.26)
    m_glow = w.ensure_mat(f"{cls}_glow", "glow", palettes["glow"], emissive=(2.2, 2.5, 3.2))

    s_w = 0.88 if female else 1.10
    pr_c = w.new_prim(m_cloth["name"])
    pr_l = w.new_prim(m_leather["name"])
    pr_p = w.new_prim(m_plate["name"])
    pr_t = w.new_prim(m_trim["name"])
    pr_g = w.new_prim(m_glow["name"])

    if slot == "head":
        if "hat" in slug:
            brim_r = 0.24 if "wide" in slug else 0.21
            w.add_loft(pr_l, [(0.0, 0.145, 0.0, brim_r, brim_r, 0.0), (0.0, 0.155, 0.0, brim_r, brim_r, 0.01)], segs=22,
                       skin_fn=lambda p: ((HEAD, 0, 0, 0), (1.0, 0, 0, 0)))
            # Apply head bone matrix explicitly via sphere/tube
            pr_l["pos"].clear(); pr_l["nrm"].clear(); pr_l["uv"].clear(); pr_l["col"].clear(); pr_l["jnt"].clear(); pr_l["wgt"].clear(); pr_l["idx"].clear()
            w.add_tube(pr_l, HEAD, 0.145, 0.157, brim_r, brim_r, segs=22)
            w.add_tube(pr_l, HEAD, 0.155, 0.255, 0.105, 0.088, segs=18)
            w.add_tube(pr_t, HEAD, 0.158, 0.178, 0.108, 0.108, segs=18)
            if "masked" in slug:
                w.add_box(pr_c, (0.0, 0.045, 0.082), (0.12, 0.055, 0.05), bone=HEAD)
        elif "helm" in slug:
            w.add_sphere(pr_p, (0.0, 0.115, 0.0), (0.112, 0.128, 0.120), segs=18, rings=12, bone=HEAD)
            w.add_box(pr_t, (0.0, 0.115, 0.105), (0.025, 0.12, 0.03), bone=HEAD)
            w.add_box(pr_g, (0.0, 0.11, 0.115), (0.08, 0.015, 0.01), bone=HEAD)
            if "juggernaut" in slug:
                w.add_box(pr_t, (0.0, 0.25, -0.01), (0.026, 0.09, 0.18), bone=HEAD)
        elif "circlet" in slug:
            w.add_tube(pr_t, HEAD, 0.135, 0.165, 0.092, 0.095, segs=18)
            for sx in (-0.09, 0.09):
                w.add_box(pr_p, (sx, 0.18, -0.02), (0.016, 0.075, 0.06), rot=rot_z(sx * 2.5), bone=HEAD)
        elif "goggles" in slug:
            w.add_tube(pr_l, HEAD, 0.135, 0.155, 0.090, 0.090, segs=16)
            for sx in (-0.036, 0.036):
                w.add_tube(pr_t, HEAD, 0.145, 0.165, 0.022, 0.022, segs=12, x_off=sx, z_off=0.082)
                w.add_sphere(pr_g, (sx, 0.155, 0.096), (0.016, 0.016, 0.008), segs=10, rings=6, bone=HEAD)
        elif "plague" in slug:
            w.add_sphere(pr_l, (0.0, 0.105, 0.0), (0.105, 0.118, 0.110), segs=16, rings=10, bone=HEAD)
            w.add_box(pr_t, (0.0, 0.075, 0.135), (0.045, 0.042, 0.12), rot=rot_x(0.28), bone=HEAD)
            for sx in (-0.035, 0.035):
                w.add_sphere(pr_g, (sx, 0.115, 0.096), (0.018, 0.018, 0.012), segs=10, rings=6, bone=HEAD)
        else:
            w.add_sphere(pr_c, (0.0, 0.118, -0.012), (0.108, 0.125, 0.125), segs=16, rings=10, bone=HEAD)
            w.add_box(pr_l, (0.0, 0.048, 0.086), (0.115, 0.055, 0.045), bone=HEAD)

    elif slot == "shoulders":
        big = 1.32 if cls == "bollwerk" else 1.05
        for side, bn in ((1.0, SHOULDER_L), (-1.0, SHOULDER_R)):
            if "asym" in slug and side < 0:
                continue
            if "coil" in slug:
                w.add_tube(pr_t, bn, -0.02, 0.13, 0.055, 0.048, segs=12, x_off=side * 0.04)
                w.add_sphere(pr_g, (side * 0.04, 0.14, 0.0), (0.038, 0.038, 0.038), segs=10, rings=8, bone=bn)
            else:
                for lame in range(3):
                    sc = 1.0 - lame * 0.12
                    w.add_sphere(pr_p, (side * (0.045 + lame * 0.012), 0.04 - lame * 0.045, 0.0),
                                 (0.088 * big * sc, 0.055 * big * sc, 0.098 * big * sc), segs=12, rings=8, bone=bn)
                    w.add_box(pr_t, (side * (0.065 + lame * 0.01), 0.055 - lame * 0.045, 0.0),
                              (0.08 * big * sc, 0.018, 0.14 * big * sc), rot=rot_z(-side * 0.35), bone=bn)
                if "wing" in slug or "crest" in slug or "blade" in slug:
                    w.add_box(pr_t, (side * 0.06, 0.11 * big, -0.01), (0.022, 0.12 * big, 0.11 * big),
                              rot=rot_z(-side * 0.45), bone=bn)

    elif slot == "torso":
        open_front = cls in ("schuetze", "feldscher")
        armor_target = pr_p if cls == "bollwerk" else (pr_l if cls == "klinge" else pr_c)
        if female:
            w.add_loft(armor_target, [
                (0.0, 0.95, 0.0, 0.162, 0.118, 0.0),
                (0.0, 1.15, 0.0, 0.128, 0.098, 0.0),
                (0.0, 1.35, 0.014, 0.162, 0.126, 0.0),
                (0.0, 1.50, 0.002, 0.168, 0.114, 0.0),
                (0.0, 1.58, 0.0, 0.096, 0.080, 0.0),
            ], segs=20, cap_bottom=False, cap_top=False, skin_fn=torso_skin)
            w.add_loft(pr_t, [(0.0, 0.96, 0.0, 0.168, 0.124, 0.0), (0.0, 1.04, 0.0, 0.170, 0.126, 0.0)],
                       segs=20, cap_bottom=False, cap_top=False, skin_fn=torso_skin)
            w.add_box(pr_t, (0.0, 1.00, 0.124), (0.056, 0.056, 0.022), bone=None, skin_fn=torso_skin)
            w.add_sphere(pr_g, (0.0, 1.37, 0.126), (0.022, 0.022, 0.014), segs=10, rings=8, bone=None, skin_fn=torso_skin)
            w.add_loft(pr_c if cls != "klinge" else pr_l, [
                (0.0, 0.44 if open_front else 0.54, -0.03, 0.24, 0.18, 0.0),
                (0.0, 0.72, -0.02, 0.20, 0.15, 0.0),
                (0.0, 0.98, 0.0, 0.166, 0.122, 0.0),
            ], segs=18, cap_bottom=False, cap_top=False, skin_fn=skirt_skin)
        else:
            w.add_loft(armor_target, [
                (0.0, 0.95, 0.0, 0.168 * s_w, 0.122, 0.0),
                (0.0, 1.15, 0.0, 0.152 * s_w, 0.114, 0.0),
                (0.0, 1.34, 0.010, 0.184 * s_w, 0.132, 0.0),
                (0.0, 1.50, 0.0, 0.198 * s_w, 0.128, 0.0),
                (0.0, 1.58, 0.0, 0.106 * s_w, 0.088, 0.0),
            ], segs=20, cap_bottom=False, cap_top=False, skin_fn=torso_skin)
            w.add_loft(pr_t, [(0.0, 0.96, 0.0, 0.178 * s_w, 0.128, 0.0), (0.0, 1.04, 0.0, 0.180 * s_w, 0.130, 0.0)],
                       segs=20, cap_bottom=False, cap_top=False, skin_fn=torso_skin)
            w.add_box(pr_t, (0.0, 1.00, 0.128), (0.065, 0.065, 0.024), bone=None, skin_fn=torso_skin)
            w.add_sphere(pr_g, (0.0, 1.36, 0.128), (0.026, 0.026, 0.015), segs=10, rings=8, bone=None, skin_fn=torso_skin)
            if cls in ("schuetze", "feldscher", "bollwerk"):
                w.add_loft(pr_c, [
                    (0.0, 0.38 if open_front else 0.56, -0.02, 0.26 * s_w, 0.21, 0.0),
                    (0.0, 0.68, -0.01, 0.22 * s_w, 0.17, 0.0),
                    (0.0, 0.98, 0.0, 0.18 * s_w, 0.13, 0.0),
                ], segs=18, cap_bottom=False, cap_top=False, skin_fn=skirt_skin)
        for ua, fa, ha in ((UPPERARM_L, FOREARM_L, HAND_L), (UPPERARM_R, FOREARM_R, HAND_R)):
            w.add_tube(armor_target, ua, -0.29, 0.02, 0.052 * s_w, 0.064 * s_w, segs=12)
            w.add_tube(pr_p if cls == "bollwerk" else pr_l, fa, -0.26, 0.01, 0.040 * s_w, 0.052 * s_w, segs=12)
            w.add_box(pr_l, (0, -0.055, 0), (0.050 * s_w, 0.108, 0.036 * s_w), bone=ha)

    elif slot == "legs":
        mat_pr = pr_p if cls == "bollwerk" else pr_l
        for th, sh in ((THIGH_L, SHIN_L), (THIGH_R, SHIN_R)):
            if "garter" in slug or "cuisse" in slug:
                w.add_tube(pr_l, th, -0.28, -0.20, 0.072, 0.078, segs=14)
                w.add_tube(pr_t, th, -0.26, -0.23, 0.079, 0.079, segs=14)
                w.add_tube(pr_p, sh, -0.35, 0.02, 0.048, 0.064, segs=12)
            else:
                w.add_tube(mat_pr, th, -0.44, 0.02, 0.066 * s_w, 0.098 * s_w, segs=14)
                w.add_tube(mat_pr, sh, -0.32, 0.02, 0.048 * s_w, 0.062 * s_w, segs=12)
                w.add_sphere(pr_t, (0.0, 0.0, 0.060), (0.044, 0.048, 0.034), segs=10, rings=8, bone=sh)

    elif slot == "boots":
        mat_pr = pr_p if cls == "bollwerk" else pr_l
        top_y = 0.20 if ("thigh" in slug or "corsair" in slug) else 0.0
        for th, sh, ft in ((THIGH_L, SHIN_L, FOOT_L), (THIGH_R, SHIN_R, FOOT_R)):
            w.add_tube(mat_pr, sh, -0.43, -0.04, 0.048, 0.064, segs=14)
            w.add_tube(pr_t, sh, -0.10, -0.06, 0.066, 0.066, segs=14)
            if top_y > 0.05:
                w.add_tube(mat_pr, th, -0.44, -0.22, 0.068, 0.078, segs=14)
                w.add_tube(pr_t, th, -0.25, -0.21, 0.080, 0.080, segs=14)
            w.add_box(mat_pr, (0.0, -0.048, 0.052), (0.084, 0.066, 0.205), bone=ft)
            w.add_box(pr_t, (0.0, -0.042, 0.135), (0.076, 0.052, 0.048), bone=ft)

    elif slot == "back":
        w.add_box(pr_p, (0.0, 0.10, -0.175), (0.24, 0.30, 0.14), bone=CHEST)
        for sx in (-0.075, 0.075):
            w.add_tube(pr_t, CHEST, -0.04, 0.26, 0.048, 0.048, segs=12, x_off=sx, z_off=-0.20)
        w.add_sphere(pr_g, (0.0, 0.10, -0.248), (0.046, 0.058, 0.025), segs=12, rings=8, bone=CHEST)

    path = os.path.join(ASSETS, "armor", cls, slot, f"{slug}_{'f' if female else 'm'}.glb")
    w.save_glb(path)

def build_hair_assets():
    styles = ["cropped", "swept_back", "mohawk", "long", "braid", "topknot", "bun", "ponytail", "undercut", "side_part", "curls"]
    for st in styles:
        w = GlbWriter(skinned=True)
        m_hair = w.ensure_mat("hair", "hair", (62, 44, 34), alpha_mode="MASK", double_sided=True, shading_model="hair", roughness=0.45)
        pr = w.new_prim(m_hair["name"])
        # Crown cap
        w.add_sphere(pr, (0.0, 0.132, -0.008), (0.092, 0.088, 0.102), segs=16, rings=8, bone=HEAD)
        # Layered alpha-masked hair cards fanning from crown
        n_cards = 8 if st in ("long", "ponytail", "braid", "curls") else 6
        length_drop = 0.36 if st in ("long", "ponytail", "braid") else (0.14 if st in ("curls", "swept_back") else 0.07)
        for k in range(n_cards):
            ang = -math.pi * 0.65 + (math.pi * 1.30) * float(k) / max(1, n_cards - 1)
            if st == "mohawk":
                ang = (float(k) - n_cards * 0.5) * 0.06
            sx, sz = math.sin(ang) * 0.095, -math.cos(ang) * 0.105
            if st == "topknot" or st == "bun":
                row_a = [(sx * 0.6, 0.21, sz * 0.6 - 0.02), (sx * 0.9, 0.26, sz * 0.9 - 0.05), (sx * 0.5, 0.18 - length_drop * 0.3, sz - 0.07)]
                row_b = [(sx * 0.6 + 0.035, 0.21, sz * 0.6 - 0.01), (sx * 0.9 + 0.04, 0.25, sz * 0.9 - 0.04), (sx * 0.5 + 0.025, 0.18 - length_drop * 0.3, sz - 0.06)]
            else:
                row_a = [(sx * 0.85, 0.17, sz * 0.85), (sx * 1.15, 0.10 - length_drop * 0.45, sz * 1.15), (sx * 1.25, 0.06 - length_drop, sz * 1.25 - 0.03)]
                row_b = [(sx * 0.85 + 0.045, 0.17, sz * 0.85 + 0.01), (sx * 1.15 + 0.05, 0.10 - length_drop * 0.45, sz * 1.15 + 0.01), (sx * 1.25 + 0.035, 0.06 - length_drop, sz * 1.25 - 0.02)]
            w.add_card(pr, row_a, row_b, bone=HEAD)
        w.save_glb(os.path.join(ASSETS, "hair", f"{st}.glb"))

def build_weapons():
    specs = [
        ("sabre", (74, 78, 84), (218, 174, 92), (90, 200, 255)),
        ("cleaver", (68, 70, 74), (208, 162, 82), (255, 165, 65)),
        ("hammer", (78, 74, 68), (222, 176, 90), (255, 175, 70)),
        ("lantern_staff", (92, 62, 40), (222, 176, 90), (95, 215, 255)),
        ("rifle", (76, 52, 38), (215, 172, 88), (90, 205, 255)),
        ("tower_shield", (68, 64, 58), (222, 176, 90), (255, 175, 70)),
    ]
    for name, base_rgb, trim_rgb, glow_rgb in specs:
        w = GlbWriter(skinned=False)
        m_met = w.ensure_mat("metal", "weapon", base_rgb, trim_rgb, metallic=0.92, roughness=0.28)
        m_trm = w.ensure_mat("trim", "trim", trim_rgb, trim_rgb, metallic=0.95, roughness=0.24)
        m_glw = w.ensure_mat("glow", "glow", glow_rgb, emissive=(2.8, 3.2, 3.8))
        pm = w.new_prim(m_met["name"])
        pt = w.new_prim(m_trm["name"])
        pg = w.new_prim(m_glw["name"])
        if name == "rifle":
            w.add_box(pm, (0.0, 0.0, 0.25), (0.05, 0.09, 0.85))
            w.add_box(pt, (0.0, 0.04, 0.55), (0.036, 0.036, 0.65))
            w.add_box(pg, (0.0, 0.04, 0.40), (0.042, 0.042, 0.26))
        elif name == "hammer":
            w.add_box(pm, (0.0, 0.45, 0.0), (0.04, 1.15, 0.04))
            w.add_box(pm, (0.0, 1.02, 0.0), (0.24, 0.22, 0.34))
            w.add_box(pt, (0.0, 1.02, 0.0), (0.26, 0.12, 0.26))
            w.add_sphere(pg, (0.0, 1.02, 0.0), (0.14, 0.09, 0.18), segs=12, rings=8)
        elif name == "tower_shield":
            w.add_box(pm, (0.20, 0.02, 0.06), (0.46, 0.86, 0.05))
            w.add_box(pt, (0.20, 0.02, 0.095), (0.41, 0.80, 0.025))
            w.add_sphere(pg, (0.20, 0.10, 0.11), (0.08, 0.11, 0.03), segs=12, rings=8)
        elif name == "lantern_staff":
            w.add_box(pm, (0.0, 0.48, 0.0), (0.036, 1.55, 0.036))
            w.add_box(pt, (0.0, 1.32, 0.0), (0.14, 0.22, 0.14))
            w.add_sphere(pg, (0.0, 1.32, 0.0), (0.075, 0.095, 0.075), segs=12, rings=8)
        else:
            w.add_box(pt, (0.0, 0.0, 0.0), (0.036, 0.18, 0.04))
            w.add_box(pt, (0.0, 0.10, 0.0), (0.16, 0.025, 0.045))
            w.add_box(pm, (0.0, 0.48, 0.0), (0.045 if name == "sabre" else 0.095, 0.74, 0.016))
            w.add_box(pg, (0.0, 0.44, 0.0), (0.016, 0.56, 0.020))
        w.save_glb(os.path.join(ASSETS, "weapons", f"{name}.glb"))

def build_walker_and_bosses():
    w = GlbWriter(skinned=False)
    pm = w.new_prim(w.ensure_mat("iron", "plate", (68, 70, 76), (212, 168, 88), metallic=0.90, roughness=0.38)["name"])
    pt = w.new_prim(w.ensure_mat("brass", "trim", (212, 168, 88), (212, 168, 88), metallic=0.95, roughness=0.25)["name"])
    pg = w.new_prim(w.ensure_mat("core", "glow", (255, 165, 65), emissive=(3.0, 2.2, 1.2))["name"])
    w.add_box(pm, (0.0, 0.0, 0.0), (2.4, 2.8, 2.2))
    w.add_box(pt, (0.0, 1.5, 0.0), (2.6, 0.5, 2.4))
    w.add_sphere(pg, (0.0, 0.2, 1.15), (0.55, 0.55, 0.25), segs=14, rings=10)
    w.save_glb(os.path.join(ASSETS, "characters", "street_walker.glb"))

    for bi, gcol in enumerate(((85, 225, 185), (255, 130, 55), (95, 195, 255))):
        wb = GlbWriter(skinned=False)
        bm = wb.new_prim(wb.ensure_mat("iron", "plate", (58, 62, 68), (205, 162, 82), metallic=0.92, roughness=0.36)["name"])
        bt = wb.new_prim(wb.ensure_mat("brass", "trim", (205, 162, 82), (205, 162, 82), metallic=0.95, roughness=0.25)["name"])
        bg = wb.new_prim(wb.ensure_mat("aether", "glow", gcol, emissive=(2.8, 3.2, 3.4))["name"])
        wb.add_box(bm, (0.0, 1.8, 0.0), (1.8, 2.6, 1.4))
        wb.add_box(bt, (0.0, 3.2, 0.0), (1.1, 0.9, 1.0))
        wb.add_sphere(bg, (0.0, 2.0, 0.72), (0.38, 0.48, 0.20), segs=12, rings=8)
        wb.save_glb(os.path.join(ASSETS, "characters", f"raid_boss_{bi}.glb"))

def main():
    build_human_body(False)
    build_human_body(True)
    build_nonhuman_body("automaton", (152, 134, 102), metallic=0.88)
    build_nonhuman_body("ratfolk", (118, 94, 78), metallic=0.0)
    build_hair_assets()
    build_weapons()
    build_walker_and_bosses()

    catalog = [
        ("schuetze", "head", "gunner_hat"), ("schuetze", "head", "masked_gunner_hat"), ("schuetze", "head", "wide_hat"),
        ("schuetze", "shoulders", "crested_pauldrons"), ("schuetze", "shoulders", "pauldron"),
        ("schuetze", "torso", "gunner_jacket"), ("schuetze", "torso", "gunner_bodice"), ("schuetze", "torso", "duster"),
        ("schuetze", "torso", "short_duster"), ("schuetze", "torso", "armoured_duster"), ("schuetze", "torso", "outlaw_trench"),
        ("schuetze", "legs", "plated_trousers"), ("schuetze", "legs", "garter_greaves"), ("schuetze", "legs", "leather_trousers"),
        ("schuetze", "boots", "gunner_boots"), ("schuetze", "boots", "plated_thigh_boots"),
        ("schuetze", "back", "quiver"),

        ("bollwerk", "head", "dome_helm"), ("bollwerk", "head", "juggernaut_helm"), ("bollwerk", "head", "valkyrie_circlet"), ("bollwerk", "head", "iron_helm"),
        ("bollwerk", "shoulders", "winged_pauldrons"), ("bollwerk", "shoulders", "valkyrie_pauldrons"), ("bollwerk", "shoulders", "pauldrons"),
        ("bollwerk", "torso", "plated_horn"), ("bollwerk", "torso", "dreadnought_plate"), ("bollwerk", "torso", "plate_bustier"), ("bollwerk", "torso", "plated"),
        ("bollwerk", "legs", "greaves"), ("bollwerk", "legs", "dreadnought_greaves"), ("bollwerk", "legs", "valkyrie_cuisses"),
        ("bollwerk", "boots", "plate_boots"), ("bollwerk", "boots", "piston_sabatons"), ("bollwerk", "boots", "plated_thigh_boots"),
        ("bollwerk", "back", "boiler"),

        ("feldscher", "head", "goggles"), ("feldscher", "head", "plague_mask"), ("feldscher", "head", "top_hat"),
        ("feldscher", "shoulders", "rounded_pauldrons"), ("feldscher", "shoulders", "aether_coils"),
        ("feldscher", "torso", "field_coat"), ("feldscher", "torso", "short_field_coat"), ("feldscher", "torso", "apothecary_corset"),
        ("feldscher", "legs", "plated_trousers"), ("feldscher", "legs", "garter_greaves"),
        ("feldscher", "boots", "splint_boots"), ("feldscher", "boots", "plated_thigh_boots"),
        ("feldscher", "back", "aether_pack"), ("feldscher", "back", "satchel"),

        ("klinge", "head", "assassin_hood"), ("klinge", "head", "hood"),
        ("klinge", "shoulders", "blade_pauldrons"), ("klinge", "shoulders", "crested_pauldrons"), ("klinge", "shoulders", "asym_pauldrons"),
        ("klinge", "torso", "leather_armour"), ("klinge", "torso", "leather_bustier"), ("klinge", "torso", "shadow_harness"),
        ("klinge", "legs", "plated_trousers"), ("klinge", "legs", "garter_greaves"), ("klinge", "legs", "leather_leggings"),
        ("klinge", "boots", "splint_boots"), ("klinge", "boots", "plated_thigh_boots"), ("klinge", "boots", "corsair_boots"),
        ("klinge", "back", "steam_thruster"),
    ]
    for cls, slot, slug in catalog:
        for fem in (False, True):
            w = GlbWriter(skinned=True)
            add_armor_piece_geometry(w, cls, slot, slug, fem)
    print(f"Generated custom PBR bodies, hair, weapons, walker, bosses, and {len(catalog) * 2} modular armor GLBs.")

if __name__ == "__main__":
    main()

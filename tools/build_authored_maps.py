"""Generates modular PBR environment .glb kits, painted skyboxes, and authored scene.json
packages for all 6 Aetherhaven districts plus subterranean Atoxic.

Target visual aesthetic:
  - docs/concept/city_aetherhaven.png (golden late-afternoon Baroque/Victorian clockwork metropolis)
  - docs/concept/city_atoxic_underground.png (dark slate subterranean cavern & glowing teal reactor core)

Run:
    python tools/build_authored_maps.py
"""

import io
import json
import math
import os
import struct
import numpy as np
from PIL import Image

ASSETS = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets")
ENV_DIR = os.path.join(ASSETS, "models", "env")
MAPS_DIR = os.path.join(ASSETS, "maps")


def png_bytes_from_rgba(arr):
    img = Image.fromarray(arr.astype(np.uint8), "RGBA")
    buf = io.BytesIO()
    img.save(buf, format="PNG", compress_level=6)
    return buf.getvalue()


def height_to_normal_rgba(h, strength=3.2):
    gx = np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)
    gy = np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)
    nx = -gx * strength
    ny = gy * strength
    nz = np.ones_like(h)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-8
    nx /= ln; ny /= ln; nz /= ln
    rgba = np.empty(h.shape + (4,), dtype=np.uint8)
    rgba[..., 0] = np.clip((nx * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 1] = np.clip((ny * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 2] = np.clip((nz * 0.5 + 0.5) * 255.0, 0, 255)
    rgba[..., 3] = 255
    return png_bytes_from_rgba(rgba)


def make_env_tex_set(kind, base_rgb, trim_rgb=(210, 168, 86), accent_rgb=(42, 46, 52), size=256):
    y, x = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    u, v = x, y
    rng = np.random.default_rng(abs(hash((kind, base_rgb, trim_rgb))) & 0x7FFFFFFF)
    fine = rng.normal(0.0, 0.035, (size, size)).astype(np.float32)

    bc = np.empty((size, size, 4), dtype=np.float32)
    bc[..., :3] = np.array(base_rgb, dtype=np.float32)[None, None, :] / 255.0
    bc[..., 3] = 1.0
    h = np.zeros((size, size), dtype=np.float32)
    ao = np.ones((size, size), dtype=np.float32)
    rough = np.full((size, size), 0.72, dtype=np.float32)
    metal = np.zeros((size, size), dtype=np.float32)
    em_arr = None

    if kind == "cobble":
        rows = 12.0
        ry = v * rows
        row_i = np.floor(ry)
        rx = u * rows + (row_i % 2.0) * 0.5
        fx = np.modf(rx)[0]
        fy = np.modf(ry)[0]
        mortar = (np.minimum(fx, 1.0 - fx) < 0.07) | (np.minimum(fy, 1.0 - fy) < 0.09)
        stone_var = 0.88 + 0.22 * np.sin(np.floor(rx) * 3.7 + row_i * 7.1) * 0.5 + 0.11
        bc[..., :3] *= (stone_var + fine)[..., None]
        bc[mortar, :3] *= 0.54
        h = np.where(mortar, -0.35, 0.18 + fine)
        ao = np.where(mortar, 0.55, 0.96)
        rough = np.where(mortar, 0.88, 0.54)
    elif kind == "limestone":
        blocks = np.abs(np.sin(u * math.pi * 6.0)) * np.abs(np.sin(v * math.pi * 8.0))
        seam = blocks < 0.08
        cornice = (v < 0.07) | (v > 0.93) | (np.abs(v - 0.50) < 0.03)
        trim_col = np.array(trim_rgb, dtype=np.float32)[None, None, :] / 255.0
        bc[..., :3] *= (0.92 + 0.08 * np.sin(u * 19.0 + v * 11.0) + fine)[..., None]
        bc[seam, :3] *= 0.72
        bc[..., :3] = np.where(cornice[..., None], trim_col, bc[..., :3])
        h = np.where(seam, -0.22, np.where(cornice, 0.28, 0.08)) + fine
        ao = np.where(seam, 0.68, 0.97)
        rough = np.where(cornice, 0.34, 0.78)
        metal = np.where(cornice, 0.85, 0.0)
    elif kind == "slate":
        shingle_y = np.modf(v * 18.0)[0]
        shingle_x = np.modf(u * 14.0 + np.floor(v * 18.0) * 0.5)[0]
        edge = (shingle_y < 0.11) | (shingle_x < 0.06)
        bc[..., :3] *= (0.90 + 0.12 * np.sin(u * 23.0 + v * 17.0) + fine)[..., None]
        bc[edge, :3] *= 0.65
        h = np.where(edge, -0.24, shingle_y * 0.22) + fine
        ao = np.where(edge, 0.65, 0.95)
        rough = np.full((size, size), 0.52, dtype=np.float32)
    elif kind == "brick":
        ry = v * 14.0
        ri = np.floor(ry)
        rx = u * 8.0 + (ri % 2.0) * 0.5
        mortar = (np.modf(ry)[0] < 0.12) | (np.modf(rx)[0] < 0.08)
        bc[..., :3] *= (0.90 + 0.14 * np.cos(np.floor(rx) * 2.1 + ri * 5.3) + fine)[..., None]
        bc[mortar, :3] = 0.34
        h = np.where(mortar, -0.25, 0.12) + fine
        ao = np.where(mortar, 0.62, 0.94)
        rough = np.where(mortar, 0.92, 0.76)
    elif kind == "metal":
        rivet = (np.modf(u * 8.0)[0] - 0.5) ** 2 + (np.modf(v * 8.0)[0] - 0.5) ** 2 < 0.015
        plate = (np.abs(np.modf(u * 4.0)[0] - 0.5) > 0.47) | (np.abs(np.modf(v * 4.0)[0] - 0.5) > 0.47)
        trim_col = np.array(trim_rgb, dtype=np.float32)[None, None, :] / 255.0
        bc[..., :3] = np.where(plate[..., None], bc[..., :3] * 0.65, bc[..., :3] * (0.94 + fine)[..., None])
        bc[..., :3] = np.where(rivet[..., None], trim_col, bc[..., :3])
        h = np.where(rivet, 0.25, np.where(plate, -0.18, 0.05)) + fine * 0.5
        ao = np.where(plate, 0.60, 0.96)
        rough = np.where(rivet, 0.24, 0.36)
        metal = np.full((size, size), 0.90, dtype=np.float32)
    elif kind == "window_warm" or kind == "window_teal":
        mullion = (np.abs(np.modf(u * 4.0)[0] - 0.5) > 0.42) | (np.abs(np.modf(v * 5.0)[0] - 0.5) > 0.42)
        glow_col = np.array((1.0, 0.74, 0.36) if kind == "window_warm" else (0.18, 0.95, 0.85), dtype=np.float32)
        frame_col = np.array((0.12, 0.10, 0.09), dtype=np.float32)
        bc[..., :3] = np.where(mullion[..., None], frame_col[None, None, :], glow_col[None, None, :] * 0.85)
        h = np.where(mullion, 0.22, -0.10)
        rough = np.where(mullion, 0.45, 0.14)
        metal = np.where(mullion, 0.85, 0.0)
        em_arr = np.zeros((size, size, 4), dtype=np.uint8)
        pane = ~mullion
        em_arr[pane, 0] = int(glow_col[0] * 255)
        em_arr[pane, 1] = int(glow_col[1] * 255)
        em_arr[pane, 2] = int(glow_col[2] * 255)
        em_arr[..., 3] = 255
    elif kind == "foliage":
        leaf = np.sin(u * 42.0) * np.cos(v * 42.0) * 0.15 + fine * 1.6
        bc[..., :3] *= (0.85 + leaf)[..., None]
        h = leaf
        ao = 0.75 + 0.22 * np.clip(v, 0.0, 1.0)
        rough = np.full((size, size), 0.82, dtype=np.float32)
    elif kind == "rock":
        strata = np.sin(v * 16.0 + np.sin(u * 8.0) * 1.4) * 0.12 + fine * 1.8
        bc[..., :3] *= (0.88 + strata)[..., None]
        h = strata
        ao = np.full((size, size), 0.88, dtype=np.float32)
        rough = np.full((size, size), 0.86, dtype=np.float32)

    bc_u8 = np.clip(bc * 255.0, 0, 255).astype(np.uint8)
    orm_u8 = np.empty((size, size, 4), dtype=np.uint8)
    orm_u8[..., 0] = np.clip(ao * 255.0, 0, 255)
    orm_u8[..., 1] = np.clip(rough * 255.0, 0, 255)
    orm_u8[..., 2] = np.clip(metal * 255.0, 0, 255)
    orm_u8[..., 3] = 255

    return {
        "bc": png_bytes_from_rgba(bc_u8),
        "nm": height_to_normal_rgba(h, 3.0),
        "orm": png_bytes_from_rgba(orm_u8),
        "em": png_bytes_from_rgba(em_arr) if em_arr is not None else None,
    }


TEX_CACHE = {}


def get_tex(key, kind, base_rgb, trim_rgb=(210, 168, 86), accent_rgb=(42, 46, 52)):
    if key not in TEX_CACHE:
        TEX_CACHE[key] = make_env_tex_set(kind, base_rgb, trim_rgb, accent_rgb)
    return TEX_CACHE[key]


class StaticGlbBuilder:
    def __init__(self):
        self.materials = {}
        self.mat_order = []
        self.prims = []

    def mat(self, name, kind, base_rgb, trim_rgb=(210, 168, 86), metallic=0.0, roughness=0.72, emissive=(0.0, 0.0, 0.0)):
        if name not in self.materials:
            self.mat_order.append(name)
            self.materials[name] = {
                "name": name,
                "tex": get_tex(f"{kind}_{base_rgb}_{trim_rgb}", kind, base_rgb, trim_rgb),
                "metallic": metallic,
                "roughness": roughness,
                "emissive": emissive,
            }
        return name

    def prim(self, mat_name):
        p = {"mat": mat_name, "pos": [], "nrm": [], "uv": [], "idx": []}
        self.prims.append(p)
        return p

    def vert(self, p, pos, nrm, uv):
        idx = len(p["pos"])
        nv = np.asarray(nrm, dtype=np.float32)
        ln = float(np.linalg.norm(nv))
        nv = (nv / ln) if ln > 1e-7 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        p["pos"].append(np.asarray(pos, dtype=np.float32))
        p["nrm"].append(nv)
        p["uv"].append(np.asarray(uv, dtype=np.float32))
        return idx

    def box(self, p, center, size, yaw=0.0, pitch=0.0, uv_scale=0.25):
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        cy_a, sy_a = math.cos(yaw), math.sin(yaw)
        cp_a, sp_a = math.cos(pitch), math.sin(pitch)

        def xf(lx, ly, lz):
            y1 = ly * cp_a - lz * sp_a
            z1 = ly * sp_a + lz * cp_a
            x2 = lx * cy_a + z1 * sy_a
            z2 = -lx * sy_a + z1 * cy_a
            return (cx + x2, cy + y1, cz + z2)

        def xfn(nx, ny, nz):
            y1 = ny * cp_a - nz * sp_a
            z1 = ny * sp_a + nz * cp_a
            return (nx * cy_a + z1 * sy_a, y1, -nx * sy_a + z1 * cy_a)

        faces = [
            ((0, 0, 1), (-hx, -hy, hz), (hx, -hy, hz), (hx, hy, hz), (-hx, hy, hz), size[0], size[1]),
            ((0, 0, -1), (hx, -hy, -hz), (-hx, -hy, -hz), (-hx, hy, -hz), (hx, hy, -hz), size[0], size[1]),
            ((1, 0, 0), (hx, -hy, hz), (hx, -hy, -hz), (hx, hy, -hz), (hx, hy, hz), size[2], size[1]),
            ((-1, 0, 0), (-hx, -hy, -hz), (-hx, -hy, hz), (-hx, hy, hz), (-hx, hy, -hz), size[2], size[1]),
            ((0, 1, 0), (-hx, hy, hz), (hx, hy, hz), (hx, hy, -hz), (-hx, hy, -hz), size[0], size[2]),
            ((0, -1, 0), (-hx, -hy, -hz), (hx, -hy, -hz), (hx, -hy, hz), (-hx, -hy, hz), size[0], size[2]),
        ]
        for fn, a, b, c, d, uw, vh in faces:
            nn = xfn(*fn)
            us, vs = max(1.0, uw * uv_scale), max(1.0, vh * uv_scale)
            i0 = self.vert(p, xf(*a), nn, (0.0, 0.0))
            i1 = self.vert(p, xf(*b), nn, (us, 0.0))
            i2 = self.vert(p, xf(*c), nn, (us, vs))
            i3 = self.vert(p, xf(*d), nn, (0.0, vs))
            p["idx"].extend([i0, i1, i2, i0, i2, i3])

    def cyl(self, p, center, r_bot, r_top, height, segs=16, axis="y"):
        cx, cy, cz = center
        y0, y1 = -height * 0.5, height * 0.5

        def pt(x, y, z):
            if axis == "z":
                return (cx + x, cy + z, cz + y)
            if axis == "x":
                return (cx + y, cy + x, cz + z)
            return (cx + x, cy + y, cz + z)

        def nrm(nx, ny, nz):
            if axis == "z":
                return (nx, nz, ny)
            if axis == "x":
                return (ny, nx, nz)
            return (nx, ny, nz)

        rings = []
        for k, (yy, rr) in enumerate(((y0, r_bot), (y1, r_top))):
            row = []
            for si in range(segs + 1):
                u = float(si) / float(segs)
                ang = u * 2.0 * math.pi
                ca, sa = math.cos(ang), math.sin(ang)
                row.append(self.vert(p, pt(rr * sa, yy, rr * ca), nrm(sa, 0.0, ca), (u * 2.0, float(k))))
            rings.append(row)
        for si in range(segs):
            a, b, c, d = rings[0][si], rings[0][si + 1], rings[1][si + 1], rings[1][si]
            p["idx"].extend([a, b, c, a, c, d])
        if r_top > 1e-4:
            ct = self.vert(p, pt(0.0, y1, 0.0), nrm(0.0, 1.0, 0.0), (0.5, 0.5))
            for si in range(segs):
                p["idx"].extend([ct, rings[1][si], rings[1][si + 1]])
        if r_bot > 1e-4:
            cb = self.vert(p, pt(0.0, y0, 0.0), nrm(0.0, -1.0, 0.0), (0.5, 0.5))
            for si in range(segs):
                p["idx"].extend([cb, rings[0][si + 1], rings[0][si]])

    def dome(self, p, center, rx, ry, rz, segs=18, rings=8):
        cx, cy, cz = center
        grid = []
        for r in range(rings + 1):
            phi = 0.5 * math.pi * float(r) / float(rings)
            cp, sp = math.cos(phi), math.sin(phi)
            row = []
            for s in range(segs + 1):
                th = 2.0 * math.pi * float(s) / float(segs)
                ct, st = math.cos(th), math.sin(th)
                row.append(self.vert(
                    p,
                    (cx + rx * cp * st, cy + ry * sp, cz + rz * cp * ct),
                    (cp * st / max(rx, 1e-4), sp / max(ry, 1e-4), cp * ct / max(rz, 1e-4)),
                    (float(s) / segs * 2.0, float(r) / rings),
                ))
            grid.append(row)
        for r in range(rings):
            for s in range(segs):
                a, b = grid[r][s], grid[r][s + 1]
                c, d = grid[r + 1][s + 1], grid[r + 1][s]
                p["idx"].extend([a, b, c, a, c, d])

    def save_glb(self, path):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        bin_buf = bytearray()
        bvs, accs, imgs, texs, mats = [], [], [], [], []

        def blob(data, target=None):
            while len(bin_buf) % 4 != 0:
                bin_buf.append(0)
            off = len(bin_buf)
            bin_buf.extend(data)
            bv = {"buffer": 0, "byteOffset": off, "byteLength": len(data)}
            if target is not None:
                bv["target"] = target
            bvs.append(bv)
            return len(bvs) - 1

        def acc(arr, ctype, atype, target=None, minmax=False):
            bv = blob(arr.tobytes(), target)
            a = {"bufferView": bv, "componentType": ctype, "count": int(len(arr)), "type": atype}
            if minmax and len(arr) > 0:
                a["min"] = [float(x) for x in arr.min(axis=0)]
                a["max"] = [float(x) for x in arr.max(axis=0)]
            accs.append(a)
            return len(accs) - 1

        def tex_png(png):
            if png is None:
                return None
            bv = blob(png)
            imgs.append({"bufferView": bv, "mimeType": "image/png"})
            texs.append({"source": len(imgs) - 1})
            return len(texs) - 1

        for mn in self.mat_order:
            m = self.materials[mn]
            t = m["tex"]
            bc_t = tex_png(t["bc"])
            nm_t = tex_png(t["nm"])
            orm_t = tex_png(t["orm"])
            em_t = tex_png(t["em"])
            mo = {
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
                "alphaMode": "OPAQUE",
                "doubleSided": False,
            }
            if em_t is not None:
                mo["emissiveTexture"] = {"index": em_t}
                mo["emissiveFactor"] = list(m["emissive"])
            mats.append(mo)

        mat_idx_map = {n: i for i, n in enumerate(self.mat_order)}
        mesh_prims = []
        for pr in self.prims:
            if not pr["pos"] or not pr["idx"]:
                continue
            pos = np.asarray(pr["pos"], dtype=np.float32)
            nrm = np.asarray(pr["nrm"], dtype=np.float32)
            uv = np.asarray(pr["uv"], dtype=np.float32)
            idx = np.asarray(pr["idx"], dtype=np.uint32)
            mesh_prims.append({
                "attributes": {
                    "POSITION": acc(pos, 5126, "VEC3", 34962, minmax=True),
                    "NORMAL": acc(nrm, 5126, "VEC3", 34962),
                    "TEXCOORD_0": acc(uv, 5126, "VEC2", 34962),
                },
                "indices": acc(idx, 5125, "SCALAR", 34963),
                "material": mat_idx_map[pr["mat"]],
            })

        while len(bin_buf) % 4 != 0:
            bin_buf.append(0)
        gltf = {
            "asset": {"version": "2.0", "generator": "mmairpg-build-authored-maps"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0}],
            "meshes": [{"primitives": mesh_prims}],
            "materials": mats,
            "textures": texs,
            "images": imgs,
            "accessors": accs,
            "bufferViews": bvs,
            "buffers": [{"byteLength": len(bin_buf)}],
        }
        jb = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(jb) % 4 != 0:
            jb += b" "
        total = 12 + 8 + len(jb) + 8 + len(bin_buf)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total))
            f.write(struct.pack("<II", len(jb), 0x4E4F534A))
            f.write(jb)
            f.write(struct.pack("<II", len(bin_buf), 0x004E4942))
            f.write(bin_buf)


def build_skyboxes():
    os.makedirs(MAPS_DIR, exist_ok=True)
    w, h = 1024, 512
    v, u = np.mgrid[0:h, 0:w].astype(np.float32)
    u = u / float(w)
    v = v / float(h)
    elev = 0.5 - v  # +0.5 zenith, -0.5 nadir

    # Aetherhaven golden late-afternoon Victorian sky + cumulus clouds
    sky = np.zeros((h, w, 4), dtype=np.float32)
    sky[..., 3] = 255.0
    zenith = np.array([72.0, 118.0, 178.0], dtype=np.float32)
    mid = np.array([188.0, 175.0, 152.0], dtype=np.float32)
    horizon = np.array([252.0, 198.0, 132.0], dtype=np.float32)
    ground = np.array([82.0, 72.0, 62.0], dtype=np.float32)

    t_up = np.clip(elev * 2.0, 0.0, 1.0)
    top_col = horizon[None, None, :] * ((1.0 - t_up)[..., None] ** 1.6) + mid[None, None, :] * (t_up[..., None] * 0.55) + zenith[None, None, :] * ((t_up ** 1.4)[..., None] * 0.65)
    t_dn = np.clip(-elev * 4.0, 0.0, 1.0)
    bot_col = horizon[None, None, :] * (1.0 - t_dn)[..., None] + ground[None, None, :] * t_dn[..., None]
    col = np.where((elev >= 0.0)[..., None], top_col, bot_col)

    sun_u, sun_e = 0.666, 0.14
    du = np.minimum(np.abs(u - sun_u), 1.0 - np.abs(u - sun_u)) * 2.0
    de = (elev - sun_e) * 2.0
    sun_d = np.sqrt(du * du + de * de)
    sun_glow = np.exp(-sun_d * 5.2)[..., None] * np.array([255.0, 210.0, 140.0], dtype=np.float32)[None, None, :] * 0.65
    sun_disc = np.clip(1.0 - sun_d * 24.0, 0.0, 1.0)[..., None] * np.array([255.0, 245.0, 220.0], dtype=np.float32)[None, None, :]
    col = col + sun_glow + sun_disc

    # Painterly layered clouds
    c_wave = (np.sin(u * 18.84 + 0.6) * 0.4 + np.sin(u * 37.7 + elev * 12.0) * 0.35 + np.cos(u * 62.8 - elev * 18.0) * 0.25)
    c_mask = np.clip((c_wave - 0.12) * 1.4, 0.0, 1.0) * np.clip(elev * 6.5, 0.0, 1.0) * np.clip((0.46 - elev) * 4.0, 0.0, 1.0)
    cloud_col = np.array([248.0, 222.0, 186.0], dtype=np.float32)[None, None, :]
    col = col * (1.0 - c_mask[..., None] * 0.55) + cloud_col * (c_mask[..., None] * 0.55)
    sky[..., :3] = np.clip(col, 0.0, 255.0)
    Image.fromarray(np.flipud(sky).astype(np.uint8), "RGBA").save(os.path.join(MAPS_DIR, "sky_aetherhaven.png"))

    # Atoxic subterranean cavern skybox (deep dark slate + glowing teal Aether fissures)
    atox = np.zeros((h, w, 4), dtype=np.float32)
    atox[..., 3] = 255.0
    cav_dark = np.array([10.0, 20.0, 24.0], dtype=np.float32)[None, None, :]
    cav_mist = np.array([22.0, 62.0, 66.0], dtype=np.float32)[None, None, :]
    mist_band = np.exp(-np.abs(elev) * 6.0)[..., None]
    fissure = np.clip(np.sin(u * 31.4 + np.sin(elev * 20.0)) * np.cos(u * 18.8 - elev * 14.0) - 0.62, 0.0, 1.0) * 2.5
    fissure_col = np.array([58.0, 232.0, 205.0], dtype=np.float32)[None, None, :]
    acol = cav_dark * (1.0 - mist_band) + cav_mist * mist_band + fissure_col * (fissure * np.clip(0.5 - np.abs(elev), 0.0, 1.0))[..., None]
    atox[..., :3] = np.clip(acol, 0.0, 255.0)
    Image.fromarray(np.flipud(atox).astype(np.uint8), "RGBA").save(os.path.join(MAPS_DIR, "sky_atoxic.png"))


def build_env_kit():
    os.makedirs(ENV_DIR, exist_ok=True)

    # 1. Cobble Plaza (16x16 top walkable slab at Y=0)
    w = StaticGlbBuilder()
    mc = w.mat("cobble", "cobble", (166, 156, 138), (210, 168, 86), roughness=0.58)
    mt = w.mat("brass", "metal", (204, 162, 82), (235, 198, 120), metallic=0.92, roughness=0.28)
    pc = w.prim(mc); pt = w.prim(mt)
    w.box(pc, (0.0, -0.2, 0.0), (16.0, 0.4, 16.0))
    w.box(pt, (0.0, 0.015, 0.0), (14.4, 0.03, 0.25))
    w.box(pt, (0.0, 0.015, 0.0), (0.25, 0.03, 14.4))
    w.save_glb(os.path.join(ENV_DIR, "plaza_cobble.glb"))

    # 2. Boulevard Road (16x16 with brass tram rails)
    w = StaticGlbBuilder()
    mc = w.mat("cobble", "cobble", (134, 128, 118), roughness=0.56)
    ms = w.mat("sidewalk", "limestone", (196, 182, 152), (190, 156, 92), roughness=0.72)
    mt = w.mat("rail", "metal", (175, 142, 84), metallic=0.94, roughness=0.26)
    pc = w.prim(mc); ps = w.prim(ms); pt = w.prim(mt)
    w.box(pc, (0.0, -0.2, 0.0), (16.0, 0.4, 16.0))
    for sx in (-6.5, 6.5):
        w.box(ps, (sx, 0.05, 0.0), (3.0, 0.3, 16.0))
    for rx in (-0.95, 0.95):
        w.box(pt, (rx, 0.015, 0.0), (0.14, 0.03, 16.0))
    w.save_glb(os.path.join(ENV_DIR, "road_boulevard.glb"))

    # 3. Baroque Townhouses A, B, C (footprints 12x12, height 16-24m)
    for tag, wall_col, roof_col, floors, spire in (
        ("baroque_facade_a", (214, 194, 154), (62, 76, 86), 3, False),
        ("baroque_facade_b", (194, 162, 134), (72, 64, 58), 4, True),
        ("baroque_facade_c", (222, 206, 174), (82, 112, 98), 3, False),
    ):
        w = StaticGlbBuilder()
        mw = w.mat("wall", "limestone", wall_col, (214, 172, 88), roughness=0.74)
        mr = w.mat("roof", "slate", roof_col, roughness=0.48)
        mb = w.mat("brass", "metal", (212, 170, 88), metallic=0.92, roughness=0.26)
        mg = w.mat("win", "window_warm", (255, 200, 120), roughness=0.14, emissive=(2.2, 1.45, 0.65))
        pw = w.prim(mw); pr = w.prim(mr); pb = w.prim(mb); pg = w.prim(mg)
        h_total = 4.2 * floors
        w.box(pw, (0.0, h_total * 0.5, 0.0), (11.6, h_total, 11.6))
        w.box(pb, (0.0, 4.1, 0.0), (12.1, 0.35, 12.1))
        w.box(pb, (0.0, h_total + 0.15, 0.0), (12.3, 0.45, 12.3))
        for fl in range(floors):
            wy = 2.1 + fl * 4.2
            for wx in (-3.6, 0.0, 3.6):
                for face_z in (5.84, -5.84):
                    w.box(pg, (wx, wy, face_z), (1.7, 2.3, 0.14))
                    w.box(pb, (wx, wy - 1.25, face_z * 1.01), (2.1, 0.18, 0.25))
                for face_x in (5.84, -5.84):
                    w.box(pg, (face_x, wy, wx), (0.14, 2.3, 1.7))
        w.box(pr, (0.0, h_total + 1.8, 0.0), (10.8, 3.2, 10.8))
        if spire:
            w.dome(pb, (0.0, h_total + 3.2, 0.0), 3.4, 3.8, 3.4)
            w.cyl(pb, (0.0, h_total + 8.6, 0.0), 0.32, 0.05, 3.8, segs=10)
        w.save_glb(os.path.join(ENV_DIR, f"{tag}.glb"))

    # 4. Cathedral Spire (grand Aetherhaven centerpiece landmark)
    w = StaticGlbBuilder()
    mw = w.mat("stone", "limestone", (218, 202, 168), (218, 178, 92), roughness=0.72)
    mr = w.mat("slate", "slate", (56, 72, 84), roughness=0.46)
    mb = w.mat("brass", "metal", (218, 174, 88), metallic=0.94, roughness=0.25)
    mg = w.mat("win", "window_warm", (255, 205, 125), roughness=0.14, emissive=(2.5, 1.6, 0.72))
    pw = w.prim(mw); pr = w.prim(mr); pb = w.prim(mb); pg = w.prim(mg)
    w.box(pw, (0.0, 9.0, 0.0), (20.0, 18.0, 16.0))
    w.box(pr, (0.0, 20.0, 0.0), (18.4, 4.0, 14.4))
    w.box(pg, (0.0, 9.5, 8.1), (4.6, 6.2, 0.25))
    w.dome(pb, (0.0, 15.0, 8.0), 2.8, 2.8, 0.45)
    for sx in (-6.8, 6.8):
        w.box(pw, (sx, 18.0, 4.5), (5.2, 36.0, 5.2))
        w.cyl(pr, (sx, 40.5, 4.5), 2.8, 0.15, 9.0, segs=12)
        w.cyl(pb, (sx, 46.5, 4.5), 0.18, 0.04, 3.2, segs=8)
    w.dome(pb, (0.0, 22.0, -1.5), 5.6, 7.2, 5.6)
    w.save_glb(os.path.join(ENV_DIR, "cathedral_spire.glb"))

    # 5. Triumphal Arch
    w = StaticGlbBuilder()
    mw = w.mat("stone", "limestone", (212, 194, 158), (212, 168, 86), roughness=0.70)
    mb = w.mat("brass", "metal", (212, 168, 86), metallic=0.92, roughness=0.26)
    pw = w.prim(mw); pb = w.prim(mb)
    for sx in (-5.2, 5.2):
        w.box(pw, (sx, 6.0, 0.0), (3.4, 12.0, 4.4))
    w.box(pw, (0.0, 13.5, 0.0), (14.4, 3.6, 4.8))
    w.box(pb, (0.0, 15.5, 0.0), (15.0, 0.5, 5.2))
    w.save_glb(os.path.join(ENV_DIR, "triumphal_arch.glb"))

    # 6. Glass Dome Hall (Wissenschaftsbezirk centerpiece)
    w = StaticGlbBuilder()
    mw = w.mat("stone", "limestone", (218, 206, 184), roughness=0.68)
    mb = w.mat("brass", "metal", (216, 174, 88), metallic=0.92, roughness=0.25)
    mg = w.mat("glass", "window_teal", (150, 220, 225), roughness=0.14, emissive=(0.45, 1.35, 1.45))
    pw = w.prim(mw); pb = w.prim(mb); pg = w.prim(mg)
    w.cyl(pw, (0.0, 4.5, 0.0), 11.0, 10.6, 9.0, segs=24)
    w.dome(pg, (0.0, 9.0, 0.0), 10.0, 8.8, 10.0, segs=24, rings=10)
    w.cyl(pb, (0.0, 18.8, 0.0), 0.35, 0.06, 2.8, segs=10)
    w.save_glb(os.path.join(ENV_DIR, "glass_dome_hall.glb"))

    # 7. Foundry Chimney & Hall (Industriebezirk)
    w = StaticGlbBuilder()
    mk = w.mat("brick", "brick", (134, 78, 62), roughness=0.78)
    mi = w.mat("iron", "metal", (68, 70, 74), (200, 156, 78), metallic=0.88, roughness=0.38)
    mg = w.mat("furnace", "window_warm", (255, 145, 52), roughness=0.18, emissive=(3.2, 1.4, 0.45))
    pk = w.prim(mk); pi = w.prim(mi); pg = w.prim(mg)
    w.box(pk, (0.0, 5.5, 0.0), (14.0, 11.0, 12.0))
    w.box(pi, (0.0, 11.4, 0.0), (14.4, 1.2, 12.4))
    w.box(pg, (0.0, 3.2, 6.08), (4.0, 3.6, 0.2))
    for sx in (-4.2, 4.2):
        w.cyl(pk, (sx, 18.0, -2.5), 1.6, 1.05, 22.0, segs=16)
        w.cyl(pi, (sx, 29.2, -2.5), 1.25, 1.25, 0.8, segs=16)
    w.save_glb(os.path.join(ENV_DIR, "foundry_chimney.glb"))

    # 8. Harbor Crane & Canal Bridge & Moored Airship
    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (76, 80, 86), (212, 168, 86), metallic=0.90, roughness=0.34)
    mb = w.mat("brass", "metal", (212, 168, 86), metallic=0.94, roughness=0.24)
    pi = w.prim(mi); pb = w.prim(mb)
    w.box(pi, (0.0, 7.0, 0.0), (3.4, 14.0, 3.4))
    w.box(pb, (0.0, 14.8, 5.5), (1.4, 1.4, 14.0), pitch=-0.25)
    w.save_glb(os.path.join(ENV_DIR, "harbor_crane.glb"))

    w = StaticGlbBuilder()
    mc = w.mat("stone", "limestone", (196, 182, 154), roughness=0.70)
    mb = w.mat("brass", "metal", (212, 168, 86), metallic=0.92, roughness=0.26)
    pc = w.prim(mc); pb = w.prim(mb)
    w.box(pc, (0.0, 0.4, 0.0), (6.4, 0.8, 16.0))
    for sx in (-2.9, 2.9):
        w.box(pb, (sx, 1.35, 0.0), (0.35, 1.1, 16.0))
    w.save_glb(os.path.join(ENV_DIR, "canal_bridge.glb"))

    w = StaticGlbBuilder()
    ms = w.mat("hull", "slate", (196, 184, 158), roughness=0.52)
    mb = w.mat("brass", "metal", (212, 168, 86), metallic=0.92, roughness=0.25)
    mg = w.mat("cabin", "window_warm", (255, 200, 118), roughness=0.14, emissive=(2.2, 1.5, 0.7))
    ps = w.prim(ms); pb = w.prim(mb); pg = w.prim(mg)
    w.dome(ps, (0.0, 0.0, 0.0), 4.6, 4.4, 14.0, segs=20, rings=10)
    w.box(pb, (0.0, -5.2, 0.0), (2.2, 1.8, 6.8))
    w.box(pg, (0.0, -5.2, 0.0), (2.3, 0.8, 4.8))
    w.box(pb, (0.0, 0.0, -12.5), (0.25, 5.2, 3.6))
    w.box(pb, (0.0, 0.0, -12.5), (5.8, 0.25, 3.6))
    w.save_glb(os.path.join(ENV_DIR, "airship_moored.glb"))

    # 9. Fountain, Brass Gas Lamp, Lift Tower, Garden Planter, Viaduct
    w = StaticGlbBuilder()
    ms = w.mat("stone", "limestone", (214, 204, 184), roughness=0.58)
    mb = w.mat("brass", "metal", (216, 172, 86), metallic=0.94, roughness=0.24)
    mw = w.mat("water", "window_teal", (80, 175, 195), roughness=0.10, emissive=(0.25, 0.75, 0.85))
    ps = w.prim(ms); pb = w.prim(mb); pw_p = w.prim(mw)
    w.cyl(ps, (0.0, 0.45, 0.0), 4.8, 4.8, 0.9, segs=24)
    w.cyl(pw_p, (0.0, 0.92, 0.0), 4.3, 4.3, 0.1, segs=24)
    w.cyl(pb, (0.0, 2.1, 0.0), 0.7, 0.5, 2.8, segs=14)
    w.cyl(pb, (0.0, 3.3, 0.0), 1.8, 2.1, 0.45, segs=18)
    w.save_glb(os.path.join(ENV_DIR, "fountain_plaza.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (42, 44, 48), metallic=0.90, roughness=0.35)
    mb = w.mat("brass", "metal", (216, 172, 86), metallic=0.95, roughness=0.24)
    mg = w.mat("flame", "window_warm", (255, 212, 130), roughness=0.12, emissive=(3.6, 2.4, 1.1))
    pi = w.prim(mi); pb = w.prim(mb); pg = w.prim(mg)
    w.cyl(pi, (0.0, 2.1, 0.0), 0.24, 0.12, 4.2, segs=12)
    w.box(pb, (0.0, 4.45, 0.0), (0.62, 0.22, 0.62))
    w.box(pg, (0.0, 4.85, 0.0), (0.44, 0.62, 0.44))
    w.box(pb, (0.0, 5.25, 0.0), (0.58, 0.18, 0.58))
    w.save_glb(os.path.join(ENV_DIR, "brass_lamp.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (58, 62, 68), metallic=0.90, roughness=0.34)
    mb = w.mat("brass", "metal", (218, 174, 88), metallic=0.94, roughness=0.25)
    mg = w.mat("lamp", "window_warm", (255, 198, 110), roughness=0.14, emissive=(2.8, 1.9, 0.85))
    pi = w.prim(mi); pb = w.prim(mb); pg = w.prim(mg)
    w.box(pi, (0.0, 4.5, 0.0), (4.4, 9.0, 4.4))
    w.box(pb, (0.0, 9.2, 0.0), (4.8, 0.5, 4.8))
    w.box(pg, (0.0, 6.2, 2.24), (1.8, 2.4, 0.14))
    w.dome(pb, (0.0, 9.45, 0.0), 2.1, 2.4, 2.1)
    w.save_glb(os.path.join(ENV_DIR, "lift_tower.glb"))

    w = StaticGlbBuilder()
    ms = w.mat("stone", "limestone", (202, 190, 164), roughness=0.72)
    mf = w.mat("leaf", "foliage", (62, 108, 64), roughness=0.82)
    ps = w.prim(ms); pf = w.prim(mf)
    w.cyl(ps, (0.0, 0.45, 0.0), 1.8, 1.8, 0.9, segs=14)
    w.cyl(pf, (0.0, 2.2, 0.0), 1.35, 0.25, 3.2, segs=12)
    w.save_glb(os.path.join(ENV_DIR, "garden_planter.glb"))

    w = StaticGlbBuilder()
    ms = w.mat("stone", "limestone", (192, 176, 148), roughness=0.74)
    ps = w.prim(ms)
    for sx in (-6.5, 6.5):
        w.box(ps, (sx, 6.5, 0.0), (3.0, 13.0, 4.8))
    w.box(ps, (0.0, 13.8, 0.0), (16.0, 2.4, 5.2))
    w.save_glb(os.path.join(ENV_DIR, "viaduct_arch.glb"))

    # 10. Atoxic Underground Kit (concept: dark slate, industrial pipes, teal reactor glow)
    w = StaticGlbBuilder()
    mr = w.mat("slate_floor", "cobble", (58, 66, 70), (90, 200, 185), roughness=0.52)
    mi = w.mat("trim", "metal", (72, 78, 82), metallic=0.88, roughness=0.36)
    pr = w.prim(mr); pi = w.prim(mi)
    w.box(pr, (0.0, -0.2, 0.0), (16.0, 0.4, 16.0))
    w.box(pi, (0.0, 0.01, 0.0), (15.6, 0.03, 0.3))
    w.box(pi, (0.0, 0.01, 0.0), (0.3, 0.03, 15.6))
    w.save_glb(os.path.join(ENV_DIR, "atoxic_floor_slab.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (60, 66, 72), (80, 195, 180), metallic=0.92, roughness=0.30)
    mb = w.mat("brass", "metal", (184, 150, 82), metallic=0.94, roughness=0.28)
    mg = w.mat("core", "window_teal", (78, 255, 224), roughness=0.10, emissive=(1.2, 4.2, 3.8))
    pi = w.prim(mi); pb = w.prim(mb); pg = w.prim(mg)
    w.cyl(pi, (0.0, 2.0, 0.0), 7.2, 6.2, 4.0, segs=24)
    w.cyl(pg, (0.0, 11.0, 0.0), 3.4, 3.4, 14.0, segs=20)
    for ry in (5.0, 9.5, 14.0, 18.0):
        w.cyl(pb, (0.0, ry, 0.0), 4.6, 4.6, 0.85, segs=24)
    w.cyl(pi, (0.0, 21.0, 0.0), 6.2, 8.2, 6.0, segs=24)
    w.save_glb(os.path.join(ENV_DIR, "atoxic_reactor_core.glb"))

    w = StaticGlbBuilder()
    mr = w.mat("rock", "rock", (46, 52, 58), roughness=0.86)
    mi = w.mat("rib", "metal", (64, 70, 74), metallic=0.86, roughness=0.38)
    pr = w.prim(mr); pi = w.prim(mi)
    for sx in (-6.5, 6.5):
        w.box(pr, (sx, 9.0, 0.0), (3.4, 18.0, 4.5))
    w.box(pi, (0.0, 19.0, 0.0), (16.4, 2.4, 4.8))
    w.save_glb(os.path.join(ENV_DIR, "atoxic_archway.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (68, 72, 76), metallic=0.90, roughness=0.34)
    mg = w.mat("teal", "window_teal", (72, 235, 210), roughness=0.14, emissive=(0.8, 2.8, 2.4))
    pi = w.prim(mi); pg = w.prim(mg)
    w.box(pi, (0.0, 0.0, 0.0), (4.8, 0.45, 16.0))
    for sx in (-2.25, 2.25):
        w.box(pi, (sx, 0.7, 0.0), (0.2, 1.0, 16.0))
    w.box(pg, (0.0, 0.25, 0.0), (0.5, 0.08, 15.6))
    w.save_glb(os.path.join(ENV_DIR, "atoxic_catwalk.glb"))

    w = StaticGlbBuilder()
    mk = w.mat("brick", "brick", (68, 62, 60), roughness=0.84)
    mi = w.mat("iron", "metal", (54, 58, 62), metallic=0.86, roughness=0.40)
    mg = w.mat("win", "window_teal", (76, 224, 200), roughness=0.16, emissive=(0.7, 2.2, 1.9))
    pk = w.prim(mk); pi = w.prim(mi); pg = w.prim(mg)
    w.box(pk, (0.0, 5.5, 0.0), (10.5, 11.0, 10.5))
    w.box(pi, (0.0, 11.2, 0.0), (11.0, 0.9, 11.0))
    for wy in (3.0, 7.2):
        for wx in (-2.8, 2.8):
            w.box(pg, (wx, wy, 5.32), (1.4, 1.8, 0.14))
            w.box(pg, (wx, wy, -5.32), (1.4, 1.8, 0.14))
    w.save_glb(os.path.join(ENV_DIR, "atoxic_slum_block.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("pipe", "metal", (78, 84, 88), metallic=0.90, roughness=0.36)
    mg = w.mat("glow", "window_teal", (80, 240, 215), roughness=0.14, emissive=(1.0, 3.0, 2.7))
    pi = w.prim(mi); pg = w.prim(mg)
    for ox in (-1.4, 0.0, 1.4):
        w.cyl(pi, (ox, 7.0, 0.0), 0.55, 0.55, 14.0, segs=12)
    w.cyl(pg, (0.0, 5.0, 0.62), 0.25, 0.25, 2.2, segs=10)
    w.save_glb(os.path.join(ENV_DIR, "atoxic_pipe_cluster.glb"))

    w = StaticGlbBuilder()
    mi = w.mat("iron", "metal", (46, 52, 56), metallic=0.92, roughness=0.32)
    mg = w.mat("teal", "window_teal", (85, 255, 225), roughness=0.10, emissive=(1.2, 4.0, 3.6))
    pi = w.prim(mi); pg = w.prim(mg)
    w.cyl(pi, (0.0, 2.2, 0.0), 0.22, 0.12, 4.4, segs=10)
    w.box(pg, (0.0, 4.7, 0.0), (0.55, 0.72, 0.55))
    w.save_glb(os.path.join(ENV_DIR, "atoxic_teal_lantern.glb"))


def prop(glb, pos, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), collides=True, walkable=False, casts_shadow=True):
    return {
        "glb": f"models/env/{glb}.glb",
        "pos": list(pos),
        "rot": list(rot),
        "scale": list(scale),
        "collides": collides,
        "walkable": walkable,
        "castsShadow": casts_shadow,
    }


def make_aetherhaven_scene(map_id, name, motto, center_landmark, links, has_undercity=False, foundry=False, harbor=False):
    props = []
    lights = []
    probes = [
        {"pos": [0.0, 4.5, 0.0], "radius": 45.0, "tint": [1.0, 0.94, 0.86]},
        {"pos": [0.0, 5.0, 32.0], "radius": 40.0, "tint": [1.0, 0.92, 0.82]},
        {"pos": [0.0, 5.0, -32.0], "radius": 40.0, "tint": [1.0, 0.92, 0.82]},
    ]
    vents = []
    pois = []

    # Ground plaza + avenues on 16m grid covering [-80..80]
    for gz in range(-5, 6):
        for gx in range(-5, 6):
            wx, wz = gx * 16.0, gz * 16.0
            is_road = (abs(gx) <= 1 or abs(gz) <= 1) and not (abs(gx) <= 1 and abs(gz) <= 1)
            glb = "road_boulevard" if is_road else "plaza_cobble"
            rot_y = math.pi * 0.5 if (is_road and abs(gz) <= 1) else 0.0
            props.append(prop(glb, (wx, 0.0, wz), rot=(0.0, rot_y, 0.0), collides=True, walkable=True, casts_shadow=False))

    # Central plaza monument / landmark + fountain
    if center_landmark == "cathedral_spire":
        props.append(prop("cathedral_spire", (0.0, 0.0, 42.0), rot=(0.0, math.pi, 0.0)))
        props.append(prop("fountain_plaza", (0.0, 0.0, -14.0)))
    elif center_landmark == "glass_dome_hall":
        props.append(prop("glass_dome_hall", (0.0, 0.0, 42.0)))
        props.append(prop("fountain_plaza", (0.0, 0.0, -14.0)))
        lights.append({"pos": [0.0, 12.0, 42.0], "color": [0.45, 0.95, 1.0], "radius": 28.0, "intensity": 2.4})
    elif center_landmark == "foundry_chimney":
        props.append(prop("foundry_chimney", (0.0, 0.0, 42.0), rot=(0.0, math.pi, 0.0)))
        vents.append({"pos": [-4.2, 29.8, 39.5], "dir": [0.0, 1.0, 0.0], "radius": 2.4, "color": [0.85, 0.80, 0.74]})
        vents.append({"pos": [4.2, 29.8, 39.5], "dir": [0.0, 1.0, 0.0], "radius": 2.4, "color": [0.85, 0.80, 0.74]})
        lights.append({"pos": [0.0, 4.0, 34.0], "color": [1.0, 0.56, 0.22], "radius": 22.0, "intensity": 3.0})
    else:
        props.append(prop("triumphal_arch", (0.0, 0.0, 34.0)))
        props.append(prop("fountain_plaza", (0.0, 0.0, -14.0)))

    # Framing baroque facades in quadrant blocks (clear of +-24m avenue cross!)
    facades = ["baroque_facade_a", "baroque_facade_b", "baroque_facade_c"]
    b_idx = 0
    for qx in (-38.0, -56.0, 38.0, 56.0):
        for qz in (-56.0, -38.0, -24.0, 24.0, 38.0, 56.0):
            if abs(qx) < 30.0 and abs(qz) < 30.0:
                continue
            b_idx += 1
            if foundry and (b_idx % 3 == 0):
                glb = "foundry_chimney"
            elif map_id == "dietiefe" and (b_idx % 2 == 0):
                glb = "atoxic_slum_block"
            else:
                glb = facades[b_idx % len(facades)]
            yaw = math.pi * 0.5 if qx < 0 else -math.pi * 0.5
            props.append(prop(glb, (qx, 0.0, qz), rot=(0.0, yaw, 0.0)))

    # Triumphal arches / viaducts framing avenues
    for az in (-66.0, 22.0):
        props.append(prop("viaduct_arch", (0.0, 0.0, az), collides=False, casts_shadow=True))
    if harbor:
        for hx in (-36.0, 36.0):
            props.append(prop("harbor_crane", (hx, 0.0, -68.0)))
            props.append(prop("canal_bridge", (hx * 0.5, 0.0, -68.0)))
    if map_id == "aussenbezirk":
        for gx, gz in ((-14.0, -22.0), (14.0, -22.0), (-14.0, 14.0), (14.0, 14.0)):
            props.append(prop("garden_planter", (gx, 0.0, gz)))

    # Brass gas lamps along avenues & plaza corners
    lamp_spots = [
        (-11.0, -11.0), (11.0, -11.0), (-11.0, 11.0), (11.0, 11.0),
        (-11.0, -28.0), (11.0, -28.0), (-11.0, 28.0), (11.0, 28.0),
        (-28.0, -11.0), (28.0, -11.0), (-28.0, 11.0), (28.0, 11.0),
    ]
    for lx, lz in lamp_spots:
        props.append(prop("brass_lamp", (lx, 0.0, lz), collides=False))
        lights.append({"pos": [lx, 4.9, lz], "color": [1.0, 0.68, 0.34], "radius": 14.0, "intensity": 2.2})
        pois.append({"id": f"lamp_{int(lx)}_{int(lz)}", "kind": "lamp", "pos": [lx + 0.8, 0.0, lz], "yaw": 0.0, "targetMap": "", "targetSite": -1})

    # Moored Victorian airships overhead
    props.append(prop("airship_moored", (-28.0, 34.0, 26.0), rot=(0.0, 0.42, 0.0), collides=False))
    props.append(prop("airship_moored", (34.0, 42.0, -24.0), rot=(0.0, -0.55, 0.0), collides=False))

    # Elevator / District link POIs + towers
    lift_positions = [(-22.0, -22.0, math.pi * 0.25), (22.0, -22.0, -math.pi * 0.25),
                      (-22.0, 22.0, math.pi * 0.75), (22.0, 22.0, -math.pi * 0.75)]
    for idx, (dest, site_i) in enumerate(links):
        px, pz, pyaw = lift_positions[idx % len(lift_positions)]
        props.append(prop("lift_tower", (px, 0.0, pz), rot=(0.0, pyaw, 0.0)))
        lights.append({"pos": [px + math.sin(pyaw) * 2.5, 5.2, pz + math.cos(pyaw) * 2.5], "color": [1.0, 0.72, 0.36], "radius": 13.0, "intensity": 2.1})
        pois.append({"id": f"lift_{idx}", "kind": "lift", "pos": [px, 0.0, pz], "yaw": pyaw, "targetMap": dest, "targetSite": site_i})
    if has_undercity:
        props.append(prop("lift_tower", (0.0, 0.0, -34.0), rot=(0.0, 0.0, 0.0)))
        pois.append({"id": "undercity_lift", "kind": "undercity", "pos": [0.0, 0.0, -34.0], "yaw": 0.0, "targetMap": "atoxic", "targetSite": 0})
        pois.append({"id": "atoxic_lift", "kind": "lift", "pos": [18.0, 0.0, -34.0], "yaw": 0.0, "targetMap": "atoxic", "targetSite": 0})

    pois.append({"id": "market_0", "kind": "market", "pos": [-8.0, 0.0, -8.0], "yaw": 0.8, "targetMap": "", "targetSite": -1})
    pois.append({"id": "bench_0", "kind": "bench", "pos": [8.0, 0.0, -8.0], "yaw": -0.8, "targetMap": "", "targetSite": -1})

    return {
        "id": map_id,
        "name": name,
        "motto": motto,
        "skybox": "maps/sky_aetherhaven.png",
        "navmesh": f"maps/{map_id}/navmesh.bin",
        "sunDir": [0.46, 0.42, 0.78],
        "sunColor": [2.85, 2.15, 1.42],
        "fogColor": [0.78, 0.70, 0.58],
        "fogDensity": 0.0036,
        "ambientBounce": [0.22, 0.17, 0.13],
        "iblIntensity": 1.25,
        "timeOfDay": 0.68,
        "groundY": 0.0,
        "bounds": [-84.0, -84.0, 84.0, 84.0],
        "playerSpawn": [0.0, 0.2, -2.0],
        "spawnYaw": 0.0,
        "props": props,
        "lights": lights,
        "probes": probes,
        "steamVents": vents,
        "pois": pois,
    }


def make_atoxic_scene():
    props = []
    lights = []
    probes = [
        {"pos": [0.0, 6.0, 0.0], "radius": 45.0, "tint": [0.45, 0.98, 0.90]},
        {"pos": [0.0, 6.0, 34.0], "radius": 40.0, "tint": [0.35, 1.0, 0.92]},
    ]
    vents = []
    pois = []

    for gz in range(-4, 5):
        for gx in range(-4, 5):
            props.append(prop("atoxic_floor_slab", (gx * 16.0, 0.0, gz * 16.0), collides=True, walkable=True, casts_shadow=False))

    # Central Aether Reactor Core
    props.append(prop("atoxic_reactor_core", (0.0, 0.0, 32.0)))
    lights.append({"pos": [0.0, 8.5, 32.0], "color": [0.22, 0.98, 0.88], "radius": 48.0, "intensity": 5.5})
    lights.append({"pos": [0.0, 14.0, 22.0], "color": [0.26, 0.94, 0.85], "radius": 34.0, "intensity": 3.5})

    # Elevated catwalk & industrial pipe towers
    props.append(prop("atoxic_catwalk", (-12.0, 4.2, 8.0), collides=False, casts_shadow=True))
    props.append(prop("atoxic_catwalk", (12.0, 4.2, 8.0), collides=False, casts_shadow=True))
    for px, pz in ((-18.0, 24.0), (18.0, 24.0), (-26.0, 8.0), (26.0, 8.0), (-24.0, -24.0), (24.0, -24.0)):
        props.append(prop("atoxic_pipe_cluster", (px, 0.0, pz)))
        vents.append({"pos": [px, 11.0, pz], "dir": [0.0, 1.0, 0.0], "radius": 1.6, "color": [0.45, 0.85, 0.80]})

    # Perimeter slum dwellings & cavernous rock arches
    for bx in (-36.0, -52.0, 36.0, 52.0):
        for bz in (-48.0, -26.0, 26.0, 48.0):
            props.append(prop("atoxic_slum_block", (bx, 0.0, bz), rot=(0.0, math.pi * 0.5 if bx < 0 else -math.pi * 0.5, 0.0)))
    for ax, az in ((-44.0, 0.0), (44.0, 0.0), (-44.0, 34.0), (44.0, 34.0)):
        props.append(prop("atoxic_archway", (ax, 0.0, az), rot=(0.0, math.pi * 0.5, 0.0), collides=False))

    # Teal Aether lanterns
    for lx, lz in ((-10.0, -10.0), (10.0, -10.0), (-10.0, 12.0), (10.0, 12.0), (-14.0, 26.0), (14.0, 26.0)):
        props.append(prop("atoxic_teal_lantern", (lx, 0.0, lz), collides=False))
        lights.append({"pos": [lx, 4.7, lz], "color": [0.24, 0.96, 0.86], "radius": 18.0, "intensity": 3.0})

    props.append(prop("lift_tower", (0.0, 0.0, -26.0)))
    pois.append({"id": "lift_up", "kind": "lift", "pos": [0.0, 0.0, -26.0], "yaw": 0.0, "targetMap": "industriebezirk", "targetSite": 0})
    pois.append({"id": "undercity_boss", "kind": "undercity", "pos": [0.0, 0.0, 20.0], "yaw": 0.0, "targetMap": "", "targetSite": -1})

    return {
        "id": "atoxic",
        "name": "ATOXIC",
        "motto": "Das dunkle Herz unter der Stadt",
        "skybox": "maps/sky_atoxic.png",
        "navmesh": "maps/atoxic/navmesh.bin",
        "sunDir": [-0.25, -0.45, 0.55],
        "sunColor": [0.22, 0.48, 0.50],
        "fogColor": [0.05, 0.16, 0.17],
        "fogDensity": 0.0085,
        "ambientBounce": [0.05, 0.18, 0.16],
        "iblIntensity": 0.95,
        "timeOfDay": 0.08,
        "groundY": 0.0,
        "bounds": [-72.0, -72.0, 72.0, 72.0],
        "playerSpawn": [0.0, 0.2, -4.0],
        "spawnYaw": 0.0,
        "props": props,
        "lights": lights,
        "probes": probes,
        "steamVents": vents,
        "pois": pois,
    }


def main():
    build_skyboxes()
    build_env_kit()
    scenes = [
        make_aetherhaven_scene("innenstadt", "INNENSTADT", "Macht, Pracht und Politik", "cathedral_spire",
                               [("industriebezirk", 0), ("dietiefe", 0), ("aussenbezirk", 0), ("wissenschaftsbezirk", 0)]),
        make_aetherhaven_scene("industriebezirk", "INDUSTRIEBEZIRK", "Dampf, Stahl und Fortschritt", "foundry_chimney",
                               [("innenstadt", 0), ("hafenviertel", 0)], has_undercity=True, foundry=True),
        make_aetherhaven_scene("hafenviertel", "HAFENVIERTEL", "Handel, Waren und Abenteuer", "triumphal_arch",
                               [("industriebezirk", 1), ("wissenschaftsbezirk", 0), ("dietiefe", 1)], harbor=True),
        make_aetherhaven_scene("dietiefe", "DIE TIEFE", "Schmutz, Armut und Geheimnisse", "foundry_chimney",
                               [("innenstadt", 1), ("hafenviertel", 2), ("aussenbezirk", 1)]),
        make_aetherhaven_scene("wissenschaftsbezirk", "WISSENSCHAFTSBEZIRK", "Forschung, Erfindung und Erkenntnis", "glass_dome_hall",
                               [("innenstadt", 3), ("hafenviertel", 1)]),
        make_aetherhaven_scene("aussenbezirk", "AUSSENBEZIRK", "Felder, Anlagen und Weite", "triumphal_arch",
                               [("innenstadt", 2), ("dietiefe", 2)]),
        make_atoxic_scene(),
    ]
    for sc in scenes:
        d = os.path.join(MAPS_DIR, sc["id"])
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, "scene.json"), "w", encoding="utf-8") as f:
            json.dump(sc, f, indent=2)
    print(f"Generated PBR env kit, skyboxes, and {len(scenes)} authored map scenes in {MAPS_DIR}")


if __name__ == "__main__":
    main()

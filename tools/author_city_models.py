#!/usr/bin/env python3
"""Authors multi-material hand-modeled architectural .glb landmarks and hero props for Aetherhaven."""
import json
import math
import os
import struct
import numpy as np


MATERIALS = {
    "stone":  (0.92, 0.89, 0.84, 1.0),
    "brick":  (0.88, 0.72, 0.62, 1.0),
    "cobble": (0.85, 0.85, 0.85, 1.0),
    "slate":  (0.76, 0.80, 0.88, 1.0),
    "iron":   (0.55, 0.56, 0.60, 1.0),
    "brass":  (0.98, 0.82, 0.44, 1.0),
    "glass":  (0.75, 0.86, 0.96, 1.0),
    "lamp":   (1.00, 0.82, 0.45, 1.0),
    "wood":   (0.78, 0.60, 0.44, 1.0),
    "banner": (0.88, 0.22, 0.18, 1.0),
}


class GlbBuilder:
    def __init__(self):
        self.parts = {}

    def _part(self, mat):
        if mat not in self.parts:
            self.parts[mat] = {"pos": [], "nrm": [], "uv": [], "col": [], "idx": []}
        return self.parts[mat]

    def add_quad(self, mat, p0, p1, p2, p3, tile_u=1.0, tile_v=1.0, col=(1.0, 1.0, 1.0, 1.0)):
        pt = self._part(mat)
        p0, p1, p2, p3 = [np.asarray(p, dtype=np.float32) for p in (p0, p1, p2, p3)]
        e1 = p1 - p0
        e2 = p2 - p0
        n = np.cross(e1, e2)
        ln = float(np.linalg.norm(n))
        n = n / ln if ln > 1e-8 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        w = float(np.linalg.norm(p1 - p0)) * tile_u
        h = float(np.linalg.norm(p3 - p0)) * tile_v
        base = len(pt["pos"])
        for p, uv in zip((p0, p1, p2, p3), ((0.0, 0.0), (w, 0.0), (w, h), (0.0, h))):
            pt["pos"].append(p)
            pt["nrm"].append(n)
            pt["uv"].append(np.array(uv, dtype=np.float32))
            pt["col"].append(np.array(col, dtype=np.float32))
        pt["idx"].extend([base, base + 1, base + 2, base, base + 2, base + 3])

    def add_tri(self, mat, p0, p1, p2, col=(1.0, 1.0, 1.0, 1.0)):
        pt = self._part(mat)
        p0, p1, p2 = [np.asarray(p, dtype=np.float32) for p in (p0, p1, p2)]
        n = np.cross(p1 - p0, p2 - p0)
        ln = float(np.linalg.norm(n))
        n = n / ln if ln > 1e-8 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        u_len = float(np.linalg.norm(p1 - p0))
        v_len = float(np.linalg.norm(p2 - p0))
        base = len(pt["pos"])
        for p, uv in zip((p0, p1, p2), ((0.0, 0.0), (u_len, 0.0), (u_len * 0.5, v_len))):
            pt["pos"].append(p)
            pt["nrm"].append(n)
            pt["uv"].append(np.array(uv, dtype=np.float32))
            pt["col"].append(np.array(col, dtype=np.float32))
        pt["idx"].extend([base, base + 1, base + 2])

    def box(self, mat, center, size, col=(1.0, 1.0, 1.0, 1.0)):
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        c000 = (cx - hx, cy - hy, cz - hz)
        c100 = (cx + hx, cy - hy, cz - hz)
        c110 = (cx + hx, cy + hy, cz - hz)
        c010 = (cx - hx, cy + hy, cz - hz)
        c001 = (cx - hx, cy - hy, cz + hz)
        c101 = (cx + hx, cy - hy, cz + hz)
        c111 = (cx + hx, cy + hy, cz + hz)
        c011 = (cx - hx, cy + hy, cz + hz)
        ao_bot = (col[0], col[1], col[2], col[3] * 0.85)
        self.add_quad(mat, c001, c101, c111, c011, col=col)
        self.add_quad(mat, c100, c000, c010, c110, col=col)
        self.add_quad(mat, c101, c100, c110, c111, col=col)
        self.add_quad(mat, c000, c001, c011, c010, col=col)
        self.add_quad(mat, c011, c111, c110, c010, col=col)
        self.add_quad(mat, c000, c100, c101, c001, col=ao_bot)

    def tapered_box(self, mat, cx, y0, y1, cz, w0, d0, w1, d1, col=(1.0, 1.0, 1.0, 1.0)):
        hx0, hz0 = w0 * 0.5, d0 * 0.5
        hx1, hz1 = w1 * 0.5, d1 * 0.5
        b00, b10, b11, b01 = (cx - hx0, y0, cz - hz0), (cx + hx0, y0, cz - hz0), (cx + hx0, y0, cz + hz0), (cx - hx0, y0, cz + hz0)
        t00, t10, t11, t01 = (cx - hx1, y1, cz - hz1), (cx + hx1, y1, cz - hz1), (cx + hx1, y1, cz + hz1), (cx - hx1, y1, cz + hz1)
        self.add_quad(mat, b01, b11, t11, t01, col=col)
        self.add_quad(mat, b10, b00, t00, t10, col=col)
        self.add_quad(mat, b11, b10, t10, t11, col=col)
        self.add_quad(mat, b00, b01, t01, t00, col=col)
        self.add_quad(mat, t01, t11, t10, t00, col=col)
        self.add_quad(mat, b00, b10, b11, b01, col=col)

    def pyramid(self, mat, cx, y0, y1, cz, w, d, col=(1.0, 1.0, 1.0, 1.0)):
        hx, hz = w * 0.5, d * 0.5
        p00, p10, p11, p01 = (cx - hx, y0, cz - hz), (cx + hx, y0, cz - hz), (cx + hx, y0, cz + hz), (cx - hx, y0, cz + hz)
        apex = (cx, y1, cz)
        self.add_tri(mat, p01, p11, apex, col=col)
        self.add_tri(mat, p11, p10, apex, col=col)
        self.add_tri(mat, p10, p00, apex, col=col)
        self.add_tri(mat, p00, p01, apex, col=col)
        self.add_quad(mat, p00, p10, p11, p01, col=col)

    def lathe_y(self, mat, center, profile, segs=16, rot_offset=0.0, col=(1.0, 1.0, 1.0, 1.0)):
        cx, cy, cz = center
        ang = [rot_offset + 2.0 * math.pi * k / segs for k in range(segs + 1)]
        ca = [math.cos(a) for a in ang]
        sa = [math.sin(a) for a in ang]
        for i in range(len(profile) - 1):
            r0, y0 = profile[i]
            r1, y1 = profile[i + 1]
            if abs(r0) < 1e-5 and abs(r1) < 1e-5:
                continue
            for k in range(segs):
                p00 = (cx + r0 * sa[k], cy + y0, cz + r0 * ca[k])
                p10 = (cx + r0 * sa[k + 1], cy + y0, cz + r0 * ca[k + 1])
                p11 = (cx + r1 * sa[k + 1], cy + y1, cz + r1 * ca[k + 1])
                p01 = (cx + r1 * sa[k], cy + y1, cz + r1 * ca[k])
                if r0 < 1e-5:
                    self.add_tri(mat, p00, p11, p01, col=col)
                elif r1 < 1e-5:
                    self.add_tri(mat, p00, p10, p11, col=col)
                else:
                    self.add_quad(mat, p00, p10, p11, p01, col=col)

    def dome(self, mat, center, radius, height, segs=20, rings=8, col=(1.0, 1.0, 1.0, 1.0)):
        prof = []
        for r in range(rings + 1):
            t = 0.5 * math.pi * r / rings
            prof.append((radius * math.cos(t), height * math.sin(t)))
        self.lathe_y(mat, center, prof, segs=segs, col=col)

    def cylinder_between(self, mat, a, b, r0, r1=None, segs=10, col=(1.0, 1.0, 1.0, 1.0)):
        if r1 is None:
            r1 = r0
        a = np.asarray(a, dtype=np.float32)
        b = np.asarray(b, dtype=np.float32)
        axis = b - a
        ln = float(np.linalg.norm(axis))
        if ln < 1e-6:
            return
        d = axis / ln
        up = np.array([0.0, 1.0, 0.0], dtype=np.float32) if abs(d[1]) < 0.92 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
        u = np.cross(up, d)
        u /= float(np.linalg.norm(u))
        v = np.cross(d, u)
        c0 = [a + (u * math.cos(2.0 * math.pi * k / segs) + v * math.sin(2.0 * math.pi * k / segs)) * r0 for k in range(segs + 1)]
        c1 = [b + (u * math.cos(2.0 * math.pi * k / segs) + v * math.sin(2.0 * math.pi * k / segs)) * r1 for k in range(segs + 1)]
        for k in range(segs):
            self.add_quad(mat, c0[k], c0[k + 1], c1[k + 1], c1[k], col=col)

    def arch_span(self, mat, cx, cy, cz, span, height, depth, pier_w=1.4, segs=12, along_x=True, col=(1.0, 1.0, 1.0, 1.0)):
        r = span * 0.5 - pier_w
        spring_y = height - r - 1.2
        if spring_y < 1.0:
            spring_y = height * 0.45
            r = min(r, height - spring_y - 0.6)
        for sx in (-1.0, 1.0):
            px = (span * 0.5 - pier_w * 0.5) * sx
            if along_x:
                self.box(mat, (cx + px, cy + spring_y * 0.5, cz), (pier_w, spring_y, depth), col=col)
            else:
                self.box(mat, (cx, cy + spring_y * 0.5, cz + px), (depth, spring_y, pier_w), col=col)
        for k in range(segs):
            a0 = math.pi * (1.0 - k / segs)
            a1 = math.pi * (1.0 - (k + 1) / segs)
            x0, y0 = math.cos(a0) * r, spring_y + math.sin(a0) * r
            x1, y1 = math.cos(a1) * r, spring_y + math.sin(a1) * r
            tx0 = max(-span * 0.5, min(span * 0.5, x0))
            tx1 = max(-span * 0.5, min(span * 0.5, x1))
            if along_x:
                self.add_quad(mat, (cx + x0, cy + y0, cz + depth * 0.5), (cx + x1, cy + y1, cz + depth * 0.5),
                              (cx + tx1, cy + height, cz + depth * 0.5), (cx + tx0, cy + height, cz + depth * 0.5), col=col)
                self.add_quad(mat, (cx + x1, cy + y1, cz - depth * 0.5), (cx + x0, cy + y0, cz - depth * 0.5),
                              (cx + tx0, cy + height, cz - depth * 0.5), (cx + tx1, cy + height, cz - depth * 0.5), col=col)
                self.add_quad(mat, (cx + x0, cy + y0, cz - depth * 0.5), (cx + x1, cy + y1, cz - depth * 0.5),
                              (cx + x1, cy + y1, cz + depth * 0.5), (cx + x0, cy + y0, cz + depth * 0.5), col=col)
            else:
                self.add_quad(mat, (cx + depth * 0.5, cy + y0, cz + x0), (cx + depth * 0.5, cy + y1, cz + x1),
                              (cx + depth * 0.5, cy + height, cz + tx1), (cx + depth * 0.5, cy + height, cz + tx0), col=col)
                self.add_quad(mat, (cx - depth * 0.5, cy + y1, cz + x1), (cx - depth * 0.5, cy + y0, cz + x0),
                              (cx - depth * 0.5, cy + height, cz + tx0), (cx - depth * 0.5, cy + height, cz + tx1), col=col)
                self.add_quad(mat, (cx - depth * 0.5, cy + y0, cz + x0), (cx + depth * 0.5, cy + y1, cz + x1),
                              (cx + depth * 0.5, cy + y1, cz + x1), (cx - depth * 0.5, cy + y0, cz + x0), col=col)
        top_w = span - 2 * pier_w
        if along_x:
            self.box(mat, (cx, cy + height - 0.35, cz), (span, 0.7, depth * 1.04), col=col)
        else:
            self.box(mat, (cx, cy + height - 0.35, cz), (depth * 1.04, 0.7, span), col=col)

    def write_glb(self, path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        bin_buf = bytearray()
        buffer_views = []
        accessors = []
        materials = []
        primitives = []

        def add_bytes(raw, target):
            while len(bin_buf) % 4 != 0:
                bin_buf.append(0)
            off = len(bin_buf)
            bin_buf.extend(raw)
            bv_id = len(buffer_views)
            buffer_views.append({"buffer": 0, "byteOffset": off, "byteLength": len(raw), "target": target})
            return bv_id

        for mat_name, d in self.parts.items():
            if not d["idx"]:
                continue
            mat_idx = len(materials)
            bc = MATERIALS.get(mat_name, (1.0, 1.0, 1.0, 1.0))
            materials.append({"name": mat_name, "pbrMetallicRoughness": {"baseColorFactor": list(bc)}})

            pos = np.asarray(d["pos"], dtype=np.float32)
            nrm = np.asarray(d["nrm"], dtype=np.float32)
            uv = np.asarray(d["uv"], dtype=np.float32)
            col = np.asarray(d["col"], dtype=np.float32)
            idx = np.asarray(d["idx"], dtype=np.uint32)

            p_min = pos.min(axis=0).tolist()
            p_max = pos.max(axis=0).tolist()
            n_verts = len(pos)

            acc_pos = len(accessors)
            accessors.append({"bufferView": add_bytes(pos.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC3", "min": p_min, "max": p_max})
            acc_nrm = len(accessors)
            accessors.append({"bufferView": add_bytes(nrm.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC3"})
            acc_uv = len(accessors)
            accessors.append({"bufferView": add_bytes(uv.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC2"})
            acc_col = len(accessors)
            accessors.append({"bufferView": add_bytes(col.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC4"})
            acc_idx = len(accessors)
            accessors.append({"bufferView": add_bytes(idx.tobytes(), 34963), "componentType": 5125, "count": len(idx), "type": "SCALAR"})

            primitives.append({
                "attributes": {"POSITION": acc_pos, "NORMAL": acc_nrm, "TEXCOORD_0": acc_uv, "COLOR_0": acc_col},
                "indices": acc_idx,
                "material": mat_idx,
            })

        gltf = {
            "asset": {"version": "2.0", "generator": "MMAIRPG author_city_models.py"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0, "name": os.path.splitext(os.path.basename(path))[0]}],
            "meshes": [{"primitives": primitives}],
            "materials": materials,
            "accessors": accessors,
            "bufferViews": buffer_views,
            "buffers": [{"byteLength": len(bin_buf)}],
        }
        while len(bin_buf) % 4 != 0:
            bin_buf.append(0)
        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "

        total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_buf)
        with open(path, "wb") as f:
            f.write(struct.pack("<III", 0x46546C67, 2, total_len))
            f.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
            f.write(json_bytes)
            f.write(struct.pack("<II", len(bin_buf), 0x004E4942))
            f.write(bin_buf)
        tris = sum(len(d["idx"]) // 3 for d in self.parts.values())
        print(f"Wrote {path} ({tris} tris, {len(primitives)} materials)")


def build_grand_cathedral():
    g = GlbBuilder()
    # Stepped Gothic podium (faces South -Z)
    g.box("stone", (0, 0.9, 0), (32.0, 1.8, 46.0))
    g.box("stone", (0, 2.2, 1.0), (29.5, 0.8, 43.0))
    for k in range(6):
        step_z = -24.0 + k * 0.8
        g.box("stone", (0, 0.15 + k * 0.30, step_z), (14.0 - k * 0.4, 0.30, 0.85))
    # Main nave + transept + apse
    g.box("stone", (0, 14.0, 4.0), (20.0, 24.0, 34.0))
    g.box("stone", (0, 13.0, 6.0), (30.0, 22.0, 12.0))
    g.lathe_y("stone", (0, 2.6, 20.5), [(8.8, 0.0), (8.8, 22.0), (9.3, 23.0), (0.0, 23.0)], segs=12)
    g.dome("slate", (0, 25.6, 20.5), 9.0, 5.5, segs=12, rings=5)
    # Pitched copper/slate nave roof
    for z in range(-10, 20, 4):
        g.tapered_box("slate", 0, 26.0, 33.5, float(z), 20.8, 4.1, 0.8, 4.1)
    g.box("brass", (0, 33.7, 5.0), (0.6, 0.7, 30.0))
    # Flying buttresses along nave flanks
    for sx in (-1.0, 1.0):
        for z in (-8.0, -2.0, 12.0, 17.5):
            g.box("stone", (sx * 12.8, 10.5, z), (2.4, 17.0, 2.2))
            g.pyramid("stone", sx * 12.8, 19.0, 22.8, z, 2.6, 2.4)
            g.cylinder_between("stone", (sx * 12.6, 17.5, z), (sx * 9.8, 22.5, z), 0.75, 0.65, segs=8)
    # West Grand Facade & Twin 54m Bell Towers
    g.box("stone", (0, 15.0, -16.5), (27.5, 25.0, 4.2))
    g.arch_span("stone", 0, 2.6, -18.2, 8.0, 12.0, 2.4, pier_w=1.2)
    g.box("wood", (0, 6.2, -17.3), (4.6, 7.2, 0.5))
    g.box("brass", (0, 11.0, -18.5), (9.2, 0.7, 2.6))
    for sx in (-1.0, 1.0):
        g.arch_span("stone", sx * 8.2, 2.6, -18.0, 4.4, 9.5, 2.0, pier_w=0.8)
        g.box("lamp", (sx * 8.2, 5.8, -17.3), (2.2, 4.6, 0.4))
    # Glowing rose window
    g.lathe_y("brass", (0, 19.5, -18.8), [(4.4, 0.0), (4.4, 0.9), (3.8, 0.9), (3.8, 0.0)], segs=18)
    g.lathe_y("lamp", (0, 19.5, -18.7), [(3.75, 0.0), (3.75, 0.7), (0.0, 0.7)], segs=18)
    for k in range(12):
        a = 2.0 * math.pi * k / 12.0
        g.cylinder_between("brass", (0, 19.5, -18.8), (math.sin(a) * 3.9, 19.5 + math.cos(a) * 3.9, -18.8), 0.14, 0.10, segs=6)
    for sx in (-1.0, 1.0):
        tx = sx * 9.6
        tz = -16.5
        g.box("stone", (tx, 21.0, tz), (7.6, 37.0, 7.6))
        g.box("stone", (tx, 39.8, tz), (8.2, 1.0, 8.2))
        g.tapered_box("stone", tx, 40.3, 47.0, tz, 6.6, 6.6, 6.0, 6.0)
        g.box("lamp", (tx, 34.0, tz - 3.82), (2.4, 5.8, 0.25))
        g.box("brass", (tx, 34.0, tz - 3.90), (2.7, 6.1, 0.12))
        g.pyramid("slate", tx, 47.0, 57.5, tz, 6.4, 6.4)
        g.lathe_y("brass", (tx, 57.5, tz), [(0.35, 0.0), (0.15, 2.2), (0.42, 2.6), (0.08, 4.5)], segs=8)
    # Central 68m Octagonal Crossing Lantern + Ribbed Copper Dome
    g.lathe_y("stone", (0, 26.0, 6.0), [(7.2, 0.0), (7.2, 14.0), (7.6, 14.6), (6.5, 15.2), (6.5, 22.0), (0.0, 22.0)], segs=8)
    for k in range(8):
        a = (k + 0.5) * math.pi / 4.0
        wx, wz = math.sin(a) * 6.55, 6.0 + math.cos(a) * 6.55
        g.box("lamp", (wx, 34.5, wz), (1.8, 5.5, 0.5))
    g.dome("brass", (0, 48.0, 6.0), 6.4, 8.8, segs=16, rings=8)
    g.lathe_y("brass", (0, 56.6, 6.0), [(1.4, 0.0), (1.4, 3.8), (0.35, 4.6), (0.08, 11.4)], segs=8)
    # Clerestory glowing windows along nave
    for sx in (-1.0, 1.0):
        for z in (-7.0, -3.0, 1.0, 11.0, 15.0):
            g.box("lamp", (sx * 10.05, 19.0, z), (0.2, 5.6, 1.9))
            g.box("stone", (sx * 10.15, 15.8, z), (0.45, 0.4, 2.3))
    return g


def build_stone_viaduct():
    g = GlbBuilder()
    total_span = 36.0
    g.arch_span("stone", 0.0, 0.0, 0.0, 16.0, 12.6, 8.4, pier_w=1.5, segs=12, along_x=True)
    g.arch_span("stone", -13.0, 0.0, 0.0, 10.0, 12.6, 8.4, pier_w=1.4, segs=10, along_x=True)
    g.arch_span("stone", 13.0, 0.0, 0.0, 10.0, 12.6, 8.4, pier_w=1.4, segs=10, along_x=True)
    for px in (-17.2, -7.8, 7.8, 17.2):
        g.box("stone", (px, 5.0, 0.0), (1.9, 10.2, 9.2))
    g.box("cobble", (0, 12.9, 0), (total_span + 0.6, 0.5, 8.2))
    for sz in (-4.1, 4.1):
        g.box("stone", (0, 13.4, sz), (total_span + 0.6, 1.1, 0.55))
        g.box("iron", (0, 14.1, sz), (total_span + 0.4, 0.35, 0.18))
        for x in (-14.0, -7.0, 0.0, 7.0, 14.0):
            g.lathe_y("iron", (x, 13.9, sz), [(0.16, 0.0), (0.09, 3.2), (0.14, 3.4)], segs=8)
            g.box("lamp", (x, 17.55, sz), (0.36, 0.46, 0.36))
            g.pyramid("brass", x, 17.78, 18.12, sz, 0.48, 0.48)
    return g


def build_triumphal_arch():
    g = GlbBuilder()
    g.box("stone", (-6.2, 6.2, 0), (5.6, 12.4, 6.4))
    g.box("stone", (6.2, 6.2, 0), (5.6, 12.4, 6.4))
    g.arch_span("stone", 0.0, 0.0, 0.0, 8.0, 12.4, 6.2, pier_w=0.6, segs=12, along_x=True)
    g.box("stone", (0, 13.0, 0), (19.0, 1.4, 7.2))
    g.box("brass", (0, 13.85, 0), (19.3, 0.4, 7.4))
    g.box("stone", (0, 15.2, 0), (17.8, 2.4, 6.2))
    g.box("brass", (0, 15.2, -3.15), (9.5, 1.4, 0.25))
    g.box("brass", (0, 15.2, 3.15), (9.5, 1.4, 0.25))
    for sx in (-6.2, 6.2):
        for sz in (-3.28, 3.28):
            g.box("stone", (sx - 1.8, 6.2, sz), (0.65, 11.4, 0.5))
            g.box("stone", (sx + 1.8, 6.2, sz), (0.65, 11.4, 0.5))
            g.box("brass", (sx, 11.5, sz), (1.1, 1.1, 0.3))
        g.box("banner", (sx, 11.2, -3.45), (1.4, 4.6, 0.12))
        g.box("banner", (sx, 11.2, 3.45), (1.4, 4.6, 0.12))
    return g


def build_foundry_reactor():
    g = GlbBuilder()
    g.box("brick", (0, 1.2, 0), (28.0, 2.4, 28.0))
    g.lathe_y("iron", (0, 2.4, 0), [(9.5, 0.0), (9.5, 17.5), (10.2, 18.2), (8.0, 20.5), (7.6, 26.0), (0.0, 26.0)], segs=16)
    for k in range(8):
        a = k * math.pi / 4.0
        px, pz = math.sin(a) * 9.8, math.cos(a) * 9.8
        g.box("iron", (px, 12.0, pz), (1.8, 19.0, 1.8))
    for y in (9.0, 17.5):
        g.lathe_y("brass", (0, y, 0), [(10.3, 0.0), (10.3, 0.9), (9.6, 0.9), (9.6, 0.0)], segs=18)
    for sx in (-1.0, 1.0):
        g.box("lamp", (sx * 9.55, 6.0, 0), (0.4, 4.2, 5.2))
        g.box("lamp", (0, 6.0, sx * 9.55), (5.2, 4.2, 0.4))
        # Flanking copper pressure spheres
        g.dome("brass", (sx * 11.0, 12.0, sx * 8.0), 3.6, 3.6, segs=14, rings=6)
        g.dome("brass", (sx * 11.0, 12.0, sx * 8.0), 3.6, -3.6, segs=14, rings=6)
        # Towering smokestacks
        g.lathe_y("brick", (sx * 10.5, 2.4, -sx * 9.5), [(2.4, 0.0), (1.7, 26.0), (1.3, 39.0), (1.8, 39.6), (0.0, 39.6)], segs=12)
        g.lathe_y("iron", (sx * 10.5, 2.4, -sx * 9.5), [(2.46, 12.0), (2.46, 13.0), (1.95, 25.0), (1.95, 26.0), (1.85, 38.6), (1.85, 39.8)], segs=12)
    g.dome("brass", (0, 28.4, 0), 7.6, 6.2, segs=16, rings=7)
    g.lathe_y("lamp", (0, 34.4, 0), [(1.6, 0.0), (1.2, 2.8), (0.0, 3.2)], segs=12)
    return g


def build_observatory_dome():
    g = GlbBuilder()
    g.lathe_y("stone", (0, 0.0, 0), [(13.5, 0.0), (13.5, 2.2), (11.6, 2.4), (11.2, 16.5), (12.2, 17.5), (0.0, 17.5)], segs=20)
    for k in range(12):
        a = k * 2.0 * math.pi / 12.0
        px, pz = math.sin(a) * 11.8, math.cos(a) * 11.8
        g.lathe_y("stone", (px, 2.4, pz), [(0.55, 0.0), (0.48, 14.0), (0.70, 14.6), (0.0, 14.6)], segs=8)
        if k % 2 == 0:
            wx, wz = math.sin(a + math.pi / 12.0) * 11.25, math.cos(a + math.pi / 12.0) * 11.25
            g.box("lamp", (wx, 10.2, wz), (1.6, 4.4, 1.6))
    # Rotating brass gallery & copper dome
    g.lathe_y("brass", (0, 17.5, 0), [(11.8, 0.0), (11.8, 1.2), (10.8, 1.4), (0.0, 1.4)], segs=24)
    g.dome("slate", (0, 18.8, 0), 10.6, 11.2, segs=24, rings=10)
    for k in range(8):
        a = k * math.pi / 4.0
        g.cylinder_between("brass", (math.sin(a) * 10.6, 18.8, math.cos(a) * 10.6),
                           (math.sin(a) * 2.2, 29.8, math.cos(a) * 2.2), 0.25, 0.22, segs=6)
    # Huge refractor telescope barrel emerging at +38 deg
    g.cylinder_between("brass", (0, 22.5, 0), (0, 31.0, -13.5), 1.45, 1.15, segs=14)
    g.cylinder_between("glass", (0, 30.8, -13.2), (0, 31.3, -14.0), 1.12, 1.12, segs=14)
    g.lathe_y("lamp", (0, 30.2, 0), [(2.4, 0.0), (2.4, 0.6), (0.0, 2.4)], segs=12)
    return g


def build_clock_citadel():
    g = GlbBuilder()
    g.tapered_box("stone", 0, 0.0, 6.0, 0, 12.0, 12.0, 10.4, 10.4)
    g.tapered_box("stone", 0, 6.0, 28.0, 0, 9.6, 9.6, 8.6, 8.6)
    g.box("stone", (0, 28.8, 0), (9.6, 1.6, 9.6))
    g.box("stone", (0, 34.0, 0), (8.2, 9.5, 8.2))
    for sx in (-1.0, 1.0):
        for sz in (-1.0, 1.0):
            g.box("stone", (sx * 4.4, 18.0, sz * 4.4), (1.3, 36.0, 1.3))
            g.pyramid("brass", sx * 4.4, 36.0, 41.2, sz * 4.4, 1.5, 1.5)
    for k in range(4):
        a = k * math.pi * 0.5
        dx, dz = math.sin(a), math.cos(a)
        g.box("brass", (dx * 4.2, 34.0, dz * 4.2), (4.8 if abs(dz) > 0.5 else 0.5, 4.8, 4.8 if abs(dx) > 0.5 else 0.5))
        g.box("lamp", (dx * 4.32, 34.0, dz * 4.32), (3.8 if abs(dz) > 0.5 else 0.4, 3.8, 3.8 if abs(dx) > 0.5 else 0.4))
    g.pyramid("slate", 0, 38.8, 50.8, 0, 8.6, 8.6)
    g.lathe_y("brass", (0, 50.6, 0), [(0.45, 0.0), (0.18, 2.0), (0.06, 4.2)], segs=8)
    return g


def build_drydock_gantry():
    g = GlbBuilder()
    g.box("wood", (0, 0.5, 0), (22.0, 1.0, 34.0))
    for z in (-14.0, -4.5, 4.5, 14.0):
        for sx in (-10.0, 10.0):
            g.box("iron", (sx, 11.0, z), (1.3, 21.0, 1.3))
            g.cylinder_between("iron", (sx, 12.0, z), (sx * 0.72, 21.0, z), 0.35, 0.35, segs=6)
        g.box("iron", (0, 21.5, z), (21.6, 1.4, 1.2))
    for sx in (-10.0, 10.0):
        g.box("iron", (sx, 22.4, 0), (1.4, 1.2, 31.0))
        g.box("wood", (sx * 0.85, 8.0, 0), (2.2, 0.4, 32.0))
    # Traveling overhead bridge crane beam & winch
    g.box("iron", (0, 23.2, 2.0), (22.2, 1.8, 2.6))
    g.box("brass", (0, 24.4, 2.0), (3.6, 1.6, 2.8))
    g.cylinder_between("iron", (-0.7, 22.2, 2.0), (-0.7, 13.0, 2.0), 0.14, 0.14, segs=6)
    g.cylinder_between("iron", (0.7, 22.2, 2.0), (0.7, 13.0, 2.0), 0.14, 0.14, segs=6)
    g.box("brass", (0, 12.6, 2.0), (2.2, 1.0, 1.4))
    for z in (-14.0, 14.0):
        for sx in (-9.6, 9.6):
            g.box("lamp", (sx, 20.4, z), (0.8, 0.8, 0.8))
    return g


def build_airship():
    g = GlbBuilder()
    # Ribbed dirigible envelope (28 m long along +Z)
    prof = [
        (0.0, -14.0), (2.0, -12.5), (4.2, -9.0), (5.5, -4.0), (5.8, 1.5),
        (5.4, 6.5), (4.1, 10.5), (2.1, 13.0), (0.0, 14.2),
    ]
    # Build horizontal envelope along Z via manual rings
    segs = 20
    cy = 4.5
    for i in range(len(prof) - 1):
        r0, z0 = prof[i]
        r1, z1 = prof[i + 1]
        for k in range(segs):
            a0 = 2.0 * math.pi * k / segs
            a1 = 2.0 * math.pi * (k + 1) / segs
            p00 = (math.sin(a0) * r0, cy + math.cos(a0) * r0, z0)
            p10 = (math.sin(a1) * r0, cy + math.cos(a1) * r0, z0)
            p11 = (math.sin(a1) * r1, cy + math.cos(a1) * r1, z1)
            p01 = (math.sin(a0) * r1, cy + math.cos(a0) * r1, z1)
            if r0 < 1e-5:
                g.add_tri("slate", p00, p11, p01)
            elif r1 < 1e-5:
                g.add_tri("slate", p00, p10, p11)
            else:
                g.add_quad("slate", p00, p10, p11, p01)
    for z in (-9.0, -4.0, 1.5, 6.5, 10.5):
        r = 5.85 if abs(z - 1.5) < 3 else 4.5
        for k in range(16):
            a0 = 2.0 * math.pi * k / 16
            a1 = 2.0 * math.pi * (k + 1) / 16
            g.cylinder_between("brass", (math.sin(a0) * r, cy + math.cos(a0) * r, z),
                               (math.sin(a1) * r, cy + math.cos(a1) * r, z), 0.16, 0.16, segs=6)
    # Tail fins
    g.box("wood", (0, cy + 3.4, -10.5), (0.25, 4.6, 5.2))
    g.box("wood", (0, cy - 3.4, -10.5), (0.25, 4.6, 5.2))
    g.box("wood", (0, cy, -10.5), (9.2, 0.25, 5.2))
    # Gondola suspended underneath + glowing cabin windows + stern brass propellers
    g.box("wood", (0, -2.4, 0.0), (2.8, 2.2, 11.5))
    g.box("brass", (0, -3.55, 0.0), (3.0, 0.3, 11.8))
    for sx in (-1.42, 1.42):
        for z in (-3.6, -1.2, 1.2, 3.6):
            g.box("lamp", (sx, -2.2, z), (0.12, 0.85, 1.1))
    for sz in (-2.0, 2.0):
        g.cylinder_between("brass", (0, 0.0, sz), (sz * 0.9, -1.6, sz), 0.14, 0.14, segs=6)
    for sx in (-2.2, 2.2):
        g.cylinder_between("iron", (0, -2.2, -4.5), (sx, -2.2, -5.0), 0.25, 0.25, segs=8)
        g.box("brass", (sx, -2.2, -5.2), (0.15, 2.2, 0.22))
        g.box("brass", (sx, -2.2, -5.2), (2.2, 0.15, 0.22))
    return g


def build_harbor_ship():
    g = GlbBuilder()
    # Ironclad steam galleon hull (32 m long along Z)
    g.tapered_box("wood", 0, -0.5, 3.2, 0.0, 5.4, 24.0, 7.6, 29.0)
    g.tapered_box("iron", 0, -0.8, 2.2, 15.8, 1.0, 2.0, 2.2, 7.0)
    g.box("wood", (0, 3.3, 0.0), (7.6, 0.4, 28.5))
    g.box("wood", (0, 4.4, -10.5), (7.2, 2.2, 7.5))
    g.box("lamp", (0, 4.5, -14.3), (4.6, 1.1, 0.2))
    for sx in (-3.7, 3.7):
        g.box("brass", (sx, 3.8, 0.0), (0.28, 0.7, 28.5))
    # Two tall iron/wood masts & brass smokestack
    for mz in (-4.5, 6.5):
        g.lathe_y("wood", (0, 3.5, mz), [(0.34, 0.0), (0.22, 18.0), (0.08, 22.0)], segs=10)
        g.box("wood", (0, 13.5, mz + 0.35), (10.5, 0.26, 0.26))
        g.box("banner", (0, 10.8, mz + 0.45), (8.8, 4.8, 0.08))
    g.lathe_y("iron", (0, 3.5, 1.0), [(0.95, 0.0), (0.90, 9.5), (1.15, 10.2), (0.0, 10.2)], segs=12)
    g.lathe_y("brass", (0, 11.2, 1.0), [(0.98, 0.0), (0.98, 1.1), (0.0, 1.1)], segs=12)
    return g


def build_hero_statue():
    g = GlbBuilder()
    g.box("stone", (0, 0.6, 0), (6.4, 1.2, 6.4))
    g.box("stone", (0, 2.0, 0), (4.6, 1.6, 4.6))
    g.tapered_box("stone", 0, 2.8, 6.2, 0, 3.6, 3.6, 3.0, 3.0)
    g.box("brass", (0, 4.4, -1.78), (2.2, 1.4, 0.25))
    g.box("brass", (0, 4.4, 1.78), (2.2, 1.4, 0.25))
    # Bronze hero figure atop pedestal
    g.lathe_y("brass", (0, 6.2, 0), [(0.85, 0.0), (0.65, 2.6), (0.88, 3.6), (0.45, 4.4), (0.38, 5.2), (0.0, 5.4)], segs=12)
    g.cylinder_between("brass", (0.8, 9.6, 0.0), (1.8, 11.4, 0.7), 0.24, 0.18, segs=8)
    g.cylinder_between("iron", (1.8, 11.4, 0.7), (2.1, 13.6, 1.0), 0.10, 0.04, segs=6)
    g.box("brass", (-0.95, 9.0, 0.4), (0.25, 1.8, 1.3))
    return g


def build_aether_orrery():
    g = GlbBuilder()
    g.lathe_y("stone", (0, 0.0, 0), [(4.4, 0.0), (4.2, 0.8), (2.8, 1.2), (2.4, 3.2), (0.0, 3.2)], segs=16)
    g.lathe_y("brass", (0, 3.2, 0), [(0.6, 0.0), (0.45, 3.2), (0.0, 3.2)], segs=12)
    # Three nested armillary rings + glowing aether core
    for tilt, r in ((0.35, 3.4), (-0.42, 2.7), (1.1, 2.0)):
        segs = 24
        pts = []
        for k in range(segs):
            a = 2.0 * math.pi * k / segs
            x = math.cos(a) * r
            y = math.sin(a) * math.sin(tilt) * r + 6.8
            z = math.sin(a) * math.cos(tilt) * r
            pts.append((x, y, z))
        for k in range(segs):
            g.cylinder_between("brass", pts[k], pts[(k + 1) % segs], 0.16, 0.16, segs=6)
    g.dome("lamp", (0, 6.8, 0), 0.95, 0.95, segs=16, rings=6)
    g.dome("lamp", (0, 6.8, 0), 0.95, -0.95, segs=16, rings=6)
    return g


def build_elevator_pavilion():
    g = GlbBuilder()
    g.box("stone", (0, 0.18, 0), (5.0, 0.36, 5.0))
    for sx in (-1.95, 1.95):
        for sz in (-1.95, 1.95):
            g.box("stone", (sx, 0.65, sz), (0.72, 0.95, 0.72))
            g.lathe_y("iron", (sx, 1.1, sz), [(0.22, 0.0), (0.17, 6.4), (0.26, 6.8), (0.0, 6.8)], segs=10)
            g.lathe_y("brass", (sx, 1.4, sz), [(0.25, 0.0), (0.25, 0.4), (0.25, 5.6), (0.28, 6.0)], segs=10)
    g.box("iron", (0, 8.0, 0), (4.8, 0.48, 4.8))
    g.box("brass", (0, 8.35, 0), (5.2, 0.28, 5.2))
    g.pyramid("slate", 0, 8.5, 10.6, 0, 6.2, 6.2)
    for sd in range(4):
        a = sd * math.pi * 0.5
        dx, dz = math.sin(a), math.cos(a)
        g.box("lamp", (dx * 2.15, 5.8, dz * 2.15), (0.48, 0.65, 0.48))
        g.box("brass", (dx * 2.15, 6.22, dz * 2.15), (0.62, 0.16, 0.62))
    g.lathe_y("brass", (0, 10.6, 0), [(0.45, 0.0), (0.14, 1.2), (0.04, 2.2)], segs=8)
    return g


def build_windmill():
    g = GlbBuilder()
    g.lathe_y("stone", (0, 0.0, 0), [(3.4, 0.0), (3.1, 3.2), (0.0, 3.2)], segs=12)
    g.lathe_y("brick", (0, 3.2, 0), [(2.9, 0.0), (2.2, 9.5), (0.0, 9.5)], segs=12)
    g.dome("slate", (0, 12.7, 0), 2.4, 2.8, segs=12, rings=5)
    g.cylinder_between("wood", (0, 11.8, 0), (0, 11.8, 3.2), 0.36, 0.28, segs=8)
    for k in range(4):
        a = k * math.pi * 0.5 + 0.35
        ex, ey = math.sin(a) * 6.8, 11.8 + math.cos(a) * 6.8
        g.cylinder_between("wood", (0, 11.8, 2.8), (ex, ey, 2.8), 0.18, 0.10, segs=6)
        sx, sy = math.sin(a) * 4.2, 11.8 + math.cos(a) * 4.2
        px, py = math.cos(a) * 0.9, -math.sin(a) * 0.9
        g.add_quad("banner", (sx - px * 0.2, sy - py * 0.2, 2.95), (ex - px * 0.2, ey - py * 0.2, 2.95),
                   (ex + px, ey + py, 2.95), (sx + px, sy + py, 2.95))
    return g


def build_harbor_crane():
    g = GlbBuilder()
    g.box("stone", (0, 0.7, 0), (4.4, 1.4, 4.4))
    g.tapered_box("iron", 0, 1.4, 10.5, 0, 3.2, 3.2, 1.8, 1.8)
    g.box("brass", (0, 10.8, 0), (2.4, 1.0, 2.4))
    g.cylinder_between("iron", (0, 11.0, 0), (0, 20.5, 11.5), 0.55, 0.32, segs=8)
    g.cylinder_between("iron", (0, 14.5, -1.5), (0, 20.5, 11.5), 0.16, 0.16, segs=6)
    g.cylinder_between("iron", (0, 20.2, 11.2), (0, 11.5, 11.2), 0.12, 0.12, segs=6)
    g.box("wood", (0, 10.6, 11.2), (1.8, 1.6, 1.8))
    g.box("lamp", (0, 20.8, 11.5), (0.6, 0.6, 0.6))
    return g


def main():
    out_dir = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets", "models", "city")
    builders = {
        "grand_cathedral.glb": build_grand_cathedral,
        "stone_viaduct.glb": build_stone_viaduct,
        "triumphal_arch.glb": build_triumphal_arch,
        "foundry_reactor.glb": build_foundry_reactor,
        "observatory_dome.glb": build_observatory_dome,
        "clock_citadel.glb": build_clock_citadel,
        "drydock_gantry.glb": build_drydock_gantry,
        "airship.glb": build_airship,
        "harbor_ship.glb": build_harbor_ship,
        "hero_statue.glb": build_hero_statue,
        "aether_orrery.glb": build_aether_orrery,
        "elevator_pavilion.glb": build_elevator_pavilion,
        "windmill.glb": build_windmill,
        "harbor_crane.glb": build_harbor_crane,
    }
    for name, fn in builders.items():
        fn().write_glb(os.path.join(out_dir, name))


if __name__ == "__main__":
    main()

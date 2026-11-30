#!/usr/bin/env python3
"""Authors high-detail multi-material skinned .glb outfits/hair for the 8 hero classes
and hand-modeled .glb weapons matching HumanoidRig and weapons.cpp."""
import json
import math
import os
import struct
import numpy as np


# Exact HumanoidRig bone indices from game/sim/character.cpp
PELVIS = 0
SPINE = 1
CHEST = 2
NECK = 3
HEAD = 4
SHOULDER_L, UPPERARM_L, FOREARM_L, HAND_L = 5, 6, 7, 8
THIGH_L, SHIN_L, FOOT_L = 9, 10, 11
SHOULDER_R, UPPERARM_R, FOREARM_R, HAND_R = 12, 13, 14, 15
THIGH_R, SHIN_R, FOOT_R = 16, 17, 18
BONE_COUNT = 19

MAT_COLORS = {
    "cloth":   (1.0, 1.0, 1.0, 1.0),
    "cloth2":  (1.0, 1.0, 1.0, 1.0),
    "leather": (1.0, 1.0, 1.0, 1.0),
    "metal":   (1.0, 1.0, 1.0, 1.0),
    "trim":    (1.0, 1.0, 1.0, 1.0),
    "glow":    (1.0, 1.0, 1.0, 1.0),
    "hair":    (1.0, 1.0, 1.0, 1.0),
}


def rot_z_mat(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[0, 0], m[0, 1] = c, -s
    m[1, 0], m[1, 1] = s, c
    return m


def rot_y_mat(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[0, 0], m[0, 2] = c, s
    m[2, 0], m[2, 2] = -s, c
    return m


def rot_x_mat(a):
    c, s = math.cos(a), math.sin(a)
    m = np.eye(4, dtype=np.float32)
    m[1, 1], m[1, 2] = c, -s
    m[2, 1], m[2, 2] = s, c
    return m


def trans_mat(x, y, z):
    m = np.eye(4, dtype=np.float32)
    m[0, 3], m[1, 3], m[2, 3] = x, y, z
    return m


def compute_bind_bones():
    specs = [
        (-1, (0.0, 1.0, 0.0), 0.0),         # 0 pelvis
        (0,  (0.0, 0.12, 0.0), 0.0),        # 1 spine
        (1,  (0.0, 0.20, 0.0), 0.0),        # 2 chest
        (2,  (0.0, 0.24, 0.0), 0.0),        # 3 neck
        (3,  (0.0, 0.08, 0.0), 0.0),        # 4 head
        (2,  (0.19, 0.19, 0.0), 0.0),       # 5 shoulder_l
        (5,  (0.03, 0.0, 0.0), +0.42),      # 6 upperarm_l
        (6,  (0.0, -0.29, 0.0), 0.0),       # 7 forearm_l
        (7,  (0.0, -0.26, 0.0), 0.0),       # 8 hand_l
        (0,  (0.10, -0.05, 0.0), +0.05),    # 9 thigh_l
        (9,  (0.0, -0.44, 0.0), 0.0),       # 10 shin_l
        (10, (0.0, -0.43, 0.0), -0.05),     # 11 foot_l
        (2,  (-0.19, 0.19, 0.0), 0.0),      # 12 shoulder_r
        (12, (-0.03, 0.0, 0.0), -0.42),     # 13 upperarm_r
        (13, (0.0, -0.29, 0.0), 0.0),       # 14 forearm_r
        (14, (0.0, -0.26, 0.0), 0.0),       # 15 hand_r
        (0,  (-0.10, -0.05, 0.0), -0.05),   # 16 thigh_r
        (16, (0.0, -0.44, 0.0), 0.0),       # 17 shin_r
        (17, (0.0, -0.43, 0.0), +0.05),     # 18 foot_r
    ]
    world = []
    for parent, off, rz in specs:
        local = trans_mat(*off) @ rot_z_mat(rz)
        w = (world[parent] @ local) if parent >= 0 else local
        world.append(w)
    return world


BIND_BONES = compute_bind_bones()


def xf_pt(mat, p):
    v = mat @ np.array([p[0], p[1], p[2], 1.0], dtype=np.float32)
    return v[:3]


def xf_dir(mat, d):
    return (mat[:3, :3] @ np.asarray(d, dtype=np.float32))


def blend_skin_pair(b0, b1, w1):
    w1 = max(0.0, min(1.0, float(w1)))
    w0 = 1.0 - w1
    if w1 < 1e-4:
        return ((b0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    if w0 < 1e-4:
        return ((b1, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    return ((b0, b1, 0, 0), (w0, w1, 0.0, 0.0))


def auto_torso_skin(y):
    if y < 1.00:
        return blend_skin_pair(PELVIS, SPINE, 0.0)
    if y < 1.12:
        t = (y - 1.00) / 0.12
        return blend_skin_pair(PELVIS, SPINE, t)
    if y < 1.32:
        t = (y - 1.12) / 0.20
        return blend_skin_pair(SPINE, CHEST, t)
    if y < 1.56:
        t = (y - 1.32) / 0.24
        return blend_skin_pair(CHEST, NECK, t)
    return blend_skin_pair(CHEST, NECK, 1.0)


def auto_skirt_skin(x, y):
    if y >= 1.01:
        return auto_torso_skin(y)
    t_leg = min(1.0, max(0.0, (1.01 - y) / 0.38)) * 0.55
    side_blend = min(1.0, max(0.0, abs(x) / 0.09))
    w_leg = t_leg * side_blend
    thigh = THIGH_L if x >= 0 else THIGH_R
    return blend_skin_pair(PELVIS, thigh, w_leg)


class SkinnedBuilder:
    def __init__(self, skinned=True):
        self.skinned = skinned
        self.parts = {}

    def _part(self, mat):
        if mat not in self.parts:
            self.parts[mat] = {"pos": [], "nrm": [], "uv": [], "col": [], "jnt": [], "wgt": [], "idx": []}
        return self.parts[mat]

    def add_vert(self, mat, p, n, uv, ao, jnt=(0, 0, 0, 0), wgt=(1.0, 0.0, 0.0, 0.0)):
        pt = self._part(mat)
        idx = len(pt["pos"])
        nrm = np.asarray(n, dtype=np.float32)
        ln = float(np.linalg.norm(nrm))
        nrm = (nrm / ln) if ln > 1e-8 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        pt["pos"].append(np.asarray(p, dtype=np.float32))
        pt["nrm"].append(nrm)
        pt["uv"].append(np.asarray(uv, dtype=np.float32))
        pt["col"].append(np.array([1.0, 1.0, 1.0, float(ao)], dtype=np.float32))
        pt["jnt"].append(jnt)
        pt["wgt"].append(wgt)
        return idx

    def tri(self, mat, a, b, c):
        self._part(mat)["idx"].extend([a, b, c])

    def quad(self, mat, a, b, c, d):
        self._part(mat)["idx"].extend([a, b, c, a, c, d])

    def add_quad_pts(self, mat, pts, skin, uv_scale=4.0, ao=0.95):
        p0, p1, p2, p3 = [np.asarray(p, dtype=np.float32) for p in pts]
        n = np.cross(p1 - p0, p2 - p0)
        ln = float(np.linalg.norm(n))
        n = n / ln if ln > 1e-8 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
        u = float(np.linalg.norm(p1 - p0)) * uv_scale
        v = float(np.linalg.norm(p3 - p0)) * uv_scale
        ids = [self.add_vert(mat, p, n, uv, ao, skin[k][0], skin[k][1])
               for k, (p, uv) in enumerate(zip((p0, p1, p2, p3), ((0, 0), (u, 0), (u, v), (0, v))))]
        self.quad(mat, *ids)

    def add_grid(self, mat, grid_pts, grid_skin, u_scale=1.0, v_scale=1.0, ao_fn=None, closed_u=False, flip=False):
        rows = len(grid_pts)
        cols = len(grid_pts[0])
        pts = np.asarray(grid_pts, dtype=np.float32)
        # Compute smooth vertex normals by finite differences
        nrms = np.zeros_like(pts)
        for r in range(rows):
            r0 = max(0, r - 1)
            r1 = min(rows - 1, r + 1)
            for c in range(cols):
                c0 = (c - 1) % cols if closed_u else max(0, c - 1)
                c1 = (c + 1) % cols if closed_u else min(cols - 1, c + 1)
                dc = pts[r, c1] - pts[r, c0]
                dr = pts[r1, c] - pts[r0, c]
                n = np.cross(dc, dr)
                if flip:
                    n = -n
                ln = float(np.linalg.norm(n))
                nrms[r, c] = (n / ln) if ln > 1e-8 else np.array([0.0, 1.0, 0.0], dtype=np.float32)

        vids = []
        for r in range(rows):
            rv = []
            vv = (r / max(1, rows - 1)) * v_scale
            for c in range(cols):
                uu = (c / max(1, cols - 1)) * u_scale
                ao = ao_fn(r, c) if ao_fn else 0.96
                jnt, wgt = grid_skin[r][c]
                rv.append(self.add_vert(mat, pts[r, c], nrms[r, c], (uu, vv), ao, jnt, wgt))
            vids.append(rv)

        for r in range(rows - 1):
            for c in range(cols - 1):
                a, b, d, e = vids[r][c], vids[r][c + 1], vids[r + 1][c + 1], vids[r + 1][c]
                if flip:
                    self.quad(mat, a, e, d, b)
                else:
                    self.quad(mat, a, b, d, e)

    def add_thick_shell(self, mat, outer_pts, inner_pts, skin_grid, u_scale=1.0, v_scale=1.0, closed_u=False):
        # Outer surface
        self.add_grid(mat, outer_pts, skin_grid, u_scale, v_scale, ao_fn=lambda r, c: 0.97, closed_u=closed_u, flip=False)
        # Inner surface (flipped)
        self.add_grid(mat, inner_pts, skin_grid, u_scale, v_scale, ao_fn=lambda r, c: 0.72, closed_u=closed_u, flip=True)
        rows = len(outer_pts)
        cols = len(outer_pts[0])
        # Stitch top & bottom rims
        for r, out_dir in ((0, True), (rows - 1, False)):
            for c in range(cols - 1):
                o0, o1 = outer_pts[r][c], outer_pts[r][c + 1]
                i0, i1 = inner_pts[r][c], inner_pts[r][c + 1]
                sk = [skin_grid[r][c], skin_grid[r][c + 1], skin_grid[r][c + 1], skin_grid[r][c]]
                if out_dir:
                    self.add_quad_pts(mat, (i0, i1, o1, o0), sk, ao=0.88)
                else:
                    self.add_quad_pts(mat, (o0, o1, i1, i0), sk, ao=0.88)
        if not closed_u:
            for c, side_flip in ((0, False), (cols - 1, True)):
                for r in range(rows - 1):
                    o0, o1 = outer_pts[r][c], outer_pts[r + 1][c]
                    i0, i1 = inner_pts[r][c], inner_pts[r + 1][c]
                    sk = [skin_grid[r][c], skin_grid[r + 1][c], skin_grid[r + 1][c], skin_grid[r][c]]
                    if side_flip:
                        self.add_quad_pts(mat, (o0, o1, i1, i0), sk, ao=0.88)
                    else:
                        self.add_quad_pts(mat, (i0, i1, o1, o0), sk, ao=0.88)

    def box_local(self, mat, bone, center, half, skin=None, ao=0.94, rot=(0, 0, 0)):
        if skin is None:
            skin = ((bone, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        M = BIND_BONES[bone] if bone >= 0 else np.eye(4, dtype=np.float32)
        if any(abs(a) > 1e-6 for a in rot):
            R = trans_mat(*center) @ rot_y_mat(rot[1]) @ rot_x_mat(rot[0]) @ rot_z_mat(rot[2])
            M = M @ R
            cx, cy, cz = 0.0, 0.0, 0.0
        else:
            cx, cy, cz = center
        hx, hy, hz = half
        corners = [
            xf_pt(M, (cx + sx * hx, cy + sy * hy, cz + sz * hz))
            for sx, sy, sz in (
                (-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1),
                (-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1)
            )
        ]
        faces = [
            (0, 1, 2, 3, 1.0), (5, 4, 7, 6, 0.94),
            (1, 5, 6, 2, 0.96), (4, 0, 3, 7, 0.96),
            (3, 2, 6, 7, 1.0),  (4, 5, 1, 0, 0.80),
        ]
        sk4 = [skin, skin, skin, skin]
        for a, b, c, d, f_ao in faces:
            self.add_quad_pts(mat, (corners[a], corners[b], corners[c], corners[d]), sk4, uv_scale=4.0, ao=ao * f_ao)

    def cyl_between_world(self, mat, a, b, r0, r1=None, segs=12, skin0=None, skin1=None, cap0=True, cap1=True, ao=0.95):
        if r1 is None:
            r1 = r0
        a = np.asarray(a, dtype=np.float32)
        b = np.asarray(b, dtype=np.float32)
        axis = b - a
        ln = float(np.linalg.norm(axis))
        if ln < 1e-6:
            return
        d = axis / ln
        up = np.array([0.0, 1.0, 0.0], dtype=np.float32) if abs(d[1]) < 0.9 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
        u = np.cross(up, d)
        u /= float(np.linalg.norm(u))
        v = np.cross(d, u)
        if skin0 is None:
            skin0 = ((0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        if skin1 is None:
            skin1 = skin0
        ring0, ring1 = [], []
        for k in range(segs + 1):
            ang = 2.0 * math.pi * k / segs
            dir_r = u * math.cos(ang) + v * math.sin(ang)
            ring0.append(a + dir_r * r0)
            ring1.append(b + dir_r * r1)
        self.add_grid(mat, [ring0, ring1], [[skin0] * (segs + 1), [skin1] * (segs + 1)], u_scale=1.5, v_scale=1.0,
                      ao_fn=lambda r, c: ao, closed_u=True, flip=False)
        if cap0 and r0 > 1e-5:
            ca = self.add_vert(mat, a, -d, (0.5, 0.5), ao * 0.9, *skin0)
            pts = [self.add_vert(mat, p, -d, (0.0, 0.0), ao * 0.9, *skin0) for p in ring0]
            for k in range(segs):
                self.tri(mat, ca, pts[k + 1], pts[k])
        if cap1 and r1 > 1e-5:
            cb = self.add_vert(mat, b, d, (0.5, 0.5), ao, *skin1)
            pts = [self.add_vert(mat, p, d, (0.0, 0.0), ao, *skin1) for p in ring1]
            for k in range(segs):
                self.tri(mat, cb, pts[k], pts[k + 1])

    def cyl_local(self, mat, bone, p0, p1, r0, r1=None, segs=12, skin0=None, skin1=None, cap0=True, cap1=True, ao=0.95):
        if skin0 is None:
            skin0 = ((max(0, bone), 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        M = BIND_BONES[bone] if bone >= 0 else np.eye(4, dtype=np.float32)
        self.cyl_between_world(mat, xf_pt(M, p0), xf_pt(M, p1), r0, r1, segs, skin0, skin1, cap0, cap1, ao)

    def lathe_world(self, mat, origin, axis, x_dir, profile, segs=16, skin=None, ao=0.95):
        if skin is None:
            skin = ((0, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        origin = np.asarray(origin, dtype=np.float32)
        ay = np.asarray(axis, dtype=np.float32)
        ay /= float(np.linalg.norm(ay))
        ax = np.asarray(x_dir, dtype=np.float32)
        ax = ax - ay * float(np.dot(ax, ay))
        ax /= float(np.linalg.norm(ax))
        az = np.cross(ax, ay)
        grid = []
        sgrid = []
        for r_val, y_val in profile:
            row = []
            srow = []
            for k in range(segs + 1):
                a = 2.0 * math.pi * k / segs
                p = origin + ay * y_val + (ax * math.cos(a) + az * math.sin(a)) * r_val
                row.append(p)
                srow.append(skin)
            grid.append(row)
            sgrid.append(srow)
        self.add_grid(mat, grid, sgrid, u_scale=1.5, v_scale=1.0, ao_fn=lambda r, c: ao, closed_u=True, flip=True)

    def rivet_local(self, mat, bone, pos, normal, radius=0.006, segs=8):
        M = BIND_BONES[bone] if bone >= 0 else np.eye(4, dtype=np.float32)
        wp = xf_pt(M, pos)
        wn = xf_dir(M, normal)
        ln = float(np.linalg.norm(wn))
        wn = wn / ln if ln > 1e-6 else np.array([0, 0, 1], dtype=np.float32)
        skin = ((max(0, bone), 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        self.cyl_between_world(mat, wp - wn * (radius * 0.2), wp + wn * (radius * 0.7), radius, radius * 0.6, segs, skin, skin, False, True, ao=0.98)

    def strap_local(self, mat, bone, points_local, width=0.024, thick=0.005, closed=True, skin_fn=None):
        M = BIND_BONES[bone] if bone >= 0 else np.eye(4, dtype=np.float32)
        wpts = [xf_pt(M, p) for p in points_local]
        c = np.mean(wpts, axis=0)
        npts = len(wpts)
        outer, inner = [], []
        sgrid = []
        for h_idx, h_off in enumerate((-width * 0.5, width * 0.5)):
            ro, ri, rs = [], [], []
            for k in range(npts):
                p = wpts[k]
                out = np.array([p[0] - c[0], 0.0, p[2] - c[2]], dtype=np.float32)
                ln = float(np.linalg.norm(out))
                out = out / ln if ln > 1e-6 else np.array([0.0, 0.0, 1.0], dtype=np.float32)
                ro.append(p + out * thick + np.array([0, h_off, 0], dtype=np.float32))
                ri.append(p + np.array([0, h_off, 0], dtype=np.float32))
                rs.append(skin_fn(p) if skin_fn else ((max(0, bone), 0, 0, 0), (1.0, 0.0, 0.0, 0.0)))
            if closed:
                ro.append(ro[0])
                ri.append(ri[0])
                rs.append(rs[0])
            outer.append(ro)
            inner.append(ri)
            sgrid.append(rs)
        self.add_thick_shell(mat, outer, inner, sgrid, u_scale=3.0, v_scale=0.3, closed_u=closed)

    def sphere_local(self, mat, bone, center, radii, segs=12, rings=8, skin=None, ao=0.96):
        if skin is None:
            skin = ((max(0, bone), 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        M = BIND_BONES[bone] if bone >= 0 else np.eye(4, dtype=np.float32)
        cx, cy, cz = center
        rx, ry, rz = radii
        grid, sgrid = [], []
        for r in range(rings + 1):
            th = math.pi * r / rings
            st, ct = math.sin(th), math.cos(th)
            row, srow = [], []
            for c in range(segs + 1):
                ph = 2.0 * math.pi * c / segs
                p = xf_pt(M, (cx + rx * st * math.sin(ph), cy + ry * ct, cz + rz * st * math.cos(ph)))
                row.append(p)
                srow.append(skin)
            grid.append(row)
            sgrid.append(srow)
        self.add_grid(mat, grid, sgrid, u_scale=1.5, v_scale=1.0, ao_fn=lambda r, c: ao, closed_u=True, flip=False)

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
            materials.append({"name": mat_name, "pbrMetallicRoughness": {"baseColorFactor": list(MAT_COLORS[mat_name])}})

            pos = np.asarray(d["pos"], dtype=np.float32)
            nrm = np.asarray(d["nrm"], dtype=np.float32)
            uv = np.asarray(d["uv"], dtype=np.float32)
            col = np.asarray(d["col"], dtype=np.float32)
            idx = np.asarray(d["idx"], dtype=np.uint32)
            n_verts = len(pos)

            attrs = {
                "POSITION": len(accessors),
            }
            accessors.append({"bufferView": add_bytes(pos.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC3",
                              "min": pos.min(axis=0).tolist(), "max": pos.max(axis=0).tolist()})
            attrs["NORMAL"] = len(accessors)
            accessors.append({"bufferView": add_bytes(nrm.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC3"})
            attrs["TEXCOORD_0"] = len(accessors)
            accessors.append({"bufferView": add_bytes(uv.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC2"})
            attrs["COLOR_0"] = len(accessors)
            accessors.append({"bufferView": add_bytes(col.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC4"})

            if self.skinned:
                jnt = np.asarray(d["jnt"], dtype=np.uint8)
                wgt = np.asarray(d["wgt"], dtype=np.float32)
                attrs["JOINTS_0"] = len(accessors)
                accessors.append({"bufferView": add_bytes(jnt.tobytes(), 34962), "componentType": 5121, "count": n_verts, "type": "VEC4"})
                attrs["WEIGHTS_0"] = len(accessors)
                accessors.append({"bufferView": add_bytes(wgt.tobytes(), 34962), "componentType": 5126, "count": n_verts, "type": "VEC4"})

            acc_idx = len(accessors)
            accessors.append({"bufferView": add_bytes(idx.tobytes(), 34963), "componentType": 5125, "count": len(idx), "type": "SCALAR"})
            primitives.append({"attributes": attrs, "indices": acc_idx, "material": mat_idx})

        gltf = {
            "asset": {"version": "2.0", "generator": "MMAIRPG author_character_models.py"},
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
        return tris


# --------------------------------------------------------------------------- Reusable Anatomical Tailored Builders

def ellipse_ring_pts(cx, y, cz, rx, rz, segs=36, ang0=0.0, ang1=2.0 * math.pi, dent_front=0.0, flare_back=0.0, bust=0.0):
    pts = []
    for k in range(segs + 1):
        a = ang0 + (ang1 - ang0) * (k / segs)
        ca, sa = math.cos(a), math.sin(a)
        px = cx + rx * sa
        dome = bust * (math.exp(-((px - 0.078) / 0.052) ** 2) + math.exp(-((px + 0.078) / 0.052) ** 2)) * (max(0.0, ca) ** 1.4)
        rr_z = rz * (1.0 - dent_front * max(0.0, ca) ** 3 + flare_back * max(0.0, -ca) ** 2) + dome
        pts.append(np.array([px, y, cz + rr_z * ca], dtype=np.float32))
    return pts


def interp_rows(rows_spec, subdiv=2):
    if subdiv <= 1 or len(rows_spec) < 2:
        return rows_spec
    out = []
    for i in range(len(rows_spec) - 1):
        a = rows_spec[i]
        b = rows_spec[i + 1]
        steps = subdiv
        for s in range(steps):
            t = s / steps
            out.append(tuple(a[k] + (b[k] - a[k]) * t for k in range(len(a))))
    out.append(rows_spec[-1])
    return out


def torso_tube(b, mat, rows_spec, thick=0.008, segs=36, open_front_rad=0.0, closed_u=True, skin_fn=None, subdiv=2, bust=0.0):
    outer, inner, sgrid = [], [], []
    ang0 = open_front_rad
    ang1 = 2.0 * math.pi - open_front_rad
    for y, cx, cz, rx, rz, flare_back in interp_rows(rows_spec, subdiv):
        bw = bust * max(0.0, 1.0 - abs(y - 1.405) / 0.085) if bust > 0.0 else 0.0
        ro = ellipse_ring_pts(cx, y, cz, rx + thick, rz + thick, segs, ang0, ang1, flare_back=flare_back, bust=bw)
        ri = ellipse_ring_pts(cx, y, cz, rx, rz, segs, ang0, ang1, flare_back=flare_back * 0.9, bust=bw * 0.92)
        outer.append(ro)
        inner.append(ri)
        rs = [(skin_fn(p[0], p[1]) if skin_fn else auto_torso_skin(p[1])) for p in ro]
        sgrid.append(rs)
    b.add_thick_shell(mat, outer, inner, sgrid, u_scale=2.5, v_scale=2.5, closed_u=closed_u and open_front_rad == 0.0)


def limb_tube_local(b, mat, bone, child_bone, length_y, r_profile, thick=0.006, segs=24, knee_elbow_fade=0.22, subdiv=2):
    M = BIND_BONES[bone]
    outer, inner, sgrid = [], [], []
    for t, rx, rz, cx, cz in interp_rows(r_profile, subdiv):
        y = -t * length_y
        ro, ri, rs = [], [], []
        if child_bone >= 0:
            w_child = max(0.0, (t - (1.0 - knee_elbow_fade)) / knee_elbow_fade) * 0.5
        else:
            w_child = 0.0
        sk = blend_skin_pair(bone, child_bone if child_bone >= 0 else bone, w_child)
        for k in range(segs + 1):
            a = 2.0 * math.pi * k / segs
            sa, ca = math.sin(a), math.cos(a)
            po = xf_pt(M, (cx + (rx + thick) * sa, y, cz + (rz + thick) * ca))
            pi = xf_pt(M, (cx + rx * sa, y, cz + rz * ca))
            ro.append(po)
            ri.append(pi)
            rs.append(sk)
        outer.append(ro)
        inner.append(ri)
        sgrid.append(rs)
    b.add_thick_shell(mat, outer, inner, sgrid, u_scale=1.6, v_scale=2.2, closed_u=True)


def add_boot(b, side, thigh_high=False, plate_shin=False, mat="leather", trim="trim", metal="metal"):
    sh = SHIN_L if side == 0 else SHIN_R
    ft = FOOT_L if side == 0 else FOOT_R
    sx = 1.0 if side == 0 else -1.0
    # Boot shaft along shin
    if thigh_high:
        th = THIGH_L if side == 0 else THIGH_R
        prof = [
            (0.48, 0.068, 0.072, 0.0, 0.0),
            (0.75, 0.064, 0.068, 0.0, 0.0),
            (0.98, 0.062, 0.064, 0.0, 0.005),
        ]
        limb_tube_local(b, mat, th, sh, 0.44, prof, thick=0.007, segs=24, knee_elbow_fade=0.25)
        # Cuffed gold/leather trim band at thigh top
        limb_tube_local(b, trim, th, sh, 0.44, [(0.45, 0.074, 0.077, 0, 0), (0.52, 0.073, 0.076, 0, 0)], thick=0.007, segs=24)
    shaft_prof = [
        (0.02, 0.061, 0.064, 0.0, 0.004),
        (0.28, 0.062, 0.067, 0.0, -0.008),
        (0.65, 0.052, 0.056, 0.0, -0.004),
        (0.98, 0.047, 0.050, 0.0, 0.002),
    ]
    limb_tube_local(b, mat, sh, ft, 0.43, shaft_prof, thick=0.007, segs=24, knee_elbow_fade=0.18)

    # Boot straps & buckles
    for t_strap in (0.18, 0.55):
        y_s = -t_strap * 0.43
        pts = [(math.sin(2 * math.pi * k / 18) * 0.067, y_s, math.cos(2 * math.pi * k / 18) * 0.070) for k in range(18)]
        b.strap_local(trim, sh, pts, width=0.022, thick=0.005)
        b.box_local(metal, sh, (sx * 0.069, y_s, 0.01), (0.005, 0.018, 0.018))

    # Optional front armored greave plate & knee poleyn
    if plate_shin or thigh_high:
        Ms = BIND_BONES[sh]
        sk = ((sh, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
        b.box_local(metal, sh, (0.0, -0.02, 0.068), (0.048, 0.042, 0.018), skin=sk)
        b.box_local(trim, sh, (0.0, -0.02, 0.082), (0.036, 0.026, 0.008), skin=sk)
    if plate_shin:
        Ms = BIND_BONES[sh]
        outer, inner, sgrid = [], [], []
        for r in range(8):
            t = r / 7.0
            y = -0.06 - t * 0.32
            rad = 0.072 - 0.014 * t
            ro, ri, rs = [], [], []
            for c in range(11):
                a = -0.9 + 1.8 * (c / 10.0)
                ro.append(xf_pt(Ms, (math.sin(a) * (rad + 0.008), y, math.cos(a) * (rad + 0.010))))
                ri.append(xf_pt(Ms, (math.sin(a) * rad, y, math.cos(a) * rad)))
                rs.append(((sh, 0, 0, 0), (1.0, 0.0, 0.0, 0.0)))
            outer.append(ro)
            inner.append(ri)
            sgrid.append(rs)
        b.add_thick_shell(metal, outer, inner, sgrid, u_scale=1.0, v_scale=2.0)
        b.rivet_local(trim, sh, (0.035, -0.09, 0.068), (0.5, 0, 0.86), 0.006)
        b.rivet_local(trim, sh, (-0.035, -0.09, 0.068), (-0.5, 0, 0.86), 0.006)

    sk_ft = ((ft, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    # Contoured full-coverage boot vamp, enclosed rounded toe & stacked heel
    b.cyl_local(mat, ft, (0.0, -0.022, 0.00), (0.0, -0.042, 0.175), 0.056, 0.048, segs=14, skin0=sk_ft, skin1=sk_ft)
    b.sphere_local(trim if plate_shin else mat, ft, (0.0, -0.044, 0.180), (0.054, 0.038, 0.050), segs=14, rings=8, skin=sk_ft)
    b.cyl_local(mat, ft, (0.0, -0.028, -0.025), (0.0, -0.074, -0.025), 0.050, 0.048, segs=12, skin0=sk_ft, skin1=sk_ft)
    b.cyl_local(metal, ft, (0.0, -0.070, -0.01), (0.0, -0.070, 0.195), 0.052, 0.046, segs=12, skin0=sk_ft, skin1=sk_ft)


def add_trousers(b, fem=False, mat="cloth2"):
    # Hip pelvis brief shell
    w_scale = 1.08 if fem else 1.04
    torso_tube(b, mat, [
        (0.89, 0.0, 0.0, 0.180 * w_scale, 0.136, 0.0),
        (0.97, 0.0, 0.0, 0.188 * w_scale, 0.142, 0.0),
        (1.06, 0.0, 0.0, 0.168, 0.128, 0.0),
    ], thick=0.008, segs=32)
    for side in (0, 1):
        th = THIGH_L if side == 0 else THIGH_R
        sh = SHIN_L if side == 0 else SHIN_R
        prof = [
            (0.00, 0.106, 0.108, 0.0, 0.0),
            (0.35, 0.096, 0.098, 0.0, 0.0),
            (0.75, 0.082, 0.084, 0.0, 0.0),
            (0.98, 0.070, 0.072, 0.0, 0.004),
        ]
        limb_tube_local(b, mat, th, sh, 0.44, prof, thick=0.008, segs=24, knee_elbow_fade=0.20)


def add_garter_legs(b, strap_mat="leather", trim="trim", metal="metal"):
    for side in (0, 1):
        th = THIGH_L if side == 0 else THIGH_R
        sx = 1.0 if side == 0 else -1.0
        for t in (0.28, 0.44):
            y = -t * 0.44
            pts = [(math.sin(2 * math.pi * k / 20) * 0.086, y, math.cos(2 * math.pi * k / 20) * 0.088) for k in range(20)]
            b.strap_local(strap_mat, th, pts, width=0.022, thick=0.005)
            b.box_local(trim, th, (sx * 0.088, y, 0.0), (0.006, 0.016, 0.018))


def add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False):
    fa = FOREARM_L if side == 0 else FOREARM_R
    ha = HAND_L if side == 0 else HAND_R
    sx = 1.0 if side == 0 else -1.0
    mat_arm = metal if heavy else leather
    prof = [
        (0.18 if not heavy else 0.04, 0.054, 0.052, 0.0, 0.0),
        (0.55, 0.050, 0.048, 0.0, 0.0),
        (0.95, 0.043, 0.042, 0.0, 0.0),
    ]
    limb_tube_local(b, mat_arm, fa, ha, 0.26, prof, thick=0.007, segs=20, knee_elbow_fade=0.18)
    # Bracer trim cuff
    limb_tube_local(b, trim, fa, ha, 0.26, [(0.16, 0.060, 0.058, 0, 0), (0.24, 0.059, 0.057, 0, 0)], thick=0.006, segs=20)
    if heavy:
        b.box_local(metal, fa, (sx * 0.02, 0.01, -0.048), (0.046, 0.045, 0.022))
        b.rivet_local(trim, fa, (sx * 0.03, -0.10, 0.052), (sx * 0.4, 0, 0.9), 0.005)
    # Armored knuckles & palm guard
    b.box_local(mat_arm, ha, (0.0, -0.05, 0.0), (0.036, 0.045, 0.044))
    b.box_local(trim, ha, (sx * 0.032, -0.055, 0.01), (0.008, 0.025, 0.040))


def add_pauldron(b, side, size=1.0, lames=3, metal="metal", trim="trim", winged=False, bladed=False):
    ua = UPPERARM_L if side == 0 else UPPERARM_R
    sx = 1.0 if side == 0 else -1.0
    Mu = BIND_BONES[ua]
    sk = ((ua, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    for i in range(lames):
        outer, inner, sgrid = [], [], []
        rx = (0.096 + 0.008 * i) * size
        ry = (0.088 if i == 0 else 0.068) * size
        rz = (0.104 + 0.008 * i) * size
        cy = (0.026 - 0.042 * i) * size
        cx = sx * 0.010
        th0 = 0.0 if i == 0 else 1.05
        th1 = 1.38 if i == 0 else 1.66
        span = 1.80 if i == 0 else 1.70
        for r in range(6):
            v = r / 5.0
            ro, ri, rs = [], [], []
            for c in range(13):
                u = c / 12.0
                gothic = 0.22 * (1.0 - abs(2.0 * u - 1.0))
                th = th0 + (th1 + gothic - th0) * v
                ph = (u - 0.5) * 2.0 * span
                st, ct, sp, cp = math.sin(th), math.cos(th), math.sin(ph), math.cos(ph)
                dx, dy, dz = sx * rx * st * cp, ry * ct, rz * st * sp
                n = np.array([dx / max(rx * rx, 1e-4), dy / max(ry * ry, 1e-4), dz / max(rz * rz, 1e-4)], dtype=np.float32)
                n /= float(np.linalg.norm(n))
                p_loc = np.array([cx + dx, cy + dy, dz], dtype=np.float32)
                ro.append(xf_pt(Mu, p_loc + n * 0.007))
                ri.append(xf_pt(Mu, p_loc))
                rs.append(sk)
            outer.append(ro)
            inner.append(ri)
            sgrid.append(rs)
        b.add_thick_shell(metal, outer, inner, sgrid, u_scale=1.4, v_scale=1.0)
        # Raised brass trim rim on lower edge
        b.add_thick_shell(trim,
                          [[p + np.array([0.003 * sx, -0.002, 0.003], dtype=np.float32) for p in outer[-1]], outer[-2]],
                          [inner[-1], inner[-2]],
                          [sgrid[-1], sgrid[-2]], u_scale=1.4, v_scale=0.3)
        for c in (2, 6, 10):
            b.rivet_local(trim, ua, (cx + sx * rx * 0.85 * math.cos((c / 12.0 - 0.5) * 2.0 * span), cy - 0.01,
                                     rz * 0.85 * math.sin((c / 12.0 - 0.5) * 2.0 * span)), (sx, 0.2, 0), 0.006 * size)
    b.sphere_local(trim, ua, (sx * 0.010, 0.026 * size + rx * 0.12, 0.0), (0.022 * size, 0.020 * size, 0.022 * size), segs=10, rings=6, skin=sk)
    if winged:
        b.box_local(metal, ua, (sx * 0.05 * size, 0.125 * size, -0.02), (0.012 * size, 0.095 * size, 0.045 * size), skin=sk, rot=(0, 0, -sx * 0.35))
        b.box_local(trim, ua, (sx * 0.06 * size, 0.130 * size, -0.02), (0.008 * size, 0.088 * size, 0.018 * size), skin=sk, rot=(0, 0, -sx * 0.35))
    if bladed:
        b.box_local(metal, ua, (sx * 0.09 * size, 0.095 * size, 0.0), (0.055 * size, 0.012 * size, 0.045 * size), skin=sk, rot=(0, 0, sx * 0.45))
        b.box_local(trim, ua, (sx * 0.12 * size, 0.115 * size, 0.0), (0.015 * size, 0.008 * size, 0.036 * size), skin=sk, rot=(0, 0, sx * 0.45))


def add_open_coat(b, mat="cloth", trim="trim", lap_mat="leather", top_y=1.50, bot_y=0.44, waist_r=0.148, hem_r=0.27, open_rad=0.40, fem=False):
    # Main open-front coat drape (hollow flared skirt)
    bust_rx = 0.168 if fem else 0.188
    bust_rz = 0.125 if fem else 0.126
    rows = [
        (bot_y,       0.0, 0.0, hem_r, hem_r * 0.88, 0.18),
        (bot_y + 0.25, 0.0, 0.0, hem_r * 0.88, hem_r * 0.78, 0.14),
        (0.95,        0.0, 0.0, 0.188 if fem else 0.182, 0.148, 0.08),
        (1.13,        0.0, 0.0, waist_r, waist_r * 0.76, 0.03),
        (1.34,        0.0, 0.0, bust_rx, bust_rz, 0.0),
        (top_y,       0.0, 0.0, 0.155 if fem else 0.175, 0.110, 0.0),
    ]
    torso_tube(b, mat, rows, thick=0.012, segs=36, open_front_rad=open_rad, closed_u=False, skin_fn=auto_skirt_skin)

    # Turned-out lapels & brass buttons along front opening
    ang0 = open_rad
    for side_sgn in (-1.0, 1.0):
        a = side_sgn * (ang0 - 0.05)
        for k in range(5):
            yy = 1.15 + k * 0.082
            rx_y = waist_r + (bust_rx - waist_r) * (k / 4.0)
            rz_y = waist_r * 0.76 + (bust_rz - waist_r * 0.76) * (k / 4.0)
            px = math.sin(a) * (rx_y + 0.016)
            pz = math.cos(a) * (rz_y + 0.016)
            sk = auto_torso_skin(yy)
            b.box_local(lap_mat, -1, (px, yy, pz), (0.020, 0.042, 0.010), skin=sk, rot=(0, a * 0.4, 0))
            b.rivet_local(trim, -1, (px * 1.03, yy, pz + 0.011), (0, 0, 1), 0.007)

    # High Victorian coat collar (back & sides)
    collar_rows = [
        (1.50, 0.0, -0.01, 0.118, 0.105, 0.0),
        (1.61, 0.0, -0.02, 0.128, 0.114, 0.0),
    ]
    torso_tube(b, mat, collar_rows, thick=0.010, segs=24, open_front_rad=0.72, closed_u=False)


def add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=True, fem=False):
    ua = UPPERARM_L if side == 0 else UPPERARM_R
    fa = FOREARM_L if side == 0 else FOREARM_R
    ha = HAND_L if side == 0 else HAND_R
    r_arm = 0.056 if fem else 0.063
    limb_tube_local(b, mat, ua, fa, 0.29, [(0.04, r_arm * 1.12, r_arm * 1.12, 0, 0), (0.5, r_arm, r_arm, 0, 0), (0.98, r_arm * 0.92, r_arm * 0.92, 0, 0)], thick=0.007, segs=22)
    limb_tube_local(b, mat, fa, ha, 0.26, [(0.02, r_arm * 0.92, r_arm * 0.92, 0, 0), (0.5, r_arm * 0.85, r_arm * 0.85, 0, 0), (0.85, r_arm * 0.80, r_arm * 0.80, 0, 0)], thick=0.007, segs=20)
    if rolled_cuff:
        limb_tube_local(b, trim, fa, ha, 0.26, [(0.74, r_arm * 0.94, r_arm * 0.94, 0, 0), (0.88, r_arm * 0.96, r_arm * 0.96, 0, 0)], thick=0.007, segs=20)


def add_belt_and_pouches(b, y=1.08, fem=False, leather="leather", trim="trim", metal="metal", glow=None):
    rx = 0.146 if fem else 0.162
    rz = 0.108 if fem else 0.114
    pts = [(math.sin(2 * math.pi * k / 28) * rx, y, math.cos(2 * math.pi * k / 28) * rz) for k in range(28)]
    b.strap_local(leather, -1, pts, width=0.052, thick=0.010, skin_fn=lambda p: auto_torso_skin(y))
    sk = auto_torso_skin(y)
    # Ornate front brass belt buckle
    b.box_local(trim, -1, (0.0, y, rz + 0.014), (0.036, 0.030, 0.008), skin=sk)
    b.box_local(metal, -1, (0.0, y, rz + 0.018), (0.020, 0.016, 0.006), skin=sk)
    # Side hip pouches + vials
    for sx in (-1.0, 1.0):
        b.box_local(leather, -1, (sx * (rx + 0.024), y - 0.035, 0.02), (0.028, 0.052, 0.042), skin=sk)
        b.box_local(trim, -1, (sx * (rx + 0.044), y - 0.020, 0.02), (0.008, 0.016, 0.032), skin=sk)
        if glow:
            b.cyl_local(glow, -1, (sx * (rx + 0.022), y - 0.06, -0.05), (sx * (rx + 0.022), y + 0.015, -0.05), 0.014, 0.014, segs=10, skin0=sk, skin1=sk)
            b.cyl_local(trim, -1, (sx * (rx + 0.022), y + 0.014, -0.05), (sx * (rx + 0.022), y + 0.024, -0.05), 0.016, 0.016, segs=10, skin0=sk, skin1=sk)


def add_cross_harness(b, mat="leather", trim="trim", metal="metal"):
    for sx in (-1.0, 1.0):
        outer, inner, sgrid = [], [], []
        for k in range(11):
            t = k / 10.0
            y = 1.08 + t * 0.41
            x = sx * (-0.11 + t * 0.24)
            z_f = 0.120 + 0.014 * math.sin(t * math.pi)
            sk = auto_torso_skin(y)
            ro, ri, rs = [], [], []
            for w in (-0.018, 0.0, 0.018):
                ro.append(np.array([x + w, y, z_f + 0.008], dtype=np.float32))
                ri.append(np.array([x + w, y, z_f], dtype=np.float32))
                rs.append(sk)
            outer.append(ro)
            inner.append(ri)
            sgrid.append(rs)
        b.add_thick_shell(mat, outer, inner, sgrid, u_scale=0.5, v_scale=2.0)
        b.box_local(trim, -1, (sx * 0.01, 1.28, 0.136), (0.018, 0.020, 0.007), skin=auto_torso_skin(1.28))


def add_gunner_hat(b, masked=False, goggles=True):
    sk = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    Mh = BIND_BONES[HEAD]
    outer, inner, sgrid = [], [], []
    for r in range(6):
        t = r / 5.0
        rad = 0.095 + t * 0.140
        ro, ri, rs = [], [], []
        for c in range(37):
            a = 2.0 * math.pi * c / 36.0
            ca, sa = math.cos(a), math.sin(a)
            curl = 0.022 * t * t * (1.0 - ca * ca) - 0.012 * t * ca
            p = xf_pt(Mh, (rad * sa, 0.152 + curl, -0.012 + rad * ca * 1.06))
            ro.append(p + np.array([0, 0.007, 0], dtype=np.float32))
            ri.append(p)
            rs.append(sk)
        outer.append(ro)
        inner.append(ri)
        sgrid.append(rs)
    b.add_thick_shell("leather", outer, inner, sgrid, u_scale=2.0, v_scale=0.6, closed_u=True)
    b.lathe_world("leather", xf_pt(Mh, (0, 0.155, -0.012)), (0, 1, 0), (1, 0, 0),
                  [(0.098, 0.0), (0.094, 0.055), (0.084, 0.115), (0.060, 0.135), (0.0, 0.138)], segs=28, skin=sk)
    b.lathe_world("trim", xf_pt(Mh, (0, 0.160, -0.012)), (0, 1, 0), (1, 0, 0),
                  [(0.102, 0.0), (0.101, 0.022), (0.097, 0.023)], segs=28, skin=sk)
    if goggles:
        for sx in (-1.0, 1.0):
            b.cyl_local("trim", HEAD, (sx * 0.036, 0.175, 0.072), (sx * 0.036, 0.175, 0.114), 0.022, 0.020, segs=16, skin0=sk, skin1=sk)
            b.cyl_local("glow", HEAD, (sx * 0.036, 0.175, 0.110), (sx * 0.036, 0.175, 0.117), 0.016, 0.016, segs=14, skin0=sk, skin1=sk)
        b.box_local("trim", HEAD, (0.0, 0.175, 0.102), (0.018, 0.008, 0.006), skin=sk)
    if masked:
        b.cyl_local("leather", HEAD, (0.0, 0.024, 0.02), (0.0, 0.020, 0.108), 0.064, 0.044, segs=16, skin0=sk, skin1=sk)
        b.cyl_local("trim", HEAD, (0.0, 0.018, 0.098), (0.0, 0.014, 0.125), 0.020, 0.018, segs=14, skin0=sk, skin1=sk)
        for sx in (-1.0, 1.0):
            b.cyl_local("metal", HEAD, (sx * 0.034, 0.018, 0.095), (sx * 0.044, 0.012, 0.116), 0.013, 0.015, segs=12, skin0=sk, skin1=sk)


def add_hair_bundle(b, style="ponytail", mat="hair"):
    sk_h = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    Mh = BIND_BONES[HEAD]
    grid_pts, sgrid = [], []
    for r in range(8):
        v = r / 7.0
        th = 0.02 + v * 1.48
        row, srow = [], []
        for c in range(29):
            ph = 0.62 + (2.0 * math.pi - 1.24) * (c / 28.0)
            st, ct, sp, cp = math.sin(th), math.cos(th), math.sin(ph), math.cos(ph)
            p = xf_pt(Mh, (0.094 * st * sp, 0.100 + 0.108 * ct, -0.014 + 0.108 * st * cp))
            row.append(p)
            srow.append(sk_h)
        grid_pts.append(row)
        sgrid.append(srow)
    b.add_grid(mat, grid_pts, sgrid, u_scale=3.0, v_scale=2.0, closed_u=False, flip=False)

    for sx in (-1.0, 1.0):
        b.cyl_local(mat, HEAD, (sx * 0.068, 0.160, 0.048), (sx * 0.080, 0.055, 0.046), 0.022, 0.009, segs=10, skin0=sk_h, skin1=sk_h)
        b.cyl_local(mat, HEAD, (sx * 0.048, 0.185, 0.065), (sx * 0.072, 0.118, 0.076), 0.024, 0.010, segs=10, skin0=sk_h, skin1=sk_h)
    b.cyl_local(mat, HEAD, (-0.05, 0.182, 0.068), (0.05, 0.182, 0.068), 0.028, 0.028, segs=10, skin0=sk_h, skin1=sk_h)

    if style == "ponytail":
        sk_n = blend_skin_pair(HEAD, CHEST, 0.35)
        for off_x, len_tail, rad in ((0.0, 0.25, 0.032), (0.018, 0.22, 0.022), (-0.018, 0.21, 0.022)):
            p0 = xf_pt(Mh, (off_x, 0.12, -0.105))
            p1 = xf_pt(Mh, (off_x * 1.4, -0.02 - len_tail * 0.35, -0.155))
            p2 = xf_pt(Mh, (off_x * 1.7, 0.04 - len_tail, -0.135))
            b.cyl_between_world(mat, p0, p1, rad * 0.7, rad, 12, sk_h, sk_n)
            b.cyl_between_world(mat, p1, p2, rad, 0.006, 12, sk_n, sk_n)
        b.cyl_local("trim", HEAD, (0.0, 0.125, -0.100), (0.0, 0.115, -0.120), 0.026, 0.026, segs=12, skin0=sk_h, skin1=sk_h)
    elif style == "topknot":
        b.sphere_local(mat, HEAD, (0.0, 0.225, -0.045), (0.048, 0.052, 0.048), segs=14, rings=10, skin=sk_h)
        b.cyl_local("trim", HEAD, (0.0, 0.195, -0.045), (0.0, 0.215, -0.045), 0.036, 0.038, segs=14, skin0=sk_h, skin1=sk_h)
        for sx in (-1.0, 1.0):
            b.cyl_local(mat, HEAD, (sx * 0.02, 0.23, -0.055), (sx * 0.05, 0.09, -0.145), 0.020, 0.006, segs=10, skin0=sk_h, skin1=sk_h)
    elif style == "bun":
        b.sphere_local(mat, HEAD, (0.0, 0.145, -0.125), (0.052, 0.048, 0.046), segs=14, rings=10, skin=sk_h)
        b.cyl_local("trim", HEAD, (0.0, 0.145, -0.105), (0.0, 0.145, -0.120), 0.034, 0.036, segs=14, skin0=sk_h, skin1=sk_h)
    elif style == "swept":
        for sx in (-1.0, 1.0):
            b.cyl_local(mat, HEAD, (sx * 0.035, 0.205, 0.055), (sx * 0.065, 0.155, -0.085), 0.028, 0.022, segs=10, skin0=sk_h, skin1=sk_h)
        b.cyl_local(mat, HEAD, (0.0, 0.215, 0.040), (0.0, 0.155, -0.100), 0.035, 0.024, segs=12, skin0=sk_h, skin1=sk_h)


def add_goggles_forehead(b):
    sk = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    for sx in (-1.0, 1.0):
        b.cyl_local("trim", HEAD, (sx * 0.036, 0.158, 0.070), (sx * 0.036, 0.158, 0.112), 0.022, 0.020, segs=16, skin0=sk, skin1=sk)
        b.cyl_local("glow", HEAD, (sx * 0.036, 0.158, 0.108), (sx * 0.036, 0.158, 0.115), 0.016, 0.016, segs=14, skin0=sk, skin1=sk)
    b.box_local("leather", HEAD, (0.0, 0.158, -0.010), (0.096, 0.014, 0.102), skin=sk)


def add_boiler_pack(b, twin=True):
    sk = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    xs = (-0.068, 0.068) if twin else (0.0,)
    for x in xs:
        b.cyl_local("metal", CHEST, (x, -0.12, -0.165), (x, 0.12, -0.165), 0.052, 0.052, segs=16, skin0=sk, skin1=sk)
        b.cyl_local("trim", CHEST, (x, -0.11, -0.165), (x, -0.09, -0.165), 0.057, 0.057, segs=16, skin0=sk, skin1=sk)
        b.cyl_local("trim", CHEST, (x, 0.09, -0.165), (x, 0.11, -0.165), 0.057, 0.057, segs=16, skin0=sk, skin1=sk)
        b.cyl_local("glow", CHEST, (x, -0.05, -0.165), (x, 0.05, -0.165), 0.054, 0.054, segs=14, skin0=sk, skin1=sk)
        # Chimney stack rising above shoulders
        b.cyl_local("metal", CHEST, (x, 0.12, -0.165), (x, 0.25, -0.175), 0.018, 0.015, segs=10, skin0=sk, skin1=sk)
        b.cyl_local("trim", CHEST, (x, 0.24, -0.175), (x, 0.265, -0.178), 0.022, 0.022, segs=10, skin0=sk, skin1=sk)
    b.box_local("leather", CHEST, (0.0, 0.0, -0.122), (0.145, 0.115, 0.022), skin=sk)


def add_quiver_pack(b):
    sk = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    Mc = BIND_BONES[CHEST]
    p0 = xf_pt(Mc, (-0.09, -0.12, -0.145))
    p1 = xf_pt(Mc, (0.11, 0.20, -0.155))
    b.cyl_between_world("leather", p0, p1, 0.055, 0.068, 16, sk, sk)
    b.cyl_between_world("trim", p0 + (p1 - p0) * 0.85, p1, 0.072, 0.074, 16, sk, sk)
    # Brass cylinder + bolt fletchings peeking out
    b.cyl_local("trim", CHEST, (-0.11, -0.08, -0.165), (-0.11, 0.08, -0.165), 0.036, 0.036, segs=14, skin0=sk, skin1=sk)
    b.cyl_local("glow", CHEST, (-0.11, -0.03, -0.165), (-0.11, 0.03, -0.165), 0.038, 0.038, segs=12, skin0=sk, skin1=sk)
    for k in range(5):
        a = k * 1.25
        bp0 = p1
        bp1 = p1 + np.array([0.05 + 0.02 * math.cos(a), 0.085, -0.015 + 0.02 * math.sin(a)], dtype=np.float32)
        b.cyl_between_world("cloth2", bp0, bp1, 0.005, 0.014, 6, sk, sk)


# --------------------------------------------------------------------------- 8 Concept-Accurate Hero Models

def build_schuetze_m():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "swept", "hair")
    add_gunner_hat(b, masked=True, goggles=True)
    # Full buttoned waistcoat up to collarbone + open long oxblood duster coat
    torso_tube(b, "cloth2", [
        (1.04, 0.0, 0.006, 0.168, 0.128, 0.0),
        (1.26, 0.0, 0.012, 0.182, 0.136, 0.0),
        (1.46, 0.0, 0.010, 0.198, 0.134, 0.0),
        (1.56, 0.0, 0.000, 0.125, 0.105, 0.0),
    ], thick=0.009, segs=36)
    add_open_coat(b, mat="cloth", trim="trim", lap_mat="leather", top_y=1.53, bot_y=0.45, waist_r=0.172, hem_r=0.30, open_rad=0.42, fem=False)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=True, fem=False)
        add_pauldron(b, side, size=0.92, lames=2, metal="metal", trim="trim", winged=False)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=False, plate_shin=True, mat="leather", trim="trim", metal="metal")
    add_trousers(b, fem=False, mat="cloth2")
    add_belt_and_pouches(b, y=1.08, fem=False, leather="leather", trim="trim", metal="metal")
    add_cross_harness(b, mat="leather", trim="trim", metal="metal")
    add_quiver_pack(b)
    return b


def build_schuetze_f():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "ponytail", "hair")
    add_gunner_hat(b, masked=False, goggles=True)
    # Tailored corset bodice overlapping trouser waist + contoured bust + cropped duster tails
    torso_tube(b, "cloth2", [
        (1.02, 0.0, 0.004, 0.192, 0.144, 0.0),
        (1.12, 0.0, 0.006, 0.156, 0.122, 0.0),
        (1.22, 0.0, 0.008, 0.150, 0.120, 0.0),
        (1.37, 0.0, 0.024, 0.180, 0.158, 0.0),
        (1.44, 0.0, 0.014, 0.170, 0.138, 0.0),
        (1.49, 0.0, 0.002, 0.150, 0.114, 0.0),
    ], thick=0.009, segs=36, bust=0.024)
    add_open_coat(b, mat="cloth", trim="trim", lap_mat="leather", top_y=1.50, bot_y=0.66, waist_r=0.140, hem_r=0.25, open_rad=0.68, fem=True)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=True, fem=True)
        add_pauldron(b, side, size=0.82, lames=2, metal="metal", trim="trim", winged=False)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=True, plate_shin=False, mat="leather", trim="trim", metal="metal")
    add_garter_legs(b, strap_mat="leather", trim="trim", metal="metal")
    add_trousers(b, fem=True, mat="cloth2")
    add_belt_and_pouches(b, y=1.06, fem=True, leather="leather", trim="trim", metal="metal")
    add_cross_harness(b, mat="leather", trim="trim", metal="metal")
    add_quiver_pack(b)
    return b


def add_gothic_helmet(b):
    sk = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    Mh = BIND_BONES[HEAD]
    # Full enclosed domed steam-knight helm with visor slits & brass crest
    outer, inner, sgrid = [], [], []
    for r in range(10):
        th = 0.04 + (r / 9.0) * 2.55
        st, ct = math.sin(th), math.cos(th)
        ro, ri, rs = [], [], []
        for c in range(29):
            ph = 2.0 * math.pi * c / 28.0
            sp, cp = math.sin(ph), math.cos(ph)
            wedge = 0.022 * max(0.0, cp)
            p_loc = np.array([0.112 * st * sp, 0.112 + 0.126 * ct, 0.005 + (0.122 + wedge) * st * cp], dtype=np.float32)
            n = np.array([st * sp, ct, st * cp], dtype=np.float32)
            ro.append(xf_pt(Mh, p_loc + n * 0.008))
            ri.append(xf_pt(Mh, p_loc))
            rs.append(sk)
        outer.append(ro)
        inner.append(ri)
        sgrid.append(rs)
    b.add_thick_shell("metal", outer, inner, sgrid, u_scale=2.0, v_scale=2.0, closed_u=True)
    # Brass brow band, keel crest, glowing visor eyes & breathing grille bars
    b.box_local("trim", HEAD, (0.0, 0.228, 0.005), (0.012, 0.030, 0.125), skin=sk)
    b.box_local("trim", HEAD, (0.0, 0.155, 0.010), (0.120, 0.016, 0.128), skin=sk)
    b.box_local("glow", HEAD, (0.0, 0.112, 0.124), (0.056, 0.012, 0.016), skin=sk)
    for bx in (-0.036, -0.018, 0.0, 0.018, 0.036):
        b.box_local("trim", HEAD, (bx, 0.042, 0.118), (0.005, 0.038, 0.014), skin=sk)


def add_tassets(b, lames=3, fem=False):
    for side in (0, 1):
        sx = 1.0 if side == 0 else -1.0
        th = THIGH_L if side == 0 else THIGH_R
        for i in range(lames):
            y = 1.03 - i * 0.078
            r_x = (0.175 if fem else 0.185) + i * 0.014
            r_z = (0.125 if fem else 0.132) + i * 0.012
            sk = blend_skin_pair(PELVIS, th, 0.35 + 0.18 * i)
            outer, inner, sgrid = [], [], []
            for rr in range(4):
                dy = -rr * 0.022
                ro, ri, rs = [], [], []
                for cc in range(11):
                    u = cc / 10.0
                    a = sx * (0.28 + u * 2.15)
                    sa, ca = math.sin(a), math.cos(a)
                    p = np.array([r_x * sa, y + dy, r_z * ca], dtype=np.float32)
                    n = np.array([sa, 0.2, ca], dtype=np.float32)
                    n /= float(np.linalg.norm(n))
                    ro.append(p + n * 0.008)
                    ri.append(p)
                    rs.append(sk)
                outer.append(ro)
                inner.append(ri)
                sgrid.append(rs)
            b.add_thick_shell("metal", outer, inner, sgrid, u_scale=1.2, v_scale=0.6)
            b.add_thick_shell("trim", [outer[-1], outer[-2]], [inner[-1], inner[-2]], [sgrid[-1], sgrid[-2]], u_scale=1.2, v_scale=0.2)


def build_bollwerk_m():
    b = SkinnedBuilder(True)
    add_gothic_helmet(b)
    # Full segmented Gothic breastplate, plackart & faulds overlapping gorget
    torso_tube(b, "metal", [
        (0.95, 0.0, 0.0, 0.195, 0.146, 0.0),
        (1.08, 0.0, 0.0, 0.184, 0.136, 0.0),
        (1.24, 0.0, 0.0, 0.204, 0.152, 0.0),
        (1.42, 0.0, 0.0, 0.232, 0.168, 0.0),
        (1.49, 0.0, 0.006, 0.195, 0.145, 0.0),
        (1.56, 0.0, 0.0, 0.145, 0.115, 0.0),
    ], thick=0.012, segs=36)
    # Gorget collar
    torso_tube(b, "metal", [(1.52, 0, 0, 0.125, 0.110, 0), (1.60, 0, 0, 0.105, 0.095, 0)], thick=0.009, segs=24)
    # Sternum glowing furnace core & brass ribs
    sk_c = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.cyl_local("trim", CHEST, (0.0, 0.06, 0.142), (0.0, 0.06, 0.170), 0.048, 0.044, segs=18, skin0=sk_c, skin1=sk_c)
    b.cyl_local("glow", CHEST, (0.0, 0.06, 0.162), (0.0, 0.06, 0.176), 0.030, 0.028, segs=16, skin0=sk_c, skin1=sk_c)
    # Shoulder brass signal horn on left shoulder
    b.cyl_local("trim", CHEST, (0.14, 0.21, 0.06), (0.19, 0.31, -0.02), 0.022, 0.045, segs=14, skin0=sk_c, skin1=sk_c)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=False, fem=False)
        add_pauldron(b, side, size=1.18, lames=4, metal="metal", trim="trim", winged=True)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=True)
        add_boot(b, side, thigh_high=False, plate_shin=True, mat="metal", trim="trim", metal="metal")
    add_trousers(b, fem=False, mat="metal")
    add_tassets(b, lames=3, fem=False)
    add_belt_and_pouches(b, y=1.08, fem=False, leather="leather", trim="trim", metal="metal")
    add_boiler_pack(b, twin=True)
    return b


def build_bollwerk_f():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "topknot", "hair")
    # Valkyrie winged circlet
    sk_h = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.box_local("trim", HEAD, (0.0, 0.158, 0.005), (0.098, 0.016, 0.105), skin=sk_h)
    for sx in (-1.0, 1.0):
        b.box_local("trim", HEAD, (sx * 0.105, 0.178, -0.02), (0.012, 0.045, 0.042), skin=sk_h, rot=(0, 0, -sx * 0.45))
    torso_tube(b, "metal", [
        (1.22, 0.0, 0.008, 0.150, 0.118, 0.0),
        (1.37, 0.0, 0.024, 0.182, 0.160, 0.0),
        (1.44, 0.0, 0.014, 0.174, 0.140, 0.0),
        (1.49, 0.0, 0.002, 0.152, 0.115, 0.0),
    ], thick=0.010, segs=36, bust=0.024)
    sk_c = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.cyl_local("trim", CHEST, (0.0, 0.04, 0.134), (0.0, 0.04, 0.158), 0.036, 0.032, segs=16, skin0=sk_c, skin1=sk_c)
    b.cyl_local("glow", CHEST, (0.0, 0.04, 0.150), (0.0, 0.04, 0.163), 0.022, 0.020, segs=14, skin0=sk_c, skin1=sk_c)
    # Asymmetric heavy left shield-shoulder pauldron + sleeker right shoulder
    add_pauldron(b, 0, size=1.15, lames=4, metal="metal", trim="trim", winged=True)
    add_pauldron(b, 1, size=0.80, lames=2, metal="metal", trim="trim", winged=False)
    for side in (0, 1):
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=True)
        add_boot(b, side, thigh_high=True, plate_shin=True, mat="metal", trim="trim", metal="metal")
    add_trousers(b, fem=True, mat="cloth2")
    add_garter_legs(b, strap_mat="leather", trim="trim", metal="metal")
    add_tassets(b, lames=3, fem=True)
    add_belt_and_pouches(b, y=1.06, fem=True, leather="leather", trim="trim", metal="metal")
    add_boiler_pack(b, twin=False)
    return b


def build_feldscher_f():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "bun", "hair")
    add_goggles_forehead(b)
    # Short apothecary field coat overlapping trouser waist + medical armband + potion belt
    torso_tube(b, "cloth2", [
        (1.02, 0.0, 0.006, 0.192, 0.144, 0.0),
        (1.12, 0.0, 0.006, 0.156, 0.122, 0.0),
        (1.24, 0.0, 0.008, 0.150, 0.120, 0.0),
        (1.37, 0.0, 0.024, 0.178, 0.156, 0.0),
        (1.44, 0.0, 0.014, 0.168, 0.138, 0.0),
        (1.49, 0.0, 0.002, 0.148, 0.114, 0.0),
    ], thick=0.009, segs=36, bust=0.024)
    add_open_coat(b, mat="cloth", trim="trim", lap_mat="cloth2", top_y=1.50, bot_y=0.72, waist_r=0.144, hem_r=0.25, open_rad=0.58, fem=True)
    # Medical armband on left upper arm
    limb_tube_local(b, "cloth2", UPPERARM_L, FOREARM_L, 0.29, [(0.38, 0.068, 0.068, 0, 0), (0.62, 0.067, 0.067, 0, 0)], thick=0.006, segs=20)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=True, fem=True)
        add_pauldron(b, side, size=0.80, lames=2, metal="metal", trim="trim", winged=False)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=True, plate_shin=False, mat="leather", trim="trim", metal="metal")
    add_garter_legs(b, strap_mat="leather", trim="trim", metal="metal")
    add_trousers(b, fem=True, mat="cloth2")
    add_belt_and_pouches(b, y=1.06, fem=True, leather="leather", trim="trim", metal="metal", glow="glow")
    # Hip medkit box with glowing gauge
    sk_p = ((PELVIS, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.box_local("cloth2", PELVIS, (0.185, 0.02, 0.04), (0.042, 0.058, 0.056), skin=sk_p)
    b.box_local("glow", PELVIS, (0.228, 0.02, 0.04), (0.006, 0.032, 0.012), skin=sk_p)
    b.box_local("glow", PELVIS, (0.228, 0.02, 0.04), (0.006, 0.012, 0.032), skin=sk_p)
    add_boiler_pack(b, twin=False)
    return b


def build_feldscher_m():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "swept", "hair")
    add_goggles_forehead(b)
    # Long buttoned Victorian surgeon coat & high double-breasted waistcoat
    torso_tube(b, "cloth2", [
        (1.04, 0.0, 0.006, 0.168, 0.128, 0.0),
        (1.26, 0.0, 0.012, 0.182, 0.136, 0.0),
        (1.46, 0.0, 0.010, 0.198, 0.134, 0.0),
        (1.56, 0.0, 0.000, 0.125, 0.105, 0.0),
    ], thick=0.009, segs=36)
    add_open_coat(b, mat="cloth", trim="trim", lap_mat="cloth2", top_y=1.53, bot_y=0.42, waist_r=0.168, hem_r=0.29, open_rad=0.44, fem=False)
    limb_tube_local(b, "cloth2", UPPERARM_L, FOREARM_L, 0.29, [(0.38, 0.072, 0.072, 0, 0), (0.62, 0.071, 0.071, 0, 0)], thick=0.006, segs=20)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth", trim="trim", rolled_cuff=True, fem=False)
        add_pauldron(b, side, size=0.88, lames=2, metal="metal", trim="trim", winged=False)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=False, plate_shin=True, mat="leather", trim="trim", metal="metal")
    add_trousers(b, fem=False, mat="cloth2")
    add_belt_and_pouches(b, y=1.08, fem=False, leather="leather", trim="trim", metal="metal", glow="glow")
    sk_p = ((PELVIS, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.box_local("cloth2", PELVIS, (0.195, 0.02, 0.04), (0.044, 0.060, 0.058), skin=sk_p)
    b.box_local("glow", PELVIS, (0.240, 0.02, 0.04), (0.006, 0.032, 0.012), skin=sk_p)
    add_boiler_pack(b, twin=True)
    return b


def build_klinge_f():
    b = SkinnedBuilder(True)
    add_hair_bundle(b, "topknot", "hair")
    # Closed leather plunge bustier around chest (no front slit, midriff bare below y = 1.24)
    torso_tube(b, "leather", [
        (1.24, 0.0, 0.006, 0.146, 0.116, 0.0),
        (1.37, 0.0, 0.024, 0.180, 0.158, 0.0),
        (1.44, 0.0, 0.014, 0.170, 0.138, 0.0),
        (1.49, 0.0, 0.002, 0.148, 0.114, 0.0),
    ], thick=0.009, segs=36, open_front_rad=0.0, closed_u=True, bust=0.024)
    # Crimson assassin scarf around collar
    torso_tube(b, "cloth", [(1.48, 0, 0, 0.138, 0.118, 0), (1.57, 0, 0, 0.105, 0.095, 0)], thick=0.011, segs=24)
    sk_c = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.cyl_local("trim", CHEST, (0.0, 0.02, 0.132), (0.0, 0.02, 0.152), 0.028, 0.025, segs=14, skin0=sk_c, skin1=sk_c)
    b.cyl_local("glow", CHEST, (0.0, 0.02, 0.146), (0.0, 0.02, 0.156), 0.018, 0.016, segs=12, skin0=sk_c, skin1=sk_c)
    # Asymmetric bladed pauldron on left arm + light shoulder strap on right
    add_pauldron(b, 0, size=1.02, lames=3, metal="metal", trim="trim", bladed=True)
    add_pauldron(b, 1, size=0.72, lames=1, metal="leather", trim="trim", bladed=False)
    for side in (0, 1):
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=True, plate_shin=True, mat="leather", trim="trim", metal="metal")
    # Split crimson/leather waist sash & loincloth tails
    for sx in (-1.0, 1.0):
        b.box_local("cloth", -1, (sx * 0.145, 0.88, -0.04), (0.045, 0.19, 0.012), skin=auto_skirt_skin(sx * 0.14, 0.88), rot=(0, 0, sx * 0.12))
    add_trousers(b, fem=True, mat="cloth2")
    add_garter_legs(b, strap_mat="leather", trim="trim", metal="metal")
    add_belt_and_pouches(b, y=1.05, fem=True, leather="leather", trim="trim", metal="metal")
    return b


def build_klinge_m():
    b = SkinnedBuilder(True)
    # Draped assassin hood/cowl over head + neck scarf
    sk_h = ((HEAD, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    Mh = BIND_BONES[HEAD]
    outer, inner, sgrid = [], [], []
    for r in range(9):
        th = 0.08 + (r / 8.0) * 2.20
        st, ct = math.sin(th), math.cos(th)
        ro, ri, rs = [], [], []
        for c in range(25):
            ph = 0.65 + (2.0 * math.pi - 1.30) * (c / 24.0)
            sp, cp = math.sin(ph), math.cos(ph)
            p_loc = np.array([0.114 * st * sp, 0.115 + 0.118 * ct, -0.01 + 0.118 * st * cp], dtype=np.float32)
            n = np.array([st * sp, ct, st * cp], dtype=np.float32)
            ro.append(xf_pt(Mh, p_loc + n * 0.010))
            ri.append(xf_pt(Mh, p_loc))
            rs.append(sk_h)
        outer.append(ro)
        inner.append(ri)
        sgrid.append(rs)
    b.add_thick_shell("cloth", outer, inner, sgrid, u_scale=2.0, v_scale=1.8)
    # Sculpted leather-and-bronze pectoral cuirass & articulated belly lames up to collarbone
    torso_tube(b, "leather", [
        (1.06, 0.0, 0.006, 0.172, 0.130, 0.0),
        (1.24, 0.0, 0.012, 0.190, 0.144, 0.0),
        (1.44, 0.0, 0.012, 0.204, 0.150, 0.0),
        (1.56, 0.0, 0.000, 0.128, 0.106, 0.0),
    ], thick=0.010, segs=36)
    sk_c = ((CHEST, 0, 0, 0), (1.0, 0.0, 0.0, 0.0))
    b.cyl_local("trim", CHEST, (0.0, 0.06, 0.132), (0.0, 0.06, 0.154), 0.036, 0.032, segs=16, skin0=sk_c, skin1=sk_c)
    b.cyl_local("glow", CHEST, (0.0, 0.06, 0.148), (0.0, 0.06, 0.158), 0.022, 0.020, segs=14, skin0=sk_c, skin1=sk_c)
    for sx in (-1.0, 1.0):
        b.box_local("metal", CHEST, (sx * 0.072, 0.08, 0.122), (0.056, 0.052, 0.016), skin=sk_c)
        b.box_local("metal", CHEST, (sx * 0.055, 0.05, -0.118), (0.062, 0.095, 0.016), skin=sk_c)
    for side in (0, 1):
        add_sleeves(b, side, mat="cloth2", trim="trim", rolled_cuff=False, fem=False)
        add_pauldron(b, side, size=0.96, lames=3, metal="metal", trim="trim", bladed=True)
        add_gloves(b, side, metal="metal", leather="leather", trim="trim", heavy=False)
        add_boot(b, side, thigh_high=False, plate_shin=True, mat="leather", trim="trim", metal="metal")
    add_trousers(b, fem=False, mat="cloth2")
    add_tassets(b, lames=2, fem=False)
    add_belt_and_pouches(b, y=1.07, fem=False, leather="leather", trim="trim", metal="metal")
    return b


# --------------------------------------------------------------------------- 6 Hand-Modeled Weapons (weapons.cpp coords)
# Note: in hand frame grip is along +Z through (0, -0.06, z), blade/barrel +Z, edge -Y.

GRIP_Y = -0.06


def weapon_wrap_grip(b, z0, z1, r, mat="leather", trim="trim"):
    segs = 14
    wraps = max(4, int((z1 - z0) / 0.022))
    prof = [(0.0, z0 - 0.002)]
    for k in range(wraps + 1):
        z = z0 + (z1 - z0) * (k / wraps)
        prof.append((r * 0.94, z))
        if k < wraps:
            prof.append((r * 1.08, z + (z1 - z0) / wraps * 0.5))
    prof.append((0.0, z1 + 0.002))
    b.lathe_world(mat, (0.0, GRIP_Y, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0), prof, segs=segs)
    b.lathe_world(trim, (0.0, GRIP_Y, z0 - 0.018), (0.0, 0.0, 1.0), (1.0, 0.0, 0.0),
                  [(0, -0.012), (r * 1.25, -0.006), (r * 1.35, 0.008), (0, 0.016)], segs=segs)


def add_energy_tube(b, x, y, z0, z1, r):
    b.cyl_between_world("glow", (x, y, z0), (x, y, z1), r, r, segs=16)
    for z in (z0, z1):
        b.cyl_between_world("trim", (x, y, z - 0.010), (x, y, z + 0.010), r * 1.32, r * 1.32, segs=16)
    for k in range(4):
        a = (k + 0.5) * math.pi * 0.5
        dx, dy = math.cos(a) * r * 1.15, math.sin(a) * r * 1.15
        b.cyl_between_world("metal", (x + dx, y + dy, z0), (x + dx, y + dy, z1), r * 0.14, r * 0.14, segs=6)


def build_rifle():
    b = SkinnedBuilder(False)
    # Carved wooden/leather stock & fore-end
    b.box_local("leather", -1, (0.0, -0.068, -0.22), (0.022, 0.052, 0.18))
    b.box_local("leather", -1, (0.0, -0.036, 0.25), (0.020, 0.024, 0.15))
    b.box_local("metal", -1, (0.0, -0.068, -0.405), (0.024, 0.056, 0.008))
    # Heavy receiver + brass side plates
    b.box_local("metal", -1, (0.0, -0.012, 0.09), (0.026, 0.036, 0.10))
    for sx in (-1.0, 1.0):
        b.box_local("trim", -1, (sx * 0.028, -0.012, 0.09), (0.003, 0.026, 0.085))
    # Heavy long octagonal barrel + cooling rings + muzzle brake
    b.cyl_between_world("metal", (0.0, 0.0, 0.16), (0.0, 0.0, 1.18), 0.022, 0.020, segs=16)
    for k in range(6):
        zz = 0.42 + k * 0.11
        b.cyl_between_world("trim", (0.0, 0.0, zz - 0.009), (0.0, 0.0, zz + 0.009), 0.030, 0.030, segs=16)
    b.cyl_between_world("trim", (0.0, 0.0, 1.18), (0.0, 0.0, 1.26), 0.028, 0.024, segs=16)
    # Glowing upper aether chamber, lower feed tubes & steam pressure tank
    add_energy_tube(b, 0.0, 0.024, 0.28, 0.92, 0.024)
    for sx in (-1.0, 1.0):
        b.cyl_between_world("glow", (sx * 0.026, -0.042, 0.16), (sx * 0.022, -0.015, 0.34), 0.006, 0.006, segs=8)
    b.cyl_between_world("metal", (0.0, -0.052, 0.44), (0.0, -0.052, 0.98), 0.026, 0.026, segs=16)
    for zz in (0.48, 0.71, 0.94):
        b.cyl_between_world("trim", (0.0, -0.052, zz - 0.012), (0.0, -0.052, zz + 0.012), 0.031, 0.031, segs=16)
    # Telescopic brass scope & lenses
    b.cyl_between_world("trim", (0.0, 0.040, -0.08), (0.0, 0.040, 0.24), 0.022, 0.019, segs=16)
    b.cyl_between_world("glow", (0.0, 0.040, -0.082), (0.0, 0.040, -0.075), 0.016, 0.016, segs=14)
    b.cyl_between_world("glow", (0.0, 0.040, 0.236), (0.0, 0.040, 0.244), 0.015, 0.015, segs=14)
    return b


def build_hammer():
    b = SkinnedBuilder(False)
    b.cyl_between_world("leather", (0.0, GRIP_Y, -0.26), (0.0, GRIP_Y, 0.88), 0.022, 0.024, segs=16)
    weapon_wrap_grip(b, -0.22, 0.02, 0.021, "cloth2", "trim")
    add_energy_tube(b, 0.0, GRIP_Y, 0.14, 0.56, 0.036)
    # Massive iron & brass hammer head across Y
    b.cyl_between_world("metal", (0.0, GRIP_Y - 0.20, 0.94), (0.0, GRIP_Y + 0.20, 0.94), 0.108, 0.108, segs=22)
    b.cyl_between_world("trim", (0.0, GRIP_Y - 0.21, 0.94), (0.0, GRIP_Y - 0.16, 0.94), 0.118, 0.118, segs=22)
    b.cyl_between_world("trim", (0.0, GRIP_Y + 0.16, 0.94), (0.0, GRIP_Y + 0.21, 0.94), 0.118, 0.118, segs=22)
    b.box_local("glow", -1, (-0.105, GRIP_Y, 0.94), (0.010, 0.085, 0.038))
    b.box_local("glow", -1, (0.105, GRIP_Y, 0.94), (0.010, 0.085, 0.038))
    return b


def build_tower_shield():
    b = SkinnedBuilder(False)
    # Shield in left forearm frame facing +X (matching weapons.cpp::towerShield)
    y0, y1, hw, x0, bulge = -0.66, 0.37, 0.27, 0.088, 0.055
    outer, inner, sgrid = [], [], []
    sk = ((0, 0, 0, 0), (1, 0, 0, 0))
    for r in range(18):
        v = r / 17.0
        yy = y0 + (y1 - y0) * v
        ro, ri, rs = [], [], []
        for c in range(17):
            u = c / 16.0
            xu = 2.0 * u - 1.0
            a = (u - 0.5) * 1.10
            zz = math.sin(a) / math.sin(0.55) * hw
            # Taper top arch slightly
            top_clip = 1.0 - 0.11 * xu * xu
            yc = y0 + (y1 - y0) * min(v, top_clip)
            xx = x0 + bulge * (math.cos(a) - math.cos(0.55)) / (1.0 - math.cos(0.55))
            n = np.array([math.cos(a), 0.0, math.sin(a) * 0.35], dtype=np.float32)
            n /= float(np.linalg.norm(n))
            p = np.array([xx, yc, zz], dtype=np.float32)
            ro.append(p + n * 0.016)
            ri.append(p)
            rs.append(sk)
        outer.append(ro)
        inner.append(ri)
        sgrid.append(rs)
    b.add_thick_shell("metal", outer, inner, sgrid, u_scale=1.6, v_scale=2.2)
    # Rolled brass border trim, central vertical viewing slit & gear emblem
    for c in (0, 16):
        b.add_thick_shell("trim", [[p + np.array([0.008, 0, 0], dtype=np.float32) for p in [row[c] for row in outer]],
                                   [row[c] for row in inner]],
                          [[row[c] for row in inner], [row[c] for row in inner]],
                          [[sk] * 18, [sk] * 18], u_scale=2.0, v_scale=0.3)
    b.box_local("trim", -1, (x0 + bulge + 0.020, -0.14, 0.0), (0.012, 0.34, 0.028))
    b.box_local("trim", -1, (x0 + bulge + 0.020, 0.22, 0.0), (0.018, 0.026, 0.13))
    b.box_local("glow", -1, (x0 + bulge + 0.022, 0.22, 0.0), (0.012, 0.014, 0.105))
    b.cyl_between_world("trim", (x0 + bulge + 0.015, -0.22, 0.0), (x0 + bulge + 0.038, -0.22, 0.0), 0.115, 0.110, segs=20)
    b.cyl_between_world("glow", (x0 + bulge + 0.030, -0.22, 0.0), (x0 + bulge + 0.045, -0.22, 0.0), 0.044, 0.044, segs=16)
    return b


def build_lantern_staff():
    b = SkinnedBuilder(False)
    b.cyl_between_world("metal", (0.0, GRIP_Y, -0.52), (0.0, GRIP_Y, 1.24), 0.019, 0.019, segs=14)
    weapon_wrap_grip(b, -0.12, 0.10, 0.020, "cloth2", "trim")
    add_energy_tube(b, 0.0, GRIP_Y, 0.94, 1.18, 0.038)
    for zz in (-0.48, -0.15, 0.14, 0.56, 0.92, 1.22):
        b.cyl_between_world("trim", (0.0, GRIP_Y, zz - 0.016), (0.0, GRIP_Y, zz + 0.016), 0.032, 0.032, segs=14)
    # Ornate crook & hanging glowing lantern
    prev = None
    for k in range(25):
        t = k / 24.0
        a = t * 1.65 * math.pi
        r = 0.14 * (1.0 - 0.52 * t)
        p = np.array([0.0, GRIP_Y - 0.14 + r * math.cos(a), 1.24 + r * math.sin(a)], dtype=np.float32)
        if prev is not None:
            b.cyl_between_world("trim", prev, p, 0.014, 0.014, segs=8)
        prev = p
    lx, ly, lz = 0.0, GRIP_Y - 0.15, 1.16
    b.cyl_between_world("trim", (lx, ly, lz + 0.06), (lx, ly, lz + 0.12), 0.065, 0.012, segs=16)
    b.cyl_between_world("glow", (lx, ly, lz - 0.07), (lx, ly, lz + 0.06), 0.048, 0.048, segs=16)
    b.cyl_between_world("trim", (lx, ly, lz - 0.10), (lx, ly, lz - 0.07), 0.032, 0.060, segs=16)
    for k in range(6):
        a = k * math.pi / 3.0
        dx, dy = math.sin(a) * 0.056, math.cos(a) * 0.056
        b.cyl_between_world("metal", (lx + dx, ly + dy, lz - 0.075), (lx + dx, ly + dy, lz + 0.065), 0.004, 0.004, segs=6)
    return b


def build_cleaver():
    b = SkinnedBuilder(False)
    weapon_wrap_grip(b, -0.09, 0.06, 0.018, "leather", "trim")
    b.box_local("trim", -1, (0.0, GRIP_Y + 0.004, 0.075), (0.018, 0.042, 0.018))
    # Wide sweeping curved falchion butcher blade along +Z (thick spine, keen -Y edge)
    outer_l, outer_r = [], []
    N = 18
    grid_pts, sgrid = [], []
    sk = ((0, 0, 0, 0), (1, 0, 0, 0))
    for i in range(N + 1):
        t = i / N
        z = 0.085 + 0.68 * t
        drop = 0.09 * t * t
        edge_y = -0.30 - 0.04 * math.sin(t * math.pi) - drop
        spine_y = -0.052 + 0.012 * t - drop
        if i == N:
            edge_y = spine_y - 0.06
        row = []
        for s_idx, (yy, hw) in enumerate(((spine_y, 0.012), (0.5 * (spine_y + edge_y), 0.010), (edge_y, 0.0015),
                                          (0.5 * (spine_y + edge_y), -0.010), (spine_y, -0.012))):
            row.append(np.array([hw, yy, z], dtype=np.float32))
        grid_pts.append(row)
        sgrid.append([sk] * 5)
    b.add_grid("metal", grid_pts, sgrid, u_scale=1.0, v_scale=2.0, closed_u=True, flip=False)
    # Brass heel plates + spine steam piston
    b.box_local("trim", -1, (0.0, -0.14, 0.14), (0.016, 0.08, 0.06))
    b.cyl_between_world("trim", (0.0, -0.032, 0.10), (0.0, -0.032, 0.28), 0.016, 0.016, segs=12)
    b.box_local("glow", -1, (0.0, -0.14, 0.20), (0.017, 0.024, 0.024))
    return b


def build_sabre():
    b = SkinnedBuilder(False)
    weapon_wrap_grip(b, -0.11, 0.06, 0.016, "leather", "trim")
    b.box_local("trim", -1, (0.0, GRIP_Y, 0.072), (0.020, 0.075, 0.014))
    prev = None
    for k in range(11):
        t = k / 10.0
        p = np.array([0.0, GRIP_Y - 0.065 - 0.03 * math.sin(t * math.pi), 0.072 - 0.18 * t], dtype=np.float32)
        if prev is not None:
            b.cyl_between_world("trim", prev, p, 0.007, 0.007, segs=8)
        prev = p
    N = 16
    grid_pts, sgrid = [], []
    sk = ((0, 0, 0, 0), (1, 0, 0, 0))
    for i in range(N + 1):
        t = i / N
        z = 0.08 + 1.05 * t
        c = GRIP_Y + 0.12 * t * t
        w = (0.062 + 0.072 * t * t)
        edge_y = c - w * 0.64
        spine_y = c + w * 0.36
        if i == N:
            z = 1.13
            edge_y = spine_y - 0.025
        row = [
            np.array([0.010, spine_y, z], dtype=np.float32),
            np.array([0.008, 0.5 * (spine_y + edge_y), z], dtype=np.float32),
            np.array([0.0012, edge_y, z], dtype=np.float32),
            np.array([-0.008, 0.5 * (spine_y + edge_y), z], dtype=np.float32),
            np.array([-0.010, spine_y, z], dtype=np.float32),
        ]
        grid_pts.append(row)
        sgrid.append([sk] * 5)
    b.add_grid("metal", grid_pts, sgrid, u_scale=1.0, v_scale=2.0, closed_u=True, flip=False)
    for sx in (-1.0, 1.0):
        b.cyl_between_world("trim", (sx * 0.016, -0.055, 0.14), (sx * 0.016, -0.055, 0.32), 0.012, 0.012, segs=10)
    b.box_local("glow", -1, (0.0, -0.025, 0.085), (0.022, 0.018, 0.018))
    return b


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    char_dir = os.path.join(root, "assets", "models", "characters")
    weap_dir = os.path.join(root, "assets", "models", "weapons")

    heroes = [
        ("schuetze_m.glb", build_schuetze_m),
        ("schuetze_f.glb", build_schuetze_f),
        ("bollwerk_m.glb", build_bollwerk_m),
        ("bollwerk_f.glb", build_bollwerk_f),
        ("feldscher_f.glb", build_feldscher_f),
        ("feldscher_m.glb", build_feldscher_m),
        ("klinge_f.glb", build_klinge_f),
        ("klinge_m.glb", build_klinge_m),
    ]
    for fname, fn in heroes:
        b = fn()
        tris = b.write_glb(os.path.join(char_dir, fname))
        assert tris >= 4000, f"{fname} too simple ({tris} tris)"

    weapons = [
        ("rifle.glb", build_rifle),
        ("hammer.glb", build_hammer),
        ("tower_shield.glb", build_tower_shield),
        ("lantern_staff.glb", build_lantern_staff),
        ("cleaver.glb", build_cleaver),
        ("sabre.glb", build_sabre),
    ]
    for fname, fn in weapons:
        b = fn()
        tris = b.write_glb(os.path.join(weap_dir, fname))
        assert tris >= 200, f"{fname} too simple ({tris} tris)"


if __name__ == "__main__":
    main()

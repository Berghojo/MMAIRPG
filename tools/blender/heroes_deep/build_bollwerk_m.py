"""Deep-modeled Benchmark Hero #2: Bollwerk Male (Option 1 concept art — v2 high-fidelity pass).

Builds an editable Blender 4.0.2 .blend and exports a complete skinned PBR .glb
(heroic broad-shouldered male tank body + stern battle-hardened face + exact-socket 3D eyes +
open-faced crested Gothic war-helm with lowered heroic brow visor & dark mail coif +
full quilted gambeson/mail under-hauberk & wide bronze shoulder-yoke mantle (zero bare traps!) +
MASSIVE towering 3-tiered spiked Gothic cathedral pauldrons + chest-mounted upright collar-wings +
heavy layered plate cuirass with glowing sapphire Aether sternum crystal in 8-point gold starburst +
articulated abdominal faulds + wide war-belt with massive 3D brass cogwheel buckle +
5 fluted Gothic hip tassets + tattered dark battle-skirt + heavy plate gauntlets +
winged spiked knee cops & sculpted heavy Gothic armored sabatons)
to assets/models/heroes_deep/bollwerk_m.{blend,glb}.
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    RefBody,
    add_3d_buckle,
    add_3d_cog_medallion,
    add_3d_spike,
    add_trim_curve,
    assign_coattail_weights,
    bake_stylized_skin_material,
    build_eyes_and_lashes_from_landmarks,
    build_hero_material_library,
    build_sculpted_armored_boot,
    build_uv_grid_bmesh,
    clear_scene,
    create_armature,
    create_mesh_object,
    detect_face_landmarks,
    neck_surface,
    parent_to_armature,
    recess_covered_extremities,
    save_and_export_hero,
    to_bl,
)


def sculpt_heroic_male_body(body):
    """Sculpts broad-shouldered heroic tank proportions & strong battle-hardened masculine face."""
    v = body.v.copy()
    head_j = body.joint("head")
    neck_j = body.joint("neck")
    chest_j = body.joint("chest")

    h_idx = body.bone_idx["head"]
    n_idx = body.bone_idx["neck"]
    hw = np.where(body.j_idx == h_idx, body.j_w, 0.0).sum(axis=1)
    nw = np.where(body.j_idx == n_idx, body.j_w, 0.0).sum(axis=1)
    head_w = np.clip(hw + 0.35 * nw, 0.0, 1.0)
    pivot = np.array([0.0, float(neck_j[1]) + 0.02, float(head_j[2])], dtype=np.float32)
    v = pivot[None, :] + (v - pivot[None, :]) * (1.0 - 0.04 * head_w[:, None])

    # Broad barrel chest & heroic V-taper
    chest_band = np.exp(-(((v[:, 1] - (float(chest_j[1]) + 0.08)) / 0.14) ** 2)) * (np.abs(v[:, 0]) < 0.28)
    v[:, 0] *= (1.0 + 0.08 * chest_band)
    v[:, 2] += 0.014 * chest_band * np.clip(v[:, 2] * 4.0, -1.0, 1.0)

    # Strong square jawline, prominent brow ridge & rugged chin
    fmask = (v[:, 2] > head_j[2] + 0.03) & (v[:, 1] > head_j[1] - 0.05)
    fv = v[fmask]
    nose_p = fv[np.argmax(fv[:, 2] - np.abs(fv[:, 0]) * 3.0)]
    ny = float(nose_p[1])
    jaw_band = np.exp(-(((v[:, 1] - (ny - 0.046)) / 0.024) ** 2)) * (v[:, 2] > head_j[2] + 0.01) * head_w
    v[:, 0] *= (1.0 + 0.07 * jaw_band)
    chin_band = np.exp(-(((v[:, 1] - (ny - 0.066)) / 0.018) ** 2 + (v[:, 0] / 0.030) ** 2)) * (v[:, 2] > head_j[2] + 0.04) * head_w
    v[:, 2] += 0.007 * chin_band
    brow_band = np.exp(-(((v[:, 1] - (ny + 0.042)) / 0.012) ** 2 + (v[:, 0] / 0.045) ** 2)) * (v[:, 2] > head_j[2] + 0.04) * head_w
    v[:, 2] += 0.005 * brow_band

    a, b, c = v[body.f[:, 0]], v[body.f[:, 1]], v[body.f[:, 2]]
    fn = np.cross(b - a, c - a)
    vn = np.zeros_like(v)
    for k in range(3):
        np.add.at(vn, body.f[:, k], fn)
    vn /= np.maximum(np.linalg.norm(vn, axis=1, keepdims=True), 1e-8)
    return v, vn


def build_body_and_eyes(body, sculpted_v, lm, skin_mat, mats, arm_obj):
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    bverts = [bm.verts.new(to_bl(p)) for p in sculpted_v]
    bm.verts.ensure_lookup_table()
    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        u0, u1, u2 = body.uv[body.f_uv[ti, 0]], body.uv[body.f_uv[ti, 1]], body.uv[body.f_uv[ti, 2]]
        try:
            f = bm.faces.new((bverts[i0], bverts[i1], bverts[i2]))
            f.loops[0][uv_layer].uv = (float(u0[0]), float(u0[1]))
            f.loops[1][uv_layer].uv = (float(u1[0]), float(u1[1]))
            f.loops[2][uv_layer].uv = (float(u2[0]), float(u2[1]))
        except ValueError:
            pass
    mesh = bpy.data.meshes.new("BollwerkM_Body")
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("BollwerkM_Body", mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(skin_mat)
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    for bn in body.bone_idx.keys():
        obj.vertex_groups.new(name=bn)
    for vi in range(len(sculpted_v)):
        for c in range(4):
            w = float(body.j_w[vi, c])
            if w > 1e-4:
                bn = body.idx_to_bone.get(int(body.j_idx[vi, c]), "pelvis")
                obj.vertex_groups[bn].add([vi], w, "REPLACE")
    parent_to_armature(obj, arm_obj)

    build_eyes_and_lashes_from_landmarks(body, lm, mats, arm_obj, prefix="BollwerkM", female=False)


def build_crested_gothic_war_helm(body, sculpted_v, lm, mats, arm_obj):
    """Open-faced crested Gothic paladin war-helm with lowered heroic brow peak, cheek guards & dark arming coif."""
    h_idx = body.bone_idx["head"]
    hv = sculpted_v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    cz = 0.5 * (float(hv[:, 2].min()) + float(hv[:, 2].max())) - 0.005
    ey = lm["eye_y"]

    # 1. Dark quilted arming coif covering neck/jaw sides seamlessly behind the helm cheek guards
    def coif_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        sa, ca = math.sin(az), math.cos(az)
        if ca > 0.55:
            y_lo = ey + 0.020
        else:
            y_lo = ey - 0.135
        y_hi = crown_y + 0.015
        y = y_lo + (y_hi - y_lo) * v
        rf = 1.0 - 0.28 * (v ** 2.4)
        return np.array([0.094 * rf * sa, y, cz + 0.106 * rf * ca], dtype=np.float32), np.array([sa, 0.1, ca], dtype=np.float32)

    create_mesh_object("BollwerkM_ArmingCoif", build_uv_grid_bmesh(coif_fn, 28, 10, True, (2.0, 1.0)),
                       mats["dark_cloth"], arm_obj, body, rigid_bone="head", solidify=0.004)

    # 2. Sculpted domed Gothic helmet shell with lowered heroic brow visor & angular cheek guards!
    def helm_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        sa, ca = math.sin(az), math.cos(az)
        front_cut = max(0.0, ca)
        nasal_v = -0.026 * math.exp(-((az / 0.19) ** 2))
        cheek_drop = -0.098 * math.exp(-(((abs(az) - 1.05) / 0.44) ** 2))
        back_drop = -0.112 * max(0.0, -ca) ** 1.1
        y_bot = ey + 0.016 + nasal_v + cheek_drop + back_drop
        y_top = crown_y + 0.036
        y = y_bot + (y_top - y_bot) * math.sin(v * math.pi * 0.5)
        rf = math.cos(v * math.pi * 0.5) ** 0.72
        keel = 0.020 * math.exp(-((az / 0.24) ** 2)) * (1.0 - v * 0.5) + 0.012 * math.exp(-(((abs(az) - math.pi) / 0.30) ** 2))
        flare = 0.012 * ((1.0 - v) ** 1.8) * (1.0 - 0.45 * front_cut)
        rx = 0.108 + flare
        rz = 0.125 + flare + keel
        return np.array([rx * rf * sa, y, cz + rz * rf * ca], dtype=np.float32), np.array([sa, 0.25, ca], dtype=np.float32)

    create_mesh_object("BollwerkM_HelmDome", build_uv_grid_bmesh(helm_fn, 36, 14, True, (2.0, 1.4)),
                       mats["burnished_bronze"], arm_obj, body, rigid_bone="head", solidify=0.0068, bevel=0.0018)
    add_trim_curve("BollwerkM_HelmRim", [helm_fn(k / 36.0, 0.0)[0] + helm_fn(k / 36.0, 0.0)[1] * 0.0075 for k in range(36)],
                   0.0056, mats["antique_gold"], arm_obj, body, rigid_bone="head", closed=True)
    add_trim_curve("BollwerkM_HelmBrowBand", [helm_fn(0.28 + 0.44 * k / 18.0, 0.22)[0] + helm_fn(0.28 + 0.44 * k / 18.0, 0.22)[1] * 0.0075 for k in range(19)],
                   0.0048, mats["antique_gold"], arm_obj, body, rigid_bone="head")

    # 3. Tall Gothic Shark-Fin Dorsal Crest Ridge
    def crest_fn(u, v):
        t = u
        ang = math.radians(-18.0 + 185.0 * t)
        h_fin = (0.056 * math.sin(math.pi * (t ** 0.70)) + 0.018 * (1.0 - t)) * v
        r_base_y = crown_y + 0.026
        y = ey + 0.020 + (r_base_y - (ey + 0.020)) * math.sin(max(0.0, min(math.pi, ang + 0.45))) + h_fin * math.cos(ang - 0.65)
        z = cz + 0.120 * math.cos(ang) + h_fin * math.sin(ang) * 0.35
        x_w = 0.010 * (1.0 - 0.75 * v)
        return np.array([x_w, y, z], dtype=np.float32), np.array([1.0, 0.2, 0.0], dtype=np.float32)

    crest_bm = bmesh.new()
    uv_c = crest_bm.loops.layers.uv.new("UVMap")
    n_u = 18
    for side_x in (-1.0, 1.0):
        grid = []
        for iv in range(4):
            v = iv / 3.0
            row = []
            for iu in range(n_u + 1):
                u = iu / n_u
                p, _ = crest_fn(u, v)
                p[0] *= side_x
                row.append(crest_bm.verts.new(to_bl(p)))
            grid.append(row)
        for iv in range(3):
            for iu in range(n_u):
                try:
                    f = crest_bm.faces.new((grid[iv][iu], grid[iv][iu + 1], grid[iv + 1][iu + 1], grid[iv + 1][iu]))
                    for lp in f.loops:
                        lp[uv_c].uv = (iu / n_u, iv / 3.0)
                except ValueError:
                    pass
    bmesh.ops.recalc_face_normals(crest_bm, faces=crest_bm.faces)
    create_mesh_object("BollwerkM_HelmCrest", crest_bm, mats["burnished_bronze"], arm_obj, body, rigid_bone="head", solidify=0.0045, bevel=0.0014)
    add_trim_curve("BollwerkM_HelmCrestGold", [np.array([0.0, crest_fn(k / 18.0, 1.0)[0][1], crest_fn(k / 18.0, 1.0)[0][2]], dtype=np.float32) for k in range(19)],
                   0.0052, mats["antique_gold"], arm_obj, body, rigid_bone="head")

    hw_bm = bmesh.new()
    pb, nb = helm_fn(0.5, 0.08)
    add_3d_spike(hw_bm, pb + nb * 0.007, (0.0, 0.55, 0.85), radius=0.010, height=0.034, sides=6)
    create_mesh_object("BollwerkM_HelmSpikes", hw_bm, mats["antique_gold"], arm_obj, body, rigid_bone="head")


def build_under_hauberk_and_shoulder_yoke(body, sculpted_v, sculpted_n, mats, arm_obj):
    """Conforming dark quilted gambeson/mail under-hauberk covering ALL traps, collarbones & upper chest (ZERO bare skin!)."""
    pelvis_y = float(body.joint("pelvis")[1])
    neck_y = float(body.joint("neck")[1])
    mask = (sculpted_v[:, 1] >= pelvis_y - 0.08) & (sculpted_v[:, 1] <= neck_y + 0.025)
    # Exclude forearms/hands (covered by gauntlets)
    ex_ids = [body.bone_idx[b] for b in ("forearm_l", "forearm_r", "hand_l", "hand_r", "head")]
    ex_w = np.isin(body.j_idx, ex_ids).astype(np.float32) * body.j_w
    mask &= (ex_w.sum(axis=1) < 0.25)

    bm = bmesh.new()
    uv_l = bm.loops.layers.uv.new("UVMap")
    vmap = {}
    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        if not (mask[i0] and mask[i1] and mask[i2]):
            continue
        tri = []
        for idx in (i0, i1, i2):
            if idx not in vmap:
                vmap[idx] = bm.verts.new(to_bl(sculpted_v[idx] + sculpted_n[idx] * 0.009))
            tri.append(vmap[idx])
        try:
            f = bm.faces.new(tri)
            for lp in f.loops:
                lp[uv_l].uv = (lp.vert.co.x * 5.0, lp.vert.co.z * 5.0)
        except ValueError:
            pass
    create_mesh_object("BollwerkM_UnderHauberk", bm, mats["dark_cloth"], arm_obj, body)

    # Sculpted Bronze Upper Shoulder-Yoke Mantle bridging gorget smoothly out over both trapezius muscles!
    chest_y = float(body.joint("chest")[1])
    for s, side in ((1.0, "l"), (-1.0, "r")):
        sh_j = body.joint(f"shoulder_{side}")
        ua_j = body.joint(f"upperarm_{side}")

        def yoke_fn(u, v, sgn=s, sh=sh_j, ua=ua_j):
            # u: 0 neck edge -> 1 shoulder outer edge; v: 0 back -> 1 front
            x = sgn * (0.068 + (abs(float(ua[0])) + 0.015 - 0.068) * u)
            ang = (2.0 * v - 1.0) * 1.18  # wraps over top of trap from back to front
            cz_s = float(ua[2]) + 0.005
            y_base = float(neck_y) - 0.015 - 0.042 * (u ** 1.15)
            r_arch = 0.074 + 0.018 * u
            y = y_base - r_arch * (1.0 - math.cos(ang)) * 0.72 + 0.018 * math.cos(ang)
            z = cz_s + r_arch * math.sin(ang) * 1.15
            return np.array([x, y, z], dtype=np.float32), np.array([sgn * 0.2, math.cos(ang), math.sin(ang)], dtype=np.float32)

        create_mesh_object(f"BollwerkM_ShoulderYoke_{side}", build_uv_grid_bmesh(yoke_fn, 12, 14, False, (1.2, 1.2)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=f"shoulder_{side}", solidify=0.0075, bevel=0.0018)
        add_trim_curve(f"BollwerkM_YokeGoldF_{side}", [yoke_fn(k / 12.0, 1.0)[0] + yoke_fn(k / 12.0, 1.0)[1] * 0.008 for k in range(13)],
                       0.0050, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")
        add_trim_curve(f"BollwerkM_YokeGoldB_{side}", [yoke_fn(k / 12.0, 0.0)[0] + yoke_fn(k / 12.0, 0.0)[1] * 0.008 for k in range(13)],
                       0.0046, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")

        # Broad Curved Gothic Cathedral Shoulder-Shield Collar curving outward-forward beside Bollwerk's helm!
        def wing_fn(u, v, sgn=s, ua=ua_j):
            # u: 0 back -> 1 front; v: 0 trap base -> 1 high arched gothic shield rim
            ang = (2.0 * u - 1.0) * 1.18
            arch = 0.038 * math.sin(math.pi * u) * v
            x = sgn * (0.115 + 0.135 * (v ** 0.92) + 0.020 * math.cos(ang))
            y = float(neck_y) - 0.030 + (0.115 + arch) * v - 0.038 * ((2.0 * u - 1.0) ** 2) * (1.0 - 0.25 * v)
            z = float(ua[2]) + 0.012 + (0.115 + 0.030 * v) * math.sin(ang) - 0.025 * (v ** 1.3) * abs(math.sin(ang))
            return np.array([x, y, z], dtype=np.float32), np.array([sgn * 0.65, 0.55, math.sin(ang) * 0.50], dtype=np.float32)

        create_mesh_object(f"BollwerkM_CathedralWing_{side}", build_uv_grid_bmesh(wing_fn, 16, 8, False, (1.4, 1.0)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=f"shoulder_{side}", solidify=0.009, bevel=0.0022)
        add_trim_curve(f"BollwerkM_WingGoldTop_{side}", [wing_fn(k / 16.0, 1.0)[0] + wing_fn(k / 16.0, 1.0)[1] * 0.0095 for k in range(17)],
                       0.0072, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")
        add_trim_curve(f"BollwerkM_WingGoldF_{side}", [wing_fn(1.0, k / 8.0)[0] + wing_fn(1.0, k / 8.0)[1] * 0.0095 for k in range(9)],
                       0.0062, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")
        add_trim_curve(f"BollwerkM_WingGoldB_{side}", [wing_fn(0.0, k / 8.0)[0] + wing_fn(0.0, k / 8.0)[1] * 0.0095 for k in range(9)],
                       0.0056, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")
        wg_bm = bmesh.new()
        pw, nw = wing_fn(0.5, 1.0)
        add_3d_spike(wg_bm, pw, (s * 0.55, 0.84, 0.0), radius=0.012, height=0.044, sides=6)
        create_mesh_object(f"BollwerkM_WingSpike_{side}", wg_bm, mats["antique_gold"], arm_obj, body, rigid_bone=f"shoulder_{side}")


def build_cathedral_pauldrons(body, mats, arm_obj):
    """Massive broad 3-tiered spiked Gothic cathedral shoulder domes sweeping over the upper arms!"""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        ua, fa = f"upperarm_{side}", f"forearm_{side}"
        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        gold_hw = bmesh.new()

        up_loc = np.cross(az_v, ay) * s
        if up_loc[1] < 0:
            up_loc = -up_loc
        up_loc /= max(float(np.linalg.norm(up_loc)), 1e-6)

        def cap_pt(u, v, lift=0.0):
            ang_u = math.radians(-26.0 + 126.0 * u)
            half_g = math.radians(78.0 + 14.0 * math.sin(math.pi * u) - 8.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            keel = 0.030 * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.35) ** 2 * math.sin(math.pi * u)
            upturn = 0.056 * ((1.0 - u) ** 1.8) * (0.45 + 0.55 * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.25))
            flare = 0.038 * (math.pow(max(0.0, (u - 0.42) / 0.58), 1.35) if u > 0.42 else 0.0)
            r = 0.118 + lift + keel + flare
            n = up_loc * (math.cos(ang_u) * math.cos(gamma)) + ay * (math.sin(ang_u) * math.cos(gamma)) + az_v * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + ay * 0.022 - up_loc * 0.008
            return (origin + n * r + up_loc * upturn).astype(np.float32), n.astype(np.float32)

        create_mesh_object(f"BollwerkM_PauldronMain_{side}", build_uv_grid_bmesh(lambda u, v: cap_pt(u, v, 0.0), 20, 16, False, (1.8, 1.6)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=ua, solidify=0.010, bevel=0.0026)
        add_trim_curve(f"BollwerkM_PauldronRimOut_{side}", [cap_pt(1.0, k / 16.0, 0.0105)[0] for k in range(17)], 0.0078, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"BollwerkM_PauldronRimIn_{side}", [cap_pt(0.0, k / 16.0, 0.0105)[0] for k in range(17)], 0.0076, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"BollwerkM_PauldronRimF_{side}", [cap_pt(k / 16.0, 1.0, 0.0105)[0] for k in range(17)], 0.0068, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"BollwerkM_PauldronRimB_{side}", [cap_pt(k / 16.0, 0.0, 0.0105)[0] for k in range(17)], 0.0068, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"BollwerkM_PauldronKeel_{side}", [cap_pt(0.04 + 0.92 * k / 14.0, 0.5, 0.0145)[0] for k in range(15)], 0.0082, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        for v_rib in (0.28, 0.72):
            add_trim_curve(f"BollwerkM_PauldronRib_{v_rib:.2f}_{side}", [cap_pt(0.14 + 0.76 * k / 10.0, v_rib, 0.0115)[0] for k in range(11)],
                           0.0050, mats["antique_gold"], arm_obj, body, rigid_bone=ua)

        for u_sp, h_sp in ((0.06, 0.048), (0.38, 0.040), (0.74, 0.032)):
            ps, ns = cap_pt(u_sp, 0.5, 0.0135)
            add_3d_spike(gold_hw, ps, ns, radius=0.0115, height=h_sp, sides=6)
        for vr in (0.16, 0.33, 0.50, 0.67, 0.84):
            pr, nr = cap_pt(0.88, vr, 0.0115)
            add_3d_spike(gold_hw, pr, nr, radius=0.0072, height=0.008, sides=6)

        for li, (t0, t1, lift_ex) in enumerate(((0.20, 0.44, 0.032), (0.38, 0.62, 0.022))):
            def lame_fn(u, v, a0=t0, a1=t1, ex=lift_ex):
                t = a0 + (a1 - a0) * v
                ang = (2.0 * u - 1.0) * 1.90
                keel = 0.015 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.4) ** 2
                point = 0.034 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.6) * v
                return body.limb_surface(ua, fa, t + point, ang, lift=ex + 0.012 * v + keel, side=s, filter_bones=(ua,))

            create_mesh_object(f"BollwerkM_PauldronLame{li}_{side}", build_uv_grid_bmesh(lame_fn, 16, 6, False, (1.4, 0.7)),
                               mats["burnished_bronze"], arm_obj, body, rigid_bone=ua, solidify=0.0075, bevel=0.0020)
            add_trim_curve(f"BollwerkM_PauldronLameTrim{li}_{side}", [lame_fn(k / 14.0, 1.0)[0] + lame_fn(k / 14.0, 1.0)[1] * 0.0085 for k in range(15)],
                           0.0056, mats["antique_gold"], arm_obj, body, rigid_bone=ua)

        create_mesh_object(f"BollwerkM_PauldronSpikes_{side}", gold_hw, mats["antique_gold"], arm_obj, body, rigid_bone=ua)


def build_heavy_plate_cuirass_and_aether_core(body, sculpted_v, mats, arm_obj):
    """High gorget + thick layered Gothic plate cuirass + ornate gold V-ribs + glowing sapphire sternum crystal + abdominal lames."""
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    pelvis_y = float(body.joint("pelvis")[1])

    # 1. Tall Armored Gothic Neck Gorget protecting throat & collarbone
    def gorget_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.026 * (max(0.0, math.cos(az)) ** 2.0) * v
        y = neck_y + 0.028 - 0.068 * v + dip
        return neck_surface(body, sculpted_v, y, az, lift=0.014 + 0.024 * v)

    create_mesh_object("BollwerkM_Gorget", build_uv_grid_bmesh(gorget_fn, 32, 6, True, (2.0, 0.5)),
                       mats["burnished_bronze"], arm_obj, body, solidify=0.0078, bevel=0.0020)
    add_trim_curve("BollwerkM_GorgetTop", [gorget_fn(k / 32.0, 0.0)[0] + gorget_fn(k / 32.0, 0.0)[1] * 0.0085 for k in range(32)],
                   0.0056, mats["antique_gold"], arm_obj, body, closed=True)
    add_trim_curve("BollwerkM_GorgetBot", [gorget_fn(k / 32.0, 1.0)[0] + gorget_fn(k / 32.0, 1.0)[1] * 0.0085 for k in range(32)],
                   0.0052, mats["antique_gold"], arm_obj, body, closed=True)

    # 2. Thick Sculpted Barrel-Chest Plate Cuirass
    y_cuir_top = neck_y - 0.015
    y_cuir_bot = 0.5 * (chest_y + pelvis_y) + 0.055

    def cuirass_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        ca = math.cos(az)
        front = max(0.0, ca)
        neck_v = -0.022 * (front ** 3.0) * (1.0 - v)
        bot_v = -0.042 * (front ** 2.2) * v
        y = (y_cuir_top + neck_v) + ((y_cuir_bot + bot_v) - (y_cuir_top + neck_v)) * v
        pect = 0.026 * math.sin(math.pi * min(1.0, v / 0.85)) * (front ** 1.4)
        keel = 0.015 * math.exp(-((az / 0.22) ** 2)) * math.sin(math.pi * v)
        back_ridge = 0.014 * max(0.0, -ca) ** 2.0 * math.sin(math.pi * v)
        return body.torso_surface(y, az, lift=0.018 + pect + keel + back_ridge)

    create_mesh_object("BollwerkM_Cuirass", build_uv_grid_bmesh(cuirass_fn, 44, 14, True, (2.2, 1.4)),
                       mats["burnished_bronze"], arm_obj, body, solidify=0.0098, bevel=0.0024)
    add_trim_curve("BollwerkM_CuirassTop", [cuirass_fn(k / 44.0, 0.0)[0] + cuirass_fn(k / 44.0, 0.0)[1] * 0.0105 for k in range(44)],
                   0.0060, mats["antique_gold"], arm_obj, body, closed=True)
    add_trim_curve("BollwerkM_CuirassBot", [cuirass_fn(k / 44.0, 1.0)[0] + cuirass_fn(k / 44.0, 1.0)[1] * 0.0105 for k in range(44)],
                   0.0058, mats["antique_gold"], arm_obj, body, closed=True)
    add_trim_curve("BollwerkM_CuirassKeel", [cuirass_fn(0.5, k / 12.0)[0] + cuirass_fn(0.5, k / 12.0)[1] * 0.0115 for k in range(13)],
                   0.0060, mats["antique_gold"], arm_obj, body)
    for sx in (-1.0, 1.0):
        pts_v1 = [cuirass_fn(0.5 + sx * (0.04 + 0.17 * k / 10.0), 0.72 - 0.62 * k / 10.0)[0] +
                  cuirass_fn(0.5 + sx * (0.04 + 0.17 * k / 10.0), 0.72 - 0.62 * k / 10.0)[1] * 0.0115 for k in range(11)]
        add_trim_curve(f"BollwerkM_CuirassV1_{sx:+.0f}", pts_v1, 0.0056, mats["antique_gold"], arm_obj, body)
        pts_v2 = [cuirass_fn(0.5 + sx * (0.05 + 0.20 * k / 10.0), 0.96 - 0.56 * k / 10.0)[0] +
                  cuirass_fn(0.5 + sx * (0.05 + 0.20 * k / 10.0), 0.96 - 0.56 * k / 10.0)[1] * 0.0115 for k in range(11)]
        add_trim_curve(f"BollwerkM_CuirassV2_{sx:+.0f}", pts_v2, 0.0048, mats["antique_gold"], arm_obj, body)

    # 3. Glowing Faceted Sapphire-Cyan Aether Sternum Diamond + 8-Point Antique-Gold Starburst Bezel!
    p_core, n_core = cuirass_fn(0.5, 0.36)
    p_core = p_core + n_core * 0.016
    gold_core = bmesh.new()
    add_3d_cog_medallion(gold_core, p_core - n_core * 0.004, n_core, radius=0.045, depth=0.011, teeth=8)
    for k in range(8):
        ang = 2.0 * math.pi * k / 8.0
        off = np.array([0.038 * math.cos(ang), 0.046 * math.sin(ang), 0.004], dtype=np.float32)
        dir_sp = np.array([math.cos(ang) * 0.7, math.sin(ang) * 0.7, 0.7], dtype=np.float32)
        add_3d_spike(gold_core, p_core + off, dir_sp, radius=0.007, height=0.020, sides=6)
    create_mesh_object("BollwerkM_AetherBezel", gold_core, mats["antique_gold"], arm_obj, body)

    crys_bm = bmesh.new()
    uv_cr = crys_bm.loops.layers.uv.new("UVMap")
    v_top = crys_bm.verts.new(to_bl(p_core + np.array([0.0, 0.036, 0.006], dtype=np.float32)))
    v_bot = crys_bm.verts.new(to_bl(p_core + np.array([0.0, -0.036, 0.006], dtype=np.float32)))
    v_l = crys_bm.verts.new(to_bl(p_core + np.array([0.024, 0.0, 0.006], dtype=np.float32)))
    v_r = crys_bm.verts.new(to_bl(p_core + np.array([-0.024, 0.0, 0.006], dtype=np.float32)))
    v_tip = crys_bm.verts.new(to_bl(p_core + n_core * 0.026))
    for tri in ((v_top, v_l, v_tip), (v_l, v_bot, v_tip), (v_bot, v_r, v_tip), (v_r, v_top, v_tip)):
        f = crys_bm.faces.new(tri)
        for lp in f.loops:
            lp[uv_cr].uv = (0.5, 0.5)
    bmesh.ops.recalc_face_normals(crys_bm, faces=crys_bm.faces)
    create_mesh_object("BollwerkM_AetherCrystal", crys_bm, mats["aether_glow"], arm_obj, body)

    # 4. Three Articulated Overlapping Abdominal Plate Faulds
    for fi in range(3):
        y0 = y_cuir_bot + 0.015 - fi * 0.044
        y1 = y0 - 0.052

        def fauld_fn(u, v, a0=y0, a1=y1, idx=fi):
            az = (2.0 * u - 1.0) * math.pi
            front_v = -0.026 * (max(0.0, math.cos(az)) ** 2.2)
            y = a0 + (a1 - a0) * v + front_v
            return body.torso_surface(y, az, lift=0.015 + 0.004 * (2 - idx) + 0.005 * v)

        create_mesh_object(f"BollwerkM_AbLame{fi}", build_uv_grid_bmesh(fauld_fn, 36, 4, True, (2.2, 0.4)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.0070, bevel=0.0018)
        add_trim_curve(f"BollwerkM_AbLameGold{fi}", [fauld_fn(k / 36.0, 1.0)[0] + fauld_fn(k / 36.0, 1.0)[1] * 0.0078 for k in range(36)],
                       0.0042, mats["antique_gold"], arm_obj, body, closed=True)


def build_warbelt_tassets_and_battleskirt(body, mats, arm_obj):
    """Wide heavy war-belt + massive 3D brass cogwheel buckle + 5 fluted Gothic hip tassets + tattered dark battle-skirt."""
    pelvis_y = float(body.joint("pelvis")[1])
    knee_y = float(body.joint("shin_l")[1])
    y_belt = pelvis_y + 0.010

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.022 * max(0.0, math.cos(az)) ** 2.0
        y = y_belt + dip + 0.036 * (1.0 - 2.0 * v)
        return body.torso_surface(y, az, lift=0.024)

    create_mesh_object("BollwerkM_WarBelt", build_uv_grid_bmesh(belt_fn, 42, 5, True, (3.0, 0.5)),
                       mats["harness_leather"], arm_obj, body, solidify=0.009, bevel=0.0022)
    add_trim_curve("BollwerkM_BeltGoldTop", [belt_fn(k / 42.0, 0.0)[0] + belt_fn(k / 42.0, 0.0)[1] * 0.0095 for k in range(42)],
                   0.0054, mats["antique_gold"], arm_obj, body, closed=True)
    add_trim_curve("BollwerkM_BeltGoldBot", [belt_fn(k / 42.0, 1.0)[0] + belt_fn(k / 42.0, 1.0)[1] * 0.0095 for k in range(42)],
                   0.0054, mats["antique_gold"], arm_obj, body, closed=True)

    gold_bm = bmesh.new()
    pb, nb = body.torso_surface(y_belt - 0.020, 0.0, lift=0.036)
    add_3d_cog_medallion(gold_bm, pb, nb, radius=0.050, depth=0.016, teeth=12)
    for az_s in (-0.55, -1.10, 0.55, 1.10):
        ps, ns = body.torso_surface(y_belt - 0.012, az_s, lift=0.033)
        add_3d_buckle(gold_bm, ps, ns, width=0.034, height=0.042, thick=0.0055)
    create_mesh_object("BollwerkM_BeltHardware", gold_bm, mats["antique_gold"], arm_obj, body)

    tasset_specs = [
        ("FrontL", 0.54, 0.36, 0.28),
        ("FrontR", -0.54, 0.36, 0.28),
        ("SideL", 1.38, 0.44, 0.32),
        ("SideR", -1.38, 0.44, 0.32),
        ("CenterF", 0.0, 0.22, 0.24),
    ]
    for name, az_c, half_w, drop_len in tasset_specs:
        def tas_fn(u, v, ac=az_c, hw=half_w, dl=drop_len):
            az = ac + (2.0 * u - 1.0) * hw
            point = -0.055 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.4) * v
            y_top = y_belt - 0.032
            y = y_top - dl * v + point
            p_hip, _ = body.torso_surface(y_top, az, lift=0.026)
            cz = body.torso_center_z(y_top)
            dx, dz = math.sin(az), math.cos(az)
            r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
            keel = 0.014 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.5) ** 2 * math.sin(math.pi * v)
            flare = 0.014 + 0.055 * (v ** 1.2) + keel
            return np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32), np.array([dx, 0.1, dz], dtype=np.float32)

        t_obj = create_mesh_object(f"BollwerkM_Tasset_{name}", build_uv_grid_bmesh(tas_fn, 14, 10, False, (1.2, 1.2)),
                                   mats["burnished_bronze"], arm_obj, body, solidify=0.0075, bevel=0.0020)
        assign_coattail_weights(t_obj, body, y_belt, knee_y)
        tr_b = add_trim_curve(f"BollwerkM_TassetGoldB_{name}", [tas_fn(k / 14.0, 1.0)[0] + tas_fn(k / 14.0, 1.0)[1] * 0.008 for k in range(15)],
                              0.0050, mats["antique_gold"], arm_obj, body)
        assign_coattail_weights(tr_b, body, y_belt, knee_y)
        tr_k = add_trim_curve(f"BollwerkM_TassetKeel_{name}", [tas_fn(0.5, k / 10.0)[0] + tas_fn(0.5, k / 10.0)[1] * 0.009 for k in range(11)],
                              0.0046, mats["antique_gold"], arm_obj, body)
        assign_coattail_weights(tr_k, body, y_belt, knee_y)

    y_hem = knee_y - 0.22

    def skirt_fn(u, v):
        az = 0.72 + (2.0 * math.pi - 1.44) * u
        y_top = y_belt - 0.025
        tatter = -0.090 * (abs(math.sin((az - math.pi) * 4.0)) ** 1.2) - 0.045 * (abs(math.cos((az - math.pi) * 8.0)) ** 1.4)
        y = y_top + (y_hem + tatter - y_top) * v
        p_hip, _ = body.torso_surface(y_top, az, lift=0.018)
        cz = body.torso_center_z(y_top)
        dx, dz = math.sin(az), math.cos(az)
        r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
        flare = 0.018 + 0.095 * (v ** 1.22) + 0.018 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    sk_obj = create_mesh_object("BollwerkM_WarSkirt", build_uv_grid_bmesh(skirt_fn, 40, 16, False, (2.5, 1.8)),
                                mats["dark_cloth"], arm_obj, body, solidify=0.0055, bevel=0.0012)
    assign_coattail_weights(sk_obj, body, y_belt, knee_y)
    for u_e in (0.0, 1.0):
        tr = add_trim_curve(f"BollwerkM_SkirtLapel_{u_e:.0f}", [skirt_fn(u_e, k / 16.0)[0] + skirt_fn(u_e, k / 16.0)[1] * 0.006 for k in range(17)],
                            0.0054, mats["antique_gold"], arm_obj, body)
        assign_coattail_weights(tr, body, y_belt, knee_y)
    htr = add_trim_curve("BollwerkM_SkirtHem", [skirt_fn(k / 40.0, 1.0)[0] + skirt_fn(k / 40.0, 1.0)[1] * 0.006 for k in range(41)],
                         0.0048, mats["antique_gold"], arm_obj, body)
    assign_coattail_weights(htr, body, y_belt, knee_y)


def build_heavy_plate_gauntlets(body, mats, arm_obj):
    """Dark mail sleeves + winged Gothic elbow cops + massive fluted plate vambraces & gauntlets."""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        ua, fa, hd = f"upperarm_{side}", f"forearm_{side}", f"hand_{side}"
        gold_hw = bmesh.new()

        def sleeve_fn(u, v):
            az = (2.0 * u - 1.0) * math.pi
            return body.limb_surface(ua, fa, 0.08 + 0.92 * v, az, lift=0.010, side=s, filter_bones=(ua, fa))

        create_mesh_object(f"BollwerkM_UpperArmPlate_{side}", build_uv_grid_bmesh(sleeve_fn, 20, 8, True, (1.5, 1.0)),
                           mats["dark_cloth"], arm_obj, body, solidify=0.005)

        def cop_fn(u, v):
            t = -0.08 + 0.28 * v
            ang = (2.0 * u - 1.0) * 1.65
            keel = 0.020 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.45) ** 2 * math.sin(math.pi * v)
            return body.limb_surface(fa, hd, max(0.0, t), ang, lift=0.018 + keel, side=s, filter_bones=(fa, ua))

        create_mesh_object(f"BollwerkM_ElbowCop_{side}", build_uv_grid_bmesh(cop_fn, 16, 7, False),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=fa, solidify=0.007, bevel=0.0020)
        add_trim_curve(f"BollwerkM_ElbowGold_{side}", [cop_fn(k / 14.0, 1.0)[0] + cop_fn(k / 14.0, 1.0)[1] * 0.0075 for k in range(15)],
                       0.0050, mats["antique_gold"], arm_obj, body, rigid_bone=fa)
        pe, ne = cop_fn(0.5, 0.45)
        add_3d_spike(gold_hw, pe + ne * 0.008, ne, radius=0.009, height=0.024, sides=6)

        def bracer_fn(u, v):
            t = 0.16 + 0.84 * v
            az = (2.0 * u - 1.0) * math.pi
            keel = 0.013 * (max(0.0, math.sin(az) * s) ** 2.2)
            flare = 0.014 * ((1.0 - v) ** 1.8)
            return body.limb_surface(fa, hd, t, az, lift=0.014 + keel + flare, side=s, filter_bones=(fa, hd))

        create_mesh_object(f"BollwerkM_Vambrace_{side}", build_uv_grid_bmesh(bracer_fn, 24, 10, True, (1.6, 1.0)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.0072, bevel=0.0020)
        add_trim_curve(f"BollwerkM_BracerTop_{side}", [bracer_fn(k / 24.0, 0.0)[0] + bracer_fn(k / 24.0, 0.0)[1] * 0.008 for k in range(24)],
                       0.0056, mats["antique_gold"], arm_obj, body, closed=True)
        add_trim_curve(f"BollwerkM_BracerBot_{side}", [bracer_fn(k / 24.0, 1.0)[0] + bracer_fn(k / 24.0, 1.0)[1] * 0.008 for k in range(24)],
                       0.0052, mats["antique_gold"], arm_obj, body, closed=True)
        add_trim_curve(f"BollwerkM_BracerKeel_{side}", [bracer_fn(0.75 if s > 0 else 0.25, k / 10.0)[0] + bracer_fn(0.75 if s > 0 else 0.25, k / 10.0)[1] * 0.0085 for k in range(11)],
                       0.0048, mats["antique_gold"], arm_obj, body)

        h_id = body.bone_idx[hd]
        hv_mask = (np.where(body.j_idx == h_id, body.j_w, 0.0).sum(axis=1) > 0.12) & ((body.v[:, 0] * s) > 0.10)
        gl_bm = bmesh.new()
        uv_gl = gl_bm.loops.layers.uv.new("UVMap")
        vmap = {}
        for ti in range(len(body.f)):
            i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
            if not (hv_mask[i0] or hv_mask[i1] or hv_mask[i2]):
                continue
            tri = []
            for idx in (i0, i1, i2):
                if idx not in vmap:
                    vmap[idx] = gl_bm.verts.new(to_bl(body.v[idx] + body.n[idx] * 0.0095))
                tri.append(vmap[idx])
            try:
                f = gl_bm.faces.new(tri)
                for lp in f.loops:
                    lp[uv_gl].uv = (lp.vert.co.x * 6.0, lp.vert.co.z * 6.0)
            except ValueError:
                pass
        create_mesh_object(f"BollwerkM_Gauntlet_{side}", gl_bm, mats["burnished_bronze"], arm_obj, body, rigid_bone=hd)
        create_mesh_object(f"BollwerkM_ArmHardware_{side}", gold_hw, mats["antique_gold"], arm_obj, body, rigid_bone=fa)


def build_heavy_plate_legs_and_sabatons(body, mats, arm_obj):
    """Dark armored trousers + heavy Gothic cuisses + massive spiked winged knee cops + fluted greaves + sculpted heavy sabatons."""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        th, sh, ft = f"thigh_{side}", f"shin_{side}", f"foot_{side}"
        gold_hw = bmesh.new()

        def thigh_fn(u, v):
            az = (2.0 * u - 1.0) * math.pi
            return body.limb_surface(th, sh, 0.02 + 0.96 * v, az, lift=0.011, side=s, filter_bones=(th, sh))

        create_mesh_object(f"BollwerkM_ThighUnder_{side}", build_uv_grid_bmesh(thigh_fn, 24, 10, True, (1.8, 1.4)),
                           mats["dark_cloth"], arm_obj, body, solidify=0.005)

        def cuisse_fn(u, v):
            ang = (2.0 * u - 1.0) * 1.45
            keel = 0.014 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.4) ** 2 * math.sin(math.pi * v)
            return body.limb_surface(th, sh, 0.30 + 0.56 * v, ang, lift=0.018 + keel, side=s, filter_bones=(th,))

        create_mesh_object(f"BollwerkM_Cuisse_{side}", build_uv_grid_bmesh(cuisse_fn, 16, 8, False, (1.2, 1.0)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.007, bevel=0.0018)
        add_trim_curve(f"BollwerkM_CuisseTop_{side}", [cuisse_fn(k / 14.0, 0.0)[0] + cuisse_fn(k / 14.0, 0.0)[1] * 0.0075 for k in range(15)],
                       0.0048, mats["antique_gold"], arm_obj, body)

        def knee_fn(u, v):
            ang = (2.0 * u - 1.0) * 1.62
            keel = 0.026 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.35) ** 2 * math.sin(math.pi * v)
            point_top = -0.115 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.35) * (1.0 - v)
            wing_out = 0.030 * max(0.0, (2.0 * u - 1.0) * s) ** 2 * math.sin(math.pi * v)
            t = 0.86 + point_top + 0.28 * v
            if t <= 1.0:
                return body.limb_surface(th, sh, max(0.70, t), ang, lift=0.024 + keel + wing_out, side=s, filter_bones=(th, sh))
            return body.limb_surface(sh, ft, t - 1.0, ang, lift=0.024 + keel + wing_out, side=s, filter_bones=(sh,))

        create_mesh_object(f"BollwerkM_KneeCop_{side}", build_uv_grid_bmesh(knee_fn, 18, 10, False, (1.4, 1.2)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=sh, solidify=0.0082, bevel=0.0022)
        add_trim_curve(f"BollwerkM_KneeTop_{side}", [knee_fn(k / 16.0, 0.0)[0] + knee_fn(k / 16.0, 0.0)[1] * 0.009 for k in range(17)],
                       0.0060, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        add_trim_curve(f"BollwerkM_KneeBot_{side}", [knee_fn(k / 16.0, 1.0)[0] + knee_fn(k / 16.0, 1.0)[1] * 0.009 for k in range(17)],
                       0.0054, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        add_trim_curve(f"BollwerkM_KneeKeel_{side}", [knee_fn(0.5, k / 10.0)[0] + knee_fn(0.5, k / 10.0)[1] * 0.010 for k in range(11)],
                       0.0064, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        pk, nk = knee_fn(0.5, 0.44)
        add_3d_spike(gold_hw, pk + nk * 0.010, nk, radius=0.0105, height=0.028, sides=6)

        def greave_fn(u, v):
            az = (2.0 * u - 1.0) * math.pi
            front_keel = 0.018 * (max(0.0, math.cos(az)) ** 2.8) * (0.4 + 0.6 * math.sin(math.pi * v))
            return body.limb_surface(sh, ft, 0.04 + 0.94 * v, az, lift=0.016 + front_keel, side=s, filter_bones=(sh, ft))

        create_mesh_object(f"BollwerkM_ShinGreave_{side}", build_uv_grid_bmesh(greave_fn, 26, 12, True, (1.8, 1.4)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.0075, bevel=0.0020)
        add_trim_curve(f"BollwerkM_ShinKeel_{side}", [greave_fn(0.5, k / 12.0)[0] + greave_fn(0.5, k / 12.0)[1] * 0.0085 for k in range(13)],
                       0.0060, mats["antique_gold"], arm_obj, body)
        add_trim_curve(f"BollwerkM_AnkleTrim_{side}", [greave_fn(k / 26.0, 0.96)[0] + greave_fn(k / 26.0, 0.96)[1] * 0.0085 for k in range(26)],
                       0.0054, mats["antique_gold"], arm_obj, body, closed=True)
        for st_v in (0.34, 0.68):
            add_trim_curve(f"BollwerkM_ShinStrap{st_v:.2f}_{side}", [greave_fn(k / 26.0, st_v)[0] + greave_fn(k / 26.0, st_v)[1] * 0.009 for k in range(26)],
                           0.0075, mats["harness_leather"], arm_obj, body, closed=True)
            ps, ns = greave_fn(0.22 if s > 0 else 0.78, st_v)
            add_3d_buckle(gold_hw, ps + ns * 0.012, ns, width=0.026, height=0.022, thick=0.0045)

        build_sculpted_armored_boot("BollwerkM", body, side, s, mats, arm_obj, heeled=False, heavy=True)
        create_mesh_object(f"BollwerkM_LegHardware_{side}", gold_hw, mats["antique_gold"], arm_obj, body)


def build_bollwerk_m():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_obj = os.path.join(root, "build", "outfit_reference", "body_bollwerk_m.obj")
    out_blend = os.path.join(root, "assets", "models", "heroes_deep", "bollwerk_m.blend")
    out_glb = os.path.join(root, "assets", "models", "heroes_deep", "bollwerk_m.glb")

    clear_scene()
    body = RefBody(ref_obj)
    arm_obj = create_armature(body)
    sculpted_v, sculpted_n = sculpt_heroic_male_body(body)
    lm = detect_face_landmarks(body, sculpted_v)

    mats = build_hero_material_library(size=1024)
    skin_mat = bake_stylized_skin_material(body, sculpted_v, lm=lm, female=False, size=1024)

    body_v = recess_covered_extremities(body, sculpted_v, sculpted_n, recess_hands=True, recess_feet=True)
    build_body_and_eyes(body, body_v, lm, skin_mat, mats, arm_obj)
    build_crested_gothic_war_helm(body, sculpted_v, lm, mats, arm_obj)
    build_under_hauberk_and_shoulder_yoke(body, sculpted_v, sculpted_n, mats, arm_obj)
    build_cathedral_pauldrons(body, mats, arm_obj)
    build_heavy_plate_cuirass_and_aether_core(body, sculpted_v, mats, arm_obj)
    build_warbelt_tassets_and_battleskirt(body, mats, arm_obj)
    build_heavy_plate_gauntlets(body, mats, arm_obj)
    build_heavy_plate_legs_and_sabatons(body, mats, arm_obj)

    save_and_export_hero(out_blend, out_glb)


if __name__ == "__main__":
    build_bollwerk_m()

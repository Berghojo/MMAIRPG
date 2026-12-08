"""Deep-modeled Benchmark Hero #1: Schuetze Female (Option 1 concept art — v2 high-fidelity pass).

Builds an editable Blender 4.0.2 .blend and exports a complete skinned PBR .glb
(stylized 8-head female body + sculpted face + exact-socket 3D eyes/lashes + parted chestnut hair +
snug 3-tiered spiked Gothic pauldrons + form-fitting neck choker & sweetheart armored bustier with
surface-snapped halter straps + exposed toned midriff + double utility belt with 3D cog buckle,
pouches & sapphire Aether vials + slim open-front tattered dark-oxblood duster + gold-trimmed
winged Gothic knee cops & heeled greaves) to assets/models/heroes_deep/schuetze_f.{blend,glb}.
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    RefBody,
    add_3d_buckle,
    add_3d_cog_medallion,
    add_3d_pouch,
    add_3d_spike,
    add_hair_ribbon_to_bm,
    add_trim_curve,
    assign_coattail_weights,
    assign_weights_from_body,
    bake_stylized_skin_material,
    build_eyes_and_lashes_from_landmarks,
    build_hero_material_library,
    build_sculpted_armored_boot,
    build_uv_grid_bmesh,
    clear_scene,
    create_armature,
    create_mesh_object,
    detect_face_landmarks,
    finalize_mesh_modifiers,
    from_bl,
    neck_surface,
    parent_to_armature,
    recess_covered_extremities,
    save_and_export_hero,
    sculpt_stylized_hero_anatomy,
    snap_to_surface,
    sstep_f,
    to_bl,
)


def build_body_eyes_lashes(body, sculpted_v, lm, skin_mat, mats, arm_obj):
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
    mesh = bpy.data.meshes.new("SchuetzeF_Body")
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("SchuetzeF_Body", mesh)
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

    build_eyes_and_lashes_from_landmarks(body, lm, mats, arm_obj, prefix="SchuetzeF", female=True)


def build_layered_hair(body, sculpted_v, lm, mats, arm_obj):
    """Option 1 asymmetric side-parted sweeping bangs, soft S-curved shoulder locks & lush high ponytail."""
    h_idx = body.bone_idx["head"]
    hv = sculpted_v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    cz = 0.5 * (float(hv[:, 2].min()) + float(hv[:, 2].max())) - 0.006
    ey = lm["eye_y"]
    ez = lm["eye_z"]
    bm = bmesh.new()

    # 1. Conforming sculpted scalp hair cap covering entire upper/side/back skull (+6mm lift)
    cap_bm = bmesh.new()
    uv_cap = cap_bm.loops.layers.uv.new("UVMap")
    vmap = {}
    scalp_mask = (np.where(body.j_idx == h_idx, body.j_w, 0.0).sum(axis=1) > 0.35) & (
        (sculpted_v[:, 1] > ey + 0.024) | ((sculpted_v[:, 2] < ez - 0.044) & (sculpted_v[:, 1] > ey - 0.068))
    )
    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        if not (scalp_mask[i0] or scalp_mask[i1] or scalp_mask[i2]):
            continue
        tri = []
        for idx in (i0, i1, i2):
            if idx not in vmap:
                vmap[idx] = cap_bm.verts.new(to_bl(sculpted_v[idx] + body.n[idx] * 0.0065))
            tri.append(vmap[idx])
        try:
            f = cap_bm.faces.new(tri)
            for lp in f.loops:
                lp[uv_cap].uv = (lp.vert.co.x * 6.0, lp.vert.co.z * 6.0)
        except ValueError:
            pass
    create_mesh_object("SchuetzeF_HairCap", cap_bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")

    # 2. Asymmetric side-parted sweeping bangs (natural diagonal arch clearing BOTH eyes — NO bowl-cut fringe!)
    fz = ez + 0.008
    swept_locks = [
        # Main diagonal sweeping bangs from off-center part (+0.024) gliding across brow to right temple (-0.068)
        [(0.024, ey + 0.060, fz - 0.006), (-0.004, ey + 0.036, fz + 0.008), (-0.040, ey + 0.018, fz - 0.002), (-0.068, ey - 0.020, fz - 0.018)],
        [(0.018, ey + 0.062, fz - 0.005), (-0.016, ey + 0.040, fz + 0.009), (-0.052, ey + 0.014, fz - 0.006), (-0.072, ey - 0.044, fz - 0.024)],
        [(0.030, ey + 0.058, fz - 0.007), (0.008, ey + 0.030, fz + 0.009), (-0.024, ey + 0.018, fz + 0.004), (-0.054, ey - 0.004, fz - 0.010)],
        # Shorter soft sweep on left side of part opening up the left eye cleanly
        [(0.026, ey + 0.060, fz - 0.006), (0.046, ey + 0.036, fz + 0.004), (0.066, ey + 0.008, fz - 0.010), (0.072, ey - 0.032, fz - 0.024)],
        [(0.034, ey + 0.056, fz - 0.010), (0.056, ey + 0.028, fz - 0.004), (0.074, ey - 0.008, fz - 0.020), (0.072, ey - 0.058, fz - 0.030)],
        # Lush S-curved shoulder-grazing face-framing locks (soft layered curves hugging cheekbones -> collarbones!)
        [(-0.062, ey + 0.028, fz - 0.018), (-0.076, ey - 0.018, fz - 0.012), (-0.066, ey - 0.066, fz - 0.004), (-0.054, ey - 0.122, fz + 0.008)],
        [(0.062, ey + 0.028, fz - 0.018), (0.076, ey - 0.018, fz - 0.012), (0.066, ey - 0.066, fz - 0.004), (0.054, ey - 0.122, fz + 0.008)],
        [(-0.068, ey + 0.016, fz - 0.036), (-0.082, ey - 0.032, fz - 0.030), (-0.076, ey - 0.088, fz - 0.020), (-0.066, ey - 0.152, fz - 0.004)],
        [(0.068, ey + 0.016, fz - 0.036), (0.082, ey - 0.032, fz - 0.030), (0.076, ey - 0.088, fz - 0.020), (0.066, ey - 0.152, fz - 0.004)],
        [(-0.066, ey + 0.008, fz - 0.054), (-0.082, ey - 0.044, fz - 0.048), (-0.078, ey - 0.106, fz - 0.038), (-0.068, ey - 0.172, fz - 0.022)],
        [(0.066, ey + 0.008, fz - 0.054), (0.082, ey - 0.044, fz - 0.048), (0.078, ey - 0.106, fz - 0.038), (0.068, ey - 0.172, fz - 0.022)],
    ]
    for bi, ctrl in enumerate(swept_locks):
        w0 = 0.0165 if bi < 5 else 0.0155
        add_hair_ribbon_to_bm(bm, ctrl, lambda t, w=w0: w * (0.48 + 0.78 * math.sin(math.pi * min(1.0, t * 0.9))) * (1.0 - 0.86 * (t ** 2.1)),
                              lambda t: 0.0060 * (1.0 - 0.70 * (t ** 1.8)), segs=12)

    # 3. Lush cascading high ponytail flowing gracefully behind the hat
    tie_y = crown_y - 0.068
    tie_z = cz - 0.094
    for i in range(20):
        layer = 0 if i < 9 else 1
        k_in = i if layer == 0 else i - 9
        cnt = 9 if layer == 0 else 11
        ang = 2.0 * math.pi * (k_in + 0.35 * layer) / cnt
        sx = (0.030 if layer == 0 else 0.050) * math.cos(ang)
        sz = (0.022 if layer == 0 else 0.035) * math.sin(ang)
        l_sc = 0.94 + 0.18 * math.sin(ang * 2.0 + layer)
        sway = 0.016 * math.sin(ang + 0.7)
        ctrl = [
            (sx * 0.22, tie_y, tie_z + sz * 0.20),
            (sx * 0.76, tie_y + 0.014 * (1.0 - layer), tie_z - 0.044 + sz * 0.48),
            (sx * 1.22 + sway, tie_y - 0.110 * l_sc, tie_z - 0.088 + sz * 0.80),
            (sx * 1.02 - sway * 0.7, tie_y - 0.245 * l_sc, tie_z - 0.076 + sz * 0.68),
            (sx * 0.50 + sway * 0.9, tie_y - 0.380 * l_sc, tie_z - 0.054 + sz * 0.36),
        ]
        w_base = 0.021 if layer == 0 else 0.017
        add_hair_ribbon_to_bm(bm, ctrl, lambda t, wb=w_base: wb * (0.45 + 0.90 * math.sin(math.pi * min(1.0, t * 0.88))) * (1.0 - 0.84 * (t ** 2.1)),
                              lambda t: 0.0075 * (0.60 + 0.55 * math.sin(math.pi * t)) * (1.0 - 0.72 * (t ** 1.9)), segs=12)

    hair_obj = create_mesh_object("SchuetzeF_HairStrands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")
    head_vg = hair_obj.vertex_groups["head"]
    chest_vg = hair_obj.vertex_groups["chest"]
    for v in hair_obj.data.vertices:
        py = v.co.z
        pz = -v.co.y
        if pz < cz - 0.07 and py < tie_y - 0.05:
            w_ch = sstep_f(tie_y - 0.05, tie_y - 0.32, py) * 0.78
            head_vg.add([v.index], 1.0 - w_ch, "REPLACE")
            chest_vg.add([v.index], w_ch, "REPLACE")


def build_steampunk_hat(body, sculpted_v, mats, arm_obj):
    """Sleek pinched Gothic witch-hunter hat proportioned cleanly to the 8.7-head sculpted skull."""
    h_idx = body.bone_idx["head"]
    hv = sculpted_v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    cz = 0.5 * (float(hv[:, 2].min()) + float(hv[:, 2].max())) - 0.004
    base_y = crown_y - 0.044
    rx, rz = 0.080, 0.092
    brim_r = 0.194
    h_crown = 0.084

    def brim_fn(u, v):
        a = 2.0 * math.pi * u
        sa, ca = math.sin(a), math.cos(a)
        r = 1.0 + v * ((brim_r / rx) - 1.0)
        dip = -0.022 * (v ** 1.6) * (ca ** 2)
        curl = 0.036 * (v ** 1.8) * (sa ** 2)
        return np.array([rx * r * sa, base_y + dip + curl, cz + rz * r * ca], dtype=np.float32), np.array([0.0, 1.0, 0.0], dtype=np.float32)

    def crown_fn(u, v):
        a = 2.0 * math.pi * u
        sa, ca = math.sin(a), math.cos(a)
        taper = 1.04 - 0.24 * v - 0.08 * (v ** 2)
        pinch = 1.0 - 0.22 * max(0.0, ca) * (v ** 1.2) * (1.0 - abs(ca) ** 2)
        y = base_y + h_crown * v - (0.014 * ((v - 0.78) / 0.22) * (1.0 - 0.65 * abs(ca)) if v > 0.78 else 0.0)
        return np.array([rx * taper * pinch * sa, y, cz + rz * taper * pinch * ca], dtype=np.float32), np.array([sa, 0.15, ca], dtype=np.float32)

    def cap_fn(u, v):
        a = 2.0 * math.pi * u
        r = v * 0.72
        return np.array([rx * r * math.sin(a), base_y + h_crown - 0.010, cz + rz * r * math.cos(a)], dtype=np.float32), np.array([0.0, 1.0, 0.0], dtype=np.float32)

    create_mesh_object("SchuetzeF_HatBrim", build_uv_grid_bmesh(brim_fn, 36, 7, True, (2.0, 1.0)), mats["harness_leather"], arm_obj, body, rigid_bone="head", solidify=0.005, bevel=0.0016)
    create_mesh_object("SchuetzeF_HatCrown", build_uv_grid_bmesh(crown_fn, 36, 9, True, (2.0, 1.0)), mats["harness_leather"], arm_obj, body, rigid_bone="head", solidify=0.0048, bevel=0.0014)
    create_mesh_object("SchuetzeF_HatTop", build_uv_grid_bmesh(cap_fn, 20, 4, True), mats["harness_leather"], arm_obj, body, rigid_bone="head", solidify=0.004)

    add_trim_curve("SchuetzeF_HatRim", [brim_fn(k / 36.0, 1.0)[0] for k in range(36)], 0.0046, mats["antique_gold"], arm_obj, body, rigid_bone="head", closed=True)
    add_trim_curve("SchuetzeF_HatBand", [(rx * 1.04 * math.sin(2.0 * math.pi * k / 32), base_y + 0.014, cz + rz * 1.04 * math.cos(2.0 * math.pi * k / 32)) for k in range(32)],
                   0.010, mats["oxblood_leather"], arm_obj, body, rigid_bone="head", closed=True)
    add_trim_curve("SchuetzeF_HatBandTrim", [(rx * 1.06 * math.sin(2.0 * math.pi * k / 32), base_y + 0.023, cz + rz * 1.06 * math.cos(2.0 * math.pi * k / 32)) for k in range(32)],
                   0.0040, mats["antique_gold"], arm_obj, body, rigid_bone="head", closed=True)

    # Ornate brass front clasp + sleek steampunk optical goggles (dark glossy teal-cyan glass!)
    hw_bm = bmesh.new()
    add_3d_cog_medallion(hw_bm, (0.0, base_y + 0.028, cz + rz * 1.06), (0.0, 0.1, 1.0), radius=0.014, depth=0.006, teeth=8)
    create_mesh_object("SchuetzeF_HatCrest", hw_bm, mats["antique_gold"], arm_obj, body, rigid_bone="head")

    glass_bm = bmesh.new()
    uv_g = glass_bm.loops.layers.uv.new("UVMap")
    for sx in (-1.0, 1.0):
        ang = sx * 0.30
        gx, gy, gz = sx * 0.036, base_y + 0.034, cz + rz * 1.01 + 0.004
        ca, sa = math.cos(ang), math.sin(ang)
        R = np.array([[ca, 0, sa], [0, 1, 0], [-sa, 0, ca]], dtype=np.float32)
        ring = [np.array([gx, gy, gz], dtype=np.float32) + R @ np.array([0.019 * math.cos(2.0 * math.pi * k / 18), 0.019 * math.sin(2.0 * math.pi * k / 18), 0.011], dtype=np.float32) for k in range(18)]
        add_trim_curve(f"SchuetzeF_GoggleRing_{sx:+.0f}", ring, 0.0052, mats["antique_gold"], arm_obj, body, rigid_bone="head", closed=True)
        res = bmesh.ops.create_uvsphere(glass_bm, u_segments=14, v_segments=10, radius=0.0165)
        for vert in res["verts"]:
            loc = np.array([vert.co.x, vert.co.z, vert.co.y * 0.42 + 0.011], dtype=np.float32)
            u_g = 0.5 + vert.co.x / 0.033
            v_g = 0.5 + vert.co.z / 0.033
            vert.co = to_bl(np.array([gx, gy, gz], dtype=np.float32) + R @ loc)
            for lp in vert.link_loops:
                lp[uv_g].uv = (max(0.01, min(0.99, u_g)), max(0.01, min(0.99, v_g)))
    create_mesh_object("SchuetzeF_GoggleLenses", glass_bm, mats["goggle_glass"], arm_obj, body, rigid_bone="head")


def build_snug_tiered_pauldrons(body, mats, arm_obj):
    """Snug deltoid-hugging 3-tiered spiked Gothic pauldrons (ZERO floating air gaps in idle or aim!)."""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        ua, fa = f"upperarm_{side}", f"forearm_{side}"
        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        gold_hw = bmesh.new()

        # Tier 1: Snug sculpted Gothic deltoid cap anchored in local arm frame (ay=down arm, up_loc=+Y in T-pose)
        up_loc = np.cross(az_v, ay) * s
        if up_loc[1] < 0:
            up_loc = -up_loc
        up_loc /= max(float(np.linalg.norm(up_loc)), 1e-6)

        def cap_pt(u, v, lift=0.0):
            # u=0 inner shoulder top -> u=1 outer deltoid flare; v=0 back -> v=1 front
            ang_u = math.radians(-18.0 + 108.0 * u)
            half_g = math.radians(66.0 + 12.0 * math.sin(math.pi * u) - 8.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            keel = 0.017 * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.45) ** 2 * math.sin(math.pi * u)
            upturn = 0.032 * ((1.0 - u) ** 2.0) * (0.5 + 0.5 * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.3))
            flare = 0.018 * (sstep_f(0.60, 1.0, u) ** 1.4)
            r = 0.072 + lift + keel + flare
            n = up_loc * (math.cos(ang_u) * math.cos(gamma)) + ay * (math.sin(ang_u) * math.cos(gamma)) + az_v * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + ay * 0.016 - up_loc * 0.008
            return (origin + n * r + up_loc * upturn).astype(np.float32), n.astype(np.float32)

        create_mesh_object(f"SchuetzeF_PauldronCap_{side}", build_uv_grid_bmesh(lambda u, v: cap_pt(u, v, 0.0), 18, 14, False, (1.5, 1.5)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=ua, solidify=0.0058, bevel=0.0018)
        add_trim_curve(f"SchuetzeF_PauldronRimOut_{side}", [cap_pt(1.0, k / 14.0, 0.0065)[0] for k in range(15)], 0.0048, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"SchuetzeF_PauldronRimIn_{side}", [cap_pt(0.0, k / 14.0, 0.0065)[0] for k in range(15)], 0.0046, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"SchuetzeF_PauldronRimF_{side}", [cap_pt(k / 14.0, 1.0, 0.0065)[0] for k in range(15)], 0.0042, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"SchuetzeF_PauldronRimB_{side}", [cap_pt(k / 14.0, 0.0, 0.0065)[0] for k in range(15)], 0.0042, mats["antique_gold"], arm_obj, body, rigid_bone=ua)
        add_trim_curve(f"SchuetzeF_PauldronKeel_{side}", [cap_pt(0.04 + 0.92 * k / 12.0, 0.5, 0.009)[0] for k in range(13)], 0.0054, mats["antique_gold"], arm_obj, body, rigid_bone=ua)

        for u_sp, h_sp in ((0.08, 0.034), (0.40, 0.028), (0.74, 0.022)):
            ps, ns = cap_pt(u_sp, 0.5, 0.008)
            add_3d_spike(gold_hw, ps, ns, radius=0.0074, height=h_sp, sides=6)
        for vr in (0.20, 0.35, 0.50, 0.65, 0.80):
            pr, nr = cap_pt(0.88, vr, 0.007)
            add_3d_spike(gold_hw, pr, nr, radius=0.0048, height=0.005, sides=6)

        # Tier 2 & 3: Tight scalloped lower Gothic shoulder lames + ornate bicep strap!
        for li, (t0, t1, lift_ex) in enumerate(((0.16, 0.34, 0.014), (0.30, 0.48, 0.009))):
            def lame_fn(u, v, a0=t0, a1=t1, ex=lift_ex):
                t = a0 + (a1 - a0) * v
                ang = (2.0 * u - 1.0) * 1.70
                keel = 0.008 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.4) ** 2
                point = 0.024 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.6) * v
                return body.limb_surface(ua, fa, t + point, ang, lift=ex + 0.006 * v + keel, side=s, filter_bones=(ua,))

            create_mesh_object(f"SchuetzeF_PauldronLame{li}_{side}", build_uv_grid_bmesh(lame_fn, 14, 5, False, (1.2, 0.6)),
                               mats["burnished_bronze"], arm_obj, body, rigid_bone=ua, solidify=0.0048, bevel=0.0015)
            add_trim_curve(f"SchuetzeF_PauldronLameTrim{li}_{side}", [lame_fn(k / 12.0, 1.0)[0] + lame_fn(k / 12.0, 1.0)[1] * 0.0055 for k in range(13)],
                           0.0036, mats["antique_gold"], arm_obj, body, rigid_bone=ua)

        create_mesh_object(f"SchuetzeF_PauldronSpikes_{side}", gold_hw, mats["antique_gold"], arm_obj, body, rigid_bone=ua)


def build_armored_bustier_exposed_midriff(body, sculpted_v, sculpted_n, surf_tree, mats, arm_obj):
    """Form-fitting neck choker + sculpted sweetheart armored bustier + surface-snapped halter straps + exposed midriff."""
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    pelvis_y = float(body.joint("pelvis")[1])
    y_waist_mid = 0.5 * (chest_y + pelvis_y) + 0.048

    # 1. Snug Gothic Neck Choker (samples strictly the neck cylinder -> ZERO floating collarbone bar!)
    def choker_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.012 * (max(0.0, math.cos(az)) ** 2.2) * v
        y = neck_y + 0.032 - 0.030 * v + dip
        return neck_surface(body, sculpted_v, y, az, lift=0.0045 + 0.002 * v)

    create_mesh_object("SchuetzeF_Choker", build_uv_grid_bmesh(choker_fn, 28, 4, True, (2.0, 0.4)),
                       mats["burnished_bronze"], arm_obj, body, rigid_bone="neck", solidify=0.0042, bevel=0.0012)
    add_trim_curve("SchuetzeF_ChokerTop", [choker_fn(k / 28.0, 0.0)[0] + choker_fn(k / 28.0, 0.0)[1] * 0.0048 for k in range(28)],
                   0.0032, mats["antique_gold"], arm_obj, body, rigid_bone="neck", closed=True)
    add_trim_curve("SchuetzeF_ChokerBot", [choker_fn(k / 28.0, 1.0)[0] + choker_fn(k / 28.0, 1.0)[1] * 0.0048 for k in range(28)],
                   0.0034, mats["antique_gold"], arm_obj, body, rigid_bone="neck", closed=True)

    # 2. Sculpted Contoured Armored Sweetheart Bustier + Gleaming Gold Cup Rims & Vertical Filigree Boning
    def bustier_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        ca = math.cos(az)
        front = max(0.0, ca)
        cup_lobe = math.exp(-(((abs(az) - 0.38) / 0.28) ** 2))
        cleave_dip = -0.062 * math.exp(-((az / 0.19) ** 2))
        y_top = chest_y + 0.116 + 0.044 * cup_lobe + cleave_dip - 0.022 * max(0.0, -ca)
        side_arch = 0.060 * (math.sin(az) ** 2)
        front_v = -0.048 * (front ** 2.4)
        back_cut = 0.036 * max(0.0, -ca)
        y_bot = y_waist_mid + side_arch + front_v + back_cut
        y = y_top + (y_bot - y_top) * v
        bust_proj = 0.006 * cup_lobe * math.sin(math.pi * min(1.0, v / 0.62))
        p, n = body.torso_surface(y, az, lift=0.005 + bust_proj)
        return p, n

    create_mesh_object("SchuetzeF_Bustier", build_uv_grid_bmesh(bustier_fn, 44, 14, True, (2.2, 1.2)),
                       mats["burnished_bronze"], arm_obj, body, solidify=0.0048, bevel=0.0016)
    add_trim_curve("SchuetzeF_BustierTop", [bustier_fn(k / 44.0, 0.0)[0] + bustier_fn(k / 44.0, 0.0)[1] * 0.0058 for k in range(44)],
                   0.0048, mats["antique_gold"], arm_obj, body, closed=True)
    add_trim_curve("SchuetzeF_BustierBot", [bustier_fn(k / 44.0, 1.0)[0] + bustier_fn(k / 44.0, 1.0)[1] * 0.0058 for k in range(44)],
                   0.0046, mats["antique_gold"], arm_obj, body, closed=True)
    # Gleaming gold underbust seam molding separating sculpted armored cups from hourglass corset!
    add_trim_curve("SchuetzeF_UnderbustTrim", [bustier_fn(k / 44.0, 0.42)[0] + bustier_fn(k / 44.0, 0.42)[1] * 0.0060 for k in range(44)],
                   0.0038, mats["antique_gold"], arm_obj, body, closed=True)

    # Vertical gold filigree boning ribs along corset
    for az_rib in (-0.70, -0.35, 0.0, 0.35, 0.70):
        u_r = (az_rib / math.pi + 1.0) * 0.5
        add_trim_curve(f"SchuetzeF_Rib_{az_rib:+.2f}", [bustier_fn(u_r, k / 10.0)[0] + bustier_fn(u_r, k / 10.0)[1] * 0.0062 for k in range(11)],
                       0.0034, mats["antique_gold"], arm_obj, body)

    hw_bm = bmesh.new()
    pc, nc = bustier_fn(0.5, 0.42)
    add_3d_cog_medallion(hw_bm, pc + nc * 0.007, nc, radius=0.017, depth=0.006, teeth=8)
    pg, ng = choker_fn(0.5, 0.65)
    add_3d_cog_medallion(hw_bm, pg + ng * 0.0055, ng, radius=0.013, depth=0.005, teeth=6)

    # 3. Surface-Snapped Leather & Gold Halter Straps hugging the exact chest contour from cup peaks to choker!
    for sx, side in ((1.0, "l"), (-1.0, "r")):
        u_cup = (sx * 0.40 / math.pi + 1.0) * 0.5
        p_start, _ = bustier_fn(u_cup, 0.02)
        p_end, _ = choker_fn((sx * 0.52 / math.pi + 1.0) * 0.5, 0.90)
        pts, norms = [], []
        for k in range(12):
            t = k / 11.0
            raw = p_start * (1.0 - t) + p_end * t
            raw[2] += 0.025  # push outward before nearest-surface projection so it hits front chest!
            ps, ns = snap_to_surface(surf_tree, sculpted_v, sculpted_n, raw, lift=0.0045)
            pts.append(ps)
            norms.append(ns)
        # Smooth strap slightly along its curve while staying flush on skin
        sm = [pts[0]]
        for k in range(1, len(pts) - 1):
            mid = 0.25 * pts[k - 1] + 0.50 * pts[k] + 0.25 * pts[k + 1]
            ps, _ = snap_to_surface(surf_tree, sculpted_v, sculpted_n, mid, lift=0.0048)
            sm.append(ps)
        sm.append(pts[-1])
        add_trim_curve(f"SchuetzeF_HalterStrap_{side}", sm, 0.0062, mats["harness_leather"], arm_obj, body)
        add_trim_curve(f"SchuetzeF_HalterGold_{side}", [p + n * 0.0038 for p, n in zip(sm, norms)], 0.0024, mats["antique_gold"], arm_obj, body)
        for idx_r in (3, 6, 9):
            add_3d_spike(hw_bm, sm[idx_r] + norms[idx_r] * 0.005, norms[idx_r], radius=0.0042, height=0.0040, sides=6)

    create_mesh_object("SchuetzeF_BustierHardware", hw_bm, mats["antique_gold"], arm_obj, body)


def build_belt_pouches_and_slashed_coat_tails(body, mats, arm_obj):
    """Ornate double utility belt + 3D cog buckle + 4 pouches + sapphire vials + sleek tattered dark-oxblood duster."""
    pelvis_y = float(body.joint("pelvis")[1])
    knee_y = float(body.joint("shin_l")[1])
    y_belt = pelvis_y - 0.012

    # 1. Fitted high-cut dark leather armored briefs with gleaming gold trim
    def briefs_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        ca = math.cos(az)
        y_top = y_belt + 0.008 - 0.026 * max(0.0, ca) ** 1.6
        hip_arch = 0.090 * (abs(math.sin(az)) ** 2.2)
        y_bot = pelvis_y - 0.138 + hip_arch
        y = y_top + (y_bot - y_top) * v
        return body.torso_surface(y, az, lift=0.0055)

    create_mesh_object("SchuetzeF_Briefs", build_uv_grid_bmesh(briefs_fn, 36, 10, True, (2.0, 1.0)),
                       mats["harness_leather"], arm_obj, body, solidify=0.0042, bevel=0.0012)
    add_trim_curve("SchuetzeF_BriefsTrim", [briefs_fn(k / 36.0, 1.0)[0] + briefs_fn(k / 36.0, 1.0)[1] * 0.005 for k in range(36)],
                   0.0038, mats["antique_gold"], arm_obj, body, closed=True)

    # 2. Sleek Double-Wrapped Gunslinger Utility Belt with gleaming gold rails
    for bi, (tilt, lift_b, half_h) in enumerate(((0.0, 0.012, 0.023), (0.038, 0.018, 0.018))):
        def belt_fn(u, v, tlt=tilt, lb=lift_b, hh=half_h):
            az = (2.0 * u - 1.0) * math.pi
            dip = -0.022 * max(0.0, math.cos(az)) ** 2.0 + tlt * math.sin(az)
            y = y_belt + dip + hh * (1.0 - 2.0 * v)
            return body.torso_surface(y, az, lift=lb)

        create_mesh_object(f"SchuetzeF_Belt{bi}", build_uv_grid_bmesh(belt_fn, 40, 4, True, (3.0, 0.5)),
                           mats["oxblood_leather"] if bi == 0 else mats["harness_leather"], arm_obj, body, solidify=0.0068, bevel=0.0018)
        if bi == 0:
            add_trim_curve("SchuetzeF_BeltGoldTop", [belt_fn(k / 40.0, 0.0)[0] + belt_fn(k / 40.0, 0.0)[1] * 0.0075 for k in range(40)],
                           0.0040, mats["antique_gold"], arm_obj, body, closed=True)
            add_trim_curve("SchuetzeF_BeltGoldBot", [belt_fn(k / 40.0, 1.0)[0] + belt_fn(k / 40.0, 1.0)[1] * 0.0075 for k in range(40)],
                           0.0040, mats["antique_gold"], arm_obj, body, closed=True)

    # 3D Cogwheel Belt Buckle + 4 Sculpted Leather Pouches + 2 Sleek Sapphire-Cyan Aether Vials
    pouch_bm = bmesh.new()
    gold_bm = bmesh.new()
    glow_bm = bmesh.new()
    uv_gl = glow_bm.loops.layers.uv.new("UVMap")

    pb, nb = body.torso_surface(y_belt - 0.020, 0.0, lift=0.024)
    add_3d_cog_medallion(gold_bm, pb, nb, radius=0.034, depth=0.011, teeth=10)
    for az_p, y_off in ((0.84, -0.036), (1.38, -0.042), (-0.84, -0.036), (-1.38, -0.042)):
        pp, np_v = body.torso_surface(y_belt + y_off, az_p, lift=0.020)
        add_3d_pouch(pouch_bm, gold_bm, pp, np_v, width=0.052, height=0.068, depth=0.026)

    for sx in (-1.0, 1.0):
        pv, nv = body.torso_surface(y_belt - 0.024, sx * 0.48, lift=0.026)
        res = bmesh.ops.create_cone(glow_bm, cap_ends=True, segments=12, radius1=0.0085, radius2=0.0085, depth=0.044)
        for vert in res["verts"]:
            vert.co += to_bl(pv)
            for lp in vert.link_loops:
                lp[uv_gl].uv = (0.5, 0.5)
        add_3d_spike(gold_bm, pv + np.array([0.0, 0.024, 0.0], dtype=np.float32), (0.0, 1.0, 0.0), radius=0.011, height=0.010, sides=10)
        add_3d_spike(gold_bm, pv + np.array([0.0, -0.024, 0.0], dtype=np.float32), (0.0, -1.0, 0.0), radius=0.011, height=0.009, sides=10)

    create_mesh_object("SchuetzeF_BeltPouches", pouch_bm, mats["harness_leather"], arm_obj, body, bevel=0.0018)
    create_mesh_object("SchuetzeF_BeltHardware", gold_bm, mats["antique_gold"], arm_obj, body)
    create_mesh_object("SchuetzeF_BeltVials", glow_bm, mats["aether_glow"], arm_obj, body)

    # 3. Slimmer Open-Front Slashed & Tattered Dark-Oxblood Duster Coat Tails (clear bare thighs + natural leg draping!)
    y_hem = knee_y - 0.24

    def coattail_fn(u, v):
        # Opens wider across front hips/thighs (1.14..2pi-1.14) matching Option 1 classes_lineup_ingame.png!
        az = 1.14 + (2.0 * math.pi - 2.28) * u
        y_top = y_belt - 0.006
        tatter = -0.095 * (abs(math.sin((az - math.pi) * 3.5)) ** 1.2) - 0.048 * (abs(math.cos((az - math.pi) * 7.0)) ** 1.5)
        y = y_top + (y_hem + tatter - y_top) * v
        p_hip, _ = body.torso_surface(y_top, az, lift=0.016)
        cz = body.torso_center_z(y_top)
        dx, dz = math.sin(az), math.cos(az)
        r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
        flare = 0.012 + 0.072 * (v ** 1.28) + 0.018 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    coat_outer = create_mesh_object("SchuetzeF_DusterOuter", build_uv_grid_bmesh(coattail_fn, 40, 18, False, (2.5, 1.8)),
                                    mats["oxblood_leather"], arm_obj, body, solidify=0.0048, bevel=0.0012)
    assign_coattail_weights(coat_outer, body, y_belt, knee_y)

    coat_inner = create_mesh_object("SchuetzeF_DusterLining",
                                    build_uv_grid_bmesh(lambda u, v: (coattail_fn(u, v)[0] - coattail_fn(u, v)[1] * 0.003, -coattail_fn(u, v)[1]), 32, 14, False, (2.5, 1.8)),
                                    mats["crimson_brocade"], arm_obj, body)
    assign_coattail_weights(coat_inner, body, y_belt, knee_y)

    for u_e in (0.0, 1.0):
        tr = add_trim_curve(f"SchuetzeF_CoatLapelTrim_{u_e:.0f}", [coattail_fn(u_e, k / 18.0)[0] + coattail_fn(u_e, k / 18.0)[1] * 0.0055 for k in range(19)],
                            0.0048, mats["antique_gold"], arm_obj, body)
        assign_coattail_weights(tr, body, y_belt, knee_y)
    htr = add_trim_curve("SchuetzeF_CoatHemTrim", [coattail_fn(k / 40.0, 1.0)[0] + coattail_fn(k / 40.0, 1.0)[1] * 0.0055 for k in range(41)],
                         0.0044, mats["antique_gold"], arm_obj, body)
    assign_coattail_weights(htr, body, y_belt, knee_y)


def build_armored_gauntlets(body, mats, arm_obj):
    """Pointed gold-trimmed elbow cops + fluted bronze vambraces + conforming leather gauntlets."""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        ua, fa, hd = f"upperarm_{side}", f"forearm_{side}", f"hand_{side}"
        gold_hw = bmesh.new()

        def cop_fn(u, v):
            t = -0.05 + 0.22 * v
            ang = (2.0 * u - 1.0) * 1.45
            keel = 0.011 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.5) ** 2 * math.sin(math.pi * v)
            return body.limb_surface(fa, hd, max(0.0, t), ang, lift=0.010 + keel, side=s, filter_bones=(fa, ua))

        create_mesh_object(f"SchuetzeF_ElbowCop_{side}", build_uv_grid_bmesh(cop_fn, 14, 5, False),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=fa, solidify=0.0042, bevel=0.0012)
        pe, ne = cop_fn(0.5, 0.45)
        add_3d_spike(gold_hw, pe + ne * 0.005, ne, radius=0.0055, height=0.014, sides=6)

        def bracer_fn(u, v):
            t = 0.18 + 0.80 * v
            az = (2.0 * u - 1.0) * math.pi
            keel = 0.007 * (max(0.0, math.sin(az) * s) ** 2.5)
            flare = 0.007 * ((1.0 - v) ** 2)
            return body.limb_surface(fa, hd, t, az, lift=0.007 + keel + flare, side=s, filter_bones=(fa, hd))

        create_mesh_object(f"SchuetzeF_Vambrace_{side}", build_uv_grid_bmesh(bracer_fn, 22, 9, True, (1.5, 1.0)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.0044, bevel=0.0012)
        add_trim_curve(f"SchuetzeF_BracerTop_{side}", [bracer_fn(k / 22.0, 0.0)[0] + bracer_fn(k / 22.0, 0.0)[1] * 0.0052 for k in range(22)],
                       0.0042, mats["antique_gold"], arm_obj, body, closed=True)
        add_trim_curve(f"SchuetzeF_BracerBot_{side}", [bracer_fn(k / 22.0, 1.0)[0] + bracer_fn(k / 22.0, 1.0)[1] * 0.0052 for k in range(22)],
                       0.0038, mats["antique_gold"], arm_obj, body, closed=True)
        add_trim_curve(f"SchuetzeF_BracerKeel_{side}", [bracer_fn(0.75 if s > 0 else 0.25, k / 9.0)[0] + bracer_fn(0.75 if s > 0 else 0.25, k / 9.0)[1] * 0.0055 for k in range(10)],
                       0.0032, mats["antique_gold"], arm_obj, body)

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
                    vmap[idx] = gl_bm.verts.new(to_bl(body.v[idx] + body.n[idx] * 0.0068))
                tri.append(vmap[idx])
            try:
                f = gl_bm.faces.new(tri)
                for lp in f.loops:
                    lp[uv_gl].uv = (lp.vert.co.x * 6.0, lp.vert.co.z * 6.0)
            except ValueError:
                pass
        create_mesh_object(f"SchuetzeF_Glove_{side}", gl_bm, mats["harness_leather"], arm_obj, body, rigid_bone=hd)
        create_mesh_object(f"SchuetzeF_ElbowSpike_{side}", gold_hw, mats["antique_gold"], arm_obj, body, rigid_bone=fa)


def build_armored_thigh_high_greaves(body, mats, arm_obj):
    """Bare thighs with gold-buckled garter straps -> gold-trimmed winged Gothic knee cops -> fluted greaves -> sculpted heeled boots."""
    for s, side in ((1.0, "l"), (-1.0, "r")):
        th, sh, ft = f"thigh_{side}", f"shin_{side}", f"foot_{side}"
        gold_hw = bmesh.new()

        for gi, tg in enumerate((0.28, 0.44)):
            def garter_fn(u, v, t0=tg):
                az = (2.0 * u - 1.0) * math.pi
                return body.limb_surface(th, sh, t0 + 0.055 * v, az, lift=0.0055, side=s, filter_bones=(th,))

            create_mesh_object(f"SchuetzeF_ThighStrap{gi}_{side}", build_uv_grid_bmesh(garter_fn, 24, 3, True, (2.0, 0.3)),
                               mats["harness_leather"], arm_obj, body, solidify=0.0040, bevel=0.0010)
            pb, nb = garter_fn(0.25 if s > 0 else 0.75, 0.5)
            add_3d_buckle(gold_hw, pb + nb * 0.0055, nb, width=0.024, height=0.020, thick=0.0042)

        def cuff_fn(u, v):
            az = (2.0 * u - 1.0) * math.pi
            peak = -0.08 * (max(0.0, math.cos(az)) ** 2.2) * (1.0 - v)
            t = 0.50 + peak + (1.02 - (0.50 + peak)) * v
            return body.limb_surface(th, sh, max(0.38, min(1.0, t)), az, lift=0.006 + 0.004 * (1.0 - v), side=s, filter_bones=(th, sh))

        create_mesh_object(f"SchuetzeF_BootThigh_{side}", build_uv_grid_bmesh(cuff_fn, 24, 10, True, (1.8, 1.2)),
                           mats["harness_leather"], arm_obj, body, solidify=0.0040)
        add_trim_curve(f"SchuetzeF_BootTopTrim_{side}", [cuff_fn(k / 24.0, 0.0)[0] + cuff_fn(k / 24.0, 0.0)[1] * 0.0052 for k in range(24)],
                       0.0045, mats["antique_gold"], arm_obj, body, closed=True)

        # Tall Pointed Gothic Bronze Knee Cop with Gleaming Gold Outer Perimeter & Central Keel!
        def knee_fn(u, v):
            ang = (2.0 * u - 1.0) * 1.42
            keel = 0.017 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.45) ** 2 * math.sin(math.pi * v)
            point_top = -0.085 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.4) * (1.0 - v)
            wing_out = 0.016 * max(0.0, (2.0 * u - 1.0) * s) ** 2 * math.sin(math.pi * v)
            t = 0.88 + point_top + 0.24 * v
            if t <= 1.0:
                return body.limb_surface(th, sh, max(0.74, t), ang, lift=0.015 + keel + wing_out, side=s, filter_bones=(th, sh))
            return body.limb_surface(sh, ft, t - 1.0, ang, lift=0.015 + keel + wing_out, side=s, filter_bones=(sh,))

        create_mesh_object(f"SchuetzeF_KneeCop_{side}", build_uv_grid_bmesh(knee_fn, 16, 9, False, (1.2, 1.0)),
                           mats["burnished_bronze"], arm_obj, body, rigid_bone=sh, solidify=0.0055, bevel=0.0018)
        add_trim_curve(f"SchuetzeF_KneeTop_{side}", [knee_fn(k / 14.0, 0.0)[0] + knee_fn(k / 14.0, 0.0)[1] * 0.0065 for k in range(15)],
                       0.0044, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        add_trim_curve(f"SchuetzeF_KneeBot_{side}", [knee_fn(k / 14.0, 1.0)[0] + knee_fn(k / 14.0, 1.0)[1] * 0.0065 for k in range(15)],
                       0.0040, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        add_trim_curve(f"SchuetzeF_KneeKeel_{side}", [knee_fn(0.5, k / 9.0)[0] + knee_fn(0.5, k / 9.0)[1] * 0.007 for k in range(10)],
                       0.0046, mats["antique_gold"], arm_obj, body, rigid_bone=sh)
        pk, nk = knee_fn(0.5, 0.45)
        add_3d_spike(gold_hw, pk + nk * 0.007, nk, radius=0.007, height=0.016, sides=6)

        def greave_fn(u, v):
            az = (2.0 * u - 1.0) * math.pi
            front_keel = 0.012 * (max(0.0, math.cos(az)) ** 3.2) * (0.4 + 0.6 * math.sin(math.pi * v))
            return body.limb_surface(sh, ft, 0.04 + 0.94 * v, az, lift=0.009 + front_keel, side=s, filter_bones=(sh, ft))

        create_mesh_object(f"SchuetzeF_ShinGreave_{side}", build_uv_grid_bmesh(greave_fn, 24, 12, True, (1.8, 1.4)),
                           mats["burnished_bronze"], arm_obj, body, solidify=0.0050, bevel=0.0014)
        add_trim_curve(f"SchuetzeF_ShinKeel_{side}", [greave_fn(0.5, k / 12.0)[0] + greave_fn(0.5, k / 12.0)[1] * 0.0062 for k in range(13)],
                       0.0045, mats["antique_gold"], arm_obj, body)
        for st_v in (0.30, 0.62, 0.88):
            add_trim_curve(f"SchuetzeF_ShinStrap{st_v:.2f}_{side}", [greave_fn(k / 24.0, st_v)[0] + greave_fn(k / 24.0, st_v)[1] * 0.0068 for k in range(24)],
                           0.0062, mats["harness_leather"], arm_obj, body, closed=True)
            ps, ns = greave_fn(0.22 if s > 0 else 0.78, st_v)
            add_3d_buckle(gold_hw, ps + ns * 0.0095, ns, width=0.022, height=0.018, thick=0.0038)

        build_sculpted_armored_boot("SchuetzeF", body, side, s, mats, arm_obj, heeled=True, heavy=False)
        create_mesh_object(f"SchuetzeF_LegHardware_{side}", gold_hw, mats["antique_gold"], arm_obj, body)


def build_schuetze_f():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_obj = os.path.join(root, "build", "outfit_reference", "body_schuetze_f.obj")
    out_blend = os.path.join(root, "assets", "models", "heroes_deep", "schuetze_f.blend")
    out_glb = os.path.join(root, "assets", "models", "heroes_deep", "schuetze_f.glb")

    clear_scene()
    body = RefBody(ref_obj)
    arm_obj = create_armature(body)
    sculpted_v, sculpted_n, surf_tree, lm = sculpt_stylized_hero_anatomy(body, female=True)

    mats = build_hero_material_library(size=1024)
    skin_mat = bake_stylized_skin_material(body, sculpted_v, lm=lm, female=True, size=1024)

    body_v = recess_covered_extremities(body, sculpted_v, sculpted_n, recess_hands=True, recess_feet=True)
    build_body_eyes_lashes(body, body_v, lm, skin_mat, mats, arm_obj)
    build_layered_hair(body, sculpted_v, lm, mats, arm_obj)
    build_steampunk_hat(body, sculpted_v, mats, arm_obj)
    build_snug_tiered_pauldrons(body, mats, arm_obj)
    build_armored_bustier_exposed_midriff(body, sculpted_v, sculpted_n, surf_tree, mats, arm_obj)
    build_belt_pouches_and_slashed_coat_tails(body, mats, arm_obj)
    build_armored_gauntlets(body, mats, arm_obj)
    build_armored_thigh_high_greaves(body, mats, arm_obj)

    save_and_export_hero(out_blend, out_glb)


if __name__ == "__main__":
    build_schuetze_f()

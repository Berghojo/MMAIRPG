"""Deep-modeled Option 1 Stylized Base Bodies, Faces & 6 Modular Hair Variations (v2 high-fidelity sculpt).

Builds & exports standalone editable Blender 4.0.2 .blend + skinned PBR .glb files matching
docs/concept/schuetze_body_slots.png (Male Body Type & Female Body Type):
  - assets/models/heroes_deep/body_female.{blend,glb}
  - assets/models/heroes_deep/body_male.{blend,glb}
  - assets/models/heroes_deep/hair_female_ponytail.{blend,glb}
  - assets/models/heroes_deep/hair_female_waves.{blend,glb}
  - assets/models/heroes_deep/hair_female_twin_braids.{blend,glb}
  - assets/models/heroes_deep/hair_male_hero_swept.{blend,glb}
  - assets/models/heroes_deep/hair_male_paladin_crop.{blend,glb}
  - assets/models/heroes_deep/hair_male_long_mane.{blend,glb}
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    RefBody,
    _fbm,
    _normal_from_height,
    add_hair_ribbon_to_bm,
    add_trim_curve,
    assign_weights_from_body,
    bake_stylized_skin_material,
    build_eyes_and_lashes_from_landmarks,
    build_hero_material_library,
    build_uv_grid_bmesh,
    clear_scene,
    create_armature,
    create_mesh_object,
    detect_face_landmarks,
    finalize_mesh_modifiers,
    make_pbr_material,
    parent_to_armature,
    save_and_export_hero,
    sculpt_stylized_hero_anatomy,
    smoothstep_np,
    snap_to_surface,
    sstep_f,
    to_bl,
)
from build_bodies import (
    bake_sexy_body_material,
    build_standalone_headless_body_object,
    sculpt_standalone_sexy_body,
)
from build_heads import (
    bake_dedicated_head_material,
    build_grafted_body_with_head_mesh,
    build_morphed_eyes_and_lashes,
    build_standalone_head_object,
    sculpt_standalone_attractive_head,
)
from build_hair import bake_aaa_hair_materials, build_aaa_hair_variation


def sculpt_athletic_musculature_3d(body, female=True):
    """Adds clean, realistic 3D anatomical muscle relief directly onto the sculpted hero vertices."""
    v = body.v.copy()
    chest_j = body.joint("chest")
    pelvis_j = body.joint("pelvis")
    neck_j = body.joint("neck")
    sh_l = body.joint("upperarm_l")
    th_l = body.joint("thigh_l")
    kn_l = body.joint("shin_l")

    ax = np.abs(v[:, 0])
    y = v[:, 1]
    z = v[:, 2]
    front_torso = smoothstep_np(0.05, 0.14, z) * smoothstep_np(0.26, 0.18, ax)

    if not female:
        # 1. Athletic Male Pectoral Slabs (realistic squared lower pec contour, zero pillow puff!)
        pec_y = float(chest_j[1]) + 0.145
        pec_l = np.exp(-(((v[:, 0] - 0.092) / 0.068) ** 2 + ((y - pec_y) / 0.052) ** 2))
        pec_r = np.exp(-(((v[:, 0] + 0.092) / 0.068) ** 2 + ((y - pec_y) / 0.052) ** 2))
        pec_cut = smoothstep_np(pec_y - 0.058, pec_y - 0.034, y)
        pec_m = np.clip(pec_l + pec_r, 0.0, 1.0) * pec_cut * front_torso
        v[:, 2] += 0.0095 * pec_m
        sternum = np.exp(-((ax / 0.012) ** 2 + ((y - pec_y) / 0.058) ** 2)) * front_torso
        v[:, 2] -= 0.0045 * sternum

        # 2. Chiseled 6-Pack Rectus Abdominis + Central Linea Alba + Subtle Athletic Obliques
        ab_top = float(chest_j[1]) + 0.038
        ab_bot = float(pelvis_j[1]) + 0.018
        for k in range(3):
            ay = ab_top - k * 0.066
            for sx in (-1.0, 1.0):
                blk = np.exp(-(((v[:, 0] - sx * 0.036) / 0.026) ** 2 + ((y - ay) / 0.024) ** 2)) * front_torso
                v[:, 2] += 0.0065 * blk
        linea = np.exp(-((ax / 0.008) ** 2)) * smoothstep_np(ab_bot - 0.03, ab_bot + 0.02, y) * smoothstep_np(ab_top + 0.05, ab_top, y) * front_torso
        v[:, 2] -= 0.0040 * linea
        obl = np.exp(-(((ax - 0.110) / 0.028) ** 2 + ((y - (ab_bot + 0.050)) / 0.075) ** 2)) * front_torso
        v[:, 2] += 0.0045 * obl

        # 3. Realistic Athletic Traps & Subtle Lat Taper (NO cartoon cobra wings!)
        trap_m = np.exp(-(((ax - 0.090) / 0.052) ** 2 + ((y - (float(neck_j[1]) - 0.025)) / 0.042) ** 2)) * smoothstep_np(0.08, -0.02, z)
        v[:, 1] += 0.006 * trap_m
        lat_m = np.exp(-(((ax - 0.165) / 0.055) ** 2 + ((y - (float(chest_j[1]) + 0.08)) / 0.11) ** 2)) * smoothstep_np(0.06, -0.04, z)
        v[:, 0] += np.sign(v[:, 0]) * 0.005 * lat_m

        # 4. Crisp Deltoid Caps, Quadriceps & Calves
        for sx in (-1.0, 1.0):
            dx_d = (v[:, 0] - sx * (abs(float(sh_l[0])) + 0.018)) / 0.062
            dy_d = (y - (float(sh_l[1]) + 0.012)) / 0.050
            delt = np.exp(-(dx_d ** 2 + dy_d ** 2))
            v[:, 1] += 0.005 * delt
            v[:, 0] += sx * 0.007 * delt
            q_y = float(kn_l[1]) + 0.18
            q_m = np.exp(-(((v[:, 0] - sx * float(th_l[0])) / 0.058) ** 2 + ((y - q_y) / 0.11) ** 2)) * smoothstep_np(0.03, 0.11, z)
            v[:, 2] += 0.0085 * q_m
            c_y = float(kn_l[1]) - 0.12
            c_m = np.exp(-(((v[:, 0] - sx * float(kn_l[0])) / 0.052) ** 2 + ((y - c_y) / 0.075) ** 2)) * smoothstep_np(0.06, -0.02, z)
            v[:, 2] -= 0.007 * c_m
    else:
        clav = np.exp(-(((y - (float(neck_j[1]) - 0.024)) / 0.009) ** 2)) * smoothstep_np(0.018, 0.065, ax) * smoothstep_np(0.145, 0.100, ax) * front_torso
        v[:, 2] += 0.0036 * clav
        ab_y0 = float(pelvis_j[1]) + 0.02
        ab_y1 = float(chest_j[1]) + 0.04
        ab_line = np.exp(-((ax / 0.011) ** 2)) * smoothstep_np(ab_y0, ab_y0 + 0.04, y) * smoothstep_np(ab_y1, ab_y1 - 0.04, y) * front_torso
        v[:, 2] -= 0.0024 * ab_line
        for sx in (-1.0, 1.0):
            c_y = float(kn_l[1]) - 0.11
            c_m = np.exp(-(((v[:, 0] - sx * float(kn_l[0])) / 0.044) ** 2 + ((y - c_y) / 0.068) ** 2)) * smoothstep_np(0.07, 0.00, z)
            v[:, 2] -= 0.005 * c_m

    body.update_vertices(v)
    return body.v


def build_subdivided_body_mesh(name, body, skin_mat, arm_obj):
    """Creates smooth Subsurf-1 sculpted hero body mesh preserving exact UVs & skin weights."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    bverts = [bm.verts.new(to_bl(p)) for p in body.v]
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
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(skin_mat)
    for bn in body.bone_idx.keys():
        obj.vertex_groups.new(name=bn)
    for vi in range(len(body.v)):
        for c in range(4):
            w = float(body.j_w[vi, c])
            if w > 1e-4:
                bn = body.idx_to_bone.get(int(body.j_idx[vi, c]), "pelvis")
                obj.vertex_groups[bn].add([vi], w, "REPLACE")

    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    sub = obj.modifiers.new("Subsurf", "SUBSURF")
    sub.levels = 1
    sub.render_levels = 1
    sub.boundary_smooth = "PRESERVE_CORNERS"
    tri = obj.modifiers.new("Triangulate", "TRIANGULATE")
    tri.quad_method = "BEAUTY"
    bpy.ops.object.modifier_apply(modifier=sub.name)
    bpy.ops.object.modifier_apply(modifier=tri.name)
    obj.data.polygons.foreach_set("use_smooth", [True] * len(obj.data.polygons))
    obj.data.update()
    obj.select_set(False)
    parent_to_armature(obj, arm_obj)
    return obj


def _smooth_surface_sample(body, pt_eng, lift=0.0040, k=12):
    """Gaussian-weighted k-NN surface projection (silky smooth — ZERO discrete coarse-vertex kinks!)."""
    dists, idxs = body.tree.query(np.asarray(pt_eng, dtype=np.float32), k=k)
    sigma = max(float(dists[0]) + 0.014, 0.016)
    w = np.exp(-((dists / sigma) ** 2))
    w /= max(float(np.sum(w)), 1e-8)
    p = np.sum(body.v[idxs] * w[:, None], axis=0)
    n = np.sum(body.n[idxs] * w[:, None], axis=0)
    n /= max(float(np.linalg.norm(n)), 1e-6)
    return (p + n * lift).astype(np.float32), n.astype(np.float32)


def _smooth_surface_curve(body, ctrl_pts, n_pts=28, lift=0.0038):
    """Interpolates a polyline smoothly over body.v via k-NN projection + 8-pass 3D Laplacian smoothing."""
    ctrl = [np.asarray(c, dtype=np.float32) for c in ctrl_pts]
    pts = []
    for k in range(n_pts):
        u = k / (n_pts - 1) * (len(ctrl) - 1)
        i0 = min(len(ctrl) - 2, int(math.floor(u)))
        f = u - i0
        raw = ctrl[i0] * (1.0 - f) + ctrl[i0 + 1] * f
        ps, _ = _smooth_surface_sample(body, raw, lift=lift, k=14)
        pts.append(ps)
    for _ in range(8):
        nxt = [pts[0]]
        for k in range(1, n_pts - 1):
            mid = 0.25 * pts[k - 1] + 0.50 * pts[k] + 0.25 * pts[k + 1]
            ps, _ = _smooth_surface_sample(body, mid, lift=lift, k=16)
            nxt.append(ps)
        nxt.append(pts[-1])
        pts = nxt
    # Final pure 3D smooth pass without re-projecting to eliminate any micro-wobble
    for _ in range(3):
        nxt = [pts[0]]
        for k in range(1, n_pts - 1):
            nxt.append(0.25 * pts[k - 1] + 0.50 * pts[k] + 0.25 * pts[k + 1])
        nxt.append(pts[-1])
        pts = nxt
    return pts


def _make_tailored_swimwear_material(size=512):
    """Rich charcoal matte-satin micro-ribbed athletic swimwear PBR material matching docs/concept/schuetze_body_slots.png."""
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    n1 = _fbm(size, octaves=4, base=12, seed=41)
    knit = 0.5 + 0.25 * np.sin(xx * 220.0 * math.pi) + 0.25 * np.sin(yy * 220.0 * math.pi)
    base_c = np.array([0.135, 0.145, 0.168], dtype=np.float32)[None, None, :]
    alb = np.clip(base_c * (0.90 + 0.14 * knit[..., None] + 0.06 * n1[..., None]), 0.0, 1.0)
    bc = np.clip(alb * 255.0, 0, 255).astype(np.uint8)
    nrm = _normal_from_height(0.5 + 0.14 * knit + 0.05 * n1, strength=3.0)
    ao = np.clip(0.92 + 0.08 * knit, 0.78, 1.0)
    rough = np.clip(0.54 - 0.06 * knit + 0.04 * n1, 0.42, 0.66)
    orm = np.stack([
        np.clip(ao * 255.0, 0, 255),
        np.clip(rough * 255.0, 0, 255),
        np.zeros((size, size), dtype=np.uint8),
    ], axis=-1).astype(np.uint8)
    return make_pbr_material("hero_swimwear_charcoal", bc, nrm, orm, double_sided=True)


def _get_subsurf_body_surface(body):
    """Subdivides body.v/body.f once with exact Catmull-Clark Subsurf-1 and returns smooth (V, N, F) in engine space."""
    bm = bmesh.new()
    bverts = [bm.verts.new(to_bl(p)) for p in body.v]
    bm.verts.ensure_lookup_table()
    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        try:
            bm.faces.new((bverts[i0], bverts[i1], bverts[i2]))
        except ValueError:
            pass
    mesh = bpy.data.meshes.new("_tmp_subsurf_body")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("_tmp_subsurf_body", mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    sub = obj.modifiers.new("Subsurf", "SUBSURF")
    sub.levels = 1
    sub.render_levels = 1
    sub.boundary_smooth = "PRESERVE_CORNERS"
    tri = obj.modifiers.new("Triangulate", "TRIANGULATE")
    tri.quad_method = "BEAUTY"
    bpy.ops.object.modifier_apply(modifier=sub.name)
    bpy.ops.object.modifier_apply(modifier=tri.name)
    obj.data.polygons.foreach_set("use_smooth", [True] * len(obj.data.polygons))
    obj.data.update()

    nv = len(obj.data.vertices)
    v_bl = np.empty(nv * 3, dtype=np.float32)
    obj.data.vertices.foreach_get("co", v_bl)
    v_bl = v_bl.reshape(nv, 3)
    V = np.stack([v_bl[:, 0], v_bl[:, 2], -v_bl[:, 1]], axis=-1).astype(np.float32)

    nf = len(obj.data.polygons)
    F = np.empty(nf * 3, dtype=np.int32)
    obj.data.polygons.foreach_get("vertices", F)
    F = F.reshape(nf, 3)

    # Smooth area-weighted normals in engine space
    e1 = V[F[:, 1]] - V[F[:, 0]]
    e2 = V[F[:, 2]] - V[F[:, 0]]
    fn = np.cross(e1, e2)
    N = np.zeros_like(V)
    np.add.at(N, F[:, 0], fn)
    np.add.at(N, F[:, 1], fn)
    np.add.at(N, F[:, 2], fn)
    N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-6)

    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(mesh, do_unlink=True)
    return V, N, F


def _extract_iso_garment(name, V, N, F, sdf, mat, arm_obj, body, lift=0.0022, rim_boost=0.0010, extra_lift=None, solidify=0.0014):
    """Exact Marching-Triangles iso-contour extraction (sdf <= 0) directly on the smooth Subsurf-1 body surface.
    Produces 100% skin-hugging tailored garments with razor-smooth curved borders, ZERO gaps, ZERO floating straps,
    ZERO underboob/crotch artifacts, and 100% inherited animation skin weights!
    """
    s0, s1, s2 = sdf[F[:, 0]], sdf[F[:, 1]], sdf[F[:, 2]]
    inside_cnt = (s0 <= 0.0).astype(np.int32) + (s1 <= 0.0).astype(np.int32) + (s2 <= 0.0).astype(np.int32)
    active_idx = np.where(inside_cnt > 0)[0]
    if len(active_idx) == 0:
        return None

    def displace(p, n, sv, ex):
        n_u = n / max(float(np.linalg.norm(n)), 1e-6)
        hem = rim_boost * math.exp(-((sv / 0.0042) ** 2))
        return p + n_u * (lift + hem + ex)

    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    v_cache = {}

    def get_orig_v(vi):
        bv = v_cache.get(vi)
        if bv is None:
            ex = float(extra_lift[vi]) if extra_lift is not None else 0.0
            p = displace(V[vi], N[vi], float(sdf[vi]), ex)
            bv = bm.verts.new(to_bl(p))
            v_cache[vi] = bv
        return bv

    def interp_v(ia, ib):
        key = (min(ia, ib), max(ia, ib))
        bv = v_cache.get(key)
        if bv is None:
            sa, sb = float(sdf[ia]), float(sdf[ib])
            t = -sa / (sb - sa) if abs(sb - sa) > 1e-8 else 0.5
            t = max(0.0, min(1.0, t))
            p_raw = V[ia] * (1.0 - t) + V[ib] * t
            n_raw = N[ia] * (1.0 - t) + N[ib] * t
            ex = ((float(extra_lift[ia]) * (1.0 - t) + float(extra_lift[ib]) * t)
                  if extra_lift is not None else 0.0)
            p = displace(p_raw, n_raw, 0.0, ex)
            bv = bm.verts.new(to_bl(p))
            v_cache[key] = bv
        return bv

    def emit_tri(va, vb, vc):
        if va == vb or vb == vc or vc == va:
            return
        try:
            f = bm.faces.new((va, vb, vc))
            for lp in f.loops:
                co = lp.vert.co
                lp[uv_layer].uv = (float(co.x * 4.5 + co.y * 2.5), float(co.z * 4.5))
        except ValueError:
            pass

    for ti in active_idx:
        tri = [int(F[ti, 0]), int(F[ti, 1]), int(F[ti, 2])]
        ss = [float(sdf[tri[0]]), float(sdf[tri[1]]), float(sdf[tri[2]])]
        ins = [i for i in range(3) if ss[i] <= 0.0]
        if len(ins) == 3:
            emit_tri(get_orig_v(tri[0]), get_orig_v(tri[1]), get_orig_v(tri[2]))
        elif len(ins) == 1:
            k = ins[0]
            a, b, c = tri[k], tri[(k + 1) % 3], tri[(k + 2) % 3]
            emit_tri(get_orig_v(a), interp_v(a, b), interp_v(a, c))
        else:
            out_k = [i for i in range(3) if ss[i] > 0.0][0]
            a, b, c = tri[(out_k + 1) % 3], tri[(out_k + 2) % 3], tri[out_k]
            vab = get_orig_v(a)
            vbb = get_orig_v(b)
            vac = interp_v(a, c)
            vbc = interp_v(b, c)
            emit_tri(vab, vbb, vbc)
            emit_tri(vab, vbc, vac)

    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bm.normal_update()
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()

    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    if solidify > 0.0:
        sol = obj.modifiers.new("Solidify", "SOLIDIFY")
        sol.thickness = float(solidify)
        sol.offset = 1.0
        sol.use_rim = True
    finalize_mesh_modifiers(obj)
    assign_weights_from_body(obj, body, smooth_k=5)
    parent_to_armature(obj, arm_obj)
    return obj


def build_concept_athletic_underwear(body, mats, arm_obj, female=True):
    """Exact conformal tailored swimwear/briefs matching docs/concept/schuetze_body_slots.png top half."""
    swim_mat = _make_tailored_swimwear_material(512)
    V, N, F = _get_subsurf_body_surface(body)
    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    ax = np.abs(x)

    pelvis_j = body.joint("pelvis")
    neck_j = body.joint("neck")
    sh_l = body.joint("upperarm_l")
    p_lift = float(getattr(body, "pelvis_y_lift", 0.0))
    nk_drop = float(getattr(body, "neck_y_drop", 0.0))
    pelvis_y = float(pelvis_j[1]) + p_lift
    pelvis_z = float(pelvis_j[2])
    neck_y = float(neck_j[1]) - nk_drop * 0.45
    neck_z = float(neck_j[2])
    sh_x = abs(float(sh_l[0]))

    if female:
        # 1. Measure exact sculpted bust apex & exact inframammary crease directly on V/N!
        torso_z = float(np.median(z[(y > pelvis_y + 0.08) & (y < neck_y - 0.12) & (ax < 0.12)]))
        bust_m = (y > pelvis_y + 0.12) & (y < neck_y - 0.08) & (ax > 0.025) & (ax < 0.120) & (z > torso_z + 0.04)
        if bust_m.any():
            bi_max = int(np.argmax(z[bust_m]))
            apex_p = V[bust_m][bi_max]
            bx, by, bz = abs(float(apex_p[0])), float(apex_p[1]), float(apex_p[2])
        else:
            bx, by, bz = 0.068, float(body.joint("chest")[1]) + 0.12 + p_lift * 0.45, torso_z + 0.11

        # Exact underside of breast crease (lowest downward-facing breast vertex minus 5mm -> ZERO underboob!)
        under_m = (np.abs(ax - bx) < 0.026) & (y > by - 0.090) & (y < by - 0.014) & (z > torso_z + 0.025) & (N[:, 1] < -0.22)
        y_crease = float(y[under_m].min()) - 0.005 if under_m.any() else (by - 0.062)

        # --- Female Piece 1: Sleek Rounded-Triangle Halter Bikini Top (matching schuetze_body_slots.png top-right!) ---
        # Uses 3D cylindrical chest azimuth (theta) for the outer cup sweep so the cup wraps organically
        # around the rounded side of the breast right into the horizontal back band (ZERO boxy side wall, ZERO pinholes!).
        apex_x = bx - 0.003
        apex_y = by + 0.052
        in_x, in_y = 0.008, y_crease + 0.004

        # Softly curved inner cleavage edge framing lush centered cleavage
        v_in_x, v_in_y = apex_x - in_x, apex_y - in_y
        l_in = math.hypot(v_in_x, v_in_y)
        t_in = np.clip((y - in_y) / max(v_in_y, 1e-4), 0.0, 1.0)
        in_bow = 0.0055 * np.sin(t_in * math.pi)
        d_in = (-v_in_y * (ax - in_x) + v_in_x * (y - in_y)) / max(l_in, 1e-5) - in_bow

        # 3D cylindrical azimuth outer cup sweep from cup peak smoothly around the outer breast into back band
        chest_cz = torso_z - 0.025
        theta = np.arctan2(ax, z - chest_cz)
        theta_apex = math.atan2(apex_x + 0.008, max(bz - chest_cz, 0.04))
        theta_band = 1.62  # ~93 deg: sweeps cleanly past side midline into the horizontal back band
        y_band_c = y_crease + 0.008
        u_cup = np.clip((apex_y - y) / max(apex_y - y_band_c, 1e-4), 0.0, 1.0)
        theta_allow = theta_apex + (theta_band - theta_apex) * (u_cup ** 0.72)
        d_out = (theta - theta_allow) * 0.115
        d_top_cup = y - (apex_y + 0.006)

        # Curved U-shaped bottom edge hugging snugly right along the round inframammary crease!
        y_bot_cup = y_crease - 0.002 + 0.008 * np.clip(((ax - bx) / 0.056) ** 2, 0.0, 1.3)
        d_bot = y_bot_cup - y
        d_arm = ax - (sh_x - 0.018)
        sdf_cups = np.maximum.reduce([d_in, d_out, d_top_cup, d_bot, d_arm])

        # Sleek 1.5 cm under-bust & horizontal back band
        sdf_band = np.maximum(
            np.abs(y - y_band_c) - 0.0078,
            ax - (sh_x - 0.022),
        )

        # Crisp flat skin-hugging 9.5 mm halter neck straps rising cleanly from the rounded cup peaks -> around neck!
        y_wrap = neck_y - 0.004
        t_st = np.clip((y - (apex_y - 0.014)) / max(y_wrap - (apex_y - 0.014), 1e-4), 0.0, 1.0)
        strap_x = apex_x * (1.0 - t_st) + 0.038 * t_st
        sdf_strap_front = np.maximum.reduce([
            np.abs(ax - strap_x) - 0.0052,
            (apex_y - 0.016) - y,
            y - (y_wrap + 0.008),
            (torso_z - 0.025) - z,
        ])
        sdf_strap_neck = np.maximum.reduce([
            np.abs(y - y_wrap) - 0.0050,
            z - (neck_z + 0.036),
            ax - 0.058,
        ])
        strap_ex = 0.0009 * smoothstep_np(0.004, -0.002, np.minimum(sdf_strap_front, sdf_strap_neck))

        sdf_top = np.minimum.reduce([sdf_cups, sdf_band, sdf_strap_front, sdf_strap_neck])
        _extract_iso_garment("Female_AthleticTop", V, N, F, sdf_top, swim_mat, arm_obj, body,
                             lift=0.0028, rim_boost=0.0010, extra_lift=strap_ex, solidify=0.0014)

        # --- Female Piece 2: High-Cut Sleek V-Front & Cheeky V-Back Bikini Bottom (matches schuetze_body_slots.png!) ---
        crotch_m = (ax < 0.010) & (y > pelvis_y - 0.18) & (y < pelvis_y - 0.04)
        crotch_y = max(float(y[crotch_m].min()), pelvis_y - 0.150) if crotch_m.any() else (pelvis_y - 0.142)
        hip_band_m = (np.abs(y - (pelvis_y - 0.01)) < 0.045) & (ax < 0.26)
        hip_w = float(ax[hip_band_m].max()) if hip_band_m.any() else 0.165

        az = np.arctan2(x, z - pelvis_z)
        ca = np.cos(az)
        sa = np.abs(np.sin(az))

        # Crisp V-shaped front waistline dipping cleanly at center front & riding high onto iliac hip bones!
        y_top_front = (pelvis_y - 0.038) + 0.088 * (sa ** 0.90)
        y_top_back = (pelvis_y - 0.010) + 0.060 * (sa ** 0.92)
        w_back_az = smoothstep_np(0.18, -0.18, ca)
        y_top_b = y_top_front * (1.0 - w_back_az) + y_top_back * w_back_az
        d_top_b = y - y_top_b

        y_leg_base = crotch_y + 0.012
        u_leg = np.clip((y - y_leg_base) / max((pelvis_y + 0.048) - y_leg_base, 1e-4), 0.0, 1.0)
        is_back_s = smoothstep_np(pelvis_z + 0.02, pelvis_z - 0.04, z)
        # Sleek narrow V-front triangle & cheeky high-cut V-back — cleanly clears inner thighs!
        half_w_front = 0.020 + (hip_w + 0.010 - 0.020) * (u_leg ** 1.45)
        half_w_back = 0.019 + (hip_w + 0.010 - 0.019) * (u_leg ** 2.15)
        allowed_ax = half_w_front * (1.0 - is_back_s) + half_w_back * is_back_s
        # Pinch tightly to 1.8cm at the very crotch seam so zero black slivers creep onto inner thighs!
        allowed_ax = np.where(y < y_leg_base, np.minimum(allowed_ax, 0.018), allowed_ax)
        d_leg_x = ax - allowed_ax
        d_crotch_lo = (crotch_y - 0.008) - y
        # Thin sleek 1.15cm high-hip side straps
        sdf_side_strap = np.maximum.reduce([np.abs(y - (y_top_b - 0.0062)) - 0.0060, (pelvis_y - 0.03) - y, ax - 0.25])
        sdf_core = np.maximum.reduce([d_top_b, d_leg_x, d_crotch_lo, ax - 0.25])
        sdf_briefs = np.minimum(sdf_core, np.maximum(sdf_side_strap, d_top_b))

        cleft_ex = 0.0038 * np.exp(-((ax / 0.022) ** 2)) * is_back_s * smoothstep_np(crotch_y - 0.01, pelvis_y + 0.02, y)
        _extract_iso_garment("Female_AthleticBriefs", V, N, F, sdf_briefs, swim_mat, arm_obj, body,
                             lift=0.0026, rim_boost=0.0010, extra_lift=cleft_ex, solidify=0.0013)
    else:
        # --- Male Single-Piece Seamless Tailored Compression Boxer-Briefs (strictly bounded ax < 0.26 -> ZERO hand gloves!) ---
        az = np.arctan2(x, z - pelvis_z)
        front_f = np.clip(np.cos(az), 0.0, 1.0)
        y_top_m = pelvis_y + 0.024 - 0.014 * (front_f ** 1.3)
        y_bot_m = pelvis_y - 0.148
        sdf_trunks = np.maximum.reduce([y - y_top_m, y_bot_m - y, ax - 0.26])
        wb_mask = smoothstep_np(0.026, 0.018, y_top_m - y) * smoothstep_np(-0.002, 0.002, y_top_m - y)
        wb_ex = 0.0014 * wb_mask
        _extract_iso_garment("Male_AthleticTrunks", V, N, F, sdf_trunks, swim_mat, arm_obj, body,
                             lift=0.0026, rim_boost=0.0009, extra_lift=wb_ex, solidify=0.0015)


# ---------------------------------------------------------------------------- Smooth Sculpted Hair Volumes & Strands

def _skull_ray_point(head_v, head_c, dx, dy, dz, lift=0.008):
    """Samples the smooth outer radius of the sculpted head along unit ray (dx, dy, dz) from head_c."""
    d = np.array([dx, dy, dz], dtype=np.float32)
    d /= max(float(np.linalg.norm(d)), 1e-6)
    rel = head_v - head_c[None, :]
    r_all = np.linalg.norm(rel, axis=1)
    dirs = rel / np.maximum(r_all[:, None], 1e-6)
    dots = dirs @ d
    top = np.argpartition(dots, -10)[-10:]
    w = np.exp(-((1.0 - np.clip(dots[top], -1.0, 1.0)) / 0.035)) + 1e-6
    r = float(np.sum(r_all[top] * w) / np.sum(w))
    return (head_c + d * (r + lift)).astype(np.float32), d


def _smooth_head_sample(lm, body, pt_eng, lift=0.0038, k=14):
    """Gaussian-weighted k-NN surface projection directly onto the sculpted attractive head mesh."""
    tree = lm.get("head_tree", body.tree)
    verts = lm.get("head_v", body.v)
    nrms = lm.get("head_n", body.n)
    dists, idxs = tree.query(np.asarray(pt_eng, dtype=np.float32), k=k)
    sigma = max(float(dists[0]) + 0.010, 0.012)
    w = np.exp(-((dists / sigma) ** 2))
    w /= max(float(np.sum(w)), 1e-8)
    p = np.sum(verts[idxs] * w[:, None], axis=0)
    n = np.sum(nrms[idxs] * w[:, None], axis=0)
    n /= max(float(np.linalg.norm(n)), 1e-6)
    return (p + n * lift).astype(np.float32), n.astype(np.float32)


def _build_smooth_sculpted_hair_dome(name, body, lm, mats, arm_obj, female=True, thick_top=0.016, nape_drop=0.068, wave_amp=0.0035):
    """Builds a smooth Subsurf-1 sculpted quad hair volume directly on the new sculpted head's skull!"""
    if "head_v" in lm:
        hv = lm["head_v"]
        head_c = lm["head_c"].astype(np.float32)
    else:
        h_idx = body.bone_idx["head"]
        hv = body.v[np.where(body.j_idx == h_idx, body.j_w, 0.0).sum(axis=1) > 0.35]
        ey = lm["eye_y"]
        cz = 0.5 * (float(hv[:, 2].min()) + float(hv[:, 2].max())) - 0.005
        head_c = np.array([0.0, ey + 0.012, cz], dtype=np.float32)

    # Polar grid: u wraps 360 deg around head (0=back, 0.5=front); v runs from clean curved hairline (0) to crown apex (1)!
    def dome_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi  # 0 = front (+Z), +/-pi = back (-Z)
        sa, ca = math.sin(az), math.cos(az)
        front_w = max(0.0, ca)
        temple_dip = -0.32 * math.exp(-(((abs(az) - 1.32) / 0.50) ** 2))
        back_dip = -0.54 * (max(0.0, -ca) ** 1.1) - (nape_drop * 4.0) * (max(0.0, -ca) ** 1.4)
        widow = -0.05 * math.exp(-((az / 0.25) ** 2)) if not female else -0.03 * math.exp(-(((az - 0.28) / 0.35) ** 2))
        phi0 = (0.31 if female else 0.35) * (front_w ** 0.85) + temple_dip + back_dip + widow
        phi1 = math.pi * 0.495
        phi = phi0 + (phi1 - phi0) * v
        cp, sp = math.cos(phi), math.sin(phi)
        dx, dy, dz = cp * sa, sp, cp * ca
        # Smooth organic volume thickness: tapers flush to +0.8mm right at hairline (v=0) over first 38% (ZERO bowl-cut shelf!)
        taper = math.sin(min(1.0, v / 0.38) * math.pi * 0.5)
        crest = thick_top * (0.42 + 0.58 * (v ** 0.72)) * (0.65 + 0.35 * max(0.0, ca))
        clump = wave_amp * (0.5 + 0.5 * math.sin(az * 7.0 + v * 2.2)) * taper * (1.0 - 0.5 * v)
        lift = 0.0008 + (crest + clump) * taper
        return _skull_ray_point(hv, head_c, dx, dy, dz, lift=lift)

    bm = build_uv_grid_bmesh(dome_fn, 36, 16, u_closed=True, uv_scale=(3.0, 1.4))
    create_mesh_object(name, bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head", subsurf=1)
    return head_c, hv


def _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.011, th_max=0.0026, hug_until=0.68, lift=0.0038, segs=12):
    """Sweeps a silky tapered bang strand that emerges paper-flat from the hairline (ZERO protruding root horns!)."""
    pts = []
    n_c = len(ctrl)
    for i, c in enumerate(ctrl):
        t = i / max(1, n_c - 1)
        p = np.asarray(c, dtype=np.float32)
        if t <= hug_until:
            p, _ = _smooth_head_sample(lm, body, p, lift=lift * (0.55 + 0.45 * (t / max(hug_until, 1e-4))), k=14)
        pts.append(tuple(p))
    add_hair_ribbon_to_bm(
        bm,
        pts,
        lambda t, w=w_max: w * math.sin(min(1.0, t / 0.28) * math.pi * 0.5) * (1.0 - 0.88 * (t ** 2.1)),
        lambda t, th=th_max: max(0.0005, th * math.sin(min(1.0, t / 0.30) * math.pi * 0.5) * (1.0 - 0.72 * (t ** 1.9))),
        segs=segs,
    )


def _build_3d_sculpted_beard(prefix, body, lm, mats, arm_obj, full=True):
    """Smooth Subsurf-1 quad sculpted 3D beard tapering flush onto the sculpted attractive male head!"""
    my, mz = lm["mouth_y"], lm["mouth_z"]
    cz_h = float(lm["head_c"][2]) if "head_c" in lm else float(body.joint("head")[2])
    jaw_c = np.array([0.0, my - 0.015, cz_h + 0.010], dtype=np.float32)

    def beard_fn(u, v):
        az = (2.0 * u - 1.0) * (1.42 if full else 1.36)
        sa, ca = math.sin(az), math.cos(az)
        mouth_dip = -0.0075 * math.exp(-((az / 0.34) ** 2))
        side_rise = (0.032 if full else 0.024) * (1.0 - math.exp(-((abs(az) / 0.85) ** 2.2)))
        y_top = my - 0.005 + mouth_dip + side_rise
        y_bot = my - (0.056 if full else 0.046) + 0.024 * (abs(az) ** 1.5)
        y = y_top + (y_bot - y_top) * v
        probe = np.array([jaw_c[0] + 0.095 * sa, y, jaw_c[2] + 0.095 * ca], dtype=np.float32)
        edge_v = math.sin(min(1.0, v / 0.28) * math.pi * 0.5) * math.sin(min(1.0, (1.0 - v) / 0.20) * math.pi * 0.5)
        edge_u = math.sin(min(1.0, u / 0.16) * math.pi * 0.5) * math.sin(min(1.0, (1.0 - u) / 0.16) * math.pi * 0.5)
        chin_full = 1.0 + (0.48 if full else 0.20) * math.exp(-((az / 0.48) ** 2))
        lift = 0.0005 + (0.0048 if full else 0.0022) * edge_v * edge_u * chin_full
        return _smooth_head_sample(lm, body, probe, lift=lift, k=12)

    create_mesh_object(prefix + "_Beard", build_uv_grid_bmesh(beard_fn, 30, 10, False, (2.2, 1.0)),
                       mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head", subsurf=1)

    stache_bm = bmesh.new()
    ctrl_raw = [
        (-0.030, my - 0.009, mz - 0.012),
        (-0.022, my + 0.004, mz - 0.003),
        (-0.011, my + 0.0092, mz + 0.002),
        (0.000, my + 0.0090, mz + 0.003),
        (0.011, my + 0.0092, mz + 0.002),
        (0.022, my + 0.004, mz - 0.003),
        (0.030, my - 0.009, mz - 0.012),
    ]
    ctrl = [tuple(_smooth_head_sample(lm, body, c, lift=0.0026 if full else 0.0018, k=12)[0]) for c in ctrl_raw]
    sw = 0.0056 if full else 0.0040
    st = 0.0028 if full else 0.0018
    add_hair_ribbon_to_bm(stache_bm, ctrl, lambda t, w=sw: w * (0.42 + 0.68 * math.sin(math.pi * t)),
                          lambda t, h=st: h * (0.65 + 0.35 * math.sin(math.pi * t)), segs=16)
    create_mesh_object(prefix + "_Mustache", stache_bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")


def build_hair_variation(style, body, lm, mats, arm_obj):
    """Builds one of 6 sleek, organic Option 1 hairstyles fitted directly onto the sculpted attractive head!"""
    ey, ez = lm["eye_y"], lm["eye_z"]
    fz = ez + 0.008
    bm = bmesh.new()

    if style == "female_ponytail":
        head_c, hv = _build_smooth_sculpted_hair_dome("HairFPonytail_Crown", body, lm, mats, arm_obj, female=True, thick_top=0.013, nape_drop=0.058, wave_amp=0.0025)
        crown_y = float(hv[:, 1].max())
        cz = float(head_c[2])
        tie_y = crown_y - 0.052
        tie_z = cz - 0.088

        forehead_bangs = [
            [(0.022, ey + 0.060, fz - 0.010), (0.000, ey + 0.044, fz + 0.002), (-0.028, ey + 0.028, fz + 0.002), (-0.056, ey + 0.002, fz - 0.014)],
            [(0.018, ey + 0.062, fz - 0.008), (-0.012, ey + 0.045, fz + 0.003), (-0.042, ey + 0.026, fz - 0.004), (-0.060, ey - 0.016, fz - 0.022)],
            [(0.026, ey + 0.058, fz - 0.012), (0.008, ey + 0.038, fz + 0.004), (-0.016, ey + 0.025, fz + 0.004), (-0.044, ey + 0.012, fz - 0.006)],
            [(0.026, ey + 0.058, fz - 0.012), (0.044, ey + 0.038, fz - 0.002), (0.058, ey + 0.012, fz - 0.014), (0.060, ey - 0.022, fz - 0.026)],
        ]
        for ctrl in forehead_bangs:
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0115, th_max=0.0024, hug_until=0.95, lift=0.0034, segs=12)

        wisps = [
            [(-0.058, ey + 0.024, fz - 0.022), (-0.062, ey - 0.018, fz - 0.018), (-0.052, ey - 0.064, fz - 0.012), (-0.044, ey - 0.104, fz - 0.004)],
            [(0.058, ey + 0.024, fz - 0.022), (0.062, ey - 0.018, fz - 0.018), (0.052, ey - 0.064, fz - 0.012), (0.044, ey - 0.104, fz - 0.004)],
            [(-0.062, ey + 0.012, fz - 0.034), (-0.065, ey - 0.030, fz - 0.028), (-0.056, ey - 0.080, fz - 0.020), (-0.048, ey - 0.122, fz - 0.010)],
            [(0.062, ey + 0.012, fz - 0.034), (0.065, ey - 0.030, fz - 0.028), (0.056, ey - 0.080, fz - 0.020), (0.048, ey - 0.122, fz - 0.010)],
        ]
        for ctrl in wisps:
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0072, th_max=0.0022, hug_until=0.35, lift=0.0032, segs=12)

        for i in range(26):
            layer = 0 if i < 11 else 1
            k_in = i if layer == 0 else i - 11
            cnt = 11 if layer == 0 else 15
            ang = 2.0 * math.pi * (k_in + 0.35 * layer) / cnt
            sx = (0.024 if layer == 0 else 0.042) * math.cos(ang)
            sz = (0.018 if layer == 0 else 0.030) * math.sin(ang)
            l_sc = 0.90 + 0.22 * math.sin(ang * 2.0 + layer)
            wave = 0.016 * math.sin(ang * 1.5 + 0.6)
            ctrl = [
                (sx * 0.18, tie_y, tie_z + sz * 0.16),
                (sx * 0.72, tie_y + 0.016 * (1.0 - 0.4 * layer), tie_z - 0.046 + sz * 0.45),
                (sx * 1.15 + wave, tie_y - 0.115 * l_sc, tie_z - 0.088 + sz * 0.75),
                (sx * 0.92 - wave * 0.7, tie_y - 0.255 * l_sc, tie_z - 0.072 + sz * 0.62),
                (sx * 0.42 + wave * 0.8, tie_y - 0.395 * l_sc, tie_z - 0.050 + sz * 0.32),
            ]
            wb = 0.0165 if layer == 0 else 0.0135
            add_hair_ribbon_to_bm(bm, ctrl, lambda t, w=wb: w * (0.42 + 0.88 * math.sin(math.pi * min(1.0, t * 0.88))) * (1.0 - 0.88 * (t ** 2.1)),
                                  lambda t: 0.0052 * (0.60 + 0.55 * math.sin(math.pi * t)) * (1.0 - 0.75 * (t ** 1.9)), segs=14)

        ring_pts = [(0.021 * math.cos(2.0 * math.pi * k / 18), tie_y + 0.002 + 0.021 * math.sin(2.0 * math.pi * k / 18), tie_z - 0.010) for k in range(18)]
        add_trim_curve("HairFPonytail_Tie", ring_pts, 0.0058, mats["antique_gold"], arm_obj, body, rigid_bone="head", closed=True)
        obj = create_mesh_object("HairFPonytail_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")

    elif style == "female_waves":
        head_c, hv = _build_smooth_sculpted_hair_dome("HairFWaves_Crown", body, lm, mats, arm_obj, female=True, thick_top=0.015, nape_drop=0.070, wave_amp=0.0032)
        crown_y = float(hv[:, 1].max())
        cz = float(head_c[2])
        for k in range(34):
            az = (2.0 * k / 34.0 - 1.0) * math.pi
            if abs(az) < 0.72:
                continue
            sa, ca = math.sin(az), math.cos(az)
            rx_h = 0.076 + 0.008 * abs(sa)
            rz_h = 0.084
            length = 0.27 + 0.07 * max(0.0, -ca) + 0.025 * math.sin(k * 2.1)
            wave = 0.012 * math.sin(k * 1.7)
            ctrl = [
                (rx_h * 0.65 * sa, crown_y - 0.012, cz + rz_h * 0.65 * ca),
                (rx_h * 1.02 * sa, ey + 0.012, cz + rz_h * 1.02 * ca),
                ((rx_h * 1.14 + wave) * sa, ey - length * 0.44, cz + (rz_h * 1.04 - 0.014) * ca),
                ((rx_h * 1.20 - wave) * sa, ey - length * 0.78, cz + (rz_h * 1.08 + 0.010 * max(0.0, ca)) * ca),
                ((rx_h * 1.08 + wave * 0.6) * sa, ey - length, cz + (rz_h * 0.98 + 0.016 * max(0.0, ca)) * ca),
            ]
            add_hair_ribbon_to_bm(bm, ctrl, lambda t: 0.0155 * (0.45 + 0.80 * math.sin(math.pi * min(1.0, t * 0.9))) * (1.0 - 0.85 * (t ** 2.2)),
                                  lambda t: 0.0046 * (1.0 - 0.68 * (t ** 1.9)), segs=14)
        for sx in (-1.0, 1.0):
            ctrl = [(sx * 0.010, ey + 0.060, fz - 0.010), (sx * 0.036, ey + 0.038, fz + 0.000), (sx * 0.064, ey + 0.004, fz - 0.014), (sx * 0.066, ey - 0.088, fz - 0.006)]
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0110, th_max=0.0024, hug_until=0.65, lift=0.0034, segs=12)
        obj = create_mesh_object("HairFWaves_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")

    elif style == "female_twin_braids":
        head_c, hv = _build_smooth_sculpted_hair_dome("HairFTwinBraids_Crown", body, lm, mats, arm_obj, female=True, thick_top=0.014, nape_drop=0.068, wave_amp=0.0028)
        crown_y = float(hv[:, 1].max())
        cz = float(head_c[2])
        for sx in (-1.0, 1.0):
            for phase in (0.0, 2.094, 4.188):
                ctrl = []
                for k in range(11):
                    t = k / 10.0
                    bx = sx * (0.064 + 0.020 * math.sin(math.pi * t) - 0.008 * t)
                    by = (ey + 0.010) - 0.29 * t
                    bz = (cz - 0.022) + 0.125 * (t ** 0.85)
                    ang = t * 5.0 * math.pi + phase
                    ctrl.append((bx + 0.0065 * math.cos(ang), by, bz + 0.0065 * math.sin(ang)))
                add_hair_ribbon_to_bm(bm, ctrl, lambda t: 0.010 * (1.0 - 0.55 * (t ** 2.0)), lambda t: 0.0052 * (1.0 - 0.55 * t), segs=16)
            ctrl_b = [(sx * 0.010, ey + 0.060, fz - 0.010), (sx * 0.036, ey + 0.038, fz + 0.000), (sx * 0.060, ey + 0.004, fz - 0.014), (sx * 0.054, ey - 0.064, fz - 0.008)]
            _add_surface_hugging_bang(bm, lm, body, ctrl_b, w_max=0.0105, th_max=0.0024, hug_until=0.65, lift=0.0034, segs=12)
            ring = [(sx * 0.060 + 0.012 * math.cos(2.0 * math.pi * k / 14), ey - 0.24, cz + 0.088 + 0.012 * math.sin(2.0 * math.pi * k / 14)) for k in range(14)]
            add_trim_curve(f"HairFTwinBraids_Clasp_{sx:+.0f}", ring, 0.0038, mats["antique_gold"], arm_obj, body, closed=True)
        for k in range(16):
            az = math.pi + (-0.95 + 1.90 * k / 15.0)
            sa, ca = math.sin(az), math.cos(az)
            ctrl = [(0.052 * sa, crown_y - 0.014, cz + 0.062 * ca), (0.078 * sa, ey - 0.02, cz + 0.090 * ca), (0.086 * sa, ey - 0.16, cz + 0.096 * ca), (0.074 * sa, ey - 0.28, cz + 0.086 * ca)]
            add_hair_ribbon_to_bm(bm, ctrl, lambda t: 0.016 * (0.50 + 0.80 * math.sin(math.pi * t)) * (1.0 - 0.82 * (t ** 2.0)), lambda t: 0.0050, segs=12)
        obj = create_mesh_object("HairFTwinBraids_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")

    elif style == "male_hero_swept":
        head_c, hv = _build_smooth_sculpted_hair_dome("HairMHeroSwept_Crown", body, lm, mats, arm_obj, female=False, thick_top=0.020, nape_drop=0.064, wave_amp=0.0046)
        cz = float(head_c[2])
        front_locks = [
            [(0.020, ey + 0.060, fz - 0.012), (-0.002, ey + 0.044, fz + 0.002), (-0.026, ey + 0.032, fz + 0.002), (-0.050, ey + 0.020, fz - 0.010)],
            [(0.002, ey + 0.062, fz - 0.010), (-0.020, ey + 0.045, fz + 0.002), (-0.044, ey + 0.030, fz - 0.006), (-0.064, ey + 0.008, fz - 0.022)],
            [(0.026, ey + 0.058, fz - 0.014), (0.046, ey + 0.040, fz - 0.004), (0.062, ey + 0.018, fz - 0.016), (0.068, ey - 0.004, fz - 0.028)],
        ]
        for ctrl in front_locks:
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0115, th_max=0.0026, hug_until=0.95, lift=0.0038, segs=12)
        side_locks = [
            [(-0.056, ey + 0.046, fz - 0.024), (-0.072, ey + 0.036, cz + 0.016), (-0.074, ey + 0.012, cz - 0.042), (-0.058, ey - 0.042, cz - 0.088)],
            [(0.056, ey + 0.046, fz - 0.024), (0.072, ey + 0.036, cz + 0.016), (0.074, ey + 0.012, cz - 0.042), (0.058, ey - 0.042, cz - 0.088)],
            [(-0.068, ey + 0.016, fz - 0.030), (-0.076, ey - 0.004, cz - 0.016), (-0.070, ey - 0.036, cz - 0.064), (-0.052, ey - 0.066, cz - 0.088)],
            [(0.068, ey + 0.016, fz - 0.030), (0.076, ey - 0.004, cz - 0.016), (0.070, ey - 0.036, cz - 0.064), (0.052, ey - 0.066, cz - 0.088)],
        ]
        for ctrl in side_locks:
            add_hair_ribbon_to_bm(bm, ctrl, lambda t: 0.0130 * (0.34 + 0.78 * math.sin(math.pi * t)) * (1.0 - 0.84 * (t ** 2.1)),
                                  lambda t: 0.0036 * (0.50 + 0.60 * math.sin(math.pi * t)) * (1.0 - 0.65 * (t ** 1.9)), segs=12)
        obj = create_mesh_object("HairMHeroSwept_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")
        _build_3d_sculpted_beard("HairMHeroSwept", body, lm, mats, arm_obj, full=True)

    elif style == "male_paladin_crop":
        head_c, hv = _build_smooth_sculpted_hair_dome("HairMPaladinCrop_Crown", body, lm, mats, arm_obj, female=False, thick_top=0.012, nape_drop=0.046, wave_amp=0.0024)
        for sx in (-1.0, 1.0):
            ctrl = [(sx * 0.060, ey + 0.036, fz - 0.024), (sx * 0.072, ey + 0.016, fz - 0.036), (sx * 0.070, ey - 0.012, fz - 0.044)]
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0090, th_max=0.0020, hug_until=0.95, lift=0.0032, segs=8)
        obj = create_mesh_object("HairMPaladinCrop_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")
        _build_3d_sculpted_beard("HairMPaladinCrop", body, lm, mats, arm_obj, full=False)

    else:  # male_long_mane
        head_c, hv = _build_smooth_sculpted_hair_dome("HairMLongMane_Crown", body, lm, mats, arm_obj, female=False, thick_top=0.020, nape_drop=0.072, wave_amp=0.0040)
        crown_y = float(hv[:, 1].max())
        cz = float(head_c[2])
        for k in range(20):
            u = -1.0 + 2.0 * k / 19.0
            sx = 0.072 * u
            sway = 0.014 * math.sin(k * 1.6)
            ctrl = [
                (sx * 0.65, crown_y - 0.005, cz + 0.015 - 0.020 * (u * u)),
                (sx * 1.02 + sway, ey + 0.016, cz - 0.036 + 0.020 * (u * u)),
                (sx * 1.10 - sway, ey - 0.065, cz - 0.088 + 0.028 * (u * u)),
                (sx * 1.02 + sway, ey - 0.165, cz - 0.094 + 0.030 * (u * u)),
                (sx * 0.86 - sway, ey - 0.250, cz - 0.084 + 0.024 * (u * u)),
            ]
            add_hair_ribbon_to_bm(bm, ctrl, lambda t: 0.0165 * (0.50 + 0.72 * math.sin(math.pi * t)) * (1.0 - 0.82 * (t ** 2.1)), lambda t: 0.0052, segs=14)
        for sx in (-1.0, 1.0):
            ctrl = [(sx * 0.024, ey + 0.058, fz - 0.012), (sx * 0.058, ey + 0.028, fz - 0.004), (sx * 0.074, ey - 0.026, fz - 0.014), (sx * 0.068, ey - 0.104, fz - 0.010)]
            _add_surface_hugging_bang(bm, lm, body, ctrl, w_max=0.0105, th_max=0.0024, hug_until=0.62, lift=0.0036, segs=12)
        obj = create_mesh_object("HairMLongMane_Strands", bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")
        _build_3d_sculpted_beard("HairMLongMane", body, lm, mats, arm_obj, full=True)

    head_vg = obj.vertex_groups["head"]
    chest_vg = obj.vertex_groups["chest"]
    for v in obj.data.vertices:
        py = v.co.z
        if py < ey - 0.10:
            w_ch = sstep_f(ey - 0.10, ey - 0.34, py) * 0.78
            head_vg.add([v.index], 1.0 - w_ch, "REPLACE")
            chest_vg.add([v.index], w_ch, "REPLACE")
    return obj


def build_all():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    out_dir = os.path.join(root, "assets", "models", "heroes_deep")
    mhb_path = os.path.join(root, "assets", "human", "makehuman.mhb")

    only = None
    if "--only" in sys.argv:
        i = sys.argv.index("--only")
        if i + 1 < len(sys.argv):
            only = sys.argv[i + 1].strip().lower()
    hair_only = "--hair-only" in sys.argv
    bodies_only = "--bodies-only" in sys.argv

    for sex_tag, female, ref_name, styles in (
        ("female", True, "body_schuetze_f.obj", ("female_ponytail", "female_waves", "female_twin_braids")),
        ("male", False, "body_schuetze_m.obj", ("male_hero_swept", "male_paladin_crop", "male_long_mane")),
    ):
        if only and sex_tag != only:
            continue
        ref_obj = os.path.join(root, "build", "outfit_reference", ref_name)

        if not hair_only:
            # 1. Build & export standalone sexy headless body (pure MakeHuman artist body morphs + real 2048px muscle relief!)
            clear_scene()
            body_only = RefBody(ref_obj)
            arm_bo = create_armature(body_only)
            sculpt_standalone_sexy_body(body_only, ref_obj, mhb_path, female=female, heavy=False)
            cut_y = float(body_only.joint("neck")[1]) + (0.020 if female else 0.018) - float(getattr(body_only, "neck_y_drop", 0.0)) * 0.62
            mats_bo = build_hero_material_library(size=1024)
            body_mat_bo = bake_sexy_body_material(body_only, root, female=female, size=1024)
            build_standalone_headless_body_object(f"HeroBodyOnly_{sex_tag}", body_only, cut_y, body_mat_bo, arm_bo)
            build_concept_athletic_underwear(body_only, mats_bo, arm_bo, female=female)
            save_and_export_hero(os.path.join(out_dir, f"body_only_{sex_tag}.blend"), os.path.join(out_dir, f"body_only_{sex_tag}.glb"))

            # 2. Build & export standalone attractive morphed head (aligned directly to the sexy body's neck!)
            clear_scene()
            body_ref = RefBody(ref_obj)
            arm_head = create_armature(body_ref)
            sculpt_standalone_sexy_body(body_ref, ref_obj, mhb_path, female=female, heavy=False)
            head_lm = sculpt_standalone_attractive_head(body_ref, mhb_path, female=female)
            mats_head = build_hero_material_library(size=1024)
            head_mat_standalone = bake_dedicated_head_material(body_ref, head_lm, female=female, size=1024)
            build_standalone_head_object(f"HeroHead_{sex_tag}", body_ref, head_lm, head_mat_standalone, arm_head)
            build_morphed_eyes_and_lashes(body_ref, head_lm, mats_head, arm_head, prefix=f"HeroHead_{sex_tag}", female=female)
            save_and_export_hero(os.path.join(out_dir, f"head_{sex_tag}.blend"), os.path.join(out_dir, f"head_{sex_tag}.glb"))

            # 3. Seamlessly weld the standalone attractive head onto the standalone sexy body (0.000mm neck weld!)
            clear_scene()
            body = RefBody(ref_obj)
            arm_obj = create_armature(body)
            sculpt_standalone_sexy_body(body, ref_obj, mhb_path, female=female, heavy=False)
            head_lm = sculpt_standalone_attractive_head(body, mhb_path, female=female)

            mats = build_hero_material_library(size=1024)
            body_mat = bake_sexy_body_material(body, root, female=female, size=1024)
            head_mat = bake_dedicated_head_material(body, head_lm, female=female, size=1024)
            build_grafted_body_with_head_mesh(f"HeroBase_{sex_tag}", body, head_lm, body_mat, head_mat, arm_obj)
            build_morphed_eyes_and_lashes(body, head_lm, mats, arm_obj, prefix=f"HeroHead_{sex_tag}", female=female)
            build_concept_athletic_underwear(body, mats, arm_obj, female=female)
            save_and_export_hero(os.path.join(out_dir, f"body_{sex_tag}.blend"), os.path.join(out_dir, f"body_{sex_tag}.glb"))

        if bodies_only:
            continue

        # 4. Fit all 3 AAA feathered hair-card hairstyles directly onto the assembled sexy body + attractive head!
        for style in styles:
            clear_scene()
            body_h = RefBody(ref_obj)
            arm_h = create_armature(body_h)
            sculpt_standalone_sexy_body(body_h, ref_obj, mhb_path, female=female, heavy=False)
            head_lm_h = sculpt_standalone_attractive_head(body_h, mhb_path, female=female)
            mats_h = build_hero_material_library(size=1024)
            build_aaa_hair_variation(style, body_h, head_lm_h, mats_h, arm_h)
            save_and_export_hero(os.path.join(out_dir, f"hair_{style}.blend"), os.path.join(out_dir, f"hair_{style}.glb"))


if __name__ == "__main__":
    build_all()

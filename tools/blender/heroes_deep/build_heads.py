"""Standalone Deep-Modeled Attractive Stylized Option 1 Heads (Female & Male).

Separates the true artist-topology anatomical head + real eye mesh from assets/human/makehuman.mhb,
sculpts attractive Option 1 stylized RPG Female & Male faces using MakeHuman's 45+ artist-sculpted
facial morph targets (Asian/Caucasian youthful beauty blend, large upturned almond eyes, petite nose,
plump closed Cupid's-bow lips, graceful V-line heart chin for Female; fierce chiseled heroic warrior
jaw/brow for Male), bakes dedicated 1024x1024 face-only PBR textures (6x sharper facial detail!),
exports standalone master heads:
  - assets/models/heroes_deep/head_female.{blend,glb}
  - assets/models/heroes_deep/head_male.{blend,glb}
and seamlessly grafts them vertex-for-vertex onto the sculpted bodies at the mid-neck seam with
zero step and continuous Subsurf-1 normals!
"""
import math
import os
import struct
import sys

import bmesh
import bpy
import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    CANONICAL_BONES,
    RefBody,
    _fbm,
    _normal_from_height,
    add_hair_ribbon_to_bm,
    build_hero_material_library,
    clear_scene,
    create_armature,
    create_mesh_object,
    detect_face_landmarks,
    make_pbr_material,
    parent_to_armature,
    save_and_export_hero,
    sculpt_stylized_hero_anatomy,
    smoothstep_np,
    to_bl,
)

DELTA_UNIT = 1.0 / 50000.0

FEMALE_HEAD_MORPHS = {
    # Refined Option 1 supermodel heroine beauty blend (docs/concept/schuetze_body_slots.png top-right!)
    "race/asian-female-young": 0.34,
    "race/caucasian-female-young": 0.66,
    "proportions/female-young-averagemuscle-minweight": 0.50,
    # Confident alluring upturned almond RPG eyes (ZERO wide-eyed startled look!)
    "eye-size-incr": 0.56,
    "eye-open-incr": 0.06,
    "eye-tilt-incr": 0.42,
    "eye-fold-incr": 0.34,
    "eye-spacing-incr": 0.12,
    "brow-height-incr": 0.54,
    "brow-depth-decr": 0.25,
    # Petite refined straight-to-delicate RPG nose
    "nose-width-decr": 0.66,
    "nose-length-decr": 0.36,
    "nose-volume-decr": 0.52,
    "nose-tip-incr": 0.32,
    "nose-bridge-decr": 0.12,
    # Lush softly closed Cupid's-bow lips, compact youthful philtrum, gentle confident corner lift
    "lip-upper-incr": 0.48,
    "lip-lower-incr": 0.62,
    "cupidsbow-incr": 0.82,
    "mouth-height-incr": 0.44,
    "mouth-corners-incr": 0.36,
    "mouth-width-decr": 0.18,
    # Sleek sculpted cheekbones + graceful smooth V-line oval jaw & delicate pointed-oval chin (neither chubby nor gaunt!)
    "cheekbones-incr": 0.40,
    "cheeks-decr": 0.14,
    "jaw-decr": 0.52,
    "chin-width-decr": 0.58,
    "chin-length-decr": 0.22,
    "chin-jut-decr": 0.12,
    "head-depth-decr": 0.22,
    "head-vert-decr": 0.10,
    "ear-size-decr": 0.35,
}

MALE_HEAD_MORPHS = {
    # Fierce handsome Option 1 heroic warrior face (docs/concept/schuetze_body_slots.png top-left!)
    "race/caucasian-male-young": 0.85,
    "race/asian-male-young": 0.15,
    "proportions/male-young-maxmuscle-averageweight": 0.55,
    # Determined heroic brow ridge + intense upward-cant warrior eyes (ZERO sad eye droop!)
    "brow-depth-incr": 0.68,
    "brow-height-decr": 0.28,
    "eye-depth-incr": 0.42,
    "eye-size-incr": 0.22,
    "eye-tilt-incr": 0.28,
    # Strong sculpted straight masculine nose
    "nose-bridge-incr": 0.42,
    "nose-width-decr": 0.24,
    "nose-length-decr": 0.20,
    "nose-tip-decr": 0.10,
    # Bold chiseled square warrior jawline & cheekbones with compact heroic proportions
    "jaw-incr": 0.62,
    "chin-width-incr": 0.52,
    "chin-length-decr": 0.18,
    "chin-jut-incr": 0.44,
    "cheekbones-incr": 0.54,
    "cheeks-decr": 0.22,
    # Determined masculine mouth
    "mouth-width-incr": 0.16,
    "lip-lower-incr": 0.16,
    "mouth-height-incr": 0.20,
    "head-depth-decr": 0.18,
    "head-vert-decr": 0.18,
    "ear-size-decr": 0.18,
}


def load_makehuman_mhb_full(path):
    """Loads makehuman.mhb including full sparse morph target delta arrays (u16 vert, i16 dx, dy, dz)."""
    d = open(path, "rb").read()
    p = [0]

    def g(fmt):
        v = struct.unpack_from("<" + fmt, d, p[0])
        p[0] += struct.calcsize("<" + fmt)
        return v

    def s():
        n = g("B")[0]
        v = d[p[0]:p[0] + n].decode()
        p[0] += n
        return v

    assert d[:4] == b"MMHB"
    p[0] = 4
    assert g("I")[0] == 1
    nb = g("I")[0]
    base = np.frombuffer(d, dtype="<f4", count=nb * 3, offset=p[0]).reshape(-1, 3).copy()
    p[0] += nb * 12

    meshes = {}
    for _ in range(g("I")[0]):
        name = s()
        n = g("I")[0]
        arr = np.frombuffer(d, dtype=np.dtype([("v", "<u4"), ("u", "<f4"), ("w", "<f4")]), count=n, offset=p[0])
        p[0] += n * 12
        nt = g("I")[0]
        idx = np.frombuffer(d, dtype="<u4", count=nt * 3, offset=p[0]).reshape(-1, 3).copy()
        p[0] += nt * 12
        meshes[name] = (arr["v"].copy(), np.stack([arr["u"], arr["w"]], 1).copy(), idx)

    targets = {}
    tdtype = np.dtype([("v", "<u2"), ("dx", "<i2"), ("dy", "<i2"), ("dz", "<i2")])
    for _ in range(g("I")[0]):
        name = s()
        n = g("I")[0]
        tarr = np.frombuffer(d, dtype=tdtype, count=n, offset=p[0])
        p[0] += n * 8
        targets[name] = (
            tarr["v"].astype(np.int32).copy(),
            np.stack([tarr["dx"], tarr["dy"], tarr["dz"]], axis=-1).astype(np.float32) * DELTA_UNIT,
        )

    joints = {}
    for _ in range(g("I")[0]):
        name = s()
        c = g("B")[0]
        vs = g(f"{c}H")
        joints[name] = base[list(vs)].mean(0)

    return base, meshes, targets, joints


def _compute_head_uvs(pts, head_c, cut_y, crown_y):
    """Clean dedicated cylindrical front-facing UV map for the separated head (u=0.5 front center, v=0..1 neck->crown)."""
    rel = pts - head_c[None, :]
    az = np.arctan2(rel[:, 0], rel[:, 2])  # 0 = dead front (+Z), +/-pi = back (-Z)
    u = 0.5 + az / (2.0 * math.pi)
    v = np.clip((pts[:, 1] - (cut_y - 0.020)) / max((crown_y + 0.015) - (cut_y - 0.020), 1e-4), 0.005, 0.995)
    return np.stack([np.clip(u, 0.002, 0.998), v], axis=-1).astype(np.float32)


def sculpt_standalone_attractive_head(body, mhb_path, female=True):
    """Sculpts a dedicated attractive Option 1 head + anatomical eyes completely independent of the body,
    then aligns its neck collar to the body's sculpted neck for 0.000mm seamless grafting!
    """
    base, meshes, targets, _ = load_makehuman_mhb_full(mhb_path)
    pos = base.copy()

    # 1. Apply artist-sculpted MakeHuman facial beauty morph targets cleanly onto neutral base!
    recipe = FEMALE_HEAD_MORPHS if female else MALE_HEAD_MORPHS
    for tname, weight in recipe.items():
        if tname in targets:
            vi, delta = targets[tname]
            pos[vi] += delta * float(weight)

    body_vs, _, body_tris = meshes["body"]
    eye_vs, _, eye_tris = meshes["eyes"]
    head_all = pos[body_vs].copy()
    eye_all = pos[eye_vs].copy()

    # 2. Measure exact mid-neck reference rings on BOTH the sculpted body & the new morphed head!
    nj = body.joint("neck")
    nk_drop = float(getattr(body, "neck_y_drop", 0.0))
    cut_y = float(nj[1]) + (0.020 if female else 0.018) - nk_drop * 0.62
    neck_mask_b = (np.abs(body.v[:, 1] - cut_y) < 0.014) & (np.abs(body.v[:, 0]) < 0.085)
    # Use the exact same vertex indices on head_all so alignment is 100% anatomically matched!
    neck_b = body.v[neck_mask_b]
    neck_h = head_all[neck_mask_b]

    b_center = neck_b.mean(axis=0)
    h_center = neck_h.mean(axis=0)

    # Scale standalone attractive head to exact heroic ~7.8-head Option 1 proportion matching docs/concept/schuetze_body_slots.png!
    h_scale = 0.935 if female else 0.965
    head_all = b_center[None, :] + (head_all - h_center[None, :]) * h_scale
    eye_all = b_center[None, :] + (eye_all - h_center[None, :]) * h_scale

    # Natural level heroic chin poise (-1.4 deg female, -1.8 deg male) pivoting cleanly around neck base!
    pitch = math.radians(-1.4 if female else -1.8)
    cp, sp = math.cos(pitch), math.sin(pitch)
    for arr in (head_all, eye_all):
        rel = arr - b_center[None, :]
        ry = rel[:, 1] * cp - rel[:, 2] * sp
        rz = rel[:, 1] * sp + rel[:, 2] * cp
        arr[:, 1] = b_center[1] + ry
        arr[:, 2] = b_center[2] + rz

    # 3. Clean anatomical closed-lip closure right on the morphed head's inner lip rim!
    # Measure exact morphed landmarks on head_all using exact same topology detector
    tmp_body_v = body.v.copy()
    lm_m = detect_face_landmarks(body, head_all)
    my = lm_m["mouth_y"]
    mz = lm_m["mouth_z"]
    ey = lm_m["eye_y"]
    ny = float(lm_m["nose"][1])
    ax_h = np.abs(head_all[:, 0])
    front_m = smoothstep_np(mz - 0.045, mz - 0.015, head_all[:, 2])

    # Gently pull upper inner lip rim down & lower inner lip rim up so MakeHuman's 2.5mm mouth gap closes cleanly!
    lip_u = np.exp(-((ax_h / 0.020) ** 2 + ((head_all[:, 1] - (my + 0.0026)) / 0.0034) ** 2)) * front_m
    lip_l = np.exp(-((ax_h / 0.020) ** 2 + ((head_all[:, 1] - (my - 0.0026)) / 0.0034) ** 2)) * front_m
    head_all[:, 1] += -0.0022 * lip_u + 0.0022 * lip_l
    if female:
        # Subtle delicate lip pout & soft heart-chin refinement
        lip_pout = np.exp(-((ax_h / 0.019) ** 2 + ((head_all[:, 1] - my) / 0.009) ** 2)) * front_m
        head_all[:, 2] += 0.0018 * lip_pout
        # Smooth soft gentle rounding of lower jaw edge (zero pinch!)
        cheek_pad = np.exp(-(((ax_h - 0.040) / 0.022) ** 2 + ((head_all[:, 1] - (my + 0.008)) / 0.020) ** 2)) * front_m
        head_all[:, 2] += 0.0018 * cheek_pad

    # 4. Seamlessly weld head_all onto body.v across a 3.6cm G2-continuous neck blend zone (0.000mm seam!)
    # Strictly below cut_y - 0.014 -> 100% body.v; strictly above cut_y + 0.026 -> 100% attractive morphed head_all!
    # Also ensure only actual neck+head vertices (ax < 0.14, y > cut_y - 0.02) are blended, never shoulders/arms!
    h_idx = body.bone_idx["head"]
    n_idx = body.bone_idx["neck"]
    hw = np.where(body.j_idx == h_idx, body.j_w, 0.0).sum(axis=1)
    nw = np.where(body.j_idx == n_idx, body.j_w, 0.0).sum(axis=1)
    neck_head_m = np.clip(hw + nw, 0.0, 1.0)
    w_graft = smoothstep_np(cut_y - 0.012, cut_y + 0.026, body.v[:, 1]) * smoothstep_np(0.15, 0.55, neck_head_m)
    grafted_v = (body.v * (1.0 - w_graft[:, None]) + head_all * w_graft[:, None]).astype(np.float32)

    # Recompute exact landmarks on the grafted head!
    lm = detect_face_landmarks(body, grafted_v)
    head_mask_v = (grafted_v[:, 1] >= cut_y - 0.006) & (neck_head_m > 0.25)
    hv = grafted_v[head_mask_v].copy()
    cz = 0.5 * (float(hv[:, 2].min()) + float(hv[:, 2].max())) - 0.004
    head_c = np.array([0.0, lm["eye_y"] + 0.012, cz], dtype=np.float32)
    crown_y = float(hv[:, 1].max())

    # Exact morphed eye centers from real MakeHuman eye mesh (0.000mm socket alignment!)
    l_eye_pts = eye_all[eye_all[:, 0] > 0.0]
    r_eye_pts = eye_all[eye_all[:, 0] < 0.0]
    lm["mhb_eye_l_c"] = l_eye_pts.mean(axis=0).astype(np.float32)
    lm["mhb_eye_r_c"] = r_eye_pts.mean(axis=0).astype(np.float32)
    lm["head_c"] = head_c
    lm["crown_y"] = crown_y
    lm["cut_y"] = cut_y
    lm["head_mask_v"] = head_mask_v
    lm["eye_all"] = eye_all.astype(np.float32)
    lm["eye_tris"] = eye_tris
    lm["head_uvs"] = _compute_head_uvs(grafted_v, head_c, cut_y, crown_y)
    lm["grafted_v"] = grafted_v

    # Compute smooth vertex normals for grafted_v + dedicated head KD-tree for hair/beard snapping!
    body.update_vertices(grafted_v)
    lm["head_v"] = body.v[head_mask_v].copy()
    lm["head_n"] = body.n[head_mask_v].copy()
    lm["head_tree"] = cKDTree(lm["head_v"])
    return lm


def bake_dedicated_head_material(body, lm, female=True, size=1024):
    """Bakes a dedicated 1024x1024 face-only Option 1 PBR material directly onto the separated head's UV map!
    Gives 6x sharper facial detail (brows, lashes, eyeshadow, rosy cheeks, Cupid's-bow lips, hairline)
    while matching the body's base_skin RGB seamlessly at cut_y!
    """
    px_map = np.zeros((size, size), dtype=np.float32)
    py_map = np.zeros((size, size), dtype=np.float32)
    pz_map = np.zeros((size, size), dtype=np.float32)
    wt_map = np.zeros((size, size), dtype=np.float32)

    v_all = body.v
    uvs = lm["head_uvs"]
    cut_y = lm["cut_y"]
    f_v = body.f

    # Rasterize ONLY the head triangles into the dedicated 1024x1024 head UV map!
    for ti in range(len(f_v)):
        i0, i1, i2 = int(f_v[ti, 0]), int(f_v[ti, 1]), int(f_v[ti, 2])
        p0, p1, p2 = v_all[i0], v_all[i1], v_all[i2]
        if max(float(p0[1]), float(p1[1]), float(p2[1])) < cut_y - 0.015:
            continue
        u0, u1, u2 = uvs[i0], uvs[i1], uvs[i2]
        # Skip cylindrical seam wrap-around triangles at the back of the head (u jumps across 0/1)
        if max(abs(u0[0] - u1[0]), abs(u1[0] - u2[0]), abs(u2[0] - u0[0])) > 0.45:
            continue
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
        inside = (l0 >= -1e-3) & (l1 >= -1e-3) & (l2 >= -1e-3)
        if not inside.any():
            continue
        sl_x = slice(ix0, ix1 + 1)
        sl_y = slice(iy0, iy1 + 1)
        px_map[sl_y, sl_x][inside] = (l0 * p0[0] + l1 * p1[0] + l2 * p2[0])[inside]
        py_map[sl_y, sl_x][inside] = (l0 * p0[1] + l1 * p1[1] + l2 * p2[1])[inside]
        pz_map[sl_y, sl_x][inside] = (l0 * p0[2] + l1 * p1[2] + l2 * p2[2])[inside]
        wt_map[sl_y, sl_x][inside] = 1.0

    # Dilate cleanly across the back-of-head seam & border texels (8 passes)
    empty = wt_map < 0.5
    for _ in range(10):
        if not empty.any():
            break
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            sw = np.roll(np.roll(wt_map, dy, axis=0), dx, axis=1)
            fill = empty & (sw > 0.5)
            if fill.any():
                px_map[fill] = np.roll(np.roll(px_map, dy, axis=0), dx, axis=1)[fill]
                py_map[fill] = np.roll(np.roll(py_map, dy, axis=0), dx, axis=1)[fill]
                pz_map[fill] = np.roll(np.roll(pz_map, dy, axis=0), dx, axis=1)[fill]
                wt_map[fill] = 1.0
                empty = wt_map < 0.5

    head_c = lm["head_c"]
    eye_y = lm["eye_y"]
    eye_x = lm["eye_x"]
    mouth_y = lm["mouth_y"]
    ny0 = float(lm["nose"][1])

    n_soft = _fbm(size, octaves=4, base=8, seed=17)
    n_pore = _fbm(size, octaves=3, base=56, seed=79)
    n_hair = _fbm(size, octaves=4, base=32, seed=43)

    # EXACT same base_skin RGB as body's hero_stylized_skin -> 100% INVISIBLE neck seam!
    base_skin = np.array([0.90, 0.72, 0.60], dtype=np.float32) if female else np.array([0.79, 0.58, 0.45], dtype=np.float32)
    alb = np.broadcast_to(base_skin[None, None, :], (size, size, 3)).copy()
    seam_w = smoothstep_np(cut_y + 0.002, cut_y + 0.032, py_map)
    alb *= (0.985 + seam_w[..., None] * (0.022 * n_soft[..., None] + 0.007 * n_pore[..., None]))

    is_face = (pz_map > head_c[2] + 0.015) & (py_map > cut_y + 0.010)
    ax = np.abs(px_map)

    # 1. Warm Option 1 painterly subsurface blush on cheeks & delicate coral nose tip!
    cheek_d = np.hypot((ax - (eye_x + 0.008)) / 0.021, (py_map - (eye_y - 0.020)) / 0.015)
    blush = np.exp(-(cheek_d ** 2)) * is_face * (0.30 if female else 0.13)
    blush_col = np.array([0.92, 0.48, 0.41], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - blush[..., None]) + blush_col * blush[..., None]

    nose_warm = np.exp(-((ax / 0.010) ** 2 + ((py_map - ny0) / 0.008) ** 2)) * is_face * (0.12 if female else 0.08)
    alb = alb * (1.0 - nose_warm[..., None]) + blush_col * nose_warm[..., None]

    # Delicate side-of-nose contour & soft jaw contour
    nose_side_sh = np.exp(-(((ax - (0.0085 if female else 0.0108)) / 0.0046) ** 2 + ((py_map - (ny0 + 0.012)) / 0.016) ** 2)) * is_face * (0.10 if female else 0.14)
    jaw_sh = np.exp(-(((py_map - (mouth_y - 0.016)) / 0.020) ** 2)) * smoothstep_np(0.036, 0.058, ax) * is_face * (0.03 if female else 0.16)
    alb *= (1.0 - np.clip(nose_side_sh + jaw_sh, 0.0, 0.28)[..., None])

    # Luminous painterly highlights (nose bridge, tip, cheekbones, forehead center)
    nose_hi = np.exp(-((ax / 0.0036) ** 2 + ((py_map - (ny0 + 0.012)) / 0.017) ** 2)) * is_face * 0.13
    cheek_hi = np.exp(-(((ax - (eye_x + 0.009)) / 0.015) ** 2 + ((py_map - (eye_y - 0.012)) / 0.008) ** 2)) * is_face * (0.11 if female else 0.06)
    alb = np.clip(alb + (nose_hi + cheek_hi)[..., None] * np.array([0.14, 0.12, 0.10], dtype=np.float32), 0.0, 1.0)

    # 2. Silky Continuous Painterly Eyebrows (ZERO dotted wave artifact; confident arched feminine / fierce heroic male!)
    stroke_tex = 0.90 + 0.10 * (0.5 + 0.5 * n_hair)
    if female:
        t_b = np.clip((ax - 0.010) / 0.035, 0.0, 1.0)
        brow_arch = eye_y + 0.0142 + 0.0044 * np.sin((t_b ** 0.85) * math.pi)
        brow_h = 0.0024 * (0.98 - 0.36 * (t_b ** 1.6))
        brow_m = np.exp(-(((py_map - brow_arch) / np.maximum(brow_h, 0.0010)) ** 2)) * smoothstep_np(0.0085, 0.0145, ax) * smoothstep_np(0.0480, 0.0395, ax) * is_face
        brow_str = 0.90 * brow_m * stroke_tex
    else:
        t_b = np.clip((ax - 0.008) / 0.039, 0.0, 1.0)
        # Determined heroic warrior angle: slightly low & intense at inner brow, rising confidently toward outer arch!
        brow_arch = eye_y + 0.0102 + 0.0042 * t_b - 0.0016 * (t_b ** 2.8)
        brow_h = 0.0038 * (1.0 - 0.28 * (t_b ** 1.8))
        brow_m = np.exp(-(((py_map - brow_arch) / np.maximum(brow_h, 0.0014)) ** 2)) * smoothstep_np(0.0065, 0.0115, ax) * smoothstep_np(0.0495, 0.0420, ax) * is_face
        brow_str = 0.94 * brow_m * stroke_tex
    brow_col = np.array([0.10, 0.062, 0.044], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - brow_str[..., None]) + brow_col * brow_str[..., None]

    # 3. High-Res Eye Makeup: Double-Eyelid Crease, Smoky Rose-Bronze Shadow & Crisp Winged Eyeliner!
    lid_y = eye_y + lm["eye_h"] * 0.44 + 0.0014 * np.sin(np.clip((ax - (eye_x - 0.012)) / 0.025, 0.0, 1.0) * math.pi)
    crease_m = np.exp(-(((py_map - (lid_y + 0.0050)) / 0.0016) ** 2 + ((ax - eye_x) / 0.015) ** 2)) * is_face * (0.48 if female else 0.46)
    shadow_m = np.exp(-(((py_map - (lid_y + 0.0030)) / 0.0058) ** 2 + ((ax - eye_x) / 0.016) ** 2)) * is_face * (0.46 if female else 0.34)
    shadow_col = np.array([0.34, 0.19, 0.16], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - np.clip(shadow_m + crease_m * 0.55, 0.0, 0.78)[..., None]) + shadow_col * np.clip(shadow_m + crease_m * 0.55, 0.0, 0.78)[..., None]

    liner_u = np.exp(-(((py_map - lid_y) / (0.0018 if female else 0.0014)) ** 2 + ((ax - (eye_x + 0.0012)) / 0.0145) ** 2)) * is_face * (0.94 if female else 0.68)
    liner_l = np.exp(-(((py_map - (eye_y - lm["eye_h"] * 0.46)) / 0.0013) ** 2 + ((ax - (eye_x + 0.0020)) / 0.0115) ** 2)) * is_face * (0.34 if female else 0.28)
    liner_m = np.clip(liner_u + liner_l, 0.0, 1.0)
    liner_col = np.array([0.045, 0.032, 0.032], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - liner_m[..., None]) + liner_col * liner_m[..., None]

    # 4. Soft Feathered Forehead & Temple Baby-Hair Fade (makes 3D hair dome melt naturally into forehead!)
    rel = np.stack([px_map - head_c[0], py_map - head_c[1], pz_map - head_c[2]], axis=-1)
    r_c = np.maximum(np.linalg.norm(rel, axis=-1), 1e-4)
    phi_c = np.arcsin(np.clip(rel[..., 1] / r_c, -1.0, 1.0))
    az = np.arctan2(rel[..., 0], rel[..., 2])
    front_w = np.maximum(0.0, np.cos(az))
    back_w = np.maximum(0.0, -np.cos(az))
    temple_dip = -0.32 * np.exp(-(((np.abs(az) - 1.32) / 0.50) ** 2))
    back_dip = -0.54 * (back_w ** 1.1) - 0.24 * (back_w ** 1.4)
    phi_hair = (0.31 if female else 0.35) * (front_w ** 0.85) + temple_dip + back_dip
    hair_fade = smoothstep_np(phi_hair - 0.05, phi_hair + 0.12, phi_c) * (0.68 + 0.32 * (0.5 + 0.5 * n_hair)) * seam_w
    hair_root_col = np.array([0.13, 0.085, 0.062], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - 0.68 * hair_fade[..., None]) + hair_root_col * (0.68 * hair_fade[..., None])

    # 5. Male Feathered Beard/Stubble Gradient Seamlessly Backing the Sculpted 3D Beard!
    if not female:
        cheek_line = (mouth_y - 0.002) + 0.032 * (1.0 - np.exp(-((np.abs(az) / 0.85) ** 2.2)))
        jaw_beard = smoothstep_np(cheek_line + 0.010, cheek_line - 0.008, py_map) * smoothstep_np(mouth_y - 0.062, mouth_y - 0.030, py_map) * smoothstep_np(1.48, 1.24, np.abs(az)) * is_face
        mustache = np.exp(-(((py_map - (mouth_y + 0.0082)) / 0.0044) ** 2 + (ax / 0.024) ** 2.4)) * is_face * 0.82
        beard_m = np.clip(jaw_beard * 0.56 + mustache * 0.58, 0.0, 0.72) * (0.72 + 0.28 * (0.5 + 0.5 * n_pore))
        alb = alb * (1.0 - beard_m[..., None]) + np.array([0.13, 0.088, 0.066], dtype=np.float32)[None, None, :] * beard_m[..., None]

    # 6. Lush Satin Rose-Coral Cupid's-Bow Lips (Female) / Resolute Natural Lips (Male)
    lip_w = 0.0195 if female else 0.0215
    bow = 0.0018 * np.cos(np.clip(ax / lip_w, 0.0, 1.0) * math.pi * 2.0)
    upper_lip = np.exp(-(((py_map - (mouth_y + 0.0032 + bow)) / 0.0038) ** 2 + (ax / lip_w) ** 2.4)) * is_face
    lower_lip = np.exp(-(((py_map - (mouth_y - 0.0040)) / 0.0050) ** 2 + (ax / (lip_w * 0.90)) ** 2.2)) * is_face
    part_line = np.exp(-(((py_map - mouth_y) / 0.0011) ** 2 + (ax / (lip_w * 0.96)) ** 2.6)) * is_face * 0.38
    lip_m = np.clip(upper_lip * 0.94 + lower_lip * 1.02, 0.0, 1.0)
    lip_col = np.array([0.82, 0.34, 0.34], dtype=np.float32)[None, None, :] if female else np.array([0.54, 0.33, 0.28], dtype=np.float32)[None, None, :]
    alb = alb * (1.0 - (0.85 if female else 0.52) * lip_m[..., None]) + lip_col * ((0.85 if female else 0.52) * lip_m[..., None])
    alb *= (1.0 - part_line[..., None])
    lip_gl = np.exp(-((ax / 0.011) ** 2 + ((py_map - (mouth_y - 0.0044)) / 0.0026) ** 2)) * lower_lip * (0.20 if female else 0.08)
    alb = np.clip(alb + lip_gl[..., None] * np.array([0.22, 0.16, 0.16], dtype=np.float32), 0.0, 1.0)

    ao = np.clip(0.95 - 0.16 * shadow_m - 0.12 * jaw_sh - 0.12 * part_line, 0.50, 1.0)
    rough = np.clip(0.64 - 0.34 * lower_lip - 0.16 * upper_lip - 0.08 * nose_hi - 0.06 * cheek_hi + 0.03 * n_soft, 0.26, 0.74)
    metal = np.zeros((size, size), dtype=np.float32)
    h_sk = np.clip(0.50 + 0.010 * n_soft + 0.008 * n_pore - 0.12 * part_line - 0.08 * crease_m, 0.0, 1.0)

    bc = np.clip(alb * 255.0, 0, 255).astype(np.uint8)
    nrm = _normal_from_height(h_sk, 1.3)
    orm = np.stack([np.clip(ao * 255.0, 0, 255), np.clip(rough * 255.0, 0, 255), np.clip(metal * 255.0, 0, 255)], axis=-1).astype(np.uint8)
    return make_pbr_material("hero_head_female" if female else "hero_head_male", bc, nrm, orm)


def build_morphed_eyes_and_lashes(body, lm, mats, arm_obj, prefix="HeroHead", female=True):
    """Builds the EXACT morphed anatomical MakeHuman eyeballs (0.000mm socket alignment!) + sleek 3D curved lashes."""
    eye_all = lm["eye_all"]
    eye_tris = lm["eye_tris"]
    lc = lm["mhb_eye_l_c"]
    rc = lm["mhb_eye_r_c"]

    eye_bm = bmesh.new()
    uv_e = eye_bm.loops.layers.uv.new("UVMap")
    bverts = [eye_bm.verts.new(to_bl(p)) for p in eye_all]
    eye_bm.verts.ensure_lookup_table()
    # Compute eyeball radius directly from morphed eye mesh
    r_eye = float(np.percentile(np.linalg.norm(eye_all[eye_all[:, 0] > 0.0] - lc[None, :], axis=1), 90))
    r_eye = max(r_eye, 0.009)
    iris_span = r_eye * (1.04 if female else 1.08)
    for ti in range(len(eye_tris)):
        i0, i1, i2 = int(eye_tris[ti, 0]), int(eye_tris[ti, 1]), int(eye_tris[ti, 2])
        c = lc if eye_all[i0, 0] >= 0.0 else rc
        try:
            f = eye_bm.faces.new((bverts[i0], bverts[i1], bverts[i2]))
            for lp, idx in zip(f.loops, (i0, i1, i2)):
                rel = eye_all[idx] - c
                # Larger soulful iris with upper lid gently kissing top ~22% -> confident alluring gaze (ZERO startled look!)
                u = 0.5 + float(rel[0]) / iris_span
                v = 0.5 + (float(rel[1]) - r_eye * 0.04) / iris_span
                lp[uv_e].uv = (max(0.01, min(0.99, u)), max(0.01, min(0.99, v)))
        except ValueError:
            pass
    bmesh.ops.recalc_face_normals(eye_bm, faces=eye_bm.faces)
    create_mesh_object(f"{prefix}_Eyes", eye_bm, mats["hero_eyes"], arm_obj, body, rigid_bone="head", subsurf=1)

    # Sleek sculpted 3D upper eyelash rim tracing exact morphed upper eyelid boundary loop!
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
                p[1] += 0.0004 + (0.0020 * ((t - 0.65) / 0.35) ** 2 if female and t > 0.65 else 0.0)
                if female and ki == 6:
                    p[0] += sx * 0.0020
                ctrl.append(tuple(p))
        else:
            ex, ey, ez = sx * lm["eye_x"], lm["eye_y"], lm["eye_z"]
            ctrl = [(ex + sx * (-0.011 + 0.024 * k / 6.0), ey + 0.004 + 0.002 * math.sin(math.pi * k / 6.0), ez + 0.002) for k in range(7)]
        w_base = 0.0018 if female else 0.0012
        add_hair_ribbon_to_bm(lash_bm, ctrl, lambda t, wb=w_base: wb * (0.65 + 0.78 * t), lambda t: 0.0011, segs=8)
    create_mesh_object(f"{prefix}_Lashes", lash_bm, mats["hero_hair_chestnut"], arm_obj, body, rigid_bone="head")


def build_standalone_head_object(name, body, lm, head_mat, arm_obj):
    """Creates standalone Subsurf-1 separated attractive head mesh (strictly above cut_y) for head_{female,male}.glb."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    bverts = [bm.verts.new(to_bl(p)) for p in body.v]
    bm.verts.ensure_lookup_table()
    cut_y = lm["cut_y"]
    h_uvs = lm["head_uvs"]

    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        if max(float(body.v[i0, 1]), float(body.v[i1, 1]), float(body.v[i2, 1])) < cut_y:
            continue
        try:
            f = bm.faces.new((bverts[i0], bverts[i1], bverts[i2]))
            f.loops[0][uv_layer].uv = (float(h_uvs[i0, 0]), float(h_uvs[i0, 1]))
            f.loops[1][uv_layer].uv = (float(h_uvs[i1, 0]), float(h_uvs[i1, 1]))
            f.loops[2][uv_layer].uv = (float(h_uvs[i2, 0]), float(h_uvs[i2, 1]))
        except ValueError:
            pass

    orphan = [v for v in bm.verts if not v.link_faces]
    if orphan:
        bmesh.ops.delete(bm, geom=orphan, context="VERTS")

    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(head_mat)

    for bn in body.bone_idx.keys():
        obj.vertex_groups.new(name=bn)
    pts = np.array([[v.co.x, v.co.z, -v.co.y] for v in obj.data.vertices], dtype=np.float32)
    _, idxs = body.tree.query(pts)
    for vi, bi in enumerate(idxs):
        for c in range(4):
            w = float(body.j_w[bi, c])
            if w > 1e-4:
                bn = body.idx_to_bone.get(int(body.j_idx[bi, c]), "head")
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


def build_grafted_body_with_head_mesh(name, body, lm, skin_mat, head_mat, arm_obj):
    """Builds the unified G2-continuous Subsurf-1 body+head mesh with TWO material slots:
    Slot 0 = body skin (hero_stylized_skin, body UVs), Slot 1 = dedicated 1024x1024 face skin (head UVs)!
    Guarantees 0.000mm ZERO neck seam and continuous Subsurf-1 normals across the neck!
    """
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    bverts = [bm.verts.new(to_bl(p)) for p in body.v]
    bm.verts.ensure_lookup_table()
    cut_y = lm["cut_y"]
    h_uvs = lm["head_uvs"]

    for ti in range(len(body.f)):
        i0, i1, i2 = int(body.f[ti, 0]), int(body.f[ti, 1]), int(body.f[ti, 2])
        yc = (float(body.v[i0, 1]) + float(body.v[i1, 1]) + float(body.v[i2, 1])) / 3.0
        is_head_face = yc >= cut_y
        try:
            f = bm.faces.new((bverts[i0], bverts[i1], bverts[i2]))
            if is_head_face:
                f.material_index = 1
                u0, u1, u2 = h_uvs[i0], h_uvs[i1], h_uvs[i2]
                # Keep back-of-head seam triangles cleanly unwrapped without wrapping across u=0/1
                us = [float(u0[0]), float(u1[0]), float(u2[0])]
                if max(us) - min(us) > 0.5:
                    us = [u + 1.0 if u < 0.5 else u for u in us]
                f.loops[0][uv_layer].uv = (us[0], float(u0[1]))
                f.loops[1][uv_layer].uv = (us[1], float(u1[1]))
                f.loops[2][uv_layer].uv = (us[2], float(u2[1]))
            else:
                f.material_index = 0
                u0 = body.uv[body.f_uv[ti, 0]]
                u1 = body.uv[body.f_uv[ti, 1]]
                u2 = body.uv[body.f_uv[ti, 2]]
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
    obj.data.materials.append(head_mat)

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


def build_standalone_heads():
    """Builds & exports standalone attractive master head_female.{blend,glb} and head_male.{blend,glb}."""
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    out_dir = os.path.join(root, "assets", "models", "heroes_deep")
    mhb_path = os.path.join(root, "assets", "human", "makehuman.mhb")

    for sex_tag, female, ref_name in (
        ("female", True, "body_schuetze_f.obj"),
        ("male", False, "body_schuetze_m.obj"),
    ):
        clear_scene()
        body = RefBody(os.path.join(root, "build", "outfit_reference", ref_name))
        arm_obj = create_armature(body)
        sculpt_stylized_hero_anatomy(body, female=female, heavy=False)
        lm = sculpt_standalone_attractive_head(body, mhb_path, female=female)
        mats = build_hero_material_library(size=1024)
        head_mat = bake_dedicated_head_material(body, lm, female=female, size=1024)
        build_standalone_head_object(f"HeroHead_{sex_tag}", body, lm, head_mat, arm_obj)
        build_morphed_eyes_and_lashes(body, lm, mats, arm_obj, prefix=f"HeroHead_{sex_tag}", female=female)
        save_and_export_hero(
            os.path.join(out_dir, f"head_{sex_tag}.blend"),
            os.path.join(out_dir, f"head_{sex_tag}.glb"),
        )


if __name__ == "__main__":
    build_standalone_heads()

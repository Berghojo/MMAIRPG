"""AAA Next-Gen Multi-Layered Feathered Alpha-Card Hair & Beard Grooming System (v2 Ultra-Fine).

Genuine AAA game hair-card grooming (1024x1024 4-column ultra-fine multi-strand alpha-masked
fiber atlas + cylindrical fiber normals + matte-silky Kajiya-Kay roughness + 90-130 arched
3D layered hair cards per style + seamless feathered layered male beards & mustaches).

Matched directly to docs/concept/schuetze_body_slots.png:
  Female: female_ponytail, female_waves, female_twin_braids
  Male:   male_hero_swept, male_paladin_crop, male_long_mane
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    _fbm,
    _normal_from_height,
    add_trim_curve,
    build_uv_grid_bmesh,
    create_mesh_object,
    make_pbr_material,
    smoothstep_np,
    sstep_f,
    to_bl,
)


def bake_aaa_hair_materials(size=1024):
    """Builds two dedicated AAA hair PBR materials:
    1. hero_hair_cards (alphaMode=MASK, doubleSided=True, GlbShadingModel::Hair):
       4-column 1024x1024 ultra-fine multi-strand fiber atlas (120-165 strands/column):
         Col 0 [0.00..0.25]: Dense sleek volume card (soft root -> rich silky body -> fine wispy tips)
         Col 1 [0.25..0.50]: Medium layered sculpted lock card (natural split strands & feathered tips)
         Col 2 [0.50..0.75]: Airy delicate feathered bangs / flyaway card (tapered root + feathery tips)
         Col 3 [0.75..1.00]: Ultra-fine tapered beard & mustache card (feathered cleanly both ends)
    2. hero_scalp_under (opaque ultra-matte dark scalp shadow tucked strictly behind the hairline).
    """
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)

    alpha = np.zeros((size, size), dtype=np.float32)
    height = np.zeros((size, size), dtype=np.float32)
    tone = np.zeros((size, size), dtype=np.float32)
    depth_ao = np.ones((size, size), dtype=np.float32) * 0.55

    # (col_idx, n_strands, base_w, wave_amp, root_fade, tip_min, tip_max, spread, seed)
    col_specs = [
        (0, 165, 0.0110, 0.006, 0.06, 0.72, 0.99, 0.45, 111),  # Ultra-fine dense silky volume
        (1, 130, 0.0098, 0.011, 0.10, 0.58, 0.99, 0.47, 222),  # Layered sculpted lock
        (2,  84, 0.0082, 0.015, 0.16, 0.46, 0.98, 0.48, 333),  # Delicate wispy bangs / flyaways
        (3, 135, 0.0085, 0.011, 0.24, 0.50, 0.96, 0.46, 444),  # Fine feathered beard / mustache
    ]

    for col_idx, n_strands, base_w, wave_amp, root_fade, tip_min, tip_max, spread, seed in col_specs:
        rng = np.random.default_rng(seed)
        x0_px = int(col_idx * size // 4)
        x1_px = int((col_idx + 1) * size // 4)
        cw = x1_px - x0_px
        u_loc = np.linspace(0.0, 1.0, cw, dtype=np.float32)[None, :]
        v_loc = np.linspace(0.0, 1.0, size, dtype=np.float32)[:, None]

        col_a = np.zeros((size, cw), dtype=np.float32)
        col_h = np.zeros((size, cw), dtype=np.float32)
        col_t = np.zeros((size, cw), dtype=np.float32)
        col_ao = np.full((size, cw), 0.48, dtype=np.float32)

        for si in range(n_strands):
            layer_f = si / max(1, n_strands - 1)
            u_center = float(np.clip(rng.normal(0.5, spread * 0.43), 0.07, 0.93))
            edge_dist = abs(u_center - 0.5) * 2.0

            v_start = float(rng.uniform(0.0, root_fade * (0.35 + 0.95 * edge_dist)))
            v_end = float(rng.uniform(tip_min, tip_max) - 0.16 * (edge_dist ** 1.5))
            v_end = max(v_start + 0.28, min(0.995, v_end))

            amp = float(rng.uniform(0.30, 1.10)) * wave_amp * (0.55 + 0.75 * edge_dist)
            freq = float(rng.uniform(1.1, 2.5)) * math.pi
            ph = float(rng.uniform(0.0, 2.0 * math.pi))
            taper_in = (0.5 - u_center) * (0.22 if col_idx < 2 else (0.14 if col_idx == 2 else 0.08))
            u_curve = u_center + taper_in * (v_loc ** 1.6) + amp * np.sin(v_loc * freq + ph) * (0.22 + 0.78 * v_loc)

            t_len = np.clip((v_loc - v_start) / max(v_end - v_start, 1e-4), 0.0, 1.0)
            root_env = smoothstep_np(0.0, max(0.08, root_fade * 0.85), t_len)
            tip_env = np.clip(1.0 - (t_len ** 2.3), 0.0, 1.0)
            w_s = base_w * float(rng.uniform(0.65, 1.35)) * (0.18 + 0.82 * tip_env) * (0.28 + 0.72 * root_env)

            du = np.abs(u_loc - u_curve)
            in_v = (v_loc >= v_start) & (v_loc <= v_end)
            profile = np.clip(1.0 - (du / np.maximum(w_s, 1e-4)) ** 2, 0.0, 1.0) * in_v.astype(np.float32)

            s_cov = smoothstep_np(0.04, 0.40, profile)
            s_cyl = np.sqrt(np.maximum(profile, 0.0))
            s_h = (0.22 + 0.78 * layer_f) * s_cyl
            s_tone = float(rng.uniform(0.18, 0.92)) * (0.55 + 0.45 * layer_f)
            s_ao = 0.44 + 0.56 * layer_f

            front = s_h > col_h * 0.88
            blend = s_cov * np.where(front, 1.0, 0.35)
            col_a = np.maximum(col_a, s_cov)
            col_h = np.where(front & (s_cov > 0.15), s_h, np.maximum(col_h, s_h * 0.85))
            col_t = col_t * (1.0 - blend) + s_tone * blend
            col_ao = col_ao * (1.0 - blend) + s_ao * blend

        edge_mask = smoothstep_np(0.01, 0.09, u_loc) * smoothstep_np(0.99, 0.91, u_loc)
        if col_idx == 0:
            root_fill = smoothstep_np(0.36, 0.03, v_loc) * smoothstep_np(0.0, 0.04, v_loc) * edge_mask * 0.94
            col_a = np.maximum(col_a, root_fill)
            col_h = np.maximum(col_h, root_fill * 0.36)
        elif col_idx == 1:
            root_fill = smoothstep_np(0.24, 0.04, v_loc) * smoothstep_np(0.0, 0.05, v_loc) * edge_mask * 0.80
            col_a = np.maximum(col_a, root_fill)
            col_h = np.maximum(col_h, root_fill * 0.30)

        # Smooth root feather on Col 2 & Col 3 so bangs/beards NEVER show blunt rectangular root bars!
        if col_idx == 2:
            col_a *= smoothstep_np(0.0, 0.11, v_loc)
        elif col_idx == 3:
            col_a *= smoothstep_np(0.0, 0.16, v_loc)

        col_a *= edge_mask
        alpha[:, x0_px:x1_px] = np.clip(col_a, 0.0, 1.0)
        height[:, x0_px:x1_px] = np.clip(col_h, 0.0, 1.0)
        tone[:, x0_px:x1_px] = np.clip(col_t, 0.0, 1.0)
        depth_ao[:, x0_px:x1_px] = np.clip(col_ao, 0.36, 1.0)

    # Rich dark espresso-brunette Option 1 palette with soft strand-by-strand silky tonal depth
    n_micro = _fbm(size, octaves=4, base=24, seed=88)
    root_dark = 0.65 + 0.35 * smoothstep_np(0.02, 0.38, yy)
    tip_warm = smoothstep_np(0.45, 0.96, yy) * 0.12

    c_deep = np.array([0.072, 0.043, 0.030], dtype=np.float32)[None, None, :]
    c_mid = np.array([0.165, 0.104, 0.070], dtype=np.float32)[None, None, :]
    c_hi = np.array([0.280, 0.182, 0.122], dtype=np.float32)[None, None, :]

    t_w = np.clip(tone + 0.05 * n_micro + tip_warm, 0.0, 1.0)[..., None]
    alb = np.where(t_w < 0.55,
                   c_deep + (c_mid - c_deep) * (t_w / 0.55),
                   c_mid + (c_hi - c_mid) * ((t_w - 0.55) / 0.45))
    alb = np.clip(alb * root_dark[..., None], 0.0, 1.0)

    bc_rgba = np.concatenate([
        np.clip(alb * 255.0, 0, 255).astype(np.uint8),
        np.clip(alpha * 255.0, 0, 255).astype(np.uint8)[..., None],
    ], axis=-1)

    nrm = _normal_from_height(height, strength=5.0)
    ao = np.clip(depth_ao * (0.76 + 0.24 * root_dark), 0.38, 1.0)
    rough = np.clip(0.74 - 0.12 * height - 0.04 * tone + 0.04 * n_micro, 0.56, 0.82)
    metal = np.zeros((size, size), dtype=np.float32)
    orm = np.stack([
        np.clip(ao * 255.0, 0, 255),
        np.clip(rough * 255.0, 0, 255),
        np.clip(metal * 255.0, 0, 255),
    ], axis=-1).astype(np.uint8)

    card_mat = make_pbr_material(
        "hero_hair_cards", bc_rgba, nrm, orm,
        double_sided=True, alpha_clip=True, alpha_threshold=0.30,
    )

    # Recessed ultra-matte dark scalp under-cap tucked strictly BEHIND the hairline (ZERO forehead band!)
    sc_s = 512
    sy, sx = np.mgrid[0:sc_s, 0:sc_s].astype(np.float32) / float(sc_s)
    n_sc = _fbm(sc_s, octaves=4, base=16, seed=31)
    str_sc = 0.5 + 0.5 * np.sin(sx * 200.0 * math.pi + 2.2 * n_sc)
    alb_sc = np.clip(
        np.array([0.068, 0.041, 0.028], dtype=np.float32)[None, None, :]
        + np.array([0.048, 0.030, 0.020], dtype=np.float32)[None, None, :] * str_sc[..., None],
        0.0, 1.0,
    )
    bc_sc = np.clip(alb_sc * 255.0, 0, 255).astype(np.uint8)
    nrm_sc = _normal_from_height(0.5 + 0.22 * str_sc, strength=2.8)
    orm_sc = np.stack([
        np.full((sc_s, sc_s), 155, dtype=np.uint8),
        np.full((sc_s, sc_s), 235, dtype=np.uint8),
        np.zeros((sc_s, sc_s), dtype=np.uint8),
    ], axis=-1)
    scalp_mat = make_pbr_material("hero_scalp_under", bc_sc, nrm_sc, orm_sc, double_sided=False)
    return card_mat, scalp_mat


def _smooth_head_sample(lm, body, pt_eng, lift=0.0020, k=14):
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


def _skull_ray_point(head_v, head_c, dx, dy, dz, lift=0.0010):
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


def _build_recessed_scalp_under(name, body, lm, scalp_mat, arm_obj, female=True, nape_drop=0.044):
    """Paper-thin matte dark scalp under-cap pulled cleanly HIGH behind the front hairline (ZERO forehead band!)."""
    hv = lm["head_v"]
    head_c = lm["head_c"].astype(np.float32)

    def scalp_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi  # 0 = front (+Z), +/-pi = back (-Z)
        sa, ca = math.sin(az), math.cos(az)
        front_w = max(0.0, ca)
        temple_dip = -0.18 * math.exp(-(((abs(az) - 1.38) / 0.44) ** 2))
        back_dip = -0.44 * (max(0.0, -ca) ** 1.15) - (nape_drop * 3.4) * (max(0.0, -ca) ** 1.4)
        # Keep front scalp edge HIGH (phi0 = 0.56) so ONLY clean skin shows under feathered bangs!
        phi0 = (0.54 if female else 0.58) * (front_w ** 0.78) + temple_dip + back_dip
        phi1 = math.pi * 0.495
        phi = phi0 + (phi1 - phi0) * v
        cp, sp = math.cos(phi), math.sin(phi)
        taper = math.sin(min(1.0, v / 0.35) * math.pi * 0.5)
        lift = 0.0003 + 0.0018 * taper
        return _skull_ray_point(hv, head_c, cp * sa, sp, cp * ca, lift=lift)

    bm = build_uv_grid_bmesh(scalp_fn, 32, 14, u_closed=True, uv_scale=(4.0, 2.0))
    create_mesh_object(name, bm, scalp_mat, arm_obj, body, rigid_bone="head", subsurf=1)
    return head_c, hv


def add_hair_card_to_bm(bm, ctrl_pts_eng, width_fn, arch_fn, atlas_col=0, head_c=None, segs=12, roll_rad=0.0, u_flip=False):
    """Appends a softly arched, volumetric 5-point-wide curved AAA alpha hair card into bm."""
    uv_layer = bm.loops.layers.uv.verify()
    pts = [np.asarray(p, dtype=np.float32) for p in ctrl_pts_eng]
    n = len(pts)

    def eval_catmull(t):
        s = t * (n - 1)
        i = min(n - 2, max(0, int(s)))
        u = s - i
        p0 = pts[max(0, i - 1)]
        p1 = pts[i]
        p2 = pts[min(n - 1, i + 1)]
        p3 = pts[min(n - 1, i + 2)]
        u2, u3 = u * u, u * u * u
        return 0.5 * ((2 * p1) + (-p0 + p2) * u + (2 * p0 - 5 * p1 + 4 * p2 - p3) * u2 + (-p0 + 3 * p1 - 3 * p2 + p3) * u3)

    xs = (-1.0, -0.5, 0.0, 0.5, 1.0)
    ys = (0.0, 0.68, 1.0, 0.68, 0.0)
    u0 = atlas_col * 0.25 + 0.005
    u1 = (atlas_col + 1) * 0.25 - 0.005
    if u_flip:
        u0, u1 = u1, u0
    u_coords = [u0 + (u1 - u0) * (j / 4.0) for j in range(5)]

    cr, sr = math.cos(roll_rad), math.sin(roll_rad)
    rings = []
    prev_out = None
    for k in range(segs + 1):
        t = k / segs
        p = eval_catmull(t)
        p_n = eval_catmull(min(1.0, t + 0.025))
        p_p = eval_catmull(max(0.0, t - 0.025))
        tang = p_n - p_p
        tang /= max(float(np.linalg.norm(tang)), 1e-6)

        if head_c is not None:
            raw_out = p - head_c
            raw_out = raw_out - tang * float(np.dot(raw_out, tang))
            n_ro = float(np.linalg.norm(raw_out))
            if n_ro > 1e-4:
                out = raw_out / n_ro
            else:
                out = prev_out if prev_out is not None else np.array([0.0, 0.0, 1.0], dtype=np.float32)
        else:
            ref = np.array([0.0, 0.0, 1.0], dtype=np.float32) if abs(tang[2]) < 0.85 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
            out = ref - tang * float(np.dot(ref, tang))
            out /= max(float(np.linalg.norm(out)), 1e-6)

        if prev_out is not None and float(np.dot(out, prev_out)) < 0.0:
            out = -out
        prev_out = out

        side = np.cross(tang, out)
        side /= max(float(np.linalg.norm(side)), 1e-6)
        out = np.cross(side, tang)
        out /= max(float(np.linalg.norm(out)), 1e-6)

        if abs(roll_rad) > 1e-4:
            side_r = side * cr + out * sr
            out_r = -side * sr + out * cr
            side, out = side_r, out_r

        w = float(width_fn(t))
        arch = float(arch_fn(t))
        ring = [bm.verts.new(to_bl(p + side * (xs[j] * w) + out * (ys[j] * arch))) for j in range(5)]
        rings.append((t, ring))

    for k in range(segs):
        t0, r0 = rings[k]
        t1, r1 = rings[k + 1]
        for j in range(4):
            try:
                f = bm.faces.new((r0[j], r0[j + 1], r1[j + 1], r1[j]))
                f.loops[0][uv_layer].uv = (u_coords[j], t0)
                f.loops[1][uv_layer].uv = (u_coords[j + 1], t0)
                f.loops[2][uv_layer].uv = (u_coords[j + 1], t1)
                f.loops[3][uv_layer].uv = (u_coords[j], t1)
            except ValueError:
                pass


def _add_surface_card(bm, lm, body, head_c, ctrl, width_fn, arch_fn, atlas_col=0,
                      hug_until=0.85, lift_start=0.0020, lift_end=0.0065, segs=12, roll_rad=0.0, u_flip=False):
    """Projects control points smoothly onto the sculpted head surface up to `hug_until`, then adds a curved hair card."""
    pts = []
    n_c = len(ctrl)
    for i, c in enumerate(ctrl):
        t = i / max(1, n_c - 1)
        p = np.asarray(c, dtype=np.float32)
        if t <= hug_until:
            lf = lift_start + (lift_end - lift_start) * (t / max(hug_until, 1e-4))
            p, _ = _smooth_head_sample(lm, body, p, lift=lf, k=14)
        pts.append(p)
    add_hair_card_to_bm(bm, pts, width_fn, arch_fn, atlas_col=atlas_col, head_c=head_c,
                        segs=segs, roll_rad=roll_rad, u_flip=u_flip)


def _build_aaa_feathered_beard(prefix, body, lm, card_mat, scalp_mat, arm_obj, full=True):
    """Builds a clean AAA multi-layered feathered hair-card beard & continuous mustache (ZERO hard cheek line!)."""
    my, mz = lm["mouth_y"], lm["mouth_z"]
    head_c = lm["head_c"].astype(np.float32)
    jaw_c = np.array([0.0, my - 0.012, float(head_c[2]) + 0.014], dtype=np.float32)

    # 1. Recessed matte beard under-shadow pulled 4mm INWARD from cheek edge so ONLY feathered cards define the border!
    def under_fn(u, v):
        az = (2.0 * u - 1.0) * (1.22 if full else 1.15)
        sa, ca = math.sin(az), math.cos(az)
        mouth_dip = -0.012 * math.exp(-((az / 0.32) ** 2))
        side_rise = (0.018 if full else 0.012) * (1.0 - math.exp(-((abs(az) / 0.85) ** 2.2)))
        y_top = my - 0.014 + mouth_dip + side_rise
        y_bot = my - (0.044 if full else 0.036) + 0.022 * (abs(az) ** 1.5)
        y = y_top + (y_bot - y_top) * v
        probe = np.array([jaw_c[0] + 0.092 * sa, y, jaw_c[2] + 0.092 * ca], dtype=np.float32)
        return _smooth_head_sample(lm, body, probe, lift=0.0005, k=12)

    create_mesh_object(prefix + "_BeardUnder", build_uv_grid_bmesh(under_fn, 22, 8, False, (2.0, 1.0)),
                       scalp_mat, arm_obj, body, rigid_bone="head", subsurf=1)

    # 2. 72 overlapping fine Col-3 facial hair cards following natural downward/chin beard flow!
    bm = bmesh.new()
    rng = np.random.default_rng(77 if full else 88)
    rows = [
        (24, 1.40, -0.005, 0.026 if full else 0.019, 0.0100, 0.0010, 0.0024),
        (26, 1.32, -0.017, 0.030 if full else 0.021, 0.0110, 0.0014, 0.0038 if full else 0.0024),
        (18, 0.90, -0.030, 0.030 if full else 0.020, 0.0108, 0.0018, 0.0048 if full else 0.0026),
    ]
    for ri, (n_c, az_max, y_off, flen, fw, lf0, lf1) in enumerate(rows):
        for k in range(n_c):
            u = k / max(1, n_c - 1)
            az = (2.0 * u - 1.0) * az_max + float(rng.uniform(-0.03, 0.03))
            if ri == 0 and abs(az) < 0.36:
                continue
            sa, ca = math.sin(az), math.cos(az)
            side_rise = (0.024 if full else 0.016) * (1.0 - math.exp(-((abs(az) / 0.80) ** 2.2)))
            mouth_dip = -0.009 * math.exp(-((az / 0.36) ** 2))
            y0 = my + y_off + side_rise + mouth_dip + float(rng.uniform(-0.002, 0.002))
            chin_boost = 1.0 + (0.28 if full else 0.12) * math.exp(-((az / 0.42) ** 2))
            L = flen * chin_boost * float(rng.uniform(0.88, 1.12))

            ctrl = []
            for j in range(4):
                tj = j / 3.0
                yj = y0 - L * tj
                r_j = 0.095 - 0.006 * tj
                probe = np.array([jaw_c[0] + r_j * sa, yj, jaw_c[2] + r_j * ca], dtype=np.float32)
                p_s, _ = _smooth_head_sample(lm, body, probe, lift=lf0 + (lf1 - lf0) * tj, k=12)
                if ri == 2 and tj > 0.65 and full:
                    p_s = p_s + np.array([0.0, -0.004 * (tj - 0.5), 0.002 * ca], dtype=np.float32)
                ctrl.append(p_s)

            add_hair_card_to_bm(
                bm, ctrl,
                lambda t, w=fw: w * (0.72 + 0.34 * math.sin(math.pi * t)),
                lambda t: 0.0016 * (0.6 + 0.4 * math.sin(math.pi * t)),
                atlas_col=3, head_c=jaw_c, segs=7,
                roll_rad=float(rng.uniform(-0.14, 0.14)), u_flip=(k % 2 == 1),
            )

    # 3. Continuous Natural Feathered Mustache (16 fine Col-3 cards including center philtrum bridge — ZERO center notch!)
    for sx in (-1.0, 1.0):
        for k in range(7):
            u = k / 6.0
            x0 = sx * (0.000 + 0.022 * u)
            x1 = x0 + sx * (0.011 + 0.004 * (1.0 - u))
            y0 = my + 0.0110 - 0.0082 * (u ** 1.4)
            y1 = y0 - (0.010 if full else 0.0075) - 0.004 * u
            z0 = mz + 0.004 - 0.010 * (u ** 1.5)
            z1 = z0 - 0.006 * u
            ctrl = [
                _smooth_head_sample(lm, body, (x0, y0, z0), lift=0.0016, k=10)[0],
                _smooth_head_sample(lm, body, (0.5 * (x0 + x1), 0.5 * (y0 + y1) + 0.001, 0.5 * (z0 + z1)), lift=0.0025 if full else 0.0018, k=10)[0],
                _smooth_head_sample(lm, body, (x1, y1, z1), lift=0.0028 if full else 0.0020, k=10)[0],
            ]
            add_hair_card_to_bm(
                bm, ctrl,
                lambda t: (0.0052 if full else 0.0042) * (0.68 + 0.38 * math.sin(math.pi * t)),
                lambda t: 0.0012,
                atlas_col=3, head_c=jaw_c, segs=6, u_flip=(sx < 0),
            )
    # Center philtrum bridge tufts
    for ox in (-0.0025, 0.0025):
        ctrl_c = [
            _smooth_head_sample(lm, body, (ox, my + 0.0125, mz + 0.005), lift=0.0015, k=10)[0],
            _smooth_head_sample(lm, body, (ox * 1.4, my + 0.0085, mz + 0.005), lift=0.0022, k=10)[0],
            _smooth_head_sample(lm, body, (ox * 1.8, my + 0.0045, mz + 0.004), lift=0.0020, k=10)[0],
        ]
        add_hair_card_to_bm(bm, ctrl_c, lambda t: 0.0048, lambda t: 0.0010, atlas_col=3, head_c=jaw_c, segs=5)

    create_mesh_object(prefix + "_Beard", bm, card_mat, arm_obj, body, rigid_bone="head")


def build_aaa_hair_variation(style, body, lm, mats, arm_obj, hair_mats=None):
    """Builds one of 6 genuine AAA multi-layered feathered hair-card styles fitted onto the sculpted head."""
    if hair_mats is None:
        hair_mats = bake_aaa_hair_materials(1024)
    card_mat, scalp_mat = hair_mats

    ey, ez = lm["eye_y"], lm["eye_z"]
    fz = ez + 0.008
    bm = bmesh.new()

    if style == "female_ponytail":
        # Concept Art Match: docs/concept/schuetze_body_slots.png top-right!
        head_c, hv = _build_recessed_scalp_under("HairFPonytail_Scalp", body, lm, scalp_mat, arm_obj, female=True, nape_drop=0.044)
        crown_y = float(hv[:, 1].max())
        cz = float(head_c[2])
        tie_y = crown_y - 0.036
        tie_z = cz - 0.094
        tie_pt = np.array([0.0, tie_y, tie_z], dtype=np.float32)

        # Tier 1: 48 Dense Overlapping Sleek Swept-Back Crown Cards covering the ENTIRE skull cleanly up & over
        # the crown apex straight into the high ponytail tie (ZERO bald dark skull dome peeking above bangs!)
        for k in range(48):
            az = (2.0 * k / 48.0 - 1.0) * math.pi  # 0 = front (+Z), +/-pi = back (-Z)
            sa, ca = math.sin(az), math.cos(az)
            front_w = max(0.0, ca)
            temple_dip = -0.22 * math.exp(-(((abs(az) - 1.32) / 0.45) ** 2))
            back_dip = -0.44 * (max(0.0, -ca) ** 1.15) - 0.14 * (max(0.0, -ca) ** 1.4)
            # Natural soft oval hairline around forehead & temples
            phi0 = 0.43 * (front_w ** 0.85) + temple_dip + back_dip
            cp0, sp0 = math.cos(phi0), math.sin(phi0)
            p_start, _ = _skull_ray_point(hv, head_c, cp0 * sa, sp0, cp0 * ca, lift=0.0024)

            # Front cards arc smoothly UP & OVER the high crown apex -> back ponytail tie!
            if ca > -0.15:
                phi_hi = 1.24 - 0.28 * abs(sa)
                az_hi = az * 0.72 + (math.pi if az >= 0 else -math.pi) * 0.28
                p_top, _ = _skull_ray_point(hv, head_c, math.cos(phi_hi) * math.sin(az_hi),
                                            math.sin(phi_hi), math.cos(phi_hi) * math.cos(az_hi),
                                            lift=0.0085 + 0.003 * (k % 2))
                p_mid2 = 0.40 * p_top + 0.60 * tie_pt + np.array([0.008 * sa, 0.018, -0.006], dtype=np.float32)
                ctrl_c = [p_start, p_top, p_mid2, tie_pt + np.array([0.010 * sa, -0.012, -0.016], dtype=np.float32)]
            else:
                # Back & nape cards sweep smoothly UPWARD right into the ponytail tie!
                phi_mid = 0.50 * phi0 + 0.50 * 0.25
                p_mid1, _ = _skull_ray_point(hv, head_c, math.cos(phi_mid) * sa, math.sin(phi_mid),
                                             math.cos(phi_mid) * ca, lift=0.0065 + 0.0025 * (k % 2))
                p_mid2 = 0.45 * p_mid1 + 0.55 * tie_pt + np.array([0.008 * sa, 0.006, -0.008], dtype=np.float32)
                ctrl_c = [p_start, p_mid1, p_mid2, tie_pt + np.array([0.010 * sa, -0.012, -0.016], dtype=np.float32)]

            col = 0 if k % 2 == 0 else 1
            w_c = 0.0235 if col == 0 else 0.0195
            add_hair_card_to_bm(
                bm, ctrl_c,
                lambda t, w=w_c: w * (0.76 + 0.32 * math.sin(math.pi * t)) * (1.0 - 0.38 * (t ** 2)),
                lambda t: 0.0042 * (0.65 + 0.35 * math.sin(math.pi * t)),
                atlas_col=col, head_c=head_c, segs=12, u_flip=(k % 3 == 0),
            )

        # 6 silky center-crown bridging cards spanning smoothly over the top apex -> ponytail tie (ZERO top V-cleft!)
        for ci in range(6):
            u_c = -1.0 + 2.0 * ci / 5.0
            ax_c = 0.16 * u_c
            p_s, _ = _skull_ray_point(hv, head_c, ax_c * 0.9, 0.56, 0.82, lift=0.0032)
            p_m1, _ = _skull_ray_point(hv, head_c, ax_c * 0.65, 0.98, 0.16, lift=0.0095)
            p_m2, _ = _skull_ray_point(hv, head_c, ax_c * 0.45, 0.72, -0.68, lift=0.0100)
            p_e = tie_pt + np.array([0.008 * u_c, -0.008, -0.014], dtype=np.float32)
            add_hair_card_to_bm(
                bm, [p_s, p_m1, p_m2, p_e],
                lambda t: 0.0220 * (0.76 + 0.30 * math.sin(math.pi * t)) * (1.0 - 0.35 * (t ** 2)),
                lambda t: 0.0038,
                atlas_col=0 if ci % 2 == 0 else 1, head_c=head_c, segs=12, u_flip=(ci % 2 == 1),
            )

        # Tier 2: Graceful Natural Curtain / Side-Swept Bangs Originating INSIDE the Upper Crown Part
        # (flowing gracefully DOWN & OUT over the forehead/temples — ZERO horizontal bandana strip!)
        rng_f = np.random.default_rng(19)
        part_x = 0.016
        # Left sweeping side-bangs (8 layered silky locks arcing from upper crown part down across left brow & temple!)
        for i in range(8):
            s = i / 7.0
            p_root, _ = _skull_ray_point(hv, head_c, 0.14 + 0.04 * s, 0.88 - 0.06 * s, 0.44 + 0.06 * s, lift=0.0055)
            ctrl = [
                p_root,
                (part_x - 0.014 - 0.010 * s, ey + 0.072 - 0.004 * s, fz - 0.006 + 0.002 * s),
                (-0.022 - 0.024 * s, ey + 0.048 - 0.010 * s, fz + 0.004 - 0.004 * s),
                (-0.052 - 0.014 * s, ey + 0.014 - 0.022 * s, fz - 0.008 - 0.006 * s),
                (-0.060 - 0.006 * s, ey - 0.032 - 0.026 * s, fz - 0.014 - 0.006 * s),
            ]
            _add_surface_card(
                bm, lm, body, head_c, ctrl,
                lambda t, w=0.0145 + 0.0025 * (i % 2): w * (0.62 + 0.44 * math.sin(math.pi * t)) * (1.0 - 0.38 * (t ** 2)),
                lambda t: 0.0028,
                atlas_col=2 if i % 2 == 0 else 1, hug_until=0.62, lift_start=0.0045, lift_end=0.0085 + 0.0018 * (i % 3),
                segs=12, roll_rad=float(rng_f.uniform(-0.14, 0.14)), u_flip=(i % 2 == 1),
            )
        # Right sweeping curtain bangs (5 layered locks sweeping cleanly over right temple & cheekbone!)
        for i in range(5):
            s = i / 4.0
            p_root, _ = _skull_ray_point(hv, head_c, 0.18 + 0.08 * s, 0.86 - 0.05 * s, 0.44 + 0.04 * s, lift=0.0055)
            ctrl = [
                p_root,
                (part_x + 0.018 + 0.010 * s, ey + 0.070 - 0.005 * s, fz - 0.008),
                (0.046 + 0.010 * s, ey + 0.044 - 0.008 * s, fz - 0.004),
                (0.062 + 0.004 * s, ey + 0.008 - 0.014 * s, fz - 0.012),
                (0.060, ey - 0.042 - 0.022 * s, fz - 0.014),
            ]
            _add_surface_card(
                bm, lm, body, head_c, ctrl,
                lambda t, w=0.0140: w * (0.62 + 0.42 * math.sin(math.pi * t)) * (1.0 - 0.38 * (t ** 2)),
                lambda t: 0.0028,
                atlas_col=2 if i % 2 == 0 else 1, hug_until=0.60, lift_start=0.0045, lift_end=0.0082,
                segs=12, roll_rad=float(rng_f.uniform(-0.14, 0.14)), u_flip=(i % 2 == 0),
            )

        # 6 Soft Curving Cheekbone/Jaw Framing Tendrils (angled smoothly toward front-outward — ZERO edge-on needles!)
        cheek_c = np.array([0.0, ey - 0.04, fz - 0.045], dtype=np.float32)
        for sx in (-1.0, 1.0):
            for j in range(3):
                L = 0.078 + 0.024 * j
                z_off = -0.016 - 0.008 * j
                ctrl = [
                    (sx * (0.056 + 0.004 * j), ey + 0.028 - 0.004 * j, fz + z_off),
                    (sx * (0.065 + 0.003 * j), ey - 0.012 - 0.005 * j, fz + z_off + 0.006),
                    (sx * (0.058 + 0.002 * j), ey - L * 0.62, fz + z_off + 0.015),
                    (sx * (0.048 + 0.003 * j), ey - L, fz + z_off + 0.022),
                ]
                _add_surface_card(
                    bm, lm, body, cheek_c, ctrl,
                    lambda t, w=0.0115 + 0.0018 * j: w * (0.70 + 0.36 * math.sin(math.pi * t)) * (1.0 - 0.42 * (t ** 1.8)),
                    lambda t: 0.0024,
                    atlas_col=2, hug_until=0.30, lift_start=0.0028, lift_end=0.0062, segs=11,
                    roll_rad=sx * 0.32, u_flip=(sx < 0),
                )

        # Tier 3: Lush 50-Card Cascading High Ponytail (3 concentric tiers: dense inner -> lush mid -> wispy outer!)
        rng_p = np.random.default_rng(42)
        tiers = [
            (16, 0, 0.017, 0.014, 0.0215, 0.0058, 0.96),
            (20, 1, 0.032, 0.024, 0.0195, 0.0046, 1.02),
            (14, 2, 0.044, 0.032, 0.0165, 0.0032, 1.08),
        ]
        pony_c = np.array([0.0, tie_y - 0.16, tie_z - 0.055], dtype=np.float32)
        for cnt, col, rx, rz, wb, arch_h, l_mul in tiers:
            for k in range(cnt):
                ang = 2.0 * math.pi * (k + 0.37 * col) / cnt + float(rng_p.uniform(-0.10, 0.10))
                sx = rx * math.cos(ang)
                sz = rz * math.sin(ang)
                l_sc = l_mul * float(rng_p.uniform(0.86, 1.12))
                wave = 0.018 * math.sin(ang * 1.8 + col)
                ctrl = [
                    (sx * 0.22, tie_y + 0.004, tie_z + sz * 0.18),
                    (sx * 0.80, tie_y + 0.026 * (1.0 - 0.25 * col), tie_z - 0.048 + sz * 0.45),
                    (sx * 1.25 + wave, tie_y - 0.105 * l_sc, tie_z - 0.092 + sz * 0.78),
                    (sx * 1.02 - wave * 0.7, tie_y - 0.240 * l_sc, tie_z - 0.076 + sz * 0.65),
                    (sx * 0.56 + wave * 0.9, tie_y - 0.375 * l_sc, tie_z - 0.052 + sz * 0.38),
                ]
                add_hair_card_to_bm(
                    bm, ctrl,
                    lambda t, w=wb: w * (0.48 + 0.76 * math.sin(math.pi * min(1.0, t * 0.85))) * (1.0 - 0.40 * (t ** 2.2)),
                    lambda t, a=arch_h: a * (0.65 + 0.45 * math.sin(math.pi * t)),
                    atlas_col=col, head_c=pony_c, segs=14,
                    roll_rad=float(rng_p.uniform(-0.26, 0.26)), u_flip=(k % 2 == 1),
                )

        ring_pts = [(0.019 * math.cos(2.0 * math.pi * k / 18), tie_y + 0.004 + 0.019 * math.sin(2.0 * math.pi * k / 18), tie_z - 0.010) for k in range(18)]
        add_trim_curve("HairFPonytail_Tie", ring_pts, 0.0046, mats["dark_cloth"], arm_obj, body, rigid_bone="head", closed=True)
        obj = create_mesh_object("HairFPonytail_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")

    elif style == "female_waves":
        head_c, hv = _build_recessed_scalp_under("HairFWaves_Scalp", body, lm, scalp_mat, arm_obj, female=True, nape_drop=0.055)
        cz = float(head_c[2])
        rng_w = np.random.default_rng(21)

        # Keep front face & eyes 100% unobstructed (abs(az) >= 0.88) while cascading lush waves over cheeks & shoulders!
        for cnt, col, r_mul, wb, l_mul in (
            (34, 0, 1.00, 0.024, 0.96),
            (38, 1, 1.07, 0.020, 1.03),
            (20, 2, 1.13, 0.016, 1.08),
        ):
            for k in range(cnt):
                az = (2.0 * k / cnt - 1.0) * math.pi + float(rng_w.uniform(-0.04, 0.04))
                if abs(az) < 0.88:
                    continue
                sa, ca = math.sin(az), math.cos(az)
                p0, _ = _skull_ray_point(hv, head_c, 0.16 * sa, 0.98, 0.16 * ca, lift=0.006 + 0.004 * col)
                p1, _ = _skull_ray_point(hv, head_c, 0.90 * sa, 0.40, 0.90 * ca, lift=0.008 + 0.005 * col)
                rx_h = (0.082 + 0.010 * abs(sa)) * r_mul
                rz_h = 0.088 * r_mul
                L = (0.26 + 0.08 * max(0.0, -ca) + float(rng_w.uniform(-0.02, 0.03))) * l_mul
                wave = 0.016 * math.sin(k * 1.9 + col)
                ctrl = [
                    p0, p1,
                    ((rx_h * 1.14 + wave) * sa, ey - L * 0.42, cz + (rz_h * 1.04 - 0.014) * ca),
                    ((rx_h * 1.20 - wave) * sa, ey - L * 0.76, cz + (rz_h * 1.08 + 0.010 * max(0.0, ca)) * ca),
                    ((rx_h * 1.10 + wave * 0.7) * sa, ey - L, cz + (rz_h * 1.00 + 0.014 * max(0.0, ca)) * ca),
                ]
                add_hair_card_to_bm(
                    bm, ctrl,
                    lambda t, w=wb: w * (0.64 + 0.54 * math.sin(math.pi * min(1.0, t * 0.90))) * (1.0 - 0.30 * (t ** 2)),
                    lambda t: 0.0040,
                    atlas_col=col, head_c=head_c, segs=14,
                    roll_rad=float(rng_w.uniform(-0.18, 0.18)), u_flip=(k % 2 == 1),
                )

        # Seamless silky crown part + graceful side-swept curtain bangs framing temples & cheekbones (ZERO forehead notch!)
        for ci in range(6):
            u_c = -1.0 + 2.0 * ci / 5.0
            ax_c = 0.18 * u_c
            p_s, _ = _skull_ray_point(hv, head_c, ax_c * 0.9, 0.56, 0.82, lift=0.0038)
            p_m1, _ = _skull_ray_point(hv, head_c, ax_c * 0.70, 0.97, 0.18, lift=0.0095)
            p_m2, _ = _skull_ray_point(hv, head_c, ax_c * 0.50, 0.72, -0.66, lift=0.0095)
            add_hair_card_to_bm(bm, [p_s, p_m1, p_m2], lambda t: 0.023, lambda t: 0.0036, atlas_col=0 if ci % 2 == 0 else 1, head_c=head_c, segs=10)

        for sx in (-1.0, 1.0):
            for j in range(7):
                s = j / 6.0
                p_root, _ = _skull_ray_point(hv, head_c, sx * (0.04 + 0.14 * s), 0.90 - 0.06 * s, 0.44 + 0.06 * s, lift=0.0062)
                ctrl = [
                    p_root,
                    (sx * (0.024 + 0.022 * s), ey + 0.066 - 0.006 * s, fz - 0.004),
                    (sx * (0.056 + 0.014 * s), ey + 0.032 - 0.012 * s, fz - 0.006),
                    (sx * (0.072 + 0.008 * s), ey - 0.030 - 0.024 * s, fz - 0.016),
                    (sx * (0.076 + 0.008 * s), ey - 0.140 - 0.045 * s, fz - 0.012),
                ]
                _add_surface_card(
                    bm, lm, body, head_c, ctrl,
                    lambda t: 0.0155 * (0.68 + 0.38 * math.sin(math.pi * t)),
                    lambda t: 0.0028,
                    atlas_col=2 if j % 2 == 0 else 1, hug_until=0.45, lift_start=0.0048, lift_end=0.0090, segs=13, u_flip=(sx < 0),
                )
        obj = create_mesh_object("HairFWaves_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")

    elif style == "female_twin_braids":
        head_c, hv = _build_recessed_scalp_under("HairFTwinBraids_Scalp", body, lm, scalp_mat, arm_obj, female=True, nape_drop=0.052)
        cz = float(head_c[2])

        for k in range(42):
            az = (2.0 * k / 42.0 - 1.0) * math.pi
            if abs(az) < 0.28:
                continue
            sa, ca = math.sin(az), math.cos(az)
            p0, _ = _skull_ray_point(hv, head_c, 0.14 * sa, 0.98, 0.14 * ca, lift=0.005)
            p1, _ = _skull_ray_point(hv, head_c, 0.88 * sa, 0.44, 0.88 * ca, lift=0.008)
            p2, _ = _skull_ray_point(hv, head_c, 0.96 * sa, -0.22, 0.96 * ca, lift=0.009)
            p3 = np.array([0.072 * sa, ey - 0.14 - 0.10 * max(0.0, -ca), cz + 0.088 * ca], dtype=np.float32)
            col = 0 if k % 2 == 0 else 1
            add_hair_card_to_bm(
                bm, [p0, p1, p2, p3],
                lambda t: 0.0205 * (0.70 + 0.36 * math.sin(math.pi * t)),
                lambda t: 0.0038,
                atlas_col=col, head_c=head_c, segs=12, u_flip=(k % 2 == 1),
            )

        for sx in (-1.0, 1.0):
            for phase in (0.0, 2.094, 4.188):
                ctrl = []
                for k in range(11):
                    t = k / 10.0
                    bx = sx * (0.064 + 0.020 * math.sin(math.pi * t) - 0.008 * t)
                    by = (ey + 0.008) - 0.28 * t
                    bz = (cz - 0.022) + 0.128 * (t ** 0.85)
                    ang = t * 5.0 * math.pi + phase
                    ctrl.append((bx + 0.007 * math.cos(ang), by, bz + 0.007 * math.sin(ang)))
                add_hair_card_to_bm(
                    bm, ctrl,
                    lambda t: 0.0140 * (1.0 - 0.42 * (t ** 2.0)),
                    lambda t: 0.0052 * (1.0 - 0.45 * t),
                    atlas_col=0, head_c=head_c, segs=16,
                )
            for j in range(5):
                ang = 2.0 * math.pi * j / 5.0
                tx = sx * 0.060 + 0.007 * math.cos(ang)
                tz = cz + 0.090 + 0.007 * math.sin(ang)
                add_hair_card_to_bm(
                    bm, [(tx, ey - 0.23, tz), (tx + sx * 0.006 * math.cos(ang), ey - 0.28, tz + 0.012), (tx + sx * 0.010 * math.cos(ang), ey - 0.34, tz + 0.016)],
                    lambda t: 0.011 * (0.8 - 0.4 * t), lambda t: 0.0022, atlas_col=2, head_c=head_c, segs=7,
                )
            ring = [(sx * 0.060 + 0.012 * math.cos(2.0 * math.pi * k / 14), ey - 0.235, cz + 0.088 + 0.012 * math.sin(2.0 * math.pi * k / 14)) for k in range(14)]
            add_trim_curve(f"HairFTwinBraids_Clasp_{sx:+.0f}", ring, 0.0036, mats["antique_gold"], arm_obj, body, closed=True)
            for j in range(5):
                s = j / 4.0
                p_root, _ = _skull_ray_point(hv, head_c, sx * (0.12 + 0.08 * s), 0.88 - 0.05 * s, 0.44, lift=0.0060)
                ctrl_b = [p_root, (sx * (0.032 + 0.012 * s), ey + 0.052 - 0.006 * s, fz - 0.004),
                          (sx * (0.058 + 0.005 * s), ey + 0.012 - 0.010 * s, fz - 0.014), (sx * (0.054 + 0.004 * s), ey - 0.058 - 0.018 * s, fz - 0.008)]
                _add_surface_card(bm, lm, body, head_c, ctrl_b, lambda t: 0.0130 * (0.7 + 0.3 * math.sin(math.pi * t)),
                                  lambda t: 0.0026, atlas_col=2, hug_until=0.58, lift_start=0.0046, lift_end=0.0082, segs=10, u_flip=(sx < 0))
        obj = create_mesh_object("HairFTwinBraids_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")

    elif style == "male_hero_swept":
        # Concept Art Match: docs/concept/schuetze_body_slots.png top-left!
        # Dense overlapping rugged short-to-medium layered hair (ZERO gaps, ZERO dark forehead strip, soft natural side-swept fringe!)
        head_c, hv = _build_recessed_scalp_under("HairMHeroSwept_Scalp", body, lm, scalp_mat, arm_obj, female=False, nape_drop=0.050)
        rng_m = np.random.default_rng(58)

        # Tier 1: 42 Dense Tapered Side, Temple & Back Base Cards (hug smoothly around skull sides & nape — ZERO gaps!)
        for k in range(42):
            az = (2.0 * k / 42.0 - 1.0) * math.pi
            if abs(az) < 0.56:
                continue
            sa, ca = math.sin(az), math.cos(az)
            is_back = max(0.0, -ca)
            phi_top = 0.84 + 0.14 * (k % 2)
            phi_bot = -0.20 - 0.36 * is_back - 0.08 * math.exp(-(((abs(az) - 1.35) / 0.35) ** 2))
            p0, _ = _skull_ray_point(hv, head_c, math.cos(phi_top) * sa, math.sin(phi_top), math.cos(phi_top) * ca, lift=0.0060)
            az1 = az + (0.06 if sa > 0 else -0.06) * (1.0 - is_back)
            phi_m = 0.52 * phi_top + 0.48 * phi_bot
            p1, _ = _skull_ray_point(hv, head_c, math.cos(phi_m) * math.sin(az1), math.sin(phi_m), math.cos(phi_m) * math.cos(az1), lift=0.0082 + 0.002 * (k % 2))
            p2, _ = _skull_ray_point(hv, head_c, math.cos(phi_bot) * math.sin(az1), math.sin(phi_bot), math.cos(phi_bot) * math.cos(az1), lift=0.0046 + 0.0028 * is_back)
            col = 0 if k % 2 == 0 else 1
            add_hair_card_to_bm(
                bm, [p0, p1, p2],
                lambda t, w=0.0215 if col == 0 else 0.0185: w * (0.78 + 0.30 * math.sin(math.pi * t)),
                lambda t: 0.0034,
                atlas_col=col, head_c=head_c, segs=9,
                roll_rad=float(rng_m.uniform(-0.14, 0.14)), u_flip=(k % 2 == 1),
            )

        # Tier 2: 58 Overlapping Rounded Crown & Tousled Top Locks (rounded natural dome apex, sleek tapered upper temples!)
        for row_i, (n_l, phi_s, phi_e, lift_top, w_l, col) in enumerate((
            (20, 1.48, 0.62, 0.0085, 0.0245, 0),  # Full overlapping inner crown
            (22, 1.36, 0.46, 0.0112, 0.0205, 1),  # Layered tousled mid locks following natural skull curve
            (16, 1.24, 0.38, 0.0132, 0.0165, 2),  # Outer textured wispy crown locks
        )):
            for k in range(n_l):
                az = (2.0 * (k + 0.33 * row_i) / n_l - 1.0) * math.pi + float(rng_m.uniform(-0.06, 0.06))
                sa, ca = math.sin(az), math.cos(az)
                az_drift = -0.16 * max(0.0, ca) + float(rng_m.uniform(-0.07, 0.07))
                az_m = az + az_drift * 0.55
                az_e = az + az_drift
                pe = phi_e + float(rng_m.uniform(-0.05, 0.05)) - 0.14 * max(0.0, -ca)
                # Natural rounded head contour: fuller near top-center (sin(phi) ~ 1), sleeker at upper side corners!
                top_round0 = 0.72 + 0.42 * (math.sin(phi_s) ** 2)
                pm_phi = 0.50 * phi_s + 0.50 * pe
                top_round1 = 0.62 + 0.45 * (math.sin(pm_phi) ** 2)
                top_round2 = 0.52 + 0.40 * (math.sin(max(0.0, pe)) ** 2)
                p0, _ = _skull_ray_point(hv, head_c, math.cos(phi_s) * sa, math.sin(phi_s), math.cos(phi_s) * ca, lift=lift_top * top_round0)
                p1, _ = _skull_ray_point(hv, head_c, math.cos(pm_phi) * math.sin(az_m), math.sin(pm_phi), math.cos(pm_phi) * math.cos(az_m), lift=lift_top * top_round1 + float(rng_m.uniform(0.0, 0.0018)))
                p2, _ = _skull_ray_point(hv, head_c, math.cos(pe) * math.sin(az_e), math.sin(pe), math.cos(pe) * math.cos(az_e), lift=lift_top * top_round2)
                add_hair_card_to_bm(
                    bm, [p0, p1, p2],
                    lambda t, w=w_l: w * (0.72 + 0.36 * math.sin(math.pi * t)),
                    lambda t: 0.0028,
                    atlas_col=col, head_c=head_c, segs=9,
                    roll_rad=float(rng_m.uniform(-0.18, 0.18)), u_flip=(k % 2 == 1),
                )

        # Tier 3: Natural Asymmetric Tousled Forehead Fringe hugging cleanly down (ZERO jutting temple tufts!)
        for i in range(18):
            u = i / 17.0
            x0 = -0.052 + 0.104 * u + float(rng_m.uniform(-0.003, 0.003))
            sweep = -0.016 if x0 < 0.022 else 0.012
            asym = 0.010 * math.sin(u * math.pi * 1.4) + float(rng_m.uniform(-0.005, 0.006))
            drop = 0.027 + asym
            p_root, _ = _skull_ray_point(hv, head_c, x0 * 4.6, 0.88, 0.50, lift=0.0072)
            ctrl = [
                p_root,
                (x0 + sweep * 0.45, ey + 0.068 - drop * 0.45, fz - 0.001 - 0.012 * (x0 / 0.05) ** 2),
                (x0 + sweep, ey + 0.068 - drop, fz + 0.002 - 0.014 * (x0 / 0.05) ** 2),
            ]
            _add_surface_card(
                bm, lm, body, head_c, ctrl,
                lambda t, w=0.0135 if i % 2 == 0 else 0.0110: w * (0.70 + 0.36 * math.sin(math.pi * t)),
                lambda t: 0.0020,
                atlas_col=2 if i % 2 == 0 else 1, hug_until=0.78, lift_start=0.0046, lift_end=0.0066 + 0.0014 * (i % 3),
                segs=9, roll_rad=float(rng_m.uniform(-0.16, 0.16)), u_flip=(i % 2 == 1),
            )
        # Sideburns blending seamlessly into beard!
        for sx in (-1.0, 1.0):
            for j in range(3):
                ctrl = [
                    (sx * (0.064 + 0.003 * j), ey + 0.036, fz - 0.026 - 0.007 * j),
                    (sx * (0.071 + 0.002 * j), ey + 0.004, fz - 0.030 - 0.007 * j),
                    (sx * (0.068 + 0.002 * j), ey - 0.028, fz - 0.030 - 0.007 * j),
                ]
                _add_surface_card(bm, lm, body, head_c, ctrl, lambda t: 0.0110, lambda t: 0.0020,
                                  atlas_col=2, hug_until=0.95, lift_start=0.0025, lift_end=0.0034, segs=7, u_flip=(sx < 0))

        obj = create_mesh_object("HairMHeroSwept_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")
        _build_aaa_feathered_beard("HairMHeroSwept", body, lm, card_mat, scalp_mat, arm_obj, full=True)

    elif style == "male_paladin_crop":
        head_c, hv = _build_recessed_scalp_under("HairMPaladinCrop_Scalp", body, lm, scalp_mat, arm_obj, female=False, nape_drop=0.038)
        rng_c = np.random.default_rng(66)

        for row_i, (n_l, phi_s, phi_e, lift_top, w_l, col) in enumerate((
            (32, 0.80, -0.26, 0.0052, 0.0195, 0),
            (24, 1.44, 0.56,  0.0088, 0.0210, 1),
            (18, 1.24, 0.36,  0.0112, 0.0160, 2),
        )):
            for k in range(n_l):
                az = (2.0 * (k + 0.3 * row_i) / n_l - 1.0) * math.pi + float(rng_c.uniform(-0.05, 0.05))
                sa, ca = math.sin(az), math.cos(az)
                if row_i == 0 and abs(az) < 0.50:
                    continue
                pe = phi_e - (0.20 * max(0.0, -ca) if row_i == 0 else 0.0)
                p0, _ = _skull_ray_point(hv, head_c, math.cos(phi_s) * sa, math.sin(phi_s), math.cos(phi_s) * ca, lift=lift_top * 0.75)
                pm = 0.5 * (phi_s + pe)
                p1, _ = _skull_ray_point(hv, head_c, math.cos(pm) * sa, math.sin(pm), math.cos(pm) * ca, lift=lift_top)
                p2, _ = _skull_ray_point(hv, head_c, math.cos(pe) * sa, math.sin(pe), math.cos(pe) * ca, lift=lift_top * 0.78)
                add_hair_card_to_bm(bm, [p0, p1, p2], lambda t, w=w_l: w * (0.76 + 0.24 * math.sin(math.pi * t)),
                                    lambda t: 0.0024, atlas_col=col, head_c=head_c, segs=7,
                                    roll_rad=float(rng_c.uniform(-0.18, 0.18)), u_flip=(k % 2 == 1))

        for i in range(14):
            u = i / 13.0
            x0 = -0.048 + 0.096 * u
            p_root, _ = _skull_ray_point(hv, head_c, x0 * 5.0, 0.86, 0.52, lift=0.0075)
            ctrl = [
                p_root,
                (x0 - 0.006, ey + 0.058 - 0.004 * abs(x0 / 0.05), fz - 0.002 - 0.012 * (x0 / 0.05) ** 2),
                (x0 - 0.009, ey + 0.046 - 0.004 * abs(x0 / 0.05), fz - 0.001 - 0.014 * (x0 / 0.05) ** 2),
            ]
            _add_surface_card(bm, lm, body, head_c, ctrl, lambda t: 0.0120, lambda t: 0.0020,
                              atlas_col=2, hug_until=0.78, lift_start=0.0048, lift_end=0.0076, segs=7, u_flip=(i % 2 == 1))
        obj = create_mesh_object("HairMPaladinCrop_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")
        _build_aaa_feathered_beard("HairMPaladinCrop", body, lm, card_mat, scalp_mat, arm_obj, full=False)

    else:  # male_long_mane
        head_c, hv = _build_recessed_scalp_under("HairMLongMane_Scalp", body, lm, scalp_mat, arm_obj, female=False, nape_drop=0.062)
        cz = float(head_c[2])
        rng_l = np.random.default_rng(79)

        for cnt, col, r_mul, wb, l_mul in (
            (32, 0, 1.00, 0.023, 0.96),
            (34, 1, 1.07, 0.019, 1.03),
            (18, 2, 1.13, 0.015, 1.08),
        ):
            for k in range(cnt):
                u = -1.0 + 2.0 * k / max(1, cnt - 1)
                az = u * math.pi * 0.88 + float(rng_l.uniform(-0.04, 0.04))
                sa, ca = math.sin(az), math.cos(az)
                p0, _ = _skull_ray_point(hv, head_c, 0.36 * sa, 0.92, 0.36 * ca, lift=0.006 + 0.004 * col)
                p1, _ = _skull_ray_point(hv, head_c, 0.94 * sa, 0.28, -0.32 - 0.55 * max(0.0, -ca), lift=0.008 + 0.006 * col)
                sx = (0.076 * r_mul) * sa
                sway = 0.016 * math.sin(k * 1.7 + col)
                L = (0.24 + 0.05 * max(0.0, -ca)) * l_mul
                ctrl = [
                    p0, p1,
                    (sx * 1.10 + sway, ey - L * 0.36, cz - 0.088 * r_mul + 0.024 * abs(sa)),
                    (sx * 1.05 - sway, ey - L * 0.72, cz - 0.096 * r_mul + 0.028 * abs(sa)),
                    (sx * 0.90 + sway * 0.7, ey - L, cz - 0.086 * r_mul + 0.022 * abs(sa)),
                ]
                add_hair_card_to_bm(bm, ctrl, lambda t, w=wb: w * (0.64 + 0.50 * math.sin(math.pi * t)),
                                    lambda t: 0.0040, atlas_col=col, head_c=head_c, segs=13,
                                    roll_rad=float(rng_l.uniform(-0.22, 0.22)), u_flip=(k % 2 == 1))

        # Swept-back warrior hairline cards spanning smoothly across the front forehead -> crown -> back (ZERO center forehead gap!)
        for ci in range(14):
            u_c = -1.0 + 2.0 * ci / 13.0
            ax_c = 0.56 * u_c
            p_s, _ = _skull_ray_point(hv, head_c, ax_c * 0.72, 0.50, 0.84 - 0.14 * (u_c ** 2), lift=0.0036)
            p_m1, _ = _skull_ray_point(hv, head_c, ax_c * 0.78, 0.94 - 0.12 * (u_c ** 2), 0.24 - 0.10 * (u_c ** 2), lift=0.0110)
            p_m2, _ = _skull_ray_point(hv, head_c, ax_c * 0.82, 0.66 - 0.10 * (u_c ** 2), -0.68, lift=0.0125)
            p_e = np.array([0.072 * u_c, ey - 0.15, cz - 0.095], dtype=np.float32)
            add_hair_card_to_bm(
                bm, [p_s, p_m1, p_m2, p_e],
                lambda t: 0.0205 * (0.72 + 0.34 * math.sin(math.pi * t)),
                lambda t: 0.0034,
                atlas_col=0 if ci % 2 == 0 else 1, head_c=head_c, segs=13, u_flip=(ci % 2 == 1),
            )

        for sx in (-1.0, 1.0):
            for j in range(5):
                s = j / 4.0
                p_root, _ = _skull_ray_point(hv, head_c, sx * (0.16 + 0.12 * s), 0.88 - 0.06 * s, 0.44, lift=0.0062)
                ctrl = [
                    p_root,
                    (sx * (0.056 + 0.010 * s), ey + 0.044 - 0.008 * s, fz - 0.008),
                    (sx * (0.078 + 0.006 * s), ey - 0.022 - 0.016 * s, fz - 0.020),
                    (sx * (0.074 + 0.008 * s), ey - 0.115 - 0.024 * s, fz - 0.018),
                ]
                _add_surface_card(bm, lm, body, head_c, ctrl, lambda t: 0.0140, lambda t: 0.0026,
                                  atlas_col=2 if j % 2 == 0 else 1, hug_until=0.48, lift_start=0.0046, lift_end=0.0082, segs=11, u_flip=(sx < 0))
        obj = create_mesh_object("HairMLongMane_Strands", bm, card_mat, arm_obj, body, rigid_bone="head")
        _build_aaa_feathered_beard("HairMLongMane", body, lm, card_mat, scalp_mat, arm_obj, full=True)

    head_vg = obj.vertex_groups["head"]
    chest_vg = obj.vertex_groups["chest"]
    for v in obj.data.vertices:
        py = v.co.z
        if py < ey - 0.10:
            w_ch = sstep_f(ey - 0.10, ey - 0.34, py) * 0.78
            head_vg.add([v.index], 1.0 - w_ch, "REPLACE")
            chest_vg.add([v.index], w_ch, "REPLACE")
    return obj

"""Builds cohesive, form-fitted, UV-mapped PBR .glb outfits for Feldscher Male & Female (Option 1 concept art)."""
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from pbr_outfit_kit import PbrPart, RefBody, export_glb, sstep_f
from common_pbr import (
    add_female_briefs_and_belt,
    add_female_bustier_and_straps,
    add_fitted_bracers_and_gloves,
    add_male_armored_legs,
    add_male_full_sleeves,
    add_thigh_high_heeled_boots,
)


def add_forehead_goggles(parts, body):
    """Steampunk brass forehead goggles with glowing cyan Aether lenses for Feldscher F."""
    h_idx = body.bone_idx["head"]
    hv = body.v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    front_z = float(hv[:, 2].max())
    back_z = float(hv[:, 2].min())
    cz = 0.5 * (front_z + back_z) - 0.006
    brow_y = crown_y - 0.052
    rx = 0.090
    rz = 0.104

    leather = PbrPart("dark_leather", rigid_bone="head")
    gold = PbrPart("antique_gold", rigid_bone="head")
    glow = PbrPart("aether_glow", rigid_bone="head")

    strap = [(rx * math.sin(2.0 * math.pi * k / 32.0), brow_y, cz + rz * math.cos(2.0 * math.pi * k / 32.0)) for k in range(32)]
    leather.add_sweep(0.0085, strap, sides=6, closed=True)

    for sx in (-1.0, 1.0):
        ang = sx * 0.34
        gx = sx * 0.036
        gy = brow_y + 0.004
        gz = cz + rz * 1.01 + 0.004
        ca, sa = math.cos(ang), math.sin(ang)
        R = np.array([[ca, 0, sa], [0, 1, 0], [-sa, 0, ca]], dtype=np.float32)
        ring_pts = []
        for k in range(18):
            th = 2.0 * math.pi * k / 18
            loc = np.array([0.020 * math.cos(th), 0.020 * math.sin(th), 0.011], dtype=np.float32)
            ring_pts.append(np.array([gx, gy, gz], dtype=np.float32) + R @ loc)
        gold.add_sweep(0.0050, ring_pts, sides=6, closed=True)

        def lens_fn(u, v, gpos=(gx, gy, gz), rot=R):
            th = 2.0 * math.pi * u
            rad = 0.0175 * v
            loc = np.array([rad * math.cos(th), rad * math.sin(th), 0.011 + 0.0045 * (1.0 - v * v)], dtype=np.float32)
            n = rot @ np.array([0.0, 0.0, 1.0], dtype=np.float32)
            return np.array(gpos, dtype=np.float32) + rot @ loc, n

        glow.add_shell(lens_fn, 16, 4, 0.003, u_closed=True)
    gold.add_sweep(0.0040, [(-0.016, brow_y + 0.004, cz + rz * 1.04), (0.0, brow_y + 0.008, cz + rz * 1.08), (0.016, brow_y + 0.004, cz + rz * 1.04)], sides=6)
    parts.extend([leather, gold, glow])


def add_apothecary_pauldrons(parts, body, female=False):
    """Ivory-enameled & gold-trimmed rounded pauldrons with crisp crimson apothecary crosses!"""
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        ua = f"upperarm_{side_name}"
        fa = f"forearm_{side_name}"
        ivory = PbrPart("ivory_plate", rigid_bone=ua)
        gold = PbrPart("antique_gold", rigid_bone=ua)
        cross = PbrPart("crimson_enamel", rigid_bone=ua)

        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        r_cap = 0.074 if female else 0.098
        scale_y = 0.96 if female else 1.06

        def cap_pt(u, v, lift=0.0):
            alpha = math.radians(-16.0 + 114.0 * u)
            half_g = math.radians(54.0 + 10.0 * math.sin(math.pi * u) - 8.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            flare = (0.012 if female else 0.018) * (sstep_f(0.66, 1.0, u) ** 1.5)
            r = r_cap + lift + flare
            up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
            out = np.array([s, 0.0, 0.0], dtype=np.float32)
            fwd = np.array([0.0, 0.0, 1.0], dtype=np.float32)
            n = out * (math.sin(alpha) * math.cos(gamma)) + up * (math.cos(alpha) * math.cos(gamma) * scale_y) + fwd * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + np.array([s * (0.008 if female else 0.012), -0.006 if female else 0.004, -0.004], dtype=np.float32)
            return origin + n * r, n

        ivory.add_shell(lambda u, v: cap_pt(u, v, 0.004), 20, 14, 0.005)
        gold.add_sweep(0.0042, [cap_pt(1.0, k / 14.0, 0.0095)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 0.0, 0.0095)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 1.0, 0.0095)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0036, [cap_pt(0.0, k / 14.0, 0.0095)[0] for k in range(15)], sides=6)

        # Raised 3D crimson apothecary cross on the front-outer cap face (iconic Feldscher emblem!)
        pc, nc = cap_pt(0.62, 0.62, 0.011)
        up_v = np.array([0.0, 1.0, 0.0], dtype=np.float32)
        tx = np.cross(up_v, nc)
        tx /= max(float(np.linalg.norm(tx)), 1e-6)
        ty = np.cross(nc, tx)
        R = np.column_stack([tx, ty, nc])
        arm_len = 0.022 if female else 0.032
        arm_w = 0.007 if female else 0.010
        cross.add_box(pc, (arm_len, arm_w, 0.0045), basis=R)
        cross.add_box(pc, (arm_w, arm_len, 0.0045), basis=R)

        # Lower layered lame
        def lame_pt(u, v):
            t = 0.16 + 0.24 * v
            ang = (2.0 * u - 1.0) * 1.45
            return body.limb_surface(ua, fa, t, ang, lift=0.008 + 0.005 * v, side=s, filter_bones=(ua,))

        ivory.add_shell(lame_pt, 14, 5, 0.0042)
        gold.add_sweep(0.0034, [lame_pt(k / 12.0, 1.0)[0] + lame_pt(k / 12.0, 1.0)[1] * 0.0045 for k in range(13)], sides=6)
        parts.extend([ivory, gold, cross])


def add_aether_vials_and_pack(parts, body, y_belt, female=False):
    """Glowing cyan Aether healing vials on belt + compact dual-cylinder brass Aether pack on back."""
    gold = PbrPart("antique_gold", rigid_bone="chest")
    metal = PbrPart("dark_bronze", rigid_bone="chest")
    glow = PbrPart("aether_glow", rigid_bone="chest")

    chest_y = float(body.joint("chest")[1])
    pelvis_y = float(body.joint("pelvis")[1])
    y_mid = (chest_y + pelvis_y) * 0.5 + (0.04 if female else 0.07)
    p_back, n_back = body.torso_surface(y_mid, math.pi, lift=0.036 if female else 0.044)
    # Compact central brass manifold + twin vertical glowing Aether glass cylinders
    metal.add_box(p_back, (0.068 if female else 0.088, 0.095 if female else 0.120, 0.024))
    gold.add_box(p_back + np.array([0.0, 0.085 if female else 0.108, -0.010], dtype=np.float32), (0.076 if female else 0.098, 0.014, 0.032))
    gold.add_box(p_back + np.array([0.0, -(0.085 if female else 0.108), -0.010], dtype=np.float32), (0.076 if female else 0.098, 0.014, 0.032))
    for sx in (-1.0, 1.0):
        cx = sx * (0.046 if female else 0.060)
        cz = float(p_back[2]) - 0.022
        cy0 = float(p_back[1]) - (0.078 if female else 0.098)
        cy1 = float(p_back[1]) + (0.078 if female else 0.098)
        r_cyl = 0.022 if female else 0.028

        def cyl_fn(u, v, x0=cx, z0=cz, y0=cy0, y1=cy1, r=r_cyl):
            a = 2.0 * math.pi * u
            return (x0 + r * math.sin(a), y0 + (y1 - y0) * v, z0 + r * math.cos(a)), (math.sin(a), 0.0, math.cos(a))

        glow.add_shell(cyl_fn, 14, 6, 0.0025, u_closed=True)
        for vy in (0.0, 0.5, 1.0):
            yy = cy0 + (cy1 - cy0) * vy
            ring = [(cx + (r_cyl + 0.004) * math.sin(2.0 * math.pi * k / 14.0), yy, cz + (r_cyl + 0.004) * math.cos(2.0 * math.pi * k / 14.0)) for k in range(14)]
            gold.add_sweep(0.0045, ring, sides=6, closed=True)

    # Hanging glowing cyan Aether vials on the hip belt
    belt_glow = PbrPart("aether_glow")
    belt_gold = PbrPart("antique_gold")
    for az_v in (-1.05, -0.62, 0.62, 1.05):
        pv, nv = body.torso_surface(y_belt - 0.032, az_v, lift=0.024 if female else 0.032)
        belt_glow.add_sweep(0.010, [pv + np.array([0.0, 0.020, 0.0], dtype=np.float32), pv + np.array([0.0, -0.028, 0.0], dtype=np.float32)], sides=8)
        belt_gold.add_rivet(pv + np.array([0.0, 0.024, 0.0], dtype=np.float32), np.array([0.0, 1.0, 0.0], dtype=np.float32), 0.012, 0.006, sides=8)
        belt_gold.add_rivet(pv + np.array([0.0, -0.030, 0.0], dtype=np.float32), np.array([0.0, -1.0, 0.0], dtype=np.float32), 0.012, 0.006, sides=8)

    parts.extend([gold, metal, glow, belt_glow, belt_gold])


def build_feldscher_male(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_apothecary_pauldrons(parts, body, female=False)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", glove_kind="dark_leather")
    add_male_armored_legs(parts, body, trouser_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold", heavy_cuisses=False)

    pelvis_y = float(body.joint("pelvis")[1])
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    knee_y = float(body.joint("shin_l")[1])

    ivory = PbrPart("ivory_brocade", double_sided=True)
    crimson = PbrPart("crimson_brocade", double_sided=True)
    vest = PbrPart("dark_leather")
    gold = PbrPart("antique_gold")
    bronze = PbrPart("dark_bronze")

    # 1. Fitted dark-leather under-vest with open V-collar (matches Feldscher M in classes_lineup_ingame.png!)
    def vest_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        v_neck = -0.115 * (max(0.0, math.cos(az)) ** 2.6)
        y_top = neck_y - 0.025 + v_neck
        y_bot = pelvis_y - 0.085
        y = y_top + (y_bot - y_top) * v
        return body.torso_surface(y, az, lift=0.007)

    vest.add_shell(vest_fn, 36, 14, 0.0045, u_closed=True, uv_scale=(2.0, 1.5))
    for k_strap in range(3):
        yy = chest_y + 0.015 - 0.055 * k_strap
        pts = [body.torso_surface(yy, -0.35 + 0.70 * (j / 8.0), lift=0.013)[0] for j in range(9)]
        gold.add_sweep(0.0038, pts, sides=5)

    # 2. Tailored Antique-Ivory Brocade Open Apothecary Greatcoat with Crimson Lining & Gold Embroidery!
    y_coat_top = neck_y - 0.028
    y_coat_hem = knee_y - 0.24

    def coat_fn(u, v):
        t_skirt = sstep_f(0.38, 1.0, v)
        open_angle = 0.26 + 0.24 * (1.0 - sstep_f(0.0, 0.32, v)) + 0.44 * (t_skirt ** 0.9)
        az = open_angle + (2.0 * math.pi - 2.0 * open_angle) * u
        scallop = -0.052 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.3) * t_skirt
        y = y_coat_top + (y_coat_hem + scallop - y_coat_top) * v
        y_split = pelvis_y - 0.05
        if y >= y_split:
            return body.torso_surface(y, az, lift=0.016 + 0.012 * sstep_f(0.30, 0.50, v))
        p_hip, _ = body.torso_surface(y_split, az, lift=0.028)
        cz = body.torso_center_z(y_split)
        dx, dz = math.sin(az), math.cos(az)
        r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
        f_t = max(0.0, (y_split - y) / max(0.1, y_split - y_coat_hem))
        flare = 0.145 * (f_t ** 1.15) + 0.016 * math.sin(u * math.pi * 6.0) * f_t
        return np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32), np.array([dx, 0.06, dz], dtype=np.float32)

    ivory.add_shell(coat_fn, 38, 22, 0.0055, u_closed=False, uv_scale=(2.5, 2.0))
    crimson.add_shell(lambda u, v: (coat_fn(u, v)[0] - coat_fn(u, v)[1] * 0.0028, -coat_fn(u, v)[1]), 30, 16, 0.002, u_closed=False, uv_scale=(2.5, 2.0))
    gold.add_sweep(0.0046, [coat_fn(k / 38.0, 1.0)[0] + coat_fn(k / 38.0, 1.0)[1] * 0.0058 for k in range(39)], sides=6)
    for u_e in (0.0, 1.0):
        gold.add_sweep(0.0044, [coat_fn(u_e, k / 22.0)[0] + coat_fn(u_e, k / 22.0)[1] * 0.0058 for k in range(23)], sides=6)

    # Standing upright ivory/crimson collar + notched lapels
    def collar_fn(u, v):
        az = 0.44 + (2.0 * math.pi - 0.88) * u
        return body.torso_surface(y_coat_top, az, lift=0.022 + 0.018 * v)[0] + np.array([0.0, 0.064 * v, 0.0], dtype=np.float32), np.array([math.sin(az), 0.15, math.cos(az)], dtype=np.float32)

    ivory.add_shell(collar_fn, 24, 5, 0.0055)
    crimson.add_shell(lambda u, v: (collar_fn(u, v)[0] - collar_fn(u, v)[1] * 0.003, -collar_fn(u, v)[1]), 20, 4, 0.002)
    gold.add_sweep(0.0038, [collar_fn(k / 24.0, 1.0)[0] + collar_fn(k / 24.0, 1.0)[1] * 0.005 for k in range(25)], sides=6)

    for sx in (-1.0, 1.0):
        def lapel_fn(u, v, side=sx):
            y = y_coat_top + (pelvis_y + 0.035 - y_coat_top) * v
            az0 = side * (0.26 + 0.22 * (1.0 - v))
            w_az = side * (0.36 * (1.0 - 0.65 * v))
            return body.torso_surface(y, az0 + w_az * u, lift=0.028 + 0.012 * u)

        ivory.add_shell(lapel_fn, 6, 10, 0.005)
        gold.add_sweep(0.0036, [lapel_fn(1.0, k / 10.0)[0] + lapel_fn(1.0, k / 10.0)[1] * 0.0055 for k in range(11)], sides=5)

    # Tailored ivory sleeves extending past elbow under forearm bracers
    add_male_full_sleeves(parts, body, sleeve_kind="ivory_brocade")

    # 3. Heavy Utility Belt + Brass Buckle + Glowing Cyan Vials + Aether Backpack!
    y_belt = pelvis_y + 0.012

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        return body.torso_surface(y_belt + 0.028 - 0.056 * v, az, lift=0.024)

    vest.add_shell(belt_fn, 36, 4, 0.0065, u_closed=True, uv_scale=(3.0, 1.0))
    gold.add_sweep(0.0040, [belt_fn(k / 36.0, 0.0)[0] + belt_fn(k / 36.0, 0.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    gold.add_sweep(0.0040, [belt_fn(k / 36.0, 1.0)[0] + belt_fn(k / 36.0, 1.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    pb, nb = body.torso_surface(y_belt, 0.0, lift=0.032)
    gold.add_box(pb, (0.034, 0.028, 0.010))
    bronze.add_box(pb + nb * 0.005, (0.022, 0.018, 0.008))

    add_aether_vials_and_pack(parts, body, y_belt, female=False)
    parts.extend([ivory, crimson, vest, gold, bronze])
    export_glb(out_glb, parts, body, tex_size=512)


def build_feldscher_female(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_forehead_goggles(parts, body)
    add_apothecary_pauldrons(parts, body, female=True)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="ivory_plate", trim_kind="antique_gold", glove_kind="dark_leather")
    add_thigh_high_heeled_boots(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")
    add_female_bustier_and_straps(parts, body, bodice_kind="ivory_brocade", strap_kind="dark_leather", trim_kind="antique_gold")
    y_belt = add_female_briefs_and_belt(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")

    knee_y = float(body.joint("shin_l")[1])
    ivory = PbrPart("ivory_brocade", double_sided=True)
    crimson = PbrPart("crimson_brocade", double_sided=True)
    gold = PbrPart("antique_gold")

    y_hem = knee_y - 0.22

    def coattail_fn(u, v):
        az = 0.90 + (2.0 * math.pi - 1.80) * u
        y_base = y_belt - 0.005
        scallop = -0.058 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.3)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, _ = body.torso_surface(y_base, az, lift=0.015)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.015 + 0.112 * (v ** 1.25) + 0.016 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    ivory.add_shell(coattail_fn, 32, 16, 0.0048, u_closed=False, uv_scale=(2.0, 1.5))
    crimson.add_shell(lambda u, v: (coattail_fn(u, v)[0] - coattail_fn(u, v)[1] * 0.0025, -coattail_fn(u, v)[1]), 28, 12, 0.0018, u_closed=False, uv_scale=(2.0, 1.5))
    gold.add_sweep(0.0040, [coattail_fn(k / 32.0, 1.0)[0] + coattail_fn(k / 32.0, 1.0)[1] * 0.005 for k in range(33)], sides=6)
    for u_e in (0.0, 1.0):
        gold.add_sweep(0.0038, [coattail_fn(u_e, k / 16.0)[0] + coattail_fn(u_e, k / 16.0)[1] * 0.005 for k in range(17)], sides=6)

    add_aether_vials_and_pack(parts, body, y_belt, female=True)
    parts.extend([ivory, crimson, gold])
    export_glb(out_glb, parts, body, tex_size=512)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_dir = os.path.join(root, "build", "outfit_reference")
    out_dir = os.path.join(root, "assets", "models", "outfits_pbr")
    os.makedirs(out_dir, exist_ok=True)
    build_feldscher_male(os.path.join(ref_dir, "body_feldscher_m.obj"), os.path.join(out_dir, "feldscher_m.glb"))
    build_feldscher_female(os.path.join(ref_dir, "body_feldscher_f.obj"), os.path.join(out_dir, "feldscher_f.glb"))


if __name__ == "__main__":
    main()

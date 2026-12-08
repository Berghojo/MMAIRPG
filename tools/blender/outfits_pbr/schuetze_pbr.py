"""Builds cohesive, form-fitted, UV-mapped PBR .glb outfits for Schuetze Male & Female (Option 1 concept art)."""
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


def add_ranger_hat(parts, body, female=False):
    h_idx = body.bone_idx["head"]
    hv = body.v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    front_z = float(hv[:, 2].max())
    back_z = float(hv[:, 2].min())
    cz = 0.5 * (front_z + back_z) - 0.008
    base_y = crown_y - (0.053 if female else 0.045)
    rx = 0.094 if female else 0.098
    rz = 0.108 if female else 0.114
    brim_r = 0.215 if female else 0.228
    h_crown = 0.105 if female else 0.112

    hat = PbrPart("dark_leather", rigid_bone="head")
    gold = PbrPart("antique_gold", rigid_bone="head")
    glow = PbrPart("aether_glow", rigid_bone="head")

    def brim_fn(u, v):
        a = 2.0 * math.pi * u
        sa, ca = math.sin(a), math.cos(a)
        r = 1.0 + v * ((brim_r / rx) - 1.0)
        x = rx * r * sa
        z = cz + rz * r * ca
        dip = -0.022 * (v ** 1.6) * (ca ** 2)
        curl = 0.020 * (v ** 2.1) * (sa ** 2)
        y = base_y + dip + curl
        return np.array([x, y, z], dtype=np.float32), np.array([0.0, 1.0, 0.0], dtype=np.float32)

    def crown_fn(u, v):
        a = 2.0 * math.pi * u
        sa, ca = math.sin(a), math.cos(a)
        taper = 1.02 - 0.18 * v - 0.08 * (v ** 2)
        pinch = 1.0 - 0.14 * max(0.0, ca) * (v ** 1.4) * (1.0 - abs(ca) ** 2)
        x = rx * taper * pinch * sa
        z = cz + rz * taper * pinch * ca
        y = base_y + h_crown * v - (0.012 * ((v - 0.82) / 0.18) * (1.0 - 0.6 * abs(ca)) if v > 0.82 else 0.0)
        return np.array([x, y, z], dtype=np.float32), np.array([sa, 0.18, ca], dtype=np.float32)

    def top_cap_fn(u, v):
        a = 2.0 * math.pi * u
        sa, ca = math.sin(a), math.cos(a)
        r = v * 0.78
        x = rx * r * sa
        z = cz + rz * r * ca
        y = base_y + h_crown - 0.010 + 0.005 * (1.0 - v * v) * (0.4 + 0.6 * abs(ca))
        return np.array([x, y, z], dtype=np.float32), np.array([0.0, 1.0, 0.0], dtype=np.float32)

    hat.add_shell(brim_fn, 36, 6, 0.005, u_closed=True, uv_scale=(2.0, 1.0))
    hat.add_shell(crown_fn, 36, 8, 0.005, u_closed=True, uv_scale=(2.0, 1.0))
    hat.add_shell(top_cap_fn, 24, 4, 0.004, u_closed=True, uv_scale=(1.0, 1.0))

    band_pts = [(rx * 1.03 * math.sin(2.0 * math.pi * k / 32), base_y + 0.014, cz + rz * 1.03 * math.cos(2.0 * math.pi * k / 32)) for k in range(32)]
    gold.add_sweep(0.010, band_pts, sides=8, closed=True, uv_repeat=4.0)
    brim_pts = [brim_fn(k / 36.0, 1.0)[0] for k in range(36)]
    gold.add_sweep(0.0036, brim_pts, sides=6, closed=True, uv_repeat=5.0)

    for sx in (-1.0, 1.0):
        ang = sx * 0.30
        gx = sx * 0.036
        gy = base_y + 0.032
        gz = cz + rz * 1.01 + 0.006
        ca, sa = math.cos(ang), math.sin(ang)
        R = np.array([[ca, 0, sa], [0, 1, 0], [-sa, 0, ca]], dtype=np.float32)
        ring_pts = []
        for k in range(18):
            th = 2.0 * math.pi * k / 18
            loc = np.array([0.019 * math.cos(th), 0.019 * math.sin(th), 0.010], dtype=np.float32)
            ring_pts.append(np.array([gx, gy, gz], dtype=np.float32) + R @ loc)
        gold.add_sweep(0.0048, ring_pts, sides=6, closed=True, uv_repeat=2.0)

        def lens_fn(u, v, gpos=(gx, gy, gz), rot=R):
            th = 2.0 * math.pi * u
            rad = 0.017 * v
            loc = np.array([rad * math.cos(th), rad * math.sin(th), 0.010 + 0.004 * (1.0 - v * v)], dtype=np.float32)
            n = rot @ np.array([0.0, 0.0, 1.0], dtype=np.float32)
            return np.array(gpos, dtype=np.float32) + rot @ loc, n

        glow.add_shell(lens_fn, 16, 4, 0.003, u_closed=True)
    gold.add_sweep(0.0038, [(-0.017, base_y + 0.032, cz + rz * 1.04), (0.0, base_y + 0.036, cz + rz * 1.08), (0.017, base_y + 0.032, cz + rz * 1.04)], sides=6)

    parts.extend([hat, gold, glow])


def add_fitted_pauldrons(parts, body, female=False):
    """Layered Gothic dark-bronze & gold-trimmed shoulder pauldrons hugging deltoids closely."""
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        ua = f"upperarm_{side_name}"
        fa = f"forearm_{side_name}"
        metal = PbrPart("dark_bronze", rigid_bone=ua)
        gold = PbrPart("antique_gold", rigid_bone=ua)

        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        r_cap = 0.074 if female else 0.104
        scale_y = 0.94 if female else 1.08

        def cap_pt(u, v, lift=0.0):
            alpha = math.radians(-18.0 + 122.0 * u)
            half_g = math.radians(54.0 + 10.0 * math.sin(math.pi * u) - 10.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            keel = (0.011 if female else 0.016) * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.6) ** 2 * math.sin(math.pi * u)
            flare = (0.015 if female else 0.022) * (sstep_f(0.65, 1.0, u) ** 1.6)
            r = r_cap + lift + keel + flare
            up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
            out = np.array([s, 0.0, 0.0], dtype=np.float32)
            fwd = np.array([0.0, 0.0, 1.0], dtype=np.float32)
            n = out * (math.sin(alpha) * math.cos(gamma)) + up * (math.cos(alpha) * math.cos(gamma) * scale_y) + fwd * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + np.array([s * (0.008 if female else 0.014), -0.008 if female else -0.008, -0.004], dtype=np.float32)
            return origin + n * r, n

        metal.add_shell(lambda u, v: cap_pt(u, v, 0.004), 18, 14, 0.0048)

        def lame_pt(u, v, lift=0.0):
            t = 0.18 + 0.25 * v
            ang = (2.0 * u - 1.0) * 1.50
            p, n = body.limb_surface(ua, fa, t, ang, lift=(0.010 if female else 0.016) + lift + 0.006 * v, side=s, filter_bones=(ua,))
            return p, n

        metal.add_shell(lambda u, v: lame_pt(u, v, 0.0), 14, 5, 0.0045)
        gold.add_sweep(0.0040, [cap_pt(1.0, k / 14.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 0.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 1.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0045, [cap_pt(0.05 + 0.90 * k / 12.0, 0.5, 0.012)[0] for k in range(13)], sides=6)
        gold.add_sweep(0.0034, [lame_pt(k / 12.0, 1.0, 0.0045)[0] for k in range(13)], sides=6)
        for v_r in (0.2, 0.35, 0.5, 0.65, 0.8):
            pr, nr = cap_pt(0.86, v_r, 0.009)
            gold.add_rivet(pr, nr, 0.0042, 0.003)
        parts.extend([metal, gold])


def build_schuetze_female(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_ranger_hat(parts, body, female=True)
    add_fitted_pauldrons(parts, body, female=True)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", glove_kind="dark_leather")
    add_thigh_high_heeled_boots(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")
    add_female_bustier_and_straps(parts, body, bodice_kind="oxblood_coat", strap_kind="dark_leather", trim_kind="antique_gold")
    y_belt = add_female_briefs_and_belt(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")

    gold = PbrPart("antique_gold")
    crimson = PbrPart("crimson_brocade", double_sided=True)
    coat = PbrPart("oxblood_coat", double_sided=True)

    y_hem = float(body.joint("shin_l")[1]) - 0.20

    def coattail_fn(u, v):
        az = 0.90 + (2.0 * math.pi - 1.80) * u
        y_base = y_belt - 0.005
        scallop = -0.055 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.3)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, n_hip = body.torso_surface(y_base, az, lift=0.015)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
        flare = 0.015 + 0.105 * (v ** 1.25) + 0.016 * math.sin(u * math.pi * 6.0) * v
        p = np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32)
        return p, np.array([dx, 0.08, dz], dtype=np.float32)

    coat.add_shell(coattail_fn, 32, 16, 0.0048, u_closed=False, uv_scale=(2.0, 1.5))
    crimson.add_shell(lambda u, v: (coattail_fn(u, v)[0] - coattail_fn(u, v)[1] * 0.0025, -coattail_fn(u, v)[1]), 28, 12, 0.0018, u_closed=False, uv_scale=(2.0, 1.5))
    gold.add_sweep(0.0040, [coattail_fn(k / 32.0, 1.0)[0] + coattail_fn(k / 32.0, 1.0)[1] * 0.005 for k in range(33)], sides=6, uv_repeat=5.0)
    for u_edge in (0.0, 1.0):
        gold.add_sweep(0.0038, [coattail_fn(u_edge, k / 16.0)[0] + coattail_fn(u_edge, k / 16.0)[1] * 0.005 for k in range(17)], sides=6, uv_repeat=3.0)

    parts.extend([gold, crimson, coat])
    export_glb(out_glb, parts, body, tex_size=512)


def build_schuetze_male(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_ranger_hat(parts, body, female=False)
    add_fitted_pauldrons(parts, body, female=False)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", glove_kind="dark_leather")
    add_male_armored_legs(parts, body, trouser_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold", heavy_cuisses=False)

    pelvis_y = float(body.joint("pelvis")[1])
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    knee_y = float(body.joint("shin_l")[1])

    vest = PbrPart("dark_leather")
    coat = PbrPart("oxblood_coat", double_sided=True)
    crimson = PbrPart("crimson_brocade", double_sided=True)
    gold = PbrPart("antique_gold")
    bronze = PbrPart("dark_bronze")

    def vest_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        v_neck = -0.068 * (max(0.0, math.cos(az)) ** 3.2)
        y_top = neck_y - 0.025 + v_neck
        y_bot = pelvis_y - 0.085
        y = y_top + (y_bot - y_top) * v
        return body.torso_surface(y, az, lift=0.007)

    vest.add_shell(vest_fn, 36, 14, 0.0045, u_closed=True, uv_scale=(2.0, 1.5))

    for sx in (-1.0, 1.0):
        pts = []
        for k in range(14):
            t = k / 13.0
            az = sx * (0.72 - 1.44 * t)
            y = neck_y - 0.045 + (pelvis_y + 0.015 - (neck_y - 0.045)) * t
            p, n = body.torso_surface(y, az, lift=0.015)
            pts.append(p)
        vest.add_sweep(0.011, pts, sides=6)
        gold.add_sweep(0.0032, [p + np.array([0.0, 0.0, 0.005], dtype=np.float32) for p in pts], sides=5)
    pm, nm = body.torso_surface(chest_y + 0.075, 0.0, lift=0.022)
    gold.add_rivet(pm, nm, 0.018, 0.008, sides=10)

    y_coat_top = neck_y - 0.028
    y_coat_hem = knee_y - 0.22

    def duster_fn(u, v):
        t_skirt = sstep_f(0.38, 1.0, v)
        open_angle = 0.24 + 0.24 * (1.0 - sstep_f(0.0, 0.32, v)) + 0.44 * (t_skirt ** 0.9)
        az = open_angle + (2.0 * math.pi - 2.0 * open_angle) * u
        scallop = -0.052 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.3) * t_skirt
        y = y_coat_top + (y_coat_hem + scallop - y_coat_top) * v
        y_split = pelvis_y - 0.05
        if y >= y_split:
            p, n = body.torso_surface(y, az, lift=0.016 + 0.012 * sstep_f(0.30, 0.50, v))
            return p, n
        p_hip, _ = body.torso_surface(y_split, az, lift=0.028)
        cz = body.torso_center_z(y_split)
        dx, dz = math.sin(az), math.cos(az)
        r_hip = math.hypot(p_hip[0], p_hip[2] - cz)
        f_t = max(0.0, (y_split - y) / max(0.1, y_split - y_coat_hem))
        flare = 0.145 * (f_t ** 1.15) + 0.016 * math.sin(u * math.pi * 6.0) * f_t
        return np.array([dx * (r_hip + flare), y, cz + dz * (r_hip + flare)], dtype=np.float32), np.array([dx, 0.06, dz], dtype=np.float32)

    coat.add_shell(duster_fn, 38, 22, 0.0055, u_closed=False, uv_scale=(2.5, 2.0))
    crimson.add_shell(lambda u, v: (duster_fn(u, v)[0] - duster_fn(u, v)[1] * 0.0028, -duster_fn(u, v)[1]), 30, 16, 0.002, u_closed=False, uv_scale=(2.5, 2.0))
    gold.add_sweep(0.0046, [duster_fn(k / 38.0, 1.0)[0] + duster_fn(k / 38.0, 1.0)[1] * 0.0058 for k in range(39)], sides=6, uv_repeat=6.0)
    for u_e in (0.0, 1.0):
        gold.add_sweep(0.0044, [duster_fn(u_e, k / 22.0)[0] + duster_fn(u_e, k / 22.0)[1] * 0.0058 for k in range(23)], sides=6, uv_repeat=4.0)

    def collar_fn(u, v):
        az = 0.42 + (2.0 * math.pi - 0.84) * u
        return body.torso_surface(y_coat_top, az, lift=0.022 + 0.018 * v)[0] + np.array([0.0, 0.058 * v, 0.0], dtype=np.float32), np.array([math.sin(az), 0.15, math.cos(az)], dtype=np.float32)

    coat.add_shell(collar_fn, 24, 5, 0.0055)
    gold.add_sweep(0.0038, [collar_fn(k / 24.0, 1.0)[0] + collar_fn(k / 24.0, 1.0)[1] * 0.005 for k in range(25)], sides=6)

    for sx in (-1.0, 1.0):
        def lapel_fn(u, v, side=sx):
            t_y = v
            y = y_coat_top + (pelvis_y + 0.035 - y_coat_top) * t_y
            az0 = side * (0.24 + 0.22 * (1.0 - t_y))
            w_az = side * (0.36 * (1.0 - 0.65 * t_y))
            az = az0 + w_az * u
            return body.torso_surface(y, az, lift=0.028 + 0.012 * u)

        coat.add_shell(lapel_fn, 6, 10, 0.005)
        gold.add_sweep(0.0036, [lapel_fn(1.0, k / 10.0)[0] + lapel_fn(1.0, k / 10.0)[1] * 0.0055 for k in range(11)], sides=5)

    add_male_full_sleeves(parts, body, sleeve_kind="oxblood_coat")

    y_belt = pelvis_y + 0.012

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        y = y_belt + 0.028 - 0.056 * v
        return body.torso_surface(y, az, lift=0.024)

    vest.add_shell(belt_fn, 36, 4, 0.0065, u_closed=True, uv_scale=(3.0, 1.0))
    gold.add_sweep(0.0040, [belt_fn(k / 36.0, 0.0)[0] + belt_fn(k / 36.0, 0.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    gold.add_sweep(0.0040, [belt_fn(k / 36.0, 1.0)[0] + belt_fn(k / 36.0, 1.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    pb, nb = body.torso_surface(y_belt, 0.0, lift=0.032)
    gold.add_box(pb, (0.034, 0.028, 0.010))
    bronze.add_box(pb + nb * 0.005, (0.022, 0.018, 0.008))

    for az_p in (-1.35, -0.78, 0.78, 1.35):
        pp, np_v = body.torso_surface(y_belt - 0.015, az_p, lift=0.030)
        tx = np.array([math.cos(az_p), 0.0, -math.sin(az_p)], dtype=np.float32)
        R = np.column_stack([tx, np.array([0.0, 1.0, 0.0], dtype=np.float32), np_v])
        vest.add_box(pp, (0.024, 0.030, 0.014), basis=R)
        gold.add_rivet(pp + np_v * 0.015, np_v, 0.0052, 0.0035)

    parts.extend([vest, coat, crimson, gold, bronze])
    export_glb(out_glb, parts, body, tex_size=512)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_dir = os.path.join(root, "build", "outfit_reference")
    out_dir = os.path.join(root, "assets", "models", "outfits_pbr")
    os.makedirs(out_dir, exist_ok=True)
    build_schuetze_female(os.path.join(ref_dir, "body_schuetze_f.obj"), os.path.join(out_dir, "schuetze_f.glb"))
    build_schuetze_male(os.path.join(ref_dir, "body_schuetze_m.obj"), os.path.join(out_dir, "schuetze_m.glb"))


if __name__ == "__main__":
    main()

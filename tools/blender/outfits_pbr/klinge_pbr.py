"""Builds cohesive, form-fitted, UV-mapped PBR .glb outfits for Klinge Male & Female (Option 1 concept art)."""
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


def add_blade_pauldrons(parts, body, female=False):
    """Sharp blade-crested layered Gothic assassin pauldrons (dark_bronze + antique_gold)."""
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        ua = f"upperarm_{side_name}"
        fa = f"forearm_{side_name}"
        metal = PbrPart("dark_bronze", rigid_bone=ua)
        gold = PbrPart("antique_gold", rigid_bone=ua)

        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        r_cap = 0.072 if female else 0.098

        def cap_pt(u, v, lift=0.0):
            alpha = math.radians(-22.0 + 118.0 * u)
            half_g = math.radians(50.0 + 10.0 * math.sin(math.pi * u) - 10.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            keel = (0.018 if female else 0.024) * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.65) ** 2 * (0.35 + 0.65 * math.sin(math.pi * u))
            spike = (0.022 if female else 0.032) * (sstep_f(0.55, 1.0, u) ** 1.6) * (max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.3))
            r = r_cap + lift + keel + spike
            up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
            out = np.array([s, 0.0, 0.0], dtype=np.float32)
            fwd = np.array([0.0, 0.0, 1.0], dtype=np.float32)
            n = out * (math.sin(alpha) * math.cos(gamma)) + up * (math.cos(alpha) * math.cos(gamma)) + fwd * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + np.array([s * (0.008 if female else 0.014), -0.006 if female else 0.006, -0.004], dtype=np.float32)
            return origin + n * r, n

        metal.add_shell(lambda u, v: cap_pt(u, v, 0.004), 20, 14, 0.0048)
        gold.add_sweep(0.0042, [cap_pt(1.0, k / 14.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 0.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0038, [cap_pt(k / 14.0, 1.0, 0.009)[0] for k in range(15)], sides=6)
        gold.add_sweep(0.0052, [cap_pt(0.02 + 0.96 * k / 14.0, 0.5, 0.013)[0] for k in range(15)], sides=6)

        def lame_pt(u, v):
            t = 0.16 + 0.28 * v
            ang = (2.0 * u - 1.0) * 1.48
            keel = 0.009 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.6) ** 2
            return body.limb_surface(ua, fa, t, ang, lift=0.008 + 0.007 * v + keel, side=s, filter_bones=(ua,))

        metal.add_shell(lame_pt, 14, 5, 0.0044)
        gold.add_sweep(0.0034, [lame_pt(k / 12.0, 1.0)[0] + lame_pt(k / 12.0, 1.0)[1] * 0.0045 for k in range(13)], sides=6)
        for v_r in (0.22, 0.5, 0.78):
            pr, nr = cap_pt(0.84, v_r, 0.009)
            gold.add_rivet(pr, nr, 0.0044, 0.0032)
        parts.extend([metal, gold])


def build_klinge_male(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_blade_pauldrons(parts, body, female=False)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", glove_kind="dark_leather")
    add_male_armored_legs(parts, body, trouser_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold", heavy_cuisses=False)

    pelvis_y = float(body.joint("pelvis")[1])
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    knee_y = float(body.joint("shin_l")[1])

    leather = PbrPart("dark_leather")
    bronze = PbrPart("dark_bronze")
    crimson = PbrPart("crimson_brocade", double_sided=True)
    gold = PbrPart("antique_gold")

    # 1. Fitted Dark-Leather & Blackened-Bronze Gothic Brigandine Doublet (NO chest dial!)
    y_top = neck_y - 0.025
    y_bot = pelvis_y - 0.075

    def doublet_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        y = y_top + (y_bot - y_top) * v
        return body.torso_surface(y, az, lift=0.009)

    leather.add_shell(doublet_fn, 38, 16, 0.0048, u_closed=True, uv_scale=(2.0, 1.5))

    # Segmented blackened-bronze chest & rib brigandine plates over the leather doublet
    def chest_plate_fn(u, v):
        az = (2.0 * u - 1.0) * 1.15
        y = (neck_y - 0.055) + (pelvis_y + 0.045 - (neck_y - 0.055)) * v
        keel = 0.010 * max(0.0, 1.0 - abs(az) / 0.55) ** 2 * math.sin(math.pi * v)
        lame = 0.004 * math.sin(v * math.pi * 5.0)
        return body.torso_surface(y, az, lift=0.016 + keel + lame)

    bronze.add_shell(chest_plate_fn, 22, 12, 0.0048)
    gold.add_sweep(0.0038, [chest_plate_fn(0.5, k / 12.0)[0] + chest_plate_fn(0.5, k / 12.0)[1] * 0.0055 for k in range(13)], sides=5)
    gold.add_sweep(0.0036, [chest_plate_fn(k / 22.0, 1.0)[0] + chest_plate_fn(k / 22.0, 1.0)[1] * 0.0055 for k in range(23)], sides=5)

    # Brass-studded diagonal cross-chest assassin harness straps
    for sx in (-1.0, 1.0):
        pts = []
        for k in range(14):
            t = k / 13.0
            az = sx * (0.76 - 1.52 * t)
            y = (neck_y - 0.045) + (pelvis_y + 0.025 - (neck_y - 0.045)) * t
            p, n = body.torso_surface(y, az, lift=0.022)
            pts.append(p)
            if k in (2, 5, 8, 11):
                gold.add_rivet(p + n * 0.008, n, 0.0055, 0.0038)
        leather.add_sweep(0.011, pts, sides=6)

    # 2. Iconic Thick Draped Crimson Assassin Neck-Scarf wrapping collarbone & throat!
    def scarf_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        front = max(0.0, math.cos(az))
        y_hi = neck_y + 0.022 - 0.018 * (front ** 1.5)
        y_lo = neck_y - 0.072 - 0.055 * (front ** 2.2)
        y = y_hi + (y_lo - y_hi) * v
        fold = 0.012 * math.sin(v * math.pi * 3.0 + az * 1.5) + 0.016 * (front ** 1.6) * math.sin(v * math.pi)
        return body.torso_surface(y, az, lift=0.022 + fold)

    crimson.add_shell(scarf_fn, 36, 10, 0.0065, u_closed=True, uv_scale=(2.5, 1.0))
    gold.add_sweep(0.0032, [scarf_fn(k / 36.0, 1.0)[0] + scarf_fn(k / 36.0, 1.0)[1] * 0.006 for k in range(36)], sides=5, closed=True)

    # Fitted dark-leather sleeves connecting pauldrons smoothly over elbows into forearm bracers
    add_male_full_sleeves(parts, body, sleeve_kind="dark_leather")

    # 3. Wide Studded Utility Belt + Dramatic Crimson & Dark-Leather Split Assassin Hip Sashes!
    y_belt = pelvis_y + 0.008

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        return body.torso_surface(y_belt + 0.028 - 0.056 * v, az, lift=0.022)

    leather.add_shell(belt_fn, 36, 4, 0.0065, u_closed=True, uv_scale=(3.0, 1.0))
    gold.add_sweep(0.0042, [belt_fn(k / 36.0, 0.0)[0] + belt_fn(k / 36.0, 0.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    gold.add_sweep(0.0042, [belt_fn(k / 36.0, 1.0)[0] + belt_fn(k / 36.0, 1.0)[1] * 0.007 for k in range(36)], sides=6, closed=True)
    pb, nb = body.torso_surface(y_belt, 0.0, lift=0.030)
    gold.add_box(pb, (0.036, 0.028, 0.010))
    bronze.add_box(pb + nb * 0.005, (0.022, 0.018, 0.008))

    # Layered dark-leather hip tassets + sweeping crimson assassin split tails
    y_hem = knee_y - 0.18
    for az_c, width, ln, mat_part in (
        (-1.20, 0.42, 0.44, leather),
        (1.20, 0.42, 0.44, leather),
        (-0.58, 0.30, 0.32, bronze),
        (0.58, 0.30, 0.32, bronze),
    ):
        def panel_fn(u, v, c=az_c, w=width, length=ln):
            az = c + (2.0 * u - 1.0) * w
            point = -0.055 * (1.0 - abs(2.0 * u - 1.0)) * v
            y = y_belt - 0.020 - length * v + point
            p_hip, _ = body.torso_surface(y_belt - 0.020, az, lift=0.022)
            cz = body.torso_center_z(y_belt - 0.020)
            dx, dz = math.sin(az), math.cos(az)
            r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.016 + 0.068 * (v ** 1.15)
            return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.10, dz], dtype=np.float32)

        mat_part.add_shell(panel_fn, 10, 10, 0.0048)
        gold.add_sweep(0.0034, [panel_fn(k / 10.0, 1.0)[0] + panel_fn(k / 10.0, 1.0)[1] * 0.005 for k in range(11)], sides=5)

    def crimson_tail_fn(u, v):
        az = 0.85 + (2.0 * math.pi - 1.70) * u
        y_base = y_belt - 0.010
        scallop = -0.065 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.2)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, _ = body.torso_surface(y_base, az, lift=0.016)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.014 + 0.105 * (v ** 1.2) + 0.015 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    crimson.add_shell(crimson_tail_fn, 30, 14, 0.0045, u_closed=False, uv_scale=(2.0, 1.5))
    gold.add_sweep(0.0038, [crimson_tail_fn(k / 30.0, 1.0)[0] + crimson_tail_fn(k / 30.0, 1.0)[1] * 0.005 for k in range(31)], sides=6)

    parts.extend([leather, bronze, crimson, gold])
    export_glb(out_glb, parts, body, tex_size=512)


def build_klinge_female(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_blade_pauldrons(parts, body, female=True)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", glove_kind="dark_leather")
    add_thigh_high_heeled_boots(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")
    add_female_bustier_and_straps(parts, body, bodice_kind="dark_leather", strap_kind="dark_leather",
                                  trim_kind="antique_gold", plunge_depth=0.078, add_choker_kind="crimson_brocade")
    y_belt = add_female_briefs_and_belt(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")

    knee_y = float(body.joint("shin_l")[1])
    leather = PbrPart("dark_leather")
    crimson = PbrPart("crimson_brocade", double_sided=True)
    gold = PbrPart("antique_gold")

    y_hem = knee_y - 0.20

    def sash_fn(u, v):
        az = 0.88 + (2.0 * math.pi - 1.76) * u
        y_base = y_belt - 0.005
        scallop = -0.068 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.2)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, _ = body.torso_surface(y_base, az, lift=0.015)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.015 + 0.105 * (v ** 1.25) + 0.016 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    leather.add_shell(sash_fn, 32, 16, 0.0046, u_closed=False, uv_scale=(2.0, 1.5))
    crimson.add_shell(lambda u, v: (sash_fn(u, v)[0] - sash_fn(u, v)[1] * 0.0025, -sash_fn(u, v)[1]), 28, 12, 0.0020, u_closed=False, uv_scale=(2.0, 1.5))
    gold.add_sweep(0.0040, [sash_fn(k / 32.0, 1.0)[0] + sash_fn(k / 32.0, 1.0)[1] * 0.005 for k in range(33)], sides=6)
    for u_e in (0.0, 1.0):
        gold.add_sweep(0.0038, [sash_fn(u_e, k / 16.0)[0] + sash_fn(u_e, k / 16.0)[1] * 0.005 for k in range(17)], sides=6)

    parts.extend([leather, crimson, gold])
    export_glb(out_glb, parts, body, tex_size=512)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_dir = os.path.join(root, "build", "outfit_reference")
    out_dir = os.path.join(root, "assets", "models", "outfits_pbr")
    os.makedirs(out_dir, exist_ok=True)
    build_klinge_male(os.path.join(ref_dir, "body_klinge_m.obj"), os.path.join(out_dir, "klinge_m.glb"))
    build_klinge_female(os.path.join(ref_dir, "body_klinge_f.obj"), os.path.join(out_dir, "klinge_f.glb"))


if __name__ == "__main__":
    main()

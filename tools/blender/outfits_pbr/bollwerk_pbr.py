"""Builds cohesive, form-fitted, UV-mapped PBR .glb outfits for Bollwerk Male & Female (Option 1 concept art)."""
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


def add_vanguard_war_helm(parts, body):
    """Open-faced Gothic crested dark-bronze war-helm matching Option 1 classes_lineup_ingame.png."""
    h_idx = body.bone_idx["head"]
    hv = body.v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    chin_y = float(hv[:, 1].min())
    front_z = float(hv[:, 2].max())
    back_z = float(hv[:, 2].min())
    cz = 0.5 * (front_z + back_z) - 0.008
    brow_y = crown_y - 0.072
    rx = 0.096
    rz = 0.114

    metal = PbrPart("dark_bronze", rigid_bone="head")
    gold = PbrPart("antique_gold", rigid_bone="head")

    def dome_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        sa, ca = math.sin(az), math.cos(az)
        face_open = max(0.0, ca)
        cheek_dip = -0.052 * math.exp(-((abs(az) - 0.88) / 0.42) ** 2)
        nape_dip = -0.055 * max(0.0, -ca) ** 1.4
        brow_peak = -0.028 * (face_open ** 4.0)
        y0 = brow_y + 0.012 * face_open + cheek_dip + nape_dip + brow_peak
        y1 = crown_y + 0.036
        y = y0 + (y1 - y0) * (math.sin(v * math.pi * 0.5) ** 0.88)
        r_fac = (math.cos(v * math.pi * 0.5) ** 0.82) * (1.0 - 0.14 * v)
        keel = 0.018 * (max(0.0, 1.0 - abs(sa) * 3.0) ** 2) * math.sin(v * math.pi)
        x = rx * (r_fac * 1.02 + 0.01) * sa
        z = cz + rz * (r_fac * 1.02 + 0.01) * ca + keel * (1.0 if ca >= 0 else -0.6)
        return np.array([x, y, z], dtype=np.float32), np.array([sa * r_fac, math.sin(v * math.pi * 0.5), ca * r_fac], dtype=np.float32)

    metal.add_shell(dome_fn, 36, 12, 0.0055, u_closed=True, uv_scale=(2.0, 1.0))
    gold.add_sweep(0.0046, [dome_fn(k / 36.0, 0.04)[0] + dome_fn(k / 36.0, 0.04)[1] * 0.0055 for k in range(36)], sides=6, closed=True)
    crest_pts = []
    for k in range(18):
        t = k / 17.0
        ang = -0.52 + 2.35 * t
        y = brow_y + 0.012 + (crown_y - brow_y + 0.068) * math.sin(max(0.0, math.pi * (0.12 + 0.82 * t)))
        z = cz + (rz + 0.024) * math.cos(ang)
        crest_pts.append((0.0, y, z))
    gold.add_sweep(0.0105, crest_pts, sides=6)

    # Swept Gothic cheek guards framing jawline
    for sx in (-1.0, 1.0):
        def cheek_fn(u, v, side=sx):
            az = side * (0.62 + 0.70 * u)
            y_top = brow_y - 0.005
            y_bot = chin_y + 0.036 + 0.022 * u
            y = y_top + (y_bot - y_top) * v
            r_in = 1.0 - 0.14 * v
            return np.array([rx * 1.02 * r_in * math.sin(az), y, cz + rz * 1.00 * r_in * math.cos(az)], dtype=np.float32), np.array([math.sin(az), -0.1, math.cos(az)], dtype=np.float32)

        metal.add_shell(cheek_fn, 8, 6, 0.0045)
        gold.add_sweep(0.0034, [cheek_fn(0.0, k / 6.0)[0] + cheek_fn(0.0, k / 6.0)[1] * 0.0045 for k in range(7)], sides=5)

    parts.extend([metal, gold])


def add_valkyrie_circlet(parts, body):
    """Subtle ornate antique-gold Valkyrie winged tiara with small cyan gem (no helmet bulk!)."""
    h_idx = body.bone_idx["head"]
    hv = body.v[body.j_idx[:, 0] == h_idx]
    crown_y = float(hv[:, 1].max())
    front_z = float(hv[:, 2].max())
    back_z = float(hv[:, 2].min())
    cz = 0.5 * (front_z + back_z) - 0.006
    brow_y = crown_y - 0.056
    rx = 0.088
    rz = 0.102

    gold = PbrPart("antique_gold", rigid_bone="head")
    glow = PbrPart("aether_glow", rigid_bone="head")

    band = []
    for k in range(21):
        t = k / 20.0
        az = -1.65 + 3.30 * t
        peak = 0.016 * math.exp(-((az / 0.25) ** 2)) + 0.012 * math.exp(-(((abs(az) - 0.72) / 0.22) ** 2))
        band.append((rx * math.sin(az), brow_y + peak, cz + rz * math.cos(az)))
    gold.add_sweep(0.0046, band, sides=6)

    for sx in (-1.0, 1.0):
        wing = []
        for k in range(8):
            t = k / 7.0
            az = sx * (0.75 + 0.72 * t)
            wing.append(((rx + 0.012 * t) * math.sin(az), brow_y + 0.008 + 0.036 * (t ** 1.2), cz + (rz + 0.006 * t) * math.cos(az)))
        gold.add_sweep(0.0042, wing, sides=5)
    glow.add_rivet((0.0, brow_y + 0.016, cz + rz + 0.005), (0.0, 0.15, 1.0), 0.008, 0.006, sides=6)
    parts.extend([gold, glow])


def add_towering_gothic_pauldrons(parts, body, female=False):
    """Massive upturned fluted Gothic pauldrons matching Bollwerk M & F in classes_lineup_ingame.png."""
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        ua = f"upperarm_{side_name}"
        fa = f"forearm_{side_name}"
        metal = PbrPart("dark_bronze", rigid_bone=ua)
        gold = PbrPart("antique_gold", rigid_bone=ua)

        a, L, ax, ay, az_v = body.limb_frame(ua, fa, s)
        r_cap = 0.082 if female else 0.128
        wing_h = 0.042 if female else 0.088

        def main_cap(u, v, lift=0.0):
            # u: inner-upturned crest (0) -> outer shoulder flare (1), v: back (0) -> front (1)
            alpha = math.radians((-28.0 if not female else -20.0) + 122.0 * u)
            half_g = math.radians((56.0 if female else 64.0) + 12.0 * math.sin(math.pi * u) - 10.0 * (u ** 2))
            gamma = (2.0 * v - 1.0) * half_g
            keel = (0.014 if female else 0.024) * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.55) ** 2 * math.sin(math.pi * u)
            upturn = wing_h * ((1.0 - u) ** 2.2) * (0.45 + 0.55 * max(0.0, 1.0 - abs(2.0 * v - 1.0) * 1.4))
            flare = (0.018 if female else 0.030) * (sstep_f(0.62, 1.0, u) ** 1.5)
            r = r_cap + lift + keel + flare
            up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
            out = np.array([s, 0.0, 0.0], dtype=np.float32)
            fwd = np.array([0.0, 0.0, 1.0], dtype=np.float32)
            n = out * (math.sin(alpha) * math.cos(gamma)) + up * (math.cos(alpha) * math.cos(gamma) * 1.08) + fwd * math.sin(gamma)
            n /= max(float(np.linalg.norm(n)), 1e-6)
            origin = a + np.array([s * (0.012 if female else 0.022), -0.004 if female else 0.014, -0.004], dtype=np.float32)
            p = origin + n * r + np.array([0.0, upturn, 0.0], dtype=np.float32)
            return p, n

        metal.add_shell(lambda u, v: main_cap(u, v, 0.005), 22, 16, 0.0065 if not female else 0.005)
        gold.add_sweep(0.0052 if not female else 0.0042, [main_cap(0.0, k / 16.0, 0.010)[0] for k in range(17)], sides=6)
        gold.add_sweep(0.0052 if not female else 0.0042, [main_cap(1.0, k / 16.0, 0.010)[0] for k in range(17)], sides=6)
        gold.add_sweep(0.0046 if not female else 0.0038, [main_cap(k / 16.0, 0.0, 0.010)[0] for k in range(17)], sides=6)
        gold.add_sweep(0.0046 if not female else 0.0038, [main_cap(k / 16.0, 1.0, 0.010)[0] for k in range(17)], sides=6)
        gold.add_sweep(0.0058 if not female else 0.0046, [main_cap(0.04 + 0.92 * k / 14.0, 0.5, 0.014)[0] for k in range(15)], sides=6)

        # Two overlapping scalloped Gothic lower lames stepping down the upper arm
        for li, (t0, t1, extra) in enumerate(((0.18, 0.42, 0.014), (0.36, 0.60, 0.010)) if not female else ((0.18, 0.40, 0.009),)):
            def lame_fn(u, v, a0=t0, a1=t1, ex=extra):
                t = a0 + (a1 - a0) * v
                ang = (2.0 * u - 1.0) * 1.55
                keel = 0.008 * max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.5) ** 2
                return body.limb_surface(ua, fa, t, ang, lift=ex + 0.006 * v + keel, side=s, filter_bones=(ua,))

            metal.add_shell(lame_fn, 16, 6, 0.005)
            gold.add_sweep(0.0038, [lame_fn(k / 14.0, 1.0)[0] + lame_fn(k / 14.0, 1.0)[1] * 0.005 for k in range(15)], sides=6)

        for v_r in (0.2, 0.35, 0.5, 0.65, 0.8):
            pr, nr = main_cap(0.86, v_r, 0.011)
            gold.add_rivet(pr, nr, 0.0055 if not female else 0.0042, 0.0038)
        parts.extend([metal, gold])


def build_bollwerk_male(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_vanguard_war_helm(parts, body)
    add_towering_gothic_pauldrons(parts, body, female=False)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", armored_gauntlet=True)
    add_male_armored_legs(parts, body, trouser_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold", heavy_cuisses=True)

    pelvis_y = float(body.joint("pelvis")[1])
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])
    knee_y = float(body.joint("shin_l")[1])

    metal = PbrPart("dark_bronze")
    gold = PbrPart("antique_gold")
    dark = PbrPart("dark_leather")
    cloth = PbrPart("dark_cloth", double_sided=True)
    glow = PbrPart("aether_glow")

    # 1. Sculpted Heroic Gothic Plate Cuirass + Fluted Sternum Ridge + Glowing Cyan Aether Gem!
    y_top = neck_y - 0.025
    y_bot = pelvis_y - 0.045

    def cuirass_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        front = max(0.0, math.cos(az))
        y = y_top + (y_bot - y_top) * v
        # Sculpted chest projection + central Gothic keel + cinched waist taper
        chest_bulge = 0.026 * math.sin(math.pi * min(1.0, v / 0.68)) * (front ** 0.9)
        keel = 0.014 * (front ** 4.5) * math.sin(math.pi * v)
        lame_step = 0.005 * math.sin(v * math.pi * 6.0) * sstep_f(0.48, 1.0, v)
        return body.torso_surface(y, az, lift=0.014 + chest_bulge + keel + lame_step)

    metal.add_shell(cuirass_fn, 42, 20, 0.0065, u_closed=True, uv_scale=(2.0, 1.5))
    # Antique-gold filigree chest V-ribs, collar trim, waist trim & vertical sternum crest
    gold.add_sweep(0.0052, [cuirass_fn(k / 42.0, 0.02)[0] + cuirass_fn(k / 42.0, 0.02)[1] * 0.007 for k in range(42)], sides=6, closed=True)
    gold.add_sweep(0.0050, [cuirass_fn(k / 42.0, 0.96)[0] + cuirass_fn(k / 42.0, 0.96)[1] * 0.007 for k in range(42)], sides=6, closed=True)
    gold.add_sweep(0.0046, [cuirass_fn(0.5, k / 16.0)[0] + cuirass_fn(0.5, k / 16.0)[1] * 0.0075 for k in range(17)], sides=6)
    for sx in (-1.0, 1.0):
        v_rib = [cuirass_fn(0.5 + sx * (0.14 - 0.10 * (k / 12.0)), 0.08 + 0.56 * (k / 12.0))[0] +
                 cuirass_fn(0.5 + sx * (0.14 - 0.10 * (k / 12.0)), 0.08 + 0.56 * (k / 12.0))[1] * 0.0075 for k in range(13)]
        gold.add_sweep(0.0044, v_rib, sides=6)

    # High armored Gothic gorget collar protecting lower neck/clavicles
    def gorget_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        p, n = body.torso_surface(y_top, az, lift=0.022 + 0.010 * v)
        return p + np.array([0.0, 0.056 * v, 0.0], dtype=np.float32), n

    metal.add_shell(gorget_fn, 32, 5, 0.0055, u_closed=True)
    gold.add_sweep(0.0044, [gorget_fn(k / 32.0, 1.0)[0] + gorget_fn(k / 32.0, 1.0)[1] * 0.0055 for k in range(32)], sides=6, closed=True)

    # Iconic glowing cyan Aether sternum gem + ornate antique-gold bezel!
    pg, ng = cuirass_fn(0.5, 0.27)
    pg_out = pg + ng * 0.011
    gold.add_rivet(pg_out, ng, 0.032, 0.012, sides=8)
    glow.add_rivet(pg_out + ng * 0.007, ng, 0.021, 0.014, sides=6)

    # Armored upper-arm rerebraces & elbow couters bridging pauldrons to gauntlets
    add_male_full_sleeves(parts, body, sleeve_kind="dark_leather")
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        ua, fa = f"upperarm_{side_name}", f"forearm_{side_name}"
        metal.add_shell(lambda u, v, u_a=ua, f_a=fa, sd=s: body.limb_surface(u_a, f_a, 0.45 + 0.45 * v, (2.0 * u - 1.0) * 1.45, lift=0.015, side=sd, filter_bones=(u_a,)), 14, 6, 0.005)

    # 2. Heavy Gothic Cog-Buckle Belt + Layered Fluted Hip Tassets + Dark Split War-Skirt!
    y_belt = pelvis_y - 0.005

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.024 * max(0.0, math.cos(az)) ** 2
        y = y_belt + 0.032 - 0.064 * v + dip
        return body.torso_surface(y, az, lift=0.026)

    dark.add_shell(belt_fn, 38, 4, 0.007, u_closed=True, uv_scale=(3.0, 1.0))
    gold.add_sweep(0.0046, [belt_fn(k / 38.0, 0.0)[0] + belt_fn(k / 38.0, 0.0)[1] * 0.0075 for k in range(38)], sides=6, closed=True)
    gold.add_sweep(0.0046, [belt_fn(k / 38.0, 1.0)[0] + belt_fn(k / 38.0, 1.0)[1] * 0.0075 for k in range(38)], sides=6, closed=True)
    pb, nb = body.torso_surface(y_belt - 0.020, 0.0, lift=0.036)
    gold.add_rivet(pb, nb, 0.044, 0.014, sides=10)
    metal.add_rivet(pb + nb * 0.008, nb, 0.026, 0.010, sides=8)

    # Fluted Gothic side & front hip tassets (5 overlapping segmented armor skirts)
    for az_c, width, length in ((-1.25, 0.46, 0.30), (-0.52, 0.36, 0.27), (0.0, 0.28, 0.28), (0.52, 0.36, 0.27), (1.25, 0.46, 0.30)):
        def tasset_fn(u, v, c=az_c, w=width, ln=length):
            az = c + (2.0 * u - 1.0) * w
            y = y_belt - 0.024 - ln * v - 0.022 * (1.0 - abs(2.0 * u - 1.0)) * v
            p_hip, _ = body.torso_surface(y_belt - 0.024, az, lift=0.028)
            cz = body.torso_center_z(y_belt - 0.024)
            dx, dz = math.sin(az), math.cos(az)
            r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.052 * (v ** 1.15) + 0.008 * math.sin(v * math.pi * 4.0)
            return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.12, dz], dtype=np.float32)

        metal.add_shell(tasset_fn, 10, 8, 0.0052)
        gold.add_sweep(0.0038, [tasset_fn(k / 10.0, 1.0)[0] + tasset_fn(k / 10.0, 1.0)[1] * 0.0055 for k in range(11)], sides=5)

    # Heavy dark-cloth Gothic war-skirt & shoulder-mantle cape sweeping behind legs
    y_hem = knee_y - 0.24

    def warskirt_fn(u, v):
        az = 0.95 + (2.0 * math.pi - 1.90) * u
        y_base = y_belt - 0.010
        scallop = -0.050 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.2)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, _ = body.torso_surface(y_base, az, lift=0.022)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.018 + 0.135 * (v ** 1.2) + 0.018 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    cloth.add_shell(warskirt_fn, 32, 16, 0.005, u_closed=False, uv_scale=(2.0, 2.0))
    gold.add_sweep(0.0044, [warskirt_fn(k / 32.0, 1.0)[0] + warskirt_fn(k / 32.0, 1.0)[1] * 0.0055 for k in range(33)], sides=6)

    parts.extend([metal, gold, dark, cloth, glow])
    export_glb(out_glb, parts, body, tex_size=512)


def build_bollwerk_female(ref_obj, out_glb):
    body = RefBody(ref_obj)
    parts = []
    add_valkyrie_circlet(parts, body)
    add_towering_gothic_pauldrons(parts, body, female=True)
    add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold", armored_gauntlet=True)
    add_thigh_high_heeled_boots(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")
    add_female_bustier_and_straps(parts, body, bodice_kind="dark_bronze", strap_kind="dark_bronze",
                                  trim_kind="antique_gold", lift=0.0070, plunge_depth=0.070, add_sternum_gem=True)
    y_belt = add_female_briefs_and_belt(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold")

    knee_y = float(body.joint("shin_l")[1])
    gold = PbrPart("antique_gold")
    cloth = PbrPart("dark_cloth", double_sided=True)

    y_hem = knee_y - 0.22

    def f_skirt_fn(u, v):
        az = 0.90 + (2.0 * math.pi - 1.80) * u
        y_base = y_belt - 0.005
        scallop = -0.060 * (abs(math.sin((az - math.pi) * 2.5)) ** 1.25)
        y = y_base + (y_hem + scallop - y_base) * v
        p_hip, _ = body.torso_surface(y_base, az, lift=0.015)
        cz = body.torso_center_z(y_base)
        dx, dz = math.sin(az), math.cos(az)
        r = math.hypot(p_hip[0], p_hip[2] - cz) + 0.015 + 0.115 * (v ** 1.25) + 0.016 * math.sin(u * math.pi * 6.0) * v
        return np.array([dx * r, y, cz + dz * r], dtype=np.float32), np.array([dx, 0.08, dz], dtype=np.float32)

    cloth.add_shell(f_skirt_fn, 32, 16, 0.0048, u_closed=False, uv_scale=(2.0, 1.5))
    gold.add_sweep(0.0040, [f_skirt_fn(k / 32.0, 1.0)[0] + f_skirt_fn(k / 32.0, 1.0)[1] * 0.0052 for k in range(33)], sides=6)
    for u_e in (0.0, 1.0):
        gold.add_sweep(0.0038, [f_skirt_fn(u_e, k / 16.0)[0] + f_skirt_fn(u_e, k / 16.0)[1] * 0.0052 for k in range(17)], sides=6)

    parts.extend([gold, cloth])
    export_glb(out_glb, parts, body, tex_size=512)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    ref_dir = os.path.join(root, "build", "outfit_reference")
    out_dir = os.path.join(root, "assets", "models", "outfits_pbr")
    os.makedirs(out_dir, exist_ok=True)
    build_bollwerk_male(os.path.join(ref_dir, "body_bollwerk_m.obj"), os.path.join(out_dir, "bollwerk_m.glb"))
    build_bollwerk_female(os.path.join(ref_dir, "body_bollwerk_f.obj"), os.path.join(out_dir, "bollwerk_f.glb"))


if __name__ == "__main__":
    main()

"""Deep-Modeled Hero Armor Classes — Standard, Alternative & Legendary Tiers (All 8 Heroes x 3 Tiers).

Layers deeply sculpted 3D Gothic armor directly onto our verified standalone sexy bodies
(`build_bodies.py`), standalone attractive heads (`build_heads.py`), and AAA alpha-masked
hair card variations (`build_hair.py`):

  - Male Armor: Bulky, muscular, edgy silhouettes (broad heavy anatomy, towering multi-tiered
    spiked/horned cathedral pauldrons, sculpted muscular plate cuirasses, studded war-belts,
    heavy gauntlets, winged greaves, split battle-coats/capes, edgy helms/hats/hoods).
  - Female Armor: Built on sex appeal (plunging push-up sweetheart cleavage corset-bustiers
    conformal to our v12 bust, bare toned midriff, high-cut armored V-bikini bottoms with
    split flowing hip coat-tails/tassets, garter-strapped bare upper thighs, thigh-high
    gilded stiletto armored war-boots, sharp spiked pauldrons & alluring hair-preserving headgear).
  - Alternative Tier (`_alt`): Distinct edgy dark-fantasy silhouettes & motifs per class
    (Nachtjaeger-Inquisitor, Blutklingen-Kriegsherr, Seuchenfuerst-Alchemist, Silbermond-Attentaeter).
  - Legendary Tier (`_leg`): Mythic endgame silhouettes with blazing HDR emissive runic cores
    & sculpted floating shoulder/back energy halos & wings (Aethersturm-Souveraen,
    Sonnenbastion-Aegis, Seraphim-Elixier, Abgrund-Finsternis) paired with live engine VFX & SFX.

Usage:
  blender --background --python tools/blender/heroes_deep/build_armor_classes.py -- \
      [--only schuetze|bollwerk|feldscher|klinge] [--sex m|f] [--tier std|alt|leg]
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from deep_kit import (
    RefBody,
    _fbm,
    _normal_from_height,
    add_3d_buckle,
    add_3d_cog_medallion,
    add_3d_pouch,
    add_3d_spike,
    add_trim_curve,
    assign_coattail_weights,
    assign_weights_from_body,
    build_hero_material_library,
    build_sculpted_armored_boot,
    build_uv_grid_bmesh,
    clear_scene,
    create_armature,
    create_mesh_object,
    finalize_mesh_modifiers,
    make_pbr_material,
    neck_surface,
    parent_to_armature,
    recess_covered_extremities,
    save_and_export_hero,
    smoothstep_np,
    sstep_f,
    to_bl,
)
from build_bodies import bake_sexy_body_material, sculpt_standalone_sexy_body
from build_heads import (
    bake_dedicated_head_material,
    build_grafted_body_with_head_mesh,
    build_morphed_eyes_and_lashes,
    sculpt_standalone_attractive_head,
)
from build_hair import bake_aaa_hair_materials, build_aaa_hair_variation
from build_base_bodies_and_hair import _extract_iso_garment, _get_subsurf_body_surface


# --------------------------------------------------------------------------- Extended PBR Material Library
def build_extended_armor_materials(size=512):
    """Builds base Gothic PBR library + specialized Standard/Alt/Legendary metallic, cloth & HDR emissive materials."""
    mats = build_hero_material_library(size=size)
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32) / float(size)
    n1 = _fbm(size, octaves=5, base=4, seed=131)
    n2 = _fbm(size, octaves=4, base=16, seed=217)
    n3 = _fbm(size, octaves=4, base=32, seed=307)

    u4 = xx * 4.0 * 2.0 * math.pi
    v4 = yy * 4.0 * 2.0 * math.pi
    wx = u4 + 0.65 * np.sin(v4)
    wy = v4 + 0.65 * np.sin(u4)
    scroll = np.clip(0.5 + 0.5 * np.cos(wx) * np.cos(wy), 0.0, 1.0)
    rune = np.exp(-((np.sin(wx * 1.5 + np.cos(wy * 2.0)) * np.cos(wy * 1.5 - np.sin(wx * 2.0))) / 0.14) ** 2)
    hammer = n1 * 0.45 + n2 * 0.35 + n3 * 0.20

    def pack(key, alb, ao, rough, metal, h, nstr=8.5, em=None, em_s=1.0, ds=False):
        bc = np.clip(alb * 255.0, 0, 255).astype(np.uint8)
        nrm = _normal_from_height(h, nstr)
        orm = np.stack([
            np.clip(ao * 255.0, 0, 255),
            np.clip(rough * 255.0, 0, 255),
            np.clip(metal * 255.0, 0, 255),
        ], axis=-1).astype(np.uint8)
        mats[key] = make_pbr_material(key, bc, nrm, orm, em, em_s, double_sided=ds)

    # 1. Forged Obsidian-Blackened Steel (edgy male plate & assassin steel!)
    engrave = smoothstep_np(0.58, 0.84, scroll) * 0.65
    wear = smoothstep_np(0.56, 0.88, n1 * 0.5 + 0.5) * 0.36
    h_obs = np.clip(0.50 + 0.12 * hammer - 0.22 * engrave, 0.0, 1.0)
    alb_obs = (
        np.array([0.11, 0.115, 0.132], dtype=np.float32)[None, None, :] * (0.84 + 0.32 * (0.5 + 0.5 * hammer[..., None]))
        * (1.0 - 0.45 * engrave[..., None])
        + np.array([0.34, 0.36, 0.41], dtype=np.float32)[None, None, :] * wear[..., None] * 0.55
    )
    pack("obsidian_steel", alb_obs, np.clip(0.86 - 0.38 * engrave, 0.32, 1.0),
         np.clip(0.28 - 0.10 * wear + 0.18 * engrave, 0.14, 0.60),
         np.clip(0.88 - 0.15 * engrave, 0.65, 0.96), h_obs, 9.5)

    # 2. Brushed Tarnished Moon-Silver (Klinge Alt & Bollwerk Alt trim/spikes!)
    brush = 0.5 + 0.5 * np.sin(yy * 180.0 * math.pi + n2 * 2.2)
    h_sil = np.clip(0.48 + 0.14 * brush - 0.20 * engrave + 0.08 * n2, 0.0, 1.0)
    alb_sil = (
        np.array([0.64, 0.67, 0.74], dtype=np.float32)[None, None, :] * (0.88 + 0.22 * brush[..., None])
        * (1.0 - 0.44 * engrave[..., None])
    )
    pack("tarnished_silver", alb_sil, np.clip(0.90 - 0.36 * engrave, 0.38, 1.0),
         np.clip(0.24 - 0.08 * brush + 0.18 * engrave, 0.12, 0.52),
         np.clip(0.92 - 0.10 * engrave, 0.78, 0.98), h_sil, 8.8)

    # 3. Tailored Ivory-Cream Battle-Medic Leather/Coat (Feldscher Standard!)
    twill = 0.05 * np.sin((xx * 130.0 + yy * 130.0) * 2.0 * math.pi)
    h_iv = np.clip(0.50 + 0.12 * n2 + twill - 0.16 * engrave * 0.4, 0.0, 1.0)
    alb_iv = (
        np.array([0.78, 0.74, 0.66], dtype=np.float32)[None, None, :]
        * (0.90 + 0.16 * (0.5 + 0.5 * n1[..., None]))
        * (1.0 - 0.14 * engrave[..., None])
    )
    pack("ivory_coat", alb_iv, np.clip(0.86 - 0.18 * engrave, 0.56, 1.0),
         np.clip(0.62 - 0.10 * n1 + 0.06 * n3, 0.46, 0.80),
         np.full((size, size), 0.05, dtype=np.float32), h_iv, 6.2, ds=True)

    # 4. Blood-Crimson Lacquered Enamel Armor (Bollwerk Alt & Klinge!)
    h_bl = np.clip(0.50 + 0.10 * hammer - 0.20 * engrave, 0.0, 1.0)
    alb_bl = (
        np.array([0.42, 0.045, 0.052], dtype=np.float32)[None, None, :]
        * (0.82 + 0.34 * (0.5 + 0.5 * n1[..., None]))
        * (1.0 - 0.45 * engrave[..., None])
    )
    pack("blood_enamel", alb_bl, np.clip(0.86 - 0.34 * engrave, 0.36, 1.0),
         np.clip(0.26 + 0.16 * engrave, 0.16, 0.56),
         np.clip(0.68 - 0.18 * engrave, 0.40, 0.84), h_bl, 8.8, ds=True)

    # 5. Midnight Indigo Silk/Brocade (Klinge Alt!)
    h_in = np.clip(0.46 + 0.20 * scroll + twill, 0.0, 1.0)
    alb_in = (
        np.array([0.085, 0.105, 0.24], dtype=np.float32)[None, None, :]
        + np.array([0.075, 0.095, 0.18], dtype=np.float32)[None, None, :] * scroll[..., None]
    )
    pack("midnight_indigo", alb_in, np.clip(0.82 + 0.16 * scroll, 0.50, 1.0),
         np.clip(0.66 - 0.16 * scroll, 0.44, 0.84),
         np.clip(0.10 + 0.14 * scroll, 0.06, 0.28), h_in, 6.4, ds=True)

    # 6. Dark Alchemist Emerald Velvet (Feldscher Alt!)
    h_emv = np.clip(0.46 + 0.18 * scroll + twill, 0.0, 1.0)
    alb_emv = (
        np.array([0.045, 0.18, 0.125], dtype=np.float32)[None, None, :]
        + np.array([0.045, 0.14, 0.09], dtype=np.float32)[None, None, :] * scroll[..., None]
    )
    pack("emerald_velvet", alb_emv, np.clip(0.80 + 0.18 * scroll, 0.48, 1.0),
         np.clip(0.72 - 0.18 * scroll, 0.46, 0.86),
         np.full((size, size), 0.06, dtype=np.float32), h_emv, 6.0, ds=True)

    # 7. Four Legendary HDR Runic Emissive Materials (Blazing Cores + Carved Runic Plate!)
    def make_leg_emissive(name, base_rgb, hi_rgb, strength=4.2):
        pulse = np.clip(0.45 + 0.55 * rune + 0.25 * np.sin(xx * math.pi * 6.0 + n1 * 3.0), 0.0, 1.0)
        alb = base_rgb[None, None, :] * (1.0 - pulse[..., None]) + hi_rgb[None, None, :] * pulse[..., None]
        em = np.clip(alb * 255.0, 0, 255).astype(np.uint8)
        pack(name, np.clip(alb, 0.0, 1.0), np.ones((size, size), dtype=np.float32),
             np.full((size, size), 0.14, dtype=np.float32),
             np.full((size, size), 0.15, dtype=np.float32),
             pulse * 0.6, 3.0, em=em, em_s=strength, ds=True)

    make_leg_emissive("leg_emissive_aether", np.array([0.04, 0.52, 0.96], np.float32), np.array([0.55, 0.94, 1.0], np.float32), 4.4)
    make_leg_emissive("leg_emissive_solar", np.array([0.96, 0.42, 0.04], np.float32), np.array([1.0, 0.88, 0.36], np.float32), 4.6)
    make_leg_emissive("leg_emissive_seraph", np.array([0.05, 0.78, 0.52], np.float32), np.array([0.68, 1.0, 0.88], np.float32), 4.2)
    make_leg_emissive("leg_emissive_abyss", np.array([0.74, 0.06, 0.38], np.float32), np.array([1.0, 0.34, 0.82], np.float32), 4.5)

    # 8. Four Legendary Forged Dark-Adamantium Plate Materials (sleek dark metal with subtle hairline glow — ZERO leopard print!)
    def make_leg_plate(name, plate_rgb, glow_rgb, em_s=0.65):
        edge_sheen = smoothstep_np(0.58, 0.88, n1 * 0.5 + 0.5) * 0.35
        hairline = np.exp(-(((np.sin(xx * math.pi * 2.0 + 0.35 * n1) * np.sin(yy * math.pi * 2.0 + 0.35 * n2))) / 0.028) ** 2)
        h_lp = np.clip(0.50 + 0.08 * hammer - 0.10 * hairline, 0.0, 1.0)
        alb = plate_rgb[None, None, :] * (0.86 + 0.28 * (0.5 + 0.5 * hammer[..., None])) + edge_sheen[..., None] * (plate_rgb[None, None, :] * 0.65 + glow_rgb[None, None, :] * 0.14)
        em = np.clip((glow_rgb[None, None, :] * (hairline[..., None] * 0.45)) * 255.0, 0, 255).astype(np.uint8)
        pack(name, np.clip(alb, 0.0, 1.0), np.clip(0.90 - 0.18 * hairline, 0.55, 1.0),
             np.clip(0.24 - 0.08 * edge_sheen, 0.13, 0.42), np.clip(0.92 - 0.08 * hairline, 0.78, 0.98),
             h_lp, 8.5, em=em, em_s=em_s, ds=True)

    make_leg_plate("leg_plate_aether", np.array([0.10, 0.13, 0.20], np.float32), np.array([0.12, 0.76, 1.0], np.float32), 0.75)
    make_leg_plate("leg_plate_solar", np.array([0.14, 0.11, 0.10], np.float32), np.array([1.0, 0.68, 0.14], np.float32), 0.80)
    make_leg_plate("leg_plate_seraph", np.array([0.78, 0.76, 0.72], np.float32), np.array([0.14, 0.92, 0.64], np.float32), 0.70)
    make_leg_plate("leg_plate_abyss", np.array([0.085, 0.068, 0.11], np.float32), np.array([0.92, 0.14, 0.52], np.float32), 0.85)

    return mats


# --------------------------------------------------------------------------- Class x Tier Palettes & Configs
def get_style_config(cls_name, tier, female):
    """Returns material keys, hair style, headgear, and motif flags for (class, tier, sex)."""
    hair_f = {"schuetze": "female_ponytail", "bollwerk": "female_waves", "feldscher": "female_twin_braids", "klinge": "female_ponytail"}[cls_name]
    hair_m = {"schuetze": "male_hero_swept", "bollwerk": "male_paladin_crop", "feldscher": "male_long_mane", "klinge": "male_hero_swept"}[cls_name]

    cfg = {
        "hair": hair_f if female else hair_m,
        "spikes": 1.0,
        "pauldron_scale": 1.0,
        "asymmetric_pauldron": False,
        "coat_len": 0.42,
        "coat_open_front": True,
        "headgear": "none",
        "glow": "aether_glow",
        "leg_wing": None,
        "bare_midriff": female,
    }

    if cls_name == "schuetze":
        if tier == "std":
            cfg.update(plate="burnished_bronze", trim="antique_gold", cloth="oxblood_leather", leather="harness_leather",
                       lining="crimson_brocade", glow="aether_glow", headgear="witch_hat", pauldron_scale=1.05,
                       coat_len=0.58 if not female else 0.48, spikes=1.0)
        elif tier == "alt":
            cfg.update(plate="obsidian_steel", trim="tarnished_silver", cloth="blood_enamel", leather="obsidian_steel",
                       lining="crimson_brocade", glow="aether_glow", headgear="witch_hat_spiked", pauldron_scale=1.18,
                       asymmetric_pauldron=True, coat_len=0.54 if not female else 0.46, spikes=1.45)
        else:  # leg: Aethersturm-Souveraen
            cfg.update(plate="leg_plate_aether", trim="antique_gold", cloth="midnight_indigo", leather="obsidian_steel",
                       lining="leg_emissive_aether", glow="leg_emissive_aether", headgear="aether_hat",
                       pauldron_scale=1.28, coat_len=0.60 if not female else 0.52, spikes=1.6, leg_wing="aether")

    elif cls_name == "bollwerk":
        if tier == "std":
            cfg.update(plate="burnished_bronze", trim="antique_gold", cloth="dark_cloth", leather="harness_leather",
                       lining="crimson_brocade", glow="aether_glow", headgear="valkyrie_tiara" if female else "crested_helm",
                       pauldron_scale=1.35 if not female else 1.12, coat_len=0.54 if not female else 0.44, spikes=1.35)
        elif tier == "alt":
            cfg.update(plate="obsidian_steel", trim="tarnished_silver", cloth="blood_enamel", leather="obsidian_steel",
                       lining="blood_enamel", glow="leg_emissive_abyss", headgear="horned_tiara" if female else "horned_helm",
                       pauldron_scale=1.44 if not female else 1.20, coat_len=0.56 if not female else 0.44, spikes=1.75)
        else:  # leg: Sonnenbastion-Aegis
            cfg.update(plate="leg_plate_solar", trim="antique_gold", cloth="obsidian_steel", leather="burnished_bronze",
                       lining="leg_emissive_solar", glow="leg_emissive_solar", headgear="solar_crown" if female else "solar_helm",
                       pauldron_scale=1.50 if not female else 1.26, coat_len=0.62 if not female else 0.50, spikes=1.85, leg_wing="solar")

    elif cls_name == "feldscher":
        if tier == "std":
            cfg.update(plate="burnished_bronze", trim="antique_gold", cloth="ivory_coat", leather="harness_leather",
                       lining="crimson_brocade", glow="aether_glow", headgear="alchemist_crown" if female else "none",
                       pauldron_scale=1.08 if not female else 0.96, coat_len=0.62 if not female else 0.52, spikes=0.85)
        elif tier == "alt":
            cfg.update(plate="obsidian_steel", trim="antique_gold", cloth="emerald_velvet", leather="harness_leather",
                       lining="emerald_velvet", glow="leg_emissive_seraph", headgear="alchemist_crown" if female else "plague_collar",
                       pauldron_scale=1.18 if not female else 1.04, coat_len=0.64 if not female else 0.54, spikes=1.25)
        else:  # leg: Seraphim-Elixier
            cfg.update(plate="leg_plate_seraph", trim="antique_gold", cloth="ivory_coat", leather="burnished_bronze",
                       lining="leg_emissive_seraph", glow="leg_emissive_seraph", headgear="seraph_halo",
                       pauldron_scale=1.25 if not female else 1.12, coat_len=0.66 if not female else 0.56, spikes=1.30, leg_wing="seraph")

    else:  # klinge
        if tier == "std":
            cfg.update(plate="obsidian_steel", trim="antique_gold", cloth="crimson_brocade", leather="harness_leather",
                       lining="blood_enamel", glow="aether_glow", headgear="assassin_circlet" if female else "scarf_hood",
                       pauldron_scale=1.16 if not female else 1.00, coat_len=0.46 if not female else 0.42, spikes=1.40)
        elif tier == "alt":
            cfg.update(plate="tarnished_silver", trim="tarnished_silver", cloth="midnight_indigo", leather="obsidian_steel",
                       lining="midnight_indigo", glow="aether_glow", headgear="assassin_circlet" if female else "shadow_mask",
                       pauldron_scale=1.22 if not female else 1.06, coat_len=0.48 if not female else 0.44, spikes=1.60)
        else:  # leg: Abgrund-Finsternis
            cfg.update(plate="leg_plate_abyss", trim="tarnished_silver", cloth="obsidian_steel", leather="obsidian_steel",
                       lining="leg_emissive_abyss", glow="leg_emissive_abyss", headgear="abyss_crown",
                       pauldron_scale=1.32 if not female else 1.16, coat_len=0.52 if not female else 0.46, spikes=1.90, leg_wing="abyss")

    return cfg


# --------------------------------------------------------------------------- Shared Sculpted Armor Components
def _add_curved_horn(bm, base_eng, dir_eng, up_eng, length=0.12, r0=0.015, curve=0.055, segs=8, sides=6):
    """Sculpts a sharp, menacingly curved 3D horn or talon spike."""
    b = np.asarray(base_eng, dtype=np.float32)
    d = np.asarray(dir_eng, dtype=np.float32)
    d /= max(float(np.linalg.norm(d)), 1e-6)
    u = np.asarray(up_eng, dtype=np.float32)
    u = u - d * float(np.dot(u, d))
    if np.linalg.norm(u) < 1e-5:
        u = np.array([0.0, 1.0, 0.0], dtype=np.float32)
    u /= max(float(np.linalg.norm(u)), 1e-6)
    rt = np.cross(d, u)
    rt /= max(float(np.linalg.norm(rt)), 1e-6)

    rings = []
    for i in range(segs + 1):
        t = i / float(segs)
        c = b + d * (length * t) + u * (curve * (t ** 1.85))
        r = r0 * ((1.0 - t) ** 1.15)
        if i == segs:
            tip = bm.verts.new(to_bl(c))
            rings.append([tip])
        else:
            tang = d * length + u * (curve * 1.85 * max(t, 0.05) ** 0.85)
            tang /= max(float(np.linalg.norm(tang)), 1e-6)
            n1 = np.cross(tang, rt)
            n1 /= max(float(np.linalg.norm(n1)), 1e-6)
            n2 = np.cross(n1, tang)
            n2 /= max(float(np.linalg.norm(n2)), 1e-6)
            ring = []
            for k in range(sides):
                a = 2.0 * math.pi * k / sides
                pt = c + (n1 * math.cos(a) + n2 * math.sin(a)) * r
                ring.append(bm.verts.new(to_bl(pt)))
            rings.append(ring)

    for i in range(segs - 1):
        rA, rB = rings[i], rings[i + 1]
        for k in range(sides):
            kn = (k + 1) % sides
            try:
                bm.faces.new((rA[k], rA[kn], rB[kn], rB[k]))
            except ValueError:
                pass
    r_last = rings[segs - 1]
    tip_v = rings[segs][0]
    for k in range(sides):
        kn = (k + 1) % sides
        try:
            bm.faces.new((r_last[k], r_last[kn], tip_v))
        except ValueError:
            pass
    try:
        bm.faces.new(list(reversed(rings[0])))
    except ValueError:
        pass


def _add_glow_orb(bm, center_eng, radius=0.024, segs=12, rings=8):
    """Adds a faceted glowing crystal/plasma orb in engine space."""
    res = bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=radius)
    c_bl = Vector(to_bl(center_eng))
    for v in res["verts"]:
        v.co += c_bl


def _build_edgy_pauldrons(prefix, body, mats, arm_obj, cfg, female=True):
    """Builds snug towering multi-tiered Gothic spiked/horned pauldrons seated directly over the shoulder/deltoid cap!"""
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    glow_mat = mats[cfg["glow"]]
    nk_drop = float(getattr(body, "neck_y_drop", 0.0))
    sh_l = body.joint("upperarm_l")
    sh_x = abs(float(sh_l[0]))
    sh_y = float(sh_l[1]) - nk_drop * 0.10
    sh_z = float(sh_l[2])

    # Measure actual deltoid top & outer surface on the sculpted body so pauldrons seat with ZERO floating!
    V_b = body.v
    sh_m = (np.abs(V_b[:, 0]) > sh_x - 0.04) & (np.abs(V_b[:, 0]) < sh_x + 0.08) & (V_b[:, 1] > sh_y - 0.04) & (V_b[:, 1] < sh_y + 0.09)
    delt_top_y = float(np.percentile(V_b[sh_m, 1], 95)) if sh_m.any() else (sh_y + 0.055)
    delt_cz = float(np.median(V_b[sh_m, 2])) if sh_m.any() else sh_z

    base_sc = cfg["pauldron_scale"] * (0.82 if female else 1.08)
    sp_k = cfg["spikes"] * (0.75 if female else 1.25)

    for s, side in ((1.0, "L"), (-1.0, "R")):
        side_sc = base_sc * (1.20 if (cfg["asymmetric_pauldron"] and s > 0) else (0.76 if cfg["asymmetric_pauldron"] else 1.0))
        # Skin pauldrons to chest so they stay firmly anchored over the shoulder cap in BOTH idle & combat poses!
        rigid_bn = "chest"
        cx = s * (sh_x - (0.026 if female else 0.016))
        cy = delt_top_y - (0.052 if female else 0.056)
        cz = delt_cz + 0.004

        n_tiers = 3 if (not female or cfg["pauldron_scale"] >= 1.12) else 2
        bm_spikes = bmesh.new()
        bm_glow = bmesh.new()

        for tier_i in range(n_tiers):
            # Dome sweeps cleanly from inner collarbone (elev=1.45) over shoulder crown to outer deltoid (elev=-0.25)!
            rad_x = (0.072 + tier_i * 0.014) * side_sc
            rad_y = (0.068 + tier_i * 0.012) * side_sc
            rad_z = (0.080 + tier_i * 0.010) * side_sc
            y_off = (0.008 - tier_i * 0.026) * side_sc
            x_off = s * (tier_i * 0.010) * side_sc
            flare = 0.012 * side_sc * (1.0 + 0.30 * tier_i)

            def lame_fn(u, v, rx=rad_x, ry=rad_y, rz=rad_z, yo=y_off, xo=x_off, fl=flare):
                ang = -1.30 + 2.60 * u
                # v=0: inner collarbone edge (high & inward); v=1: outer drooping lip hugging upper arm!
                elev = 1.48 * (1.0 - v) - 0.42 * v
                ridge = 0.010 * side_sc * math.exp(-(((u - 0.5) / 0.16) ** 2)) * (0.3 + 0.7 * v)
                scallop = fl * (v ** 1.5) * (1.0 + 0.40 * math.cos((u - 0.5) * 4.0 * math.pi))
                # Pull inner top edge slightly inward over trapezius so zero gap shows between neck & pauldron
                px = cx + xo + s * (rx * math.cos(elev) + scallop + ridge - 0.022 * (1.0 - v))
                py = cy + yo + ry * math.sin(elev) + 0.016 * side_sc * math.exp(-(((u - 0.5) / 0.24) ** 2)) * (1.0 - v)
                pz = cz + (rz + 0.008 * side_sc * v) * math.sin(ang) * (0.62 + 0.38 * math.cos(elev))
                return (px, py, pz)

            bm_lame = build_uv_grid_bmesh(lame_fn, 18, 8, u_closed=False, uv_scale=(1.4, 1.0))
            create_mesh_object(f"{prefix}_Pauldron_{side}_{tier_i}", bm_lame, plate_mat, arm_obj, body,
                               rigid_bone=rigid_bn, solidify=0.0056 if not female else 0.0038)

            rim_pts = [lame_fn(k / 16.0, 0.98) for k in range(17)]
            add_trim_curve(f"{prefix}_PauldronTrim_{side}_{tier_i}", rim_pts,
                           radius=0.0044 if not female else 0.0030, material=trim_mat,
                           arm_obj=arm_obj, body=body, rigid_bone=rigid_bn, closed=False)

            if tier_i == 0:
                crest_pts = [lame_fn(0.5, k / 10.0) for k in range(11)]
                add_trim_curve(f"{prefix}_PauldronCrest_{side}", crest_pts,
                               radius=0.0048 if not female else 0.0032, material=trim_mat,
                               arm_obj=arm_obj, body=body, rigid_bone=rigid_bn, closed=False)
                p_top = lame_fn(0.50, 0.22)
                _add_curved_horn(bm_spikes, p_top, (s * 0.48, 0.86, 0.04), (-s * 0.22, 0.96, 0.0),
                                 length=0.088 * sp_k, r0=0.0125 * side_sc, curve=0.036 * sp_k)
                for u_sp, z_d in ((0.24, 0.42), (0.76, -0.42)):
                    p_sp = lame_fn(u_sp, 0.42)
                    add_3d_spike(bm_spikes, p_sp, (s * 0.70, 0.55, z_d),
                                 radius=0.0085 * side_sc, height=0.046 * sp_k)
                p_out = lame_fn(0.50, 0.88)
                add_3d_spike(bm_spikes, p_out, (s * 0.90, -0.15, 0.0),
                             radius=0.009 * side_sc, height=0.040 * sp_k)
                if cfg["leg_wing"] is not None or cfg["asymmetric_pauldron"]:
                    p_orb = lame_fn(0.50, 0.52)
                    _add_glow_orb(bm_glow, (p_orb[0] + s * 0.012, p_orb[1] + 0.006, p_orb[2]), radius=0.018 * side_sc)

        if len(bm_spikes.verts) > 0:
            create_mesh_object(f"{prefix}_PauldronSpikes_{side}", bm_spikes, trim_mat, arm_obj, body, rigid_bone=rigid_bn)
        else:
            bm_spikes.free()
        if len(bm_glow.verts) > 0:
            create_mesh_object(f"{prefix}_PauldronGlow_{side}", bm_glow, glow_mat, arm_obj, body, rigid_bone=rigid_bn)
        else:
            bm_glow.free()


def _build_arm_bracers_and_gauntlets(prefix, body, mats, arm_obj, cfg, female=True):
    """Builds sharp Gothic forearm vambraces + spiked elbow fins + gloved hands cleanly along arm bones."""
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    leather_mat = mats[cfg["leather"]]

    for s, side in ((1.0, "L"), (-1.0, "R")):
        fa_j = body.joint("forearm_l" if s > 0 else "forearm_r")
        ha_j = body.joint("hand_l" if s > 0 else "hand_r")
        d = ha_j - fa_j
        L = float(np.linalg.norm(d))
        ax_d = d / max(L, 1e-5)
        up = np.array([0.0, 1.0, 0.0], dtype=np.float32)
        up = up - ax_d * float(np.dot(up, ax_d))
        up /= max(float(np.linalg.norm(up)), 1e-5)
        fwd = np.cross(ax_d, up) * s
        fwd /= max(float(np.linalg.norm(fwd)), 1e-5)

        r_el = 0.046 if not female else 0.036
        r_wr = 0.036 if not female else 0.028

        def vambrace_fn(u, v):
            ang = 2.0 * math.pi * u
            t = 0.14 + 0.78 * v
            c = fa_j + ax_d * (L * t)
            r = r_el * (1.0 - v) + r_wr * v + 0.005 * (1.0 - v) * math.exp(-(((u - 0.25) / 0.14) ** 2))
            flare = 0.007 * ((1.0 - v) ** 2)
            pt = c + (up * math.cos(ang) + fwd * math.sin(ang)) * (r + flare)
            return (float(pt[0]), float(pt[1]), float(pt[2]))

        bm_v = build_uv_grid_bmesh(vambrace_fn, 18, 8, u_closed=True, uv_scale=(1.6, 1.2))
        rigid_bn = "forearm_l" if s > 0 else "forearm_r"
        create_mesh_object(f"{prefix}_Vambrace_{side}", bm_v, plate_mat, arm_obj, body,
                           rigid_bone=rigid_bn, solidify=0.0036 if not female else 0.0026)

        # Gold/silver cuff trims + edgy elbow fin spikes
        for v_t in (0.04, 0.96):
            pts = [vambrace_fn(k / 16.0, v_t) for k in range(16)]
            add_trim_curve(f"{prefix}_VambraceTrim_{side}_{int(v_t*100)}", pts,
                           radius=0.0030 if not female else 0.0022, material=trim_mat,
                           arm_obj=arm_obj, body=body, rigid_bone=rigid_bn, closed=True)

        bm_sp = bmesh.new()
        p_el = vambrace_fn(0.75, 0.08)
        n_el = (-fwd * 0.75 - ax_d * 0.65)
        add_3d_spike(bm_sp, p_el, n_el, radius=0.0065 if not female else 0.005, height=(0.042 if not female else 0.028) * cfg["spikes"])
        create_mesh_object(f"{prefix}_ElbowSpike_{side}", bm_sp, trim_mat, arm_obj, body, rigid_bone=rigid_bn)


def _build_war_belt_and_coattails(prefix, body, V, N, F, mats, arm_obj, cfg, female=True):
    """Builds heavy Gothic war-belt with 3D cog/crest buckle, pouches, glowing vials & open-front split coat-tails."""
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    cloth_mat = mats[cfg["cloth"]]
    leather_mat = mats[cfg["leather"]]
    glow_mat = mats[cfg["glow"]]

    pelvis_j = body.joint("pelvis")
    kn_l = body.joint("shin_l")
    p_lift = float(getattr(body, "pelvis_y_lift", 0.0))
    pelvis_y = float(pelvis_j[1]) + p_lift
    pelvis_z = float(pelvis_j[2])
    knee_y = float(kn_l[1]) + p_lift * 0.45

    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    ax = np.abs(x)

    # 1. Conformal heavy belt band wrapping hips (lower sexy V-dip on Female, thick straight war-belt on Male!)
    az = np.arctan2(x, z - pelvis_z)
    front_f = np.clip(np.cos(az), 0.0, 1.0)
    if female:
        y_belt_c = pelvis_y + 0.022 - 0.042 * (front_f ** 1.1)
        belt_half_h = 0.022
    else:
        y_belt_c = pelvis_y + 0.056 - 0.016 * (front_f ** 1.3)
        belt_half_h = 0.036

    sdf_belt = np.maximum(np.abs(y - y_belt_c) - belt_half_h, ax - 0.25)
    _extract_iso_garment(f"{prefix}_WarBelt", V, N, F, sdf_belt, leather_mat, arm_obj, body,
                         lift=0.0068 if not female else 0.0050, rim_boost=0.0022, solidify=0.0042)

    # Measure front center belt point for massive 3D buckle/cog medallion
    front_m = (ax < 0.025) & (np.abs(y - (pelvis_y + (0.040 if not female else -0.018))) < 0.03) & (z > pelvis_z)
    z_front = float(z[front_m].max()) if front_m.any() else (pelvis_z + 0.13)
    y_buck = pelvis_y + (0.040 if not female else -0.018)

    bm_buck = bmesh.new()
    add_3d_cog_medallion(bm_buck, (0.0, y_buck, z_front + 0.012), (0.0, 0.0, 1.0),
                         radius=0.042 if not female else 0.028, depth=0.012, teeth=10)
    create_mesh_object(f"{prefix}_BeltBuckle", bm_buck, trim_mat, arm_obj, body, rigid_bone="pelvis")

    # 3D leather pouches & glowing Aether/Alchemist vials clipped onto the sides of the belt!
    hip_m = (np.abs(y - (pelvis_y + (0.04 if not female else 0.01))) < 0.04) & (ax < 0.25)
    hip_rx = float(ax[hip_m].max()) if hip_m.any() else 0.165
    bm_pouch_l = bmesh.new()
    bm_pouch_g = bmesh.new()
    bm_vials = bmesh.new()
    for s in (-1.0, 1.0):
        px = s * (hip_rx + 0.010)
        py = pelvis_y + (0.026 if not female else 0.002)
        pz = pelvis_z + 0.036
        add_3d_pouch(bm_pouch_l, bm_pouch_g, (px, py, pz), (s * 0.90, -0.10, 0.42),
                     width=0.056 if not female else 0.042, height=0.072 if not female else 0.054, depth=0.028)
        # Twin glowing vials tucked beside pouch
        for vi in range(2):
            vx = s * (hip_rx + 0.012)
            vy = py - 0.012
            vz = pelvis_z - 0.020 - vi * 0.024
            _add_glow_orb(bm_vials, (vx, vy, vz), radius=0.0105, segs=8, rings=6)
    create_mesh_object(f"{prefix}_BeltPouches", bm_pouch_l, leather_mat, arm_obj, body, rigid_bone="pelvis")
    create_mesh_object(f"{prefix}_BeltPouchHardware", bm_pouch_g, trim_mat, arm_obj, body, rigid_bone="pelvis")
    create_mesh_object(f"{prefix}_BeltVials", bm_vials, glow_mat, arm_obj, body, rigid_bone="pelvis")

    # 2. Dramatic Open-Front Split Flowing Coat-Tails / Hip Tassets (NEVER covers female front thighs/bikini!)
    hip_z_front = z_front
    back_m = (ax < 0.06) & (np.abs(y - pelvis_y) < 0.06) & (z < pelvis_z)
    hip_z_back = float(z[back_m].min()) if back_m.any() else (pelvis_z - 0.12)
    z_c = 0.5 * (hip_z_front + hip_z_back)
    rz_hip = 0.5 * (hip_z_front - hip_z_back) + 0.018
    rx_hip = hip_rx + 0.016

    coat_top = pelvis_y + (0.032 if not female else 0.012)
    coat_bot = max(0.24, coat_top - cfg["coat_len"])
    # Open-front arc: Female leaves wide dramatic front opening (±72 deg -> bare thighs & V-bikini fully showcased!)
    # Male leaves clean split riding front opening (±38 deg -> armored greaves & tassets visible!)
    open_rad = math.radians(74.0 if female else 40.0)

    def coat_fn(u, v):
        # u in [0,1]: sweeps around from +open_rad -> back (pi) -> (2*pi - open_rad)
        ang = open_rad + (2.0 * math.pi - 2.0 * open_rad) * u
        # Tattered Gothic scalloped hem at bottom (v -> 1)
        tatter = 0.055 * (v ** 2.2) * (0.5 + 0.5 * math.sin(u * 6.0 * math.pi))
        yv = coat_top * (1.0 - v) + coat_bot * v + tatter
        flare = 1.0 + (0.42 if female else 0.34) * (v ** 1.30)
        ripple = 0.014 * (v ** 1.5) * math.sin(u * 8.0 * math.pi)
        px = (rx_hip * flare + ripple) * math.sin(ang)
        pz = z_c + (rz_hip * flare + ripple) * math.cos(ang) - 0.045 * (v ** 1.4)
        return (px, yv, pz)

    bm_coat = build_uv_grid_bmesh(coat_fn, 30, 14, u_closed=False, uv_scale=(2.4, 1.8))
    obj_coat = create_mesh_object(f"{prefix}_SplitCoatTails", bm_coat, cloth_mat, arm_obj, body, solidify=0.0038)
    assign_coattail_weights(obj_coat, body, coat_top, knee_y)

    # Gold/silver trim piping along the open front edges & hem of the coat tails
    for u_edge, tag in ((0.01, "L"), (0.99, "R")):
        edge_pts = [coat_fn(u_edge, k / 12.0) for k in range(13)]
        t_obj = add_trim_curve(f"{prefix}_CoatEdgeTrim_{tag}", edge_pts, radius=0.0040, material=trim_mat,
                               arm_obj=arm_obj, body=body, closed=False)
        assign_coattail_weights(t_obj, body, coat_top, knee_y)
    hem_pts = [coat_fn(k / 24.0, 0.98) for k in range(25)]
    h_obj = add_trim_curve(f"{prefix}_CoatHemTrim", hem_pts, radius=0.0036, material=trim_mat,
                           arm_obj=arm_obj, body=body, closed=False)
    assign_coattail_weights(h_obj, body, coat_top, knee_y)

    # 3. Layered Armored Side Hip-Tassets (Men get 3-lame flanking plates; Women get sleek gilded side-hip wings!)
    for s, side in ((1.0, "L"), (-1.0, "R")):
        def tasset_fn(u, v, sg=s):
            ang = math.radians(65.0 + 48.0 * u) * sg
            yv = (pelvis_y + 0.008) - (0.20 if not female else 0.14) * v
            flare = 1.0 + 0.18 * v
            r_x = (hip_rx + 0.022) * flare
            r_z = (rz_hip + 0.012) * flare
            pt_drop = -0.024 * math.exp(-(((u - 0.5) / 0.28) ** 2)) * v
            return (r_x * math.sin(ang), yv + pt_drop, z_c + r_z * math.cos(ang))

        bm_tas = build_uv_grid_bmesh(tasset_fn, 10, 6, u_closed=False, uv_scale=(1.0, 1.0))
        t_obj = create_mesh_object(f"{prefix}_HipTasset_{side}", bm_tas, plate_mat, arm_obj, body,
                                   rigid_bone="pelvis", solidify=0.0045 if not female else 0.0032)
        t_rim = [tasset_fn(k / 8.0, 0.98) for k in range(9)]
        add_trim_curve(f"{prefix}_HipTassetTrim_{side}", t_rim, radius=0.0030, material=trim_mat,
                       arm_obj=arm_obj, body=body, rigid_bone="pelvis", closed=False)


def _build_boots_and_leg_armor(prefix, body, V, N, F, mats, arm_obj, cfg, female=True):
    """Female: garter-strapped bare upper thighs + thigh-high gilded stiletto war-boots; Male: heavy winged plate greaves & sabatons."""
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    leather_mat = mats[cfg["leather"]]
    cloth_mat = mats[cfg["cloth"]]

    p_lift = float(getattr(body, "pelvis_y_lift", 0.0))
    pelvis_y = float(body.joint("pelvis")[1]) + p_lift
    kn_l = body.joint("shin_l")
    kn_y = float(kn_l[1]) + p_lift * 0.45
    ft_y = float(body.joint("foot_l")[1])

    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    ax = np.abs(x)

    if female:
        # 1. Sleek thigh-high dark leather boot sleeves rising cleanly to mid-upper thigh (exposing luscious upper thighs!)
        y_thigh_top = kn_y + (pelvis_y - kn_y) * 0.46
        sdf_stocking = np.maximum.reduce([
            y - y_thigh_top,
            (ft_y + 0.03) - y,
            ax - 0.26,
        ])
        _extract_iso_garment(f"{prefix}_ThighHighBoots", V, N, F, sdf_stocking, leather_mat, arm_obj, body,
                             lift=0.0034, rim_boost=0.0018, solidify=0.0022)

        # 2. Sexy high-thigh armored garter bands + gilded cuff ring at top of thigh-high boots!
        sdf_garter = np.maximum(np.abs(y - (y_thigh_top + 0.004)) - 0.011, ax - 0.26)
        _extract_iso_garment(f"{prefix}_ThighGarterCuff", V, N, F, sdf_garter, trim_mat, arm_obj, body,
                             lift=0.0054, rim_boost=0.0015, solidify=0.0024)

        # Vertical garter straps connecting the thigh cuff up to the high-cut hip belt!
        th_x_abs = abs(float(body.joint("thigh_l")[0])) * 0.94
        sdf_garter_strap = np.maximum.reduce([
            np.abs(ax - (th_x_abs + 0.038)) - 0.0085,
            (y_thigh_top - 0.005) - y,
            y - (pelvis_y + 0.008),
            (float(body.joint("pelvis")[2]) - 0.025) - z,
        ])
        _extract_iso_garment(f"{prefix}_GarterStraps", V, N, F, sdf_garter_strap, leather_mat, arm_obj, body,
                             lift=0.0042, rim_boost=0.0010, solidify=0.0018)

        # 3. Sculpted gilded armored shin greaves (below knee -> ankle) + heeled Gothic stiletto war-boots!
        sdf_greave = np.maximum.reduce([
            y - (kn_y - 0.015),
            (ft_y + 0.055) - y,
            (float(kn_l[2]) - 0.02) - z,
            ax - 0.25,
        ])
        _extract_iso_garment(f"{prefix}_ShinGreaves", V, N, F, sdf_greave, plate_mat, arm_obj, body,
                             lift=0.0062, rim_boost=0.0022, solidify=0.0036)
    else:
        # Male: Full armored dark trousers/chausses + heavy plate thigh cuisses + full armored shin greaves!
        sdf_trousers = np.maximum.reduce([
            y - (pelvis_y + 0.03),
            (ft_y + 0.04) - y,
            ax - 0.26,
        ])
        _extract_iso_garment(f"{prefix}_ArmoredTrousers", V, N, F, sdf_trousers, cloth_mat, arm_obj, body,
                             lift=0.0042, rim_boost=0.0012, solidify=0.0024)

        # Heavy front-outer plate thigh cuisses
        sdf_cuisse = np.maximum.reduce([
            y - (pelvis_y - 0.045),
            (kn_y + 0.035) - y,
            (float(kn_l[2]) - 0.035) - z,
            ax - 0.26,
        ])
        _extract_iso_garment(f"{prefix}_ThighCuisses", V, N, F, sdf_cuisse, plate_mat, arm_obj, body,
                             lift=0.0078, rim_boost=0.0024, solidify=0.0046)

        # Heavy 360-deg Gothic shin greaves
        sdf_greave = np.maximum.reduce([
            y - (kn_y - 0.010),
            (ft_y + 0.050) - y,
            ax - 0.25,
        ])
        _extract_iso_garment(f"{prefix}_ShinGreaves", V, N, F, sdf_greave, plate_mat, arm_obj, body,
                             lift=0.0080, rim_boost=0.0026, solidify=0.0048)

    # Winged Gothic Knee-Cops & Sculpted Armored Boots (Both sexes — heeled stiletto for Female, heavy sabatons for Male!)
    # Override mats temporarily for build_sculpted_armored_boot
    boot_mats = dict(mats)
    boot_mats["burnished_bronze"] = plate_mat
    boot_mats["antique_gold"] = trim_mat
    boot_mats["harness_leather"] = leather_mat

    for s, side in ((1.0, "L"), (-1.0, "R")):
        build_sculpted_armored_boot(prefix, body, side.lower(), s, boot_mats, arm_obj, heeled=female, heavy=not female)

        # Winged Gothic Knee-Cop + Spike
        kj = body.joint("shin_l" if s > 0 else "shin_r")
        kx = float(kj[0]) * (0.94 if female else 1.0)
        ky = float(kj[1]) + p_lift * 0.45
        kz = float(kj[2]) + (0.064 if not female else 0.054)

        def knee_fn(u, v, sx=s):
            ang = -1.25 + 2.50 * u
            rx = 0.062 if not female else 0.048
            ry = 0.052 if not female else 0.042
            wing = 0.022 * math.exp(-(((u - (0.85 if sx > 0 else 0.15)) / 0.18) ** 2))
            pt_y = (v - 0.5) * 2.0 * ry + (0.018 if v < 0.2 else -0.016 if v > 0.8 else 0.0) * math.exp(-(((u - 0.5) / 0.24) ** 2))
            px = kx + (rx + wing) * math.sin(ang)
            pz = kz + (0.026 if not female else 0.018) * math.cos(ang) * math.cos((v - 0.5) * 1.4) + 0.008 * math.exp(-(((u - 0.5) / 0.18) ** 2))
            return (px, ky + pt_y, pz)

        bm_kn = build_uv_grid_bmesh(knee_fn, 14, 7, u_closed=False, uv_scale=(1.0, 1.0))
        rigid_bn = "shin_l" if s > 0 else "shin_r"
        create_mesh_object(f"{prefix}_KneeCop_{side}", bm_kn, plate_mat, arm_obj, body,
                           rigid_bone=rigid_bn, solidify=0.0046 if not female else 0.0032)
        k_rim = [knee_fn(k / 12.0, 0.06) for k in range(13)]
        add_trim_curve(f"{prefix}_KneeTrim_{side}", k_rim, radius=0.0030 if not female else 0.0022,
                       material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone=rigid_bn)
        bm_ks = bmesh.new()
        add_3d_spike(bm_ks, knee_fn(0.5, 0.48), (0.0, 0.18, 0.98),
                     radius=0.0075 if not female else 0.0055, height=(0.032 if not female else 0.022) * cfg["spikes"])
        create_mesh_object(f"{prefix}_KneeSpike_{side}", bm_ks, trim_mat, arm_obj, body, rigid_bone=rigid_bn)


def _build_headgear(prefix, body, lm, mats, arm_obj, cfg, female=True):
    """Builds sculpted Gothic headgear (Witch-Hunter Hat, Horned Battle-Helm, Valkyrie Tiara, Legendary Halo/Crown)."""
    hg = cfg["headgear"]
    if hg == "none":
        return

    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    leather_mat = mats[cfg["leather"]]
    cloth_mat = mats[cfg["cloth"]]
    glow_mat = mats[cfg["glow"]]

    ey = float(lm["eye_y"])
    ez = float(lm["eye_z"])
    head_c = lm["head_c"]
    cz = float(head_c[2])
    hv = lm["head_v"]
    crown_y = float(hv[:, 1].max())
    skull_rx = max(0.078, float(np.percentile(np.abs(hv[:, 0]), 97)))

    if hg in ("witch_hat", "witch_hat_spiked", "aether_hat"):
        # Iconic Victorian-Gothic Witch-Hunter Hat (leaves face & ponytail completely visible!)
        brim_y = crown_y - 0.032
        tilt = 0.14  # jaunty heroic forward tilt

        def brim_fn(u, v):
            a = 2.0 * math.pi * u
            r0 = skull_rx + 0.010
            r1 = skull_rx + (0.145 if not female else 0.130)
            r = r0 * (1.0 - v) + r1 * v
            curl = 0.030 * (v ** 1.7) * (math.sin(a) ** 2) - 0.018 * (v ** 1.3) * math.cos(a)
            px = r * math.sin(a)
            pz = cz + r * 1.06 * math.cos(a)
            py = brim_y + curl - tilt * (pz - cz)
            return (px, py, pz)

        bm_brim = build_uv_grid_bmesh(brim_fn, 32, 8, u_closed=True, uv_scale=(2.0, 1.0))
        create_mesh_object(f"{prefix}_HatBrim", bm_brim, leather_mat, arm_obj, body, rigid_bone="head", solidify=0.0045)

        def crown_fn(u, v):
            a = 2.0 * math.pi * u
            r = (skull_rx + 0.014) * (1.0 - 0.42 * (v ** 1.15))
            px = r * math.sin(a)
            pz = cz + r * 1.04 * math.cos(a)
            py = brim_y + 0.108 * v - tilt * (pz - cz) - 0.015 * (v ** 2) * math.cos(a)
            return (px, py, pz)

        bm_cr = build_uv_grid_bmesh(crown_fn, 28, 10, u_closed=True, uv_scale=(2.0, 1.2))
        create_mesh_object(f"{prefix}_HatCrown", bm_cr, leather_mat, arm_obj, body, rigid_bone="head", solidify=0.0040)

        # Gold buckled hatband + trim + spikes on Alt/Leg
        band_pts = [crown_fn(k / 24.0, 0.16) for k in range(24)]
        add_trim_curve(f"{prefix}_HatBand", band_pts, radius=0.0075, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="head", closed=True)
        brim_rim = [brim_fn(k / 28.0, 0.98) for k in range(28)]
        add_trim_curve(f"{prefix}_HatBrimTrim", brim_rim, radius=0.0040, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="head", closed=True)

        bm_hb = bmesh.new()
        p_f = crown_fn(0.0, 0.20)
        add_3d_buckle(bm_hb, (0.0, p_f[1], p_f[2] + 0.008), (0.0, 0.15, 0.98), width=0.036, height=0.030, thick=0.0055)
        if hg in ("witch_hat_spiked", "aether_hat"):
            for s in (-1.0, 1.0):
                _add_curved_horn(bm_hb, (s * 0.068, brim_y + 0.04, cz + 0.04), (s * 0.65, 0.65, 0.25), (0.0, 1.0, 0.0),
                                 length=0.075, r0=0.008, curve=0.025)
        create_mesh_object(f"{prefix}_HatHardware", bm_hb, trim_mat, arm_obj, body, rigid_bone="head")
        if hg == "aether_hat":
            bm_hg = bmesh.new()
            _add_glow_orb(bm_hg, (0.0, p_f[1] + 0.004, p_f[2] + 0.015), radius=0.014)
            create_mesh_object(f"{prefix}_HatGem", bm_hg, glow_mat, arm_obj, body, rigid_bone="head")

    elif hg in ("crested_helm", "horned_helm", "solar_helm"):
        # Open-faced menacing Gothic War-Helm: solid shell covers back/sides/crown while open window faces FRONT (+Z)!
        def helm_fn(u, v):
            # a centered around pi (back) sweeping +/- 2.15 rad -> front window open across [-0.99, +0.99] rad!
            a = math.pi + (-2.15 + 4.30 * u)
            elev = -0.30 + 1.85 * v
            r = (skull_rx + 0.020) * (1.0 + 0.05 * math.exp(-((v - 0.5) / 0.28) ** 2))
            px = r * math.cos(elev * 0.86) * math.sin(a)
            pz = cz + r * 1.10 * math.cos(elev * 0.86) * math.cos(a)
            py = ey + 0.012 + (crown_y - ey + 0.032) * math.sin(elev * 0.86)
            return (px, py, pz)

        bm_hm = build_uv_grid_bmesh(helm_fn, 24, 12, u_closed=False, uv_scale=(2.0, 1.4))
        create_mesh_object(f"{prefix}_WarHelm", bm_hm, plate_mat, arm_obj, body, rigid_bone="head", solidify=0.0055)

        # Sculpted upper-dome brow visor curving over forehead above eyes
        brow_pts = [((skull_rx + 0.022) * math.sin(a), ey + 0.044 - 0.014 * math.cos(a), cz + (skull_rx + 0.026) * 1.08 * math.cos(a))
                    for a in np.linspace(-1.45, 1.45, 19)]
        add_trim_curve(f"{prefix}_HelmBrowRim", brow_pts, radius=0.0068, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="head")

        # Swept Gothic center keel crest + short nasal spike + twin menacing horns!
        crest_pts = [(0.0, ey + 0.052 + 0.098 * math.sin(t * math.pi), cz + 0.112 * math.cos(t * math.pi)) for t in np.linspace(0.08, 0.96, 14)]
        add_trim_curve(f"{prefix}_HelmCrest", crest_pts, radius=0.0080, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="head")

        bm_hrn = bmesh.new()
        add_3d_spike(bm_hrn, (0.0, ey + 0.036, ez + 0.020), (0.0, -0.88, 0.46), radius=0.0075, height=0.036)
        horn_len = 0.145 if hg in ("horned_helm", "solar_helm") else 0.095
        for s in (-1.0, 1.0):
            _add_curved_horn(bm_hrn, (s * (skull_rx + 0.018), ey + 0.056, cz + 0.020),
                             (s * 0.72, 0.58, 0.22), (-s * 0.20, 0.96, 0.0),
                             length=horn_len, r0=0.016, curve=0.058)
        create_mesh_object(f"{prefix}_HelmHorns", bm_hrn, trim_mat, arm_obj, body, rigid_bone="head")

        if hg == "solar_helm":
            bm_sg = bmesh.new()
            _add_glow_orb(bm_sg, (0.0, ey + 0.068, ez + 0.020), radius=0.015)
            create_mesh_object(f"{prefix}_HelmSolarGem", bm_sg, glow_mat, arm_obj, body, rigid_bone="head")

    elif hg in ("valkyrie_tiara", "horned_tiara", "solar_crown", "alchemist_crown", "assassin_circlet", "seraph_halo", "abyss_crown"):
        # Alluring Gothic Circlet / Horned Valkyrie Tiara / Mythic Crown (leaves face & AAA hair 100% visible!)
        band_y = ey + 0.052
        pts = [((skull_rx + 0.012) * math.sin(a), band_y - 0.012 * math.cos(a), cz + (skull_rx + 0.016) * 1.06 * math.cos(a))
               for a in np.linspace(-2.1, 2.1, 22)]
        add_trim_curve(f"{prefix}_CrownBand", pts, radius=0.0046, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="head")

        bm_cr = bmesh.new()
        bm_cg = bmesh.new()
        add_3d_spike(bm_cr, (0.0, band_y - 0.006, ez + 0.016), (0.0, 0.92, 0.38), radius=0.007, height=0.042)
        _add_glow_orb(bm_cg, (0.0, band_y - 0.008, ez + 0.018), radius=0.0095)

        if hg in ("valkyrie_tiara", "horned_tiara", "solar_crown", "abyss_crown"):
            h_l = 0.095 if hg in ("horned_tiara", "solar_crown", "abyss_crown") else 0.068
            for s in (-1.0, 1.0):
                _add_curved_horn(bm_cr, (s * 0.068, band_y + 0.004, cz + 0.042),
                                 (s * 0.65, 0.72, 0.10), (-s * 0.20, 0.95, -0.15),
                                 length=h_l, r0=0.0085, curve=0.036)
        if hg in ("seraph_halo", "solar_crown"):
            # Floating radiant crown halo ring orbiting behind the crown!
            halo_pts = [(0.115 * math.cos(a), crown_y + 0.025 + 0.115 * math.sin(a), cz - 0.088) for a in np.linspace(0, 2.0 * math.pi, 28, endpoint=False)]
            add_trim_curve(f"{prefix}_HeadHaloRing", halo_pts, radius=0.0055, material=glow_mat, arm_obj=arm_obj, body=body, rigid_bone="head", closed=True)
        create_mesh_object(f"{prefix}_CrownOrnaments", bm_cr, trim_mat, arm_obj, body, rigid_bone="head")
        create_mesh_object(f"{prefix}_CrownGem", bm_cg, glow_mat, arm_obj, body, rigid_bone="head")

    elif hg in ("scarf_hood", "shadow_mask", "plague_collar"):
        # Edgy High Collar / Assassin Crimson Scarf (frames jaw dramatically while showing eyes & swept hair!)
        nk_y = float(body.joint("neck")[1]) - float(getattr(body, "neck_y_drop", 0.0)) * 0.45
        collar_mat = cloth_mat if hg == "scarf_hood" else plate_mat

        def collar_fn(u, v):
            a = -2.85 + 5.70 * u
            r = 0.084 + 0.026 * v + 0.012 * math.sin(a * 2.0) * v
            yv = nk_y - 0.024 + (0.095 if hg == "plague_collar" else 0.072) * v + 0.024 * v * (-math.cos(a))
            return (r * math.sin(a), yv, cz + r * math.cos(a))

        bm_col = build_uv_grid_bmesh(collar_fn, 24, 8, u_closed=False, uv_scale=(2.0, 1.0))
        create_mesh_object(f"{prefix}_EdgyCollar", bm_col, collar_mat, arm_obj, body, rigid_bone="chest", solidify=0.0045)
        c_rim = [collar_fn(k / 20.0, 0.96) for k in range(21)]
        add_trim_curve(f"{prefix}_CollarTrim", c_rim, radius=0.0036, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="chest")


def _build_legendary_aura_wings_and_halo(prefix, body, mats, arm_obj, cfg, female=True):
    """Builds dramatic sculpted Mythic back/shoulder energy wings, halos & floating blades for Legendary armor!"""
    lw = cfg["leg_wing"]
    if not lw:
        return

    trim_mat = mats[cfg["trim"]]
    plate_mat = mats[cfg["plate"]]
    glow_mat = mats[cfg["glow"]]

    p_lift = float(getattr(body, "pelvis_y_lift", 0.0))
    nk_drop = float(getattr(body, "neck_y_drop", 0.0))
    ch_j = body.joint("chest")
    sh_y = float(body.joint("upperarm_l")[1]) - nk_drop * 0.15
    cz = float(ch_j[2]) - 0.145
    cy = sh_y + 0.015
    sc = 0.88 if female else 1.06

    bm_metal = bmesh.new()
    bm_energy = bmesh.new()

    if lw == "aether":
        # Schuetze Legendary ("Aethersturm-Souveraen"): Twin lightning-conductor shoulder coils + segmented floating storm halo!
        for s in (-1.0, 1.0):
            coil_pts = [
                (s * (0.11 + 0.24 * math.sin(t * 2.2)) * sc,
                 cy - 0.04 + 0.24 * t * sc,
                 cz - 0.03 - 0.08 * math.sin(t * math.pi))
                for t in np.linspace(0.0, 1.0, 14)
            ]
            add_trim_curve(f"{prefix}_LegAetherCoil_{'L' if s > 0 else 'R'}", coil_pts,
                           radius=0.0085 * sc, material=trim_mat, arm_obj=arm_obj, body=body, rigid_bone="chest")
            # Blazing plasma arc tips + floating lightning crystal shards
            _add_glow_orb(bm_energy, coil_pts[-1], radius=0.026 * sc)
            _add_glow_orb(bm_energy, coil_pts[7], radius=0.018 * sc)
            for k in range(3):
                ang = (0.35 + 0.42 * k) * s
                p0 = (s * (0.20 + 0.06 * k) * sc, cy + (0.04 + 0.07 * k) * sc, cz - 0.08)
                _add_curved_horn(bm_energy, p0, (s * 0.78, 0.55 + 0.15 * k, -0.25), (0.0, 1.0, 0.0),
                                 length=(0.18 - 0.02 * k) * sc, r0=0.014 * sc, curve=0.04 * sc)
        # Segmented glowing storm halo behind upper back
        halo_pts = [(0.22 * sc * math.cos(a), cy + 0.12 * sc + 0.22 * sc * math.sin(a), cz - 0.07)
                    for a in np.linspace(0.0, 2.0 * math.pi, 32, endpoint=False)]
        add_trim_curve(f"{prefix}_LegAetherHalo", halo_pts, radius=0.0065 * sc, material=glow_mat,
                       arm_obj=arm_obj, body=body, rigid_bone="chest", closed=True)

    elif lw == "solar":
        # Bollwerk Legendary ("Sonnenbastion-Aegis"): Sweeping molten-gold cathedral angel-wings + blazing solar halo!
        for s in (-1.0, 1.0):
            # 5 sweeping armored gold wing-feathers with glowing solar energy tips on each side!
            for k in range(5):
                t_k = k / 4.0
                base = (s * 0.08 * sc, cy + (0.06 - 0.05 * k) * sc, cz - 0.02)
                w_len = (0.44 - 0.045 * k) * sc
                dir_v = (s * (0.85 - 0.08 * k), 0.55 - 0.28 * k, -0.34)
                _add_curved_horn(bm_metal, base, dir_v, (-s * 0.15, 0.90, -0.20),
                                 length=w_len * 0.62, r0=0.022 * sc, curve=0.08 * sc)
                mid = (base[0] + dir_v[0] * w_len * 0.52, base[1] + dir_v[1] * w_len * 0.52 + 0.05 * sc, base[2] + dir_v[2] * w_len * 0.52)
                _add_curved_horn(bm_energy, mid, dir_v, (0.0, 0.85, -0.25),
                                 length=w_len * 0.58, r0=0.018 * sc, curve=0.06 * sc)
        # Giant golden cathedral solar sun-halo ring
        halo_pts = [(0.25 * sc * math.cos(a), cy + 0.14 * sc + 0.25 * sc * math.sin(a), cz - 0.06)
                    for a in np.linspace(0.0, 2.0 * math.pi, 36, endpoint=False)]
        add_trim_curve(f"{prefix}_LegSolarHalo", halo_pts, radius=0.009 * sc, material=trim_mat,
                       arm_obj=arm_obj, body=body, rigid_bone="chest", closed=True)
        halo_in = [(0.21 * sc * math.cos(a), cy + 0.14 * sc + 0.21 * sc * math.sin(a), cz - 0.065)
                   for a in np.linspace(0.0, 2.0 * math.pi, 32, endpoint=False)]
        add_trim_curve(f"{prefix}_LegSolarHaloGlow", halo_in, radius=0.006 * sc, material=glow_mat,
                       arm_obj=arm_obj, body=body, rigid_bone="chest", closed=True)

    elif lw == "seraph":
        # Feldscher Legendary ("Seraphim-Elixier"): Orbiting gilded astrolabe rings + floating emerald crystal shards!
        for ri, (rad, tilt_x, tilt_z, mat_r) in enumerate((
            (0.27 * sc, 0.25, 0.0, trim_mat),
            (0.22 * sc, -0.35, 0.30, glow_mat),
            (0.16 * sc, 0.15, -0.40, trim_mat),
        )):
            r_pts = []
            for a in np.linspace(0.0, 2.0 * math.pi, 32, endpoint=False):
                lx = rad * math.cos(a)
                ly = rad * math.sin(a) * math.cos(tilt_x)
                lz = rad * math.sin(a) * math.sin(tilt_x) + rad * math.cos(a) * math.sin(tilt_z) * 0.4
                r_pts.append((lx, cy + 0.12 * sc + ly, cz - 0.07 + lz))
            add_trim_curve(f"{prefix}_LegSeraphRing_{ri}", r_pts, radius=0.0065 * sc, material=mat_r,
                           arm_obj=arm_obj, body=body, rigid_bone="chest", closed=True)
        # 6 orbiting emerald reliquary crystal shards
        for k in range(6):
            a = 2.0 * math.pi * k / 6.0 + 0.52
            px = 0.29 * sc * math.cos(a)
            py = cy + 0.12 * sc + 0.29 * sc * math.sin(a)
            _add_glow_orb(bm_energy, (px, py, cz - 0.07), radius=0.022 * sc, segs=6, rings=4)
            add_3d_spike(bm_energy, (px, py, cz - 0.07), (math.cos(a), math.sin(a), -0.15), radius=0.014 * sc, height=0.075 * sc)

    elif lw == "abyss":
        # Klinge Legendary ("Abgrund-Finsternis"): Fanned array of 6 floating crimson-violet obsidian shadow-blades!
        for s in (-1.0, 1.0):
            for k in range(3):
                ang = math.radians(18.0 + 24.0 * k)
                base = (s * (0.14 + 0.04 * k) * sc, cy + (0.10 - 0.06 * k) * sc, cz - 0.05 - 0.02 * k)
                dir_v = (s * math.cos(ang), math.sin(ang) + 0.22 - 0.20 * k, -0.30)
                _add_curved_horn(bm_metal, base, dir_v, (-s * 0.30, 0.90, 0.0),
                                 length=(0.38 - 0.03 * k) * sc, r0=0.020 * sc, curve=0.095 * sc)
                # Glowing crimson-violet soulfire blade core parallel to each shadow-blade
                b_g = (base[0] + s * 0.015, base[1] + 0.015, base[2] - 0.01)
                _add_curved_horn(bm_energy, b_g, dir_v, (-s * 0.25, 0.92, 0.0),
                                 length=(0.35 - 0.03 * k) * sc, r0=0.011 * sc, curve=0.088 * sc)

    if len(bm_metal.verts) > 0:
        create_mesh_object(f"{prefix}_LegWingFrame", bm_metal, plate_mat if lw == "abyss" else trim_mat,
                           arm_obj, body, rigid_bone="chest")
    else:
        bm_metal.free()
    if len(bm_energy.verts) > 0:
        create_mesh_object(f"{prefix}_LegWingEnergy", bm_energy, glow_mat, arm_obj, body, rigid_bone="chest")
    else:
        bm_energy.free()


# --------------------------------------------------------------------------- Torso Armor (Male Bulky/Edgy vs Female Sex-Appeal!)
def _build_female_sex_appeal_torso(prefix, body, V, N, F, mats, arm_obj, cfg, cls_name):
    """Sculpts daring, high-sex-appeal Female armor conformally onto our verified v12 sculpted body!
    Features:
      - Deep push-up sweetheart cleavage corset-bustier with metallic rim piping & center gemstone
      - Bare toned midriff & flat athletic belly cleanly showcased
      - Crisp high-cut armored V-bikini bottom framing shapely hips & glutes
    """
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    cloth_mat = mats[cfg["cloth"]]
    leather_mat = mats[cfg["leather"]]
    glow_mat = mats[cfg["glow"]]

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

    # Measure exact sculpted v12 bust apex & inframammary crease!
    torso_z = float(np.median(z[(y > pelvis_y + 0.08) & (y < neck_y - 0.12) & (ax < 0.12)]))
    bust_m = (y > pelvis_y + 0.12) & (y < neck_y - 0.08) & (ax > 0.025) & (ax < 0.120) & (z > torso_z + 0.04)
    if bust_m.any():
        apex_p = V[bust_m][int(np.argmax(z[bust_m]))]
        bx, by, bz = abs(float(apex_p[0])), float(apex_p[1]), float(apex_p[2])
    else:
        bx, by, bz = 0.064, pelvis_y + 0.29, torso_z + 0.10
    under_m = (np.abs(ax - bx) < 0.026) & (y > by - 0.090) & (y < by - 0.014) & (z > torso_z + 0.025) & (N[:, 1] < -0.22)
    y_crease = float(y[under_m].min()) - 0.006 if under_m.any() else (by - 0.058)

    # --- 1. Plunging Push-Up Sweetheart Cleavage Armored Bustier ---
    # Deep plunging center V shows lush upper-inner cleavage; sleek corset lower hem stops cleanly above navel!
    # Klinge & Feldscher show slightly more bare midriff; Schuetze & Bollwerk have a sleek pointed corset V-tab!
    is_corset_tab = cls_name in ("schuetze", "bollwerk")
    az = np.arctan2(x, z - (torso_z - 0.025))
    front_c = np.clip(np.cos(az), 0.0, 1.0)
    sa = np.abs(np.sin(az))

    # Sweetheart top neckline: deep V plunge at sternum (ax=0 -> y_crease + 0.018), rises cleanly over cup peaks (ax=bx -> by + 0.036),
    # then sweeps cleanly down under arms across the back!
    cup_arch = np.exp(-(((ax - bx) / 0.048) ** 2))
    y_top_front = (y_crease + 0.016) + (by + 0.034 - (y_crease + 0.016)) * cup_arch
    y_top_back = y_crease + 0.052
    w_back = smoothstep_np(0.15, -0.18, np.cos(az))
    y_top_bustier = y_top_front * (1.0 - w_back) + y_top_back * w_back

    # Bottom edge: bare toned midriff cleanly exposed! Pointed V-corset dip at center for Schuetze/Bollwerk
    y_bot_base = y_crease - (0.048 if is_corset_tab else 0.024)
    v_tab = (0.038 if is_corset_tab else 0.012) * np.exp(-((ax / 0.046) ** 2)) * front_c
    y_bot_bustier = y_bot_base - v_tab + 0.018 * w_back

    d_top = y - y_top_bustier
    d_bot = y_bot_bustier - y
    d_arm = ax - (sh_x - 0.018)
    sdf_bustier = np.maximum.reduce([d_top, d_bot, d_arm])

    # Sculpted push-up armor cup thickness + crisp raised sweetheart neckline rim!
    bustier_mat = plate_mat if cls_name in ("bollwerk", "klinge") else (cloth_mat if cls_name == "feldscher" else plate_mat)
    _extract_iso_garment(f"{prefix}_CleavageBustier", V, N, F, sdf_bustier, bustier_mat, arm_obj, body,
                         lift=0.0040, rim_boost=0.0024, solidify=0.0032)

    # Raised metallic sweetheart-neckline & under-wire gold/silver trim band framing the cleavage!
    sdf_neck_trim = np.maximum.reduce([np.abs(y - (y_top_bustier - 0.004)) - 0.0065, d_arm, y_bot_bustier - y])
    _extract_iso_garment(f"{prefix}_BustierNeckTrim", V, N, F, sdf_neck_trim, trim_mat, arm_obj, body,
                         lift=0.0064, rim_boost=0.0014, solidify=0.0024)

    # Sculpted Gothic armored neck choker + cleavage halter straps connecting bustier peaks to collar!
    y_chok = neck_y - 0.002
    sdf_choker = np.maximum(np.abs(y - y_chok) - 0.011, ax - 0.068)
    _extract_iso_garment(f"{prefix}_GothicChoker", V, N, F, sdf_choker, plate_mat, arm_obj, body,
                         lift=0.0046, rim_boost=0.0018, solidify=0.0026)

    t_st = np.clip((y - (by + 0.020)) / max((y_chok - 0.006) - (by + 0.020), 1e-4), 0.0, 1.0)
    strap_x = (bx - 0.004) * (1.0 - t_st) + 0.038 * t_st
    sdf_straps = np.maximum.reduce([
        np.abs(ax - strap_x) - 0.0065,
        (by + 0.018) - y,
        y - (y_chok + 0.004),
        (torso_z - 0.020) - z,
    ])
    _extract_iso_garment(f"{prefix}_BustierStraps", V, N, F, sdf_straps, trim_mat, arm_obj, body,
                         lift=0.0044, rim_boost=0.0012, solidify=0.0022)

    # Glowing sternum brooch / Aether-Solar-Seraph-Abyss heart crystal nestled right below cleavage!
    st_m = (ax < 0.018) & (np.abs(y - (y_crease + 0.002)) < 0.02) & (z > torso_z)
    z_st = float(z[st_m].max()) if st_m.any() else (torso_z + 0.085)
    bm_st = bmesh.new()
    add_3d_cog_medallion(bm_st, (0.0, y_crease + 0.004, z_st + 0.009), (0.0, 0.0, 1.0), radius=0.022, depth=0.008, teeth=8)
    create_mesh_object(f"{prefix}_CleavageBrooch", bm_st, trim_mat, arm_obj, body, rigid_bone="chest")
    bm_sg = bmesh.new()
    _add_glow_orb(bm_sg, (0.0, y_crease + 0.004, z_st + 0.014), radius=0.0115)
    create_mesh_object(f"{prefix}_CleavageGem", bm_sg, glow_mat, arm_obj, body, rigid_bone="chest")

    # --- 2. Sexy High-Cut Armored V-Bikini Bottom (matching our crisp v12 V-cut!) ---
    crotch_m = (ax < 0.010) & (y > pelvis_y - 0.18) & (y < pelvis_y - 0.04)
    crotch_y = max(float(y[crotch_m].min()), pelvis_y - 0.150) if crotch_m.any() else (pelvis_y - 0.142)
    hip_band_m = (np.abs(y - (pelvis_y - 0.01)) < 0.045) & (ax < 0.26)
    hip_w = float(ax[hip_band_m].max()) if hip_band_m.any() else 0.165

    az_p = np.arctan2(x, z - pelvis_z)
    ca_p = np.cos(az_p)
    sa_p = np.abs(np.sin(az_p))
    y_top_f = (pelvis_y - 0.036) + 0.088 * (sa_p ** 0.90)
    y_top_b = (pelvis_y - 0.010) + 0.060 * (sa_p ** 0.92)
    w_bp = smoothstep_np(0.18, -0.18, ca_p)
    y_top_bik = y_top_f * (1.0 - w_bp) + y_top_b * w_bp

    y_leg_base = crotch_y + 0.012
    u_leg = np.clip((y - y_leg_base) / max((pelvis_y + 0.048) - y_leg_base, 1e-4), 0.0, 1.0)
    is_back_s = smoothstep_np(pelvis_z + 0.02, pelvis_z - 0.04, z)
    half_w_f = 0.022 + (hip_w + 0.010 - 0.022) * (u_leg ** 1.45)
    half_w_b = 0.020 + (hip_w + 0.010 - 0.020) * (u_leg ** 2.15)
    allowed_ax = half_w_f * (1.0 - is_back_s) + half_w_b * is_back_s
    allowed_ax = np.where(y < y_leg_base, np.minimum(allowed_ax, 0.018), allowed_ax)
    sdf_side = np.maximum.reduce([np.abs(y - (y_top_bik - 0.007)) - 0.007, (pelvis_y - 0.03) - y, ax - 0.25])
    sdf_core = np.maximum.reduce([y - y_top_bik, ax - allowed_ax, (crotch_y - 0.008) - y, ax - 0.25])
    sdf_bik = np.minimum(sdf_core, np.maximum(sdf_side, y - y_top_bik))
    cleft_ex = 0.0038 * np.exp(-((ax / 0.022) ** 2)) * is_back_s * smoothstep_np(crotch_y - 0.01, pelvis_y + 0.02, y)

    _extract_iso_garment(f"{prefix}_ArmoredVBikini", V, N, F, sdf_bik, plate_mat, arm_obj, body,
                         lift=0.0038, rim_boost=0.0018, extra_lift=cleft_ex, solidify=0.0024)


def _build_male_bulky_edgy_torso(prefix, body, V, N, F, mats, arm_obj, cfg, cls_name):
    """Sculpts bulky, muscular, edgy Gothic Male torso armor (plate cuirass, armored lapel coat, muscular ab-lames, glowing heart core!)."""
    plate_mat = mats[cfg["plate"]]
    trim_mat = mats[cfg["trim"]]
    cloth_mat = mats[cfg["cloth"]]
    leather_mat = mats[cfg["leather"]]
    glow_mat = mats[cfg["glow"]]

    x, y, z = V[:, 0], V[:, 1], V[:, 2]
    ax = np.abs(x)
    pelvis_j = body.joint("pelvis")
    chest_j = body.joint("chest")
    neck_j = body.joint("neck")
    sh_l = body.joint("upperarm_l")
    p_lift = float(getattr(body, "pelvis_y_lift", 0.0))
    nk_drop = float(getattr(body, "neck_y_drop", 0.0))
    pelvis_y = float(pelvis_j[1]) + p_lift
    chest_y = float(chest_j[1]) + p_lift * 0.45
    neck_y = float(neck_j[1]) - nk_drop * 0.45
    sh_x = abs(float(sh_l[0]))

    torso_z = float(np.median(z[(y > pelvis_y + 0.08) & (y < neck_y - 0.12) & (ax < 0.14)]))
    front_m = smoothstep_np(torso_z, torso_z + 0.08, z)

    # 1. Quilted dark gambeson / armored under-hauberk covering torso & upper arms (zero gaps!)
    y_col_top = neck_y - (0.018 if cls_name == "feldscher" else 0.004)
    # Feldscher Standard shows daring heroic bare upper-chest V just like classes_lineup_ingame.png!
    if cls_name == "feldscher" and cfg["leg_wing"] is None:
        v_cut = (neck_y - 0.17) + 1.55 * ax
        d_top_under = np.where(z > torso_z + 0.02, y - np.minimum(y_col_top, v_cut), y - y_col_top)
    else:
        d_top_under = y - y_col_top

    sdf_under = np.maximum.reduce([d_top_under, (pelvis_y - 0.02) - y, ax - (sh_x + 0.14)])
    _extract_iso_garment(f"{prefix}_UnderHauberk", V, N, F, sdf_under,
                         mats["dark_cloth"] if cls_name in ("bollwerk", "klinge") else cloth_mat,
                         arm_obj, body, lift=0.0055, rim_boost=0.0014, solidify=0.0032)

    # 2. Bulky Sculpted Muscular Gothic Plate Cuirass (chiseled armored pec slabs + 6-pack fauld ridges!)
    pec_y = chest_y + 0.145
    pec_l = np.exp(-(((x - 0.098) / 0.086) ** 2 + ((y - pec_y) / 0.058) ** 2))
    pec_r = np.exp(-(((x + 0.098) / 0.086) ** 2 + ((y - pec_y) / 0.058) ** 2))
    ab_ridges = sum(
        np.exp(-(((ax - 0.044) / 0.034) ** 2 + ((y - (chest_y + 0.045 - k * 0.060)) / 0.020) ** 2))
        for k in range(3)
    )
    # Bold bulky chest armor thickness (+20mm over pecs!) so males look massive, muscular & formidable!
    extra_bulk = (0.020 * np.clip(pec_l + pec_r, 0.0, 1.0) + 0.010 * np.clip(ab_ridges, 0.0, 1.0)) * front_m

    y_cuirass_top = neck_y - 0.022
    if cls_name == "feldscher" and cfg["leg_wing"] is None:
        d_c_top = np.where(z > torso_z + 0.02, y - np.minimum(y_cuirass_top, (neck_y - 0.18) + 1.60 * ax), y - y_cuirass_top)
    else:
        d_c_top = y - y_cuirass_top

    sdf_cuirass = np.maximum.reduce([
        d_c_top,
        (pelvis_y + 0.035) - y,
        ax - (sh_x - 0.006),
    ])
    cuirass_mat = plate_mat if cls_name in ("bollwerk", "klinge") or cfg["leg_wing"] is not None else cloth_mat
    _extract_iso_garment(f"{prefix}_MuscularCuirass", V, N, F, sdf_cuirass, cuirass_mat, arm_obj, body,
                         lift=0.0115 if cls_name == "bollwerk" else 0.0088, rim_boost=0.0032,
                         extra_lift=extra_bulk, solidify=0.0062)

    # Raised Gothic V-chevron & horizontal fauld metallic filigree ribs breaking up the breastplate!
    v_rib = np.abs((y - (pec_y - 0.045)) - 0.85 * ax) - 0.011
    fauld_ribs = np.minimum(
        np.abs(y - (chest_y + 0.015)) - 0.009,
        np.abs(y - (pelvis_y + 0.095)) - 0.009,
    )
    sdf_ribs = np.maximum.reduce([np.minimum(v_rib, fauld_ribs), (torso_z - 0.01) - z, ax - (sh_x - 0.02), (pelvis_y + 0.05) - y, y - (neck_y - 0.04)])
    _extract_iso_garment(f"{prefix}_CuirassFiligreeRibs", V, N, F, sdf_ribs, trim_mat, arm_obj, body,
                         lift=0.0165 if cls_name == "bollwerk" else 0.0135, rim_boost=0.0020,
                         extra_lift=extra_bulk * 0.95, solidify=0.0040)

    # 3. Bold Armored Gorget / Collar Rim + Glowing Sternum Core Starburst!
    gorget_sdf = np.maximum.reduce([
        np.abs(y - (neck_y - 0.022)) - 0.026,
        ax - 0.145,
        (torso_z - 0.08) - z if cls_name == "feldscher" else np.full_like(z, -1.0),
    ])
    _extract_iso_garment(f"{prefix}_ArmoredGorget", V, N, F, gorget_sdf, trim_mat, arm_obj, body,
                         lift=0.0135, rim_boost=0.0025, solidify=0.0048)

    st_m = (ax < 0.022) & (np.abs(y - (pec_y - 0.005)) < 0.03) & (z > torso_z)
    z_st = float(z[st_m].max()) if st_m.any() else (torso_z + 0.13)
    bm_st = bmesh.new()
    add_3d_cog_medallion(bm_st, (0.0, pec_y - 0.005, z_st + 0.028), (0.0, 0.0, 1.0), radius=0.048, depth=0.015, teeth=8)
    for k in range(4):
        a = k * math.pi * 0.5 + math.pi * 0.25
        add_3d_spike(bm_st, (0.042 * math.cos(a), pec_y - 0.005 + 0.042 * math.sin(a), z_st + 0.026),
                     (math.cos(a) * 0.85, math.sin(a) * 0.85, 0.52), radius=0.0075, height=0.032 * cfg["spikes"])
    # Upright twin Gothic collar-wing spikes framing neck/jaw!
    for s in (-1.0, 1.0):
        _add_curved_horn(bm_st, (s * 0.105, neck_y - 0.015, torso_z + 0.035),
                         (s * 0.35, 0.92, 0.12), (-s * 0.15, 0.96, 0.0),
                         length=0.092 * cfg["spikes"], r0=0.013, curve=0.028)
    create_mesh_object(f"{prefix}_ChestCrest", bm_st, trim_mat, arm_obj, body, rigid_bone="chest")

    bm_sg = bmesh.new()
    _add_glow_orb(bm_sg, (0.0, pec_y - 0.005, z_st + 0.036), radius=0.022)
    create_mesh_object(f"{prefix}_ChestCoreGlow", bm_sg, glow_mat, arm_obj, body, rigid_bone="chest")

    if cls_name in ("schuetze", "klinge") or cfg["asymmetric_pauldron"]:
        band_diag = np.abs((y - (pelvis_y + 0.06)) - (x + 0.12) * 1.45) - 0.022
        sdf_band = np.maximum.reduce([band_diag, (pelvis_y + 0.04) - y, y - (neck_y - 0.03), ax - (sh_x - 0.01)])
        _extract_iso_garment(f"{prefix}_ChestBandolier", V, N, F, sdf_band, leather_mat, arm_obj, body,
                             lift=0.0155, rim_boost=0.0020, solidify=0.0040)


# --------------------------------------------------------------------------- Main Hero Builder
_SESSION_CACHE = {
    "mats": None,
    "hair_mats": None,
    "sex_mats": {},
    "body_cache": {},
}


def _clear_scene_keep_materials():
    """Removes scene objects, meshes, armatures, and curves while preserving baked PBR materials & packed images."""
    for obj in list(bpy.data.objects):
        bpy.data.objects.remove(obj, do_unlink=True)
    for col in (bpy.data.meshes, bpy.data.armatures, bpy.data.curves):
        for datablock in list(col):
            if datablock.users == 0:
                col.remove(datablock)


def build_deep_armored_hero(cls_name, tier, female, root_dir, out_dir):
    """Builds a complete deep-modeled armored hero (.blend + .glb) layered onto our verified sexy body, head & AAA hair."""
    sex_tag = "f" if female else "m"
    tier_suf = "" if tier == "std" else f"_{tier}"
    slug = f"{cls_name}_{sex_tag}{tier_suf}"
    prefix = f"{cls_name.capitalize()}{sex_tag.upper()}{tier.capitalize()}"

    ref_name = "body_schuetze_f.obj" if female else "body_schuetze_m.obj"
    ref_obj = os.path.join(root_dir, "build", "outfit_reference", ref_name)
    mhb_path = os.path.join(root_dir, "assets", "human", "makehuman.mhb")
    cfg = get_style_config(cls_name, tier, female)

    if _SESSION_CACHE["mats"] is None:
        clear_scene()
        _SESSION_CACHE["mats"] = build_extended_armor_materials(size=512)
        _SESSION_CACHE["hair_mats"] = bake_aaa_hair_materials(size=1024)
    else:
        _clear_scene_keep_materials()

    mats = _SESSION_CACHE["mats"]
    hair_mats = _SESSION_CACHE["hair_mats"]

    heavy_male = (not female) and (cls_name in ("bollwerk", "schuetze") or tier in ("alt", "leg"))
    bulk_k = 0.0 if female else (1.0 if cls_name == "bollwerk" else 0.58)
    bkey = (sex_tag, heavy_male, bulk_k)

    if bkey not in _SESSION_CACHE["body_cache"]:
        body = RefBody(ref_obj)
        sculpt_standalone_sexy_body(body, ref_obj, mhb_path, female=female, heavy=heavy_male)
        if not female:
            v = body.v.copy()
            ch_y = float(body.joint("chest")[1]) + float(getattr(body, "pelvis_y_lift", 0.0)) * 0.45
            nk_y = float(body.joint("neck")[1]) - float(getattr(body, "neck_y_drop", 0.0)) * 0.45
            ax = np.abs(v[:, 0])
            chest_b = np.exp(-(((v[:, 1] - (ch_y + 0.14)) / 0.14) ** 2)) * smoothstep_np(0.28, 0.18, ax) * smoothstep_np(nk_y + 0.01, nk_y - 0.06, v[:, 1])
            v[:, 0] *= (1.0 + 0.065 * bulk_k * chest_b)
            v[:, 2] += 0.010 * bulk_k * chest_b * smoothstep_np(-0.04, 0.10, v[:, 2])
            body.update_vertices(v)
        lm = sculpt_standalone_attractive_head(body, mhb_path, female=female)
        v_rec = recess_covered_extremities(body, body.v, body.n, recess_hands=False, recess_feet=True)
        body.update_vertices(v_rec)
        V, N, F = _get_subsurf_body_surface(body)
        _SESSION_CACHE["body_cache"][bkey] = (body, lm, V, N, F)
    else:
        body, lm, V, N, F = _SESSION_CACHE["body_cache"][bkey]

    if sex_tag not in _SESSION_CACHE["sex_mats"]:
        body_mat = bake_sexy_body_material(body, root_dir, female=female, size=1024)
        head_mat = bake_dedicated_head_material(body, lm, female=female, size=1024)
        _SESSION_CACHE["sex_mats"][sex_tag] = (body_mat, head_mat)
    else:
        body_mat, head_mat = _SESSION_CACHE["sex_mats"][sex_tag]

    arm_obj = create_armature(body)

    # 1. Exact grafted verified sexy body + attractive head + morphed eyes/lashes!
    build_grafted_body_with_head_mesh(f"{prefix}_BodyHead", body, lm, body_mat, head_mat, arm_obj)
    build_morphed_eyes_and_lashes(body, lm, mats, arm_obj, prefix=f"{prefix}_Head", female=female)

    # 2. Verified AAA alpha-masked hair cards + feathered beard!
    if cfg["headgear"] not in ("crested_helm", "horned_helm", "solar_helm"):
        build_aaa_hair_variation(cfg["hair"], body, lm, mats, arm_obj, hair_mats=hair_mats)

    # 3. Deep-modeled Gothic armor layers (Male: bulky/muscular/edgy; Female: sex appeal!)
    if female:
        _build_female_sex_appeal_torso(prefix, body, V, N, F, mats, arm_obj, cfg, cls_name)
    else:
        _build_male_bulky_edgy_torso(prefix, body, V, N, F, mats, arm_obj, cfg, cls_name)

    _build_edgy_pauldrons(prefix, body, mats, arm_obj, cfg, female=female)
    _build_arm_bracers_and_gauntlets(prefix, body, mats, arm_obj, cfg, female=female)
    _build_war_belt_and_coattails(prefix, body, V, N, F, mats, arm_obj, cfg, female=female)
    _build_boots_and_leg_armor(prefix, body, V, N, F, mats, arm_obj, cfg, female=female)
    _build_headgear(prefix, body, lm, mats, arm_obj, cfg, female=female)
    _build_legendary_aura_wings_and_halo(prefix, body, mats, arm_obj, cfg, female=female)

    blend_path = os.path.join(out_dir, f"{slug}.blend")
    glb_path = os.path.join(out_dir, f"{slug}.glb")
    save_and_export_hero(blend_path, glb_path)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    out_dir = os.path.join(root, "assets", "models", "heroes_deep")
    os.makedirs(out_dir, exist_ok=True)

    only_cls = None
    only_sex = None
    only_tier = None
    args = sys.argv
    if "--only" in args and args.index("--only") + 1 < len(args):
        only_cls = args[args.index("--only") + 1].strip().lower()
    if "--sex" in args and args.index("--sex") + 1 < len(args):
        only_sex = args[args.index("--sex") + 1].strip().lower()
    if "--tier" in args and args.index("--tier") + 1 < len(args):
        only_tier = args[args.index("--tier") + 1].strip().lower()

    classes = ("schuetze", "bollwerk", "feldscher", "klinge")
    tiers = ("std", "alt", "leg")
    sexes = (("f", True), ("m", False))

    for sex_tag, female in sexes:
        if only_sex and sex_tag != only_sex:
            continue
        for tier in tiers:
            if only_tier and tier != only_tier:
                continue
            for cls_name in classes:
                if only_cls and cls_name != only_cls:
                    continue
                build_deep_armored_hero(cls_name, tier, female, root, out_dir)


if __name__ == "__main__":
    main()

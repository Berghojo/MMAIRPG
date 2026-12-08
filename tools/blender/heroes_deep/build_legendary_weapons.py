"""Deep-Modeled 5-Piece Legendary Weapon Set (Blender 4.0.2 .blend + PBR Emissive .glb).

Builds one iconic endgame Mythic/Legendary weapon per class (+ Bollwerk's Legendary Greatshield)
matching the exact engine grip/socket coordinate conventions in `game/pbr_assets.cpp`:

  1. `leg_aether_rifle.{blend,glb}`   — Schuetze: "Donnerlauf der Aetherstuerme"
     Victorian-Gothic twin-coil Aether rail-rifle with carved dragon-horn muzzle, brass capacitor
     drum, glowing cyan plasma rail chamber, and crystal holographic sight.
  2. `leg_abyssal_hammer.{blend,glb}` — Bollwerk MH: "Sonnenbrecher"
     Towering gilded obsidian cathedral warhammer with blazing molten-gold furnace core, 4-sided
     flanged Gothic impact spikes, engraved rune haft, and solar pommel crystal.
  3. `leg_aegis_shield.{blend,glb}`   — Bollwerk OH: "Aegis der Ewigen Bastion"
     Winged Gothic greatshield with massive 3D gilded sun-cogwheel emblem, blazing solar heart gem,
     flanged horned upper wings, riveted gilded rim, and razor bottom spike.
  4. `leg_seraph_staff.{blend,glb}`   — Feldscher: "Stab des Seraphim-Elixiers"
     Sculpted ivory-gold crescent-wing reliquary staff cradling a floating celestial emerald prism
     inside twin orbiting golden astrolabe rings.
  5. `leg_eclipse_blade.{blend,glb}`  — Klinge Dual-Wield: "Finsternisklinge"
     Wickedly curved serrated obsidian-and-crimson-runic crescent war-glaive with horned crossguard,
     blazing crimson-violet soulfire blade spine, and void-crystal pommel.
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
    add_3d_cog_medallion,
    add_3d_spike,
    build_uv_grid_bmesh,
    clear_scene,
    to_bl,
)
from build_armor_classes import _add_curved_horn, _add_glow_orb, build_extended_armor_materials


def _make_static_obj(name, bm, material, solidify=0.0):
    uv_layer = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for lp in f.loops:
            if lp[uv_layer].uv.length_squared == 0.0:
                lp[uv_layer].uv = (lp.vert.co.x * 4.0 + lp.vert.co.y * 2.0, lp.vert.co.z * 4.0)
    mesh = bpy.data.meshes.new(name)
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(material)
    mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    if solidify > 0.0:
        sol = obj.modifiers.new("Solidify", "SOLIDIFY")
        sol.thickness = solidify
        sol.offset = 0.0
        bpy.ops.object.modifier_apply(modifier=sol.name)
    tri = obj.modifiers.new("Triangulate", "TRIANGULATE")
    tri.quad_method = "BEAUTY"
    bpy.ops.object.modifier_apply(modifier=tri.name)
    obj.select_set(False)
    return obj


def _add_tube_eng(bm, p0, p1, r0, r1, sides=14, caps=True):
    """Adds a tapered cylinder/tube in engine space between p0 and p1."""
    a = np.asarray(p0, dtype=np.float32)
    b = np.asarray(p1, dtype=np.float32)
    d = b - a
    L = float(np.linalg.norm(d))
    if L < 1e-6:
        return
    ax = d / L
    ref = np.array([0.0, 1.0, 0.0], dtype=np.float32) if abs(ax[1]) < 0.9 else np.array([1.0, 0.0, 0.0], dtype=np.float32)
    u = np.cross(ax, ref)
    u /= max(float(np.linalg.norm(u)), 1e-6)
    v = np.cross(ax, u)
    v /= max(float(np.linalg.norm(v)), 1e-6)

    ring0, ring1 = [], []
    for k in range(sides):
        ang = 2.0 * math.pi * k / sides
        off = u * math.cos(ang) + v * math.sin(ang)
        ring0.append(bm.verts.new(to_bl(a + off * r0)))
        ring1.append(bm.verts.new(to_bl(b + off * r1)))
    for k in range(sides):
        kn = (k + 1) % sides
        try:
            bm.faces.new((ring0[k], ring0[kn], ring1[kn], ring1[k]))
        except ValueError:
            pass
    if caps:
        try:
            bm.faces.new(list(reversed(ring0)))
        except ValueError:
            pass
        try:
            bm.faces.new(ring1)
        except ValueError:
            pass


def _add_box_eng(bm, center, half_ext):
    """Adds an axis-aligned box in engine space with smooth bevel."""
    cx, cy, cz = center
    hx, hy, hz = half_ext
    corners = [
        (cx - hx, cy - hy, cz - hz),
        (cx + hx, cy - hy, cz - hz),
        (cx + hx, cy + hy, cz - hz),
        (cx - hx, cy + hy, cz - hz),
        (cx - hx, cy - hy, cz + hz),
        (cx + hx, cy - hy, cz + hz),
        (cx + hx, cy + hy, cz + hz),
        (cx - hx, cy + hy, cz + hz),
    ]
    vs = [bm.verts.new(to_bl(p)) for p in corners]
    for fidx in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (0, 4, 7, 3), (1, 2, 6, 5)):
        try:
            bm.faces.new([vs[i] for i in fidx])
        except ValueError:
            pass


def _add_ring_eng(bm, center, normal, major_r, minor_r, segs=24, tube_sides=8):
    """Adds a 3D torus/astrolabe ring in engine space."""
    c = np.asarray(center, dtype=np.float32)
    n = np.asarray(normal, dtype=np.float32)
    n /= max(float(np.linalg.norm(n)), 1e-6)
    ref = np.array([1.0, 0.0, 0.0], dtype=np.float32) if abs(n[0]) < 0.9 else np.array([0.0, 1.0, 0.0], dtype=np.float32)
    u = np.cross(n, ref)
    u /= max(float(np.linalg.norm(u)), 1e-6)
    v = np.cross(n, u)
    v /= max(float(np.linalg.norm(v)), 1e-6)

    rings = []
    for i in range(segs):
        a = 2.0 * math.pi * i / segs
        rad_dir = u * math.cos(a) + v * math.sin(a)
        rc = c + rad_dir * major_r
        ring = []
        for j in range(tube_sides):
            b = 2.0 * math.pi * j / tube_sides
            pt = rc + (rad_dir * math.cos(b) + n * math.sin(b)) * minor_r
            ring.append(bm.verts.new(to_bl(pt)))
        rings.append(ring)
    for i in range(segs):
        inext = (i + 1) % segs
        for j in range(tube_sides):
            jn = (j + 1) % tube_sides
            try:
                bm.faces.new((rings[i][j], rings[inext][j], rings[inext][jn], rings[i][jn]))
            except ValueError:
                pass


def _export_weapon(out_dir, slug):
    blend_path = os.path.join(out_dir, f"{slug}.blend")
    glb_path = os.path.join(out_dir, f"{slug}.glb")
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    bpy.ops.export_scene.gltf(
        filepath=glb_path,
        export_format="GLB",
        export_yup=True,
        export_apply=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
    )
    kb = os.path.getsize(glb_path) // 1024
    print(f"[LEG WEAPON] Saved {blend_path} + exported {glb_path} ({kb} KB)")


# --------------------------------------------------------------------------- 1. Schuetze Legendary Rifle
def build_leg_aether_rifle(out_dir):
    clear_scene()
    mats = build_extended_armor_materials(size=512)
    bm_plate = bmesh.new()
    bm_trim = bmesh.new()
    bm_wood = bmesh.new()
    bm_glow = bmesh.new()

    # Sculpted dark-oxblood stock & ergonomic grip (-0.36 -> +0.18 along +Z)
    _add_box_eng(bm_wood, (0.0, -0.045, -0.22), (0.024, 0.048, 0.145))
    _add_tube_eng(bm_wood, (0.0, -0.075, -0.04), (0.0, -0.015, 0.02), 0.020, 0.024, sides=10)
    # Buttplate gold cap & trigger guard
    _add_box_eng(bm_trim, (0.0, -0.048, -0.370), (0.028, 0.056, 0.012))
    _add_ring_eng(bm_trim, (0.0, -0.055, 0.045), (1.0, 0.0, 0.0), 0.026, 0.0045, segs=14, tube_sides=6)

    # Heavy forged obsidian receiver + twin upper/lower Gothic rail barrels (+0.02 -> +1.18)
    _add_box_eng(bm_plate, (0.0, 0.005, 0.14), (0.036, 0.048, 0.16))
    _add_tube_eng(bm_plate, (0.0, 0.026, 0.28), (0.0, 0.026, 1.12), 0.024, 0.020, sides=16)
    _add_tube_eng(bm_plate, (0.0, -0.024, 0.28), (0.0, -0.024, 0.96), 0.018, 0.015, sides=12)

    # Blazing Cyan Aether Plasma Chamber + glowing twin rail conduits!
    _add_tube_eng(bm_glow, (0.0, 0.004, 0.34), (0.0, 0.004, 0.94), 0.026, 0.022, sides=16)
    for sx in (-1.0, 1.0):
        _add_tube_eng(bm_glow, (sx * 0.036, 0.012, 0.26), (sx * 0.030, 0.012, 1.04), 0.008, 0.006, sides=10)
        # Sculpted brass capacitor coils wrapping the plasma chamber
        for zc in (0.38, 0.50, 0.62, 0.74, 0.86):
            _add_ring_eng(bm_trim, (0.0, 0.006, zc), (0.0, 0.0, 1.0), 0.040, 0.0075, segs=18, tube_sides=6)
        # Carved dragon-horn muzzle prongs!
        _add_curved_horn(bm_trim, (sx * 0.024, 0.026, 1.04), (sx * 0.28, 0.20, 0.94), (sx * 0.4, 0.85, 0.0),
                         length=0.22, r0=0.014, curve=0.045)
        _add_curved_horn(bm_plate, (sx * 0.022, -0.022, 0.94), (sx * 0.22, -0.32, 0.92), (0.0, -0.9, 0.0),
                         length=0.18, r0=0.012, curve=0.032)

    # Revolving brass Aether drum & ornate holographic crystal scope on top (+Y)
    _add_tube_eng(bm_trim, (0.0, -0.056, 0.22), (0.0, -0.056, 0.34), 0.048, 0.048, sides=16)
    add_3d_cog_medallion(bm_trim, (0.048, -0.056, 0.28), (1.0, 0.0, 0.0), radius=0.042, depth=0.010, teeth=10)
    add_3d_cog_medallion(bm_trim, (-0.048, -0.056, 0.28), (-1.0, 0.0, 0.0), radius=0.042, depth=0.010, teeth=10)
    _add_tube_eng(bm_trim, (0.0, 0.088, 0.04), (0.0, 0.088, 0.38), 0.020, 0.026, sides=14)
    _add_glow_orb(bm_glow, (0.0, 0.088, 0.385), radius=0.020)
    _add_glow_orb(bm_glow, (0.0, 0.026, 1.135), radius=0.022)

    _make_static_obj("LegRifle_Plate", bm_plate, mats["leg_plate_aether"])
    _make_static_obj("LegRifle_Trim", bm_trim, mats["antique_gold"])
    _make_static_obj("LegRifle_Stock", bm_wood, mats["oxblood_leather"])
    _make_static_obj("LegRifle_Plasma", bm_glow, mats["leg_emissive_aether"])
    _export_weapon(out_dir, "leg_aether_rifle")


# --------------------------------------------------------------------------- 2. Bollwerk Legendary Warhammer
def build_leg_abyssal_hammer(out_dir):
    clear_scene()
    mats = build_extended_armor_materials(size=512)
    bm_plate = bmesh.new()
    bm_trim = bmesh.new()
    bm_glow = bmesh.new()

    # Heavy engraved war-haft along +Z (-0.24 -> +0.80)
    _add_tube_eng(bm_plate, (0.0, 0.0, -0.24), (0.0, 0.0, 0.80), 0.019, 0.023, sides=14)
    for zb in (-0.20, -0.06, 0.14, 0.38, 0.62, 0.72):
        _add_ring_eng(bm_trim, (0.0, 0.0, zb), (0.0, 0.0, 1.0), 0.027, 0.007, segs=16, tube_sides=6)
    add_3d_spike(bm_trim, (0.0, 0.0, -0.24), (0.0, 0.0, -1.0), radius=0.024, height=0.080)
    _add_glow_orb(bm_glow, (0.0, 0.0, -0.245), radius=0.020)

    # Heroic Cathedral Warhammer Head centered at z = +0.78, spanning Y = [-0.165, +0.165]
    _add_box_eng(bm_plate, (0.0, 0.0, 0.78), (0.088, 0.155, 0.088))
    for sy in (-1.0, 1.0):
        _add_tube_eng(bm_trim, (0.0, sy * 0.14, 0.78), (0.0, sy * 0.19, 0.78), 0.095, 0.110, sides=8)
        _add_glow_orb(bm_glow, (0.0, sy * 0.185, 0.78), radius=0.056, segs=12, rings=8)
        for k in range(4):
            a = k * math.pi * 0.5 + math.pi * 0.25
            _add_curved_horn(bm_trim, (0.082 * math.cos(a), sy * 0.155, 0.78 + 0.082 * math.sin(a)),
                             (0.45 * math.cos(a), sy * 0.85, 0.45 * math.sin(a)), (0.0, sy, 0.0),
                             length=0.082, r0=0.013, curve=0.024)

    _add_glow_orb(bm_glow, (0.0, 0.0, 0.78), radius=0.092, segs=16, rings=10)
    for sx in (-1.0, 1.0):
        add_3d_cog_medallion(bm_trim, (sx * 0.094, 0.0, 0.78), (sx, 0.0, 0.0), radius=0.075, depth=0.018, teeth=10)
    add_3d_spike(bm_trim, (0.0, 0.0, 0.868), (0.0, 0.0, 1.0), radius=0.032, height=0.165)
    _add_glow_orb(bm_glow, (0.0, 0.0, 0.905), radius=0.024)

    _make_static_obj("LegHammer_Plate", bm_plate, mats["leg_plate_solar"])
    _make_static_obj("LegHammer_Trim", bm_trim, mats["antique_gold"])
    _make_static_obj("LegHammer_SolarCore", bm_glow, mats["leg_emissive_solar"])
    _export_weapon(out_dir, "leg_abyssal_hammer")


# --------------------------------------------------------------------------- 3. Bollwerk Legendary Tower Shield
def build_leg_aegis_shield(out_dir):
    clear_scene()
    mats = build_extended_armor_materials(size=512)
    bm_trim = bmesh.new()
    bm_glow = bmesh.new()

    # Curved winged Gothic Greatshield hugging left forearm cleanly: X ~= +0.075, Y in [-0.54, +0.30], Z in [-0.26, +0.26]
    def shield_fn(u, v):
        s = 2.0 * u - 1.0
        top_y = 0.28 + 0.072 * (1.0 - s * s) + 0.050 * (abs(s) ** 2.5)
        bot_y = -0.54 + 0.16 * (abs(s) ** 1.25)
        yv = bot_y * (1.0 - v) + top_y * v
        taper = 0.58 + 0.42 * (v ** 0.65)
        zv = s * 0.26 * taper
        bulge = 0.058 * math.cos(s * 1.15) * (0.65 + 0.35 * math.sin(v * math.pi))
        xv = 0.078 + bulge
        return (xv, yv, zv)

    bm_board = build_uv_grid_bmesh(shield_fn, 22, 16, u_closed=False, uv_scale=(1.8, 2.2))
    _make_static_obj("LegShield_Board", bm_board, mats["leg_plate_solar"], solidify=0.018)

    rim_pts = ([shield_fn(k / 16.0, 1.0) for k in range(17)]
               + [shield_fn(1.0, 1.0 - k / 12.0) for k in range(1, 13)]
               + [shield_fn(1.0 - k / 16.0, 0.0) for k in range(1, 17)]
               + [shield_fn(0.0, k / 12.0) for k in range(1, 12)])
    for i in range(len(rim_pts)):
        p0 = rim_pts[i]
        p1 = rim_pts[(i + 1) % len(rim_pts)]
        _add_tube_eng(bm_trim, p0, p1, 0.015, 0.015, sides=8, caps=False)

    center_p = shield_fn(0.5, 0.54)
    add_3d_cog_medallion(bm_trim, (center_p[0] + 0.018, center_p[1], center_p[2]), (1.0, 0.0, 0.0),
                         radius=0.140, depth=0.022, teeth=12)
    _add_glow_orb(bm_glow, (center_p[0] + 0.032, center_p[1], center_p[2]), radius=0.066, segs=14, rings=10)
    _add_tube_eng(bm_glow, (center_p[0] + 0.014, -0.45, 0.0), (center_p[0] + 0.014, 0.28, 0.0), 0.012, 0.012, sides=8)
    _add_tube_eng(bm_glow, (center_p[0] + 0.006, center_p[1], -0.20), (center_p[0] + 0.006, center_p[1], 0.20), 0.011, 0.011, sides=8)

    for sz in (-1.0, 1.0):
        p_cor = shield_fn(1.0 if sz > 0 else 0.0, 1.0)
        _add_curved_horn(bm_trim, p_cor, (0.20, 0.85, sz * 0.50), (0.0, 1.0, 0.0), length=0.13, r0=0.018, curve=0.042)
    add_3d_spike(bm_trim, shield_fn(0.5, 0.0), (0.0, -1.0, 0.0), radius=0.025, height=0.14)

    _make_static_obj("LegShield_Trim", bm_trim, mats["antique_gold"])
    _make_static_obj("LegShield_SolarCore", bm_glow, mats["leg_emissive_solar"])
    _export_weapon(out_dir, "leg_aegis_shield")


# --------------------------------------------------------------------------- 4. Feldscher Legendary Seraph Staff
def build_leg_seraph_staff(out_dir):
    clear_scene()
    mats = build_extended_armor_materials(size=512)
    bm_shaft = bmesh.new()
    bm_trim = bmesh.new()
    bm_glow = bmesh.new()

    # Sculpted ivory-gold staff shaft along +Z (-0.75 -> +0.86)
    _add_tube_eng(bm_shaft, (0.0, 0.0, -0.75), (0.0, 0.0, 0.86), 0.018, 0.023, sides=14)
    for zb in (-0.72, -0.35, 0.0, 0.35, 0.68, 0.82):
        _add_ring_eng(bm_trim, (0.0, 0.0, zb), (0.0, 0.0, 1.0), 0.028, 0.007, segs=16, tube_sides=6)
    add_3d_spike(bm_trim, (0.0, 0.0, -0.75), (0.0, 0.0, -1.0), radius=0.022, height=0.10)

    # Ornate Seraphic Reliquary Crown at Z = +1.05 cradling floating celestial emerald crystal!
    head_c = (0.0, 0.0, 1.08)
    for sx in (-1.0, 1.0):
        # Twin sweeping crescent golden angel-wings framing the floating emerald prism!
        _add_curved_horn(bm_trim, (sx * 0.022, 0.0, 0.84), (sx * 0.72, 0.0, 0.70), (-sx * 0.45, 0.0, 0.88),
                         length=0.34, r0=0.022, curve=0.14)
        _add_curved_horn(bm_trim, (sx * 0.032, 0.0, 0.90), (sx * 0.88, 0.0, 0.48), (-sx * 0.25, 0.0, 0.96),
                         length=0.26, r0=0.015, curve=0.11)

    # Twin tilted orbiting golden astrolabe rings around the floating celestial emerald prism!
    _add_ring_eng(bm_trim, head_c, (0.0, 1.0, 0.0), 0.155, 0.010, segs=28, tube_sides=8)
    _add_ring_eng(bm_trim, head_c, (0.65, 0.55, 0.52), 0.125, 0.008, segs=24, tube_sides=6)
    _add_ring_eng(bm_glow, head_c, (-0.55, 0.65, 0.52), 0.105, 0.006, segs=24, tube_sides=6)

    # Floating faceted emerald-aqua crystal prism + glowing crystal finials!
    add_3d_spike(bm_glow, (0.0, 0.0, 1.08), (0.0, 0.0, 1.0), radius=0.056, height=0.145, sides=6)
    add_3d_spike(bm_glow, (0.0, 0.0, 1.08), (0.0, 0.0, -1.0), radius=0.056, height=0.135, sides=6)
    _add_glow_orb(bm_glow, head_c, radius=0.064, segs=12, rings=8)

    _make_static_obj("LegStaff_Shaft", bm_shaft, mats["leg_plate_seraph"])
    _make_static_obj("LegStaff_Filigree", bm_trim, mats["antique_gold"])
    _make_static_obj("LegStaff_Crystal", bm_glow, mats["leg_emissive_seraph"])
    _export_weapon(out_dir, "leg_seraph_staff")


# --------------------------------------------------------------------------- 5. Klinge Legendary Eclipse Runeblade
def build_leg_eclipse_blade(out_dir):
    clear_scene()
    mats = build_extended_armor_materials(size=512)
    bm_trim = bmesh.new()
    bm_glow = bmesh.new()

    # Wrapped grip (-0.18 -> +0.06) + horned abyssal crossguard + void pommel gem
    _add_tube_eng(bm_trim, (0.0, 0.0, -0.17), (0.0, 0.0, 0.05), 0.017, 0.020, sides=12)
    _add_glow_orb(bm_glow, (0.0, 0.0, -0.185), radius=0.022)
    add_3d_spike(bm_trim, (0.0, 0.0, -0.18), (0.0, 0.0, -1.0), radius=0.018, height=0.075)
    for sy in (-1.0, 1.0):
        _add_curved_horn(bm_trim, (0.0, sy * 0.015, 0.06), (0.0, sy * 0.90, 0.44), (0.0, sy * 0.20, 0.98),
                         length=0.145, r0=0.016, curve=0.055)
    _add_glow_orb(bm_glow, (0.0, 0.0, 0.075), radius=0.026)

    # Wickedly curved serrated obsidian crescent war-blade (+0.07 -> +0.92 along +Z, curving toward +Y!)
    def blade_fn(u, v):
        # u in [0,1]: cross-section around blade diamond (0=edge, 0.25=left ridge, 0.5=spine, 0.75=right ridge)
        # v in [0,1]: hilt -> razor curved tip
        ang = 2.0 * math.pi * u
        zv = 0.07 + 0.85 * v
        curve_y = 0.145 * (v ** 1.85)
        width = (0.052 + 0.042 * math.sin(v * math.pi * 0.82)) * (1.0 - 0.88 * (v ** 3.2))
        serrate = 0.016 * math.sin(v * 14.0 * math.pi) * max(0.0, math.cos(ang)) * (1.0 - v)
        thick = 0.013 * (1.0 - 0.75 * v)
        px = thick * math.sin(ang)
        py = curve_y + (width + serrate) * math.cos(ang)
        return (px, py, zv)

    bm_blade = build_uv_grid_bmesh(blade_fn, 12, 26, u_closed=True, uv_scale=(1.0, 3.0))
    _make_static_obj("LegBlade_Obsidian", bm_blade, mats["leg_plate_abyss"])

    # Blazing crimson-violet soulfire energy core running along the entire curved blade spine!
    spine_pts = [(0.0, 0.145 * (t ** 1.85) - 0.012 * (1.0 - t), 0.10 + 0.76 * t) for t in np.linspace(0.0, 1.0, 18)]
    for i in range(len(spine_pts) - 1):
        r0 = 0.012 * (1.0 - 0.65 * (i / 17.0))
        r1 = 0.012 * (1.0 - 0.65 * ((i + 1) / 17.0))
        _add_tube_eng(bm_glow, spine_pts[i], spine_pts[i + 1], r0, r1, sides=8, caps=False)

    _make_static_obj("LegBlade_Hilt", bm_trim, mats["tarnished_silver"])
    _make_static_obj("LegBlade_Soulfire", bm_glow, mats["leg_emissive_abyss"])
    _export_weapon(out_dir, "leg_eclipse_blade")


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    out_dir = os.path.join(root, "assets", "models", "weapons_legendary")
    os.makedirs(out_dir, exist_ok=True)
    build_leg_aether_rifle(out_dir)
    build_leg_abyssal_hammer(out_dir)
    build_leg_aegis_shield(out_dir)
    build_leg_seraph_staff(out_dir)
    build_leg_eclipse_blade(out_dir)


if __name__ == "__main__":
    main()

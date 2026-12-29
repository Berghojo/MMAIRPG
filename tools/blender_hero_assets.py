"""Headless Blender 4.0 sculpted hero asset generator for Aetherhaven & Atoxic.

Run: blender --background --python tools/blender_hero_assets.py

Authors 10 monumental, multi-material PBR .glb hero landmarks & vehicles directly from Blender bmesh
with beveled gothic ribs, curved lathe domes, flying buttresses, lofted clipper hulls, ribbed brass
airships, beveled clockwork gears, sculpted colossus figures, and embedded city PBR textures:
  1. prop_clocktower_imperial.glb  (Innenstadt 84 m Cathedral & Clock Citadel)
  2. prop_reactor_cathedral.glb    (Atoxic 78 m Turquoise Reactor Basilica)
  3. prop_aether_observatory.glb   (Wissenschaftsbezirk 66 m Dome + Giant Armillary Halo)
  4. prop_blast_furnace_titan.glb  (Industriebezirk / Die Schmelze 68 m Furnace + Molten Lava Pour)
  5. prop_lighthouse_harbor.glb    (Hafenviertel 64 m Sea Bastion Lighthouse)
  6. prop_viaduct_arch_gate.glb    (Die Tiefe 54 m Double-Tier Gorge Viaduct & Twin Gatehouses)
  7. prop_grand_wind_mill.glb      (Aussenbezirk 48 m Stone & Timber Windmill)
  8. prop_airship.glb              (Gleaming Ribbed Brass Zeppelin with Illuminated Gondola & Props)
  9. prop_ship.glb                 (Lofted Curved-Hull 3-Mast Steam Clipper with Sails & Rigging)
 10. prop_statue_colossus.glb      (Monumental Pedestal & Sculpted Cloak/Staff Hero Statue)
"""

import math
import os
import sys

import bpy
import bmesh
from mathutils import Euler, Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import fit_masonry  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEX_DIR = os.path.join(ROOT, "assets", "models", "env", "tex")
OUT_DIR = os.path.join(ROOT, "assets", "models", "env", "kit", "any")

# Material definitions: (bc_rgb, metallic, roughness, emission_rgb, emission_strength, tex_name, double_sided)
MAT_SPECS = {
    "ashlar": ((0.84, 0.78, 0.68), 0.0, 0.72, (0.0, 0.0, 0.0), 0.0, "ashlar", False),
    "ashlar_dark": ((0.44, 0.42, 0.40), 0.0, 0.78, (0.0, 0.0, 0.0), 0.0, "ashlar_dark", False),
    "brick_soot": ((0.30, 0.24, 0.22), 0.0, 0.82, (0.0, 0.0, 0.0), 0.0, "brick_soot", False),
    "plaster_cream": ((0.90, 0.84, 0.72), 0.0, 0.68, (0.0, 0.0, 0.0), 0.0, "plaster_cream", False),
    "planks_dark": ((0.32, 0.22, 0.14), 0.0, 0.72, (0.0, 0.0, 0.0), 0.0, "planks_dark", False),
    "timber": ((0.40, 0.28, 0.18), 0.0, 0.70, (0.0, 0.0, 0.0), 0.0, "timber", False),
    "brass": ((0.86, 0.68, 0.34), 0.84, 0.26, (0.0, 0.0, 0.0), 0.0, "brass", False),
    "copper": ((0.34, 0.58, 0.50), 0.48, 0.40, (0.0, 0.0, 0.0), 0.0, "copper", False),
    "iron": ((0.24, 0.24, 0.27), 0.84, 0.42, (0.0, 0.0, 0.0), 0.0, "iron", False),
    "iron_rust": ((0.32, 0.22, 0.18), 0.62, 0.62, (0.0, 0.0, 0.0), 0.0, "iron_rust", False),
    "slate": ((0.22, 0.25, 0.30), 0.0, 0.64, (0.0, 0.0, 0.0), 0.0, "slate", False),
    "fabric_red": ((0.58, 0.09, 0.09), 0.0, 0.84, (0.0, 0.0, 0.0), 0.0, "fabric_red", True),
    "fabric_cream": ((0.90, 0.85, 0.74), 0.0, 0.88, (0.0, 0.0, 0.0), 0.0, "plaster_cream", True),
    "lamp_glow": ((1.00, 0.82, 0.48), 0.0, 0.20, (1.00, 0.76, 0.38), 3.0, None, False),
    "amber_window": ((0.96, 0.72, 0.36), 0.0, 0.25, (1.00, 0.68, 0.28), 2.2, None, False),
    "reactor": ((0.18, 0.78, 0.72), 0.0, 0.22, (0.24, 0.92, 0.84), 2.2, None, False),
    "sapphire_glow": ((0.24, 0.56, 0.96), 0.0, 0.22, (0.30, 0.68, 1.00), 2.2, None, False),
    "lava": ((1.00, 0.36, 0.05), 0.0, 0.25, (1.00, 0.42, 0.08), 2.8, None, True),
    "waterfall": ((0.35, 0.88, 0.86), 0.0, 0.18, (0.32, 0.86, 0.84), 1.6, None, True),
    "rock_dark": ((0.24, 0.25, 0.27), 0.0, 0.86, (0.0, 0.0, 0.0), 0.0, "rock_dark", False),
}

_MAT_CACHE = {}
_IMG_CACHE = {}


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _MAT_CACHE.clear()
    _IMG_CACHE.clear()


def _load_image(path):
    if path in _IMG_CACHE:
        return _IMG_CACHE[path]
    if not os.path.exists(path):
        return None
    img = bpy.data.images.load(path, check_existing=True)
    _IMG_CACHE[path] = img
    return img


def get_mat(name):
    if name in _MAT_CACHE:
        return _MAT_CACHE[name]
    bc, met, rough, em_col, em_str, tex, dbl = MAT_SPECS[name]
    mat = bpy.data.materials.new(name=name)
    mat.use_nodes = True
    mat.use_backface_culling = not dbl
    nt = mat.node_tree
    nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    bsdf = nt.nodes.new("ShaderNodeBsdfPrincipled")
    nt.links.new(bsdf.outputs["BSDF"], out.inputs["Surface"])

    bsdf.inputs["Base Color"].default_value = (*bc, 1.0)
    bsdf.inputs["Metallic"].default_value = met
    bsdf.inputs["Roughness"].default_value = rough
    if em_str > 0.0:
        bsdf.inputs["Emission Color"].default_value = (*em_col, 1.0)
        bsdf.inputs["Emission Strength"].default_value = em_str

    if tex:
        bc_img = _load_image(os.path.join(TEX_DIR, f"{tex}_bc.png"))
        if bc_img is not None:
            t = nt.nodes.new("ShaderNodeTexImage")
            t.image = bc_img
            nt.links.new(t.outputs["Color"], bsdf.inputs["Base Color"])
        nm_img = _load_image(os.path.join(TEX_DIR, f"{tex}_nm.png"))
        if nm_img is not None:
            nm_img.colorspace_settings.name = "Non-Color"
            t_nm = nt.nodes.new("ShaderNodeTexImage")
            t_nm.image = nm_img
            nmap = nt.nodes.new("ShaderNodeNormalMap")
            nmap.inputs["Strength"].default_value = 0.75
            nt.links.new(t_nm.outputs["Color"], nmap.inputs["Color"])
            nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
        orm_img = _load_image(os.path.join(TEX_DIR, f"{tex}_orm.png")) if tex.startswith("titan_") else None
        if orm_img is not None:
            orm_img.colorspace_settings.name = "Non-Color"
            t_orm = nt.nodes.new("ShaderNodeTexImage")
            t_orm.image = orm_img
            parts = nt.nodes.new("ShaderNodeSeparateColor")
            nt.links.new(t_orm.outputs["Color"], parts.inputs["Color"])
            nt.links.new(parts.outputs["Green"], bsdf.inputs["Roughness"])
            nt.links.new(parts.outputs["Blue"], bsdf.inputs["Metallic"])

    _MAT_CACHE[name] = mat
    return mat


class Builder:
    """Fast bmesh multi-material sculptural builder (Blender Z-up -> exported glTF Y-up)."""

    def __init__(self, name):
        self.name = name
        self.parts = {}

    def _bm(self, mat):
        if mat not in self.parts:
            self.parts[mat] = bmesh.new()
        return self.parts[mat]

    def box(self, mat, center, size, rot=(0.0, 0.0, 0.0), bevel=0.0):
        bm = self._bm(mat)
        m = Matrix.Translation(center) @ Euler(rot, "XYZ").to_matrix().to_4x4() @ Matrix.Diagonal((*size, 1.0))
        res = bmesh.ops.create_cube(bm, size=1.0, matrix=m)
        if bevel > 0.0:
            verts = res["verts"]
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=2, affect="EDGES", clamp_overlap=True)

    def cyl(self, mat, base, r_bot, r_top, h, segs=16, rot=(0.0, 0.0, 0.0), smooth=True):
        bm = self._bm(mat)
        m = Matrix.Translation((base[0], base[1], base[2])) @ Euler(rot, "XYZ").to_matrix().to_4x4() @ Matrix.Translation((0.0, 0.0, h * 0.5))
        res = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r_bot, radius2=r_top, depth=h, matrix=m)
        if smooth:
            for v in res["verts"]:
                for f in v.link_faces:
                    if abs(f.normal.z) < 0.85:
                        f.smooth = True

    def cone(self, mat, base, r_bot, h, segs=16, smooth=True):
        self.cyl(mat, base, r_bot, 0.03, h, segs=segs, smooth=smooth)

    def lathe(self, mat, center, profile_rz, segs=24, smooth=True):
        """Revolves a list of (radius, z_offset) points around Z axis."""
        bm = self._bm(mat)
        cx, cy, cz = center
        rings = []
        for r, dz in profile_rz:
            if r <= 1e-4:
                rings.append([bm.verts.new((cx, cy, cz + dz))])
            else:
                ring = []
                for k in range(segs):
                    a = 2.0 * math.pi * k / segs
                    ring.append(bm.verts.new((cx + math.cos(a) * r, cy + math.sin(a) * r, cz + dz)))
                rings.append(ring)
        for r0, r1 in zip(rings[:-1], rings[1:]):
            if len(r0) == 1 and len(r1) > 1:
                for k in range(segs):
                    f = bm.faces.new((r0[0], r1[(k + 1) % segs], r1[k]))
                    f.smooth = smooth
            elif len(r1) == 1 and len(r0) > 1:
                for k in range(segs):
                    f = bm.faces.new((r0[k], r0[(k + 1) % segs], r1[0]))
                    f.smooth = smooth
            elif len(r0) > 1 and len(r1) > 1:
                for k in range(segs):
                    kn = (k + 1) % segs
                    f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
                    f.smooth = smooth

    def dome(self, mat, base, radius, height, segs=24, rings=8, ribs=0, rib_mat="brass"):
        prof = []
        for i in range(rings + 1):
            t = i / rings
            a = t * (math.pi * 0.5)
            # Slightly pointed ogival imperial dome profile
            r = radius * (math.cos(a) ** 0.92)
            z = height * math.sin(a)
            prof.append((max(r, 0.0), z))
        self.lathe(mat, base, prof, segs=segs, smooth=True)
        if ribs > 0:
            for k in range(ribs):
                ang = 2.0 * math.pi * k / ribs
                ca, sa = math.cos(ang), math.sin(ang)
                pts = [(base[0] + ca * (r + 0.08), base[1] + sa * (r + 0.08), base[2] + z) for r, z in prof]
                for p0, p1 in zip(pts[:-1], pts[1:]):
                    self.beam(rib_mat, p0, p1, radius * 0.045, radius * 0.06)

    def torus_ring(self, mat, center, major_r, minor_r, segs=36, tube_segs=10, rot=(0.0, 0.0, 0.0)):
        bm = self._bm(mat)
        m = Matrix.Translation(center) @ Euler(rot, "XYZ").to_matrix().to_4x4()
        rings = []
        for i in range(segs):
            a = 2.0 * math.pi * i / segs
            ca, sa = math.cos(a), math.sin(a)
            ring = []
            for j in range(tube_segs):
                b = 2.0 * math.pi * j / tube_segs
                cb, sb = math.cos(b), math.sin(b)
                rr = major_r + minor_r * cb
                p = m @ Vector((ca * rr, sa * rr, minor_r * sb))
                ring.append(bm.verts.new(p))
            rings.append(ring)
        for i in range(segs):
            r0, r1 = rings[i], rings[(i + 1) % segs]
            for j in range(tube_segs):
                jn = (j + 1) % tube_segs
                f = bm.faces.new((r0[j], r1[j], r1[jn], r0[jn]))
                f.smooth = True

    def beam(self, mat, p0, p1, w, h=None):
        h = w if h is None else h
        v0, v1 = Vector(p0), Vector(p1)
        d = v1 - v0
        L = d.length
        if L < 1e-4:
            return
        mid = (v0 + v1) * 0.5
        quat = d.normalized().to_track_quat("Z", "Y")
        bm = self._bm(mat)
        m = Matrix.Translation(mid) @ quat.to_matrix().to_4x4() @ Matrix.Diagonal((w, h, L, 1.0))
        bmesh.ops.create_cube(bm, size=1.0, matrix=m)

    def arch(self, mat, center, span, rise, depth, thick, segs=12, rot_z=0.0, pointed=False):
        """Creates a curved Romanesque or pointed Gothic masonry arch."""
        cx, cy, cz = center
        ca, sa = math.cos(rot_z), math.sin(rot_z)
        pts = []
        for k in range(segs + 1):
            u = k / segs
            x = (u - 0.5) * span
            if pointed:
                s = 1.0 - abs(2.0 * u - 1.0)
                z = rise * (s ** 0.72)
            else:
                z = rise * math.sin(math.pi * u)
            pts.append((cx + x * ca, cy + x * sa, cz + z))
        for p0, p1 in zip(pts[:-1], pts[1:]):
            self.beam(mat, p0, p1, depth, thick)

    def cogwheel(self, mat, center, radius, teeth=14, thick=0.65, axis="Y"):
        rot = (math.pi * 0.5, 0.0, 0.0) if axis == "Y" else (0.0, math.pi * 0.5, 0.0) if axis == "X" else (0.0, 0.0, 0.0)
        self.torus_ring(mat, center, radius, thick * 0.45, segs=max(24, teeth * 2), tube_segs=8, rot=rot)
        m = Matrix.Translation(center) @ Euler(rot, "XYZ").to_matrix().to_4x4()
        for k in range(teeth):
            a = 2.0 * math.pi * k / teeth
            p0 = m @ Vector((math.cos(a) * radius * 0.95, math.sin(a) * radius * 0.95, 0.0))
            p1 = m @ Vector((math.cos(a) * radius * 1.18, math.sin(a) * radius * 1.18, 0.0))
            self.beam(mat, p0, p1, thick * 0.7, thick * 0.85)
        for k in range(6):
            a = k * math.pi / 3.0
            p1 = m @ Vector((math.cos(a) * radius, math.sin(a) * radius, 0.0))
            self.beam("iron", center, p1, thick * 0.45, thick * 0.45)
        self.cyl("brass", (center[0], center[1], center[2] - thick * 0.5), radius * 0.24, radius * 0.24, thick, segs=12, rot=rot)

    def banner(self, center, width, height, rot_z=0.0):
        cx, cy, cz = center
        ca, sa = math.cos(rot_z), math.sin(rot_z)
        self.beam("brass", (cx - ca * width * 0.62, cy - sa * width * 0.62, cz),
                  (cx + ca * width * 0.62, cy + sa * width * 0.62, cz), 0.22, 0.22)
        bm = self._bm("fabric_red")
        hw = width * 0.5
        v0 = bm.verts.new((cx - ca * hw, cy - sa * hw, cz))
        v1 = bm.verts.new((cx + ca * hw, cy + sa * hw, cz))
        v2 = bm.verts.new((cx + ca * hw, cy + sa * hw, cz - height * 0.78))
        v3 = bm.verts.new((cx, cy, cz - height))
        v4 = bm.verts.new((cx - ca * hw, cy - sa * hw, cz - height * 0.78))
        bm.faces.new((v0, v1, v2, v3, v4))
        # Gold imperial emblem strip down center
        bm_g = self._bm("brass")
        ew = width * 0.14
        off = 0.06
        nx, ny = -sa * off, ca * off
        for sgn in (-1.0, 1.0):
            g0 = bm_g.verts.new((cx - ca * ew + nx * sgn, cy - sa * ew + ny * sgn, cz - height * 0.14))
            g1 = bm_g.verts.new((cx + ca * ew + nx * sgn, cy + sa * ew + ny * sgn, cz - height * 0.14))
            g2 = bm_g.verts.new((cx + ca * ew + nx * sgn, cy + sa * ew + ny * sgn, cz - height * 0.68))
            g3 = bm_g.verts.new((cx - ca * ew + nx * sgn, cy - sa * ew + ny * sgn, cz - height * 0.68))
            bm_g.faces.new((g0, g1, g2, g3) if sgn > 0 else (g3, g2, g1, g0))

    def quad_sheet(self, mat, p0, p1, p2, p3):
        bm = self._bm(mat)
        vs = [bm.verts.new(p) for p in (p0, p1, p2, p3)]
        bm.faces.new(vs)

    def entry_ramp(self, mat, pos, yaw, width, length, z_top, drop=1.4, curb_mat="ashlar_dark"):
        cx, cy = pos
        ca, sa = math.cos(yaw), math.sin(yaw)
        fx, fy = math.sin(yaw), -math.cos(yaw)
        rx, ry = ca, sa
        steps = max(4, int(math.ceil(drop / 0.20)))
        step_d = length / steps
        step_h = drop / steps
        for k in range(steps):
            dist = (k + 0.5) * step_d
            zt = z_top - k * step_h
            h = (drop - k * step_h) + 0.6
            self.box(mat, (cx + fx * dist, cy + fy * dist, zt - h * 0.5), (width, step_d + 0.04, h), rot=(0.0, 0.0, yaw))
        for sgn in (-1.0, 1.0):
            ox = cx + rx * sgn * (width * 0.5 + 0.16) + fx * (length * 0.5)
            oy = cy + ry * sgn * (width * 0.5 + 0.16) + fy * (length * 0.5)
            self.box(curb_mat, (ox, oy, z_top - drop * 0.5 + 0.18), (0.32, length, drop + 0.55), rot=(0.0, 0.0, yaw))

    def chandelier(self, center, radius=1.4, drop=2.2, arms=6, glow="lamp_glow", metal="brass"):
        cx, cy, cz = center
        self.cyl(metal, (cx, cy, cz), 0.06, 0.06, drop, segs=6)
        self.torus_ring(metal, (cx, cy, cz), radius, 0.08, segs=max(12, arms * 2), tube_segs=5)
        for k in range(arms):
            a = 2.0 * math.pi * k / arms
            ca, sa = math.cos(a), math.sin(a)
            self.beam(metal, (cx, cy, cz + drop * 0.45), (cx + ca * radius, cy + sa * radius, cz), 0.05, 0.05)
            self.cyl(glow, (cx + ca * radius, cy + sa * radius, cz + 0.06), 0.14, 0.12, 0.32, segs=6)

    def hollow_room(self, wall_mat, floor_mat, ceil_mat, center, size, wall_t=0.65, portals=("S",),
                    portal_w=3.8, portal_h=4.6, frame_mat="ashlar_dark", ramp_len=2.4, ramp_drop=1.4, floor_depth=1.8):
        cx, cy, cz = center
        w, d, h = size
        hw, hd = w * 0.5, d * 0.5
        self.box(floor_mat, (cx, cy, cz - floor_depth * 0.5), (w, d, floor_depth))
        if ceil_mat is not None:
            self.box(ceil_mat, (cx, cy, cz + h + wall_t * 0.5), (w, d, wall_t))
        pw = min(portal_w, min(w, d) - wall_t * 2.4)
        ph = min(portal_h, h - 0.5)
        for side in ("S", "N", "W", "E"):
            if side in ("S", "N"):
                sgn = -1.0 if side == "S" else 1.0
                wy = cy + sgn * (hd - wall_t * 0.5)
                span = w - wall_t * 2.0
                if side not in portals:
                    self.box(wall_mat, (cx, wy, cz + h * 0.5), (w, wall_t, h))
                else:
                    pier_w = max(0.3, (w - pw) * 0.5)
                    for sx in (-1.0, 1.0):
                        self.box(wall_mat, (cx + sx * (pw * 0.5 + pier_w * 0.5), wy, cz + h * 0.5), (pier_w, wall_t, h))
                        self.box(frame_mat, (cx + sx * (pw * 0.5 + 0.16), wy, cz + ph * 0.5), (0.34, wall_t + 0.24, ph))
                    lintel_h = max(0.3, h - ph)
                    self.box(wall_mat, (cx, wy, cz + ph + lintel_h * 0.5), (pw + 0.1, wall_t, lintel_h))
                    self.box(frame_mat, (cx, wy, cz + ph + 0.22), (pw + 0.8, wall_t + 0.30, 0.44))
                    yaw = 0.0 if side == "S" else math.pi
                    if ramp_len > 0.0 and ramp_drop > 0.0:
                        self.entry_ramp(floor_mat, (cx, cy + sgn * hd), yaw, pw + 0.4, ramp_len, cz, ramp_drop, frame_mat)
            else:
                sgn = -1.0 if side == "W" else 1.0
                wx = cx + sgn * (hw - wall_t * 0.5)
                span = d - wall_t * 2.0
                if side not in portals:
                    self.box(wall_mat, (wx, cy, cz + h * 0.5), (wall_t, span, h))
                else:
                    pier_d = max(0.3, (span - pw) * 0.5)
                    for sy in (-1.0, 1.0):
                        self.box(wall_mat, (wx, cy + sy * (pw * 0.5 + pier_d * 0.5), cz + h * 0.5), (wall_t, pier_d, h))
                        self.box(frame_mat, (wx, cy + sy * (pw * 0.5 + 0.16), cz + ph * 0.5), (wall_t + 0.24, 0.34, ph))
                    lintel_h = max(0.3, h - ph)
                    self.box(wall_mat, (wx, cy, cz + ph + lintel_h * 0.5), (wall_t, pw + 0.1, lintel_h))
                    self.box(frame_mat, (wx, cy, cz + ph + 0.22), (wall_t + 0.30, pw + 0.8, 0.44))
                    yaw = -math.pi * 0.5 if side == "W" else math.pi * 0.5
                    if ramp_len > 0.0 and ramp_drop > 0.0:
                        self.entry_ramp(floor_mat, (cx + sgn * hw, cy), yaw, pw + 0.4, ramp_len, cz, ramp_drop, frame_mat)

    def hollow_rotunda(self, wall_mat, floor_mat, ceil_mat, center, r_out, r_in, height, segs=12,
                       portal_angles=(-math.pi * 0.5,), portal_half_ang=0.28, portal_h=4.6,
                       frame_mat="ashlar_dark", ramp_len=2.6, ramp_drop=1.8, floor_depth=2.4):
        cx, cy, cz = center
        if floor_mat is not None and floor_depth > 0.0:
            self.cyl(floor_mat, (cx, cy, cz - floor_depth), r_out, r_out, floor_depth, segs=segs, smooth=False)
        if ceil_mat is not None:
            self.cyl(ceil_mat, (cx, cy, cz + height), r_out, r_out, 0.65, segs=segs, smooth=False)
        r_mid = 0.5 * (r_out + r_in)
        wall_t = max(0.35, r_out - r_in)
        chord = 2.0 * r_out * math.sin(math.pi / segs) + 0.18
        ph = min(portal_h, height)
        for k in range(segs):
            a = 2.0 * math.pi * k / segs - math.pi * 0.5
            is_open = any(abs(math.atan2(math.sin(a - pa), math.cos(a - pa))) < max(portal_half_ang, math.pi / segs * 0.55) for pa in portal_angles)
            wx, wy = cx + math.cos(a) * r_mid, cy + math.sin(a) * r_mid
            rot_z = a + math.pi * 0.5
            if not is_open:
                self.box(wall_mat, (wx, wy, cz + height * 0.5), (chord, wall_t, height), rot=(0.0, 0.0, rot_z))
            else:
                lintel_h = height - ph
                if lintel_h > 0.15:
                    self.box(wall_mat, (wx, wy, cz + ph + lintel_h * 0.5), (chord, wall_t, lintel_h), rot=(0.0, 0.0, rot_z))
                    self.box(frame_mat, (wx, wy, cz + ph + 0.22), (chord + 0.35, wall_t + 0.32, 0.44), rot=(0.0, 0.0, rot_z))
        for pa in portal_angles:
            ca, sa = math.cos(pa), math.sin(pa)
            pw = max(3.2, 2.0 * r_in * math.sin(portal_half_ang))
            yaw = pa + math.pi * 0.5
            for sgn in (-1.0, 1.0):
                ja = pa + sgn * portal_half_ang
                self.box(frame_mat, (cx + math.cos(ja) * r_mid, cy + math.sin(ja) * r_mid, cz + ph * 0.5),
                         (0.55, wall_t + 0.36, ph), rot=(0.0, 0.0, ja + math.pi * 0.5))
            if ramp_len > 0.0 and ramp_drop > 0.0:
                self.entry_ramp(floor_mat, (cx + ca * (r_out - 0.1), cy + sa * (r_out - 0.1)), yaw, pw, ramp_len, cz, ramp_drop, frame_mat)

    def _assign_cubic_uvs(self, bm, scale=0.25):
        uv_layer = bm.loops.layers.uv.verify()
        for f in bm.faces:
            n = f.normal
            ax, ay, az = abs(n.x), abs(n.y), abs(n.z)
            for l in f.loops:
                co = l.vert.co
                if az >= ax and az >= ay:
                    u, v = co.x * scale, co.y * scale
                elif ax >= ay:
                    u, v = co.y * scale, co.z * scale
                else:
                    u, v = co.x * scale, co.z * scale
                l[uv_layer].uv = (u, v)

    def uv_scale(self, mat_name):
        return 0.08 if mat_name in ("waterfall", "lava") else 0.22

    EXPORT_EXTRAS = {}

    def painted(self, objects):
        """A kit may add colours per corner here, right before the export."""

    def export(self, filename):
        import json
        import struct

        reset_scene()
        objs = []
        for mat_name, bm in self.parts.items():
            if not bm.faces:
                bm.free()
                continue
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
            bmesh.ops.triangulate(bm, faces=bm.faces[:])
            uv_scale = self.uv_scale(mat_name)
            self._assign_cubic_uvs(bm, scale=uv_scale)
            mesh = bpy.data.meshes.new(f"{self.name}_{mat_name}")
            bm.to_mesh(mesh)
            bm.free()
            obj = bpy.data.objects.new(f"{self.name}_{mat_name}", mesh)
            bpy.context.scene.collection.objects.link(obj)
            obj.data.materials.append(get_mat(mat_name))
            objs.append(obj)
        self.painted(objs)
        os.makedirs(OUT_DIR, exist_ok=True)
        out_path = os.path.join(OUT_DIR, filename)
        bpy.ops.export_scene.gltf(
            filepath=out_path,
            export_format="GLB",
            export_yup=True,
            export_apply=True,
            export_texcoords=True,
            export_normals=True,
            export_tangents=False,
            export_attributes=True,
            export_materials="EXPORT",
            export_image_format="AUTO",
            **self.EXPORT_EXTRAS,
        )
        _link_external_textures(out_path)
        fit_masonry.refit(out_path)
        print(f"Blender GLB: {out_path} ({os.path.getsize(out_path) // 1024} KB, {len(objs)} materials)")


def _link_external_textures(glb_path):
    import json
    import struct

    with open(glb_path, "rb") as f:
        data = f.read()
    magic, ver, _ = struct.unpack_from("<III", data, 0)
    if magic != 0x46546C67:
        return
    jlen, jtype = struct.unpack_from("<II", data, 12)
    gltf = json.loads(data[20:20 + jlen].decode("utf-8"))
    b_off = 20 + jlen
    blen, btype = struct.unpack_from("<II", data, b_off)
    bin_in = data[b_off + 8:b_off + 8 + blen]

    rel_tex = os.path.relpath(TEX_DIR, os.path.dirname(os.path.abspath(glb_path))).replace("\\", "/")
    dropped_bvs = set()
    for img in gltf.get("images", []):
        nm = img.get("name", "")
        fname = nm if nm.endswith(".png") else f"{nm}.png"
        if os.path.exists(os.path.join(TEX_DIR, fname)):
            if "bufferView" in img:
                dropped_bvs.add(img.pop("bufferView"))
            img["uri"] = f"{rel_tex}/{fname}"
            img["mimeType"] = "image/png"

    if not dropped_bvs:
        return

    old_bvs = gltf.get("bufferViews", [])
    new_bvs = []
    remap = {}
    new_bin = bytearray()
    for idx, bv in enumerate(old_bvs):
        if idx in dropped_bvs:
            continue
        while len(new_bin) % 4:
            new_bin.append(0)
        off = bv.get("byteOffset", 0)
        ln = bv["byteLength"]
        nbv = dict(bv)
        nbv["byteOffset"] = len(new_bin)
        new_bin.extend(bin_in[off:off + ln])
        remap[idx] = len(new_bvs)
        new_bvs.append(nbv)
    while len(new_bin) % 4:
        new_bin.append(0)

    gltf["bufferViews"] = new_bvs
    gltf["buffers"] = [{"byteLength": len(new_bin)}]
    for acc in gltf.get("accessors", []):
        if "bufferView" in acc:
            acc["bufferView"] = remap[acc["bufferView"]]
    for img in gltf.get("images", []):
        if "bufferView" in img:
            img["bufferView"] = remap[img["bufferView"]]

    js = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    js += b" " * (-len(js) % 4)
    with open(glb_path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(new_bin)))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(new_bin), 0x004E4942))
        f.write(new_bin)


# ==============================================================================
# 1. IMPERIAL CATHEDRAL & CLOCK CITADEL (Innenstadt — 84 m tall, 28 m wide)
# ==============================================================================
def build_clocktower_imperial():
    b = Builder("clocktower_imperial")
    b.hollow_room("ashlar", "ashlar_dark", "ashlar", (0, 0, 0.4), (21.6, 17.6, 16.4), wall_t=1.4,
                  portals=("S", "N"), portal_w=4.8, portal_h=6.4, frame_mat="brass", ramp_len=3.6, ramp_drop=1.6)
    b.box("brass", (0, 0, 17.2), (22.8, 18.8, 0.8), bevel=0.12)
    b.box("fabric_red", (0, 0, 0.43), (3.8, 15.6, 0.05))
    b.torus_ring("brass", (0, 0, 0.46), 3.6, 0.14, segs=24, tube_segs=6)
    for sx in (-5.6, 5.6):
        for sy in (-4.4, 4.4):
            b.cyl("ashlar_dark", (sx, sy, 0.4), 0.72, 0.65, 16.2, segs=10)
            b.cyl("brass", (sx, sy, 15.8), 0.88, 0.92, 0.55, segs=10)
    b.cogwheel("brass", (0, 0, 11.8), 3.2, teeth=14, thick=0.45, axis="Y")
    b.cogwheel("iron", (3.6, 0, 13.4), 2.0, teeth=10, thick=0.40, axis="Y")
    b.cyl("brass", (0, 0, 4.2), 0.16, 0.16, 7.6, segs=8)
    b.cyl("brass", (0, 0, 3.6), 0.85, 0.85, 0.35, segs=14, rot=(math.pi * 0.5, 0, 0))
    b.chandelier((-4.8, 0.0, 9.6), radius=1.35, drop=6.8, arms=6)
    b.chandelier((4.8, 0.0, 9.6), radius=1.35, drop=6.8, arms=6)

    for sx in (-6.0, 6.0):
        for sy in (-8.85, 8.85):
            b.box("amber_window", (sx, sy, 9.8), (2.6, 0.3, 9.5))
            b.arch("brass", (sx, sy, 14.4), 3.1, 2.2, 0.55, 0.42, pointed=True)
    for sy in (-8.85, 8.85):
        b.arch("brass", (0.0, sy, 6.8), 5.2, 2.4, 0.65, 0.50, pointed=True)
        b.box("amber_window", (0.0, sy, 12.2), (3.0, 0.3, 4.8))
    for sx in (-8.2, -3.2, 3.2, 8.2):
        b.banner((sx, 9.45, 16.4), 1.9, 8.5, rot_z=0.0)
        b.banner((sx, -9.45, 16.4), 1.9, 8.5, rot_z=math.pi)

    # Four monumental corner Gothic bell towers with lancet spires
    for sx in (-1, 1):
        for sy in (-1, 1):
            tx, ty = sx * 9.8, sy * 7.8
            b.box("ashlar_dark", (tx, ty, 19.0), (4.6, 4.6, 38.0), bevel=0.22)
            b.box("brass", (tx, ty, 38.2), (5.2, 5.2, 0.7))
            for k in range(4):
                a = k * math.pi * 0.5
                b.box("amber_window", (tx + math.cos(a) * 2.35, ty + math.sin(a) * 2.35, 32.0), (1.1, 0.3, 7.5), rot=(0, 0, a + math.pi * 0.5))
            b.cyl("ashlar", (tx, ty, 38.5), 2.1, 1.9, 6.0, segs=8)
            b.cone("copper", (tx, ty, 44.5), 2.4, 15.0, segs=8)
            b.cyl("brass", (tx, ty, 59.5), 0.22, 0.04, 5.5, segs=6)
            # Flying buttresses arcing into the central tower
            b.beam("ashlar", (tx * 0.85, ty * 0.85, 22.0), (sx * 5.2, sy * 4.8, 36.0), 1.2, 1.5)
            b.beam("ashlar", (tx * 0.85, ty * 0.85, 31.0), (sx * 5.0, sy * 4.6, 45.0), 1.0, 1.2)

    # Central stepped cathedral drum & towering Gothic clock shaft
    b.box("ashlar", (0, 0, 34.0), (12.8, 12.8, 34.0), bevel=0.30)
    for z in (25.0, 34.0, 43.0, 51.0):
        b.box("brass", (0, 0, z), (13.6, 13.6, 0.75), bevel=0.1)
    for z0 in (21.0, 30.0, 39.0):
        for off in (-2.4, 2.4):
            b.box("amber_window", (off, 6.45, z0), (1.5, 0.28, 6.4))
            b.box("amber_window", (off, -6.45, z0), (1.5, 0.28, 6.4))
            b.box("amber_window", (6.45, off, z0), (0.28, 1.5, 6.4))
            b.box("amber_window", (-6.45, off, z0), (0.28, 1.5, 6.4))

    # Clock chamber (z = 51..63) with 4 giant glowing illuminated clock dials
    b.box("ashlar_dark", (0, 0, 57.0), (13.6, 13.6, 12.0), bevel=0.30)
    b.box("brass", (0, 0, 63.2), (14.4, 14.4, 0.9))
    cz = 57.0
    for face in range(4):
        ang = face * math.pi * 0.5
        nx, ny = math.sin(ang), math.cos(ang)
        rot = (math.pi * 0.5, 0.0, -ang)
        b.cyl("lamp_glow", (nx * 6.85, ny * 6.85, cz), 4.3, 4.3, 0.28, segs=28, rot=rot)
        b.torus_ring("brass", (nx * 6.98, ny * 6.98, cz), 4.45, 0.36, segs=28, tube_segs=8, rot=rot)
        b.beam("iron", (nx * 7.12, ny * 7.12, cz), (nx * 7.12 + ny * 0.8, ny * 7.12 - nx * 0.8, cz + 3.4), 0.28, 0.28)
        b.beam("iron", (nx * 7.16, ny * 7.16, cz), (nx * 7.16 + ny * 2.5, ny * 7.16 - nx * 2.5, cz + 1.1), 0.30, 0.30)

    # Grand ribbed copper imperial dome + Gothic crown lantern + needle spire reaching 86 m
    b.cyl("ashlar", (0, 0, 63.5), 5.8, 5.5, 2.5, segs=16)
    for k in range(12):
        a = 2.0 * math.pi * k / 12
        b.cyl("brass", (math.cos(a) * 4.8, math.sin(a) * 4.8, 65.5), 0.34, 0.30, 6.2, segs=8)
    b.cyl("lamp_glow", (0, 0, 66.0), 3.4, 3.2, 5.2, segs=16)
    b.dome("copper", (0, 0, 71.5), 5.6, 8.5, segs=24, rings=8, ribs=12, rib_mat="brass")
    b.cone("brass", (0, 0, 79.8), 1.4, 7.5, segs=12)
    b.export("prop_clocktower_imperial.glb")


# ==============================================================================
# 2. REACTOR CATHEDRAL (Atoxic — 78 m tall, 32 m wide)
# ==============================================================================
def build_reactor_cathedral():
    b = Builder("reactor_cathedral")
    b.hollow_rotunda("ashlar_dark", "iron", "iron", (0, 0, 0.4), 14.4, 12.2, 10.1, segs=16,
                     portal_angles=(-math.pi * 0.5, math.pi * 0.5), portal_half_ang=0.22, portal_h=5.8,
                     frame_mat="brass", ramp_len=3.6, ramp_drop=2.4)
    b.cyl("brass", (0, 0, 10.5), 14.4, 14.4, 0.8, segs=16)
    b.cyl("reactor", (0, 0, 0.4), 3.1, 3.1, 10.2, segs=18)
    b.torus_ring("brass", (0, 0, 0.6), 4.0, 0.22, segs=24, tube_segs=6)
    b.torus_ring("brass", (0, 0, 4.8), 3.6, 0.24, segs=24, tube_segs=6)
    b.torus_ring("brass", (0, 0, 8.8), 3.6, 0.24, segs=24, tube_segs=6)
    for k in range(6):
        a = k * math.pi / 3.0 + math.pi / 6.0
        ca, sa = math.cos(a), math.sin(a)
        b.cyl("iron", (ca * 3.7, sa * 3.7, 0.4), 0.30, 0.26, 10.0, segs=8)
        b.beam("brass", (ca * 4.0, sa * 4.0, 0.46), (ca * 11.4, sa * 11.4, 0.46), 0.34, 0.08)
    for ang in (0.0, math.pi, math.pi * 0.25, math.pi * 0.75, -math.pi * 0.25, -math.pi * 0.75):
        ca, sa = math.cos(ang), math.sin(ang)
        b.box("iron", (ca * 9.6, sa * 9.6, 1.0), (1.8, 0.85, 1.2), rot=(0, 0, ang + math.pi * 0.5))
        b.box("reactor", (ca * 9.3, sa * 9.3, 1.65), (1.2, 0.35, 0.22), rot=(0, 0, ang + math.pi * 0.5))
        b.cyl("reactor", (ca * 11.6, sa * 11.6, 5.2), 0.25, 0.25, 2.2, segs=8)

    for k in range(8):
        a = k * math.pi * 0.25
        ca, sa = math.cos(a), math.sin(a)
        if abs(math.sin(a)) > 0.95:
            b.box("ashlar_dark", (ca * 12.6, sa * 12.6, 23.5), (3.4, 3.4, 27.0), rot=(0, 0, a), bevel=0.22)
        else:
            b.box("ashlar_dark", (ca * 12.6, sa * 12.6, 20.0), (3.4, 3.4, 34.0), rot=(0, 0, a), bevel=0.22)
        b.cyl("iron", (ca * 11.4, sa * 11.4, 37.0), 1.5, 1.2, 8.0, segs=8)
        b.dome("copper", (ca * 11.4, sa * 11.4, 45.0), 1.65, 3.2, segs=12, rings=5, ribs=6, rib_mat="brass")
        b.beam("iron", (ca * 12.0, sa * 12.0, 34.0), (ca * 6.8, sa * 6.8, 48.0), 1.1, 1.4)
        b.beam("brass", (ca * 12.2, sa * 12.2, 24.0), (ca * 7.2, sa * 7.2, 36.0), 0.7, 0.9)
        if k % 2 == 0:
            b.banner((ca * 14.5, sa * 14.5, 22.0), 2.4, 11.0, rot_z=a + math.pi * 0.5)

    # Central glowing turquoise Aether Core column caged in armored brass containment rings
    b.cyl("reactor", (0, 0, 10.0), 6.2, 5.6, 46.0, segs=24)
    for k in range(12):
        a = 2.0 * math.pi * k / 12
        b.cyl("iron", (math.cos(a) * 6.5, math.sin(a) * 6.5, 10.0), 0.55, 0.45, 46.0, segs=8)
    for z in (16.0, 24.0, 32.0, 40.0, 48.0, 55.0):
        b.torus_ring("brass", (0, 0, z), 7.4, 0.55, segs=32, tube_segs=10)
    # Tilted energy containment gyro rings
    b.torus_ring("brass", (0, 0, 34.0), 10.2, 0.45, segs=36, tube_segs=8, rot=(0.45, 0.0, 0.2))
    b.torus_ring("reactor", (0, 0, 34.0), 9.6, 0.26, segs=36, tube_segs=8, rot=(-0.45, 0.35, 0.0))

    # Grand ribbed cathedral dome crowned by turquoise beacon lantern
    b.cyl("iron", (0, 0, 55.5), 8.2, 7.6, 3.0, segs=16)
    b.dome("copper", (0, 0, 58.2), 7.8, 12.0, segs=24, rings=8, ribs=12, rib_mat="brass")
    b.cyl("reactor", (0, 0, 69.5), 2.4, 1.8, 4.5, segs=16)
    b.cone("brass", (0, 0, 74.0), 2.2, 5.5, segs=12)
    b.export("prop_reactor_cathedral.glb")


# ==============================================================================
# 3. AETHER OBSERVATORY (Wissenschaftsbezirk — 66 m tall, 28 m wide)
# ==============================================================================
def build_aether_observatory():
    b = Builder("aether_observatory")
    b.hollow_rotunda("plaster_cream", "ashlar", "ashlar", (0, 0, 0.4), 13.0, 11.4, 16.6, segs=16,
                     portal_angles=(-math.pi * 0.5,), portal_half_ang=0.22, portal_h=5.8,
                     frame_mat="brass", ramp_len=3.6, ramp_drop=2.4)
    b.cyl("brass", (0, 0, 17.0), 13.8, 13.8, 0.9, segs=24)
    for k in range(16):
        a = 2.0 * math.pi * k / 16
        ca, sa = math.cos(a), math.sin(a)
        if abs(math.atan2(math.sin(a + math.pi * 0.5), math.cos(a + math.pi * 0.5))) < 0.24:
            continue
        b.cyl("ashlar", (ca * 13.6, sa * 13.6, 0.4), 0.65, 0.55, 16.6, segs=10)
        if k % 2 == 0:
            b.box("sapphire_glow", (ca * 13.05, sa * 13.05, 10.0), (2.0, 0.35, 7.2), rot=(0, 0, a + math.pi * 0.5))
    b.torus_ring("brass", (0, 0, 0.46), 7.8, 0.16, segs=28, tube_segs=6)
    b.cyl("ashlar_dark", (0, 0, 0.4), 2.6, 2.2, 1.2, segs=14)
    b.cyl("brass", (0, 0, 1.6), 1.5, 1.2, 0.6, segs=14)
    b.dome("sapphire_glow", (0, 0, 3.6), 1.35, 1.35, segs=14, rings=5)
    b.dome("sapphire_glow", (0, 0, 3.6), 1.35, -1.35, segs=14, rings=5)
    b.torus_ring("brass", (0, 0, 3.6), 2.4, 0.14, segs=24, tube_segs=6, rot=(0.45, 0.25, 0.0))
    b.torus_ring("brass", (0, 0, 3.6), 2.0, 0.12, segs=24, tube_segs=6, rot=(-0.55, 0.35, 0.6))
    for k in range(8):
        a = k * math.pi / 4.0
        if abs(math.atan2(math.sin(a + math.pi * 0.5), math.cos(a + math.pi * 0.5))) < 0.45:
            continue
        ca, sa = math.cos(a), math.sin(a)
        b.box("planks_dark", (ca * 10.2, sa * 10.2, 2.4), (3.4, 0.75, 4.0), rot=(0, 0, a + math.pi * 0.5))
        b.box("timber", (ca * 8.4, sa * 8.4, 0.9), (2.2, 0.95, 1.0), rot=(0, 0, a + math.pi * 0.5))
    b.chandelier((0, 0, 12.2), radius=3.8, drop=4.6, arms=8, glow="sapphire_glow")

    # Second colonnaded drum + ribbed copper observatory dome
    b.cyl("plaster_cream", (0, 0, 17.8), 11.4, 10.8, 11.0, segs=24)
    for k in range(12):
        a = 2.0 * math.pi * k / 12
        b.box("amber_window", (math.cos(a) * 11.1, math.sin(a) * 11.1, 23.2), (1.8, 0.3, 5.2), rot=(0, 0, a + math.pi * 0.5))
    b.cyl("brass", (0, 0, 28.8), 11.8, 11.8, 0.85, segs=24)
    b.dome("copper", (0, 0, 29.4), 11.2, 13.5, segs=28, rings=10, ribs=16, rib_mat="brass")

    # Gleaming brass refractor telescope protruding from the dome
    b.beam("brass", (0, 0, 34.0), (14.5, 6.0, 44.5), 2.4, 2.4)
    b.torus_ring("brass", (14.5, 6.0, 44.5), 1.5, 0.25, segs=20, tube_segs=8, rot=(0.45, 0.85, 0.0))
    b.cyl("sapphire_glow", (13.8, 5.6, 44.0), 1.15, 1.15, 0.5, segs=18, rot=(0.45, 0.85, 0.0))

    # Monumental glowing Aether Armillary Rings crowning the dome (matching panel 5!)
    ac = (0.0, 0.0, 52.5)
    b.cyl("brass", (0, 0, 42.5), 1.4, 0.9, 6.0, segs=12)
    b.torus_ring("brass", ac, 11.2, 0.58, segs=40, tube_segs=10, rot=(math.pi * 0.5, 0.0, 0.3))
    b.torus_ring("brass", ac, 9.6, 0.48, segs=40, tube_segs=10, rot=(math.pi * 0.5, 0.65, -0.4))
    b.torus_ring("sapphire_glow", ac, 8.0, 0.36, segs=40, tube_segs=10, rot=(0.55, -0.55, 0.8))
    b.torus_ring("brass", ac, 6.2, 0.34, segs=32, tube_segs=8, rot=(0.0, 0.0, 0.0))
    b.dome("sapphire_glow", (0, 0, 50.5), 2.2, 2.2, segs=18, rings=6)
    b.dome("sapphire_glow", (0, 0, 54.5), 2.2, -2.2, segs=18, rings=6)
    b.export("prop_aether_observatory.glb")


# ==============================================================================
# 4. BLAST FURNACE TITAN (Industriebezirk & Die Schmelze — 68 m tall)
# ==============================================================================
def build_blast_furnace_titan():
    b = Builder("blast_furnace_titan")
    b.hollow_room("ashlar_dark", "iron", "iron", (0, 0, 0.4), (21.6, 19.6, 10.8), wall_t=1.6,
                  portals=("S", "N"), portal_w=5.2, portal_h=6.0, frame_mat="iron", ramp_len=3.4, ramp_drop=1.8)
    b.cyl("iron", (0, 0, 11.4), 9.0, 7.6, 19.6, segs=20)
    b.cyl("brick_soot", (0, 0, 31.0), 7.6, 5.4, 24.0, segs=20)
    b.cyl("iron", (0, 0, 55.0), 5.8, 6.2, 12.0, segs=20)
    b.cyl("iron", (0, 0, 0.4), 3.4, 3.2, 1.3, segs=14)
    b.cyl("lava", (0, 0, 1.5), 2.7, 2.7, 0.35, segs=14)
    b.torus_ring("brass", (0, 0, 1.8), 3.3, 0.16, segs=20, tube_segs=6)
    for sx in (-6.8, 6.8):
        for sy in (-5.2, 5.2):
            b.box("iron", (sx, sy, 1.05), (2.4, 1.2, 1.3))
            b.box("brass", (sx, sy, 1.75), (0.8, 0.5, 0.35))
        b.box("lava", (sx, 0.0, 1.6), (1.6, 5.0, 2.4))
        b.box("iron", (sx, 0.0, 0.8), (2.2, 5.6, 0.8))
    b.chandelier((-5.0, 0.0, 7.8), radius=1.2, drop=3.0, arms=4, glow="lava", metal="iron")
    b.chandelier((5.0, 0.0, 7.8), radius=1.2, drop=3.0, arms=4, glow="lava", metal="iron")
    for z in (12.0, 20.0, 30.0, 40.0, 50.0, 62.0):
        r = 9.5 - (z - 10.0) * 0.072
        b.torus_ring("brass" if z in (30.0, 62.0) else "iron", (0, 0, z), max(r, 5.8), 0.45, segs=24, tube_segs=8)

    b.cyl("lava", (0, 0, 65.5), 5.0, 5.0, 1.8, segs=18)
    for ang in (0.0, math.pi):
        ca, sa = math.cos(ang), math.sin(ang)
        b.box("lava", (ca * 9.0, sa * 9.0, 16.5), (2.6, 1.4, 11.0), rot=(0, 0, ang + math.pi * 0.5))
        b.arch("iron", (ca * 9.3, sa * 9.3, 20.5), 4.0, 2.6, 1.4, 0.7, rot_z=ang + math.pi * 0.5)

    # Giant meshed brass cogwheels & twin angled exhaust stacks
    b.cogwheel("brass", (10.2, 0.0, 24.0), 5.8, teeth=14, thick=0.75, axis="X")
    b.cogwheel("iron", (-10.2, 0.0, 31.0), 4.4, teeth=12, thick=0.65, axis="X")
    for sx in (-1, 1):
        b.beam("iron_rust", (sx * 6.5, 0.0, 36.0), (sx * 11.2, 0.0, 56.0), 2.4, 2.4)
        b.cyl("iron", (sx * 11.2, 0.0, 55.0), 1.6, 1.3, 14.0, segs=12)
        b.beam("iron", (sx * 10.5, -8.0, 5.0), (sx * 10.5, 8.0, 5.0), 0.9, 0.9)
    b.export("prop_blast_furnace_titan.glb")


# ==============================================================================
# 5. HARBOR LIGHTHOUSE BASTION (Hafenviertel — 64 m tall)
# ==============================================================================
def build_lighthouse_harbor():
    b = Builder("lighthouse_harbor")
    b.hollow_rotunda("ashlar_dark", "ashlar", "planks_dark", (0, 0, 0.4), 9.4, 7.6, 10.2, segs=8,
                     portal_angles=(-math.pi * 0.5,), portal_half_ang=0.32, portal_h=4.8,
                     frame_mat="ashlar", ramp_len=3.2, ramp_drop=2.8, floor_depth=4.4)
    b.torus_ring("brass", (0, 0, 11.0), 8.6, 0.45, segs=16, tube_segs=8)
    b.cyl("ashlar", (0, 3.0, 0.4), 1.6, 1.5, 10.2, segs=10)
    for k in range(10):
        a = k * 0.55
        b.box("timber", (math.cos(a) * 2.2, 3.0 + math.sin(a) * 2.2, 0.8 + k * 0.45), (1.3, 0.55, 0.16), rot=(0, 0, a))
    b.box("planks_dark", (-3.2, -0.4, 0.85), (2.2, 1.3, 0.9))
    b.cyl("brass", (-3.2, -0.4, 1.35), 0.32, 0.24, 0.55, segs=10)
    b.box("iron", (3.6, 0.4, 1.3), (1.1, 1.1, 1.8))
    b.box("lava", (3.0, 0.4, 1.1), (0.16, 0.55, 0.55))
    b.chandelier((0.0, -1.2, 7.4), radius=1.5, drop=3.0, arms=6)

    # Tapered banded masonry & brick lighthouse shaft
    bands = [(11.0, 6.4, 5.8, 7.0, "ashlar"), (18.0, 5.8, 5.2, 7.0, "brick_soot"),
             (25.0, 5.2, 4.6, 7.0, "ashlar"), (32.0, 4.6, 4.1, 7.0, "brick_soot"),
             (39.0, 4.1, 3.7, 7.0, "ashlar")]
    for z0, r0, r1, h, mat in bands:
        b.cyl(mat, (0, 0, z0), r0, r1, h, segs=20)
        b.torus_ring("brass", (0, 0, z0 + h), r1 + 0.15, 0.24, segs=20, tube_segs=8)
    for z in (16.0, 24.0, 32.0, 40.0):
        for k in range(4):
            a = k * math.pi * 0.5
            r = 6.2 - (z - 11.0) * 0.075
            b.box("amber_window", (math.cos(a) * r, math.sin(a) * r, z), (1.1, 0.3, 2.2), rot=(0, 0, a + math.pi * 0.5))

    # Cantilevered iron gallery + radiant Fresnel lantern + ribbed copper cupola
    b.cyl("iron", (0, 0, 46.0), 3.8, 5.2, 2.2, segs=16)
    b.torus_ring("brass", (0, 0, 49.4), 5.1, 0.22, segs=20, tube_segs=8)
    for k in range(12):
        a = 2.0 * math.pi * k / 12
        b.cyl("iron", (math.cos(a) * 5.0, math.sin(a) * 5.0, 48.0), 0.14, 0.14, 1.5, segs=6)
        b.cyl("brass", (math.cos(a) * 3.5, math.sin(a) * 3.5, 48.2), 0.22, 0.20, 7.2, segs=6)
    b.cyl("lamp_glow", (0, 0, 48.5), 2.8, 2.8, 6.8, segs=20)
    b.dome("copper", (0, 0, 55.4), 4.0, 5.6, segs=20, rings=7, ribs=12, rib_mat="brass")
    b.cone("brass", (0, 0, 61.0), 0.65, 4.2, segs=10)
    b.export("prop_lighthouse_harbor.glb")


# ==============================================================================
# 6. VIADUCT ARCH GATE (Die Tiefe — 54 m tall, 46 m wide)
# ==============================================================================
def build_viaduct_arch_gate():
    b = Builder("viaduct_arch_gate")
    for sx in (-1, 1):
        tx = sx * 19.5
        inner_side = "W" if sx > 0 else "E"
        b.hollow_room("ashlar_dark", "ashlar", "ashlar_dark", (tx, 0, 0.4), (9.5, 11.0, 9.6), wall_t=1.1,
                      portals=(inner_side, "S"), portal_w=3.4, portal_h=4.6, frame_mat="brass", ramp_len=2.6, ramp_drop=2.2)
        b.box("ashlar_dark", (tx, 0, 20.0), (9.5, 11.0, 20.0), bevel=0.30)
        b.box("planks_dark", (tx, 2.2, 0.85), (2.6, 1.1, 0.9))
        b.cyl("iron", (tx, -0.5, 0.4), 0.65, 0.55, 1.1, segs=8)
        b.dome("lava", (tx, -0.5, 1.5), 0.50, 0.42, segs=8, rings=3)
        b.chandelier((tx, 0.0, 7.4), radius=1.1, drop=2.2, arms=4)
        b.box("brick_soot", (tx, 0, 36.0), (8.2, 9.6, 14.0), bevel=0.25)
        b.box("brass", (tx, 0, 43.2), (8.8, 10.2, 0.7))
        b.cone("slate", (tx, 0, 43.6), 5.6, 12.0, segs=8)
        b.cyl("brass", (tx, 0, 55.6), 0.22, 0.04, 3.8, segs=6)
        for z in (18.0, 28.0, 37.0):
            for sy in (-5.0, 5.0):
                b.box("amber_window", (tx, sy, z), (2.2, 0.35, 3.6))
        b.banner((tx, 5.7, 34.0), 2.2, 9.5, rot_z=0.0)
        b.banner((tx, -5.7, 34.0), 2.2, 9.5, rot_z=math.pi)

    # Massive spanning stone arch + double-deck viaduct gallery
    b.arch("ashlar_dark", (0, 0, 14.0), 34.0, 14.5, 6.2, 2.8, segs=18)
    b.arch("brass", (0, 3.2, 14.0), 34.0, 14.5, 0.5, 0.65, segs=18)
    b.arch("brass", (0, -3.2, 14.0), 34.0, 14.5, 0.5, 0.65, segs=18)
    b.box("ashlar", (0, 0, 30.5), (36.0, 7.6, 3.4), bevel=0.2)
    b.box("iron", (0, 0, 38.0), (35.0, 6.4, 2.2))
    for x in (-12, -8, -4, 0, 4, 8, 12):
        for sy in (-2.8, 2.8):
            b.cyl("iron", (x, sy, 32.0), 0.35, 0.35, 5.5, segs=8)
        b.box("amber_window", (x, 0, 34.8), (2.4, 5.2, 3.8))
    b.box("copper", (0, 0, 40.4), (36.5, 7.2, 1.4), bevel=0.2)
    b.export("prop_viaduct_arch_gate.glb")


# ==============================================================================
# 7. GRAND WINDMILL (Aussenbezirk — 48 m tall)
# ==============================================================================
def build_grand_wind_mill():
    b = Builder("grand_wind_mill")
    b.cyl("ashlar", (0, 0, -2.0), 9.6, 8.4, 9.0, segs=16)
    b.cyl("plaster_cream", (0, 0, 7.0), 8.0, 5.2, 24.0, segs=16)
    # Wooden cantilevered gallery deck
    b.cyl("planks_dark", (0, 0, 14.0), 9.4, 9.4, 0.9, segs=16)
    for k in range(16):
        a = 2.0 * math.pi * k / 16
        b.beam("timber", (math.cos(a) * 7.2, math.sin(a) * 7.2, 10.5), (math.cos(a) * 9.2, math.sin(a) * 9.2, 14.0), 0.35, 0.35)
        b.cyl("timber", (math.cos(a) * 9.2, math.sin(a) * 9.2, 14.5), 0.14, 0.14, 1.4, segs=6)
    for z in (11.0, 19.0, 26.0):
        for k in range(4):
            a = k * math.pi * 0.5 + 0.4
            r = 8.1 - (z - 7.0) * 0.115
            b.box("amber_window", (math.cos(a) * r, math.sin(a) * r, z), (1.3, 0.35, 2.2), rot=(0, 0, a + math.pi * 0.5))
    # Ribbed copper cap + giant 32 m wooden & cream-canvas sails
    b.dome("copper", (0, 0, 31.0), 5.6, 7.8, segs=16, rings=7, ribs=8, rib_mat="brass")
    b.cone("brass", (0, 0, 38.8), 0.75, 3.8, segs=8)
    hub = (0.0, 5.8, 30.5)
    b.cyl("brass", (0.0, 4.4, 30.5), 1.2, 0.9, 2.6, segs=12, rot=(math.pi * 0.5, 0.0, 0.0))
    for k in range(4):
        ang = k * math.pi * 0.5 + 0.38
        cx, cz = math.cos(ang), math.sin(ang)
        sx, sz = -cz, cx
        tip = (hub[0] + cx * 16.5, hub[1] + 0.5, hub[2] + cz * 16.5)
        b.beam("timber", (hub[0], hub[1] + 0.5, hub[2]), tip, 0.55, 0.45)
        # Lattice sail bars & canvas cloth
        p0 = (hub[0] + cx * 3.0, hub[1] + 0.65, hub[2] + cz * 3.0)
        p1 = (hub[0] + cx * 16.0, hub[1] + 0.65, hub[2] + cz * 16.0)
        p2 = (p1[0] + sx * 2.8, p1[1], p1[2] + sz * 2.8)
        p3 = (p0[0] + sx * 2.4, p0[1], p0[2] + sz * 2.4)
        b.quad_sheet("fabric_cream", p0, p1, p2, p3)
        for j in range(1, 7):
            f = 3.0 + j * 2.0
            b.beam("timber", (hub[0] + cx * f, hub[1] + 0.6, hub[2] + cz * f),
                   (hub[0] + cx * f + sx * 2.7, hub[1] + 0.6, hub[2] + cz * f + sz * 2.7), 0.14, 0.14)
    b.export("prop_grand_wind_mill.glb")


# ==============================================================================
# 8. GLEAMING BRASS AIRSHIP (All districts — sculpted ribbed hull & gondola)
# ==============================================================================
AIRSHIP_HALF_LENGTH = 22.0
AIRSHIP_RADIUS = 6.2
AIRSHIP_GORES = 24
AIRSHIP_STATIONS = (-1.0, -0.975, -0.93, -0.87, -0.80, -0.71, -0.62, -0.52, -0.42, -0.31, -0.20, -0.09,
                    0.02, 0.13, 0.24, 0.35, 0.46, 0.56, 0.66, 0.75, 0.83, 0.89, 0.94, 0.975, 1.0)
AIRSHIP_HOOPS = (-0.87, -0.66, -0.44, -0.22, 0.0, 0.22, 0.44, 0.66, 0.87)
AIRSHIP_GORE_PROFILE = ((0.0, 0.962), (0.22, 0.992), (0.5, 1.004), (0.78, 0.992))
AIRSHIP_DECK = -7.20
AIRSHIP_HULL = (
    (-7.4, 1.20, -8.90),
    (-6.0, 1.95, -9.55),
    (-3.0, 2.25, -9.95),
    (1.0, 2.30, -10.02),
    (5.0, 2.20, -9.90),
    (7.6, 1.75, -9.50),
    (9.2, 0.90, -8.80),
    (10.0, 0.12, -7.90),
)


def _airship_radius(t):
    swell = 1.06 if t > 0 else 0.92 + 0.14 * (1.0 + t)
    return AIRSHIP_RADIUS * math.sqrt(max(0.0, 1.0 - t * t)) * swell


def _airship_skin(angle, t, lift=0.0):
    r = _airship_radius(t) + lift
    return (math.cos(angle) * r, t * AIRSHIP_HALF_LENGTH, math.sin(angle) * r)


def _loft(b, mat, rings, smooth):
    bm = b._bm(mat)
    made = [[bm.verts.new(p) for p in ring] if len(ring) > 1 else [bm.verts.new(ring[0])] for ring in rings]
    for r0, r1 in zip(made[:-1], made[1:]):
        count = max(len(r0), len(r1))
        for k in range(count):
            n = (k + 1) % count
            if len(r0) == 1:
                face = bm.faces.new((r0[0], r1[n], r1[k]))
            elif len(r1) == 1:
                face = bm.faces.new((r0[k], r0[n], r1[0]))
            else:
                face = bm.faces.new((r0[k], r0[n], r1[n], r1[k]))
            face.smooth = smooth
    for ring in (made[0][::-1], made[-1]):
        if len(ring) > 2:
            bm.faces.new(ring)


def _slab(b, mat, outline, normal, thick):
    bm = b._bm(mat)
    off = Vector(normal) * thick * 0.5
    front = [bm.verts.new(Vector(p) + off) for p in outline]
    back = [bm.verts.new(Vector(p) - off) for p in outline]
    bm.faces.new(front)
    bm.faces.new(back[::-1])
    for k in range(len(outline)):
        n = (k + 1) % len(outline)
        bm.faces.new((back[k], back[n], front[n], front[k]))


def _chain(b, mat, points, width):
    for p0, p1 in zip(points[:-1], points[1:]):
        b.beam(mat, p0, p1, width)


def _airship_envelope(b):
    rings = []
    for t in AIRSHIP_STATIONS:
        if abs(t) >= 1.0:
            rings.append([(0.0, t * AIRSHIP_HALF_LENGTH, 0.0)])
            continue
        ring = []
        for g in range(AIRSHIP_GORES):
            for share, swell in AIRSHIP_GORE_PROFILE:
                a = 2.0 * math.pi * (g + share) / AIRSHIP_GORES
                r = _airship_radius(t) * swell
                ring.append((math.cos(a) * r, t * AIRSHIP_HALF_LENGTH, math.sin(a) * r))
        rings.append(ring)
    _loft(b, "brass", rings, True)

    for g in range(AIRSHIP_GORES):
        a = 2.0 * math.pi * g / AIRSHIP_GORES
        heavy = g % 6 == 0
        _chain(b, "copper" if heavy else "iron", [_airship_skin(a, t, 0.02) for t in AIRSHIP_STATIONS[1:-1:2]],
               0.24 if heavy else 0.10)
    for t in AIRSHIP_HOOPS:
        broad = abs(t) in (0.0, 0.66)
        b.torus_ring("copper" if broad else "iron", (0.0, t * AIRSHIP_HALF_LENGTH, 0.0), _airship_radius(t),
                     0.22 if broad else 0.10, segs=48, tube_segs=6 if broad else 4, rot=(math.pi * 0.5, 0.0, 0.0))
    for t in (-0.66, 0.0, 0.66):
        for g in range(AIRSHIP_GORES):
            p = _airship_skin(2.0 * math.pi * (g + 0.5) / AIRSHIP_GORES, t, 0.04)
            b.box("iron", p, (0.20, 0.34, 0.20), rot=(0.0, -2.0 * math.pi * (g + 0.5) / AIRSHIP_GORES, 0.0))

    for t, r, h in ((0.968, 1.75, 0.5), (0.988, 1.05, 0.5)):
        b.cyl("copper", (0.0, t * AIRSHIP_HALF_LENGTH - 0.25, 0.0), r, r * 0.8, h, segs=20, rot=(-math.pi * 0.5, 0.0, 0.0))
    b.cyl("brass", (0.0, AIRSHIP_HALF_LENGTH - 0.3, 0.0), 0.55, 0.20, 1.5, segs=12, rot=(-math.pi * 0.5, 0.0, 0.0))
    b.cyl("iron", (0.0, AIRSHIP_HALF_LENGTH + 1.1, 0.0), 0.14, 0.03, 2.0, segs=8, rot=(-math.pi * 0.5, 0.0, 0.0))
    b.torus_ring("brass", (0.0, AIRSHIP_HALF_LENGTH + 1.2, 0.0), 0.36, 0.09, segs=14, tube_segs=6, rot=(math.pi * 0.5, 0.0, 0.0))
    b.cyl("brass", (0.0, -AIRSHIP_HALF_LENGTH + 0.4, 0.0), 0.90, 0.10, 1.9, segs=14, rot=(math.pi * 0.5, 0.0, 0.0))

    walk = [_airship_skin(math.pi * 0.5, t, 0.30) for t in (-0.44, -0.22, 0.0, 0.22, 0.44, 0.66)]
    for side in (-0.55, 0.55):
        _chain(b, "planks_dark", [(side * 0.5, p[1], p[2]) for p in walk], 0.45)
        _chain(b, "brass", [(side, p[1], p[2] + 0.75) for p in walk], 0.08)
        for p, q in zip(walk[:-1], walk[1:]):
            for share in (0.0, 0.5):
                at = [p[i] + (q[i] - p[i]) * share for i in range(3)]
                b.beam("iron", (side, at[1], at[2] - 0.15), (side, at[1], at[2] + 0.75), 0.07)


def _airship_fins(b):
    fins = (
        ((0.0, 0.0, 1.0), ((2.6, -13.4), (8.6, -20.8), (8.6, -22.6), (6.0, -23.3), (1.3, -22.8), (1.0, -17.0))),
        ((0.0, 0.0, -1.0), ((2.6, -13.4), (7.0, -20.8), (7.0, -22.6), (5.2, -23.3), (1.3, -22.8), (1.0, -17.0))),
        ((1.0, 0.0, 0.0), ((2.6, -13.4), (8.2, -20.8), (8.2, -22.4), (5.8, -23.2), (1.3, -22.8), (1.0, -17.0))),
        ((-1.0, 0.0, 0.0), ((2.6, -13.4), (8.2, -20.8), (8.2, -22.4), (5.8, -23.2), (1.3, -22.8), (1.0, -17.0))),
    )
    for out, outline in fins:
        out = Vector(out)
        face = Vector((1.0, 0.0, 0.0)) if abs(out.z) > 0.5 else Vector((0.0, 0.0, 1.0))

        def at(span, y, lift=0.0, out=out, face=face):
            return tuple(out * span + Vector((0.0, y, 0.0)) + face * lift)

        _slab(b, "fabric_red", [at(span, y) for span, y in outline], face, 0.20)
        _chain(b, "brass", [at(span, y) for span, y in outline[:5]], 0.30)
        tip_span, tip_y = outline[1]
        for side in (-0.13, 0.13):
            for share in (0.25, 0.5, 0.75):
                span = 1.2 + (tip_span - 1.6) * share
                lead = -13.4 + (tip_y + 13.4) * (span - 2.6) / (tip_span - 2.6)
                b.beam("iron", at(span, min(lead, -15.6), side), at(span, -22.7, side), 0.09)
            b.beam("brass", at(1.4, -20.9, side), at(tip_span - 0.1, -21.6, side), 0.16)
        b.beam("iron", at(tip_span - 1.2, -20.4), at(2.0, -19.0, 2.4), 0.06)
        b.beam("iron", at(tip_span - 1.2, -20.4), at(2.0, -19.0, -2.4), 0.06)


def _airship_gondola(b):
    rings = []
    for y, hw, keel in AIRSHIP_HULL:
        mid = keel + (AIRSHIP_DECK - keel) * 0.34
        rings.append([(0.0, y, keel), (hw * 0.62, y, keel + 0.22), (hw * 0.95, y, mid), (hw, y, AIRSHIP_DECK),
                      (-hw, y, AIRSHIP_DECK), (-hw * 0.95, y, mid), (-hw * 0.62, y, keel + 0.22)])
    _loft(b, "planks_dark", rings, False)

    for side in (-1.0, 1.0):
        for share, lift, width in ((1.02, AIRSHIP_DECK + 0.05, 0.28), (0.97, -8.75, 0.16)):
            _chain(b, "brass", [(side * hw * share, y, lift) for y, hw, _ in AIRSHIP_HULL], width)
        _chain(b, "copper", [(side * hw * 0.64, y, keel + 0.20) for y, hw, keel in AIRSHIP_HULL], 0.14)
    _chain(b, "brass", [(0.0, y, keel - 0.06) for y, _, keel in AIRSHIP_HULL], 0.24)

    for y in (-4.6, -2.7, -0.8, 1.1, 3.0, 4.9, 6.6):
        hw = 2.29 if y < 6.0 else 2.02
        for side in (-1.0, 1.0):
            x = side * hw
            b.box("lamp_glow", (x, y, -8.10), (0.14, 1.05, 1.10))
            for dy in (-0.58, 0.0, 0.58):
                b.box("brass", (x + side * 0.08, y + dy, -8.10), (0.12, 0.10 if dy == 0.0 else 0.16, 1.20))
            b.box("brass", (x + side * 0.10, y, -8.72), (0.26, 1.42, 0.16))
            b.box("brass", (x + side * 0.08, y, -7.92), (0.12, 1.05, 0.08))
            b.cyl("brass", (x - side * 0.07, y, -7.58), 0.56, 0.56, 0.16, segs=16, rot=(0.0, side * math.pi * 0.5, 0.0))
    for y in (-3.6, -0.6, 2.4, 5.4):
        for side in (-1.0, 1.0):
            x = side * 2.17
            b.torus_ring("brass", (x, y, -9.28), 0.28, 0.07, segs=12, tube_segs=4, rot=(0.0, math.pi * 0.5, 0.0))
            b.cyl("lamp_glow", (x - side * 0.10, y, -9.28), 0.24, 0.24, 0.14, segs=10, rot=(0.0, side * math.pi * 0.5, 0.0))

    b.box("copper", (0.0, 0.6, -7.06), (3.5, 11.6, 0.30), bevel=0.12)
    b.box("planks_dark", (0.0, 0.6, -6.77), (2.6, 9.4, 0.40), bevel=0.10)
    b.box("brass", (0.0, 0.6, -6.52), (2.9, 9.8, 0.14))
    for y in (-3.4, -1.4, 0.6, 2.6, 4.6):
        for side in (-1.32, 1.32):
            b.box("lamp_glow", (side, y, -6.77), (0.08, 0.80, 0.24))

    for side in (-1.0, 1.0):
        rail = [(side * hw * 0.96, y, AIRSHIP_DECK + 0.95) for y, hw, _ in AIRSHIP_HULL[:-1]]
        _chain(b, "brass", rail, 0.10)
        for p in rail:
            b.beam("iron", (p[0], p[1], AIRSHIP_DECK), p, 0.09)
        for p, q in zip(rail[:-1], rail[1:]):
            mid = [(p[i] + q[i]) * 0.5 for i in range(3)]
            b.beam("iron", (mid[0], mid[1], AIRSHIP_DECK), tuple(mid), 0.07)
    b.beam("brass", (-1.15, -7.4, AIRSHIP_DECK + 0.95), (1.15, -7.4, AIRSHIP_DECK + 0.95), 0.10)

    for x, z in ((0.0, -8.05), (-0.78, -8.10), (0.78, -8.10)):
        y = 9.66 - abs(x) * 0.55
        b.box("lamp_glow", (x, y, z), (0.62, 0.16, 0.95), rot=(0.0, 0.0, -x * 0.62))
        b.box("brass", (x, y + 0.08, z + 0.55), (0.74, 0.20, 0.12), rot=(0.0, 0.0, -x * 0.62))
        b.box("brass", (x, y + 0.08, z - 0.55), (0.74, 0.22, 0.14), rot=(0.0, 0.0, -x * 0.62))
    b.cyl("brass", (0.0, 9.6, -7.10), 0.30, 0.44, 0.70, segs=12, rot=(-math.pi * 0.5, 0.0, 0.0))
    b.cyl("lamp_glow", (0.0, 10.28, -7.10), 0.36, 0.36, 0.10, segs=12, rot=(-math.pi * 0.5, 0.0, 0.0))
    b.beam("planks_dark", (0.0, 9.4, -8.4), (0.0, 12.6, -8.9), 0.18)
    _slab(b, "fabric_red", [(0.0, -7.6, -7.2), (0.0, -11.2, -7.4), (0.0, -10.2, -8.0), (0.0, -11.2, -8.6), (0.0, -7.6, -8.7)],
          (1.0, 0.0, 0.0), 0.08)
    b.beam("brass", (0.0, -7.4, -7.1), (0.0, -11.4, -7.2), 0.12)


def _airship_propeller(b, hub, radius, blades, facing):
    x, y, z = hub
    for k in range(blades):
        a = 2.0 * math.pi * k / blades + 0.4
        out = Vector((math.cos(a), 0.0, math.sin(a)))
        side = Vector((-math.sin(a), 0.0, math.cos(a)))
        twist = Vector((0.0, facing * 0.22, 0.0))
        at = Vector(hub)
        outline = [at + out * 0.3 - side * 0.14, at + out * radius * 0.62 - side * 0.34 - twist,
                   at + out * radius - side * 0.12 - twist * 0.6, at + out * radius * 0.97 + side * 0.20 + twist * 0.6,
                   at + out * radius * 0.55 + side * 0.30 + twist, at + out * 0.3 + side * 0.14]
        _slab(b, "planks_dark", outline, (0.0, 1.0, 0.0), 0.09)
        b.beam("brass", tuple(at + out * radius * 0.78 - side * 0.27), tuple(at + out * radius * 0.78 + side * 0.27), 0.10, 0.16)
    b.cyl("brass", (x, y, z), 0.36, 0.05, 0.75, segs=12, rot=(-facing * math.pi * 0.5, 0.0, 0.0))


def _airship_engines(b):
    for side in (-1.0, 1.0):
        x, z = side * 5.0, -7.7
        along = (-math.pi * 0.5, 0.0, 0.0)
        for y, r0, r1, long, mat in ((-4.6, 0.45, 0.82, 0.9, "iron"), (-3.7, 0.82, 0.98, 1.3, "copper"),
                                     (-2.4, 0.98, 0.98, 1.2, "copper"), (-1.2, 0.98, 0.62, 1.0, "brass"),
                                     (-0.2, 0.62, 0.20, 0.6, "brass")):
            b.cyl(mat, (x, y, z), r0, r1, long, segs=16, rot=along)
        for y, r in ((-3.7, 1.02), (-2.4, 1.05), (-1.2, 1.02)):
            b.torus_ring("brass", (x, y, z), r, 0.10, segs=18, tube_segs=5, rot=(math.pi * 0.5, 0.0, 0.0))
        for dy in (-3.3, -2.6, -1.9):
            b.cyl("iron", (x + side * 0.85, dy, z + 0.2), 0.15, 0.13, 1.1, segs=8, rot=(0.0, side * 0.5, 0.0))
        b.box("lamp_glow", (x, -3.0, z + 0.99), (0.34, 0.9, 0.10))
        _airship_propeller(b, (x, -4.75, z), 2.15, 4, -1.0)
        for y in (-3.2, -1.6):
            b.beam("brass", (side * 2.2, y, -7.9), (x, y, z), 0.24)
            b.beam("iron", (side * 2.2, y, -9.1), (x, y, z - 0.6), 0.14)
            b.beam("iron", (x, y, z + 0.8), _airship_skin(-math.pi * 0.5 + side * 0.72, y / AIRSHIP_HALF_LENGTH, -0.1), 0.11)
    b.cyl("iron", (0.0, -8.6, -8.55), 0.20, 0.34, 1.4, segs=10, rot=(-math.pi * 0.5, 0.0, 0.0))
    _airship_propeller(b, (0.0, -8.7, -8.55), 1.55, 3, -1.0)


def _airship_rigging(b):
    for side in (-1.0, 1.0):
        under = -math.pi * 0.5 + side * 0.62
        belly = [_airship_skin(under, t, 0.10) for t in (-0.50, -0.34, -0.18, -0.02, 0.14, 0.30, 0.46, 0.60)]
        _chain(b, "copper", belly, 0.20)
        anchors = [(side * 2.15, y, AIRSHIP_DECK + 0.1) for y in (-6.6, -3.9, -1.3, 1.3, 3.9, 6.6, 8.2)]
        for k, foot in enumerate(anchors):
            b.beam("iron", foot, belly[k], 0.09)
            b.beam("iron", foot, belly[k + 1], 0.06)
            b.box("brass", foot, (0.24, 0.24, 0.24))
        low = -math.pi * 0.5 + side * 0.22
        for y in (-5.4, -1.8, 1.8, 5.4):
            b.beam("brass", (side * 1.3, y, -6.6), _airship_skin(low, y / AIRSHIP_HALF_LENGTH, -0.1), 0.18)


def build_airship():
    b = Builder("airship")
    _airship_envelope(b)
    _airship_fins(b)
    _airship_gondola(b)
    _airship_engines(b)
    _airship_rigging(b)
    b.export("prop_airship.glb")


# ==============================================================================
# 9. STEAM-CLIPPER HARBOR SHIP (Hafenviertel & Canal — curved lofted hull)
# ==============================================================================
def build_ship():
    b = Builder("ship")
    # Lofted curved ship hull along Y (-17..+21)
    sections = [
        (-17.0, 2.2, 0.4, 3.8),
        (-13.0, 3.5, -1.2, 3.4),
        (-6.0, 4.2, -1.5, 2.9),
        (4.0, 4.2, -1.5, 2.9),
        (13.0, 3.2, -1.2, 3.2),
        (19.0, 1.1, -0.4, 3.8),
        (22.5, 0.1, 1.0, 4.2),
    ]
    bm = b._bm("planks_dark")
    rings = []
    for y, hw, zbot, ztop in sections:
        pts = [
            (0.0, y, zbot),
            (hw * 0.72, y, zbot + 0.55),
            (hw, y, (zbot + ztop) * 0.55),
            (hw * 0.96, y, ztop),
            (-hw * 0.96, y, ztop),
            (-hw, y, (zbot + ztop) * 0.55),
            (-hw * 0.72, y, zbot + 0.55),
        ]
        rings.append([bm.verts.new(p) for p in pts])
    n = len(rings[0])
    for r0, r1 in zip(rings[:-1], rings[1:]):
        for k in range(n):
            kn = (k + 1) % n
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            f.smooth = (k != 3)
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])

    # Brass rub-rails, stern castle with warm glowing cabin windows, and bowsprit
    b.box("planks_dark", (0.0, -12.5, 4.8), (6.2, 7.6, 2.8), bevel=0.18)
    b.box("brass", (0.0, -12.5, 6.25), (6.5, 7.9, 0.35))
    for wx in (-2.0, 0.0, 2.0):
        b.box("lamp_glow", (wx, -16.38, 4.8), (1.1, 0.2, 1.3))
    b.beam("timber", (0.0, 19.5, 3.6), (0.0, 29.0, 6.8), 0.36, 0.36)

    # Brass steam boiler house & tall iron funnel
    b.box("brass", (0.0, 1.5, 4.3), (3.4, 4.8, 2.8), bevel=0.15)
    b.cyl("iron", (0.0, 1.5, 5.5), 0.85, 0.78, 8.2, segs=14)
    b.torus_ring("brass", (0.0, 1.5, 11.8), 0.88, 0.14, segs=14, tube_segs=6)

    # Three tapered masts with curved billowing canvas sails, yards & rigging stays
    for my, mh, sw in ((-7.0, 20.0, 6.4), (5.5, 24.0, 7.6), (14.0, 18.0, 5.4)):
        b.cyl("timber", (0.0, my, 2.8), 0.36, 0.16, mh, segs=10)
        for sz_ratio, w_fac in ((0.42, 1.0), (0.72, 0.78)):
            zy = 2.8 + mh * sz_ratio
            hw = sw * 0.5 * w_fac
            b.beam("timber", (-hw - 0.5, my + 0.3, zy), (hw + 0.5, my + 0.3, zy), 0.20, 0.20)
            sh = mh * 0.24
            b.quad_sheet("fabric_cream", (-hw, my + 0.45, zy), (hw, my + 0.45, zy),
                         (hw * 0.92, my + 1.25, zy - sh), (-hw * 0.92, my + 1.25, zy - sh))
        # Shroud rigging stays
        for sx in (-1, 1):
            b.beam("iron", (sx * 3.6, my - 0.5, 3.0), (0.0, my, 2.8 + mh * 0.85), 0.08, 0.08)
    b.export("prop_ship.glb")


# ==============================================================================
# 10. HERO STATUE COLOSSUS (Innenstadt & Atoxic — sculpted pedestal & figure)
# ==============================================================================
def build_statue_colossus():
    b = Builder("statue_colossus")
    # Grand stepped marble & brass imperial pedestal
    b.box("ashlar_dark", (0, 0, 1.2), (9.2, 9.2, 2.6), bevel=0.25)
    b.box("ashlar", (0, 0, 5.2), (7.0, 7.0, 5.8), bevel=0.22)
    b.box("brass", (0, 0, 8.3), (7.6, 7.6, 0.6), bevel=0.1)
    b.box("ashlar_dark", (0, 0, 10.2), (5.4, 5.4, 3.4), bevel=0.18)
    for k in range(4):
        a = k * math.pi * 0.5
        b.box("brass", (math.cos(a) * 3.55, math.sin(a) * 3.55, 5.2), (2.6, 0.22, 3.2), rot=(0, 0, a + math.pi * 0.5))

    # Sculpted bronze/brass heroic figure (z = 11.9..27.5)
    b.cyl("brass", (-0.95, 0.2, 11.9), 0.68, 0.56, 5.4, segs=12)
    b.cyl("brass", (0.95, -0.2, 11.9), 0.68, 0.56, 5.4, segs=12)
    b.cyl("brass", (0.0, 0.0, 17.0), 1.65, 1.95, 5.4, segs=14)
    # Armored pauldrons & head/crown
    b.dome("brass", (-2.1, 0.0, 21.8), 1.05, 1.15, segs=12, rings=5)
    b.dome("brass", (2.1, 0.0, 21.8), 1.05, 1.15, segs=12, rings=5)
    b.dome("brass", (0.0, 0.0, 23.8), 1.05, 1.35, segs=14, rings=6)
    b.dome("brass", (0.0, 0.0, 23.8), 1.05, -0.95, segs=14, rings=4)
    # Raised staff/lantern arm + dramatic draped crimson cloak
    b.beam("brass", (1.9, 0.0, 21.6), (3.4, 1.2, 24.4), 0.72, 0.72)
    b.cyl("brass", (3.5, 1.4, 12.2), 0.22, 0.18, 17.5, segs=10)
    b.dome("lamp_glow", (3.5, 1.4, 30.2), 0.75, 1.15, segs=12, rings=5)
    b.beam("brass", (-1.9, 0.0, 21.6), (-2.6, 0.8, 18.2), 0.70, 0.70)
    b.quad_sheet("fabric_red", (-1.8, -1.2, 22.2), (1.8, -1.2, 22.2), (2.9, -2.8, 12.4), (-2.9, -2.8, 12.4))
    b.export("prop_statue_colossus.glb")


def main():
    build_clocktower_imperial()
    build_reactor_cathedral()
    build_aether_observatory()
    build_blast_furnace_titan()
    build_lighthouse_harbor()
    build_viaduct_arch_gate()
    build_grand_wind_mill()
    build_airship()
    build_ship()
    build_statue_colossus()
    print("All 10 Blender hero assets exported cleanly.")


if __name__ == "__main__":
    main()

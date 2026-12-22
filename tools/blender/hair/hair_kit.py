import math
import os
import sys

import bpy
import bmesh
from mathutils import Vector

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, new_scene, save_and_export

SKULL_C = (0.0, 0.123, -0.016)
SKULL_R = (0.083, 0.096, 0.104)


def smoothstep(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / (e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


def catmull_rom(pts, t):
    n = len(pts) - 1
    if n <= 0:
        return Vector(pts[0])
    s = max(0.0, min(1.0, t)) * n
    i = min(int(s), n - 1)
    u = s - i
    p0 = Vector(pts[max(0, i - 1)])
    p1 = Vector(pts[i])
    p2 = Vector(pts[i + 1])
    p3 = Vector(pts[min(n, i + 2)])
    u2 = u * u
    u3 = u2 * u
    return 0.5 * (
        (2.0 * p1)
        + (-p0 + p2) * u
        + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * u2
        + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * u3
    )


def skull_point_normal(az, el, lift=0.008, max_y=None):
    ca, sa = math.cos(az), math.sin(az)
    ce, se = math.cos(el), math.sin(el)
    nx = sa * ce
    ny = se
    nz = ca * ce
    # Slightly narrower temples, fuller back occiput
    rx = SKULL_R[0] * (1.0 - 0.05 * max(0.0, nz))
    ry = SKULL_R[1]
    rz = SKULL_R[2] * (1.0 + 0.04 * max(0.0, -nz))
    px = SKULL_C[0] + rx * nx
    py = SKULL_C[1] + ry * ny
    pz = SKULL_C[2] + rz * nz
    n = Vector((nx / rx, ny / ry, nz / rz)).normalized()
    p = Vector((px, py, pz)) + n * lift
    if max_y is not None and p.y > max_y:
        p.y = max_y
    return p, n


def jaw_point_normal(az, y, lift=0.005):
    # Fits the lower face/jawline/chin from sideburns (az=+-1.25, y=0.07) to chin (az=0, y=-0.014)
    t_chin = smoothstep(0.085, -0.015, y)
    rx = 0.076 - 0.028 * t_chin
    rz = 0.095 - 0.010 * t_chin
    z_off = -0.005 + 0.012 * t_chin
    # Jaw angularity around az ~ 0.65
    sq = 1.0 + 0.06 * math.exp(-((abs(az) - 0.65) / 0.35) ** 2) * (1.0 - 0.4 * t_chin)
    sa, ca = math.sin(az), math.cos(az)
    px = rx * sq * sa
    pz = z_off + rz * ca
    n = Vector((sa / max(rx, 1e-3), -0.18 * t_chin, ca / max(rz, 1e-3))).normalized()
    return Vector((px, y, pz)) + n * lift, n


def hair_lock(ctrl_pts, width_fn, thick_fn, normal_hint=None, v_segs=14, ridge=0.52, twist=0.0, cap_scale=0.06):
    """Builds a sculpted stylized hair lock: diamond/chevron cross-section tapering to sharp layered tips."""
    bm = bmesh.new()
    pts = [catmull_rom(ctrl_pts, k / v_segs) for k in range(v_segs + 1)]
    rings = []
    # 6-point crested ribbon profile around the lock: sharp outer ridge, flat/curved inner underside, tapered edges
    prof = [
        (0.0, 1.0),
        (0.55, ridge),
        (1.0, -0.08),
        (0.45, -0.62),
        (-0.45, -0.62),
        (-1.0, -0.08),
        (-0.55, ridge),
    ]
    n_prof = len(prof)
    prev_out = None
    for i in range(v_segs + 1):
        t = i / v_segs
        p = pts[i]
        if i == 0:
            tan = (pts[1] - pts[0]).normalized()
        elif i == v_segs:
            tan = (pts[-1] - pts[-2]).normalized()
        else:
            tan = (pts[i + 1] - pts[i - 1]).normalized()
        if normal_hint is not None:
            out_dir = Vector(normal_hint(t, p))
        else:
            out_dir = (p - Vector(SKULL_C))
            if out_dir.length < 1e-5:
                out_dir = Vector((0.0, 0.0, 1.0))
        out_dir = out_dir - tan * out_dir.dot(tan)
        if out_dir.length < 1e-5:
            out_dir = prev_out if prev_out is not None else Vector((0.0, 1.0, 0.0))
            out_dir = out_dir - tan * out_dir.dot(tan)
        out_dir.normalize()
        prev_out = out_dir
        side_dir = tan.cross(out_dir).normalized()
        if abs(twist) > 1e-4:
            ang = twist * t
            c, s = math.cos(ang), math.sin(ang)
            side_dir, out_dir = (side_dir * c + out_dir * s), (-side_dir * s + out_dir * c)
        w = max(0.0004, width_fn(t))
        h = max(0.0003, thick_fn(t))
        ring = []
        for sx, sy in prof:
            v = bm.verts.new(p + side_dir * (sx * w) + out_dir * (sy * h))
            ring.append(v)
        rings.append(ring)

    # Tip caps (closed tapered ends)
    root_tip = bm.verts.new(pts[0] - (pts[1] - pts[0]).normalized() * (width_fn(0.0) * cap_scale))
    end_tip = bm.verts.new(pts[-1] + (pts[-1] - pts[-2]).normalized() * (width_fn(1.0) * cap_scale + 0.004))

    for k in range(n_prof):
        kn = (k + 1) % n_prof
        bm.faces.new((root_tip, rings[0][kn], rings[0][k]))
        bm.faces.new((end_tip, rings[-1][k], rings[-1][kn]))

    for i in range(v_segs):
        r0, r1 = rings[i], rings[i + 1]
        for k in range(n_prof):
            kn = (k + 1) % n_prof
            bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def skull_lock(az_el_pts, lift_fn, width_fn, thick_fn, v_segs=14, ridge=0.52, max_y=None):
    ctrl = []
    n = max(1, len(az_el_pts) - 1)
    for k, (az, el) in enumerate(az_el_pts):
        t = k / n
        p, _ = skull_point_normal(az, el, lift_fn(t), max_y=max_y)
        ctrl.append(p)

    def nh(t, p):
        d = p - Vector(SKULL_C)
        return d if d.length > 1e-5 else Vector((0.0, 1.0, 0.0))

    return hair_lock(ctrl, width_fn, thick_fn, normal_hint=nh, v_segs=v_segs, ridge=ridge)


def scalp_cap(u_segs=28, v_segs=14, lift=0.0075, hairline_el=0.42, nape_el=-0.52, ear_clear=True, max_y=None):
    """Watertight contoured under-scalp hair base hugging the skull so pale scalp never pokes through."""
    bm = bmesh.new()
    rings = []
    for iv in range(1, v_segs + 1):
        tv = iv / v_segs
        ring = []
        for iu in range(u_segs):
            az = 2.0 * math.pi * iu / u_segs
            ca = math.cos(az)
            sa = math.sin(az)
            # Front hairline high over forehead, dipping slightly at temples, low at back nape
            front_w = smoothstep(-0.25, 0.65, ca)
            base_el = nape_el + (hairline_el - nape_el) * front_w
            # Widow's peak / temple dip
            temple = math.exp(-((abs(az) - 0.95) / 0.34) ** 2)
            base_el -= 0.16 * temple
            # Ear clearing around az ~ +-1.62
            if ear_clear:
                ear = math.exp(-((abs(az) - 1.62) / 0.28) ** 2)
                base_el += 0.30 * ear
            el = math.pi * 0.495 - (math.pi * 0.495 - base_el) * tv
            # Taper thickness slightly near edge so cap blends seamlessly into skin
            edge_fade = 1.0 - 0.55 * smoothstep(0.78, 1.0, tv)
            p, _ = skull_point_normal(az, el, lift * edge_fade, max_y=max_y)
            ring.append(bm.verts.new(p))
        rings.append(ring)

    top_p, _ = skull_point_normal(0.0, math.pi * 0.5, lift, max_y=max_y)
    top_v = bm.verts.new(top_p)
    # Bottom inner closing cap so shell is watertight
    bot_c = Vector((0.0, SKULL_C[1] - 0.015, SKULL_C[2] - 0.01))
    bot_v = bm.verts.new(bot_c)

    for iu in range(u_segs):
        iun = (iu + 1) % u_segs
        bm.faces.new((top_v, rings[0][iun], rings[0][iu]))
        bm.faces.new((bot_v, rings[-1][iu], rings[-1][iun]))
    for iv in range(len(rings) - 1):
        r0, r1 = rings[iv], rings[iv + 1]
        for iu in range(u_segs):
            iun = (iu + 1) % u_segs
            bm.faces.new((r0[iu], r0[iun], r1[iun], r1[iu]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return bm


def finish_hair(name, lods, build_fn):
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "hair")
    os.makedirs(out_dir, exist_ok=True)
    new_scene(len(lods))
    for lod in range(len(lods)):
        build_fn(lod)
    save_and_export(os.path.join(out_dir, f"{name}.blend"), os.path.join(out_dir, f"{name}.mmm"))

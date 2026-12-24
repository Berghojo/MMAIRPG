import json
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
SCALP_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "scalp.json")
SCALP_AZIMUTHS, SCALP_ELEVATIONS, SCALP_LOWEST = 33, 27, -0.95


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


def nominal_skull(az, el):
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
    return Vector((px, py, pz)), n


def scalp_table():
    if scalp_table.rows is None:
        with open(SCALP_FILE) as source:
            scalp_table.rows = json.load(source)
    return scalp_table.rows


scalp_table.rows = None


def scalp_offset(az, el):
    """How far the real scalp lies outside the nominal skull in this direction (measure_scalp.py)."""
    rows = scalp_table()
    az = abs((az + math.pi) % (2.0 * math.pi) - math.pi)
    x = az / math.pi * (SCALP_AZIMUTHS - 1)
    y = max(0.0, min(1.0, (el - SCALP_LOWEST) / (math.pi / 2 - SCALP_LOWEST))) * (SCALP_ELEVATIONS - 1)
    i, j = min(int(x), SCALP_AZIMUTHS - 2), min(int(y), SCALP_ELEVATIONS - 2)
    u, v = x - i, y - j
    return (rows[j][i] * (1 - u) + rows[j][i + 1] * u) * (1 - v) + (rows[j + 1][i] * (1 - u) + rows[j + 1][i + 1] * u) * v


def skull_point_normal(az, el, lift=0.002, max_y=None):
    """Point `lift` metres above the real scalp, and the normal of the skull there."""
    p, n = nominal_skull(az, el)
    p = p + (p - Vector(SKULL_C)).normalized() * scalp_offset(az, el) + n * lift
    if max_y is not None and p.y > max_y:
        p.y = max_y
    return p, n


def scalp_cap(u_segs, v_segs, lift, edge, max_y=None):
    """Watertight under-hair hugging the scalp down to `edge(azimuth)`, so pale skin never shows between the strips."""
    bm = bmesh.new()
    rings = []
    top_el = math.pi * 0.495
    for iv in range(1, v_segs + 1):
        tv = iv / v_segs
        ring = []
        for iu in range(u_segs):
            az = 2.0 * math.pi * iu / u_segs
            az -= 2.0 * math.pi if az > math.pi else 0.0
            el = top_el - (top_el - edge(az)) * tv
            ring.append(bm.verts.new(skull_point_normal(az, el, lift * (1.0 - 0.8 * smoothstep(0.80, 1.0, tv)), max_y=max_y)[0]))
        rings.append(ring)
    top_v = bm.verts.new(skull_point_normal(0.0, math.pi * 0.5, lift, max_y=max_y)[0])
    bot_v = bm.verts.new(Vector((0.0, SKULL_C[1] - 0.015, SKULL_C[2] - 0.01)))
    for iu in range(u_segs):
        iun = (iu + 1) % u_segs
        bm.faces.new((top_v, rings[0][iu], rings[0][iun]))
        bm.faces.new((bot_v, rings[-1][iun], rings[-1][iu]))
    for r0, r1 in zip(rings, rings[1:]):
        for iu in range(u_segs):
            iun = (iu + 1) % u_segs
            bm.faces.new((r0[iu], r1[iu], r1[iun], r0[iun]))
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

"""Town house fronts of the Innenstadt: three hand-modelled families that close the street side of a walkable house.

Concept: docs/concept/city_aetherhaven.png, panel "Innenstadt" and the title panorama: pale stone palaces of few, tall
storeys with arcaded ground floors, double-height arched windows full of lamp light, balconies, balustrades and domes.

    palace     round arches between giant pilasters, blue slate, brass ribs
    residence  cream plaster, engaged columns, windows under pediments, copper domes
    minster    pointed traceried windows between buttresses, stone spires

A front is stacked from pieces, each as wide as the house (2..7 bays of 3 m): `front_ground_<height>_<bays>` with the
house door in bay bays // 2, `side_ground_*` without a door, `front_nobile_<bays>` over two storeys, `front_mid_<bays>` and `front_attic_<bays>`.
`parapetrun_<bays>` crowns flat roofs, `crest_<bays>` dresses mansard roofs, `crown_*` are the roof towers.

Run: python -I tools/blender/houses/town_fronts.py [family ...]   (MM_PREVIEW=<dir> adds one Cycles render per family)
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

import fit_masonry  # noqa: E402
from mm_landmark import FRONT, UP, Landmark  # noqa: E402
from mathutils import Vector  # noqa: E402
from mmworld import ASSETS, TEX_DIR, kit  # noqa: E402
from mmworld.glb import write_glb  # noqa: E402
from mmworld.mesh import Mesh  # noqa: E402
from mmworld.textures import write_material_textures  # noqa: E402

BAY, WALL, UPPER, GROUND = kit.BAY, kit.WALL, kit.UPPER, kit.GROUND
NOBILE = 2 * UPPER
BAYS = (2, 3, 4, 5, 6, 7)
BACK = Vector((0.0, 1.0, 0.0))
GLASS_AT = 0.24
DOOR_WIDTH, DOOR_LEAF = 1.6, 2.35
ARCH_STEPS = 16
DRUM_ARCH_STEPS = 12
LAMP_LIT = "amber_window"
DARK_GLASS = "glass_lit"

FAMILIES = {
    "palace": {"wall": "ashlar", "trim": "ashlar", "metal": "brass", "roof": "slate", "arch": "round"},
    "residence": {"wall": "plaster_cream", "trim": "ashlar", "metal": "brass", "roof": "copper", "arch": "round"},
    "minster": {"wall": "ashlar", "trim": "ashlar", "metal": "brass", "roof": "slate", "arch": "pointed"},
}


def opening_curve(width, spring, shape):
    if shape == "flat":
        return [(-width / 2, spring), (width / 2, spring)]
    return Landmark.arch_curve(width, spring, shape == "pointed", ARCH_STEPS)


def apex_of(width, spring, shape):
    return max(z for _, z in opening_curve(width, spring, shape))


def side_faces(m, mat, points, y, outward):
    m.face(mat, [(x, y, z) for x, z in points], outward)


def pierced_wall(m, spec, cx, z0, z1, width, sill, spring, shape):
    """One bay of wall, 0.42 m thick, with an opening: outer face, inner face and the reveal between them."""
    half, ho = BAY / 2, width / 2
    curve = opening_curve(width, spring, shape)
    for mat, y, outward in ((spec["wall"], 0.0, FRONT), (spec["inner"], WALL, BACK)):
        for s in (-1, 1):
            side_faces(m, mat, [(cx + s * half, z0), (cx + s * ho, z0), (cx + s * ho, spring), (cx + s * half, spring)], y, outward)
            side_faces(m, mat, [(cx + s * half, spring), (cx + s * ho, spring), (cx + s * ho, z1), (cx + s * half, z1)], y, outward)
        for (ax, az), (bx, bz) in zip(curve, curve[1:]):
            side_faces(m, mat, [(cx + ax, az), (cx + bx, bz), (cx + bx, z1), (cx + ax, z1)], y, outward)
        if sill > z0:
            side_faces(m, mat, [(cx - ho, z0), (cx + ho, z0), (cx + ho, sill), (cx - ho, sill)], y, outward)
    outline = [(-ho, sill)] + [p for p in curve if p != (-ho, sill)]
    outline.append((ho, sill))
    middle = Vector((0.0, 0.0, 0.6 * spring + 0.4 * sill))
    for (ax, az), (bx, bz) in zip(outline, outline[1:] + outline[:1]):
        edge = Vector(((ax + bx) / 2, 0.0, (az + bz) / 2))
        m.face(spec["trim"], ((cx + ax, 0, az), (cx + bx, 0, bz), (cx + bx, WALL, bz), (cx + ax, WALL, az)), middle - edge)
    return curve


def glazing(m, cx, width, sill, spring, shape, glass):
    curve = opening_curve(width, spring, shape)
    pane = [(-width / 2, sill)] + curve + [(width / 2, sill)]
    pane = [p for i, p in enumerate(pane) if p != pane[i - 1]]
    side_faces(m, glass, [(cx + x, z) for x, z in pane], GLASS_AT, FRONT)
    if glass != DARK_GLASS:
        side_faces(m, glass, [(cx + x, z) for x, z in pane], GLASS_AT + 0.01, BACK)


def bar(m, mat, x0, x1, z0, z1, y0, y1):
    m.box(mat, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0))


def archivolt(m, mat, cx, width, spring, shape, band=0.17, reach=0.13):
    """Moulded ring around the head of an opening."""
    inner = opening_curve(width, spring, shape)
    outer = opening_curve(width + 2 * band, spring, shape)
    for (a, b), (c, e) in zip(zip(inner, inner[1:]), zip(outer, outer[1:])):
        m.face(mat, [(cx + x, -reach, z) for x, z in (a, b, e, c)], FRONT)
        m.face(mat, ((cx + c[0], -reach, c[1]), (cx + e[0], -reach, e[1]), (cx + e[0], 0, e[1]), (cx + c[0], 0, c[1])),
               (c[0] + e[0], 0, 0.2 + c[1] + e[1] - 2 * spring))
        m.face(mat, ((cx + a[0], -reach, a[1]), (cx + b[0], -reach, b[1]), (cx + b[0], 0, b[1]), (cx + a[0], 0, a[1])),
               (-a[0] - b[0], 0, 2 * spring - a[1] - b[1] - 0.2))


def keystone(m, mat, cx, z, height=0.42):
    m.face(mat, ((cx - 0.10, -0.24, z - 0.10), (cx + 0.10, -0.24, z - 0.10), (cx + 0.17, -0.24, z + height), (cx - 0.17, -0.24, z + height)), FRONT)
    for s in (-1, 1):
        m.face(mat, ((cx + s * 0.10, -0.24, z - 0.10), (cx + s * 0.17, -0.24, z + height), (cx + s * 0.17, 0, z + height), (cx + s * 0.10, 0, z - 0.10)), (s, 0, 0))
    m.face(mat, ((cx - 0.17, -0.24, z + height), (cx + 0.17, -0.24, z + height), (cx + 0.17, 0, z + height), (cx - 0.17, 0, z + height)), UP)
    m.face(mat, ((cx - 0.10, -0.24, z - 0.10), (cx + 0.10, -0.24, z - 0.10), (cx + 0.10, 0, z - 0.10), (cx - 0.10, 0, z - 0.10)), -UP)


def moulding(m, mat, width, z, profile):
    """Horizontal profile [(reach, dz), ...] drawn along the whole front, closed at both ends."""
    pts = [(-reach, z + dz) for reach, dz in profile]
    for (ya, za), (yb, zb) in zip(pts, pts[1:]):
        m.face(mat, ((0, ya, za), (width, ya, za), (width, yb, zb), (0, yb, zb)), (0, -(zb - za), yb - ya))
    for x, out in ((0.0, (-1, 0, 0)), (width, (1, 0, 0))):
        m.face(mat, [(x, 0, z + profile[0][1])] + [(x, y, zz) for y, zz in pts] + [(x, 0, z + profile[-1][1])], out)


def dentils(m, mat, width, z, reach, spacing=0.5, size=0.2, height=0.2):
    count = max(1, round(width / spacing))
    for k in range(count):
        x = (k + 0.5) * width / count
        y0, y1, z0, z1, hx = -reach, 0.0, z, z + height, size / 2
        m.face(mat, ((x - hx, y0, z0), (x + hx, y0, z0), (x + hx, y0, z1), (x - hx, y0, z1)), FRONT)
        m.face(mat, ((x - hx, y0, z0), (x + hx, y0, z0), (x + hx, y1, z0), (x - hx, y1, z0)), -UP)
        for s in (-1, 1):
            m.face(mat, ((x + s * hx, y0, z0), (x + s * hx, y1, z0), (x + s * hx, y1, z1), (x + s * hx, y0, z1)), (s, 0, 0))


def balusters(m, mat, x0, x1, y, z, count, height=0.72, girth=0.075):
    for k in range(count):
        x = x0 + (x1 - x0) * (k + 0.5) / count
        m.loft(mat, (x, y, z), [(girth * 0.7, 0.0), (girth * 1.35, height * 0.3), (girth * 0.6, height * 0.75), (girth, height)], 6, smooth=True, cap=False)


def rail(m, spec, x0, x1, y, z, per_metre=3.0):
    bar(m, spec["trim"], x0, x1, z, z + 0.14, y - 0.13, y + 0.13)
    balusters(m, spec["trim"], x0, x1, y, z + 0.14, max(2, round((x1 - x0) * per_metre)))
    bar(m, spec["trim"], x0, x1, z + 0.86, z + 1.02, y - 0.16, y + 0.16)


def balcony(m, spec, x0, x1, z, reach=0.95):
    """Stone balcony on scrolled brackets with a turned balustrade between square posts."""
    trim = spec["trim"]
    bar(m, trim, x0, x1, z - 0.2, z, -reach, 0.0)
    bar(m, trim, x0 + 0.06, x1 - 0.06, z - 0.32, z - 0.2, -reach + 0.1, 0.0)
    brackets = max(2, round((x1 - x0) / 1.5) + 1)
    for k in range(brackets):
        x = x0 + 0.22 + (x1 - x0 - 0.44) * k / (brackets - 1)
        profile = [(0.0, z - 1.0), (-0.16, z - 0.92), (-0.24, z - 0.66), (-reach + 0.18, z - 0.42), (-reach + 0.16, z - 0.32), (0.0, z - 0.32)]
        for s in (-1, 1):
            m.face(trim, [(x + s * 0.11, y, zz) for y, zz in profile], (s, 0, 0))
        for (ya, za), (yb, zb) in zip(profile, profile[1:-1]):
            m.face(trim, ((x - 0.11, ya, za), (x + 0.11, ya, za), (x + 0.11, yb, zb), (x - 0.11, yb, zb)), (0, -1, -1))
    y = -reach + 0.16
    rail(m, spec, x0 + 0.1, x1 - 0.1, y, z)
    for x in (x0 + 0.14, x1 - 0.14):
        bar(m, trim, x - 0.14, x + 0.14, z, z + 1.12, y - 0.14, y + 0.14)
        m.loft(spec["metal"], (x, y, z + 1.12), [(0.06, 0.0), (0.13, 0.14), (0.0, 0.34)], 6)
        bar(m, trim, x - 0.07, x + 0.07, z + 0.1, z + 0.98, y + 0.14, 0.0)


def giant_pilaster(m, spec, x, z0, z1, width=0.5):
    trim = spec["trim"]
    bar(m, trim, x - width / 2 - 0.07, x + width / 2 + 0.07, z0, z0 + 0.42, -0.3, 0.0)
    bar(m, trim, x - width / 2, x + width / 2, z0 + 0.42, z1 - 0.62, -0.2, 0.0)
    for s in (-1, 1):
        bar(m, trim, x + s * width * 0.28 - 0.06, x + s * width * 0.28 + 0.06, z0 + 0.6, z1 - 0.8, -0.25, -0.2)
    bar(m, trim, x - width / 2 - 0.04, x + width / 2 + 0.04, z1 - 0.62, z1 - 0.52, -0.26, 0.0)
    m.rect_loft(trim, (x, 0.0), [(width / 2, 0.2, z1 - 0.52), (width / 2 + 0.05, 0.24, z1 - 0.36), (width / 2 + 0.14, 0.34, z1 - 0.12), (width / 2 + 0.14, 0.34, z1)])
    for s in (-1, 1):
        m.loft(spec["metal"], (x + s * width * 0.42, -0.3, z1 - 0.34), [(0.0, 0.0), (0.09, 0.07), (0.09, 0.13), (0.0, 0.2)], 6)


def giant_column(m, spec, x, z0, z1, radius=0.27):
    trim = spec["trim"]
    bar(m, trim, x - 0.42, x + 0.42, z0, z0 + 0.5, -0.52, 0.0)
    shaft = z1 - z0 - 1.15
    m.loft(trim, (x, -0.16, z0 + 0.5), [(radius * 1.35, 0.0), (radius * 1.35, 0.12), (radius, 0.24), (radius * 1.02, shaft * 0.35), (radius * 0.86, shaft)], 10, smooth=True, cap=False)
    m.loft(spec["metal"], (x, -0.16, z0 + 0.5 + shaft), [(radius * 0.96, 0.0), (radius * 0.96, 0.07)], 20, cap=False)
    m.loft(trim, (x, -0.16, z0 + 0.57 + shaft), [(radius * 0.88, 0.0), (radius * 1.15, 0.26), (radius * 1.55, 0.42)], 20)
    bar(m, trim, x - 0.42, x + 0.42, z1 - 0.18, z1, -0.56, 0.0)


def buttress(m, spec, x, z0, z1, pinnacle=None):
    trim = spec["trim"]
    height = z1 - z0
    for reach, a, b in ((0.5, 0.0, 0.45), (0.38, 0.45, 0.8), (0.26, 0.8, 1.0)):
        bar(m, trim, x - 0.24, x + 0.24, z0 + height * a, z0 + height * b, -reach, 0.0)
        top = z0 + height * b
        if b < 1.0:
            m.face(trim, ((x - 0.28, -reach - 0.05, top - 0.02), (x + 0.28, -reach - 0.05, top - 0.02), (x + 0.28, -reach + 0.14, top + 0.26), (x - 0.28, -reach + 0.14, top + 0.26)), (0, -1, 1))
            for s in (-1, 1):
                m.face(trim, ((x + s * 0.28, -reach - 0.05, top - 0.02), (x + s * 0.28, -reach + 0.14, top + 0.26), (x + s * 0.28, 0, top + 0.26), (x + s * 0.28, 0, top - 0.02)), (s, 0, 0))
    if pinnacle:
        m.pinnacle(x, -0.24, pinnacle, 0.42, 2.1, trim, spec["metal"])


def pediment(m, spec, cx, z, half, curved):
    trim = spec["trim"]
    bar(m, trim, cx - half, cx + half, z, z + 0.14, -0.3, 0.0)
    rise = 0.44
    steps = 16 if curved else 2
    pts = []
    for k in range(steps + 1):
        t = -1.0 + 2.0 * k / steps
        pts.append((cx + half * t, z + 0.14 + rise * (math.sqrt(1 - t * t) if curved else 1 - abs(t))))
    m.face(trim, [(x, -0.14, zz) for x, zz in pts], FRONT)
    for (ax, az), (bx, bz) in zip(pts, pts[1:]):
        m.beam(trim, (ax, -0.17, az), (bx, -0.17, bz), 0.34, 0.13)
    m.loft(spec["metal"], (cx, -0.2, z + 0.24), [(0.0, 0.0), (0.12, 0.12), (0.0, 0.24)], 6)


def cross_bars(m, mat, cx, width, sill, spring, top, transoms, lights=2, thick=0.07):
    for k in range(1, lights):
        x = cx - width / 2 + width * k / lights
        bar(m, mat, x - thick / 2, x + thick / 2, sill, top, GLASS_AT - 0.1, GLASS_AT - 0.01)
    for z in transoms:
        bar(m, mat, cx - width / 2, cx + width / 2, z - thick / 2, z + thick / 2, GLASS_AT - 0.1, GLASS_AT - 0.01)


def gothic_tracery(m, spec, cx, width, sill, spring):
    trim = spec["trim"]
    quarter = width / 4
    apex = apex_of(width, spring, "pointed")
    bar(m, trim, cx - 0.06, cx + 0.06, sill, spring + 0.1, GLASS_AT - 0.17, GLASS_AT - 0.01)
    for s in (-1, 1):
        lancet = Landmark.arch_curve(width / 2 - 0.06, spring - 0.42, True, 4)
        for (ax, az), (bx, bz) in zip(lancet, lancet[1:]):
            m.beam(trim, (cx + s * quarter + ax, GLASS_AT - 0.09, az), (cx + s * quarter + bx, GLASS_AT - 0.09, bz), 0.15, 0.09)
    ring, centre = width * 0.19, spring + (apex - spring) * 0.42
    for k in range(8):
        a, b = 2 * math.pi * k / 8, 2 * math.pi * (k + 1) / 8
        m.beam(trim, (cx + ring * math.cos(a), GLASS_AT - 0.09, centre + ring * math.sin(a)), (cx + ring * math.cos(b), GLASS_AT - 0.09, centre + ring * math.sin(b)), 0.15, 0.08)
    for z in (sill + (spring - sill) * 0.36, sill + (spring - sill) * 0.68):
        bar(m, spec["metal"], cx - width / 2, cx + width / 2, z - 0.03, z + 0.03, GLASS_AT - 0.08, GLASS_AT - 0.01)


def wall_lantern(m, spec, x, z):
    m.beam("iron", (x, 0, z + 0.42), (x, -0.36, z + 0.42), 0.05, 0.05)
    m.loft("lamp_glow", (x, -0.36, z), [(0.08, 0.0), (0.13, 0.3)], 6)
    m.loft("iron", (x, -0.36, z + 0.3), [(0.17, 0.0), (0.05, 0.16), (0.0, 0.24)], 6)
    m.loft(spec["metal"], (x, -0.36, z - 0.1), [(0.0, 0.0), (0.1, 0.1)], 6)


def rustication(m, spec, x, z0, z1, half):
    """Boxed courses on a pier: deep shadow joints like the dressed stone of a palace base."""
    courses = max(2, round((z1 - z0) / 0.5))
    step = (z1 - z0) / courses
    for k in range(courses):
        bar(m, spec["ground"], x - half, x + half, z0 + k * step + 0.035, z0 + (k + 1) * step - 0.035, -0.14, 0.0)


def ground_front(spec, bays, height, door=True):
    """Arcaded ground floor: lit shop arches and, on the street side, the house door in the middle bay."""
    m = Landmark("ground")
    width = bays * BAY
    door_bay = bays // 2 if door else -1
    base = dict(spec, wall=spec["ground"])
    tall = height >= GROUND - 0.1
    arch = "pointed" if spec["arch"] == "pointed" else "round"
    for k in range(bays):
        cx = (k + 0.5) * BAY
        if k == door_bay:
            shape, spring = (arch, DOOR_LEAF) if tall and arch == "round" else ("flat", 2.85 if tall else 2.72)
            curve = pierced_wall(m, base, cx, 0.0, height, DOOR_WIDTH, 0.0, spring, shape)
            bar(m, "timber", cx - DOOR_WIDTH / 2, cx + DOOR_WIDTH / 2, DOOR_LEAF, DOOR_LEAF + 0.1, 0.16, 0.3)
            fan = [(-DOOR_WIDTH / 2, DOOR_LEAF + 0.1)] + [p for p in curve if p[1] > DOOR_LEAF + 0.1] + [(DOOR_WIDTH / 2, DOOR_LEAF + 0.1)]
            side_faces(m, LAMP_LIT, [(cx + x, z) for x, z in fan], GLASS_AT, FRONT)
            side_faces(m, LAMP_LIT, [(cx + x, z) for x, z in fan], GLASS_AT + 0.01, BACK)
            bar(m, spec["trim"], cx - DOOR_WIDTH / 2, cx + DOOR_WIDTH / 2, 0.0, kit.THRESHOLD_HEIGHT, -0.1, WALL)
            if shape == "round":
                archivolt(m, spec["trim"], cx, DOOR_WIDTH, spring, shape)
                keystone(m, spec["metal"], cx, spring + DOOR_WIDTH / 2)
            else:
                bar(m, spec["trim"], cx - 1.0, cx + 1.0, spring, spring + 0.16, -0.2, 0.0)
            for s in (-1, 1):
                bar(m, spec["trim"], cx + s * 0.92 - 0.12, cx + s * 0.92 + 0.12, 0.0, spring, -0.16, 0.0)
                wall_lantern(m, spec, cx + s * 1.27, 1.9)
            continue
        opening = 1.9
        spring = (2.05 if arch == "round" else 1.55) if tall else (1.55 if arch == "round" else 1.05)
        pierced_wall(m, base, cx, 0.0, height, opening, 0.62, spring, arch)
        glazing(m, cx, opening, 0.62, spring, arch, LAMP_LIT if (k + door_bay) % 3 else DARK_GLASS)
        top = apex_of(opening, spring, arch)
        cross_bars(m, "timber", cx, opening, 0.62, spring, top - 0.12, (spring,), lights=3)
        archivolt(m, spec["trim"], cx, opening, spring, arch)
        keystone(m, spec["trim"], cx, top)
        bar(m, spec["trim"], cx - opening / 2 - 0.1, cx + opening / 2 + 0.1, 0.48, 0.62, -0.2, 0.0)
        bar(m, spec["ground"], cx - opening / 2 + 0.12, cx + opening / 2 - 0.12, 0.1, 0.42, -0.07, 0.0)
    pier_top = height - 0.62
    for k in range(bays + 1):
        if k == 0 or k == bays:
            rustication(m, base, 0.23 if k == 0 else width - 0.23, 0.36, pier_top, 0.22)
        else:
            rustication(m, base, k * BAY, 0.36, pier_top, 0.36)
    plinths = ((0.0, door_bay * BAY + 0.42), (door_bay * BAY + BAY - 0.42, width)) if door else ((0.0, width),)
    for x0, x1 in plinths:
        bar(m, spec["ground"], x0, x1, 0.0, 0.36, -0.2, 0.0)
    moulding(m, spec["trim"], width, height - 0.5, [(0.0, 0.0), (0.14, 0.06), (0.14, 0.24), (0.34, 0.36), (0.34, 0.5), (0.0, 0.5)])
    return m


def nobile_front(spec, bays):
    """Main floor over two storeys: tall lit windows between giant orders, a balcony in front of the middle."""
    m = Landmark("nobile")
    width = bays * BAY
    family = spec["family"]
    order_top = NOBILE - 1.0
    middle = bays // 2
    for k in range(bays):
        cx = (k + 0.5) * BAY
        lit = LAMP_LIT if (2 * k + bays) % 5 != 1 else DARK_GLASS
        if family == "minster":
            opening, sill, spring = 1.56, 1.0, 3.95
            pierced_wall(m, spec, cx, 0.0, NOBILE, opening, sill, spring, "pointed")
            glazing(m, cx, opening, sill, spring, "pointed", lit)
            gothic_tracery(m, spec, cx, opening, sill, spring)
            archivolt(m, spec["trim"], cx, opening, spring, "pointed", 0.16, 0.16)
            keystone(m, spec["metal"], cx, apex_of(opening, spring, "pointed") + 0.02, 0.3)
        elif family == "residence":
            opening, sill, spring = 1.36, 0.95, 3.9
            pierced_wall(m, spec, cx, 0.0, NOBILE, opening, sill, spring, "flat")
            glazing(m, cx, opening, sill, spring, "flat", lit)
            cross_bars(m, spec["metal"], cx, opening, sill, spring, spring, (1.95, 2.95))
            for s in (-1, 1):
                bar(m, spec["trim"], cx + s * 0.77 - 0.09, cx + s * 0.77 + 0.09, sill, spring, -0.12, 0.0)
            bar(m, spec["trim"], cx - 0.86, cx + 0.86, spring, spring + 0.22, -0.16, 0.0)
            pediment(m, spec, cx, spring + 0.22, 0.98, curved=(k + middle) % 2 == 0)
        else:
            opening, sill, spring = 1.56, 0.95, 4.15
            pierced_wall(m, spec, cx, 0.0, NOBILE, opening, sill, spring, "round")
            glazing(m, cx, opening, sill, spring, "round", lit)
            cross_bars(m, spec["metal"], cx, opening, sill, spring, spring + 0.7, (2.0, 3.05, spring))
            archivolt(m, spec["trim"], cx, opening, spring, "round", 0.2, 0.16)
            keystone(m, spec["trim"], cx, spring + opening / 2 + 0.02, 0.5)
            for s in (-1, 1):
                bar(m, spec["trim"], cx + s * (opening / 2 + 0.1) - 0.1, cx + s * (opening / 2 + 0.1) + 0.1, sill, spring, -0.1, 0.0)
                bar(m, spec["trim"], cx + s * (opening / 2 + 0.1) - 0.14, cx + s * (opening / 2 + 0.1) + 0.14, spring - 0.14, spring, -0.2, 0.0)
        bar(m, spec["trim"], cx - 0.98, cx + 0.98, sill - 0.14, sill, -0.24, 0.0)
        balusters(m, spec["trim"], cx - 0.8, cx + 0.8, -0.1, 0.12, 5, height=0.68)
    for k in range(bays + 1):
        x = min(max(k * BAY, 0.3), width - 0.3)
        {"palace": giant_pilaster, "residence": giant_column}.get(family, buttress)(m, spec, x, 0.0, order_top)
    span = 1 if bays <= 3 else 3 if bays % 2 else 2
    first = middle - span // 2
    if family != "minster":
        balcony(m, spec, first * BAY + 0.42, (first + span) * BAY - 0.42, 0.0)
    reach = 0.42 if family == "minster" else 0.6
    moulding(m, spec["trim"], width, order_top, [(0.0, 0.0), (reach * 0.55, 0.0), (reach * 0.55, 0.3), (reach * 0.62, 0.36), (reach * 0.62, 0.6), (reach, 0.78), (reach + 0.08, 1.0), (0.0, 1.0)])
    dentils(m, spec["trim"], width, order_top + 0.56, reach * 0.62 + 0.14)
    moulding(m, spec["metal"], width, order_top + 0.3, [(0.0, 0.0), (reach * 0.55 + 0.05, 0.0), (reach * 0.55 + 0.05, 0.06), (0.0, 0.06)])
    return m


def mid_front(spec, bays):
    m = Landmark("mid")
    width = bays * BAY
    shape = "pointed" if spec["arch"] == "pointed" else "flat"
    opening, sill = 1.16, 0.72
    spring = 1.6 if shape == "pointed" else 2.42
    for k in range(bays):
        cx = (k + 0.5) * BAY
        pierced_wall(m, spec, cx, 0.0, UPPER, opening, sill, spring, shape)
        glazing(m, cx, opening, sill, spring, shape, LAMP_LIT if (k * 2 + 1) % 5 < 2 else DARK_GLASS)
        top = apex_of(opening, spring, shape)
        cross_bars(m, spec["metal"], cx, opening, sill, spring, top - 0.05, (sill + 1.05,), thick=0.06)
        if shape == "pointed":
            archivolt(m, spec["trim"], cx, opening, spring, shape, 0.13, 0.12)
        else:
            for s in (-1, 1):
                bar(m, spec["trim"], cx + s * 0.66 - 0.08, cx + s * 0.66 + 0.08, sill, spring, -0.09, 0.0)
            bar(m, spec["trim"], cx - 0.82, cx + 0.82, spring, spring + 0.24, -0.18, 0.0)
        bar(m, spec["trim"], cx - 0.8, cx + 0.8, sill - 0.12, sill, -0.2, 0.0)
        bar(m, spec["trim"], cx - 0.55, cx + 0.55, 0.14, sill - 0.2, -0.06, 0.0)
    for k in range(bays + 1):
        x = min(max(k * BAY, 0.24), width - 0.24)
        bar(m, spec["trim"], x - 0.22, x + 0.22, 0.0, UPPER - 0.3, -0.12, 0.0)
    moulding(m, spec["trim"], width, UPPER - 0.3, [(0.0, 0.0), (0.16, 0.05), (0.16, 0.14), (0.28, 0.22), (0.28, 0.3), (0.0, 0.3)])
    return m


def attic_front(spec, bays):
    """Top storey under the main cornice: round or small pointed lights between panels, deep bracketed eaves."""
    m = Landmark("attic")
    width = bays * BAY
    family = spec["family"]
    for k in range(bays):
        cx = (k + 0.5) * BAY
        glass = LAMP_LIT if (k * 3 + bays) % 4 != 2 else DARK_GLASS
        if family == "minster":
            opening, sill, spring, shape = 1.1, 0.7, 1.35, "pointed"
        elif family == "residence":
            opening, sill, spring, shape = 1.1, 0.75, 1.95, "flat"
        else:
            opening, sill, spring, shape = 1.24, 0.7, 1.45, "round"
        pierced_wall(m, spec, cx, 0.0, UPPER, opening, sill, spring, shape)
        glazing(m, cx, opening, sill, spring, shape, glass)
        top = apex_of(opening, spring, shape)
        cross_bars(m, spec["metal"], cx, opening, sill, spring, top - 0.04, (spring if shape != "flat" else 1.45,), thick=0.06)
        if shape != "flat":
            archivolt(m, spec["trim"], cx, opening, spring, shape, 0.14, 0.12)
        else:
            bar(m, spec["trim"], cx - 0.7, cx + 0.7, spring, spring + 0.18, -0.14, 0.0)
        bar(m, spec["trim"], cx - opening / 2 - 0.18, cx + opening / 2 + 0.18, sill - 0.12, sill, -0.18, 0.0)
    for k in range(bays + 1):
        x = min(max(k * BAY, 0.26), width - 0.26)
        bar(m, spec["trim"], x - 0.25, x + 0.25, 0.0, UPPER - 0.78, -0.16, 0.0)
        bar(m, spec["trim"], x - 0.13, x + 0.13, 0.35, UPPER - 1.1, -0.21, -0.16)
    base = UPPER - 0.8
    moulding(m, spec["trim"], width, base, [(0.0, 0.0), (0.2, 0.05), (0.2, 0.4), (0.62, 0.52), (0.72, 0.8), (0.0, 0.8)])
    dentils(m, spec["trim"], width, base + 0.1, 0.5, spacing=0.75, size=0.22, height=0.42)
    moulding(m, spec["metal"], width, base + 0.6, [(0.0, 0.0), (0.74, 0.0), (0.74, 0.07), (0.0, 0.07)])
    return m


def parapet(spec, bays):
    m = Landmark("parapet")
    trim = spec["trim"]
    y = 0.18
    for k in range(bays):
        x0, x1 = k * BAY + 0.24, (k + 1) * BAY - 0.24
        rail(m, spec, x0, x1, y, 0.0, per_metre=2.6)
    for k in range(bays + 1):
        x = min(max(k * BAY, 0.24), bays * BAY - 0.24)
        bar(m, trim, x - 0.24, x + 0.24, 0.0, 1.14, y - 0.24, y + 0.24)
        bar(m, trim, x - 0.29, x + 0.29, 1.14, 1.24, y - 0.29, y + 0.29)
        if spec["family"] == "minster":
            m.pinnacle(x, y, 1.24, 0.34, 1.7, trim, spec["metal"])
        else:
            m.loft(trim, (x, y, 1.24), [(0.1, 0.0), (0.08, 0.12), (0.22, 0.34), (0.2, 0.46), (0.08, 0.56)], 8)
            m.loft(spec["metal"], (x, y, 1.8), [(0.1, 0.0), (0.12, 0.1), (0.0, 0.34)], 6)
    return m


def crest(spec, bays):
    """Dormers and cresting in front of a mansard: every bay gets a stone dormer, the break line an iron comb."""
    m = Landmark("crest")
    trim, roof = spec["trim"], spec["roof"]
    y0, y1 = -0.16, 0.95
    for k in range(bays):
        cx = (k + 0.5) * BAY
        half = 0.84
        for s in (-1, 1):
            m.face(trim, ((cx + s * half, y0, -0.1), (cx + s * half, y1, -0.1), (cx + s * half, y1, 2.2), (cx + s * half, y0, 2.2)), (s, 0, 0))
            bar(m, trim, cx + s * 0.7 - 0.14, cx + s * 0.7 + 0.14, -0.1, 2.2, y0 - 0.08, y0)
        curve = Landmark.arch_curve(1.1, 1.3, spec["arch"] == "pointed", DRUM_ARCH_STEPS)
        pane = [(-0.55, 0.42)] + curve + [(0.55, 0.42)]
        m.face(LAMP_LIT if (k + bays) % 3 else "slate", [(cx + x, y0 + 0.03, z) for x, z in pane], FRONT)
        for (ax, az), (bx, bz) in zip(curve, curve[1:]):
            m.face(trim, ((cx + ax, y0, az), (cx + bx, y0, bz), (cx + bx, y0, 2.2), (cx + ax, y0, 2.2)), FRONT)
        for s in (-1, 1):
            m.face(trim, ((cx + s * 0.55, y0, -0.1), (cx + s * half, y0, -0.1), (cx + s * half, y0, 2.2), (cx + s * 0.55, y0, 2.2)), FRONT)
        m.face(trim, ((cx - 0.55, y0, -0.1), (cx + 0.55, y0, -0.1), (cx + 0.55, y0, 0.42), (cx - 0.55, y0, 0.42)), FRONT)
        bar(m, spec["metal"], cx - 0.03, cx + 0.03, 0.42, 1.75, y0 - 0.03, y0 + 0.03)
        steps = 2 if spec["arch"] == "pointed" else 16
        rise = 1.0 if spec["arch"] == "pointed" else 0.5
        arc = []
        for j in range(steps + 1):
            t = -1.0 + 2.0 * j / steps
            arc.append((cx + 1.02 * t, 2.2 + rise * (1 - abs(t) if steps == 2 else math.sqrt(1 - t * t))))
        m.face(trim, [(x, y0 - 0.08, z) for x, z in arc], FRONT)
        for (ax, az), (bx, bz) in zip(arc, arc[1:]):
            m.beam(trim, (ax, y0 - 0.12, az), (bx, y0 - 0.12, bz), 0.24, 0.12)
            m.face(roof, ((ax, y0, az), (bx, y0, bz), (bx, y1 + 0.4, bz), (ax, y1 + 0.4, az)), (ax + bx - 2 * cx, 0, 1.0))
        m.loft(spec["metal"], (cx, y0 - 0.1, 2.2 + rise), [(0.05, 0.0), (0.1, 0.16), (0.0, 0.6)], 6)
    z, y = kit.MANSARD_BREAK + 0.06, kit.MANSARD_INSET
    width = bays * BAY
    m.beam("iron", (0, y, z + 0.08), (width, y, z + 0.08), 0.05, 0.06)
    m.beam("iron", (0, y, z + 0.42), (width, y, z + 0.42), 0.04, 0.04)
    for k in range(bays * 5):
        x = (k + 0.5) * 0.6
        m.face("iron", ((x - 0.05, y, z), (x + 0.05, y, z), (x + 0.02, y, z + 0.74), (x - 0.02, y, z + 0.74)), FRONT)
        m.face("iron", ((x - 0.05, y + 0.02, z), (x + 0.05, y + 0.02, z), (x + 0.02, y + 0.02, z + 0.74), (x - 0.02, y + 0.02, z + 0.74)), BACK)
    for k in range(bays + 1):
        x = min(max(k * BAY, 0.1), width - 0.1)
        m.loft(spec["metal"], (x, y, z), [(0.08, 0.0), (0.06, 0.6), (0.14, 0.76), (0.04, 0.9), (0.0, 1.4)], 6)
    return m


def lit_drum(m, spec, radius, z0, z1, sides, opening):
    """Polygonal drum with an arched lit window on every face and a column on every corner."""
    trim = spec["trim"]
    apothem = radius * math.cos(math.pi / sides)
    face = 2 * radius * math.sin(math.pi / sides)
    for k in range(sides):
        a = 2 * math.pi * (k + 0.5) / sides
        with m.push(math.cos(a) * apothem, math.sin(a) * apothem, 0.0, a + math.pi / 2):
            sill = z0 + (z1 - z0) * 0.2
            spring = z0 + (z1 - z0) * 0.62
            curve = Landmark.arch_curve(opening, spring, spec["arch"] == "pointed", DRUM_ARCH_STEPS)
            side_faces(m, spec["wall"], [(-face / 2, z0), (face / 2, z0), (face / 2, z1), (-face / 2, z1)], 0.0, FRONT)
            m.face("lamp_glow", [(x, -0.04, z) for x, z in [(-opening / 2, sill)] + curve + [(opening / 2, sill)]], FRONT)
            bar(m, trim, -0.05, 0.05, sill, spring + opening * 0.4, -0.12, -0.04)
            bar(m, trim, -opening / 2 - 0.12, opening / 2 + 0.12, sill - 0.12, sill, -0.18, 0.0)
            outer = Landmark.arch_curve(opening + 0.3, spring, spec["arch"] == "pointed", DRUM_ARCH_STEPS)
            for (ax, az), (bx, bz) in zip(outer, outer[1:]):
                m.beam(trim, (ax, -0.07, az), (bx, -0.07, bz), 0.16, 0.14)
        c = 2 * math.pi * k / sides
        m.column(math.cos(c) * radius * 1.02, math.sin(c) * radius * 1.02, z0, z1, radius * 0.075 + 0.04, trim, sides=6)


def ring_cornice(m, spec, radius, z, sides, reach=0.28):
    m.loft(spec["trim"], (0, 0, z), [(radius, 0.0), (radius + reach * 0.5, 0.12), (radius + reach, 0.32), (radius + reach, 0.46)], sides)
    m.loft(spec["metal"], (0, 0, z + 0.34), [(radius + reach + 0.03, 0.0), (radius + reach + 0.03, 0.08)], sides, cap=False)


def crown_dome(spec):
    m = Landmark("crown_dome")
    m.loft(spec["trim"], (0, 0, -0.6), [(3.6, 0.0), (3.6, 1.0), (3.35, 1.15)], 12)
    lit_drum(m, spec, 3.1, 0.5, 5.2, 12, 0.86)
    ring_cornice(m, spec, 3.15, 5.1, 12, 0.42)
    m.dome(0, 0, 5.5, 3.1, 5.6, spec["roof"], ribs=8, rings=7)
    m.lantern(0, 0, 10.9, 0.82, 4.6, spec["roof"])
    return m


def crown_turret(spec):
    m = Landmark("crown_turret")
    m.loft(spec["trim"], (0, 0, -0.6), [(2.05, 0.0), (2.05, 0.9), (1.85, 1.05)], 8, math.pi / 8)
    lit_drum(m, spec, 1.75, 0.4, 5.4, 8, 0.72)
    ring_cornice(m, spec, 1.78, 5.3, 8, 0.24)
    m.loft(spec["roof"], (0, 0, 5.7), [(1.85, 0.0), (1.95, 0.5), (1.6, 1.3), (0.9, 2.1), (0.42, 3.3), (0.34, 4.0)], 16, smooth=True)
    m.loft("lamp_glow", (0, 0, 9.6), [(0.3, 0.0), (0.3, 0.7)], 6, cap=False)
    m.loft(spec["roof"], (0, 0, 10.3), [(0.5, 0.0), (0.42, 0.3), (0.1, 0.9), (0.0, 1.2)], 8, smooth=True)
    m.loft(spec["metal"], (0, 0, 11.3), [(0.07, 0.0), (0.05, 0.6), (0.17, 0.75), (0.05, 0.9), (0.0, 2.1)], 6)
    return m


def crown_cupola(spec):
    m = Landmark("crown_cupola")
    m.loft(spec["trim"], (0, 0, -0.5), [(1.55, 0.0), (1.55, 0.8), (1.4, 0.9)], 8, math.pi / 8)
    lit_drum(m, spec, 1.3, 0.3, 3.2, 8, 0.56)
    ring_cornice(m, spec, 1.32, 3.1, 8, 0.2)
    m.dome(0, 0, 3.5, 1.3, 1.9, spec["roof"], ribs=8, rings=5)
    m.loft(spec["metal"], (0, 0, 5.3), [(0.2, 0.0), (0.22, 0.25), (0.06, 0.4), (0.14, 0.6), (0.04, 0.8), (0.0, 1.8)], 6)
    return m


def crown_spire(spec):
    """Belfry with four corner pinnacles under a ribbed stone-crocketed spire."""
    m = Landmark("crown_spire")
    half = 1.75
    trim = spec["trim"]
    m.rect_loft(trim, (0, 0), [(2.2, 2.2, -0.8), (2.2, 2.2, 0.5), (half, half, 0.7)])
    corners = [(-half, -half), (half, -half), (half, half), (-half, half)]
    for i in range(4):
        a, b = corners[i], corners[(i + 1) % 4]
        turn = math.atan2(b[1] - a[1], b[0] - a[0])
        with m.push((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, 0.0, turn):
            side_faces(m, spec["wall"], [(-half, 0.5), (half, 0.5), (half, 8.6), (-half, 8.6)], 0.0, FRONT)
            for x in (-0.62, 0.62):
                lancet = Landmark.arch_curve(0.72, 5.9, True, DRUM_ARCH_STEPS)
                m.face("lamp_glow", [(x + px, -0.04, z) for px, z in [(-0.36, 2.4)] + lancet + [(0.36, 2.4)]], FRONT)
                for (ax, az), (bx, bz) in zip(lancet, lancet[1:]):
                    m.beam(trim, (x + ax * 1.2, -0.08, az + 0.05), (x + bx * 1.2, -0.08, bz + 0.05), 0.2, 0.13)
                bar(m, spec["metal"], x - 0.36, x + 0.36, 4.1, 4.18, -0.1, 0.0)
            bar(m, trim, -half, half, 2.12, 2.34, -0.18, 0.0)
            bar(m, trim, -half, half, 7.3, 7.5, -0.16, 0.0)
            for s in (-1, 1):
                m.beam(trim, (s * half * 0.98, -0.05, 8.7), (0, -0.05, 10.6), 0.3, 0.24)
            m.face(spec["wall"], ((-half * 0.95, -0.02, 8.6), (half * 0.95, -0.02, 8.6), (0, -0.02, 10.5)), FRONT)
        x, y = corners[i]
        bar(m, trim, x - 0.32, x + 0.32, -0.4, 8.8, y - 0.32, y + 0.32)
        m.pinnacle(x, y, 8.8, 0.6, 4.4, trim, spec["metal"])
    m.rect_loft(trim, (0, 0), [(half, half, 8.4), (half + 0.2, half + 0.2, 8.6), (half + 0.2, half + 0.2, 8.85)])
    m.spire(0, 0, 8.8, 1.6, 14.5, 8, spec["roof"], spec["metal"], crockets=5)
    return m


def to_kit_mesh(landmark):
    """Authoring space (Z up, front -Y) to kit space (Y up, front +Z)."""
    out = Mesh()
    for mat, (verts, faces, smooth) in landmark.parts.items():
        points = [(v.x, v.z, -v.y) for v in verts]
        for ids, soft in zip(faces, smooth):
            if not soft:
                out.poly(mat, [points[i] for i in ids])
        rounded = [ids for ids, soft in zip(faces, smooth) if soft]
        if rounded:
            _smooth_part(out, mat, points, rounded)
    return out


def _smooth_part(out, mat, points, faces):
    normals = {}
    for ids in faces:
        n = Vector((0, 0, 0))
        p = [Vector(points[i]) for i in ids]
        for a, b in zip(p, p[1:] + p[:1]):
            n += a.cross(b)
        for i in ids:
            normals[i] = normals.get(i, Vector((0, 0, 0))) + n
    order = {i: k for k, i in enumerate(normals)}
    tile = 3.0
    idx = []
    for ids in faces:
        idx += [order[j] for k in range(1, len(ids) - 1) for j in (ids[0], ids[k], ids[k + 1])]
    uvs = [(math.atan2(points[i][0], points[i][2] + 1e-6) * 1.6 / tile, -points[i][1] / tile) for i in order]
    out.raw(mat, [points[i] for i in order], [tuple(normals[i].normalized()) for i in order], uvs, idx)


def pieces(spec):
    for bays in BAYS:
        for height in (GROUND, UPPER):
            yield f"front_ground_{round(height * 10)}_{bays}", ground_front(spec, bays, height)
            yield f"side_ground_{round(height * 10)}_{bays}", ground_front(spec, bays, height, door=False)
        yield f"front_nobile_{bays}", nobile_front(spec, bays)
        yield f"front_mid_{bays}", mid_front(spec, bays)
        yield f"front_attic_{bays}", attic_front(spec, bays)
        yield f"crest_{bays}", crest(spec, bays)
    for bays in range(1, BAYS[-1] + 1):
        yield f"parapetrun_{bays}", parapet(spec, bays)
    for tower in (crown_dome, crown_turret, crown_cupola, crown_spire):
        yield tower.__name__, tower(spec)


def assemble(target, source, x, y, z):
    offset = Vector((x, y, z))
    for mat, (verts, faces, smooth) in source.parts.items():
        into = target._part(mat)
        first = len(into[0])
        into[0].extend(v + offset for v in verts)
        into[1].extend(tuple(first + i for i in ids) for ids in faces)
        into[2].extend(smooth)


def preview(family, made, directory):
    house = Landmark(f"house_{family}")
    for bays, x, mid in ((4, -13.0, False), (5, -0.5, True)):
        z = 0.0
        stack = [(f"front_ground_40_{bays}", GROUND), (f"front_nobile_{bays}", NOBILE)] + ([(f"front_mid_{bays}", UPPER)] if mid else []) + [(f"front_attic_{bays}", UPPER)]
        for name, height in stack:
            assemble(house, made[name], x, 0.0, z)
            z += height
        assemble(house, made[f"parapetrun_{bays}" if mid else f"crest_{bays}"], x, 0.0, z)
        assemble(house, made["crown_dome" if mid else "crown_spire"], x + bays * 1.5, 6.0, z)
    for name, x in (("crown_turret", -14.5), ("crown_cupola", 16.5)):
        assemble(house, made[name], x, 1.0, 0.0)
    for wrong, right in ((DARK_GLASS, "slate"),):
        if wrong in house.parts:
            verts, faces, smooth = house.parts.pop(wrong)
            into = house._part(right)
            first = len(into[0])
            into[0].extend(verts)
            into[1].extend(tuple(first + i for i in ids) for ids in faces)
            into[2].extend(smooth)
    for extra in ("wallpaper_green", "wallpaper_red"):
        house.parts.pop(extra, None)
    house.build_scene()
    house.render_preview(directory)


def main():
    textures = write_material_textures(TEX_DIR)
    for family in sys.argv[1:] or FAMILIES:
        style = kit.STYLES[family]
        spec = dict(FAMILIES[family], family=family, ground=style["ground"], inner=style["inner"])
        made = dict(pieces(spec))
        directory = os.path.join(ASSETS, "models", "env", "kit", family)
        total = {}
        for name, piece in made.items():
            path = os.path.join(directory, f"{name}.glb")
            total[name] = write_glb(path, to_kit_mesh(piece), TEX_DIR, textures)
            fit_masonry.refit(path)
        print(family, {name: count for name, count in total.items() if name.endswith("_4") or name.startswith("crown")})
        if os.environ.get("MM_PREVIEW"):
            preview(family, made, os.environ["MM_PREVIEW"])


if __name__ == "__main__":
    main()

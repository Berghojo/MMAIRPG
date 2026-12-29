"""Shared Chronophage pieces: cut crystals, broken clockwork rings, pointed ivory plate with gilt edges and engraved runes.
The figures are hollow relics on the humanoid skeleton. Joints named orbit_<axis>_<parent>_<n> turn on their own,
float_<parent>_<n> hover up and down (game/content/enemy_rig.cpp)."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "blacksteam"))
import blacksteam_common as plated  # noqa: E402
from blacksteam_common import (Matrix, Prop, SIDES, TURN, UPRIGHT, Vector, along, ball, banner, body_path, curve, dome, ellipsoid, finish, gear, iron_hand, limb, loft, mk, on, outline_of, oval, plate_on, rivets, seam, smooth, solved, tapered)  # noqa: E402,F401

IVORY, GILT, FRAME, INK = "relic_ivory", "gilt", "relic_frame", "rune_ink"
INLAID_FROM = 0.05
RECAST = {"black_plate": IVORY, "steel_trim": GILT, "robe_dark": FRAME, "gunmetal": IVORY, "bronze": GILT, "arcane_pane": "time_crystal", "arcane": "time_crystal"}


class Relic(plated.Figure):
    """A figure whose borrowed plate, hands and joints are cast in ivory and gold."""

    def add(self, bm, material, *args, **kwargs):
        super().add(bm, RECAST.get(material, material), *args, **kwargs)


def crystal(fig, m, half, bone, material="time_crystal", facets=4, waist=0.0, max_lod=2, weights=None, mirror=False):
    """Cut crystal along local +Y: half = (width, height, depth), widest at `waist` of the height."""
    w, h, d = half

    def ring(y, k):
        return [m @ Vector((w * k * math.cos(TURN * i / facets), y * h, d * k * math.sin(TURN * i / facets))) for i in range(facets)]

    fig.add(loft([ring(-1.0, 0.02), ring(waist - 0.10, 0.96), ring(waist, 1.0), ring(waist + 0.12, 0.90), ring(1.0, 0.02)]), material, bone, max_lod=max_lod, weights=weights, mirror=mirror)


def star(fig, m, half, bone, material="time_crystal", weights=None):
    """Four-pointed crystal star in the local XY plane: the emblem of the dominion."""
    w, h, d = half
    crystal(fig, m, (w * 0.62, h, d), bone, material, 4, weights=weights)
    fig.add(tapered([m @ Vector((-w, 0, 0)), m @ Vector((-w * 0.25, 0, d * 0.25)), m @ Vector((w * 0.25, 0, d * 0.25)), m @ Vector((w, 0, 0))], [w * 0.02, h * 0.13, h * 0.13, w * 0.02], 4), material, bone, weights=weights)


def star_mount(fig, centre, normal, half, bone, material="time_crystal", up=(0, 1, 0)):
    """The star in a gilt lozenge frame on a dark bed."""
    m = on(centre, normal, up)
    w, h = half
    corners = [(w, 0), (w * 0.42, h * 0.42), (0, h), (-w * 0.42, h * 0.42), (-w, 0), (-w * 0.42, -h * 0.42), (0, -h), (w * 0.42, -h * 0.42)]
    fig.add(loft([[m @ Vector((x * k, y * k, z)) for x, y in corners] for k, z in ((1.12, -0.020), (1.12, 0.004), (0.92, 0.010))]), FRAME, bone)
    fig.add(mk.sweep(w * 0.11, [m @ Vector((x * 1.10, y * 1.10, 0.008)) for x, y in corners], 5, closed=True), GILT, bone)
    star(fig, m @ Matrix.Translation((0, 0, 0.010)), (w * 0.92, h * 0.94, w * 0.42), bone, material)
    return m


def crescent(fig, m, radius, a0, a1, half, bone, thick=0.018, tip=None, tail=None, bands=(0.25, 0.75), steps=16, squash=0.0, material=IVORY, gem="time_crystal", max_lod=2):
    """Ivory arc in the local XY plane from angle a0 to a1, sharpened towards its ends, with gilt edges and clasps.
    tip / tail: length of a crystal point growing out of the end."""

    def width(t):
        ends = (1.0 if tail else 0.12) if t < 0.5 else (0.62 if tip else 0.12)
        return half * (ends + (1 - ends) * math.sin(math.pi * min(max(t, 0.0), 1.0)) ** 0.7)

    def section(t, k=1.0):
        a = a0 + (a1 - a0) * t
        out, flat, w = Vector((math.cos(a), math.sin(a), 0)), Vector((0, 0, 1)), width(t) * k
        c, th = out * radius * (1 - squash * abs(math.sin(a))), thick * k * (0.45 + 0.55 * width(t) / half)
        return [m @ (c + out * x * w + flat * z * th) for x, z in ((1.0, 0), (0.45, 1), (-0.65, 0.8), (-1.0, 0), (-0.65, -0.8), (0.45, -1))]

    fig.add(loft([section(k / steps) for k in range(steps + 1)]), material, bone, max_lod=max_lod)
    for corner in (0, 3):
        fig.add(mk.sweep(half * 0.12, [section(k / steps, 1.03)[corner] for k in range(steps + 1)], 5), GILT, bone, max_lod=max_lod if corner == 0 else 1)
    for t in bands:
        d = 0.05 * half / max(abs(a1 - a0) * radius * 0.05, 1e-3) * 0.05
        fig.add(loft([section(t - d, 1.10), section(t - d, 1.20), section(t + d, 1.20), section(t + d, 1.10)]), GILT, bone, max_lod=1)
    sign = 1 if a1 > a0 else -1
    for length, t, way in ((tip, 1.0, sign), (tail, 0.0, -sign)):
        if not length:
            continue
        a = a0 + (a1 - a0) * t
        root = section(t)
        ahead = Vector((-math.sin(a), math.cos(a), 0)) * way
        c = sum(root, Vector()) / 6
        reach = m.to_3x3() @ (ahead * length + Vector((math.cos(a), math.sin(a), 0)) * -length * length / (2.2 * radius))
        fig.add(loft([[c + (p - c) * 0.80 for p in root], [c + reach * 0.45 + (p - c) * 0.62 for p in root], [c + reach + (p - c) * 0.03 for p in root]]), gem if way == sign else GILT, bone, max_lod=max_lod)


def hoop(fig, m, radius, thick, bone, material=GILT, segments=36, max_lod=2, depth=None):
    """A turned ring in the local XY plane with a raised middle rib."""
    d = depth or thick
    fig.add(mk.ring(radius + thick, radius - thick, -d, d, segments, m), material, bone, max_lod=max_lod)
    fig.add(mk.ring(radius + thick * 1.35, radius + thick * 0.4, -d * 0.35, d * 0.35, segments, m), material, bone, max_lod=1)


def finial(fig, base, direction, size, bone, material=GILT, max_lod=2):
    """Turned spike: collar, bulb, long faceted point."""
    m = mk.frame(Vector(base), direction)
    s = size
    fig.add(mk.lathe([(0, -0.10 * s), (0.10 * s, -0.10 * s), (0.10 * s, 0.0), (0.17 * s, 0.04 * s), (0.17 * s, 0.09 * s), (0.08 * s, 0.13 * s), (0.10 * s, 0.20 * s), (0.225 * s, 0.32 * s), (0.10 * s, 0.46 * s), (0, 1.0 * s)], 8, m), material, bone, max_lod=max_lod)


def rune(fig, at, stations, bone=None, weights=None, radius=0.0042, mirror=False):
    """Engraved line work: `at(x, y)` maps the sign's plane onto the plate, stations are strokes of (x, y)."""
    fig.add([mk.sweep(radius, [at(x, y) for x, y in stroke], 4) for stroke in stations], INK, bone, weights=weights, max_lod=1, mirror=mirror)


def ring_stroke(cx, cy, r, n=16, a0=0.0, a1=TURN):
    return [(cx + r * math.cos(a0 + (a1 - a0) * k / n), cy + r * math.sin(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]


CLOCK_SIGN = [ring_stroke(0, 0, 1.0), ring_stroke(0, 0, 0.62), [(0, -2.4), (0, 2.6)], [(-0.35, 2.0), (0, 2.6), (0.35, 2.0)], [(-0.62, 0), (0, 0.62), (0.62, 0), (0, -0.62), (-0.62, 0)], [(-0.5, -1.5), (0, -1.9), (0.5, -1.5)]]
HAND_SIGN = [ring_stroke(0, 0, 0.8, 12, 0.4, 5.4), [(0, 0), (0.1, 1.9)], [(0, 0), (0.75, -0.6)], [(-0.4, 1.4), (0.1, 1.9), (0.5, 1.35)]]


def inlay(fig, surface, bone=None, weights=None, mirror=False, thick=0.012, inset=(0.13, 0.09), radius=0.0026, pins=0):
    """A second, finer gilt line inside a plate's rim and a row of pins along its sides."""
    u0, v0 = inset
    stations = [(u0 + (1 - 2 * u0) * k / 6, v0) for k in range(6)] + [(1 - u0, v0 + (1 - 2 * v0) * k / 12) for k in range(12)] + \
               [(1 - u0 - (1 - 2 * u0) * k / 6, 1 - v0) for k in range(6)] + [(u0, 1 - v0 - (1 - 2 * v0) * k / 12) for k in range(12)]

    def lifted(u, v, h):
        p, n = surface(u, v)
        return Vector(p) + Vector(n) * (h + 0.001), n

    fig.add(mk.sweep(radius, [lifted(u, v, thick)[0] for u, v in stations], 5, closed=True), GILT, bone, weights=weights, mirror=mirror, max_lod=0)
    if pins:
        fig.add(rivets([lifted(u, v0 + (1 - 2 * v0) * (k + 0.5) / pins, thick) for k in range(pins) for u in (u0 * 0.55, 1 - u0 * 0.55)], radius * 1.5), GILT, bone, weights=weights, mirror=mirror, max_lod=0)


def dial(fig, m, radius, bone, hours=12):
    """An open clock movement: dark bed, gilt bezel, hour marks, two meshing wheels and a pair of hands."""
    fig.add(mk.tube(radius * 0.96, -0.050, 0.0, 32, 0.002, m), FRAME, bone)
    fig.add([mk.ring(radius * 1.10, radius * 0.94, -0.050, 0.016, 36, m), mk.ring(radius * 0.70, radius * 0.67, 0.0, 0.006, 32, m)], GILT, bone)
    for k in range(hours):
        turn = m @ Matrix.Rotation(TURN * k / hours, 4, "Z")
        fig.add(mk.box((radius * 0.82, 0, 0.003), (radius * (0.10 if k % 3 else 0.12), radius * (0.012 if k % 3 else 0.028), 0.003), 0, 0, turn), IVORY, bone, max_lod=0)
    for x, y, size, teeth, height in ((-0.20, 0.14, 0.40, 22, 0.006), (0.30, -0.18, 0.26, 14, 0.010)):
        fig.add(gear(radius * size, teeth, 0.003, m @ Matrix.Translation((x * radius, y * radius, height)), 0.55, 0.14), GILT, bone, max_lod=1)
    for angle, length in ((0.9, 0.62), (2.6, 0.42)):
        turn = m @ Matrix.Rotation(angle, 4, "Z")
        fig.add(tapered([turn @ Vector((-radius * 0.12, 0, 0.016)), turn @ Vector((0, 0, 0.016)), turn @ Vector((radius * length, 0, 0.016))], [0.0045, 0.0060, 0.0015], 8, 0.5), INK, bone, max_lod=1)
    fig.add(dome(radius * 0.09, 0.010, 12, 3, m @ Matrix.Translation((0, 0, 0.014))), GILT, bone, max_lod=1)


def ram(fig, a, b, radius, bone, mirror=True, max_lod=1):
    """A polished piston: gilt cylinder, bright rod, eyes at both ends."""
    a, b = Vector(a), Vector(b)
    m, length = mk.frame(a, b - a), (b - a).length
    fig.add(mk.lathe([(0, 0), (radius * 0.75, 0), (radius, radius * 0.6), (radius, length * 0.55), (radius * 1.2, length * 0.56), (radius * 1.2, length * 0.62), (radius * 0.6, length * 0.63), (0, length * 0.63)], 14, m), GILT, bone, mirror=mirror, max_lod=max_lod)
    fig.add(mk.tube(radius * 0.48, length * 0.60, length, 12, 0.001, m), "iron_pale", bone, mirror=mirror, max_lod=max_lod)
    fig.add([ellipsoid(p, (radius * 1.05,) * 3, 12, 8) for p in (a, b)], FRAME, bone, mirror=mirror, max_lod=max_lod)


def blade_plate(fig, bone, child, t0, t1, angle, half, lift, widths, bone_name=None, bend=0.012, ridge=0.012, trim=0.0075, mirror=True, flare=0.0, sign=False, thick=0.012, max_lod=2):
    """Long ridged plate over a limb: from fraction t0 to t1 of the bone, facing `angle` (0 = front, + = out); `widths` are
    relative half widths from top to bottom, so pointed ends are widths near zero."""
    a, b = Vector(fig.joints[bone]), Vector(fig.joints[child])
    down = (b - a).normalized()
    normal = Vector((math.sin(angle), 0, math.cos(angle)))
    normal = (normal - down * normal.dot(down)).normalized()
    side = down.cross(normal)

    def width(v):
        x = v * (len(widths) - 1)
        k = min(int(x), len(widths) - 2)
        return widths[k] + (widths[k + 1] - widths[k]) * (x - k)

    def point(u, v):
        s = 2 * u - 1
        w = max(width(v), 0.03) * half
        crown = ridge * (1 - abs(s)) + bend * math.sin(math.pi * v)
        return a.lerp(b, t0 + (t1 - t0) * v) + side * s * w + normal * (lift - abs(s) ** 1.6 * w * 0.55 + crown + flare * (0.5 - v))

    s = solved(point, a.lerp(b, (t0 + t1) / 2) - normal * 0.05)
    owner = bone_name or bone
    plate_on(fig, s, owner, nu=8, nv=10, thick=thick, rim=trim, mirror=mirror, max_lod=max_lod)
    if half > INLAID_FROM:
        inlay(fig, s, owner, mirror=mirror, thick=thick, pins=5)
    if sign:
        middle, scale = 0.5, half * 0.32
        length = (b - a).length * (t1 - t0)

        def at(x, y):
            p, n = s(min(max(0.5 + x * scale / (2 * half), 0.02), 0.98), min(max(middle - y * scale / length, 0.02), 0.98))
            return Vector(p) + Vector(n) * thick * 1.02

        rune(fig, at, HAND_SIGN, owner, mirror=mirror)
    return s


def petal(fig, path, widths, outward, material=IVORY, bone=None, weights=None, trim=GILT, rim=0.0075, thick=0.010, ridge=0.012, sign=None, sign_at=0.62, sign_size=0.4, tip=0.0, tip_material="void_crystal", mirror=True, max_lod=2, nv=14, folds=0.0):
    """A long hanging blade of plate or silk along `path` (root to tip), `widths` are half widths along it; optional
    engraving and a crystal growing out of the point."""
    spine = curve(path, nv + 1)
    outward = Vector(outward).normalized()

    def width(v):
        x = v * (len(widths) - 1)
        k = min(int(x), len(widths) - 2)
        return widths[k] + (widths[k + 1] - widths[k]) * (x - k)

    def frame_at(v):
        x = v * nv
        k = min(int(x), nv - 1)
        ahead = (spine[k + 1] - spine[k]).normalized()
        normal = (outward - ahead * outward.dot(ahead)).normalized()
        return spine[k].lerp(spine[k + 1], x - k), ahead.cross(normal), normal

    def point(u, v):
        s = 2 * u - 1
        c, side, normal = frame_at(v)
        w = max(width(v), 0.003)
        return c + side * s * w + normal * (ridge * (1 - abs(s)) - 0.22 * w * s * s + folds * math.cos(s * 9.0) * v)

    s = solved(point, sum(spine, Vector()) / len(spine) - outward * 0.6)
    plate_on(fig, s, bone, material, trim, thick, 10, nv, rim, mirror=mirror, weights=weights, max_lod=max_lod)
    if max(widths) > INLAID_FROM and material == IVORY:
        inlay(fig, s, bone, weights, mirror, thick, (0.16, 0.05))
    if sign:
        length = sum((b - a).length for a, b in zip(spine, spine[1:]))
        scale = width(sign_at) * sign_size

        def at(x, y):
            p, n = s(min(max(0.5 + x * scale / (2 * width(sign_at)), 0.03), 0.97), min(max(sign_at - y * scale / length, 0.02), 0.98))
            return Vector(p) + Vector(n) * thick * 1.02

        rune(fig, at, sign, bone, weights, mirror=mirror)
    if tip:
        c, side, normal = frame_at(0.93)
        ahead = (spine[-1] - spine[-3]).normalized()
        m = on(c + ahead * tip * 0.42 + normal * 0.004, normal, -ahead)
        crystal(fig, m, (width(0.86) * 0.80, tip * 0.80, 0.018), bone, tip_material, weights=weights, mirror=mirror, waist=0.35)
    return s


def relic_helm(fig, size=1.0, wings=0.12, rise=0.05, gem=(0.026, 0.078), material="time_crystal", crest=0.0):
    """Faceless helm: a keeled ivory prow running into a pointed chin, drawn out to points at the temples, the crystal in place of a face."""
    c = plated.face_centre(fig) + Vector((0, 0.010, -0.010))
    k = size

    def ring(y, w, d, keel, z=0.0):
        return [c + Vector((w * k * math.sin(a), y * k, z * k + (d * math.cos(a) + keel * max(0.0, math.cos(a)) ** 5) * k)) for a in (TURN * i / 12 for i in range(12))]

    rows = [ring(-0.150, 0.006, 0.006, 0.0, 0.085), ring(-0.085, 0.045, 0.050, 0.030, 0.022), ring(-0.010, 0.078, 0.082, 0.032, 0.004), ring(0.050, 0.092, 0.094, 0.024), ring(0.105, 0.070, 0.082, 0.014, -0.010), ring(0.160, 0.030, 0.046, 0.0, -0.030), ring(0.205 + crest, 0.004, 0.006, 0.0, -0.050)]
    fig.add(loft(rows), IVORY, "head")
    for side in (1, -1):
        def point(u, v, side=side):
            s = 2 * u - 1
            w = 0.052 * (1 - v) ** 0.8 + 0.003
            return c + Vector((side * (0.050 + wings * v), 0.028 + rise * v ** 1.4 - s * w + 0.012 * (1 - abs(s)), 0.080 - 0.075 * v - 0.030 * abs(s))) * k
        s = solved(point, c - Vector((0, 0, 0.1)))
        plate_on(fig, s, "head", nu=6, nv=8, thick=0.010, rim=0.0052 * k)
    prow = [(0, -0.150, 0.092), (0, -0.085, 0.108), (0, -0.030, 0.121)]
    fig.add(tapered([c + Vector(p) * k for p in prow], [0.003 * k, 0.0070 * k, 0.0060 * k], 5), GILT, "head")
    for side in (1, -1):
        fig.add(mk.sweep(0.0055 * k, [c + Vector((side * x, y, z)) * k for x, y, z in ((0.0, -0.030, 0.121), (0.034, 0.038, 0.110), (0.0, 0.128, 0.080))], 5), GILT, "head")
        fig.add(mk.sweep(0.0045 * k, [c + Vector((side * x, y, z)) * k for x, y, z in ((0.006, -0.140, 0.092), (0.047, -0.070, 0.060), (0.070, 0.0, 0.050))], 5), GILT, "head", max_lod=1)
    tilt = Matrix.Translation(c + Vector((0, 0.050, 0.104)) * k) @ Matrix.Rotation(-0.24, 4, "X")
    crystal(fig, tilt, (gem[0] * k, gem[1] * k, 0.026 * k), "head", material, 4)
    neck = Vector(fig.joints["neck"])
    fig.add(tapered([neck + Vector((0, -0.05, 0)), neck + Vector((0, 0.05, 0.012)), c + Vector((0, -0.03, 0))], [0.052 * k, 0.040 * k, 0.042 * k], 10), FRAME, "neck")
    fig.add([mk.ring(0.049 * k, 0.034 * k, z - 0.007, z + 0.007, 14, mk.frame(neck + Vector((0, 0, 0.004)), (0, 1, 0.12))) for z in (0.0, 0.030, 0.060)], GILT, "neck", max_lod=1)
    return c


def lattice_waist(fig, width=0.080, depth=0.062):
    """Dark spine with vertebra rings between breastplate and hips."""
    low, high = fig.joints["pelvis"].y - 0.02, fig.joints["chest"].y + 0.08
    z = fig.joints["spine"].z
    rows = [[Vector((x.x, y, z + (x.y - y))) for x in oval((0, y, z), width * k, depth * k, depth * k, 14, 0.9)] for y, k in ((low, 1.15), (low + 0.08, 0.95), (low + 0.18, 0.82), (high - 0.06, 0.95), (high, 1.2))]
    fig.add(loft(rows), FRAME, weights=lambda p: {"pelvis": smooth(low + 0.14, low + 0.02, p.y), "spine": 1 - smooth(low + 0.14, low + 0.02, p.y) - smooth(high - 0.12, high, p.y), "chest": smooth(high - 0.12, high, p.y)})
    for t in (0.30, 0.45, 0.60):
        y = low + (high - low) * t
        fig.add(mk.sweep(0.0085, [Vector((width * 0.98 * math.sin(a), y + 0.010 * math.cos(a), z + depth * 1.02 * math.cos(a))) for a in (TURN * k / 18 for k in range(18))], 5, closed=True), GILT, "spine", max_lod=1)
    for s in (1, -1):
        fig.add(tapered(curve([(s * 0.070, low + 0.03, z + 0.03), (s * 0.088, low + 0.13, z + 0.036), (s * 0.075, high, z + 0.05)], 7), [0.011] * 7, 6), IVORY, "spine", max_lod=1)


def framed_limbs(fig, size=1.0, arms=True, legs=True):
    """The dark skeleton showing between the plates, with gilt bands at the joints."""
    if arms:
        limb(fig, "upperarm_l", "forearm_l", [(0, 0.05), (0.036 * size, 0.06), (0.040 * size, 0.40), (0.031 * size, 0.92), (0, 0.96)], FRAME, 12)
        limb(fig, "forearm_l", "hand_l", [(0, 0.03), (0.033 * size, 0.04), (0.040 * size, 0.35), (0.028 * size, 0.97), (0, 1.0)], FRAME, 12)
        ball(fig, "forearm_l", 0.040 * size, IVORY)
        ball(fig, "upperarm_l", 0.052 * size, FRAME)
        for bone, child, t, r in (("upperarm_l", "forearm_l", 0.86, 0.038), ("forearm_l", "hand_l", 0.10, 0.040), ("forearm_l", "hand_l", 0.95, 0.034)):
            m, length = along(fig, bone, child)
            fig.add(mk.ring(r * size, r * 0.7 * size, t * length - 0.008, t * length + 0.008, 12, m), GILT, bone, mirror=True, max_lod=1)
    if legs:
        limb(fig, "thigh_l", "shin_l", [(0, 0.02), (0.058 * size, 0.04), (0.056 * size, 0.40), (0.040 * size, 0.94), (0, 0.98)], FRAME, 12)
        limb(fig, "shin_l", "foot_l", [(0, 0.02), (0.040 * size, 0.04), (0.046 * size, 0.30), (0.032 * size, 0.95), (0, 1.0)], FRAME, 12)
        ball(fig, "shin_l", 0.046 * size, IVORY)


def done(fig, tile, budgets):
    finish(fig, tile=tile, budgets=budgets, prefix="chronophage", folder_name="chronophage")

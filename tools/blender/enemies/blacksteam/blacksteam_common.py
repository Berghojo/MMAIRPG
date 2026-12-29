"""Shared Blacksteam pieces: bone masks, hoods, trimmed robes, keeled gothic plate, spired helms, pointed pauldrons, sigils
and arcane lanterns. Robes hang on the coat bones; plate is rigid on the humanoid skeleton."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
for faction in ("rustjack", "mirebound", "ashcoil"):
    sys.path.insert(0, os.path.join(HERE, "..", faction))
from ashcoil_common import (Figure, Matrix, Prop, SIDES, TURN, UPRIGHT, Vector, along, ball, body_path, curve, ellipsoid, finish, gear, iron_hand, limb, loft, mk, on, oval, plate, rivets, smooth, tapered)  # noqa: E402,F401
from rustjack_common import belt, boots, gloves, jacket, pouch, torn, trousers  # noqa: E402,F401
from enemy_kit import dome  # noqa: E402,F401


def solved(point, centre):
    """surface(u, v) -> (point, normal) with the normal measured on the surface and turned away from `centre`."""
    centre = Vector(centre)

    def surface(u, v):
        e = 0.01
        p = Vector(point(u, v))
        du = Vector(point(min(u + e, 1), v)) - Vector(point(max(u - e, 0), v))
        dv = Vector(point(u, min(v + e, 1))) - Vector(point(u, max(v - e, 0)))
        n = du.cross(dv)
        n = n.normalized() if n.length > 1e-9 else (p - centre).normalized()
        return p, n if n.dot(p - centre) > 0 else -n

    return surface


def outline_of(surface, nu, nv, lift):
    path = [(k / nu, 0) for k in range(nu)] + [(1, k / nv) for k in range(nv)] + [(1 - k / nu, 1) for k in range(nu)] + [(0, 1 - k / nv) for k in range(nv)]
    return [Vector(surface(u, v)[0]) + Vector(surface(u, v)[1]) * lift for u, v in path]


def plate_on(fig, surface, bone, material="black_plate", trim="steel_trim", thick=0.012, nu=12, nv=5, rim=0.009, mirror=False, weights=None, max_lod=2):
    """One armour plate with a raised trim along its outline."""
    fig.add(mk.shell(surface, nu, nv, thick), material, bone, mirror=mirror, weights=weights, max_lod=max_lod)
    if trim:
        fig.add(mk.sweep(rim, outline_of(surface, nu, nv, thick * 0.6), 6, closed=True), trim, bone, mirror=mirror, weights=weights, max_lod=max_lod)


def seam(fig, surface, stations, radius, material, bone, lift=0.014, mirror=False, weights=None, max_lod=1):
    """A raised line through (u, v) stations of a surface."""
    path = []
    for (ua, va), (ub, vb) in zip(stations, stations[1:]):
        path += [(ua + (ub - ua) * k / 6, va + (vb - va) * k / 6) for k in range(6)]
    path.append(stations[-1])
    fig.add(mk.sweep(radius, [Vector(surface(u, v)[0]) + Vector(surface(u, v)[1]) * lift for u, v in path], 5), material, bone, mirror=mirror, weights=weights, max_lod=max_lod)


def diamond(fig, centre, normal, half, bone=None, weights=None, trim="steel_trim", pane="arcane_pane", depth=0.016, up=(0, 1, 0)):
    """Lozenge badge: trimmed frame, glowing pane, a four-pointed star on it."""
    m = on(centre, normal, up)
    w, h = half
    corners = [(w, 0), (0, h), (-w, 0), (0, -h)]

    def frustum(scale, z0, z1, taper=1.0):
        return loft([[m @ Vector((x * scale, y * scale, z0)) for x, y in corners], [m @ Vector((x * scale * taper, y * scale * taper, z1)) for x, y in corners]])

    fig.add(frustum(1.0, -depth, depth * 0.4, 0.94), "black_plate", bone, weights=weights)
    fig.add(mk.sweep(w * 0.13, [m @ Vector((x, y, depth * 0.5)) for x, y in corners], 5, closed=True), trim, bone, weights=weights)
    fig.add(frustum(0.66, 0, depth * 1.0, 0.6), pane, bone, weights=weights, max_lod=2)
    star = [tapered([m @ Vector((-x * 0.60, -y * 0.60, depth * 0.9)), m @ Vector((0, 0, depth * 1.35)), m @ Vector((x * 0.60, y * 0.60, depth * 0.9))], [w * 0.02, w * 0.10, w * 0.02], 4, 0.6) for x, y in (corners[0], corners[1])]
    fig.add(star, trim, bone, weights=weights, max_lod=1)
    return m


def sigil(fig, m, size, material, bone=None, weights=None, max_lod=1):
    """Embroidered covenant sign: ring, lozenge, long stem with barbs."""
    ring = [m @ Vector((size * math.cos(a), size * math.sin(a), 0)) for a in (TURN * k / 14 for k in range(14))]
    lozenge = [m @ Vector((x * size, y * size, 0.001)) for x, y in ((0.62, 0), (0, 1.55), (-0.62, 0), (0, -1.55))]
    parts = [mk.sweep(size * 0.085, ring, 4, closed=True), mk.sweep(size * 0.085, lozenge, 4, closed=True),
             mk.sweep(size * 0.075, [m @ Vector((0, -2.3 * size, 0)), m @ Vector((0, 2.1 * size, 0))], 4)]
    for y in (1.85, -2.0):
        parts.append(mk.sweep(size * 0.075, [m @ Vector((-size * 0.5, (y - 0.25) * size, 0)), m @ Vector((0, y * size, 0)), m @ Vector((size * 0.5, (y - 0.25) * size, 0))], 4))
    fig.add(parts, material, bone, weights=weights, max_lod=max_lod)


# ---- cloth ------------------------------------------------------------------------------------------------------------


def gown(fig, cloth, trim, top, hem_at, angles, flare=0.12, lift=0.016, folds=9, fold_depth=0.020, jag=None, nu=28, nv=9, thick=0.009, rim=0.007, stiff=0.0, max_lod=2, settled=False):
    """A robe panel from the waist down to hem_at(angle), trimmed on both edges and along the hem."""
    axis = fig.torso()
    columns = []
    for i in range(nu + 1):
        a = angles[0] + (angles[1] - angles[0]) * i / nu
        low, reach, column = hem_at(a) + (jag(i) if jag else 0.0), 0.0, []
        for j in range(nv + 1):
            v = j / nv
            y = top + (low - top) * v
            hit, d = fig.surface(axis, y, a, 0.0)
            centre = Vector((0, y, axis[0].z))
            radius = (hit - centre).length if y > fig.joints["shin_l"].y - 0.05 else 0.0
            reach = max(reach, min(radius, 0.40) + lift)
            column.append((centre + d * (reach + flare * v ** 1.35 + (0.0 if settled else fold_depth * v * math.cos(folds * a))), d))
        columns.append(column)
    if settled:
        from true_form import hung_between
        surface, nu, nv = hung_between([[p for p, _ in c] for c in columns], 1.5 * fold_depth, Vector((0, (top + hem_at(angles[0])) / 2, axis[0].z)), nu, nv)
        columns = [[surface(i / nu, j / nv) for j in range(nv + 1)] for i in range(nu + 1)]

    def weights(p):
        return fig.coat_weights(p, top, stiff)

    fig.add(mk.shell(surface if settled else lambda u, v: columns[round(u * nu)][round(v * nv)], nu, nv, thick), cloth, weights=weights, max_lod=max_lod)
    if trim:
        whole = abs(angles[1] - angles[0]) > TURN - 0.02
        edges = [] if whole else [[c[0] + c[1] * 0.004 for c in columns[k]] for k in (0, nu)]
        edges.append([c[nv][0] + c[nv][1] * 0.004 for c in columns])
        fig.add([mk.sweep(rim, e, 5) for e in edges], trim, weights=weights, max_lod=1)
    return columns


def banner(fig, cloth, rows, trim, weights=None, bone=None, teeth=0.05, turn=None, thick=0.010, max_lod=2, rim=0.007):
    """Hanging strip: rows of (y, half width, z), `turn` places it; the hem ends in one long and two short tatters."""
    rows = [(Vector((0, y, z)), w) for y, w, z in rows]
    turn = turn or Matrix()

    def surface(u, v):
        x = v * (len(rows) - 1)
        k = min(int(x), len(rows) - 2)
        c, w = rows[k][0].lerp(rows[k + 1][0], x - k), rows[k][1] + (rows[k + 1][1] - rows[k][1]) * (x - k)
        s = 2 * u - 1
        tooth = abs(math.sin(u * math.pi * 4.0)) * 0.7 + 0.9 * abs(s) - 0.7
        p = c + Vector((s * w, teeth * v ** 5 * tooth, 0.006 * math.cos(s * 8.0) * v - 0.015 * s * s))
        return turn @ p, (turn.to_3x3() @ Vector((s * 0.15, 0, 1))).normalized()

    fig.add(mk.shell(surface, 16, 12, thick), cloth, bone, weights=weights, max_lod=max_lod)
    if trim:
        n = turn.to_3x3() @ Vector((0, 0, 0.004))
        fig.add([mk.sweep(rim, [Vector(surface(s, k / 12)[0]) + n for k in range(13)], 5) for s in (0.0, 1.0)], trim, bone, weights=weights, max_lod=1)
    return surface


def bell_sleeve(fig, cloth, trim, t_end=0.92, wide=0.13, sag=0.10, slim=0.066, seg=16, bone_arm="upperarm_l", jag=0.0, mirror=True):
    """Sleeve from the shoulder to the wrist whose mouth widens and hangs down behind the hand."""
    side = bone_arm[-1]
    a, b, c = (Vector(fig.joints[f"{n}_{side}"]) for n in ("upperarm", "forearm", "hand"))
    end = b.lerp(c, t_end)
    rows = []
    for k in range(10):
        t = k / 9
        p = a.lerp(b, t / 0.5) if t < 0.5 else b.lerp(end, (t - 0.5) / 0.5)
        d = ((b - a) if t < 0.5 else (c - b)).normalized()
        open_ = smooth(0.45, 1.0, t)
        r = slim + (wide - slim) * open_ + 0.004 * math.sin(k * 2.6)
        back = (Vector((0, 0, -1)) - d * -d.z).normalized()
        across = d.cross(back).normalized()
        centre = p + back * sag * open_ * 0.75
        loop = []
        for i in range(seg):
            ang = TURN * i / seg
            stretch = 1 + 0.7 * open_ * max(0.0, math.cos(ang))
            q = centre + back * (r * stretch * math.cos(ang)) + across * (r * 0.72 * math.sin(ang))
            q += d * (0.09 * open_ * max(0.0, math.cos(ang)) + (jag * abs(math.sin(ang * 3.5)) if k == 9 else 0.0))
            loop.append(q)
        rows.append(loop)

    def weights(p):
        fore = smooth(-0.04, 0.05, (p - b).dot((c - b).normalized()))
        torso = 0.4 * smooth(0.05, -0.03, (p - a).dot((b - a).normalized()))
        return {f"upperarm_{side}": (1 - fore) * (1 - torso), f"shoulder_{side}": (1 - fore) * torso, f"forearm_{side}": fore}

    d = (c - b).normalized()
    inner = [[q.lerp(sum(loop, Vector()) / seg, 0.10) for q in loop] for loop in rows[-4:]]
    inner[-1] = [q - d * 0.002 for q in inner[-1]]
    fig.add(loft(rows + [inner[-1], inner[-2], inner[-3]]), cloth, weights=weights, mirror=mirror)
    if trim:
        fig.add(mk.sweep(0.009, rows[-1], 6, closed=True), trim, weights=weights, mirror=mirror)
    return rows


def cowl(fig, cloth, drop=0.16, size=1.0, trim=None):
    """Wrapped neck cloth with a pointed drape on the breast."""
    n = Vector(fig.joints["neck"])

    def surface(u, v):
        a = TURN * (u - 0.5)
        front = max(0.0, math.cos(a)) ** 5
        behind = max(0.0, -math.cos(a)) * v
        rx, rz = (0.088 + 0.115 * v ** 0.9 - 0.045 * behind) * size, (0.092 + 0.055 * v + 0.022 * front * v - 0.050 * behind) * size
        y = 0.075 - 0.135 * v - 0.055 * (abs(math.sin(a)) ** 2) * v ** 2 - drop * front * v ** 1.5 - 0.030 * math.cos(a) * (1 - v)
        wrap = 0.0095 * math.sin(v * 15.0 + 1.6 * math.sin(a) + 0.5 * math.cos(2 * a))
        return n + Vector(((rx + wrap) * math.sin(a), y, 0.012 + (rz + wrap) * math.cos(a)))

    fig.add(mk.shell(solved(surface, n), 36, 12, 0.011), cloth, weights=lambda p: {"neck": 0.35, "chest": 0.65})
    if trim:
        fig.add(mk.sweep(0.0075, [surface(k / 36, 1.0) for k in range(36)], 5, closed=True), trim, weights=lambda p: {"neck": 0.35, "chest": 0.65}, max_lod=1)


def mantle(fig, cloth, trim, width=0.285, depth=0.175, fall=0.20, gap=0.30, jag=None):
    """Short shoulder cape, open at the front."""
    n = Vector(fig.joints["neck"])

    def surface(u, v):
        a = gap + (TURN - 2 * gap) * u
        k = v ** 0.75
        ripple = 0.010 * v * math.cos(8 * a)
        rx, rz = 0.10 + (width - 0.10) * k + ripple, 0.095 + (depth - 0.095) * k + ripple
        y = 0.015 - fall * v ** 1.7 - 0.030 * v + (jag(round(u * 34)) * v ** 4 if jag else 0.0)
        return n + Vector((rx * math.sin(a), y, rz * math.cos(a) - 0.002))

    def weights(p):
        out = smooth(0.12, 0.24, abs(p.x))
        side = "l" if p.x > 0 else "r"
        return {"chest": 1 - 0.75 * out, f"shoulder_{side}": 0.35 * out, f"upperarm_{side}": 0.40 * out}

    s = solved(surface, n + Vector((0, -0.25, 0)))
    fig.add(mk.shell(s, 34, 8, 0.012), cloth, weights=weights)
    fig.add(mk.sweep(0.009, outline_of(s, 34, 8, 0.006), 6, closed=True), trim, weights=weights, max_lod=1)


# ---- heads ------------------------------------------------------------------------------------------------------------


def face_centre(fig):
    return Vector(fig.joints["head"]) + Vector((0, 0.045, 0.004))


def bone_mask(fig, size=1.0, trim=None, face=0.0):
    """Smooth plague mask: high brow, slanted dark eyes, the nose running into a downward beak. `face` presses brow, sockets and cheekbones of a real face into it."""
    c = face_centre(fig)
    widths = ((0.0, 0.052), (0.18, 0.076), (0.42, 0.079), (0.68, 0.058), (0.88, 0.032), (1.0, 0.008))

    def width(v):
        for (a, wa), (b, wb) in zip(widths, widths[1:]):
            if v <= b:
                return wa + (wb - wa) * smooth(a, b, v) if b < 1 else wa + (wb - wa) * (v - a) / (b - a)
        return widths[-1][1]

    def point(u, v):
        a = 2 * u - 1
        nose = (1 - abs(a)) ** 1.7 * smooth(0.25, 0.70, v) * (1 - 0.35 * smooth(0.8, 1.0, v))
        socket = 0.013 * math.exp(-((abs(a) - 0.46) / 0.20) ** 2 - ((v - 0.40) / 0.10) ** 2)
        x = width(v) * math.sin(a * 1.35) / math.sin(1.35)
        z = 0.066 + 0.052 * math.cos(a * 1.35) + 0.052 * nose - socket - 0.018 * smooth(0.3, 0.0, v)
        if face:
            from true_form import face_relief
            z += face * face_relief(a * 1.35, v) * smooth(1.0, 0.72, abs(a)) * smooth(0.95, 0.6, v)
        return c + Vector((x, 0.088 - 0.245 * v, z)) * size

    s = solved(point, c - Vector((0, 0, 0.05)))
    fig.add(mk.shell(s, 22, 16, 0.007), "bone_mask", "head")
    for side in (1, -1):
        p, n = s(0.5 + side * 0.225, 0.40)
        m = on(p + n * 0.0080, n) @ Matrix.Rotation(side * 0.30, 4, "Z")
        fig.add(ellipsoid((0, 0, 0), (0.0215 * size, 0.0140 * size, 0.0150), 12, 8, m), "void", "head")
        fig.add(ellipsoid((0, 0, 0.0145), (0.0055 * size, 0.0024 * size, 0.0016), 6, 4, m), "arcane", "head", max_lod=1)
    fig.add(ellipsoid(c + Vector((0, -0.01, 0.0)), (0.078 * size, 0.115 * size, 0.085 * size), 12, 8), "void", "head")
    if trim:
        fig.add(mk.sweep(0.0045, outline_of(s, 22, 16, 0.004), 5, closed=True), trim, "head", max_lod=1)
    return c


def hood(fig, cloth, size=1.0, peak=0.030, trim=None, open_=1.0):
    """Deep hood, open at the face, its point drooping to the back."""
    c = face_centre(fig)

    def point(u, v):
        a = (u - 0.5) * 2 * (2.55 + 0.59 * smooth(0.45, 0.80, v))
        shrink = 1 - 0.985 * v ** 2.6
        rx, ry = (0.108 * open_ + 0.018 * math.sin(math.pi * v)) * shrink, (0.125 + 0.014 * math.sin(math.pi * v)) * shrink
        up = max(0.0, math.cos(a))
        x, y = rx * math.sin(a), ry * math.cos(a) + peak * up ** 6 * (1 - v) + 0.012 * v
        z = 0.108 - 0.050 * (1 - up) * (1 - v) - 0.245 * v
        low = max(0.0, -math.cos(a))
        return c + Vector((x * (1 + 0.28 * low), y - 0.045 * low, z + 0.010 * math.sin(5 * a) * v)) * size

    s = solved(point, c + Vector((0, -0.02, 0)))
    fig.add(mk.shell(s, 28, 11, 0.013), cloth, weights=lambda p: {"head": 0.45 + 0.55 * smooth(c.y - 0.16, c.y - 0.05, p.y), "neck": 0.55 * (1 - smooth(c.y - 0.16, c.y - 0.05, p.y))})
    fig.add(mk.sweep(0.0095, [point(k / 28, 0.0) for k in range(29)], 6), trim or cloth, "head")


def spired_helm(fig, spire=0.36, brim=0.165, width=1.0, spread=0.0):
    """Keeled great helm: T slit with an arcane glint, a brim drawn out to points at the sides, a faceted spire."""
    c = face_centre(fig)

    def ring(y, w, d, keel=0.0, dip=0.0, n=16):
        out = []
        for k in range(n):
            a = TURN * k / n
            front = max(0.0, math.cos(a))
            out.append(c + Vector((w * math.sin(a), y - dip * front ** 3, 0.004 + d * math.cos(a) + keel * front ** 7)))
        return out

    k = width
    fig.add(loft([ring(-0.120, 0.074 * k, 0.082 * k, 0.030, 0.052), ring(-0.055, 0.088 * k, 0.100 * k, 0.034, 0.010), ring(0.020, 0.094 * k, 0.106 * k, 0.026), ring(0.085, 0.092 * k, 0.102 * k, 0.018)]), "black_plate", "head")
    fig.add(mk.sweep(0.0075, ring(-0.120, 0.076 * k, 0.084 * k, 0.030, 0.052), 6, closed=True), "steel_trim", "head", max_lod=1)

    def front(x, y, lift=0.0):
        a = math.asin(min(max(x / (0.094 * k), -0.95), 0.95))
        return c + Vector((x, y, 0.004 + 0.105 * k * math.cos(a) + 0.028 * max(0.0, math.cos(a)) ** 7 + lift))

    for s in (1, -1):
        eye = [front(s * 0.014, 0.012, 0.004), front(s * 0.040, 0.020, 0.005), front(s * 0.072, 0.038, 0.004)]
        fig.add(tapered(eye, [0.0085, 0.0135, 0.004], 7, 0.7), "void", "head")
        fig.add(tapered([front(s * 0.026, 0.017, 0.013), front(s * 0.040, 0.021, 0.014), front(s * 0.054, 0.028, 0.012)], [0.002, 0.0042, 0.0015], 5), "arcane", "head", max_lod=1)
        fig.add(tapered([front(s * 0.012, 0.030, 0.010), front(s * 0.046, 0.044, 0.010), front(s * 0.084, 0.066, 0.004)], [0.008, 0.009, 0.005], 6), "steel_trim", "head")
        fig.add(tapered([front(s * 0.013, -0.002, 0.008), front(s * 0.030, -0.030, 0.007), front(s * 0.036, -0.120, 0.000)], [0.005, 0.007, 0.005], 5), "steel_trim", "head", max_lod=1)
        fig.add([mk.sweep(0.0028, [front(s * x, -0.045, 0.006), front(s * x * 0.9, -0.100, 0.006)], 4) for x in (0.016, 0.024)], "void", "head", max_lod=0)

    def brim_ring(y, reach, depth, lift):
        out = []
        for i in range(16):
            a = TURN * i / 16
            side = abs(math.sin(a)) ** 3
            fore = max(0.0, math.cos(a)) ** 6
            out.append(c + Vector((reach * math.sin(a) * (0.58 + 0.42 * side), y + (lift + 0.016) * side - 0.012 * fore, 0.004 + depth * math.cos(a) * (1 + 0.16 * fore))))
        return out

    low = 0.074
    rows = [brim_ring(low - 0.010, 0.096 * k, 0.104 * k, 0.0), brim_ring(low, brim, 0.122 * k, 0.012 + spread), brim_ring(low + 0.016, brim * 0.98, 0.120 * k, 0.014 + spread)]
    tip = c + Vector((0, low + spire, -0.012))
    for t, hollow in ((0.22, 0.16), (0.48, 0.20), (0.74, 0.14)):
        rows.append([Vector((p.x * (1 - t) * (1 - hollow), p.y + (tip.y - p.y) * t, tip.z + (p.z - tip.z) * (1 - t) * (1 - hollow * 0.5))) for p in rows[2]])
    rows.append([tip + (p - c) * 0.03 for p in rows[3]])
    fig.add(loft(rows), "black_plate", "head")
    fig.add(mk.sweep(0.0085, [(a + b) / 2 for a, b in zip(rows[1], rows[2])], 6, closed=True), "steel_trim", "head")
    crest = [c + Vector((0, -0.165, 0.120 * k + 0.012)), front(0, -0.06, 0.008), front(0, 0.035, 0.010), rows[1][0] + Vector((0, 0.012, 0.004)), rows[3][0] + Vector((0, 0, 0.005)), rows[4][0] + Vector((0, 0, 0.004)), rows[5][0] + Vector((0, 0, 0.004)), tip + Vector((0, 0.022, 0))]
    fig.add(tapered(crest, [0.004, 0.0095, 0.010, 0.013, 0.010, 0.008, 0.006, 0.002], 6), "steel_trim", "head")
    fig.add([mk.sweep(0.0055, [rows[r][i] for r in (3, 4, 5, 6)], 5) for i in (4, 8, 12)], "steel_trim", "head", max_lod=1)
    pane = rows[2][0].lerp(rows[3][0], 0.8)
    diamond(fig, pane + Vector((0, 0.0, 0.006)), (0, 0.45, 1), (0.018, 0.036), "head", depth=0.007)
    neck = Vector(fig.joints["neck"])
    fig.add(mk.lathe([(0, -0.03), (0.070, -0.03), (0.066, 0.10), (0, 0.10)], 14, Matrix.Translation(neck + Vector((0, 0, 0.02))) @ UPRIGHT), "robe_dark", "neck")


# ---- plate ------------------------------------------------------------------------------------------------------------


def cuirass(fig, trim="steel_trim", keel=0.034, gem=(0.040, 0.066)):
    """Keeled breastplate ending in a point, back plate, two belly lames and the arcane badge."""
    axis = fig.torso()
    neck, waist = fig.joints["neck"].y, fig.joints["spine"].y

    def breast(u, v):
        s = 2 * u - 1
        top, low = neck - 0.045 - 0.030 * (1 - abs(s)) ** 2, waist + 0.150 + 0.060 * abs(s) - 0.045 * max(0.0, 1 - 3 * abs(s))
        p, d = fig.surface(axis, top + (low - top) * v, s * 1.45, 0.018)
        return p + d * keel * (1 - abs(s)) ** 1.6 * math.sin(math.pi * (0.18 + 0.72 * v))

    def back(u, v):
        s = 2 * u - 1
        top, low = neck - 0.030, waist + 0.130
        return fig.surface(axis, top + (low - top) * v, math.pi + s * 1.40, 0.018)[0]

    middle = Vector((0, waist + 0.25, axis[0].z))
    front, rear = solved(breast, middle), solved(back, middle)
    plate_on(fig, front, "chest", trim=trim, nu=24, nv=9, thick=0.014, rim=0.0095)
    plate_on(fig, rear, "chest", trim=trim, nu=16, nv=7, thick=0.012)
    seam(fig, front, [(0.5, 0.0), (0.5, 0.98)], 0.0085, trim, "chest", max_lod=2)
    for s in (1, -1):
        seam(fig, front, [(0.5 + s * 0.02, 0.62), (0.5 + s * 0.26, 0.42), (0.5 + s * 0.46, 0.46)], 0.0065, trim, "chest")
        seam(fig, front, [(0.5 + s * 0.05, 0.10), (0.5 + s * 0.20, 0.34), (0.5 + s * 0.02, 0.62)], 0.0055, trim, "chest")
    seam(fig, rear, [(0.5, 0.0), (0.5, 1.0)], 0.008, trim, "chest")
    for k in range(2):
        def lame(u, v, k=k):
            s = 2 * u - 1
            y = waist + 0.160 - 0.052 * k - 0.075 * v + 0.022 * abs(s)
            p, d = fig.surface(axis, y, s * 1.55, 0.014 - 0.002 * k)
            return p + d * 0.012 * (1 - abs(s)) ** 2
        plate_on(fig, solved(lame, middle), None, trim=trim, nu=16, nv=2, rim=0.006, weights=lambda p, k=k: {"chest": 0.6 - 0.35 * k, "spine": 0.4 + 0.35 * k}, max_lod=2 if k == 0 else 1)
    p, n = front(0.5, 0.40)
    diamond(fig, p + n * 0.016, n + Vector((0, 0.1, 0)), gem, "chest", trim=trim, depth=0.014)
    return front


def pauldron(fig, size=1.0, reach=0.19, point=0.075, flick=0.0, layers=2, trim="steel_trim", guard=0.0, droop=0.10):
    """Roof-shaped shoulder plates drawn out to a point; `guard` raises a standing crest beside the neck."""
    at = Vector(fig.joints["upperarm_l"])
    for k in range(layers):
        def roof(u, v, k=k):
            a = 2 * u - 1
            shoulder = 1 - abs(a)
            x = -0.085 + (reach + 0.085 - 0.030 * k + point * shoulder ** 0.9) * v
            y = 0.100 - 0.060 * k - droop * v ** 2 * (1 + 0.5 * k) - 0.105 * abs(a) ** 1.5 * (0.75 + 0.35 * v) + flick * v ** 3 * shoulder + 0.022 * shoulder
            return at + Vector((x, y, 0.005 + a * (0.112 + 0.022 * v))) * size
        s = solved(roof, at + Vector((-0.02, -0.16, 0)))
        bone = "shoulder_l" if k == 0 else "upperarm_l"
        plate_on(fig, s, bone, trim=trim, nu=12, nv=7, thick=0.014, rim=0.0105 * size, mirror=True)
        seam(fig, s, [(0.5, 0.0), (0.5, 1.0)], 0.0095 * size, trim, bone, mirror=True, max_lod=2)
        if k == 0:
            for d in (1, -1):
                seam(fig, s, [(0.5 + d * 0.40, 0.18), (0.5 + d * 0.22, 0.62), (0.5 + d * 0.05, 0.80)], 0.0055, trim, bone, mirror=True)
            fig.add(rivets([(p + n * 0.012, n) for p, n in (s(0.5 + d * 0.33, v) for d in (1, -1) for v in (0.12, 0.80))], 0.0085), trim, bone, mirror=True, max_lod=0)
    if guard:
        def crest(u, v):
            a = 2 * u - 1
            return at + Vector((-0.080 + 0.045 * v + 0.02 * a * a, 0.055 + guard * v * (1 - 0.55 * abs(a) ** 1.4), 0.005 + a * 0.115)) * size
        s = solved(crest, at + Vector((-0.30, 0, 0)))
        plate_on(fig, s, "shoulder_l", trim=trim, nu=12, nv=4, thick=0.013, rim=0.010 * size, mirror=True)


def vambrace(fig, wing=0.10, r0=0.052, r1=0.044, trim="steel_trim", under="robe_dark"):
    """Plate forearm with a pointed elbow wing and a flared, trimmed cuff; the upper arm in dark mail."""
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.04), (r0 * 1.12, 0.06), (r0 * 1.20, 0.35), (r0 * 1.05, 0.88), (0, 0.92)], under, 14)
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add(mk.lathe([(0, 0.05 * length), (r0 * 1.10, 0.06 * length), (r0 * 1.22, 0.30 * length), (r1 * 1.15, 0.72 * length), (r1 * 1.55, 0.98 * length), (r1 * 1.30, 0.98 * length), (0, 0.80 * length)], 16, m), "black_plate", "forearm_l", mirror=True)
    fig.add([mk.ring(r1 * 1.68, r1 * 1.35, 0.955 * length, 0.995 * length, 16, m), mk.ring(r0 * 1.30, r0, 0.27 * length, 0.31 * length, 16, m)], trim, "forearm_l", mirror=True)
    ball(fig, "forearm_l", r0 * 1.10, "black_plate")
    out = m.to_3x3().inverted() @ Vector((1, 0, 0.25))
    f = m @ Matrix.Rotation(math.atan2(out.y, out.x), 4, "Z")
    base, x0 = Vector(), r0 * 1.12

    def wing_at(u, v):
        a = 2 * u - 1
        z = length * (-0.30 + 0.95 * v) + (0.5 - v) * 0.02
        lift = x0 + 0.012 + wing * (1 - v) ** 1.8 * 0.55 - r0 * 0.12 * v
        half = (0.052 + 0.022 * math.sin(math.pi * min(v * 1.2, 1.0))) * (0.10 + 0.90 * smooth(0.0, 0.35, v))
        return f @ Vector((lift - 0.030 * a * a, a * half, z)) + base

    s = solved(wing_at, Vector(fig.joints["forearm_l"]).lerp(fig.joints["hand_l"], 0.4))
    plate_on(fig, s, "forearm_l", trim=trim, nu=8, nv=8, thick=0.012, rim=0.008, mirror=True)
    seam(fig, s, [(0.5, 0.0), (0.5, 1.0)], 0.007, trim, "forearm_l", mirror=True, max_lod=1)


def tasset(fig, angle, half=(0.085, 0.115), drop=0.10, trim="steel_trim", tilt=0.16):
    """Hip plate hanging from the belt over the thigh, mirrored."""
    axis = fig.torso()
    hips = fig.joints["pelvis"].y

    def point(u, v):
        s = 2 * u - 1
        a = angle + s * half[0] / 0.17
        y = hips + 0.045 - drop * 0.2 - 2 * half[1] * v * (1 - 0.18 * abs(s) ** 2)
        p, d = fig.surface(axis, max(y, hips - 0.10), a, 0.034)
        return Vector((p.x, y, p.z)) + d * (tilt * v * 0.22 + 0.016 * (1 - s * s))

    s = solved(point, (0, hips - 0.1, axis[0].z))
    plate_on(fig, s, None, trim=trim, nu=8, nv=5, thick=0.013, rim=0.009, mirror=True, weights=lambda p: {"pelvis": 0.55, "thigh_l" if p.x > 0 else "thigh_r": 0.45})
    fig.add(mk.sweep(0.0055, [Vector(s(u, v)[0]) + Vector(s(u, v)[1]) * 0.012 for u, v in ((0.22, 0.25), (0.78, 0.25), (0.70, 0.75), (0.5, 0.86), (0.30, 0.75))], 5, closed=True), trim, weights=lambda p: {"pelvis": 0.55, "thigh_l" if p.x > 0 else "thigh_r": 0.45}, mirror=True, max_lod=0)


def leg_plate(fig, size=1.0, trim="steel_trim", cloth="robe_dark"):
    """Greaves with a keel, pointed knee cops, dark padding on the thighs."""
    limb(fig, "thigh_l", "shin_l", [(0, 0.02), (0.082 * size, 0.04), (0.086 * size, 0.30), (0.066 * size, 0.90), (0, 0.98)], cloth, 14)
    limb(fig, "shin_l", "foot_l", [(0, 0.02), (0.058 * size, 0.04), (0.070 * size, 0.28), (0.060 * size, 0.62), (0.052 * size, 0.88), (0.064 * size, 0.98), (0, 1.0)], "black_plate", 16)
    knee, foot = Vector(fig.joints["shin_l"]), Vector(fig.joints["foot_l"])

    def cop(u, v):
        a, y = (2 * u - 1) * 1.35, 0.115 - 0.205 * v
        r = (0.076 + 0.020 * math.sin(math.pi * v)) * size
        point = 0.030 * max(0.0, 1 - abs(2 * u - 1) * 1.6)
        return knee + Vector((r * math.sin(a), y * size - 0.03 * abs(2 * u - 1), r * math.cos(a) + point * math.sin(math.pi * v)))

    plate_on(fig, solved(cop, knee), "shin_l", trim=trim, nu=10, nv=6, thick=0.012, rim=0.0085, mirror=True)
    keel = [knee.lerp(foot, t) + Vector((0, 0, r * size)) for t, r in ((0.16, 0.074), (0.32, 0.082), (0.65, 0.074), (0.92, 0.066))]
    fig.add(tapered(keel, [0.006, 0.012, 0.010, 0.006], 5), trim, "shin_l", mirror=True, max_lod=1)
    m, length = along(fig, "shin_l", "foot_l")
    fig.add(mk.ring(0.074 * size, 0.05 * size, 0.90 * length, 0.95 * length, 16, m), trim, "shin_l", mirror=True, max_lod=1)
    sabaton(fig, size, trim)


def sabaton(fig, size=1.0, trim="steel_trim"):
    """Pointed plate shoe with overlapping lames."""
    foot = Vector(fig.joints["foot_l"])
    x, heel = foot.x, foot.z - 0.085 * size
    sections = ((0.0, 0.034, 0.080), (0.04, 0.048, 0.112), (0.13, 0.054, 0.108), (0.20, 0.055, 0.082), (0.27, 0.047, 0.062), (0.33, 0.028, 0.048), (0.385, 0.004, 0.034))
    fig.add(loft([oval((x + 0.03 * z, 0.018, heel + z * size), w * size, h * size - 0.018, 0.018, 14, 0.85) for z, w, h in sections]), "black_plate", "foot_l", mirror=True)
    for z, w, h in ((0.155, 0.0575, 0.102), (0.215, 0.0555, 0.079), (0.275, 0.0475, 0.0625)):
        arch = [Vector((x + 0.03 * z + w * size * math.cos(a), 0.012 + (h * size - 0.010) * math.sin(a) ** 0.8, heel + z * size)) for a in (math.pi * k / 10 for k in range(11))]
        fig.add(mk.sweep(0.0055, arch, 5), trim, "foot_l", mirror=True, max_lod=1)
    fig.add(tapered([Vector((x + 0.03 * z, h * size + 0.002, heel + z * size)) for z, h in ((0.14, 0.106), (0.24, 0.072), (0.33, 0.050), (0.395, 0.034))], [0.004, 0.008, 0.007, 0.002], 5), trim, "foot_l", mirror=True, max_lod=1)


# ---- lamps ------------------------------------------------------------------------------------------------------------


def lamp(fig, m, size, bone, metal="gilt", posts=5):
    """Arcane lantern along local +Z, centred on the flame: roofed glass cylinder in a cage with a pendant tip."""
    s = size
    fig.add(mk.lathe([(0, 0.098 * s), (0.014 * s, 0.096 * s), (0.026 * s, 0.076 * s), (0.056 * s, 0.056 * s), (0.056 * s, 0.044 * s), (0, 0.044 * s)], 14, m), metal, bone)
    fig.add(mk.lathe([(0, -0.106 * s), (0.008 * s, -0.098 * s), (0.026 * s, -0.076 * s), (0.056 * s, -0.062 * s), (0.056 * s, -0.050 * s), (0, -0.050 * s)], 14, m), metal, bone)
    fig.add(mk.tube(0.040 * s, -0.052 * s, 0.046 * s, 14, 0, m), "arcane_pane", bone)
    fig.add([mk.box((0.040 * s * math.cos(a), 0.040 * s * math.sin(a), 0), (0.010 * s, 0.010 * s, 0.040 * s), 0.004 * s, 1, m) for a in (TURN * (k + 0.5) / 4 for k in range(4))], "arcane", bone)
    fig.add([mk.sweep(0.0042 * s, [m @ Vector((0.050 * s * math.cos(a), 0.050 * s * math.sin(a), z * s)) for z in (-0.054, 0.048)], 5) for a in (TURN * k / posts for k in range(posts))], metal, bone, max_lod=1)
    fig.add([mk.ring(0.060 * s, 0.048 * s, z * s - 0.004 * s, z * s + 0.004 * s, 16, m) for z in (0.050, -0.056)], metal, bone, max_lod=1)


def spike(fig, base, direction, length, radius, material, bone, collar=True, max_lod=2):
    m = mk.frame(Vector(base), direction)
    profile = [(0, -0.01), (radius * 0.55, -0.01), (radius, length * 0.18), (radius * 0.45, length * 0.32), (0, length)]
    fig.add(mk.lathe(profile, 6, m), material, bone, max_lod=max_lod)
    if collar:
        fig.add(mk.ring(radius * 1.15, radius * 0.4, -0.008, 0.006, 10, m), material, bone, max_lod=1)


def done(fig, tile, budgets):
    finish(fig, tile=tile, budgets=budgets, prefix="blacksteam", folder_name="blacksteam")

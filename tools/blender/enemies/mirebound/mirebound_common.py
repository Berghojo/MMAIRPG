"""Shared Mirebound pieces: moss mats and hanging strands, gnarled roots, mushrooms, copper limbs, lanterns. The figures
stand on the humanoid skeleton only; no human flesh is used."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from enemy_kit import (Figure, Matrix, Prop, Vector, body_path, dome, ellipsoid, finish, gear, loft, mk, on, oval, rivets, smooth, tapered)  # noqa: E402,F401

SIDES = (("l", 1), ("r", -1))
LENGTHS = (0.9, 0.45, 1.0, 0.6, 0.3, 0.8, 0.5, 1.1, 0.4, 0.7, 0.95, 0.35)
LEANS = (0.3, -0.5, 0.1, 0.6, -0.2, -0.6, 0.4, 0.0, -0.35, 0.5)


def pick(pattern, i):
    return pattern[i % len(pattern)]


def curve(points, count):
    """Catmull-Rom path through hand-set points."""
    pts = [Vector(p) for p in points]
    out = []
    for i in range(count):
        x = i / (count - 1) * (len(pts) - 1)
        k = min(int(x), len(pts) - 2)
        t = x - k
        a, b, c, d = pts[max(k - 1, 0)], pts[k], pts[k + 1], pts[min(k + 2, len(pts) - 1)]
        out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out


def gnarled(points, r0, r1, count=14, segments=9, ridges=3, depth=0.16, twist=0.45, flare=0.0):
    """A ridged, twisting root or branch from radius r0 to r1; `flare` widens the last quarter (a foot)."""
    path = curve(points, count)
    loops, side = [], None
    for i, p in enumerate(path):
        ahead = (path[min(i + 1, count - 1)] - path[max(i - 1, 0)]).normalized()
        side = side or ahead.cross(Vector((0, 0, 1)) if abs(ahead.z) < 0.9 else Vector((0, 1, 0)))
        side = (side - ahead * side.dot(ahead)).normalized()
        up = ahead.cross(side)
        t = i / (count - 1)
        r = r0 + (r1 - r0) * t + flare * max(0.0, t - 0.75) * 4
        r *= 1 + 0.10 * math.sin(i * 2.1)
        loop = []
        for k in range(segments):
            a = 2 * math.pi * k / segments
            rr = r * (1 + depth * math.sin(ridges * a + twist * i))
            loop.append(p + side * (rr * math.cos(a)) + up * (rr * math.sin(a)))
        loops.append(loop)
    return loft(loops)


def strand(root, out, length, width=0.016, lean=0.0):
    """One flat lock of hanging moss, thrown a little outwards before it drops."""
    out = Vector(out)
    side = Vector((out.z, 0, -out.x))
    side = side.normalized() if side.length > 1e-4 else Vector((1, 0, 0))
    root = Vector(root)
    path = [root, root + out * 0.03 + Vector((0, -0.18 * length, 0)) + side * lean * 0.02,
            root + out * 0.035 + Vector((0, -0.60 * length, 0)) + side * lean * 0.05, root + out * 0.022 + Vector((0, -length, 0)) + side * lean * 0.04]
    return tapered(path, [width * 0.9, width, width * 0.62, width * 0.10], 5, 0.55)


def fringe(rim, length, width=0.018, start=0):
    """Hanging strands along [(point, outward)]: hand-set lengths, leaning both ways."""
    return [strand(p, n, length * pick(LENGTHS, i + start), width * (0.8 + 0.4 * pick(LENGTHS, 3 * i + start)), pick(LEANS, i + start)) for i, (p, n) in enumerate(rim)]


def mat(surface, nu, nv, thick=0.022, bumps=0.012):
    """A cushion of moss on surface(u, v) -> (point, normal)."""
    def lumpy(u, v):
        p, n = surface(u, v)
        n = Vector(n).normalized()
        swell = bumps * (math.sin(17 * u + 4 * v) + math.sin(23 * v - 9 * u + 1.7))
        return Vector(p) + n * swell * smooth(0.0, 0.15, min(u, 1 - u, v, 1 - v) + 0.03), n

    return mk.shell(lumpy, nu, nv, thick)


def clump(point, normal, size, strands=5, hang=0.0):
    """A small cushion with a few strands below it."""
    m = on(point, normal)
    parts = [ellipsoid((0, 0, 0), (size, size * 0.8, size * 0.42), 10, 6, m)]
    n = Vector(normal)
    if hang:
        for k in range(strands):
            x = (k / max(strands - 1, 1) - 0.5) * 1.6 * size
            parts.append(strand(m @ Vector((x, -size * 0.35, size * 0.15)), n, hang * pick(LENGTHS, k), size * 0.30, pick(LEANS, k)))
    return parts


def mushroom(fig, base, up, height, radius, bone, bend=(0, 0, 0), max_lod=2, weights=None):
    base, up = Vector(base), Vector(up).normalized()
    top = base + up * height
    mid = base.lerp(top, 0.5) + Vector(bend)
    fig.add(tapered([base - up * 0.02, mid, top], [radius * 0.30, radius * 0.20, radius * 0.26], 9), "mushroom_flesh", bone, max_lod=max_lod, weights=weights)
    m = mk.frame(top, up)
    fig.add(mk.lathe([(0, -0.02 * radius), (radius * 0.55, -0.10 * radius), (radius * 0.93, -0.20 * radius), (radius, -0.14 * radius), (radius * 0.95, 0.02 * radius),
                      (radius * 0.72, 0.24 * radius), (radius * 0.38, 0.36 * radius), (0, 0.40 * radius)], 16, m), "mushroom_cap", bone, max_lod=max_lod, weights=weights)
    gills = [mk.box((radius * 0.58, 0, -0.15 * radius), (radius * 0.33, 0.004, radius * 0.05), 0, 0, m @ Matrix.Rotation(2 * math.pi * k / 14, 4, "Z")) for k in range(14)]
    fig.add(gills, "mushroom_flesh", bone, max_lod=0, weights=weights)


def along(fig, bone, child):
    a, b = Vector(fig.joints[bone]), Vector(fig.joints[child])
    return mk.frame(a, b - a), (b - a).length


def limb(fig, bone, child, profile, material, segments=14, max_lod=2):
    """Lathe around the bone: profile of (radius, fraction of the bone's length)."""
    m, length = along(fig, bone, child)
    fig.add(mk.lathe([(r, t * length) for r, t in profile], segments, m), material, bone, mirror=True, max_lod=max_lod)


def cuff(fig, bone, child, t, radius, width, material="copper_aged", thick=0.010, segments=14, max_lod=2):
    m, length = along(fig, bone, child)
    fig.add(mk.ring(radius, radius - thick * 1.8, t * length - width / 2, t * length + width / 2, segments, m), material, bone, mirror=True, max_lod=max_lod)


def ball(fig, bone, radius, material, offset=(0, 0, 0), max_lod=2):
    fig.add(ellipsoid(fig.joints[bone] + Vector(offset), (radius,) * 3, 12, 8), material, bone, mirror=True, max_lod=max_lod)


def plate(fig, bone, child, t, angle, half, material, lift, trim=None, bolts=True, max_lod=2, tilt=0.0):
    """A bevelled plate standing `lift` off the bone axis at `angle` from the front, with a raised trim frame and bolts."""
    a, b = Vector(fig.joints[bone]), Vector(fig.joints[child])
    down = (b - a).normalized()
    normal = Vector((math.sin(angle), 0, math.cos(angle)))
    normal = (normal - down * normal.dot(down)).normalized()
    m = on(a.lerp(b, t) + normal * lift, normal, -down) @ Matrix.Rotation(tilt, 4, "X")
    w, h, d = half
    fig.add(mk.box((0, 0, 0), half, min(d * 0.7, 0.010), 1, m), material, bone, mirror=True, max_lod=max_lod)
    if trim:
        e = max(0.007, w * 0.13)
        fig.add([mk.box((0, s * (h - e * 0.4), d * 0.6), (w + 0.004, e, d), 0.004, 1, m) for s in (1, -1)] +
                [mk.box((s * (w - e * 0.4), 0, d * 0.6), (e, h, d), 0.004, 1, m) for s in (1, -1)], trim, bone, mirror=True, max_lod=max_lod)
    if bolts:
        fig.add(rivets([(m @ Vector((sx * w * 0.86, sy * h * 0.86, d * 1.5)), m.to_3x3() @ Vector((0, 0, 1))) for sx in (1, -1) for sy in (1, -1)], 0.009), "copper_aged", bone, mirror=True, max_lod=0)
    return m


def hand(fig, size=1.0, fingers=4, reach=1.0, curl=0.55, thick=0.019, flesh="bark", tip="copper_aged", claw=0.0):
    """Jointed hand: palm block, fingers in three links curling inwards, thumb to the front."""
    wrist, r = Vector(fig.joints["hand_l"]), fig.rot["hand_l"]
    down, inward, front = r @ Vector((0, -1, 0)), r @ Vector((-1, 0, 0)), Vector((0, 0, 1))
    palm = on(wrist + down * 0.055 * size, -inward, -down)
    fig.add(mk.box((0, 0, 0), (0.048 * size, 0.052 * size, 0.021 * size), 0.012 * size, 2, palm), flesh, "hand_l", mirror=True)
    fig.add(mk.box((0, 0.004, 0.018 * size), (0.038 * size, 0.036 * size, 0.008 * size), 0.005 * size, 1, palm), tip, "hand_l", mirror=True, max_lod=1)
    roots = [(wrist + down * 0.105 * size + front * ((k / (fingers - 1) - 0.5) * 0.082 * size), down, 1.0 - 0.10 * abs(k - 1.2)) for k in range(fingers)]
    roots.append((wrist + down * 0.045 * size + front * 0.052 * size, (down + front * 0.9).normalized(), 0.8))
    for start, direction, scale in roots:
        p, d = start, direction
        for link, length in enumerate((0.052, 0.040, 0.032)):
            step = length * size * reach * scale
            q = p + d * step
            r0 = thick * size * (1 - 0.16 * link)
            last = link == 2
            end = q + d * claw * size if last and claw else q
            fig.add(tapered([p - d * r0 * 0.2, p.lerp(q, 0.5), q, end + d * 0.001], [r0 * 0.92, r0 * 0.86, r0 * (0.72 if last else 0.9), r0 * (0.12 if last and claw else 0.6)], 7),
                    tip if last or link == 0 else flesh, "hand_l", mirror=True, max_lod=2 if link < 2 or claw else 1)
            p = q
            d = (d * math.cos(curl) + inward * math.sin(curl)).normalized()


def lantern(fig, top, size, bone):
    """Caged bog light hanging from a chain; `top` is the hook."""
    top = Vector(top)
    up = Matrix.Rotation(-math.pi / 2, 4, "X")
    for k in range(3):
        fig.add(mk.sweep(0.0045 * size, [top + Vector(((0.012 * math.cos(a)) * (k % 2), -0.018 * size - k * 0.026 * size + 0.017 * size * math.sin(a), 0.012 * math.cos(a) * ((k + 1) % 2)))
                                         for a in (2 * math.pi * j / 8 for j in range(8))], 4, closed=True), "copper_aged", bone, max_lod=1)
    c = top + Vector((0, -0.17 * size, 0))
    m = Matrix.Translation(c) @ up
    fig.add(mk.lathe([(0, 0.085 * size), (0.018 * size, 0.080 * size), (0.030 * size, 0.062 * size), (0.062 * size, 0.040 * size), (0.062 * size, 0.030 * size), (0, 0.030 * size)], 6, m), "copper_aged", bone)
    fig.add(mk.lathe([(0, -0.070 * size), (0.052 * size, -0.070 * size), (0.058 * size, -0.058 * size), (0, -0.058 * size)], 6, m), "copper_aged", bone)
    fig.add(mk.lathe([(0, -0.10 * size), (0.012 * size, -0.09 * size), (0.022 * size, -0.07 * size)], 6, m), "copper_aged", bone, max_lod=1)
    fig.add(mk.lathe([(0, -0.055 * size), (0.028 * size, -0.030 * size), (0.034 * size, 0.0), (0.020 * size, 0.025 * size), (0, 0.032 * size)], 6, m), "bog_glow", bone)
    fig.add([mk.sweep(0.0045 * size, [c + Vector((0.052 * size * math.cos(a), -0.06 * size, 0.052 * size * math.sin(a))), c + Vector((0.052 * size * math.cos(a), 0.034 * size, 0.052 * size * math.sin(a)))], 4)
             for a in (2 * math.pi * (k + 0.5) / 6 for k in range(6))], "copper_aged", bone, max_lod=1)


def toes(fig, count, length, thick, material, tip=None, width=0.075, height=0.05):
    """A splayed foot: instep block and toes, sole on the ground."""
    foot = Vector(fig.joints["foot_l"])
    heel = foot.z - 0.06
    fig.add(loft([oval((foot.x, height * 0.3, z), w, h, height * 0.3, 12, 0.8) for z, w, h in
                  ((heel, width * 0.55, height * 0.7), (heel + 0.05, width * 0.8, height * 1.25), (heel + 0.12, width, height), (heel + 0.17, width * 0.9, height * 0.55))]),
            material, "foot_l", mirror=True)
    for k in range(count):
        s = k / (count - 1) - 0.5
        a = Vector((foot.x + s * width * 1.5, thick * 0.9, heel + 0.14))
        d = Vector((math.sin(s * 0.8), 0, math.cos(s * 0.8)))
        fig.add(tapered([a, a + d * length * 0.5 + Vector((0, thick * 0.35, 0)), a + d * length], [thick, thick * 0.95, thick * 0.55], 8), material, "foot_l", mirror=True)
        if tip:
            e = a + d * length * 0.9
            fig.add(tapered([e, e + d * length * 0.2, e + d * length * 0.42 - Vector((0, thick * 0.6, 0))], [thick * 0.62, thick * 0.4, thick * 0.08], 6), tip, "foot_l", mirror=True, max_lod=1)


def done(fig, tile, budgets):
    finish(fig, tile=tile, budgets=budgets, prefix="mirebound", folder_name="mirebound")

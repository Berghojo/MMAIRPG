"""Shared Ashcoil pieces: riveted boiler hulls, barred furnace mouths, chimneys with glowing windows, trimmed plate lames,
segmented iron hands and split-toe boots. The machines stand on the humanoid skeleton only."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
sys.path.insert(0, os.path.join(HERE, "..", "mirebound"))
from enemy_kit import valve_wheel  # noqa: E402,F401
from mirebound_common import (Figure, Matrix, Prop, SIDES, Vector, along, ball, body_path, cuff, curve, ellipsoid, finish, gear, limb, loft, mk, on, oval, plate, rivets, smooth, tapered)  # noqa: E402,F401

UPRIGHT = Matrix.Rotation(-math.pi / 2, 4, "X")
TURN = 2 * math.pi


class Hull:
    """A riveted boiler body: rings of (height, radius) around `centre`, `depth` times as deep as wide."""

    def __init__(self, centre, profile, depth=0.9, segments=30):
        self.centre, self.profile, self.depth, self.segments = Vector(centre), profile, depth, segments

    def at(self, a, y, lift=0.0):
        for (ya, ra), (yb, rb) in zip(self.profile, self.profile[1:]):
            if y <= yb:
                t = max(0.0, (y - ya) / (yb - ya))
                r, slope = ra + (rb - ra) * t, (ra - rb) / (yb - ya)
                break
        else:
            r, slope = self.profile[-1][1], 2.0
        n = Vector((math.sin(a), min(max(slope, -1.5), 2.5), self.depth * math.cos(a))).normalized()
        return self.centre + Vector((r * math.sin(a), y, self.depth * r * math.cos(a))) + n * lift, n

    def body(self, fig, material, bone):
        bottom, top = self.profile[0], self.profile[-1]
        m = Matrix.Translation(self.centre) @ Matrix.Diagonal((1, 1, self.depth, 1)) @ UPRIGHT
        fig.add(mk.lathe([(0, bottom[0])] + [(r, y) for y, r in self.profile] + [(0, top[0] + 0.015)], self.segments, m), material, bone)

    def hoop(self, fig, y, radius, material, bone, studs=0, stud_material="bronze", max_lod=2):
        fig.add(mk.sweep(radius, [self.at(TURN * k / self.segments, y, radius * 0.25)[0] for k in range(self.segments)], 7, closed=True), material, bone, max_lod=max_lod)
        if studs:
            fig.add(rivets([self.at(TURN * (k + 0.5) / studs, y, radius * 1.15) for k in range(studs)], radius * 0.62), stud_material, bone, max_lod=0)

    def patch(self, fig, a0, a1, y0, y1, material, bone, lift=0.004, thick=0.014, trim=None, studs=True, max_lod=2):
        lame(fig, lambda u, v: self.at(a0 + (a1 - a0) * u, y1 + (y0 - y1) * v, lift), material, bone, trim, thick, max(3, int(abs(a1 - a0) * 6)), 4, studs, max_lod)


def lame(fig, surface, material, bone, trim="bronze", thick=0.014, nu=10, nv=4, studs=True, max_lod=2, rim=0.008, mirror=False, weights=None):
    """One armour plate on surface(u, v) -> (point, normal) with a raised rim along its outline and rivets inside it."""
    fig.add(mk.shell(surface, nu, nv, thick), material, bone, mirror=mirror, max_lod=max_lod, weights=weights)

    def lifted(u, v, h):
        p, n = surface(u, v)
        return Vector(p) + Vector(n).normalized() * h

    if trim:
        path = [(k / nu, 0) for k in range(nu)] + [(1, k / nv) for k in range(nv)] + [(1 - k / nu, 1) for k in range(nu)] + [(0, 1 - k / nv) for k in range(nv)]
        fig.add(mk.sweep(rim, [lifted(u, v, thick * 0.65) for u, v in path], 6, closed=True), trim, bone, mirror=mirror, max_lod=max_lod, weights=weights)
    if studs:
        spots = [(u, v) for u in (0.12, 0.37, 0.63, 0.88) for v in (0.16, 0.84)]
        fig.add(rivets([(lifted(u, v, thick * 0.9), Vector(surface(u, v)[1]).normalized()) for u, v in spots], 0.0085), "bronze", bone, mirror=mirror, max_lod=0, weights=weights)


def bowl(centre, radii, a0, a1, p0, p1):
    """Ellipsoid patch: azimuth a (0 = front, + = left), polar p from the crown downwards."""
    centre = Vector(centre)

    def surface(u, v):
        a, p = a0 + (a1 - a0) * u, p0 + (p1 - p0) * v
        d = Vector((math.sin(p) * math.sin(a), math.cos(p), math.sin(p) * math.cos(a)))
        n = Vector((d.x / radii[0], d.y / radii[1], d.z / radii[2])).normalized()
        return centre + Vector((d.x * radii[0], d.y * radii[1], d.z * radii[2])), n

    return surface


def studs(fig, m, radius, z, count, size, bone, material="bronze", mirror=False):
    out = m.to_3x3()
    fig.add(rivets([(m @ Vector((radius * math.cos(a), radius * math.sin(a), z)), out @ Vector((math.cos(a), math.sin(a), 0))) for a in (TURN * k / count for k in range(count))], size),
            material, bone, mirror=mirror, max_lod=0)


def round_furnace(fig, m, radius, bone, bars=5):
    """Round barred furnace door, local +Z outwards."""
    fig.add([mk.ring(radius * 1.32, radius, -0.05, radius * 0.40, 24, m), mk.ring(radius * 1.48, radius * 1.26, -0.05, radius * 0.22, 24, m)], "bronze", bone)
    fig.add(mk.tube(radius * 1.03, -0.05, radius * 0.08, 20, 0, m), "furnace", bone)
    step = 2 * radius / (bars + 1)
    fig.add([mk.box((x, 0, radius * 0.24), (radius * 0.085, math.sqrt(max(radius * radius - x * x, 1e-4)), radius * 0.09), 0.003, 1, m) for x in (-radius + step * (k + 1) for k in range(bars))], "gunmetal", bone)
    studs(fig, m, radius * 1.40, radius * 0.16, 10, radius * 0.085, bone, "gunmetal")


def arched_furnace(fig, m, half, low, spring, bone, bars=5, depth=0.05):
    """Barred mouth with a flat sill and a round arch: width 2*half, sill at y=low, arch springing at y=spring."""
    arch = [(half * math.cos(math.pi * k / 12), spring + half * 0.82 * math.sin(math.pi * k / 12)) for k in range(13)]
    outline = [(half, low)] + arch + [(-half, low)]
    glow = [m @ Vector((x * 1.03, y, 0.006)) for x, y in outline]
    back = [m @ Vector((x * 1.03, y, -0.05)) for x, y in outline]
    fig.add(loft([back, glow]), "furnace", bone)
    wide = 1 + 0.20
    fig.add(mk.sweep(half * 0.115, [m @ Vector((x * wide * 0.96, low - half * 0.08 if y == low else y + half * 0.06, depth * 0.35)) for x, y in outline], 7, closed=True), "bronze", bone)
    fig.add(mk.sweep(half * 0.075, [m @ Vector((x * wide * 1.10, low - half * 0.20 if y == low else y + half * 0.17, depth * 0.05)) for x, y in outline], 6, closed=True), "gunmetal", bone, max_lod=1)
    step = 2 * half / (bars + 1)
    parts = []
    for k in range(bars):
        x = -half + step * (k + 1)
        top = spring + half * 0.82 * math.sqrt(max(0.0, 1 - (x / half) ** 2))
        parts.append(mk.box((x, (low + top) / 2, depth * 0.45), (half * 0.052, (top - low) / 2, depth * 0.20), 0.003, 1, m))
    parts.append(mk.box((0, low + (spring - low) * 0.42, depth * 0.40), (half, half * 0.040, depth * 0.13), 0.002, 1, m))
    fig.add(parts, "gunmetal", bone)
    normal = m.to_3x3() @ Vector((0, 0, 1))
    fig.add(rivets([(m @ Vector((x * wide * 0.96, y + half * 0.06, depth * 0.35 + half * 0.105)), normal) for x, y in arch[::2]], half * 0.055), "gunmetal", bone, max_lod=0)


def chimney(fig, base, lean, height, radius, bone, windows=False, bands=3, cap=1.38):
    m = mk.frame(Vector(base), lean)
    r = radius
    fig.add(mk.lathe([(0, -0.05), (r * 1.15, -0.05), (r * 1.12, height * 0.05), (r, height * 0.09), (r * 0.94, height * 0.90), (r * 0.94, height), (r * 0.70, height), (r * 0.70, height * 0.82), (0, height * 0.82)], 14, m), "gunmetal", bone)
    fig.add(mk.tube(r * 0.72, height * 0.70, height * 0.87, 10, 0, m), "furnace", bone, max_lod=1)
    spots = [0.10, 0.52, 0.80][:bands]
    fig.add([mk.ring(r * 1.17, r * 0.8, height * t, height * t + r * 0.36, 14, m) for t in spots], "bronze", bone, max_lod=1)
    fig.add([mk.ring(r * cap, r * 0.70, height - r * 0.34, height + r * 0.10, 14, m)], "bronze", bone)
    if windows:
        lo, hi = height * 0.20, height * 0.48
        fig.add(mk.tube(r * 1.02, lo, hi, 14, 0, m), "furnace", bone)
        fig.add([mk.box((r * 1.03 * math.cos(a), r * 1.03 * math.sin(a), (lo + hi) / 2), (r * 0.11, r * 0.11, (hi - lo) / 2), 0.002, 1, m) for a in (TURN * k / 8 for k in range(8))], "gunmetal", bone)
        fig.add([mk.ring(r * 1.20, r * 0.9, z - r * 0.12, z + r * 0.12, 14, m) for z in (lo, hi)], "bronze", bone, max_lod=1)
    studs(fig, m, r * 1.17, height * 0.10 + r * 0.18, 7, r * 0.10, bone, "gunmetal")
    return m


def valve(fig, centre, normal, radius, bone, mirror=False, material="bronze_red"):
    m = on(centre, normal)
    fig.add(valve_wheel(radius, m, 5, radius * 0.105), material, bone, mirror=mirror)
    fig.add(mk.tube(radius * 0.13, -radius * 0.75, 0.02, 8, 0, m), "gunmetal", bone, mirror=mirror, max_lod=1)


def iron_hand(fig, size=1.0, fingers=4, curl=0.45, claw=0.0, knuckle="gunmetal", spread=0.0):
    """Blocky segmented fingers: every link its own bevelled box with a bronze joint pin, blunt or clawed tips."""
    wrist, r = Vector(fig.joints["hand_l"]), fig.rot["hand_l"]
    down, inward, front = r @ Vector((0, -1, 0)), r @ Vector((-1, 0, 0)), Vector((0, 0, 1))
    front = (front - down * front.dot(down)).normalized()
    palm = on(wrist + down * 0.055 * size, -inward, -down)
    fig.add(mk.box((0, 0, 0), (0.052 * size, 0.050 * size, 0.026 * size), 0.010 * size, 2, palm), knuckle, "hand_l", mirror=True)
    fig.add(mk.box((0, 0.002, 0.024 * size), (0.042 * size, 0.034 * size, 0.008 * size), 0.004 * size, 1, palm), "bronze", "hand_l", mirror=True, max_lod=1)
    roots = []
    for k in range(fingers):
        s = k / (fingers - 1) - 0.5
        roots.append((wrist + down * 0.102 * size + front * (s * 0.088 * size), (down + front * (s * spread)).normalized(), 1.0 - 0.12 * abs(2 * s)))
    roots.append((wrist + down * 0.040 * size + front * 0.055 * size, (down * 0.75 + front * 0.8).normalized(), 0.82))
    for start, direction, scale in roots:
        p, d = start, direction
        side = d.cross(inward).normalized()
        for link, length in enumerate((0.046, 0.036, 0.030)):
            step = length * size * scale
            q = p + d * step
            w = 0.0125 * size * (1 - 0.13 * link)
            last = link == 2
            if last and claw:
                fig.add(tapered([p, p.lerp(q, 0.6), q + d * claw * size + inward * claw * 0.25 * size], [w * 1.15, w * 1.0, w * 0.10], 6), "bronze", "hand_l", mirror=True)
            else:
                fig.add(mk.box((0, 0, 0), (w, step * 0.47, w * 1.05), w * 0.32, 1, on(p.lerp(q, 0.5), -inward, d)), knuckle, "hand_l", mirror=True)
            fig.add(mk.tube(w * 0.92, -w * 1.12, w * 1.12, 8, 0, mk.frame(p, side)), "bronze", "hand_l", mirror=True, max_lod=0)
            p = q
            d = (d * math.cos(curl) + inward * math.sin(curl)).normalized()


def boot(fig, width=0.075, length=0.26, height=0.075, toes=2, trim=True):
    """Heavy iron foot with split, faceted toes and a bronze ankle band."""
    foot = Vector(fig.joints["foot_l"])
    heel = foot.z - length * 0.30
    fig.add(loft([oval((foot.x, height * 0.52, z), w, h, height * 0.52, 12, 0.7) for z, w, h in
                  ((heel, width * 0.62, height * 0.55), (heel + length * 0.10, width * 0.86, height * 1.05), (heel + length * 0.38, width * 0.94, height * 1.10), (heel + length * 0.56, width * 0.86, height * 0.50))]),
            "gunmetal", "foot_l", mirror=True)
    span = 2 * width / toes
    for k in range(toes):
        s = k - (toes - 1) / 2
        x, z0 = foot.x + s * span * 1.02, heel + length * 0.46
        turn = Matrix.Translation((x, 0, z0)) @ Matrix.Rotation(s * 0.16, 4, "Y")
        side = [(0.0, 0.0), (length * 0.50, 0.0), (length * 0.53, height * 0.26), (length * 0.36, height * 0.86), (length * 0.10, height * 1.16), (0.0, height * 1.10)]
        fig.add(mk.slab(side, span * 0.455, height * 0.13, 1, turn), "iron_pale", "foot_l", mirror=True)
        fig.add(mk.box((0, height * 0.98, length * 0.16), (span * 0.30, height * 0.06, length * 0.055), 0.003, 1, turn @ Matrix.Rotation(0.18, 4, "X")), "bronze", "foot_l", mirror=True, max_lod=0)
    if trim:
        fig.add(mk.sweep(height * 0.13, [Vector((foot.x + width * 0.93 * math.sin(a), height * 1.05 + 0.02 * math.cos(a) * -1, foot.z - 0.010 + width * 0.88 * math.cos(a))) for a in (TURN * k / 14 for k in range(14))], 6, closed=True), "bronze", "foot_l", mirror=True, max_lod=1)


def gauntlet(fig, bone, child, r0, r1, t0, t1, mirror=True, bands=(0.10, 0.90), band=0.030, material="gunmetal", segments=16):
    """A cylinder armour sleeve around the bone from fraction t0 to t1 with raised, riveted bands."""
    m, length = along(fig, bone, child)
    a, b = t0 * length, t1 * length
    fig.add(mk.lathe([(0, a), (r0 * 0.90, a), (r0, a + 0.012), (r1, b - 0.012), (r1 * 0.90, b), (r1 * 0.72, b), (r1 * 0.72, b - 0.03), (0, b - 0.03)], segments, m), material, bone, mirror=mirror)
    for t in bands:
        r, z = r0 + (r1 - r0) * t, a + (b - a) * t
        fig.add(mk.ring(r * 1.10, r * 0.95, z - band / 2, z + band / 2, segments, m), "bronze", bone, mirror=mirror)
        studs(fig, m, r * 1.10, z, 8, band * 0.27, bone, "gunmetal", mirror)
    return m, length


def tabard(fig, rows, material, weights, trim="bronze", ragged=0.0, thick=0.010, max_lod=2, settled=0.0):
    """Hanging cloth: rows of (y, half width, z) from top to hem, the hem cut into tatters; `settled` = depth of the folds it falls into."""
    rows = [(Vector((0, y, z)), w) for y, w, z in rows]

    def surface(u, v):
        x = v * (len(rows) - 1)
        k = min(int(x), len(rows) - 2)
        t = x - k
        c, w = rows[k][0].lerp(rows[k + 1][0], t), rows[k][1] + (rows[k + 1][1] - rows[k][1]) * t
        s = 2 * u - 1
        fold = 0.007 * math.cos(s * 9.0) * v
        drop = ragged * v ** 3 * (abs(math.sin(u * 13.0)) * 0.6 + abs(s) * 0.8 - 0.7)
        return c + Vector((s * w, drop, fold - 0.02 * s * s * (w / 0.1))), Vector((s * 0.15, 0, 1)).normalized()

    if settled:
        from true_form import hung_between
        surface = hung_between([[surface(i / 16, j / 12)[0] for j in range(13)] for i in range(17)], settled, Vector((0, rows[-1][0].y, 0)), 16, 12)[0]
    fig.add(mk.shell(surface, 16, 12, thick), material, weights=weights, max_lod=max_lod)
    if trim:
        for s in (0.0, 1.0):
            fig.add(mk.sweep(0.0065, [Vector(surface(s, k / 12)[0]) + Vector((0, 0, 0.004)) for k in range(13)], 5), trim, weights=weights, max_lod=1)
        fig.add(mk.sweep(0.0065, [Vector(surface(k / 16, 1)[0]) + Vector((0, 0, 0.004)) for k in range(17)], 5), trim, weights=weights, max_lod=1)
    return surface


def buckle(fig, centre, normal, size, bone="pelvis"):
    m = on(centre, normal)
    fig.add(mk.box((0, 0, 0), (size, size * 0.86, size * 0.24), size * 0.14, 1, m), "bronze", bone)
    fig.add(mk.ring(size * 0.62, size * 0.40, size * 0.18, size * 0.40, 14, m), "gunmetal", bone, max_lod=1)
    fig.add(mk.tube(size * 0.28, 0, size * 0.42, 10, 0.003, m), "bronze", bone, max_lod=1)


def done(fig, tile, budgets):
    finish(fig, tile=tile, budgets=budgets, prefix="ashcoil", folder_name="ashcoil")

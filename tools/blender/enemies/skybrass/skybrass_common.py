"""Shared Skybrass pieces: open naval jackets, trimmed long coats, ivory shoulder plates with the ship's wheel, brass
greaves and gauntlets, spars and sails."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
for faction in ("rustjack", "mirebound", "ashcoil", "blacksteam"):
    sys.path.insert(0, os.path.join(HERE, "..", faction))
from blacksteam_common import *  # noqa: E402,F401,F403
from blacksteam_common import Matrix, TURN, UPRIGHT, Vector, along, ellipsoid, finish, limb, loft, mk, on, outline_of, plate_on, rivets, smooth, solved, tapered  # noqa: E402
from ashcoil_common import bowl  # noqa: E402,F401
from rustjack_common import aviator_hood, beard, bracers, eye_point, face_band, foot_span, goggles, hair_cap, human_head, scarf, torso_strap  # noqa: E402,F401
import math  # noqa: E402

GOLD = "brass"


def open_front(fig, cloth, trim, low, inner=0.22, reach=0.75, lift=0.024, bulge=0.05, buttons=5, rim=0.0075):
    """Both front edges of an open jacket, from the hem up to the neck, trimmed and buttoned."""
    axis, neck = fig.torso(), fig.joints["neck"].y
    for s in (1, -1):
        def front(u, v, s=s):
            y = low + (neck - 0.045 - low) * v
            return fig.surface(axis, y, s * (inner + bulge * math.sin(math.pi * v) + reach * u), lift + 0.008 * (1 - u))
        fig.add(mk.shell(front, 8, 10, 0.010), cloth)
        fig.add(mk.sweep(rim, [front(0, k / 12)[0] for k in range(13)], 6), trim, max_lod=1)
        fig.add(rivets([(p + n * 0.010, n) for p, n in (front(0.22, (k + 0.5) / buttons) for k in range(buttons))], 0.0095), GOLD, max_lod=0)


def collar(fig, cloth, trim, height=0.055, reach=0.105, drop=0.060, gap=0.35):
    """Turned-down collar with two points on the breast."""
    n = Vector(fig.joints["neck"])

    def surface(u, v):
        a = gap + (TURN - 2 * gap) * u
        point = max(0.0, math.cos(a)) ** 3
        rx, rz = 0.076 + (reach - 0.076) * v ** 0.7, 0.082 + (reach - 0.092) * v
        y = 0.018 + height * math.sin(math.pi * min(v * 1.1, 1.0)) * 0.55 - (drop + 0.075 * point) * v ** 1.4
        return n + Vector((rx * math.sin(a), y, 0.010 + (rz + 0.034 * point * v) * math.cos(a)))

    s = solved(surface, n + Vector((0, -0.05, 0)))
    hold = lambda p: {"neck": 0.35, "chest": 0.65}  # noqa: E731
    fig.add(mk.shell(s, 26, 5, 0.009), cloth, weights=hold)
    if trim:
        fig.add(mk.sweep(0.006, [Vector(s(k / 26, 1.0)[0]) for k in range(27)], 5), trim, weights=hold, max_lod=1)


def ship_wheel(fig, m, size, material, bone, max_lod=1, weights=None):
    """The corsairs' sign: a ship's wheel around an anchor stem."""
    ring = [m @ Vector((size * 0.62 * math.cos(a), size * 0.62 * math.sin(a), 0)) for a in (TURN * k / 20 for k in range(20))]
    parts = [mk.sweep(size * 0.085, ring, 5, closed=True)]
    for k in range(8):
        d = Vector((math.cos(TURN * k / 8), math.sin(TURN * k / 8), 0))
        parts.append(tapered([m @ (d * size * 0.16), m @ (d * size * 0.78), m @ (d * size)], [size * 0.055, size * 0.055, size * 0.095], 5))
    parts.append(ellipsoid((0, 0, 0), (size * 0.18, size * 0.18, size * 0.10), 10, 5, m))
    fig.add(parts, material, bone, weights=weights, max_lod=max_lod)


def round_pauldron(fig, size=1.0, material="ivory_enamel", trim=GOLD, emblem="navy", layers=2, side="l", mirror=False, spread=1.75):
    """Domed shoulder plate with a rolled rim and a second lame below it."""
    s = 1 if side == "l" else -1
    at = Vector(fig.joints[f"upperarm_{side}"])
    tilt = Matrix.Rotation(-s * 0.42, 3, "Z")
    centre = at + Vector((-s * 0.010, -0.030, 0)) * size
    for k in reversed(range(layers)):
        def dome_at(u, v, k=k):
            a = math.pi / 2 * s + (2 * u - 1) * spread * s
            p = (0.05 + 1.42 * v) if k == 0 else 1.02 + 0.62 * v
            d = Vector((math.sin(p) * math.sin(a), math.cos(p), math.sin(p) * math.cos(a)))
            r = Vector((0.128, 0.140, 0.140)) * (1.0 - 0.035 * k)
            return centre + tilt @ Vector((d.x * r.x, d.y * r.y - 0.050 * k, d.z * r.z)) * size
        surface = solved(dome_at, centre)
        bone = f"shoulder_{side}" if k == 0 else f"upperarm_{side}"
        plate_on(fig, surface, bone, material, trim, 0.013, 18, 6 if k == 0 else 3, 0.0095 * size, mirror=mirror)
        fig.add(rivets([(p + n * 0.011, n) for p, n in (surface(u, 0.84) for u in (0.12, 0.30, 0.70, 0.88))], 0.0085), trim, bone, mirror=mirror, max_lod=0)
        if k == 0 and emblem:
            p, n = surface(0.42, 0.56)
            ship_wheel(fig, on(p + n * 0.015, n), 0.052 * size, emblem, bone)


def greaves(fig, size=1.0, plate="leather_dark", trim=GOLD, cop="ivory_enamel", cloth="slops"):
    """Knee-high boots under bronze-edged shin plates and domed knee cops."""
    limb(fig, "shin_l", "foot_l", [(0, 0.02), (0.060 * size, 0.05), (0.070 * size, 0.28), (0.061 * size, 0.60), (0.056 * size, 0.86), (0.064 * size, 0.98), (0, 1.0)], plate, 16)
    m, length = along(fig, "shin_l", "foot_l")
    for t, r in ((0.17, 0.073), (0.90, 0.066)):
        fig.add(mk.ring(r * size, 0.05 * size, (t - 0.025) * length, (t + 0.025) * length, 16, m), trim, "shin_l", mirror=True, max_lod=1)
    knee, foot = Vector(fig.joints["shin_l"]), Vector(fig.joints["foot_l"])

    def shin(u, v):
        a, t = (2 * u - 1) * 0.95, 0.24 + 0.58 * v
        p = knee.lerp(foot, t)
        r = (0.080 - 0.010 * v) * size
        return p + Vector((r * math.sin(a), -0.02 * abs(2 * u - 1), r * math.cos(a) + 0.008 * max(0.0, 1 - 2 * abs(2 * u - 1))))

    def knee_cop(u, v):
        a, y = (2 * u - 1) * 1.45, 0.085 - 0.165 * v
        r = (0.073 + 0.026 * math.sin(math.pi * v)) * size
        return knee + Vector((r * math.sin(a), y * size, r * math.cos(a)))

    plate_on(fig, solved(shin, knee.lerp(foot, 0.5)), "shin_l", plate, trim, 0.010, 8, 6, 0.0065, mirror=True, max_lod=1)
    plate_on(fig, solved(knee_cop, knee), "shin_l", cop, trim, 0.012, 10, 5, 0.0085, mirror=True)
    fig.add(rivets([(knee + Vector((0, 0, 0.108 * size)), Vector((0, 0, 1)))], 0.016), trim, "shin_l", mirror=True, max_lod=1)


def naval_cuffs(fig, cloth="navy", trim=GOLD, t0=0.42, wide=0.070):
    """Broad turned-up coat cuffs with two rows of braid."""
    m, length = along(fig, "forearm_l", "hand_l")
    r = wide
    fig.add(mk.lathe([(0, t0 * length), (r * 0.86, (t0 + 0.02) * length), (r, (t0 + 0.05) * length), (r * 1.08, 0.88 * length), (r * 0.92, 0.88 * length), (0, 0.70 * length)], 18, m), cloth, "forearm_l", mirror=True)
    for t, k in ((t0 + 0.05, 1.02), (0.70, 1.07), (0.86, 1.10)):
        fig.add(mk.ring(r * k, r * 0.85, (t - 0.018) * length, (t + 0.018) * length, 18, m), trim, "forearm_l", mirror=True, max_lod=2 if t > 0.8 else 1)


def done(fig, tile, budgets):
    finish(fig, tile=tile, budgets=budgets, prefix="skybrass", folder_name="skybrass")

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from helm_fittings import Fittings
from plate_kit import Model, finish, lathe, lifted, rivet, rotate, scale, shell, sweep, translate

LODS = [
    {"u": 22, "v": 10, "pipe": 6, "rivets": 4, "cheek_u": 8, "cheek_v": 6},
    {"u": 14, "v": 6, "pipe": 4, "rivets": 2, "cheek_u": 5, "cheek_v": 4},
    {"u": 8, "v": 4, "pipe": 0, "rivets": 0, "cheek_u": 3, "cheek_v": 2},
]

SQUASH_X, SQUASH_Z = 0.94, 1.09


def skull_surface(u, v):
    a = (2.0 * u - 1.0) * math.pi
    front = max(0.0, math.cos(a))
    back = max(0.0, -math.cos(a))
    brow_peak = -0.036 * (front ** 3.2)
    temple_lift = 0.022 * math.exp(-((abs(a) - 0.85) / 0.45) ** 2)
    neck_flare_y = -0.145 * (back ** 1.35)
    y_bot = 0.162 + brow_peak + temple_lift + neck_flare_y
    y_top = 0.312
    y = y_bot + (y_top - y_bot) * (v ** 0.86)
    h_frac = max(0.0, min(1.0, (y - 0.02) / 0.295))
    dome_r = 0.132 * math.sin(math.acos(max(-0.98, min(0.98, (h_frac - 0.22) / 0.80))))
    dome_r = max(0.012, dome_r)
    if v > 0.96:
        dome_r *= max(0.0, (1.0 - v) / 0.04)
    keel = 0.014 * (front ** 4.0) * (1.0 - 0.35 * v)
    back_flare = 0.022 * (back ** 1.8) * ((1.0 - v) ** 1.8)
    r = dome_r + 0.010 + keel + back_flare
    x = r * SQUASH_X * math.sin(a)
    z = r * SQUASH_Z * math.cos(a)
    nx = math.sin(a) / SQUASH_X
    nz = math.cos(a) / SQUASH_Z
    ny = 0.35 + 0.65 * v
    inv = 1.0 / max(math.sqrt(nx * nx + ny * ny + nz * nz), 1e-6)
    return (x, y, z), (nx * inv, ny * inv, nz * inv)


def cheek_surface(side):
    def surface(u, v):
        a0 = side * (0.48 + 0.30 * v)
        a1 = side * (1.72 - 0.10 * v)
        a = a0 + (a1 - a0) * u
        y_top = 0.172 - 0.025 * u
        y_bot = 0.018 + 0.028 * (1.0 - u) - 0.018 * (u ** 1.5)
        y = y_top + (y_bot - y_top) * v
        taper = 1.0 - 0.10 * v * (1.0 - u)
        flare = 0.008 * (1.0 - u) * (1.0 - v)
        r = (0.136 + flare) * taper
        x = r * SQUASH_X * math.sin(a)
        z = r * SQUASH_Z * math.cos(a)
        nx = math.sin(a) / SQUASH_X
        nz = math.cos(a) / SQUASH_Z
        inv = 1.0 / max(math.hypot(nx, nz), 1e-6)
        return (x, y, z), (nx * inv, -0.10, nz * inv)
    return surface


def crest_surface(u, v):
    ang = -0.30 + 2.45 * u
    base_y = 0.135 + 0.180 * math.cos(ang * 0.58)
    base_z = 0.145 * math.sin(ang * 0.72)
    fin_h = 0.056 * math.sin(math.pi * (u ** 0.85)) + 0.014 * (1.0 - u)
    ny = math.cos(ang * 0.58)
    nz = math.sin(ang * 0.72)
    inv = 1.0 / max(math.hypot(ny, nz), 1e-6)
    ny *= inv
    nz *= inv
    y = base_y + ny * fin_h * v
    z = base_z + nz * fin_h * v
    x = 0.0045 * (1.0 - 0.65 * v)
    return (x, y, z), (1.0, 0.0, 0.0)


def rim_height(a):
    return skull_surface(0.5 + a / (2.0 * math.pi), 0.0)[0][1]


def skull(a, y):
    a = math.remainder(a, 2.0 * math.pi)
    low = rim_height(a)
    share = max(0.0, min(1.0, (y - low) / (0.312 - low)))
    point, normal = skull_surface(0.5 + a / (2.0 * math.pi), share ** (1.0 / 0.86))
    return (point[0], min(point[1], y), point[2]), normal


def boiler_fittings(model, lod):
    fit = Fittings(model, lod, skull, "PRIMARY", "ACCENT", "STRAP")
    for side in (-1, 1):
        fit.hinge(side, 1.50, 0.186, 0.028)
        fit.seam(side * 0.72, 0.200, 0.286, 0.085, 5)
        fit.seam(side * 2.25, 0.090, 0.280, 0.080, 8)
        fit.pipe([(side * 1.72, 0.200), (side * 1.95, 0.240), (side * 2.55, 0.250), (side * 2.80, 0.190), (side * 2.80, 0.075)])
        cheek = cheek_surface(side)

        def on_cheek(a, y, cheek=cheek, side=side):
            v = max(0.0, min(1.0, (0.160 - y) / 0.140))
            return cheek(max(0.0, min(1.0, (abs(a) - 0.55) / 1.10)), v)

        jaw = Fittings(model, lod, on_cheek, "PRIMARY", "ACCENT", "STRAP", f"jaw_{'l' if side > 0 else 'r'}")
        jaw.filter(side, 0.92, 0.070, 0.027, lift=0.005)
        jaw.sieve(side, 1.30, 0.118, 4, 2, lift=0.007)
    fit.dial(1.98, 0.150, 0.020)
    fit.valve(-1.98, 0.150, 0.019)
    fit.nape(0.062, 2, 0.032, 0.90)
    fit.rivets([(-1.30, 0.232), (0.0, 0.232), (1.30, 0.232)], 14)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates = [shell(skull_surface, d["u"], d["v"], 0.0065)]
    for side in (1.0, -1.0):
        plates.append(shell(cheek_surface(side), d["cheek_u"], d["cheek_v"], 0.0055))
    if lod < 2:
        crest_l = shell(crest_surface, max(8, d["u"] // 2), 3, 0.005)
        crest_l.transform(translate(-0.0025, 0.0, 0.0))
        plates.append(crest_l)
    model.add("shell", "PRIMARY", plates)
    if lod > 1:
        return
    boiler_fittings(model, lod)
    trim = []
    brow_pts = [lifted(*skull_surface(k / d["u"], 0.03), 0.0065) for k in range(d["u"] + 1)]
    trim.append(sweep(0.0062, brow_pts, d["pipe"]))
    arch_pts = [lifted(*skull_surface(0.5 + (k / 12.0 - 0.5) * 0.52, 0.24), 0.007) for k in range(13)]
    trim.append(sweep(0.0046, arch_pts, d["pipe"]))
    crest_ridge = [crest_surface(k / 14.0, 1.0)[0] for k in range(15)]
    crest_ridge = [(0.0, p[1] + 0.003, p[2] + 0.002) for p in crest_ridge]
    trim.append(sweep(0.0068, crest_ridge, d["pipe"]))
    nasal = [lifted(*skull_surface(0.5, 0.02 + 0.40 * k / 6.0), 0.0085) for k in range(7)]
    trim.append(sweep(0.0052, nasal, d["pipe"]))
    for side in (1.0, -1.0):
        cs = cheek_surface(side)
        front_edge = [lifted(*cs(0.04, k / 5.0), 0.006) for k in range(6)]
        bot_edge = [lifted(*cs(k / 5.0, 0.96), 0.006) for k in range(6)]
        trim.append(sweep(0.0048, front_edge, d["pipe"]))
        trim.append(sweep(0.0046, bot_edge, d["pipe"]))
        for k in range(d["rivets"]):
            t = 0.2 + 0.65 * k / max(1, d["rivets"] - 1)
            pt, nm = cs(0.28, t)
            trim.append(rivet(lifted(pt, nm, 0.006), nm, 0.0044))
        for k in range(d["rivets"]):
            u_r = 0.5 + side * (0.09 + 0.28 * k / max(1, d["rivets"] - 1))
            pt, nm = skull_surface(u_r, 0.14)
            trim.append(rivet(lifted(pt, nm, 0.0068), nm, 0.0046))
    finial = lathe([(0, 0), (0.015, 0), (0.019, 0.014), (0.008, 0.042), (0, 0.058)], 8,
                   translate(0.0, 0.305, 0.055) @ rotate(-78, "X"))
    trim.append(finial)
    model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("helm_great", LODS, build)

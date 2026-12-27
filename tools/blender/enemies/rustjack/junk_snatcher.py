"""Rustjack-Schrottdieb (Junk Snatcher, level 2): a ratman in a torn vest with bandaged limbs, a leather cap with
goggles, a bulging sack of loot over the right shoulder, bare clawed feet and a long tail (own bones)."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from rustjack_common import *  # noqa: E402,F403

SCRAWNY = {"chest": (0.80, 0.90, 0.90), "spine": (0.84, 0.90, 0.92), "pelvis": (0.88, 1.0, 0.95), "neck": (1.0, 0.75, 1.0)}
for arm in ("l", "r"):
    SCRAWNY.update({f"upperarm_{arm}": (0.66, 0.98, 0.66), f"forearm_{arm}": (0.74, 1.06, 0.74), f"hand_{arm}": (1.12, 1.18, 1.12),
                    f"thigh_{arm}": (0.82, 0.86, 0.84), f"shin_{arm}": (0.70, 0.90, 0.70), f"shoulder_{arm}": (0.92, 1.0, 1.0)})

TAIL = ((0.0, 0.97, -0.10), (0.01, 0.80, -0.26), (-0.02, 0.58, -0.44), (-0.10, 0.40, -0.62), (-0.24, 0.34, -0.76), (-0.40, 0.42, -0.80),
        (-0.47, 0.58, -0.76), (-0.42, 0.70, -0.72))
SKULL = ((-0.150, 0.030, 0.034, 0.030, 0.000), (-0.130, 0.066, 0.066, 0.060, 0.004), (-0.080, 0.098, 0.094, 0.082, 0.008),
         (-0.020, 0.108, 0.100, 0.084, 0.006), (0.035, 0.098, 0.082, 0.074, 0.000), (0.080, 0.074, 0.058, 0.060, -0.010),
         (0.125, 0.052, 0.042, 0.046, -0.020), (0.170, 0.038, 0.031, 0.034, -0.027), (0.205, 0.026, 0.022, 0.024, -0.031),
         (0.222, 0.012, 0.011, 0.012, -0.031))


def rat_head(fig):
    centre = fig.joints["head"] + Vector((0, 0.085, 0.030))

    def section(z, w, up, down, y):
        return oval(centre + Vector((0, y, z)), w, up, down, 16, 0.92)

    fig.add(loft([section(*s) for s in SKULL]), "rat_fur", "head")
    fig.add(ellipsoid(centre + Vector((0, -0.022, 0.224)), (0.016, 0.013, 0.013), 10, 6), "rat_skin", "head")
    fig.add(loft([oval(centre + Vector((0, -0.062, z)), w, 0.012, d, 10) for z, w, d in ((0.02, 0.040, 0.020), (0.08, 0.034, 0.018), (0.13, 0.022, 0.013),
                                                                                      (0.155, 0.010, 0.006))]), "rat_fur", "head")
    for side in (1, -1):
        fig.add(mk.box((side * 0.0062, -0.068, 0.186), (0.0052, 0.017, 0.0036), 0.0015, 1, Matrix.Translation(centre)), "claw", "head", max_lod=1)
        fig.add(ellipsoid(centre + Vector((side * 0.076, 0.026, 0.066)), (0.016, 0.018, 0.019), 10, 6), "eye_amber", "head")
        fig.add(ellipsoid(centre + Vector((side * 0.084, 0.026, 0.078)), (0.0075, 0.010, 0.0085), 8, 4), "eye_dark", "head", max_lod=0)
        brow = [centre + Vector((side * x, y, z)) for x, y, z in ((0.040, 0.044, 0.094), (0.070, 0.054, 0.072), (0.092, 0.050, 0.040))]
        fig.add(tapered(brow, [0.006, 0.011, 0.005], 6), "rat_fur", "head", max_lod=1)
        ear(fig, centre, side)
        for k, (dy, dz) in enumerate(((0.020, 0.03), (0.0, 0.055), (-0.022, 0.035))):
            start = centre + Vector((side * 0.028, -0.026 - 0.006 * k, 0.178 - 0.012 * k))
            fig.add(tapered([start, start + Vector((side * 0.06, dy, dz * 0.4)), start + Vector((side * 0.115, dy * 2.4, -0.01))], [0.0016, 0.0012, 0.0005], 3),
                    "bandage", "head", max_lod=0)
        for k in range(5):
            base = centre + Vector((side * (0.088 - 0.006 * k), -0.010 - 0.020 * k, 0.006 - 0.020 * k))
            fig.add(tapered([base, base + Vector((side * 0.030, -0.026, -0.024)), base + Vector((side * 0.040, -0.060, -0.040))], [0.020, 0.014, 0.002], 6),
                    "rat_fur", "head", max_lod=1)
    cap(fig, centre)


def ear(fig, centre, side):
    frame = on(centre + Vector((side * 0.088, 0.088, -0.040)), Vector((side * 0.55, 0.10, 0.83))) @ Matrix.Rotation(-side * 0.45, 4, "Z")

    def dish(u, v, lift=0.0, grow=1.0):
        a, r = 2 * math.pi * u, max(v, 0.02)
        wide = 0.074 * grow * (1.0 - 0.12 * math.sin(a) * r)
        return frame @ Vector((wide * r * math.cos(a), 0.052 + 0.082 * grow * r * math.sin(a), 0.030 * r * r - 0.012 + lift)), frame.to_3x3() @ Vector((0, 0, 1))

    fig.add(mk.shell(lambda u, v: dish(u, v), 18, 4, 0.006), "rat_fur", "head")
    fig.add(mk.shell(lambda u, v: dish(u, v, 0.0055, 0.84), 18, 3, 0.003), "rat_skin", "head")


def cap(fig, centre):
    """Leather skullcap with a brow band and goggles pushed up between the ears."""
    def crown(u, v):
        a, polar = 2 * math.pi * u, 1.12 * v
        d = Vector((math.sin(polar) * math.sin(a), math.cos(polar), math.sin(polar) * math.cos(a)))
        return centre + Vector((0, 0.008, -0.038)) + Vector((d.x * 0.112, d.y * 0.104, d.z * 0.116)), d

    fig.add(mk.shell(crown, 20, 5, 0.007), "leather_brown", "head")
    band = [crown(k / 20, 1.0)[0] + crown(k / 20, 1.0)[1] * 0.010 for k in range(20)]
    fig.add(mk.sweep(0.009, band, 6, closed=True), "leather_dark", "head", max_lod=1)
    for side in (1, -1):
        p, n = crown(0.5 + 0.5 - side * -0.075, 0.90)
        frame = on(p + n * 0.012, (n + Vector((0, 0, 0.5))).normalized())
        fig.add([mk.ring(0.029, 0.020, -0.012, 0.014, 12, frame)], "brass", "head")
        fig.add(dome(0.0215, 0.006, 10, 2, frame @ Matrix.Translation((0, 0, 0.007))), "glass", "head")


def paws(fig):
    """Bare hands with claws and long hind feet with four spread toes."""
    fig.body(lambda p, w: w("hand_l") + w("hand_r") > 0.4, "rat_skin", lift=0.001)
    hand = fig.joints["hand_l"]
    down = (fig.rot["hand_l"] @ Vector((0, -1, 0))).normalized()
    tips = fig.v[(fig.w[:, 8] > 0.9)]
    for z in (-0.036, -0.012, 0.012, 0.036):
        lane = tips[abs(tips[:, 2] - (hand.z + z)) < 0.013]
        if len(lane) == 0:
            continue
        end = Vector(lane[np_argmax((lane - hand) @ down)])
        fig.add(tapered([end - down * 0.012, end + down * 0.012, end + down * 0.034 + Vector((-0.012, 0, 0))], [0.0072, 0.0058, 0.0008], 6), "claw", "hand_l", mirror=True, max_lod=1)
    foot = fig.joints["foot_l"]
    heel = foot.z - 0.05
    sections = ((heel, 0.022, 0.040), (heel + 0.03, 0.032, 0.070), (heel + 0.08, 0.034, 0.080), (heel + 0.14, 0.036, 0.056), (heel + 0.20, 0.044, 0.040),
                (heel + 0.235, 0.036, 0.028))
    fig.add(loft([oval((foot.x, 0.016, z), w, h, 0.016, 12, 0.9) for z, w, h in sections]), "rat_skin", "foot_l", mirror=True)
    for k, (x, spread, length) in enumerate(((-0.034, -0.030, 0.075), (-0.012, -0.010, 0.095), (0.012, 0.012, 0.095), (0.034, 0.036, 0.075))):
        start = Vector((foot.x + x, 0.020, heel + 0.20))
        toe = start + Vector((spread, 0.004, length))
        fig.add(tapered([start, start.lerp(toe, 0.55) + Vector((0, 0.010, 0)), toe], [0.017, 0.0155, 0.012], 8), "rat_skin", "foot_l", mirror=True)
        fig.add(tapered([toe, toe + Vector((spread * 0.2, 0.002, 0.020)), toe + Vector((spread * 0.4, -0.014, 0.040))], [0.009, 0.0065, 0.001], 6), "claw", "foot_l",
                mirror=True, max_lod=1)


def np_argmax(values):
    return int(values.argmax())


def tail(fig):
    names = [f"tail_{k}" for k in range(1, 5)]
    parent = "pelvis"
    for k, name in enumerate(names):
        fig.joint(name, parent, TAIL[k * 2 if k else 0])
        parent = name
    path = smooth_path(TAIL, 26)

    def weights(p):
        best = min(range(len(path)), key=lambda i: (path[i] - p).length)
        x = best / (len(path) - 1) * 3.7
        k = min(int(x), 3)
        f = x - k
        out = {names[k]: 1.0 - f if k < 3 else 1.0}
        if k < 3:
            out[names[k + 1]] = f
        return out

    fig.add(tapered(path, [0.030 * (1 - i / 25) ** 0.8 + 0.005 for i in range(26)], 9), "rat_skin", weights=weights)


def smooth_path(points, count):
    pts = [Vector(p) for p in points]
    out = []
    for i in range(count):
        x = i / (count - 1) * (len(pts) - 1)
        k = min(int(x), len(pts) - 2)
        t = x - k
        a, b, c, d = pts[max(k - 1, 0)], pts[k], pts[k + 1], pts[min(k + 2, len(pts) - 1)]
        out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out


def sack(fig):
    """Loot sack over the right shoulder: gathered neck, sagging belly, scrap poking out."""
    shoulder = fig.joints["upperarm_r"] + Vector((0.055, 0.075, -0.02))
    fig.joint("sack", "chest", shoulder)
    rows = ((0.02, 0.030, 0.00, 0.03), (-0.04, 0.036, 0.0, -0.03), (-0.09, 0.090, -0.01, -0.10), (-0.17, 0.165, -0.02, -0.19), (-0.29, 0.215, -0.03, -0.25),
            (-0.42, 0.225, -0.04, -0.26), (-0.53, 0.190, -0.04, -0.25), (-0.61, 0.110, -0.04, -0.24), (-0.63, 0.030, -0.04, -0.24))

    def loop(y, r, x, z, k):
        out = []
        for i in range(20):
            a = 2 * math.pi * i / 20
            lump = 1.0 + 0.07 * math.sin(3 * a + k) + 0.05 * math.sin(5 * a - 1.7 * k)
            q = Vector((x + r * lump * math.cos(a), y, z + r * 0.92 * lump * math.sin(a)))
            out.append(shoulder + q)
        return out

    fig.add(loft([loop(*row, k) for k, row in enumerate(rows)]), "canvas", "sack")
    neck = [shoulder + Vector((0.034 * math.cos(a), -0.035, -0.022 + 0.034 * math.sin(a))) for a in (2 * math.pi * k / 12 for k in range(12))]
    fig.add(mk.sweep(0.010, neck, 6, closed=True), "bandage", "sack", max_lod=1)
    ruffle = [tapered([shoulder + Vector((0.02 * c, 0.01, 0.02 + 0.02 * s)), shoulder + Vector((0.055 * c, 0.055, 0.03 + 0.05 * s)),
                       shoulder + Vector((0.080 * c, 0.070, 0.035 + 0.075 * s))], [0.020, 0.018, 0.006], 5) for c, s in
              ((math.cos(2 * math.pi * k / 7), math.sin(2 * math.pi * k / 7)) for k in range(7))]
    fig.add(ruffle, "canvas", "sack", max_lod=1)
    back = shoulder + Vector((-0.10, -0.24, -0.42))
    fig.add(gear(0.075, 9, 0.010, on(back, (-0.4, 0.3, -1.0))), "rust", "sack")
    patch = shoulder + Vector((0.07, -0.40, -0.475))
    fig.add(mk.box((0, 0, 0), (0.05, 0.045, 0.006), 0.003, 1, on(patch, (0.25, 0.0, -1.0))), "leather_patch", "sack", max_lod=1)


def build():
    fig = Figure("junk_snatcher", body_path(), SCRAWNY)
    waist, chest, neck = fig.joints["spine"].y, fig.joints["chest"].y, fig.joints["neck"].y
    fig.body(lambda p, w: waist - 0.05 < p[1] < neck + 0.07 and w("head") < 0.6 and w("hand_l") + w("hand_r") + w("forearm_l") + w("forearm_r") < 0.6, "rat_fur",
             lift=0.004, drape=10)
    fig.body(lambda p, w: w("forearm_l") + w("forearm_r") > 0.3 and w("hand_l") + w("hand_r") < 0.7, "rat_fur", lift=0.003, drape=6)
    fig.body(lambda p, w: 0.075 < p[1] and w("shin_l") + w("shin_r") > 0.4, "rat_fur", lift=0.003, drape=6)
    trousers(fig, "canvas", lift=0.020, top=waist + 0.02, end=fig.joints["shin_l"].y - 0.10)

    def vest(p, w):
        arm = w("upperarm_l") + w("upperarm_r")
        if arm > 0.5:
            return p[1] > fig.joints["forearm_l"].y + 0.11
        opening = 0.03 + 0.10 * smooth(chest + 0.17, waist, p[1])
        return waist + 0.02 < p[1] < neck - 0.02 and not (p[2] > 0.04 and abs(p[0]) < opening) and w("head") < 0.05

    fig.body(vest, "leather_brown", lift=0.016, drape=10)
    for y in (waist + 0.055, waist + 0.095, waist + 0.14):
        fig.band(fig.torso(), y - 0.018, y + 0.018, "bandage", lift=0.010, thickness=0.004, nu=22, nv=1, torso=True, slope=0.010, max_lod=1)
    paws(fig)
    fore = (Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"]))
    shin = (Vector(fig.joints["shin_l"]), Vector(fig.joints["foot_l"]))
    for k, t in enumerate((0.40, 0.52, 0.64, 0.76, 0.88)):
        fig.band(fore, t - 0.065, t + 0.065, "bandage", lift=0.006 + 0.002 * (k % 2), thickness=0.004, nu=12, nv=1, bone="forearm_l", mirror=True, slope=0.03, max_lod=1)
    for k, t in enumerate((0.36, 0.50, 0.64, 0.78)):
        fig.band(shin, t - 0.075, t + 0.075, "bandage", lift=0.007 + 0.002 * (k % 2), thickness=0.004, nu=12, nv=1, bone="shin_l", mirror=True, slope=-0.03, max_lod=1)
    coat_tails(fig, "leather_brown", top=waist + 0.01, hem=fig.joints["shin_l"].y + 0.06, gap=0.30, ragged=0.08, nu=36, flare=0.08,
               panels=[(0.30, 1.4, "leather_brown"), (1.4, 2.6, "canvas"), (2.6, 3.9, "leather_patch"), (3.9, 2 * math.pi - 0.30, "leather_brown")])
    tabard(fig, "cloth_black", waist, fig.joints["shin_l"].y + 0.14, 0.26, 0.06, lift=0.02)
    belt(fig, waist - 0.02, "leather_dark", width=0.055, big=1.25)
    torso_strap(fig, [(waist, -0.95), (chest + 0.02, -0.35), (chest + 0.15, 0.25), (neck - 0.07, 0.85)], "leather_dark", 0.04, 0.020)
    pouch(fig, -1.15, waist - 0.02, "leather_brown", size=1.55)
    pouch(fig, 1.05, waist - 0.03, "leather_patch", size=1.1)
    scarf(fig, "cloth_red")
    rat_head(fig)
    sack(fig)
    tail(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    finish(build(), tile=0, budgets=(45000, 10400, 3600))

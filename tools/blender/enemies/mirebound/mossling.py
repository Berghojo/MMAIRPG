"""Mooskappling (Mossling, level 12): a walking toadstool; bark face under a broad plated cap, moss beard, cap-shaped
shoulder guards, stubby root feet."""
from mirebound_common import *  # noqa: F403

SQUAT = {"pelvis": (1, 1, 1), "spine": (1, 0.8, 1), "chest": (1, 0.62, 1), "neck": (1, 0.6, 1)}
for arm in ("l", "r"):
    s = 1 if arm == "l" else -1
    SQUAT.update({f"thigh_{arm}": (1, 0.46, 1), f"shin_{arm}": (1, 0.40, 1), f"thigh_{arm}.shift": (0.045 * s, -0.02, 0), f"upperarm_{arm}": (1, 0.80, 1),
                  f"forearm_{arm}": (1, 0.74, 1), f"upperarm_{arm}.shift": (0.085 * s, -0.05, 0)})


def face(fig, c):
    """Trunk-like head: heavy brow, sunken glowing eyes, broad nose, sullen mouth."""
    rows = ((-0.30, 0.20, 0.17), (-0.20, 0.275, 0.235), (-0.06, 0.310, 0.270), (0.08, 0.305, 0.262), (0.20, 0.255, 0.215), (0.30, 0.15, 0.13))

    def loop(y, w, d):
        out = []
        for k in range(24):
            a = 2 * math.pi * k / 24
            groove = 1 + 0.035 * math.sin(7 * a + 9 * y)
            out.append(c + Vector((w * groove * math.sin(a), y, d * groove * math.cos(a))))
        return out

    fig.add(loft([loop(*r) for r in rows]), "bark_pale", "head")
    for s in (1, -1):
        eye = c + Vector((s * 0.118, 0.030, 0.232))
        fig.add(ellipsoid(eye, (0.060, 0.050, 0.030), 12, 7), "bark", "head", max_lod=1)
        fig.add(ellipsoid(eye + Vector((s * 0.004, 0, 0.020)), (0.045, 0.036, 0.026), 12, 7), "bog_glow", "head")
        fig.add(tapered([c + Vector((s * 0.030, 0.050, 0.292)), c + Vector((s * 0.110, 0.098, 0.285)), c + Vector((s * 0.205, 0.100, 0.215))], [0.024, 0.034, 0.018], 8), "bark_pale", "head")
        fig.add(tapered([c + Vector((s * 0.185, 0.0, 0.225)), c + Vector((s * 0.150, -0.060, 0.262)), c + Vector((s * 0.085, -0.085, 0.284))], [0.014, 0.026, 0.012], 7), "bark_pale", "head", max_lod=1)
        fig.add(tapered([c + Vector((s * 0.012, -0.128, 0.284)), c + Vector((s * 0.060, -0.134, 0.268)), c + Vector((s * 0.105, -0.158, 0.232))], [0.016, 0.018, 0.008], 7), "bark", "head", max_lod=1)
    fig.add(tapered([c + Vector((0, 0.085, 0.262)), c + Vector((0, 0.0, 0.300)), c + Vector((0, -0.058, 0.318)), c + Vector((0, -0.082, 0.290))], [0.022, 0.034, 0.046, 0.022], 9), "bark_pale", "head")
    for x in (-0.045, 0.0, 0.045):
        fig.add(tapered([c + Vector((x, -0.150, 0.262)), c + Vector((x * 1.1, -0.190, 0.262)), c + Vector((x * 1.1, -0.235, 0.225))], [0.024, 0.026, 0.010], 7), "bark_pale", "head", max_lod=1)


def cap(fig, c):
    """The hat: a sagging dome of overlapping bark plates, gills beneath, a moss mat and two toadstools on top."""
    top = c + Vector((0, 0.17, -0.02))

    def crown(a, v):
        r = 0.02 + 0.60 * math.sin(min(v, 1.0) * math.pi / 2) ** 0.9
        r *= 1 + 0.035 * math.sin(5 * a + 0.6) * v
        y = 0.30 * max(math.cos(v * math.pi / 2), 0.0) ** 0.8 - 0.055 * v ** 5 + 0.020 * math.sin(3 * a) * v
        n = Vector((math.sin(a) * v, 1.15 - 0.75 * v, math.cos(a) * v)).normalized()
        return top + Vector((r * math.sin(a), y, r * 0.96 * math.cos(a))), n

    fig.add(mk.shell(lambda u, v: crown(2 * math.pi * u, v), 36, 9, 0.022), "mushroom_cap", "head")
    for row, (count, v0, v1) in enumerate(((17, 0.62, 1.03), (13, 0.36, 0.72), (8, 0.10, 0.44))):
        for k in range(count):
            a0 = 2 * math.pi * (k + 0.5 * (row % 2)) / count
            half = math.pi / count * 1.10

            def scale_at(u, v, a0=a0, half=half, v0=v0, v1=v1, k=k, row=row):
                x = 2 * u - 1
                p, n = crown(a0 + half * x * (1 - 0.18 * v), v0 + (v1 - v0) * (v - 0.07 * v * x * x) + 0.05 * v * pick(LEANS, k + row))
                return p + n * (0.014 + 0.012 * v - 0.010 * x * x), n

            fig.add(mk.shell(scale_at, 4, 3, 0.016), "mushroom_cap", "head", max_lod=1)
    m = Matrix.Translation(top) @ Matrix.Rotation(-math.pi / 2, 4, "X")
    fig.add(mk.lathe([(0, 0.075), (0.10, 0.07), (0.45, 0.045), (0.585, -0.015), (0.60, -0.045), (0.56, -0.040), (0.30, 0.02), (0, 0.03)], 32, m), "mushroom_flesh", "head")
    fig.add([mk.box((0.40, 0, 0.008), (0.17, 0.004, 0.030), 0, 0, m @ Matrix.Rotation(2 * math.pi * k / 40, 4, "Z")) for k in range(40)], "mushroom_flesh", "head", max_lod=0)

    def patch(a0, a1, v0, v1, lift=0.030):
        def at(u, v):
            edge = 0.05 * math.sin(11 * u + 2) * v + 0.03 * math.sin(27 * u) * v
            p, n = crown(a0 + (a1 - a0) * u, v0 + (v1 - v0) * v + edge)
            return p + n * lift, n
        return at

    for spec in ((-1.9, 1.3, 0.0, 0.52), (1.5, 2.7, 0.10, 0.80), (-2.6, -1.4, 0.20, 0.96)):
        fig.add(mat(patch(*spec), 18, 7, 0.026, 0.012), "moss", "head")
    for a0, a1, count, length in ((-2.6, -1.4, 13, 0.24), (1.6, 2.6, 9, 0.16), (-0.35, 0.1, 4, 0.06), (0.9, 1.25, 4, 0.11)):
        rim = []
        for k in range(count * 2):
            a = a0 + (a1 - a0) * k / (count * 2 - 1)
            p, _ = crown(a, 0.99)
            rim.append((p + Vector((0, 0.012, 0)), Vector((math.sin(a), 0, math.cos(a)))))
        fig.add(fringe(rim, length, 0.015, count), "moss", "head", max_lod=1)
    fig.add(sum((clump(crown(a, v)[0] + crown(a, v)[1] * 0.05, crown(a, v)[1], s) for a, v, s in ((0.4, 0.25, 0.075), (-0.9, 0.36, 0.085), (2.1, 0.45, 0.075), (-2.0, 0.70, 0.080),
                                                                                                 (-1.4, 0.15, 0.080), (1.0, 0.34, 0.06))), []), "moss_dark", "head", max_lod=1)
    p, _ = crown(0.35, 0.10)
    mushroom(fig, p, (0.05, 1, 0.02), 0.15, 0.125, "head")
    p, _ = crown(-1.05, 0.56)
    mushroom(fig, p, (-0.30, 1, 0.12), 0.13, 0.115, "head", bend=(-0.012, 0, 0))
    p, _ = crown(-1.35, 0.76)
    mushroom(fig, p, (-0.6, 1, 0.05), 0.07, 0.055, "head", max_lod=1)


def build():
    fig = Figure("mossling", body_path(), SQUAT)
    hips, chest = fig.joints["pelvis"].y, fig.joints["chest"].y
    c = Vector((0, chest + 0.26, 0.03))
    rows = [(hips - 0.06, 0.13, 0.12), (hips + 0.02, 0.20, 0.17), (chest - 0.02, 0.235, 0.19), (chest + 0.12, 0.225, 0.18), (chest + 0.22, 0.16, 0.13)]
    fig.add(loft([[Vector((w * (1 + 0.04 * math.sin(6 * a)) * math.sin(a), y, 0.02 + d * math.cos(a))) for a in (2 * math.pi * k / 18 for k in range(18))] for y, w, d in rows]), "bark", "chest")
    face(fig, c)
    cap(fig, c)

    def beard_mat(u, v):
        a = -1.25 + 2.5 * u
        d = Vector((math.sin(a), 0, math.cos(a)))
        y = c.y - 0.20 - 0.10 * math.cos(a) - 0.16 * v
        return Vector((0, y, 0.02)) + Vector((d.x * (0.285 - 0.02 * v), 0, d.z * (0.255 - 0.015 * v))), d

    fig.add(mat(beard_mat, 18, 5, 0.030, 0.014), "moss", "chest")
    for row, (y, length) in enumerate(((0.0, 0.17), (0.6, 0.24), (1.0, 0.23))):
        rim = [beard_mat((k + 0.5 * (row % 2)) / 14, y) for k in range(15)]
        fig.add(fringe([(p + n * 0.022, n) for p, n in rim], length * 0.9, 0.024, row * 5), "moss" if row != 1 else "moss_dark", "chest", max_lod=1 if row else 2)
    back = [(Vector((0.27 * math.sin(a), chest + 0.14, 0.02 + 0.22 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for a in (1.9 + 2.5 * k / 9 for k in range(10))]
    fig.add(fringe(back, 0.24, 0.026, 2), "moss_dark", "chest", max_lod=1)

    shoulder = Vector(fig.joints["upperarm_l"])
    limb(fig, "upperarm_l", "forearm_l", [(0, -0.12), (0.070, -0.05), (0.078, 0.25), (0.066, 0.8), (0.075, 1.0), (0, 1.12)], "bark_pale", 12)
    limb(fig, "forearm_l", "hand_l", [(0, -0.12), (0.072, 0.0), (0.090, 0.35), (0.100, 0.75), (0.082, 1.0), (0, 1.08)], "bark_pale", 12)
    cuff(fig, "forearm_l", "hand_l", 0.86, 0.108, 0.045, "bark", 0.012, 12)
    for lift, size, y in ((0.035, 0.155, 0.055), (0.075, 0.115, -0.045)):
        m = mk.frame(shoulder + Vector((lift, y, 0.01)), (0.75, 0.75, 0.05))
        fig.add(mk.lathe([(0, -0.012), (size * 0.6, -0.03), (size, -0.055), (size * 1.03, -0.040), (size * 0.92, 0.012), (size * 0.55, 0.050), (0, 0.066)], 16, m), "mushroom_cap", "upperarm_l", mirror=True)
    fig.add(clump(shoulder + Vector((0.0, 0.125, 0.0)), (0.2, 1, 0.1), 0.085, 4, 0.10), "moss", "upperarm_l", mirror=True)
    m, _ = along(fig, "forearm_l", "hand_l")
    fig.add(clump(m @ Vector((0.0, 0.085, 0.05)), Vector((1, 0.1, 0.1)), 0.055, 4, 0.13), "moss", "forearm_l", mirror=True, max_lod=1)
    hand(fig, 1.85, 4, 0.72, 0.62, 0.021, "bark_pale", "bark_pale")

    limb(fig, "thigh_l", "shin_l", [(0, -0.2), (0.100, 0.0), (0.110, 0.4), (0.095, 1.0), (0, 1.15)], "bark", 12)
    limb(fig, "shin_l", "foot_l", [(0, -0.15), (0.092, 0.0), (0.092, 0.5), (0.105, 1.0), (0, 1.3)], "bark_pale", 12)
    toes(fig, 4, 0.085, 0.040, "bark_pale", None, 0.095, 0.080)
    hip = [(Vector((0.20 * math.sin(a), hips + 0.02, 0.02 + 0.17 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for a in (2 * math.pi * k / 16 for k in range(16))]
    fig.add(fringe(hip, 0.17, 0.028, 1), "moss_dark", weights=lambda p: fig.coat_weights(p, hips + 0.05), max_lod=1)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 0, (45000, 10400, 3600))

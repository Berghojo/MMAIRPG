"""Mooskappling (Mossling, level 12): a walking toadstool; bark face under a broad plated cap, moss beard, cap-shaped
shoulder guards, stubby root feet."""
from mirebound_common import *  # noqa: F403

SQUAT = {"pelvis": (1, 1, 1), "spine": (1, 0.8, 1), "chest": (1, 0.62, 1), "neck": (1, 0.6, 1)}
for arm in ("l", "r"):
    s = 1 if arm == "l" else -1
    SQUAT.update({f"thigh_{arm}": (1, 0.46, 1), f"shin_{arm}": (1, 0.40, 1), f"thigh_{arm}.shift": (0.045 * s, -0.02, 0), f"upperarm_{arm}": (1, 0.80, 1),
                  f"forearm_{arm}": (1, 0.74, 1), f"upperarm_{arm}.shift": (0.085 * s, -0.05, 0)})


FACE_SIDES, FACE_ROWS = 72, 31


def face(fig, c):
    """An old man of the woods: furrowed bark, tired lids over glowing eyes, bushy brows that hang outwards, a thick nose,
    a moustache of moss."""
    rows = ((-0.30, 0.20, 0.17), (-0.20, 0.275, 0.235), (-0.06, 0.310, 0.270), (0.08, 0.305, 0.262), (0.20, 0.255, 0.215), (0.30, 0.15, 0.13))
    outline = curve(rows, FACE_ROWS)

    def loop(row):
        y, w, d = row
        out = []
        for k in range(FACE_SIDES):
            a = 2 * math.pi * k / FACE_SIDES
            front = smooth(0.35, 0.95, math.cos(a))
            groove = 0.030 * math.sin(7 * a + 9 * y) + 0.012 * (1 - front) * math.sin(26 * a + 14 * y + 1.5 * math.sin(20 * y))
            wrinkle = 0.014 * front * smooth(0.10, 0.14, y) * math.sin(150 * y + 2.0 * math.cos(3 * a))
            socket = -0.060 * math.exp(-(((abs(w * math.sin(a)) - 0.118) / 0.062) ** 2 + ((y - 0.030) / 0.052) ** 2)) * smooth(0.0, 0.4, math.cos(a))
            cheek = 0.055 * math.exp(-(((abs(w * math.sin(a)) - 0.150) / 0.070) ** 2 + ((y + 0.075) / 0.055) ** 2)) * smooth(0.0, 0.4, math.cos(a))
            r = 1 + groove + wrinkle + socket + cheek
            out.append(c + Vector((w * r * math.sin(a), y, d * r * math.cos(a))))
        return out

    fig.add(loft([loop(row) for row in outline]), "bark_pale", "head")
    for s in (1, -1):
        eye = c + Vector((s * 0.112, 0.030, 0.216))
        fig.add(ellipsoid(eye, (0.047, 0.043, 0.034), 14, 9), "bog_glow", "head")
        fig.add(lid(eye, s, 0.056, 0.05, 1.05), "bark_pale", "head", max_lod=1)
        fig.add(lid(eye, s, 0.054, 2.15, 2.75), "bark_pale", "head", max_lod=1)
        fig.add(gnarled([c + Vector((s * 0.034, 0.098, 0.268)), c + Vector((s * 0.100, 0.118, 0.270)), c + Vector((s * 0.170, 0.100, 0.228)), c + Vector((s * 0.215, 0.055, 0.178))], 0.024, 0.014, 9, 8), "bark", "head")
        brow = [(c + Vector((s * (0.045 + 0.155 * t), 0.120 - 0.060 * t * t, 0.285 - 0.090 * t * t)), Vector((s * 0.5 * t, 0, 1))) for t in (k / 8 for k in range(9))]
        fig.add(fringe(brow, 0.060, 0.012, 2), "moss_dark", "head", max_lod=1)
        fig.add(ellipsoid(c + Vector((s * 0.034, -0.058, 0.288)), (0.026, 0.023, 0.026), 12, 8), "bark_pale", "head")
        beard = [(c + Vector((s * (0.012 + 0.115 * t), -0.100 - 0.030 * t, 0.292 - 0.060 * t * t)), Vector((s * (0.4 + t), 0, 1))) for t in (k / 6 for k in range(7))]
        fig.add(fringe(beard, 0.110, 0.017, 5), "moss", "head", max_lod=1)
        fig.add(fringe([(p + Vector((0, -0.008, -0.008)), n) for p, n in beard], 0.135, 0.015, 1), "moss_dark", "head", max_lod=1)
    fig.add(tapered(curve([c + Vector((0, 0.095, 0.250)), c + Vector((0, 0.045, 0.276)), c + Vector((0, 0.0, 0.302)), c + Vector((0, -0.045, 0.322)), c + Vector((0, -0.080, 0.296))], 13),
                    [0.018, 0.020, 0.022, 0.024, 0.026, 0.028, 0.031, 0.035, 0.039, 0.041, 0.038, 0.030, 0.014], 14), "bark_pale", "head")
    fig.add(tapered(curve([c + Vector((-0.085, -0.178, 0.232)), c + Vector((0, -0.190, 0.262)), c + Vector((0.085, -0.178, 0.232))], 7), [0.010, 0.017, 0.022, 0.024, 0.022, 0.017, 0.010], 10), "bark_pale", "head", max_lod=1)


def lid(eye, s, radius, p0, p1):
    """Part of a shell over the eye, from polar angle p0 to p1; it slopes down towards the temple."""
    def surface(u, v):
        a, p = -1.45 + 2.9 * u, p0 + (p1 - p0) * v
        d = Vector((math.sin(p) * math.sin(a), math.cos(p), math.sin(p) * math.cos(a)))
        return eye + Vector((d.x, d.y * 0.94 - 0.22 * s * d.x, d.z * 0.80)) * radius, d

    return mk.shell(surface, 10, 4, 0.006)


def cap(fig, c):
    """The hat: a sagging dome of overlapping bark plates, gills beneath, a moss mat and two toadstools on top."""
    top = c + Vector((0, 0.17, -0.02))
    warts = ((0.55, 0.50, 0.034), (0.10, 0.62, 0.042), (-0.35, 0.70, 0.030), (1.15, 0.72, 0.040), (0.75, 0.86, 0.028), (-0.10, 0.88, 0.032), (1.40, 0.90, 0.030), (2.95, 0.55, 0.040), (3.40, 0.75, 0.034), (2.70, 0.80, 0.028), (-0.75, 0.90, 0.036), (0.35, 0.78, 0.024))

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
    for a, v, size in warts:
        p, n = crown(a, v)
        fig.add(ellipsoid((0, 0, 0), (size, size * 0.86, size * 0.40), 12, 6, on(p + n * 0.030, n)), "mushroom_flesh", "head", max_lod=1)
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
        moss(fig, patch(*spec), 18, 7, 0.026, 0.012, "head")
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


def belongings(fig, hips):
    """What a wanderer of the bog carries: a rope belt, a lantern, a pouch and a coil of twine."""
    for lift, height in ((0.012, 0.0), (0.014, 0.026)):
        turn = [Vector(((0.215 + lift) * math.sin(a), hips + 0.055 + height + 0.012 * math.cos(2 * a), 0.02 + (0.185 + lift) * math.cos(a))) for a in (2 * math.pi * k / 24 for k in range(24))]
        fig.add(mk.sweep(0.013, turn, 7, closed=True), "rope", "pelvis", max_lod=1)
    knot = Vector((0.085, hips + 0.066, 0.212))
    fig.add([ellipsoid(knot, (0.024, 0.020, 0.018), 10, 6)] + [strand(knot + Vector((x, -0.01, 0.004)), (0.1, 0, 1), 0.13, 0.012, x * 20) for x in (-0.012, 0.012)], "rope", "pelvis", max_lod=1)
    lantern(fig, (0.215, hips + 0.030, 0.135), 0.95, "pelvis")
    pouch = Vector((-0.205, hips - 0.035, 0.125))
    turned = on(pouch, (-0.8, 0.0, 0.6))
    fig.add(loft([[turned @ Vector((x * w, y, z * d)) for x, z in ((math.cos(a), math.sin(a)) for a in (2 * math.pi * k / 16 for k in range(16)))] for y, w, d in ((-0.062, 0.028, 0.018), (-0.050, 0.050, 0.032), (-0.010, 0.056, 0.036), (0.030, 0.040, 0.026), (0.050, 0.030, 0.020), (0.066, 0.040, 0.028))]), "leather_patch", "pelvis", max_lod=1)
    fig.add(mk.sweep(0.0055, [turned @ Vector((0.034 * math.cos(a), 0.046, 0.024 * math.sin(a))) for a in (2 * math.pi * k / 14 for k in range(14))], 6, closed=True), "rope", "pelvis", max_lod=0)


def build():
    fig = Figure("mossling", body_path(), SQUAT)
    hips, chest = fig.joints["pelvis"].y, fig.joints["chest"].y
    c = Vector((0, chest + 0.26, 0.03))
    rows = [(hips - 0.06, 0.13, 0.12), (hips + 0.02, 0.20, 0.17), (chest - 0.02, 0.235, 0.19), (chest + 0.12, 0.225, 0.18), (chest + 0.22, 0.16, 0.13)]
    fig.add(loft([[Vector((w * (1 + 0.04 * math.sin(6 * a)) * math.sin(a), y, 0.02 + d * math.cos(a))) for a in (2 * math.pi * k / 18 for k in range(18))] for y, w, d in rows]), "bark", "chest")
    face(fig, c)
    cap(fig, c)
    belongings(fig, hips)

    def beard_mat(u, v):
        a = -1.25 + 2.5 * u
        d = Vector((math.sin(a), 0, math.cos(a)))
        y = c.y - 0.20 - 0.10 * math.cos(a) - 0.16 * v
        return Vector((0, y, 0.02)) + Vector((d.x * (0.285 - 0.02 * v), 0, d.z * (0.255 - 0.015 * v))), d

    moss(fig, beard_mat, 18, 5, 0.030, 0.014, "chest")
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
    done(build(), 0, (18000, 6500, 1800))

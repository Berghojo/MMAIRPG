"""Schilfgaenger (Reedwalker, level 15): a gaunt copper construct with one great bog-light eye under a moss cowl, reeds
growing from its back, long clawed hands."""
from mirebound_common import *  # noqa: F403

GAUNT = {"chest": (1, 0.90, 1), "spine": (1, 1.15, 1), "pelvis": (1, 1, 1), "neck": (1, 1.1, 1)}
for arm in ("l", "r"):
    s = 1 if arm == "l" else -1
    GAUNT.update({f"thigh_{arm}": (1, 1.02, 1), f"shin_{arm}": (1, 1.06, 1), f"upperarm_{arm}": (1, 1.12, 1), f"forearm_{arm}": (1, 1.24, 1),
                  f"thigh_{arm}.shift": (-0.012 * s, 0, 0), f"upperarm_{arm}.shift": (0.012 * s, 0.01, -0.03)})


def head(fig):
    c = fig.joints["head"] + Vector((0, 0.10, 0.02))
    eye = mk.frame(c + Vector((0, 0.005, 0.085)), (0.0, -0.03, 1.0))
    fig.add(ellipsoid(c + Vector((0, 0.01, -0.015)), (0.098, 0.118, 0.112), 16, 10), "copper_aged", "head")
    fig.add(mk.lathe([(0.086, -0.03), (0.092, 0.0), (0.090, 0.030), (0.080, 0.040), (0.068, 0.040), (0.062, 0.016), (0.062, -0.02)], 20, eye), "copper_aged", "head")
    fig.add(mk.ring(0.066, 0.052, 0.012, 0.028, 18, eye), "verdigris", "head", max_lod=1)
    fig.add(dome(0.058, 0.030, 18, 5, eye @ Matrix.Translation((0, 0, 0.008))), "bog_glow", "head")
    fig.add(rivets([(eye @ Vector((0.081 * math.cos(a), 0.081 * math.sin(a), 0.040)), eye.to_3x3() @ Vector((0, 0, 1))) for a in (2 * math.pi * k / 8 for k in range(8))], 0.006), "copper_aged", "head", max_lod=0)
    jaw = [c + Vector((x, y, z)) for x, y, z in ((0, -0.075, 0.075), (0, -0.115, 0.060), (0, -0.135, 0.020))]
    fig.add(tapered(jaw, [0.050, 0.040, 0.020], 10, 0.6), "copper_aged", "head")

    def cowl(u, v):
        a = -2.55 + 5.10 * u
        polar = 0.08 + (1.75 + 0.55 * abs(math.sin(a / 2)) - 0.72 * max(0.0, math.cos(a)) ** 2) * v
        d = Vector((math.sin(polar) * math.sin(a), math.cos(polar), math.sin(polar) * math.cos(a)))
        return c + Vector((0, 0.022, -0.025)) + Vector((d.x * 0.122, d.y * 0.132, d.z * 0.132)), d

    fig.add(mat(lambda u, v: cowl((u * 5.10 + 0.0) / 5.10, v), 26, 9, 0.022, 0.009), "moss", "head")
    for u0, u1, v, count, length, dark in ((0.02, 0.98, 0.98, 30, 0.17, False), (0.05, 0.95, 0.80, 22, 0.12, True), (0.30, 0.70, 0.97, 9, 0.05, False), (0.10, 0.90, 0.55, 15, 0.10, False)):
        rim = [cowl(u0 + (u1 - u0) * k / (count - 1), v) for k in range(count)]
        rim = [(p + n * 0.016, n) for p, n in rim if not (v < 0.99 and abs(p.x) < 0.075 and p.z > c.z + 0.05 and length > 0.06)]
        fig.add(fringe(rim, length, 0.013, count), "moss_dark" if dark else "moss", "head", max_lod=1)
    neck, chest = fig.joints["neck"], fig.joints["chest"]
    for k in range(6):
        p = Vector((0, neck.y - 0.045 + 0.030 * k, neck.z - 0.02 + 0.006 * k))
        fig.add(mk.tube(0.036 - 0.001 * k, -0.011, 0.011, 12, 0.004, mk.frame(p, (0, 1, 0.15))), "copper_aged" if k % 2 else "verdigris", "neck", max_lod=2 if k % 2 else 1)
    for s in (1, -1):
        fig.add(mk.sweep(0.010, curve([(s * 0.045, neck.y - 0.08, neck.z), (s * 0.052, neck.y, neck.z + 0.01), (s * 0.040, c.y - 0.10, c.z - 0.01)], 6), 6), "bark", "neck", max_lod=1)
    del chest


def torso(fig):
    chest, spine, hips = fig.joints["chest"], fig.joints["spine"], fig.joints["pelvis"]
    y0 = chest.y + 0.08
    rows = []
    for y, w, front, back in ((0.0, 0.085, 0.070, 0.060), (0.05, 0.128, 0.098, 0.078), (0.12, 0.158, 0.118, 0.090), (0.19, 0.160, 0.104, 0.092), (0.245, 0.120, 0.070, 0.078), (0.27, 0.060, 0.040, 0.050)):
        rows.append([Vector((w * math.sin(a), y0 + y, 0.045 + (front if math.cos(a) > 0 else back) * math.cos(a))) for a in (2 * math.pi * k / 22 for k in range(22))])
    fig.add(loft(rows), "copper_aged", "chest")
    port = mk.frame(Vector((0.0, y0 + 0.105, 0.150)), (0, -0.05, 1))
    fig.add([mk.ring(0.066, 0.044, -0.02, 0.026, 18, port), mk.ring(0.040, 0.028, -0.01, 0.016, 14, port)], "copper_aged", "chest")
    fig.add(mk.tube(0.046, -0.02, 0.002, 14, 0.0, port), "iron", "chest", max_lod=1)
    fig.add([mk.box((0, x, 0.006), (0.036, 0.004, 0.005), 0, 0, port) for x in (-0.018, 0.0, 0.018)], "verdigris", "chest", max_lod=0)
    fig.add(rivets([(port @ Vector((0.055 * math.cos(a), 0.055 * math.sin(a), 0.026)), port.to_3x3() @ Vector((0, 0, 1))) for a in (2 * math.pi * k / 8 for k in range(8))], 0.006), "verdigris", "chest", max_lod=0)
    for s in (1, -1):
        def pec(u, v, s=s):
            a = s * (0.42 + 0.95 * u)
            y = y0 + 0.215 - (0.150 - 0.05 * u) * v
            w = 0.158 + 0.012 * math.sin(v * math.pi)
            return Vector((w * math.sin(a), y, 0.045 + 0.122 * math.cos(a))), Vector((math.sin(a), 0.1, math.cos(a)))
        fig.add(mk.shell(pec, 7, 5, 0.013), "verdigris", "chest")
        edge = [pec(u, 1.0)[0] + pec(u, 1.0)[1] * 0.013 for u in (k / 7 for k in range(8))]
        fig.add(mk.sweep(0.007, edge, 6), "copper_aged", "chest", max_lod=1)
    low = hips.y + 0.05
    for k in range(6):
        y = low + (y0 - low) * (k + 0.5) / 6
        bone = "spine" if k > 1 else "pelvis"
        m = Matrix.Translation((0, y, 0.030)) @ Matrix.Rotation(-math.pi / 2, 4, "X")
        fig.add(mk.lathe([(0, -0.017), (0.034, -0.015), (0.046, -0.005), (0.046, 0.005), (0.034, 0.015), (0, 0.017)], 12, m), "copper_aged" if k % 2 else "bark", bone)
        fig.add(mk.box((0, y, -0.022), (0.010, 0.009, 0.022), 0.004, 1), "copper_aged", bone, max_lod=1)
    for s in (1, -1):
        rope = curve([(s * 0.060, low - 0.02, 0.055), (s * 0.040, (low + y0) / 2, 0.075), (s * 0.072, y0 + 0.02, 0.085)], 8)
        fig.add(mk.sweep(0.0085, rope, 6), "bark", weights=lambda p: {"spine": smooth(low, y0, p.y), "pelvis": 1 - smooth(low, y0, p.y)}, max_lod=1)
    del spine


def hips(fig):
    h = fig.joints["pelvis"]
    rows = [[Vector((w * math.sin(a), h.y + y, 0.03 + d * math.cos(a))) for a in (2 * math.pi * k / 18 for k in range(18))]
            for y, w, d in ((0.065, 0.050, 0.045), (0.045, 0.115, 0.075), (0.0, 0.130, 0.085), (-0.055, 0.080, 0.065), (-0.10, 0.030, 0.035))]
    fig.add(loft(rows), "copper_aged", "pelvis")
    for s in (1, -1):
        def flap(u, v, s=s):
            a = s * (0.12 + 1.35 * u)
            y = h.y + 0.055 - (0.14 - 0.02 * u + 0.05 * math.sin(math.pi * u)) * v
            return Vector(((0.128 + 0.035 * v) * math.sin(a), y, 0.03 + (0.092 + 0.030 * v) * math.cos(a))), Vector((math.sin(a), 0.25, math.cos(a)))
        fig.add(mk.shell(flap, 9, 4, 0.010), "verdigris", "pelvis")
        fig.add(mk.sweep(0.006, [flap(k / 9, 1.0)[0] + Vector(flap(k / 9, 1.0)[1]) * 0.009 for k in range(10)], 6), "copper_aged", "pelvis", max_lod=1)
    crest = on((0, h.y - 0.005, 0.135), (0, 0.05, 1))
    fig.add(mk.slab([(0.0, 0.10), (0.012, 0.09), (0.016, 0.0), (0.008, -0.13), (0.0, -0.16), (-0.008, -0.05)], 0.030, 0.006, 1, crest), "copper_aged", "pelvis")

    def drape(a0, a1, length, count, start, material):
        rim = [(Vector((0.135 * math.sin(a), h.y - 0.03, 0.03 + 0.10 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for a in (a0 + (a1 - a0) * k / (count - 1) for k in range(count))]
        fig.add(fringe(rim, length, 0.017, start), material, weights=lambda p: fig.coat_weights(p, h.y), max_lod=1)

    drape(-0.55, 0.75, 0.42, 14, 0, "moss")
    drape(-0.40, 0.60, 0.52, 9, 4, "moss_dark")
    drape(2.3, 4.2, 0.46, 14, 2, "moss_dark")
    drape(1.5, 1.9, 0.20, 5, 5, "moss")


def limbs(fig):
    for bone, child, r in (("upperarm_l", "forearm_l", 0.030), ("forearm_l", "hand_l", 0.030), ("thigh_l", "shin_l", 0.042), ("shin_l", "foot_l", 0.036)):
        limb(fig, bone, child, [(0, 0.02), (r * 0.75, 0.05), (r * 1.05, 0.14), (r * 1.20, 0.38), (r * 0.95, 0.72), (r * 0.72, 0.95), (0, 0.97)], "bark" if bone in ("upperarm_l", "thigh_l") else "copper_aged", 12)
    ball(fig, "upperarm_l", 0.045, "iron")
    ball(fig, "forearm_l", 0.034, "iron")
    ball(fig, "hand_l", 0.026, "iron")
    ball(fig, "thigh_l", 0.052, "iron")
    ball(fig, "shin_l", 0.042, "iron")
    ball(fig, "foot_l", 0.036, "iron")
    for bone, child, spots in (("upperarm_l", "forearm_l", ((0.20, 0.042), (0.86, 0.036))), ("forearm_l", "hand_l", ((0.12, 0.040), (0.55, 0.043), (0.92, 0.034))),
                               ("thigh_l", "shin_l", ((0.18, 0.054), (0.84, 0.046))), ("shin_l", "foot_l", ((0.12, 0.046), (0.60, 0.048), (0.92, 0.036)))):
        for t, r in spots:
            cuff(fig, bone, child, t, r, 0.026, "copper_aged", 0.009, 12)
    plate(fig, "forearm_l", "hand_l", 0.33, 1.4, (0.026, 0.066, 0.008), "verdigris", 0.040, "copper_aged", max_lod=1)
    plate(fig, "shin_l", "foot_l", 0.36, 0.0, (0.032, 0.088, 0.009), "verdigris", 0.044, "copper_aged", max_lod=1)
    plate(fig, "thigh_l", "shin_l", 0.45, 0.35, (0.036, 0.095, 0.009), "verdigris", 0.052, "copper_aged", max_lod=1)
    knee = fig.joints["shin_l"]
    m = on(knee + Vector((0, 0.005, 0.040)), (0, 0.1, 1))
    fig.add(dome(0.046, 0.028, 12, 3, m), "copper_aged", "shin_l", mirror=True)
    fig.add(mk.ring(0.022, 0.012, 0.024, 0.036, 10, m), "verdigris", "shin_l", mirror=True, max_lod=0)
    shoulder = fig.joints["upperarm_l"]
    m = mk.frame(shoulder + Vector((0.004, 0.012, 0.0)), (0.75, 0.65, 0.05))
    fig.add(mk.lathe([(0.096, -0.050), (0.102, -0.040), (0.094, 0.010), (0.066, 0.044), (0.030, 0.060), (0, 0.064)], 16, m), "copper_aged", "upperarm_l", mirror=True)
    fig.add([mk.ring(0.106, 0.092, -0.054, -0.036, 16, m), mk.tube(0.020, 0.05, 0.074, 10, 0.004, m)], "verdigris", "upperarm_l", mirror=True, max_lod=1)
    fig.add(clump(m @ Vector((-0.045, 0.0, 0.040)), (0.1, 1, 0), 0.066, 6, 0.0) + fringe([(m @ Vector((0.085 * math.cos(a), 0.085 * math.sin(a), 0.004)), Vector((0.8, 0, math.sin(a) * -0.6))) for a in (0.6 + 0.26 * k for k in range(18))], 0.19, 0.014, 3),
            "moss", "upperarm_l", mirror=True, max_lod=1)
    for bone, child, t, length, start in (("forearm_l", "hand_l", 0.05, 0.28, 0), ("upperarm_l", "forearm_l", 0.45, 0.20, 4)):
        a, b = Vector(fig.joints[bone]), Vector(fig.joints[child])
        p = a.lerp(b, t)
        rim = [(p + Vector((0.032 * math.cos(q), 0, 0.032 * math.sin(q))), Vector((math.cos(q), 0, math.sin(q)))) for q in (2 * math.pi * k / 9 for k in range(9))]
        fig.add(fringe(rim, length, 0.013, start), "moss_dark", bone, mirror=True, max_lod=1)
    hand(fig, 1.12, 3, 1.75, 0.34, 0.013, "copper_aged", "bark", 0.055)
    toes(fig, 3, 0.115, 0.022, "copper_aged", "bark", 0.050, 0.050)


def reeds(fig):
    chest = fig.joints["chest"]
    root = Vector((-0.05, chest.y + 0.12, -0.055))
    fig.joint("sack", "chest", root)
    fig.add(sum((clump(root + Vector(o), d, s) for o, d, s in (((0, 0.05, 0.0), (0, 0.3, -1), 0.10), ((0.09, 0.0, 0.0), (0.3, 0, -1), 0.085), ((-0.09, 0.10, 0.01), (-0.4, 0.4, -1), 0.08), ((0.02, 0.16, 0.0), (0, 0.8, -0.8), 0.08))), []), "moss", "sack")
    rim = [(root + Vector((x, 0.02, -0.035)), Vector((x * 2, 0, -1))) for x in (-0.13 + 0.026 * k for k in range(11))]
    fig.add(fringe(rim, 0.40, 0.018, 1), "moss_dark", "sack", max_lod=1)
    for x, z, tx, ty, tz, head_length in ((-0.06, -0.02, -0.24, 0.62, -0.17, 0.10), (0.00, -0.03, -0.10, 0.78, -0.20, 0.12), (0.05, -0.02, 0.06, 0.66, -0.16, 0.10), (-0.10, 0.0, -0.38, 0.44, -0.12, 0.085), (0.08, -0.02, 0.17, 0.50, -0.14, 0.085)):
        a, b = root + Vector((x, 0.02, z)), root + Vector((tx, ty, tz))
        stem = curve([a, a.lerp(b, 0.5) + Vector((0.03, 0.02, -0.02)), b], 7)
        fig.add(mk.sweep(0.0075, stem, 6), "reed_leaf", "sack")
        d = (stem[-1] - stem[-2]).normalized()
        fig.add(mk.lathe([(0, -0.01), (0.017, 0.0), (0.021, head_length * 0.25), (0.020, head_length * 0.8), (0.012, head_length), (0, head_length * 1.04)], 9, mk.frame(b, d)), "cattail", "sack")
        fig.add(tapered([b + d * head_length, b + d * (head_length + 0.07)], [0.005, 0.001], 4), "reed_leaf", "sack", max_lod=1)
    for x, tx, ty, tz, droop in ((-0.08, -0.30, 0.55, -0.20, 0.14), (-0.03, -0.16, 0.62, -0.32, 0.06), (0.03, 0.12, 0.60, -0.30, 0.10), (0.08, 0.26, 0.42, -0.20, 0.16), (-0.12, -0.42, 0.30, -0.14, 0.16), (0.0, 0.02, 0.50, -0.38, 0.12)):
        a, b = root + Vector((x, 0.0, -0.02)), root + Vector((tx, ty, tz))
        leaf = curve([a, a.lerp(b, 0.6) + Vector((0, 0.10, 0)), b, b + Vector((tx * 0.35, -droop, tz * 0.2))], 10)
        fig.add(tapered(leaf, [0.012 + 0.006 * math.sin(math.pi * k / 9) if k < 9 else 0.001 for k in range(10)], 5, 0.22), "reed_leaf", "sack")


def build():
    fig = Figure("reedwalker", body_path(), GAUNT)
    torso(fig)
    hips(fig)
    limbs(fig)
    reeds(fig)
    head(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 1, (55000, 12800, 4400))

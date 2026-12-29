"""Moorhueter (Mire Warden, level 20, boss): a tree spirit in a warden's armour; antler branches and a clockwork halo over
a hooded bark mask, the bog heart in a brass ring on its chest, shield-like gauntlets, lanterns on two branches and a
gown of walking roots."""
from mirebound_common import *  # noqa: F403
from true_form import LEFT, RIGHT, bare_hand

WARDEN = {"pelvis": (1, 1, 1), "spine": (1, 1.1, 1), "chest": (1, 1.0, 1), "neck": (1, 0.7, 1)}
for arm in ("l", "r"):
    s = 1 if arm == "l" else -1
    WARDEN.update({f"thigh_{arm}": (1, 1.0, 1), f"shin_{arm}": (1, 1.0, 1), f"thigh_{arm}.shift": (0.03 * s, 0, 0), f"upperarm_{arm}": (1, 1.05, 1),
                   f"forearm_{arm}": (1, 1.06, 1), f"upperarm_{arm}.shift": (0.115 * s, 0.02, -0.02)})


def trunk(fig):
    hips, chest, neck = fig.joints["pelvis"].y, fig.joints["chest"].y, fig.joints["neck"].y
    rows = []
    for y, w, d in ((hips - 0.10, 0.17, 0.15), (hips + 0.04, 0.150, 0.125), (hips + 0.16, 0.145, 0.115), (chest + 0.05, 0.195, 0.140), (chest + 0.17, 0.255, 0.165), (chest + 0.28, 0.265, 0.165), (neck - 0.01, 0.17, 0.12), (neck + 0.06, 0.09, 0.08)):
        rows.append([Vector((w * (1 + 0.05 * math.sin(6 * a + 7 * y)) * math.sin(a), y, 0.03 + d * (1 + 0.05 * math.sin(6 * a + 7 * y)) * math.cos(a))) for a in (2 * math.pi * k / 26 for k in range(26))])
    fig.add(loft(rows), "bark", weights=lambda p: {"chest": smooth(hips + 0.05, chest + 0.03, p.y), "pelvis": 1 - smooth(hips + 0.05, chest + 0.03, p.y)})
    lift = lambda p: {"chest": smooth(hips, chest, p.y), "pelvis": 1 - smooth(hips, chest, p.y)}  # noqa: E731
    for s in (1, -1):
        for path, r in ((((0.13, -0.10, 0.10), (0.05, 0.12, 0.155), (0.13, 0.30, 0.175), (0.24, 0.48, 0.10)), 0.032), (((0.02, -0.08, 0.14), (0.10, 0.10, 0.135), (0.03, 0.26, 0.165), (0.10, 0.40, 0.18)), 0.024),
                        (((0.15, -0.08, -0.08), (0.10, 0.15, -0.11), (0.20, 0.40, -0.13)), 0.034)):
            fig.add(gnarled([(s * x, hips + y, 0.03 + z) for x, y, z in path], r, r * 0.55, 14, 8), "bark_pale", weights=lift, max_lod=1)


def heart(fig):
    c = Vector((0, fig.joints["chest"].y + 0.185, 0.225))
    m = mk.frame(c, (0, 0.05, 1))
    fig.add([mk.ring(0.150, 0.118, -0.028, 0.022, 32, m), mk.ring(0.162, 0.146, -0.034, 0.006, 32, m)], "brass", "chest")
    fig.add(mk.ring(0.112, 0.100, -0.012, 0.012, 28, m), "copper_aged", "chest", max_lod=1)
    fig.add(mk.tube(0.120, -0.06, -0.022, 24, 0, m), "bark", "chest")
    gem = [(0, -0.034), (0.040, -0.026), (0.064, -0.004), (0.040, 0.034), (0, 0.048)]
    fig.add(mk.lathe(gem, 8, m @ Matrix.Diagonal((0.86, 1.50, 1, 1))), "bog_crystal", "chest")
    for k in range(8):
        a = 2 * math.pi * k / 8
        r = m @ Matrix.Rotation(a, 4, "Z")
        fig.add(mk.box((0.095, 0, 0.0), (0.026, 0.005, 0.006), 0.002, 1, r), "brass", "chest", max_lod=1)
        if k % 2 == 0:
            fig.add(tapered([r @ Vector((0.150, 0, 0)), r @ Vector((0.178, 0, 0.004)), r @ Vector((0.215 if k != 6 else 0.33, 0, 0))], [0.018, 0.013, 0.002], 6, 0.6), "brass", "chest")
        else:
            fig.add(rivets([(r @ Vector((0.133, 0, 0.022)), m.to_3x3() @ Vector((0, 0, 1)))], 0.012), "brass", "chest", max_lod=0)
    drop = c + Vector((0, -0.245, 0.0))
    fig.add(mk.lathe([(0, -0.050), (0.018, -0.012), (0.013, 0.022), (0, 0.038)], 6, Matrix.Translation(drop) @ Matrix.Rotation(-math.pi / 2, 4, "X")), "bog_glow", "chest", max_lod=1)
    chain = curve([c + Vector((-0.13, 0.05, 0.0)), c + Vector((-0.19, -0.05, -0.03)), c + Vector((-0.24, 0.10, -0.10))], 7)
    for s in (1, -1):
        fig.add(mk.sweep(0.008, [Vector((s * -p.x, p.y, p.z)) for p in chain], 5), "brass", "chest", max_lod=1)


def mask(fig):
    """Deep-set bark mask under a peaked brass cowl."""
    c = fig.joints["head"] + Vector((0, 0.045, 0.045))
    fig.add(loft([[c + Vector((w * math.sin(a), y, z + d * math.cos(a))) for a in (2 * math.pi * k / 16 for k in range(16))]
                  for y, w, d, z in ((-0.19, 0.020, 0.025, 0.045), (-0.10, 0.062, 0.070, 0.02), (0.0, 0.086, 0.092, 0.0), (0.09, 0.080, 0.088, -0.01), (0.16, 0.040, 0.045, -0.02))]), "bark_pale", "head")
    for s in (1, -1):
        eye = c + Vector((s * 0.036, 0.008, 0.079))
        fig.add(tapered([eye + Vector((-s * 0.017, -0.009, 0.006)), eye + Vector((0, 0, 0.008)), eye + Vector((s * 0.026, -0.004, -0.010))], [0.004, 0.0115, 0.003], 7, 0.7), "bog_glow", "head")
        fig.add(tapered([c + Vector((s * 0.008, 0.018, 0.098)), c + Vector((s * 0.045, 0.034, 0.088)), c + Vector((s * 0.090, 0.022, 0.045))], [0.011, 0.014, 0.006], 7), "bark", "head")
        fig.add(gnarled([c + Vector((s * 0.03, -0.09, 0.085)), c + Vector((s * 0.045, -0.17, 0.09)), c + Vector((s * 0.02, -0.25, 0.10))], 0.013, 0.003, 8, 6), "bark", "head", max_lod=1)
    fig.add(tapered([c + Vector((0, 0.03, 0.090)), c + Vector((0, -0.03, 0.108)), c + Vector((0, -0.055, 0.098))], [0.010, 0.016, 0.008], 7), "bark_pale", "head")
    fig.add([gnarled([c + Vector((x, -0.10, 0.082)), c + Vector((x * 1.3, -0.20, 0.10)), c + Vector((x * 0.8, -0.25 + abs(x), 0.115))], 0.014, 0.003, 9, 6) for x in (-0.012, 0.018)], "bark", "head", max_lod=1)

    def cowl(u, v):
        a = -2.45 + 4.9 * u + math.pi
        polar = 0.02 + 1.50 * min(v / 0.6, 1.0)
        fall = max(0.0, v - 0.6) / 0.4
        point = 0.10 * math.exp(-((v / 0.10) ** 2))
        d = Vector((math.sin(polar) * math.sin(a), math.cos(polar), math.sin(polar) * math.cos(a)))
        wide = 1 + 0.55 * fall * fall
        return c + Vector((0, 0.03 + point - 0.20 * fall, -0.015 - 0.02 * fall)) + Vector((d.x * 0.122 * wide, d.y * 0.150, d.z * 0.135 * wide)), d

    fig.add(mk.shell(cowl, 22, 12, 0.012), "verdigris", "head")
    for u in (0.0, 1.0):
        fig.add(mk.sweep(0.0105, [cowl(u, v / 12)[0] + cowl(u, v / 12)[1] * 0.006 for v in range(1, 13)], 7), "brass", "head")
    fig.add(mk.sweep(0.0095, [cowl(k / 22, 1.0)[0] + cowl(k / 22, 1.0)[1] * 0.006 for k in range(23)], 7), "brass", "head")
    crest = c + Vector((0, 0.27, 0.0))
    fig.add(tapered([crest + Vector((0, -0.10, 0.08)), crest + Vector((0, 0.0, 0.035)), crest + Vector((0, 0.11, 0.0))], [0.020, 0.016, 0.002], 6), "brass", "head")
    fig.add(mk.lathe([(0, -0.03), (0.017, 0.0), (0, 0.038)], 6, on(c + Vector((0, 0.145, 0.125)), (0, 0.4, 1))), "bog_glow", "head")


def halo(fig):
    c = Vector((0, fig.joints["head"].y + 0.20, -0.13))
    m = mk.frame(c, (0, 0.06, 1))
    arc = [m @ Vector((0.255 * math.cos(a), 0.255 * math.sin(a), 0)) for a in (-0.35 + (math.pi + 0.70) * k / 26 for k in range(27))]
    fig.add(mk.sweep(0.013, arc, 7), "brass", "chest")
    inner = [m @ Vector((0.205 * math.cos(a), 0.205 * math.sin(a), 0)) for a in (-0.15 + (math.pi + 0.3) * k / 22 for k in range(23))]
    fig.add(mk.sweep(0.006, inner, 5), "copper_aged", "chest", max_lod=1)
    for k in range(9):
        a = -0.15 + (math.pi + 0.3) * k / 8
        r = m @ Matrix.Rotation(a, 4, "Z")
        fig.add(mk.box((0.228, 0, 0), (0.030, 0.007, 0.007), 0.002, 1, r), "brass", "chest", max_lod=1)
        fig.add(mk.lathe([(0, 0.0), (0.012, 0.010), (0, 0.042 if k != 4 else 0.10)], 5, r @ Matrix.Translation((0.262, 0, 0)) @ Matrix.Rotation(math.pi / 2, 4, "Y")), "bog_glow" if k == 4 else "brass", "chest")
    for s in (1, -1):
        fig.add(gnarled([(s * 0.05, c.y - 0.42, -0.10), (s * 0.13, c.y - 0.25, -0.15), (s * 0.23, c.y - 0.06, -0.13)], 0.030, 0.012, 9, 7), "bark", "chest")


def branches(fig):
    """Antlers rising from the shoulders and the two crooked boughs that carry lanterns."""
    y = fig.joints["neck"].y
    for name, s in SIDES:
        def bough(points, r0, r1, count=14, lod=2):
            fig.add(gnarled([(s * a, y + b, d) for a, b, d in points], r0, r1, count, 8, 3, 0.18), "bark_pale", "chest", max_lod=lod)

        bough(((0.12, -0.08, -0.06), (0.24, 0.10, -0.10), (0.38, 0.17, -0.09), (0.45, 0.32, -0.08), (0.42, 0.46, -0.07)), 0.044, 0.010, 18)
        bough(((0.38, 0.17, -0.09), (0.50, 0.20, -0.07), (0.60, 0.33, -0.06), (0.58, 0.43, -0.06)), 0.028, 0.006, 12)
        bough(((0.45, 0.31, -0.08), (0.36, 0.38, -0.05), (0.31, 0.48, -0.05)), 0.018, 0.004, 9, 1)
        bough(((0.54, 0.25, -0.07), (0.66, 0.26, -0.05), (0.73, 0.32, -0.04)), 0.016, 0.004, 9, 1)
        bough(((0.25, 0.11, -0.10), (0.24, 0.24, -0.12), (0.29, 0.34, -0.12)), 0.020, 0.005, 9, 1)
        bough(((0.18, -0.10, -0.05), (0.42, 0.02, -0.08), (0.64, 0.00, -0.05), (0.80, 0.06, 0.0), (0.90, -0.02, 0.03), (0.87, -0.12, 0.05), (0.80, -0.13, 0.05)), 0.046, 0.012, 24)
        bough(((0.70, 0.01, -0.03), (0.76, 0.12, -0.05), (0.72, 0.19, -0.06)), 0.018, 0.004, 9, 1)
        hook = Vector((s * 0.83, y - 0.155, 0.05))
        dangle = f"dangle_{name}"
        fig.joint(dangle, "chest", hook)
        lantern(fig, hook, 1.75, dangle)
        small = Vector((s * 0.585, y + 0.215, -0.04))
        if s < 0:
            lantern(fig, small + Vector((0, 0, 0.0)), 0.95, "chest")
        for u0, u1, height, length, count, start in ((0.26, 0.62, -0.005, 0.24, 14, 1), (0.62, 0.86, 0.02, 0.20, 9, 6)):
            rim = [(Vector((s * (u0 + (u1 - u0) * k / (count - 1)), y + height + 0.02 * math.sin(k), -0.045 + 0.018 * (k % 3))), Vector((0.1 * s, 0, 1 if k % 2 else -1))) for k in range(count)]
            fig.add(fringe(rim, length, 0.018, start), "moss" if start == 1 else "moss_dark", "chest", max_lod=1)
        for a, b, d, size in ((0.36, 0.045, -0.06, 0.085), (0.52, 0.045, -0.05, 0.070), (0.40, 0.205, -0.08, 0.055), (0.70, 0.045, -0.02, 0.055)):
            fig.add(clump((s * a, y + b, d), (0, 1, 0.2), size, 4, 0.10), "moss", "chest", max_lod=1)
        for a, b, d, length in ((0.60, 0.33, -0.06, 0.20), (0.70, 0.28, -0.05, 0.16), (0.44, 0.33, -0.08, 0.13)):
            fig.add([strand((s * a, y + b, d), (0, 0, 1), length, 0.012, 0.3), strand((s * a - 0.012, y + b, d), (0, 0, -1), length * 0.7, 0.010, -0.4)], "moss_dark", "chest", max_lod=1)


def pauldron(fig):
    shoulder = Vector(fig.joints["upperarm_l"])
    for k, (dx, dy, w, length, material) in enumerate(((-0.05, 0.085, 0.165, 0.33, "verdigris"), (0.035, 0.015, 0.150, 0.25, "copper_aged"))):
        def sheet(u, v, dx=dx, dy=dy, w=w, length=length):
            x = 2 * u - 1
            taper = 1 - 0.55 * smooth(0.55, 1.0, v)
            out = -0.10 + length * v
            drop = -0.10 * v ** 1.6 * (1 + 0.6 * v) - 0.45 * w * abs(x) ** 2.2
            p = shoulder + Vector((dx + out * 0.90, dy + drop + 0.03 * math.sin(math.pi * v), x * w * taper))
            return p, Vector((0.30 + 0.5 * v, 1, 0.75 * x))

        fig.add(mk.shell(sheet, 10, 7, 0.013), material, "shoulder_l", mirror=True)
        edge = [sheet(0, v / 7) for v in range(8)] + [sheet(u / 10, 1.0) for u in range(1, 10)] + [sheet(1, 1 - v / 7) for v in range(8)]
        fig.add(mk.sweep(0.0115, [p + Vector(n).normalized() * 0.008 for p, n in edge], 7), "brass", "shoulder_l", mirror=True)
        fig.add(mk.sweep(0.007, [sheet(0.5, 0.10 + 0.85 * v / 7)[0] + Vector((0, 0.014, 0)) for v in range(8)], 6), "brass", "shoulder_l", mirror=True, max_lod=1)
        fig.add(rivets([(sheet(u, v)[0] + Vector((0, 0.013, 0)), sheet(u, v)[1]) for u in (0.14, 0.86) for v in (0.15, 0.45, 0.72)], 0.010), "brass", "shoulder_l", mirror=True, max_lod=0)
    fig.add(clump(shoulder + Vector((-0.06, 0.11, 0.04)), (0, 1, 0.3), 0.10, 5, 0.12), "moss", "shoulder_l", mirror=True, max_lod=1)
    for z in (0.10, -0.10):
        rim = [(shoulder + Vector((-0.10 + 0.034 * k, 0.055 - 0.008 * k, z * (1.25 - 0.03 * k))), Vector((0.2, 0, z * 8))) for k in range(9)]
        fig.add(fringe(rim, 0.36, 0.019, 4 if z > 0 else 9), "moss_dark", "shoulder_l", mirror=True, max_lod=1)


def arms(fig):
    ball(fig, "upperarm_l", 0.082, "iron")
    ball(fig, "forearm_l", 0.066, "copper_aged")
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.05), (0.060, 0.08), (0.072, 0.30), (0.062, 0.85), (0, 0.90)], "bark", 13)
    for t, r in ((0.42, 0.080), (0.78, 0.074)):
        cuff(fig, "upperarm_l", "forearm_l", t, r, 0.040, "copper_aged", 0.012, 14)
    limb(fig, "forearm_l", "hand_l", [(0, 0.05), (0.062, 0.06), (0.070, 0.5), (0.056, 1.0), (0, 1.02)], "bark", 13)
    elbow, wrist = Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"])
    down = (wrist - elbow).normalized()
    length = (wrist - elbow).length
    out = (Vector((1, 0, 0)) - down * down.x).normalized()
    front = Vector((0, 0, 1))
    for layer, (t0, t1, w0, w1, lift, material) in enumerate(((-0.14, 1.82, 0.185, 0.205, 0.072, "copper_aged"), (-0.04, 1.10, 0.160, 0.172, 0.100, "verdigris"))):
        def guard(u, v, t0=t0, t1=t1, w0=w0, w1=w1, lift=lift, layer=layer):
            x = 2 * u - 1
            w = (w0 + (w1 - w0) * v) * (1 - (0.93 if layer == 0 else 0.55) * smooth(0.60, 1.0, v))
            bow = lift + 0.030 * math.sin(math.pi * min(v * 1.3, 1.0)) - 0.085 * x * x
            notch = -0.075 * (1 - abs(x)) * (1 - v) * (1 if layer == 0 else 0.4)
            p = elbow + down * ((t0 + (t1 - t0) * v) * length + notch) + out * bow + front * (x * w)
            return p, out + front * (0.95 * x)

        fig.add(mk.shell(guard, 10, 10, 0.014), material, "forearm_l", mirror=True)
        edge = [guard(0, v / 10) for v in range(11)] + [guard(u / 10, 1.0) for u in range(1, 10)] + [guard(1, 1 - v / 10) for v in range(11)] + [guard(1 - u / 10, 0) for u in range(1, 10)]
        fig.add(mk.sweep(0.0125, [p + Vector(n).normalized() * 0.008 for p, n in edge], 7, closed=True), "brass", "forearm_l", mirror=True)
        if layer:
            fig.add(mk.sweep(0.009, [guard(0.5, v / 10)[0] + out * 0.015 for v in range(11)], 6), "brass", "forearm_l", mirror=True, max_lod=1)
            for v in (0.22, 0.62):
                fig.add(mk.sweep(0.008, [guard(u / 8, v + 0.07 * (1 - abs(u / 4 - 1)))[0] + Vector(guard(u / 8, v)[1]).normalized() * 0.014 for u in range(9)], 6), "brass", "forearm_l", mirror=True, max_lod=1)
            p, n = guard(0.5, 0.42)
            m = on(p + out * 0.016, out, -down)
            fig.add(mk.ring(0.034, 0.020, -0.004, 0.018, 14, m), "brass", "forearm_l", mirror=True, max_lod=1)
            fig.add(dome(0.022, 0.018, 10, 3, m), "bog_glow", "forearm_l", mirror=True)
        fig.add(rivets([(guard(u, v)[0] + Vector(guard(u, v)[1]).normalized() * 0.014, guard(u, v)[1]) for u in (0.10, 0.90) for v in (0.10, 0.32, 0.54)], 0.011), "brass", "forearm_l", mirror=True, max_lod=0)
    fig.add([tapered([elbow + out * 0.06 + front * z - down * 0.02, elbow + out * 0.10 + front * z * 1.4 - down * 0.10, elbow + out * 0.11 + front * z * 1.7 - down * 0.19], [0.022, 0.015, 0.002], 6) for z in (-0.10, 0.10)], "brass", "forearm_l", mirror=True)
    rim = [(elbow + down * 0.02 + out * 0.09 + front * (-0.13 + 0.026 * k), out) for k in range(11)]
    fig.add(fringe(rim, 0.30, 0.018, 3), "moss", "forearm_l", mirror=True, max_lod=1)
    fig.add(clump(elbow + out * 0.095, out + Vector((0, 0.9, 0)), 0.080, 4, 0.0), "moss", "forearm_l", mirror=True, max_lod=1)
    for side in (LEFT, RIGHT):
        bare_hand(fig, 0.35, [0.22, 0.28, 0.36, 0.46], "bark", side, 0.12, 0.15, 0.9)


def root_gown(fig):
    """Eight thick roots walk with the legs; thinner ones hang from the waist and sway like a coat."""
    hips = fig.joints["pelvis"].y
    knee, ankle = fig.joints["shin_l"].y, fig.joints["foot_l"].y

    def walking(side):
        def weights(p):
            a, b, c = 1 - smooth(hips - 0.20, hips + 0.02, p.y), 1 - smooth(knee - 0.08, knee + 0.08, p.y), 1 - smooth(ankle - 0.02, ankle + 0.07, p.y)
            return {k: v for k, v in {"pelvis": 1 - a, f"thigh_{side}": a - b, f"shin_{side}": b - c, f"foot_{side}": c}.items() if v > 0.004}
        return weights

    for name, s in SIDES:
        for path, r0, r1, flare in ((((0.10, 0.10, 0.08), (0.20, -0.12, 0.17), (0.13, -0.40, 0.17), (0.26, -0.66, 0.24), (0.24, -0.88, 0.32), (0.34, -0.94, 0.52)), 0.070, 0.022, 0.0),
                                    (((0.12, 0.10, 0.02), (0.25, -0.14, 0.08), (0.24, -0.44, 0.02), (0.40, -0.70, 0.10), (0.46, -0.90, 0.14), (0.68, -0.935, 0.22)), 0.074, 0.022, 0.0),
                                    (((0.10, 0.08, -0.04), (0.21, -0.18, -0.06), (0.30, -0.46, -0.10), (0.34, -0.74, -0.10), (0.44, -0.92, -0.16), (0.60, -0.935, -0.30)), 0.072, 0.020, 0.0),
                                    (((0.06, 0.06, -0.06), (0.10, -0.22, -0.14), (0.19, -0.50, -0.18), (0.18, -0.78, -0.26), (0.24, -0.92, -0.36), (0.30, -0.935, -0.54)), 0.068, 0.020, 0.0)):
            fig.add(gnarled([(s * x, hips + y, 0.02 + z) for x, y, z in path], r0, r1, 26, 10, 3, 0.20, 0.38, flare), "bark_pale", weights=walking(name))
        for path, r0, r1 in ((((0.13, -0.40, 0.17), (0.05, -0.62, 0.22), (0.10, -0.86, 0.30), (0.08, -0.94, 0.46)), 0.034, 0.012), (((0.24, -0.44, 0.02), (0.30, -0.66, 0.16), (0.40, -0.90, 0.30), (0.52, -0.94, 0.42)), 0.036, 0.012),
                             (((0.40, -0.70, 0.10), (0.52, -0.84, 0.02), (0.62, -0.94, -0.06)), 0.026, 0.010), (((0.19, -0.50, -0.18), (0.32, -0.72, -0.26), (0.42, -0.94, -0.42)), 0.032, 0.012)):
            fig.add(gnarled([(s * x, hips + y, 0.02 + z) for x, y, z in path], r0, r1, 14, 8, 3, 0.18), "bark", weights=walking(name), max_lod=1)
        waist = [(s * 0.02, hips + 0.10, 0.145), (s * 0.12, hips + 0.045, 0.125), (s * 0.175, hips + 0.07, 0.02), (s * 0.12, hips + 0.05, -0.09), (s * 0.02, hips + 0.08, -0.11)]
        fig.add(gnarled(waist, 0.036, 0.030, 16, 8), "bark_pale", "pelvis")
    sway = lambda p: fig.coat_weights(p, hips + 0.04)  # noqa: E731
    for path, r0, r1, material in ((((0.0, 0.10, 0.13), (-0.05, -0.14, 0.21), (0.04, -0.40, 0.21), (-0.03, -0.64, 0.27), (0.02, -0.80, 0.30)), 0.052, 0.010, "bark"), (((0.0, 0.08, -0.08), (0.05, -0.20, -0.19), (-0.04, -0.46, -0.21), (0.02, -0.78, -0.30)), 0.054, 0.010, "bark"),
                                   (((0.05, 0.08, 0.12), (0.10, -0.12, 0.22), (0.03, -0.34, 0.25), (0.07, -0.56, 0.27)), 0.026, 0.005, "bark_pale"), (((-0.05, 0.08, 0.12), (-0.11, -0.12, 0.22), (-0.03, -0.30, 0.25), (-0.09, -0.50, 0.28)), 0.026, 0.005, "bark_pale")):
        fig.add(gnarled([(x, hips + y, 0.02 + z) for x, y, z in path], r0, r1, 18, 8), material, weights=sway)
    for a0, a1, r, y, length, count, dark in ((-0.75, 0.75, 0.165, 0.02, 0.52, 18, False), (0.9, 2.2, 0.205, -0.02, 0.42, 12, True), (-2.2, -0.9, 0.205, -0.02, 0.42, 12, True), (2.4, 3.9, 0.165, 0.0, 0.62, 16, False), (-0.6, 0.6, 0.20, -0.18, 0.50, 11, True)):
        rim = [(Vector((r * math.sin(a), hips + y, 0.02 + r * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for a in (a0 + (a1 - a0) * k / (count - 1) for k in range(count))]
        fig.add(fringe(rim, length, 0.020, count), "moss_dark" if dark else "moss", weights=sway, max_lod=1)


def build():
    fig = Figure("mire_warden", body_path(), WARDEN)
    trunk(fig)
    heart(fig)
    mask(fig)
    halo(fig)
    branches(fig)
    pauldron(fig)
    arms(fig)
    root_gown(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 3, (30000, 10000, 3000))

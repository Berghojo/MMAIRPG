"""Zeitgolem (Time Golem, level 58, elite): a wide ivory giant on a narrow dark waist; a high collar around the small
helm, shield-like forearms, a broken clockwork ring turning above the shoulders."""
from chronophage_common import *  # noqa: F403
from ashcoil_common import Hull  # noqa: E402

GIANT = {"chest": (1.20, 0.98, 1.15), "spine": (1.0, 1.0, 1.0), "pelvis": (1.05, 1, 1.05), "neck": (1.1, 0.7, 1.1), "head.shift": (0, -0.035, 0.015)}
for arm, s in SIDES:
    GIANT.update({f"upperarm_{arm}.shift": (0.155 * s, 0.010, -0.01), f"upperarm_{arm}": (1.2, 0.98, 1.2), f"forearm_{arm}": (1.3, 1.10, 1.3), f"thigh_{arm}.shift": (0.060 * s, 0, 0), f"thigh_{arm}": (1.2, 0.86, 1.2),
                  f"shin_{arm}": (1.2, 0.92, 1.2)})


def torso(fig):
    chest, neck = fig.joints["chest"].y, fig.joints["neck"].y
    hull = Hull((0, 0, 0.03), ((chest - 0.02, 0.120), (chest + 0.05, 0.185), (chest + 0.14, 0.248), (chest + 0.23, 0.285), (chest + 0.30, 0.275), (chest + 0.36, 0.190)), 0.78, 28)
    hull.body(fig, FRAME, "chest")
    for s in (1, -1):
        def breast(u, v, s=s):
            a = s * (0.03 + 1.42 * u)
            y = chest + 0.345 - 0.040 * u - (0.300 - 0.13 * u ** 1.5) * v
            return hull.at(a, y, 0.018 + 0.020 * math.sin(math.pi * v) * (1 - 0.5 * u) + 0.030 * max(0.0, 1 - abs(v - 0.42) / 0.42) * u)[0]

        def flank(u, v, s=s):
            a = s * (0.55 + 1.10 * u)
            return hull.at(a, chest + 0.165 - 0.045 * (1 - u) - 0.115 * v, 0.012)[0]

        def rear(u, v, s=s):
            a = math.pi - s * (0.02 + 1.45 * u)
            return hull.at(a, chest + 0.345 - 0.03 * u - (0.29 - 0.10 * u) * v, 0.018 + 0.016 * math.sin(math.pi * v))[0]

        middle = Vector((0, chest + 0.18, 0.03))
        plate_on(fig, solved(breast, middle), "chest", nu=12, nv=8, thick=0.018, rim=0.0115)
        plate_on(fig, solved(flank, middle), "chest", nu=10, nv=4, thick=0.014, rim=0.0090)
        plate_on(fig, solved(rear, middle), "chest", nu=12, nv=7, thick=0.016, rim=0.0105)
        face = solved(breast, middle)
        inlay(fig, face, "chest", thick=0.018, inset=(0.07, 0.08), radius=0.0034, pins=7)
        inlay(fig, solved(rear, middle), "chest", thick=0.016, inset=(0.07, 0.08), radius=0.0034, pins=7)
        seam(fig, face, [(0.96, 0.30), (0.62, 0.40), (0.42, 0.72)], 0.0070, GILT, "chest", lift=0.012)
        sign = lambda x, y, f=face: Vector(f(0.66 + 0.10 * x, 0.20 - 0.055 * y)[0]) + Vector(f(0.66 + 0.10 * x, 0.20 - 0.055 * y)[1]) * 0.018
        rune(fig, sign, HAND_SIGN, "chest")
    p, n = hull.at(0.0, chest + 0.175, 0.044)
    star_mount(fig, p, n + Vector((0, 0.02, 0)), (0.100, 0.152), "chest")

    p, n = hull.at(math.pi, chest + 0.190, 0.072)
    dial(fig, on(p, n), 0.118, "chest")

    for k, (wide, deep, low, high, lean) in enumerate(((0.205, 0.165, -0.050, 0.070, 0.045), (0.160, 0.130, 0.010, 0.050, 0.020))):
        def collar(u, v, wide=wide, deep=deep, low=low, high=high, lean=lean):
            a = 0.42 + (TURN - 0.84) * u
            back = 0.5 - 0.5 * math.cos(a)
            r = 1 + lean * v / 0.1
            return Vector((wide * r * math.sin(a), neck + low + (high - low) * v * (0.45 + 0.85 * back), 0.015 + deep * r * math.cos(a)))
        plate_on(fig, solved(collar, (0, neck - 0.02, 0.015)), "chest", IVORY if k == 0 else FRAME, nu=26, nv=4, thick=0.016, rim=0.0105 if k == 0 else 0.007, max_lod=2 if k == 0 else 1)
    lattice_waist(fig, 0.110, 0.088)


def broken_ring(fig):
    head = plated.face_centre(fig)
    c = head + Vector((0, 0.215, -0.02))
    fig.joint("orbit_y_chest_1", "chest", c)
    m = Matrix.Translation(c) @ Matrix.Rotation(math.pi / 2 + 0.10, 4, "X")
    for a0 in (0.25, 0.25 + math.pi):
        crescent(fig, m, 0.400, a0, a0 + 2.45, 0.044, "orbit_y_chest_1", 0.024, tip=0.120, tail=0.080, bands=(0.2, 0.42, 0.64, 0.86), steps=20)
    fig.joint("float_chest_1", "chest", c + Vector((0, 0.02, 0)))
    crystal(fig, Matrix.Translation(c + Vector((0, 0.055, 0))), (0.026, 0.066, 0.026), "float_chest_1", max_lod=2)


def arms(fig):
    framed_limbs(fig, 1.45, legs=False)
    at = Vector(fig.joints["upperarm_l"])
    for k in range(2):
        def cap(u, v, k=k):
            s = 2 * u - 1
            a = 0.15 + (1.75 - 0.25 * k) * v
            r = 0.165 - 0.018 * k
            out = Vector((math.sin(a), math.cos(a), 0)) * r * (1 + 0.16 * (1 - abs(s)) * v)
            return at + Vector((-0.040 + 0.012 * k, -0.010 - 0.050 * k, 0)) + out + Vector((0, 0.060 * (1 - v) ** 2 * (1 - abs(s)) - 0.045 * abs(s) ** 2, s * (0.150 - 0.045 * v)))
        s = solved(cap, at + Vector((-0.05, -0.06, 0)))
        bone = "shoulder_l" if k == 0 else "upperarm_l"
        plate_on(fig, s, bone, nu=12, nv=9, thick=0.020, rim=0.0120, mirror=True)
        inlay(fig, s, bone, mirror=True, thick=0.020, inset=(0.06, 0.07), radius=0.0034, pins=8)
        if k == 0:
            seam(fig, s, [(0.5, 0.0), (0.5, 1.0)], 0.0085, GILT, bone, mirror=True, lift=0.018)
            for d in (-1, 1):
                rune(fig, lambda x, y, d=d, s=s: Vector(s(0.5 + d * 0.27 + 0.10 * x, 0.42 - 0.09 * y)[0]) + Vector(s(0.5 + d * 0.27 + 0.10 * x, 0.42 - 0.09 * y)[1]) * 0.020, HAND_SIGN, bone, radius=0.0060, mirror=True)
    blade_plate(fig, "forearm_l", "hand_l", -0.26, 0.95, 1.45, 0.118, 0.088, (0.05, 0.60, 0.95, 1.0, 0.86), flare=0.055, bend=0.030, ridge=0.030, trim=0.0125, thick=0.020, sign=True)
    for angle in (0.30, 2.60):
        blade_plate(fig, "forearm_l", "hand_l", 0.02, 1.00, angle, 0.086, 0.078, (0.30, 0.9, 1.0, 0.92), bend=0.018, ridge=0.020, trim=0.0105, thick=0.018)
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add([mk.ring(0.106, 0.060, 0.86 * length, 0.95 * length, 16, m), mk.ring(0.092, 0.060, 0.30 * length, 0.36 * length, 16, m)], GILT, "forearm_l", mirror=True)
    iron_hand(fig, 1.95, 3, 0.36, spread=0.35)
    elbow, wrist = Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"])
    for z in (-0.050, 0.050):
        ram(fig, elbow + Vector((-0.050, 0.030, z)), elbow.lerp(wrist, 0.80) + Vector((-0.062, 0, z)), 0.015, "forearm_l")


def hips_and_legs(fig):
    hips = fig.joints["pelvis"]
    rows = [[Vector((p.x, hips.y + y, 0.015 + (p.y - hips.y - y))) for p in oval((0, hips.y + y, 0.015), w, d, d, 16, 0.9)] for y, w, d in ((0.08, 0.130, 0.100), (0.02, 0.190, 0.135), (-0.06, 0.170, 0.125), (-0.13, 0.070, 0.070))]
    fig.add(loft(rows), FRAME, "pelvis")

    def girdle(u, v):
        s = 2 * u - 1
        a = s * 1.95
        y = hips.y + 0.115 - 0.085 * v - 0.090 * (1 - abs(s)) ** 1.6 * (0.3 + v) + 0.030 * abs(s)
        return Vector((0.212 * math.sin(a), y, 0.015 + (0.158 + 0.034 * (1 - abs(s)) ** 2) * math.cos(a)))

    plate_on(fig, solved(girdle, hips), "pelvis", nu=22, nv=4, thick=0.018, rim=0.0110)

    def hanging(p):
        k = smooth(hips.y - 0.02, hips.y - 0.20, p.y)
        return {"pelvis": 1 - k, "coat_front" if p.z > 0 else "coat_back": k}

    petal(fig, [(0, hips.y + 0.02, 0.212), (0, hips.y - 0.16, 0.232), (0, hips.y - 0.38, 0.238), (0, hips.y - 0.56, 0.236)], (0.050, 0.060, 0.062, 0.060, 0.004), (0, 0, 1), weights=hanging, rim=0.0090, thick=0.014, sign=CLOCK_SIGN, sign_at=0.55, sign_size=0.45, mirror=False)
    petal(fig, [(0, hips.y + 0.04, -0.155), (0, hips.y - 0.16, -0.185), (0, hips.y - 0.44, -0.200)], (0.075, 0.090, 0.075, 0.004), (0, 0, -1), weights=hanging, rim=0.0090, thick=0.014, mirror=False)
    limb(fig, "thigh_l", "shin_l", [(0, 0.02), (0.080, 0.05), (0.078, 0.40), (0.058, 0.94), (0, 0.98)], FRAME, 14)
    limb(fig, "shin_l", "foot_l", [(0, 0.02), (0.058, 0.04), (0.062, 0.30), (0.052, 0.95), (0, 1.0)], FRAME, 14)
    ball(fig, "shin_l", 0.072, FRAME)
    knee, ankle = Vector(fig.joints["shin_l"]), Vector(fig.joints["foot_l"])
    for x in (-0.048, 0.048):
        ram(fig, knee + Vector((x, 0.010, -0.075)), knee.lerp(ankle, 0.75) + Vector((x, 0, -0.095)), 0.016, "shin_l")
    fig.add([mk.ring(0.078, 0.050, z - 0.010, z + 0.010, 20, mk.frame(knee, (1, 0, 0))) for z in (-0.066, 0.066)], GILT, "shin_l", mirror=True, max_lod=1)
    blade_plate(fig, "thigh_l", "shin_l", -0.06, 0.62, 1.30, 0.100, 0.118, (0.70, 1.0, 0.78, 0.04), flare=0.050, ridge=0.022, trim=0.0105, thick=0.017, sign=True)
    for angle, half in ((0.05, 0.080), (1.45, 0.066), (math.pi, 0.074)):
        blade_plate(fig, "thigh_l", "shin_l", 0.20, 0.90, angle, half, 0.086, (0.72, 1.0, 0.92, 0.55), ridge=0.018, trim=0.0095, thick=0.016, max_lod=2 if angle < 3 else 1)
    for angle, half, lift in ((0.05, 0.112, 0.094), (1.75, 0.094, 0.090), (math.pi + 0.05, 0.100, 0.088), (-1.60, 0.080, 0.086)):
        blade_plate(fig, "shin_l", "foot_l", -0.10 if angle == 0.05 else 0.08, 0.98, angle, half, lift, (0.12, 0.72, 0.84, 0.95, 1.0) if angle == 0.05 else (0.5, 0.8, 0.95, 1.0), flare=-0.045, bend=0.012, ridge=0.024, trim=0.0110, thick=0.018)
    foot = fig.joints["foot_l"]
    for k, (turn, long) in enumerate(((-0.34, 0.215), (0.02, 0.245), (0.40, 0.215))):
        m = Matrix.Translation((foot.x, 0, foot.z - 0.015)) @ Matrix.Rotation(turn, 4, "Y")
        side = [(0.0, 0.0), (long, 0.0), (long + 0.012, 0.030), (long - 0.050, 0.078), (0.075, 0.118), (0.0, 0.120)]
        fig.add(mk.slab(side, 0.040, 0.010, 1, m), IVORY, "foot_l", mirror=True)
        fig.add(mk.sweep(0.0070, [m @ Vector((x, y + 0.002, z)) for x, y, z in ((-0.036, 0.074, long - 0.052), (0.036, 0.074, long - 0.052), (0.036, 0.004, long + 0.004), (-0.036, 0.004, long + 0.004))], 5, closed=True), GILT, "foot_l", mirror=True, max_lod=1)
    m = Matrix.Translation((foot.x, 0, foot.z - 0.02)) @ Matrix.Rotation(math.pi, 4, "Y")
    fig.add(mk.slab([(0.0, 0.0), (0.090, 0.0), (0.095, 0.03), (0.060, 0.10), (0.0, 0.115)], 0.050, 0.010, 1, m), IVORY, "foot_l", mirror=True)


def build():
    fig = Relic("time_golem", body_path(), GIANT)
    torso(fig)
    relic_helm(fig, 0.94, 0.060, 0.045, gem=(0.024, 0.085))
    broken_ring(fig)
    arms(fig)
    hips_and_legs(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 2, (25000, 8800, 2500))

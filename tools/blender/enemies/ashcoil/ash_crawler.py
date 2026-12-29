"""Aschenkriecher (Ash Crawler, level 22, common): a walking boiler on four jointed legs. Low rounded barrel with a red
enamel saddle, an arched furnace mouth in front, a tall chimney and a small intake horn behind."""
from ashcoil_common import *  # noqa: F403

BODY = "pelvis"
AXLE = 0.62
LEGS = {"fl": (1, 1), "bl": (1, -1)}
HIP, KNEE, FOOT = Vector((0.20, 0.50, 0.20)), Vector((0.52, 0.60, 0.40)), Vector((0.66, 0.05, 0.50))


def barrel(fig):
    m = Matrix.Translation((0, AXLE, 0))
    profile = [(-0.40, 0.10), (-0.375, 0.185), (-0.30, 0.238), (-0.10, 0.262), (0.12, 0.262), (0.22, 0.246)]
    fig.add(mk.lathe([(0, -0.41)] + [(r, z) for z, r in profile] + [(0, 0.24)], 28, m), "gunmetal", BODY)
    for z, r in ((-0.29, 0.250), (-0.085, 0.272), (0.115, 0.272)):
        fig.add(mk.ring(r + 0.008, r - 0.03, z - 0.019, z + 0.019, 28, m), "bronze", BODY)
        studs(fig, m, r + 0.008, z, 16, 0.009, BODY, "gunmetal")

    def saddle(a0, a1, z0, z1, lift):
        def surface(u, v):
            a, z = a0 + (a1 - a0) * u, z0 + (z1 - z0) * v
            r = 0.262 + lift - max(0.0, -0.10 - z) * 0.12
            return Vector((r * math.sin(a), AXLE + r * math.cos(a), z)), Vector((math.sin(a), math.cos(a), 0))
        return surface

    for a0, a1, z0, z1 in ((-1.15, -0.30, -0.265, -0.108), (0.30, 1.15, -0.265, -0.108), (-1.25, -0.34, -0.060, 0.092), (0.34, 1.25, -0.060, 0.092)):
        lame(fig, saddle(a0, a1, z0, z1, 0.004), "enamel_red" if z1 < 0 else "gunmetal", BODY, "bronze", 0.012, 8, 4, True)
    lame(fig, saddle(-0.27, 0.27, -0.060, 0.092, 0.008), "enamel_red", BODY, "bronze", 0.014, 6, 4, True)
    fig.add(mk.box((0, AXLE - 0.245, -0.03), (0.150, 0.060, 0.240), 0.022, 2), "gunmetal", BODY)
    fig.add([mk.box((0, AXLE - 0.245, z), (0.160, 0.066, 0.017), 0.005, 1) for z in (-0.19, 0.12)], "bronze", BODY, max_lod=1)
    fig.add([mk.lathe([(0, 0), (0.035, 0), (0.045, 0.02), (0.030, 0.05), (0, 0.06)], 10, mk.frame((s * 0.262, AXLE + 0.02, -0.19), (s, 0, 0))) for s in (1, -1)], "bronze", BODY, max_lod=1)


def snout(fig):
    m = Matrix.Translation((0, AXLE, 0.20))
    half, low, spring = 0.232, -0.215, 0.045
    arch = [(half * math.cos(math.pi * k / 14), spring + half * 0.95 * math.sin(math.pi * k / 14)) for k in range(15)]
    outline = [(half, low)] + arch + [(-half, low)]
    rows = [[m @ Vector((x * s, y * s, z)) for x, y in outline] for z, s in ((0.0, 1.10), (0.035, 1.16), (0.13, 1.14), (0.155, 1.06), (0.150, 0.98))]
    fig.add(loft(rows), "gunmetal", BODY)
    fig.add(mk.sweep(0.018, [m @ Vector((x * 1.13, y * 1.13, 0.135)) for x, y in outline], 7, closed=True), "bronze", BODY)
    arched_furnace(fig, Matrix.Translation((0, AXLE, 0.355)), 0.165, -0.165, 0.030, BODY, 5, 0.055)
    normal = Vector((0, 0, 1))
    fig.add(rivets([(m @ Vector((x * 1.03, y * 1.03, 0.158)), normal) for x, y in outline[::2]], 0.012), "bronze", BODY, max_lod=0)
    fig.add(mk.box((0, AXLE - 0.272, 0.300), (0.175, 0.026, 0.070), 0.012, 1), "iron_pale", BODY)


def stack(fig):
    chimney(fig, (0.055, AXLE + 0.22, -0.20), (0.03, 1, -0.06), 0.46, 0.062, "chest", False, 3, 1.55)
    pipe = curve([(-0.12, AXLE + 0.10, -0.33), (-0.15, AXLE + 0.12, -0.44), (-0.17, AXLE + 0.24, -0.47), (-0.17, AXLE + 0.33, -0.46)], 10)
    fig.add(tapered(pipe, [0.034, 0.033, 0.032, 0.031, 0.030, 0.029, 0.028, 0.028, 0.028, 0.028], 10), "bronze", "chest")
    fig.add(mk.lathe([(0, -0.03), (0.030, -0.02), (0.040, 0.0), (0.105, 0.045), (0.112, 0.062), (0.085, 0.082), (0.030, 0.095), (0, 0.10)], 16, mk.frame((-0.17, AXLE + 0.33, -0.46), (0, 1, 0.05))), "bronze", "chest")
    valve(fig, (0.268, AXLE + 0.06, -0.33), (0.9, 0.15, -0.4), 0.060, BODY)


def legs(fig):
    for name, (sx, sz) in LEGS.items():
        flip = Vector((sx, 1, sz))
        hip, knee, foot = (Vector((p.x * flip.x, p.y, p.z * flip.z - 0.02)) for p in (HIP, KNEE, FOOT))
        for side, s in (("l", 1), ("r", -1)):
            row = name[0]
            points = [Vector((p.x * s, p.y, p.z)) for p in (hip, knee, foot)]
            bones = [f"leg_{row}{side}_{k}" for k in range(1, 4)]
            for bone, parent, at in zip(bones, (BODY, bones[0], bones[1]), points):
                fig.joint(bone, parent, at)
            leg(fig, points, bones, s)


def leg(fig, points, bones, s):
    hip, knee, foot = points
    out = Vector((knee.x - hip.x, 0, knee.z - hip.z)).normalized()
    axle = Vector((out.z, 0, -out.x))
    fig.add(ellipsoid(hip, (0.072,) * 3, 12, 8), "iron_pale", bones[0])
    fig.add(mk.tube(0.050, -0.088, 0.088, 12, 0.008, mk.frame(hip, axle)), "bronze", bones[0], max_lod=1)
    thigh = mk.frame(hip, knee - hip)
    length = (knee - hip).length
    fig.add(mk.lathe([(0, 0.03), (0.036, 0.03), (0.044, length * 0.35), (0.036, length * 0.80), (0, length * 0.85)], 10, thigh), "gunmetal", bones[0])
    up = thigh.to_3x3().inverted() @ Vector((0, 1, 0))
    top = math.atan2(up.y, up.x)
    fig.add(mk.box((0.040, 0, length * 0.55), (0.018, 0.050, length * 0.28), 0.008, 1, thigh @ Matrix.Rotation(top, 4, "Z")), "bronze", bones[0])
    fig.add(mk.box((0.054, 0, length * 0.55), (0.010, 0.034, length * 0.21), 0.004, 1, thigh @ Matrix.Rotation(top, 4, "Z")), "gunmetal", bones[0], max_lod=1)
    joint = mk.frame(knee, axle)
    fig.add(mk.tube(0.068, -0.050, 0.050, 16, 0.010, joint), "gunmetal", bones[1])
    fig.add([mk.ring(0.074, 0.050, e - 0.007, e + 0.007, 16, joint) for e in (-0.052, 0.052)], "bronze", bones[1])
    fig.add([mk.tube(0.024, min(e, e * 1.3), max(e, e * 1.3), 10, 0.003, joint) for e in (-0.052, 0.052)], "bronze", bones[1], max_lod=1)
    shin = mk.frame(knee, foot - knee)
    length = (foot - knee).length
    outward = shin.to_3x3().inverted() @ out
    turn = shin @ Matrix.Rotation(math.atan2(outward.y, outward.x), 4, "Z")
    fig.add(mk.lathe([(0, 0.04), (0.034, 0.04), (0.040, length * 0.30), (0.032, length * 0.75), (0.030, length * 0.93), (0, length * 0.95)], 10, shin), "gunmetal", bones[1])
    fig.add(mk.box((0.030, 0, length * 0.36), (0.026, 0.052, length * 0.21), 0.010, 1, turn), "gunmetal", bones[1])
    fig.add([mk.box((0.031, 0, length * t), (0.032, 0.058, 0.014), 0.005, 1, turn) for t in (0.16, 0.56)], "bronze", bones[1], max_lod=1)
    fig.add([mk.box((0.026, 0, length * 0.72), (0.020, 0.038, length * 0.10), 0.007, 1, turn)], "bronze", bones[1])
    ram(fig, thigh, up, (knee - hip).length, bones[0])
    hose = curve([knee + axle * 0.040 + Vector((0, 0.050, 0)), knee + out * 0.095 + axle * 0.045, knee.lerp(foot, 0.30) + out * 0.085 + axle * 0.035, knee.lerp(foot, 0.55) + out * 0.040 + axle * 0.020], 9)
    fig.add(tapered(hose, [0.0105] * 9, 9), "leather_dark", bones[1], max_lod=1)
    fig.add([mk.ring(0.016, 0.008, -0.008, 0.008, 12, mk.frame(hose[k], hose[min(k + 1, 8)] - hose[max(k - 1, 0)])) for k in (0, 4, 8)], "bronze", bones[1], max_lod=1)
    fig.add(rivets([(turn @ Vector((0.057, x, length * t)), turn.to_3x3() @ Vector((1, 0, 0))) for x in (-0.038, 0.038) for t in (0.22, 0.36, 0.50)], 0.0075), "bronze", bones[1], max_lod=0)
    fig.add([mk.box((0.058, 0, length * t), (0.004, 0.026, 0.006), 0.002, 1, turn) for t in (0.29, 0.34, 0.39, 0.44)], "iron_pale", bones[1], max_lod=0)
    m = Matrix.Translation((foot.x, 0, foot.z)) @ Matrix.Rotation(math.atan2(out.x, out.z), 4, "Y")
    fig.add(loft([[m @ Vector((x * w, y, z * w)) for x, z in ((0.05, 0.05), (-0.05, 0.05), (-0.05, -0.05), (0.05, -0.05))] for y, w in ((0.0, 1.10), (0.018, 1.18), (0.075, 0.86), (0.115, 0.72))]), "iron_pale", bones[2])
    fig.add(loft([[m @ Vector((x * w, y, z * w)) for x, z in ((0.05, 0.05), (-0.05, 0.05), (-0.05, -0.05), (0.05, -0.05))] for y, w in ((0.098, 0.92), (0.128, 0.92))]), "bronze", bones[2], max_lod=1)


def ram(fig, thigh, up, length, bone):
    """The piston on top of the thigh that lifts the knee."""
    side = Vector((up.x, up.y, 0)).normalized() * 0.078
    m = thigh @ Matrix.Translation(side)
    fig.add(mk.lathe([(0, length * 0.10), (0.016, length * 0.10), (0.020, length * 0.14), (0.020, length * 0.52), (0.024, length * 0.53), (0.024, length * 0.58), (0.012, length * 0.59), (0, length * 0.59)], 14, m), "bronze", bone, max_lod=1)
    fig.add(mk.tube(0.0095, length * 0.56, length * 0.92, 12, 0.001, m), "iron_pale", bone, max_lod=1)
    for t in (0.12, 0.90):
        fig.add(tapered([thigh @ Vector((0, 0, length * t)), m @ Vector((0, 0, length * t))], [0.017, 0.013], 10), "gunmetal", bone, max_lod=1)


def fittings(fig):
    """What a boiler needs: a gauge, a water glass, a feed pipe with flanges, a maker's plate and a rake on its hooks."""
    gauge = mk.frame((-0.150, AXLE + 0.235, 0.035), (-0.5, 1, 0.75))
    fig.add(mk.lathe([(0, -0.03), (0.014, -0.03), (0.014, 0.0), (0.040, 0.004), (0.043, 0.020), (0.036, 0.024), (0.034, 0.016), (0, 0.016)], 20, gauge), "bronze", BODY, max_lod=1)
    fig.add(mk.tube(0.033, 0.014, 0.018, 20, 0, gauge), "sail_white", BODY, max_lod=1)
    fig.add(tapered([gauge @ Vector((-0.006, -0.004, 0.020)), gauge @ Vector((0.024, 0.014, 0.020))], [0.0025, 0.0010], 6), "gunmetal", BODY, max_lod=0)
    for s in (1, -1):
        pipe = curve([(s * 0.268, AXLE - 0.05, -0.30), (s * 0.292, AXLE - 0.06, -0.20), (s * 0.292, AXLE - 0.065, 0.02), (s * 0.285, AXLE - 0.06, 0.14), (s * 0.240, AXLE - 0.05, 0.20)], 13)
        fig.add(tapered(pipe, [0.015] * 13, 12), "bronze", BODY, max_lod=1)
        fig.add([mk.ring(0.024, 0.012, -0.007, 0.007, 14, mk.frame(pipe[k], pipe[k + 1] - pipe[k - 1])) for k in (2, 6, 10)], "gunmetal", BODY, max_lod=1)
    glass = Vector((0.262, AXLE + 0.075, 0.150))
    fig.add([mk.tube(0.013, z - 0.010, z + 0.010, 12, 0.002, mk.frame(glass, (0.25, 1, 0))) for z in (-0.045, 0.045)], "bronze", BODY, max_lod=1)
    fig.add(mk.tube(0.0075, -0.040, 0.040, 12, 0, mk.frame(glass, (0.25, 1, 0))), "furnace", BODY, max_lod=1)
    door = Matrix.Translation((0.02, AXLE - 0.045, -0.404)) @ Matrix.Rotation(math.pi, 4, "Y")
    fig.add([mk.tube(0.092, -0.02, 0.010, 28, 0.004, door), mk.box((-0.098, 0, 0.004), (0.014, 0.034, 0.010), 0.003, 1, door)], "iron_pale", BODY)
    fig.add(mk.ring(0.104, 0.086, -0.02, 0.018, 28, door), "bronze", BODY)
    studs(fig, door, 0.095, 0.018, 12, 0.007, BODY, "gunmetal")
    fig.add(valve_wheel(0.045, door @ Matrix.Translation((0, 0, 0.034)), 5, 0.0055), "bronze_red", BODY, max_lod=1)
    fig.add(mk.tube(0.009, 0.0, 0.036, 10, 0.001, door), "gunmetal", BODY, max_lod=1)
    rake = [Vector((-0.292, AXLE + 0.055, z)) for z in (-0.34, 0.17)]
    fig.add(tapered(rake, [0.0085, 0.0085], 10), "spar", BODY, max_lod=1)
    fig.add(mk.box((-0.292, AXLE + 0.030, -0.35), (0.006, 0.045, 0.010), 0.003, 1), "iron_pale", BODY, max_lod=1)
    fig.add([mk.box((-0.278, AXLE + 0.045, z), (0.018, 0.006, 0.008), 0.002, 1) for z in (-0.24, 0.08)], "bronze", BODY, max_lod=1)


def build():
    fig = Figure("ash_crawler", body_path())
    lower = fig.joints["pelvis"].y - AXLE
    for joint in fig.joints.values():
        joint.y = max(joint.y - lower, 0.05)
    barrel(fig)
    snout(fig)
    stack(fig)
    fittings(fig)
    legs(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 0, (13000, 4800, 1500))

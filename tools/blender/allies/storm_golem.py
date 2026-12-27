"""Donnergolem of the Schuetze (Luftschlag, Technologie): a storm engine on legs. A chest like a wedge rides on a bare
copper winding; a turbine spins in the open storm core, two Tesla towers stand on the back, one great lens looks out of a
pilot's helmet, a six-chambered drum sits on the right forearm and a ram on the left."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "enemies", "ashcoil"))
sys.path.insert(0, os.path.join(HERE, "..", "enemies"))
import enemy_kit  # noqa: E402
from ashcoil_common import *  # noqa: E402,F403

ENAMEL, TRIM, STEEL, DARK, WIRE, GLOW = "enamel_petrol", "gilt", "iron_pale", "gunmetal", "copper_wire", "storm_glow"
SHAPE = {"chest": (1, 0.80, 1), "neck": (1, 0.62, 1), "neck.shift": (0, 0.265, 0.0)}
for arm, s in SIDES:
    SHAPE.update({f"thigh_{arm}": (1, 0.74, 1), f"shin_{arm}": (1, 0.80, 1), f"thigh_{arm}.shift": (0.075 * s, -0.02, 0), f"upperarm_{arm}": (1, 0.92, 1),
                  f"forearm_{arm}": (1, 1.06, 1), f"upperarm_{arm}.shift": (0.265 * s, 0.045, -0.02)})
TOWER = Vector((0.235, 0.62, -0.235))


def ring_path(m, radius, z=0.0, count=24):
    return [m @ Vector((radius * math.cos(TURN * k / count), radius * math.sin(TURN * k / count), z)) for k in range(count)]


def torus(m, radius, thick, z=0.0, count=24, sides=8):
    return mk.sweep(thick, ring_path(m, radius, z, count), sides, closed=True)


def waist(fig, hips):
    core = mk.frame((0, hips - 0.02, 0.01), (0, 1, 0))
    fig.add(mk.tube(0.118, 0.0, 0.30, 20, 0, core), GLOW, "spine")
    for k in range(8):
        fig.add(torus(core, 0.146 + 0.0045 * k, 0.0135, 0.055 + 0.028 * k, 24, 7), WIRE, "spine", max_lod=2 if k % 2 == 0 else 1)
    posts = [mk.box((0.172 * math.cos(a), 0.172 * math.sin(a), 0.15), (0.016, 0.024, 0.135), 0.006, 1, core) for a in (0.62, math.pi - 0.62, math.pi + 0.62, -0.62)]
    fig.add(posts, DARK, "spine", max_lod=1)
    rows = [[Vector((w * math.sin(a), hips + y, 0.01 + d * math.cos(a))) for a in (TURN * k / 20 for k in range(20))] for y, w, d in ((0.045, 0.215, 0.175), (0.0, 0.245, 0.195), (-0.07, 0.205, 0.170), (-0.15, 0.085, 0.095))]
    fig.add(loft(rows), DARK, "pelvis")
    belt = [Vector((0.250 * math.sin(a), hips + 0.005, 0.01 + 0.200 * math.cos(a))) for a in (TURN * k / 28 for k in range(28))]
    fig.add(mk.sweep(0.022, belt, 8, closed=True), TRIM, "pelvis")
    m = on((0, hips - 0.005, 0.215), (0, 0, 1))
    fig.add(gear(0.072, 10, 0.012, m, 0.55, 0.20), TRIM, "pelvis")
    fig.add(mk.tube(0.042, -0.01, 0.016, 14, 0.003, m), GLOW, "pelvis")
    for a in (0.0, math.pi):
        turn = Matrix.Rotation(a, 4, "Y")
        plate_rows = [[turn @ Vector((x * w, hips + y, z)) for x in (-1, -0.4, 0.4, 1)] + [turn @ Vector((x * w, hips + y, z - 0.022)) for x in (1, 0.4, -0.4, -1)] for y, w, z in ((-0.045, 0.098, 0.208), (-0.15, 0.090, 0.222), (-0.25, 0.028, 0.205))]
        fig.add(loft(plate_rows), ENAMEL, "pelvis")
        edge = [turn @ Vector((x, hips + y, z)) for x, y, z in ((0.098, -0.045, 0.210), (0.090, -0.15, 0.224), (0.028, -0.25, 0.207), (-0.028, -0.25, 0.207), (-0.090, -0.15, 0.224), (-0.098, -0.045, 0.210))]
        fig.add(mk.sweep(0.0085, edge, 6), TRIM, "pelvis", max_lod=1)


def chest(fig, hips):
    hull = Hull((0, 0, 0.0), ((hips + 0.24, 0.165), (hips + 0.28, 0.215), (hips + 0.36, 0.300), (hips + 0.46, 0.378), (hips + 0.56, 0.410), (hips + 0.64, 0.392), (hips + 0.70, 0.320), (hips + 0.74, 0.200)), 0.78, 32)
    hull.body(fig, DARK, "chest")
    for s in (1, -1):
        hull.patch(fig, 0.62 * s, 1.62 * s, hips + 0.475, hips + 0.675, ENAMEL, "chest", 0.010, 0.022, TRIM)
        hull.patch(fig, 0.72 * s, 1.52 * s, hips + 0.300, hips + 0.455, ENAMEL, "chest", 0.006, 0.018, TRIM)
        hull.patch(fig, 1.72 * s, 2.55 * s, hips + 0.34, hips + 0.66, ENAMEL, "chest", 0.006, 0.018, TRIM)
        for k in range(3):
            p, n = hull.at(s * (0.90 + 0.22 * k), hips + 0.345 + 0.018 * k, 0.026)
            fig.add(mk.box((0, 0, 0), (0.011, 0.040, 0.008), 0.004, 1, on(p, n)), GLOW, "chest", max_lod=1)
    hull.hoop(fig, hips + 0.262, 0.018, TRIM, "chest", 14, DARK)
    storm_core(fig, hull, hips)
    collar = mk.frame((0, hips + 0.725, 0.015), (0, 1, 0.10))
    fig.add(mk.lathe([(0, 0), (0.215, 0.0), (0.232, 0.018), (0.212, 0.075), (0.192, 0.082), (0.180, 0.030), (0, 0.020)], 24, collar), ENAMEL, "chest")
    fig.add(torus(collar, 0.203, 0.011, 0.080, 24, 6), TRIM, "chest")
    studs(fig, collar, 0.226, 0.030, 14, 0.010, "chest", TRIM)
    return hull


def storm_core(fig, hull, hips):
    p, _ = hull.at(0.0, hips + 0.50)
    m = on(p + Vector((0, 0, 0.040)), (0, 0.04, 1))
    fig.add(mk.ring(0.205, 0.140, -0.16, 0.050, 32, m), DARK, "chest")
    fig.add([mk.ring(0.176, 0.136, 0.030, 0.072, 32, m), torus(m, 0.198, 0.012, 0.050, 32, 6)], TRIM, "chest")
    fig.add(mk.tube(0.142, -0.12, 0.004, 28, 0, m), GLOW, "chest")
    for k in range(8):
        a = TURN * (k + 0.5) / 8
        fig.add(mk.box((0.188 * math.cos(a), 0.188 * math.sin(a), 0.052), (0.020, 0.013, 0.014), 0.004, 1, m), DARK, "chest", max_lod=0)
    for a in (math.pi / 4, 3 * math.pi / 4, 5 * math.pi / 4, 7 * math.pi / 4):
        axis = Vector((math.cos(a), math.sin(a), 0))
        path = [m @ (axis * r + Vector((0, 0, z))) for r, z in ((0.222, 0.010), (0.208, 0.076), (0.160, 0.100), (0.112, 0.088))]
        fig.add(tapered(curve(path, 8), [0.021, 0.021, 0.020, 0.018, 0.016, 0.014, 0.011, 0.006], 7), TRIM, "chest")
    bone = "orbit_z_chest_1"
    fig.joint(bone, "chest", m @ Vector((0, 0, 0.022)))
    fig.add([mk.box((0.074, 0, 0.022), (0.052, 0.017, 0.0045), 0.002, 1, m @ Matrix.Rotation(TURN * k / 6, 4, "Z") @ Matrix.Rotation(0.5, 4, "X")) for k in range(6)], STEEL, bone, max_lod=1)
    fig.add(mk.lathe([(0, 0.0), (0.036, 0.0), (0.034, 0.030), (0.018, 0.050), (0, 0.056)], 14, m), TRIM, bone)


def head(fig):
    neck, c = Vector(fig.joints["neck"]), Vector(fig.joints["head"]) + Vector((0, 0.055, 0.030))
    fig.add(mk.tube(0.078, -0.16, 0.08, 14, 0, mk.frame(neck + Vector((0, 0.02, 0)), (0, 1, 0.1))), WIRE, "neck")
    up = mk.frame(c, (0, 1, 0))
    fig.add(mk.lathe([(0, -0.092), (0.092, -0.088), (0.128, -0.050), (0.136, 0.0), (0.126, 0.050), (0.096, 0.095), (0.050, 0.122), (0, 0.130)], 24, up), ENAMEL, "head")
    fig.add(torus(up, 0.136, 0.011, -0.010, 24, 6), TRIM, "head", max_lod=1)
    ridge = [c + Vector((0, 0.137 * math.sin(a), 0.143 * math.cos(a))) for a in (0.55 + 2.3 * k / 9 for k in range(10))]
    fig.add(tapered(ridge, [0.008, 0.015, 0.019, 0.022, 0.023, 0.023, 0.021, 0.018, 0.014, 0.008], 7), TRIM, "head")
    eye = on(c + Vector((0.022, 0.006, 0.112)), (0.10, 0.02, 1))
    fig.add(mk.lathe([(0, 0), (0.084, 0.0), (0.086, 0.028), (0.076, 0.048), (0.062, 0.050), (0.060, 0.030), (0, 0.028)], 24, eye), TRIM, "head")
    fig.add(mk.lathe([(0, 0.02), (0.061, 0.026), (0.052, 0.045), (0.030, 0.057), (0, 0.061)], 20, eye), GLOW, "head")
    fig.add([mk.box((0.071 * math.cos(a), 0.071 * math.sin(a), 0.050), (0.006, 0.006, 0.006), 0.002, 1, eye) for a in (TURN * k / 8 for k in range(8))], DARK, "head", max_lod=0)
    small = on(c + Vector((-0.082, 0.022, 0.088)), (-0.55, 0.05, 1))
    fig.add(mk.ring(0.036, 0.022, 0.0, 0.034, 16, small), TRIM, "head", max_lod=1)
    fig.add(mk.lathe([(0, 0.0), (0.024, 0.010), (0.014, 0.026), (0, 0.030)], 12, small), GLOW, "head", max_lod=1)
    jaw = [oval(c + Vector((0, y, z)), w, h, h, 14, 0.7, math.pi / 2) for y, z, w, h in ((-0.052, 0.045, 0.098, 0.095), (-0.095, 0.050, 0.090, 0.092), (-0.128, 0.048, 0.062, 0.066))]
    fig.add(loft(jaw), DARK, "head")
    for k in range(5):
        x = (k - 2) * 0.026
        fig.add(mk.box((x, 0, 0), (0.0055, 0.026, 0.010), 0.002, 1, on(c + Vector((0, -0.088, 0.141 - 0.9 * x * x * 10)), (0, -0.15, 1))), STEEL, "head", max_lod=1)
    for s in (1, -1):
        ear = on(c + Vector((0.128 * s, 0.0, 0.0)), (s, 0, 0))
        fig.add(mk.lathe([(0, 0), (0.050, 0.0), (0.050, 0.018), (0.034, 0.030), (0, 0.032)], 16, ear), TRIM, "head", max_lod=1)
        top = c + Vector((0.150 * s, 0.0, -0.005))
        fig.add(tapered([top, top + Vector((0.022 * s, 0.09, -0.030)), top + Vector((0.026 * s, 0.185, -0.070))], [0.0105, 0.0075, 0.0055], 6), DARK, "head", max_lod=1)
        fig.add(ellipsoid(top + Vector((0.026 * s, 0.192, -0.073)), (0.015,) * 3, 8, 6), GLOW, "head", max_lod=1)


def towers(fig, hips):
    for s, n in ((1, 2), (-1, 3)):
        base = Vector((TOWER.x * s, hips + TOWER.y, TOWER.z))
        m = mk.frame(base, (0, 1, 0))
        fig.add(mk.lathe([(0, -0.16), (0.060, -0.16), (0.098, -0.09), (0.102, 0.02), (0.084, 0.05), (0, 0.05)], 18, m), DARK, "chest")
        fig.add([mk.ring(0.112, 0.08, -0.07, -0.035, 18, m), mk.ring(0.098, 0.05, 0.034, 0.058, 18, m)], TRIM, "chest", max_lod=1)
        fig.add(mk.tube(0.044, 0.04, 0.36, 12, 0, m), GLOW, "chest")
        for k in range(8):
            fig.add(torus(m, 0.068 - 0.0025 * k, 0.0125, 0.080 + 0.031 * k, 18, 6), WIRE, "chest", max_lod=2 if k % 2 == 0 else 1)
        fig.add(mk.lathe([(0, 0.325), (0.052, 0.325), (0.060, 0.345), (0.040, 0.372), (0, 0.375)], 16, m), DARK, "chest")
        crown = f"orbit_y_chest_{n}"
        fig.joint(crown, "chest", m @ Vector((0, 0, 0.42)))
        fig.add(torus(m, 0.098, 0.030, 0.420, 24, 10), TRIM, crown)
        fig.add([mk.box((0.050, 0, 0.42), (0.036, 0.008, 0.008), 0.003, 1, m @ Matrix.Rotation(TURN * k / 3, 4, "Z")) for k in range(3)], DARK, crown, max_lod=1)
        fig.add([ellipsoid((0, 0, 0), (0.021,) * 3, 8, 6, m @ Matrix.Rotation(TURN * k / 6, 4, "Z") @ Matrix.Translation((0.128, 0, 0.42))) for k in range(6)], GLOW, crown, max_lod=1)
        fig.add(ellipsoid(m @ Vector((0, 0, 0.445)), (0.036, 0.044, 0.036), 12, 8), GLOW, "chest")
        feed = curve([base + Vector((-0.03 * s, -0.12, -0.05)), base + Vector((-0.09 * s, -0.22, -0.10)), Vector((0.10 * s, hips + 0.30, -0.36))], 9)
        fig.add(tapered(feed, [0.024] * 9, 8), WIRE, "chest", max_lod=1)
    for x, tall in ((-0.105, 0.26), (0.0, 0.32), (0.105, 0.26)):
        cell = mk.frame((x, hips + 0.30, -0.345 if x else -0.365), (0, 1, 0))
        fig.add(mk.lathe([(0, -0.02), (0.044, -0.02), (0.050, 0.0), (0.050, 0.055), (0.036, 0.060), (0.036, tall - 0.06), (0.050, tall - 0.055), (0.050, tall), (0.030, tall + 0.025), (0, tall + 0.028)], 14, cell), TRIM, "chest")
        fig.add(mk.tube(0.042, 0.058, tall - 0.058, 12, 0, cell), GLOW, "chest", max_lod=1)
        fig.add([mk.box((0.044 * math.cos(a), 0.044 * math.sin(a), tall / 2), (0.006, 0.006, tall / 2 - 0.05), 0.002, 1, cell) for a in (TURN * k / 6 for k in range(6))], DARK, "chest", max_lod=1)


def shoulders(fig):
    for side, s in SIDES:
        centre, big = Vector(fig.joints[f"upperarm_{side}"]), 1.0 if s > 0 else 0.90

        def around(a0, a1, p0, p1, grow, drop, s=s, centre=centre, big=big):
            base = bowl((0, 0, 0), ((0.214 + grow) * big, (0.192 + grow) * big, (0.222 + grow) * big), a0, a1, p0, p1)

            def surface(u, v):
                p, n = base(u, v)
                return centre + Vector((s * p.x, p.y - drop, p.z)), Vector((s * n.x, n.y, n.z))
            return surface

        lame(fig, around(-0.40, math.pi + 0.40, 0.03, 0.98, 0.014, -0.012), ENAMEL, f"shoulder_{side}", TRIM, 0.024, 18, 6, True, rim=0.015)
        lame(fig, around(-0.10, math.pi + 0.10, 0.90, 1.38, 0.004, 0.018), STEEL, f"upperarm_{side}", TRIM, 0.018, 16, 4, True, rim=0.011)
        lame(fig, around(0.10, math.pi - 0.10, 1.30, 1.74, -0.004, 0.034), ENAMEL, f"upperarm_{side}", TRIM, 0.016, 14, 4, True, rim=0.011)
        cap = on(centre + Vector((0.172 * s * big, 0.142 * big, 0.0)), (s, 0.85, 0))
        fig.add(gear(0.074 * big, 12, 0.012, cap, 0.5, 0.18), TRIM, f"shoulder_{side}", max_lod=1)
        fig.add(mk.lathe([(0, 0), (0.040, 0.006), (0.028, 0.024), (0, 0.030)], 14, cap), GLOW, f"shoulder_{side}", max_lod=1)


def drum(fig):
    m, length = along(fig, "forearm_r", "hand_r")
    front, back = length * 0.92, length * 0.10
    fig.add(mk.lathe([(0, back - 0.06), (0.095, back - 0.06), (0.160, back - 0.02), (0.168, back + 0.01), (0.120, back + 0.02), (0, back + 0.02)], 22, m), ENAMEL, "forearm_r")
    fig.add(mk.ring(0.176, 0.13, back - 0.006, back + 0.020, 22, m), TRIM, "forearm_r")
    fig.add(mk.tube(0.108, back, front + 0.02, 18, 0, m), DARK, "forearm_r")
    for k in range(6):
        a = TURN * k / 6
        barrel = m @ Matrix.Translation((0.124 * math.cos(a), 0.124 * math.sin(a), 0))
        fig.add(mk.lathe([(0, back + 0.03), (0.054, back + 0.03), (0.057, back + 0.05), (0.057, front - 0.03), (0.040, front - 0.015), (0.040, front + 0.045), (0.046, front + 0.050), (0.046, front + 0.070), (0.030, front + 0.070), (0.030, front + 0.03), (0, front + 0.03)], 14, barrel), STEEL, "forearm_r")
        fig.add(mk.tube(0.032, front + 0.02, front + 0.046, 10, 0, barrel), GLOW, "forearm_r", max_lod=1)
        fig.add(mk.ring(0.0605, 0.05, (back + front) / 2 - 0.030, (back + front) / 2 - 0.014, 14, barrel), GLOW, "forearm_r", max_lod=1)
    for z in (front - 0.030,):
        fig.add(mk.ring(0.186, 0.10, z - 0.012, z + 0.012, 24, m), TRIM, "forearm_r")
        studs(fig, m, 0.186, z, 12, 0.008, "forearm_r", DARK)


def ram(fig):
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add(mk.lathe([(0, 0.0), (0.105, 0.0), (0.140, 0.03), (0.150, 0.06), (0.178, length * 0.70), (0.178, length * 0.90), (0.150, length * 0.95), (0, length * 0.95)], 22, m), ENAMEL, "forearm_l")
    for t, r in ((0.20, 0.158), (0.72, 0.183), (0.88, 0.183)):
        fig.add(mk.ring(r + 0.008, r - 0.03, length * t - 0.016, length * t + 0.016, 22, m), TRIM, "forearm_l")
        studs(fig, m, r + 0.008, length * t, 12, 0.0085, "forearm_l", DARK)
    for a in (math.pi / 4, 3 * math.pi / 4, 5 * math.pi / 4, 7 * math.pi / 4):
        rod = m @ Matrix.Translation((0.182 * math.cos(a), 0.182 * math.sin(a), 0))
        fig.add(mk.tube(0.024, length * 0.18, length * 0.62, 10, 0.004, rod), DARK, "forearm_l", max_lod=1)
        fig.add(mk.tube(0.013, length * 0.60, length * 0.98, 8, 0, rod), STEEL, "forearm_l", max_lod=1)
    for k in range(4):
        slit = m @ Matrix.Rotation(TURN * k / 4, 4, "Z")
        fig.add(mk.box((0.166, 0, length * 0.46), (0.010, 0.016, length * 0.15), 0.004, 1, slit), GLOW, "forearm_l", max_lod=1)


def arms(fig):
    ball(fig, "upperarm_l", 0.112, DARK)
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.10), (0.074, 0.12), (0.084, 0.40), (0.074, 0.86), (0, 0.90)], DARK, 16)
    m, length = along(fig, "upperarm_l", "forearm_l")
    for k in range(5):
        fig.add(torus(m, 0.086, 0.0115, length * (0.42 + 0.085 * k), 18, 6), WIRE, "upperarm_l", mirror=True, max_lod=2 if k % 2 == 0 else 1)
    ball(fig, "forearm_l", 0.096, STEEL)
    elbow = on(Vector(fig.joints["forearm_l"]) + Vector((0.085, 0, 0)), (1, 0.15, 0))
    fig.add(mk.lathe([(0, 0), (0.060, 0.0), (0.056, 0.022), (0.026, 0.034), (0, 0.036)], 14, elbow), TRIM, "forearm_l", mirror=True, max_lod=1)
    ram(fig)
    drum(fig)
    iron_hand(fig, 2.25, 4, 0.55, knuckle=STEEL)


def legs(fig):
    ball(fig, "thigh_l", 0.112, STEEL)
    limb(fig, "thigh_l", "shin_l", [(0, 0.10), (0.108, 0.12), (0.122, 0.42), (0.106, 0.88), (0, 0.92)], DARK, 16)
    thigh = Vector(fig.joints["thigh_l"])
    lame(fig, bowl(thigh + Vector((0.012, -0.02, 0.0)), (0.158, 0.190, 0.164), -0.45, 2.35, 0.76, 1.95), ENAMEL, "thigh_l", TRIM, 0.020, 14, 4, True, mirror=True, rim=0.012)
    for k in range(3):
        cuff(fig, "thigh_l", "shin_l", 0.60 + 0.10 * k, 0.128, 0.020, WIRE, 0.014, 18, 1)
    knee = Vector(fig.joints["shin_l"])
    ball(fig, "shin_l", 0.094, STEEL)
    cap = on(knee + Vector((0.0, 0.0, 0.092)), (0.05, 0.15, 1))
    fig.add(mk.lathe([(0, -0.03), (0.092, -0.03), (0.086, 0.012), (0.056, 0.034), (0, 0.036)], 18, cap), ENAMEL, "shin_l", mirror=True)
    fig.add(torus(cap, 0.088, 0.010, 0.0, 18, 6), TRIM, "shin_l", mirror=True, max_lod=1)
    fig.add(mk.lathe([(0, 0.02), (0.034, 0.032), (0.022, 0.048), (0, 0.052)], 12, cap), GLOW, "shin_l", mirror=True, max_lod=1)
    limb(fig, "shin_l", "foot_l", [(0, 0.10), (0.086, 0.12), (0.118, 0.34), (0.150, 0.76), (0.166, 1.00), (0.140, 1.05), (0, 1.05)], ENAMEL, 20)
    cuff(fig, "shin_l", "foot_l", 0.30, 0.122, 0.030, TRIM, 0.016, 20)
    cuff(fig, "shin_l", "foot_l", 0.96, 0.178, 0.040, TRIM, 0.016, 20)
    m, length = along(fig, "shin_l", "foot_l")
    for a in (0.35, math.pi - 0.35, math.pi / 2, -math.pi / 2):
        rib = m @ Matrix.Rotation(a, 4, "Z")
        fig.add(mk.box((0.142, 0, length * 0.64), (0.014, 0.022, length * 0.24), 0.006, 1, rib @ Matrix.Rotation(0.0, 4, "Y")), STEEL, "shin_l", mirror=True, max_lod=1)
    boot(fig, 0.138, 0.42, 0.125, 3)


def build():
    fig = Figure("storm_golem", body_path(), SHAPE)
    hips = fig.joints["pelvis"].y
    waist(fig, hips)
    chest(fig, hips)
    head(fig)
    towers(fig, hips)
    shoulders(fig)
    arms(fig)
    legs(fig)
    return fig


if __name__ == "__main__":
    enemy_kit.ATLAS_TILES = 1
    mk.new_scene(1)
    finish(build(), tile=0, budgets=(13000, 14400, 5200), prefix="storm_golem", tile_pixels=2048, folder_name="golem", kind="allies")

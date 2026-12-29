"""Shared Rustjack pieces: patched leather, straps, buckles, goggles, scrap plates (modular parts of all four enemies)."""
import math

from enemy_kit import (Figure, Matrix, Vector, body_path, dome, ellipsoid, finish, gear, loft, mk, on, oval, rivets, smooth, tapered,  # noqa: F401
                       valve_wheel)

SIDES = ("l", "r")


def under(points, x):
    """Linear interpolation in a hand-set list of (x, y) pairs."""
    for (xa, ya), (xb, yb) in zip(points, points[1:]):
        if x <= xb:
            return ya + (yb - ya) * max(0.0, min(1.0, (x - xa) / (xb - xa)))
    return points[-1][1]


def torn(depth):
    """Hand-set tear pattern of a ragged hem, one step per column."""
    teeth = (0.0, 0.7, 0.2, 1.0, 0.35, 0.1, 0.85, 0.5, 0.0, 0.6, 1.0, 0.25, 0.75, 0.15, 0.9, 0.4)
    return lambda i: depth * teeth[i % len(teeth)]


def torso_strap(fig, stations, material, width=0.03, lift=0.02, thickness=0.006):
    """A flat strap over the torso through (height, angle) stations."""
    axis = fig.torso()

    def at(u, v):
        x = u * (len(stations) - 1)
        k = min(int(x), len(stations) - 2)
        f = x - k
        y = stations[k][0] * (1 - f) + stations[k + 1][0] * f
        a = stations[k][1] * (1 - f) + stations[k + 1][1] * f
        dy, da = stations[k + 1][0] - stations[k][0], (stations[k + 1][1] - stations[k][1]) * 0.15
        run = math.hypot(dy, da) or 1.0
        y += (v - 0.5) * width * (da / run)
        a -= (v - 0.5) * width * (dy / run) / 0.15
        return fig.surface(axis, y, a, lift)

    fig.add(mk.shell(at, max(8, 7 * (len(stations) - 1)), 2, thickness), material)


def human_head(fig, beard=None, hood=True):
    neck = fig.joints["neck"].y
    fig.body(lambda p, w: p[1] > neck - 0.06 and w("head") + w("neck") + w("chest") > 0.5 and abs(p[0]) < 0.12, "skin")
    h = fig.joints["head"]
    for side in (1, -1):
        eye, _ = eye_point(fig, side)
        fig.add(ellipsoid(eye, (0.0125,) * 3, 10, 6), "eye_white", "head", max_lod=1)
        fig.add(ellipsoid(eye + Vector((-side * 0.0012, 0, 0.0072)), (0.0068, 0.0068, 0.0082), 8, 4), "eye_dark", "head", max_lod=1)
    return h


def eye_point(fig, side):
    top = fig.v[:, 1].max()
    nose = fig.v[(abs(fig.v[:, 0]) < 0.01) & (fig.v[:, 1] > top - 0.2)][:, 2].max()
    return Vector((side * 0.0315, top - 0.112, nose - 0.041)), nose


def face_band(fig):
    top = fig.v[:, 1].max()
    _, nose = eye_point(fig, 1)
    return top, nose


def beard(fig, material, length=0.03, width=1.0, thick=0.016):
    """A full beard laid over jaw, chin and cheeks, drooping at the chin."""
    top, nose = face_band(fig)
    chin = top - 0.215

    def keep(p, w):
        below = p[1] < top - 0.158 + 0.55 * max(0.0, abs(p[0]) - 0.03)
        mouth = abs(p[0]) < 0.024 and top - 0.180 < p[1] < top - 0.166 and p[2] > nose - 0.05
        return below and not mouth and p[1] > chin - 0.035 and p[2] > nose - 0.125 and w("head") > 0.35

    def droop(p, n):
        front = smooth(nose - 0.12, nose - 0.02, p.z)
        k = smooth(top - 0.15, chin, p.y)
        locks = 0.006 * math.sin(p.x * 210) * k
        return Vector((p.x * (1 + 0.12 * width * k), p.y - length * k * front * (1.0 - 5.0 * abs(p.x)) - locks, p.z + 0.45 * length * k * front))

    fig.body(keep, material, lift=lambda p: 0.004 + thick * smooth(top - 0.15, chin, p[1]), warp=droop)
    for side in (1, -1):
        path = [(0, top - 0.158, nose - 0.012), (side * 0.018, top - 0.160, nose - 0.013), (side * 0.036, top - 0.170, nose - 0.026),
                (side * 0.047, top - 0.186, nose - 0.036)]
        fig.add(tapered(path, [0.008, 0.0085, 0.007, 0.002], 7), material, "head")


def hair_cap(fig, material, lift=0.008):
    top, nose = face_band(fig)
    fig.body(lambda p, w: w("head") > 0.6 and p[1] > top - 0.062 - 0.75 * (nose - 0.06 - p[2]) and p[2] < nose - 0.028, material, lift=lift)


def trousers(fig, material, lift=0.010, top=1.0, end=0.10):
    knee = fig.joints["shin_l"].y

    def baggy(p):
        return lift + 0.008 * math.exp(-((p[1] - knee - 0.05) / 0.09) ** 2) + 0.004 * math.sin(p[1] * 95 + p[0] * 30)

    fig.body(lambda p, w: end < p[1] < top and w("hand_l") + w("hand_r") + w("forearm_l") + w("forearm_r") < 0.1, material, lift=baggy, drape=10)


def boots(fig, material, top=0.40, trim="brass", cuff="leather_patch", cap=None, size=1.0):
    fig.body(lambda p, w: 0.085 < p[1] < top - 0.03 and w("shin_l") + w("shin_r") + w("foot_l") + w("foot_r") > 0.6, material,
             lift=lambda p: 0.014, drape=8)
    foot = fig.joints["foot_l"]
    axis = (Vector(fig.joints["shin_l"]), Vector(foot))
    strap = "leather_dark" if material != "leather_dark" else "leather_brown"
    for t, w in ((0.42, 0.035), (0.68, 0.03), (0.93, 0.03)):
        fig.band(axis, t - w, t + w, strap, lift=0.018, thickness=0.006, nu=14, nv=1, bone="shin_l", mirror=True, max_lod=1)
        p, n = fig.limb_surface(axis, t, 0.9, 0.025)
        fig.add(mk.box((0, 0, 0), (0.012, 0.014, 0.004), 0.002, 1, on(p, n)), trim, "shin_l", mirror=True, max_lod=1)
    fig.band(axis, 0.12, 0.28, cuff, lift=0.020, thickness=0.010, nu=18, nv=2, bone="shin_l", mirror=True, bulge=0.006)
    shoe(fig, material, cap, size)


SHOE = ((0.00, 0.026, 0.075), (0.05, 0.037, 0.105), (0.18, 0.043, 0.150), (0.34, 0.043, 0.148), (0.48, 0.045, 0.108), (0.66, 0.051, 0.084),
        (0.82, 0.050, 0.072), (0.93, 0.042, 0.062), (0.985, 0.028, 0.050), (1.00, 0.012, 0.038))


def foot_span(fig):
    mask = (fig.v[:, 1] < 0.05) & (fig.v[:, 0] > 0)
    return fig.v[mask][:, 2].min() - 0.012, fig.v[mask][:, 2].max() + 0.014


def shoe(fig, material, cap=None, size=1.0):
    """A heavy work boot: lofted upper, stitched-on sole and heel, optional metal toe cap."""
    back, front = foot_span(fig)
    x = fig.joints["foot_l"].x + 0.004

    def section(f, w, h, grow=0.0):
        return oval((x + 0.010 * f, 0.026, back + (front - back) * f), (w + grow) * size, (h - 0.026) * size + grow, 0.010, 14, 0.8)

    fig.add(loft([section(*s) for s in SHOE]), material, "foot_l", mirror=True)
    sole = [section(f, w + 0.006, 0.026) for f, w, _ in SHOE]
    for loop in sole:
        for p in loop:
            p.z += 0.006 if loop is sole[-1] else 0.0
            p.y = 0.028 if p.y > 0.0255 else 0.0
    fig.add(loft(sole), "leather_dark", "foot_l", mirror=True)
    if cap:
        fig.add(loft([section(*s, grow=0.006) for s in SHOE[5:]]), cap, "foot_l", mirror=True)
    fig.band((Vector((x, 0.0, back + 0.33 * (front - back))), Vector((x, 0.0, front))), 0.12, 0.26, "leather_brown", lift=0.016, thickness=0.005,
             angles=(-1.3, 1.3), nu=8, nv=1, bone="foot_l", mirror=True, max_lod=0)


def jacket(fig, material, lift=0.012, sleeve_end=0.6, sleeves=True, hem=0.99):
    elbow, hand = fig.joints["forearm_l"], fig.joints["hand_l"]
    cut = elbow.y + (hand.y - elbow.y) * sleeve_end
    neck = fig.joints["neck"].y

    def keep(p, w):
        arm = w("upperarm_l") + w("upperarm_r") + w("forearm_l") + w("forearm_r") + w("hand_l") + w("hand_r")
        if arm > 0.5:
            return sleeves and p[1] > cut
        return hem < p[1] < neck - 0.015 and w("head") < 0.05

    def wrinkled(p):
        return lift + 0.005 * math.exp(-((p[1] - elbow.y) / 0.06) ** 2) * (abs(p[0]) > 0.2) + 0.0025 * math.sin(p[1] * 120 + abs(p[0]) * 40)

    fig.body(keep, material, lift=wrinkled, drape=14)


def gloves(fig, material, lift=0.004):
    fig.body(lambda p, w: w("hand_l") + w("hand_r") > 0.35, material, lift=lift)


def bracers(fig, leather, trim, bulge=0.004, t0=0.42, t1=0.94):
    axis = (Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"]))
    fig.band(axis, t0, t1, leather, lift=0.014, thickness=0.008, nu=16, nv=3, bone="forearm_l", mirror=True, bulge=bulge)
    for t in (t0 + 0.05, (t0 + t1) / 2, t1 - 0.05):
        fig.band(axis, t - 0.035, t + 0.035, trim if t > 0.9 or t < 0.5 else "leather_patch", lift=0.021, thickness=0.006, nu=16, nv=1,
                 bone="forearm_l", mirror=True, max_lod=1)
    fig.add(rivets([(lambda s: (s[0], s[1]))(fig.limb_surface(axis, t, a, 0.026)) for t in (t0 + 0.14, t1 - 0.15) for a in (0.3, 1.1, 1.9)]),
            trim, "forearm_l", mirror=True, max_lod=0)


SEAM = 0.012


def waist_down(fig, top, hem_at, angles, nu, nv, flare, jag, lift=0.012):
    """Columns of a smooth cut from the waist to the hem that clears hips and thighs."""
    axis, columns = fig.torso(), []
    for i in range(nu + 1):
        a = angles[0] + (angles[1] - angles[0]) * i / nu
        low, reach, column = hem_at(a) + jag(i), 0.0, []
        for j in range(nv + 1):
            v = j / nv
            y = top + (low - top) * v
            hit, d = fig.surface(axis, y, a, 0.0)
            centre = Vector((0, y, axis[0].z))
            reach = max(reach, min((hit - centre).length if y > fig.joints["shin_l"].y - 0.12 else 0.0, 0.42) + lift)
            column.append(centre + d * (reach + flare * v ** 1.4))
        columns.append(column)
    return columns


def coat_tails(fig, material, top, hem, gap=0.4, ragged=0.05, nu=44, flare=0.11, lining=None, folds=9, panels=None, settled=False):
    """The long back and sides of a coat, open at the front by `gap` radians either side of the middle."""
    def hem_at(angle):
        return hem + 0.10 * max(0.0, math.cos(angle)) - 0.03 * max(0.0, -math.cos(angle))
    panels = panels or [(gap, 2 * math.pi - gap, material)]
    if settled:
        from true_form import hung_between, part_of
        whole = hung_between(waist_down(fig, top, hem_at, (gap, 2 * math.pi - gap), nu, 9, flare, torn(ragged)), 0.032, Vector((0, (top + hem) / 2, fig.torso()[0].z)), nu, 9)[0]
    for k, (a, b, cloth) in enumerate(panels):
        if settled:
            piece = part_of(whole, max(0.0, (a - gap) / (2 * math.pi - 2 * gap) - SEAM), min(1.0, (b - gap) / (2 * math.pi - 2 * gap) + SEAM), k % 2 == 1)
        fig.skirt(cloth, top, hem_at, (a, b), nu=max(3, round(nu * (b - a) / (2 * math.pi - 2 * gap))), nv=8, flare=flare, jag=torn(ragged),
                  folds=folds, fold_depth=0.02, thickness=0.008, settled=piece if settled else False)
    axis = fig.torso()
    fig.add(mk.shell(lambda u, v: fig.surface(axis, top + 0.035 - 0.07 * v, gap - 0.05 + (2 * math.pi - 2 * gap + 0.1) * u, 0.017), 28, 1, 0.007),
            lining or material, max_lod=1)


def belt(fig, y, material, buckle="brass", width=0.05, big=1.0, lift=0.028):
    axis = fig.torso()
    fig.band(axis, y - width / 2, y + width / 2, material, lift=lift, thickness=0.009, nu=30, nv=1, torso=True, weights=lambda p: {"pelvis": 0.7, "spine": 0.3})
    p, n = fig.surface(axis, y, 0.0, lift + 0.012)
    frame = on(p, n)
    half = 0.03 * big
    ring = [(half * 1.15, half), (-half * 1.15, half), (-half * 1.15, -half), (half * 1.15, -half)]
    fig.add([mk.box((0, half, 0), (half * 1.3, half * 0.22, 0.006), 0.002, 1, frame), mk.box((0, -half, 0), (half * 1.3, half * 0.22, 0.006), 0.002, 1, frame),
             mk.box((half * 1.1, 0, 0), (half * 0.22, half, 0.006), 0.002, 1, frame), mk.box((-half * 1.1, 0, 0), (half * 0.22, half, 0.006), 0.002, 1, frame),
             mk.box((-half * 0.3, 0, 0.003), (half * 0.8, half * 0.12, 0.005), 0.001, 1, frame)], buckle, "pelvis")
    del ring
    studs = [fig.surface(axis, y, a, lift + 0.009) for a in (0.75, 1.15, 1.95, 2.75, -0.75, -1.15, -1.95, -2.75)]
    fig.add(rivets(studs, 0.008), buckle, "pelvis", max_lod=0)


def harness(fig, material, trim="brass"):
    shoulder = fig.joints["neck"].y - 0.07
    waist = fig.joints["spine"].y - 0.02
    torso_strap(fig, [(waist, -1.05), (waist + 0.13, -0.55), (waist + 0.25, 0.02), (shoulder - 0.05, 0.62), (shoulder + 0.02, 1.0)], material, 0.042, 0.017)
    torso_strap(fig, [(waist, 1.05), (waist + 0.13, 0.55), (waist + 0.25, -0.02), (shoulder - 0.05, -0.62), (shoulder + 0.02, -1.0)], material, 0.034, 0.013)
    torso_strap(fig, [(waist, math.pi + 1.05), (waist + 0.25, math.pi), (shoulder, math.pi - 0.95)], material, 0.042, 0.018)
    p, n = fig.surface(fig.torso(), waist + 0.25, 0.0, 0.026)
    frame = on(p, n)
    fig.add([mk.ring(0.034, 0.022, -0.003, 0.007, 14, frame), dome(0.018, 0.01, 10, 3, frame)], trim, "chest")


def scarf(fig, material, tails=True):
    n = fig.joints["neck"]
    for k, (y, rx, rz, r, tilt) in enumerate(((n.y + 0.012, 0.086, 0.092, 0.030, 0.10), (n.y - 0.018, 0.112, 0.112, 0.030, 0.26), (n.y + 0.044, 0.074, 0.084, 0.022, 0.02))):
        loop = []
        for i in range(22):
            a = 2 * math.pi * i / 22
            loop.append((rx * math.sin(a), y - tilt * 0.16 * math.cos(a) + 0.007 * math.sin(3 * a + k), n.z + 0.004 + rz * math.cos(a)))
        fig.add(mk.sweep(r, loop, 8, closed=True), material, weights=lambda p: {"neck": 0.45, "chest": 0.55})
    if tails:
        p, d = fig.surface(fig.torso(), n.y - 0.10, 0.18, 0.03)
        fig.add([mk.box((0, -0.055, 0), (0.030, 0.085, 0.006), 0.004, 1, on(p, d) @ Matrix.Rotation(0.18, 4, "Z")),
                 mk.box((-0.045, -0.03, 0.002), (0.026, 0.065, 0.006), 0.004, 1, on(p, d) @ Matrix.Rotation(-0.2, 4, "Z"))], material, "chest")


def aviator_hood(fig, material):
    top, nose = face_band(fig)

    def keep(p, w):
        back = nose - 0.060 - p[2]
        cap = p[1] > top - 0.060 - 0.55 * max(0.0, back)
        side = back > 0.028 and p[1] > top - 0.23
        nape = back > 0.09 and p[1] > top - 0.27
        return (cap or side or nape) and w("head") + w("neck") > 0.7 and p[2] < nose - 0.030

    fig.body(keep, material, lift=0.011)
    seam = []
    for i in range(13):
        a = math.radians(35 + 150 * i / 12)
        centre = Vector((0, top - 0.10, nose - 0.10))
        p, _, _, _ = fig.bvh.ray_cast(centre + Vector((0, math.sin(a), math.cos(a))) * 0.4, Vector((0, -math.sin(a), -math.cos(a))), 0.5)
        if p:
            seam.append(p + Vector((0, math.sin(a), math.cos(a))) * 0.012)
    fig.add(mk.sweep(0.0055, seam, 6), "leather_patch", "head", max_lod=1)
    for side in (1, -1):
        fig.add([ellipsoid((side * 0.080, top - 0.135, nose - 0.105), (0.016, 0.040, 0.030), 12, 6)], "leather_patch", "head")
        fig.add([mk.tube(0.014, 0, 0.012, 10, 0.003, mk.frame((side * 0.088, top - 0.135, nose - 0.105), (side, 0, 0)))], "brass", "head", max_lod=1)


def goggles(fig, on_brow=True, metal="brass"):
    top, nose = face_band(fig)
    y = top - (0.052 if on_brow else 0.112)
    band = []
    axis = (Vector((0, 0, nose - 0.10)), Vector((0, 1, nose - 0.10)))
    fig.add(mk.shell(lambda u, v: fig.surface(axis, y - 0.013 + 0.026 * v + 0.012 * math.cos(2 * math.pi * u), 2 * math.pi * u, 0.013), 24, 1, 0.005),
            "leather_dark", "head", max_lod=1)
    for side in (1, -1):
        p, n = fig.surface(axis, y + 0.012, side * 0.36, 0.014)
        frame = on(p, (n + Vector((0, 0.28 if on_brow else 0.0, 0))).normalized())
        fig.add([mk.ring(0.030, 0.021, -0.008, 0.016, 14, frame), mk.ring(0.026, 0.021, 0.014, 0.021, 14, frame)], metal, "head")
        fig.add(dome(0.0225, 0.007, 12, 2, frame @ Matrix.Translation((0, 0, 0.010))), "glass", "head")
        band.append(p + n * 0.012)
    fig.add(mk.sweep(0.005, band, 6), metal, "head", max_lod=1)


def shoulder_cap(fig, side, material, size=1.0, trim="brass"):
    """Three overlapping leather lames hugging the point of the shoulder, each held by two studs."""
    s = "l" if side > 0 else "r"
    joint = fig.joints[f"upperarm_{s}"]
    tilt = Matrix.Rotation(-side * 0.50, 3, "Z")

    def lame(u, v, k):
        polar = 0.10 + 0.42 * k + 0.56 * v
        a = (u - 0.5) * 2 * (1.75 - 0.14 * k)
        d = tilt @ Vector((side * math.sin(polar) * math.cos(a), math.cos(polar), math.sin(polar) * math.sin(a)))
        r = (0.108 - 0.004 * k + 0.012 * v) * size
        return joint + Vector((-side * 0.012, -0.012 - 0.012 * k, 0)) + Vector((d.x * r, d.y * r, d.z * r * 0.96)), d

    hold = {f"shoulder_{s}": 0.45, f"upperarm_{s}": 0.55}
    for k in (2, 1, 0):
        fig.add(mk.shell(lambda u, v, kk=k: lame(u, v, kk), 12, 3, 0.007), material, weights=lambda p: hold)
        studs = [lame(u, 0.72, k) for u in (0.14, 0.86)]
        fig.add(rivets([(p + n * 0.007, n) for p, n in studs], 0.007), trim, weights=lambda p: hold, max_lod=0)


def pouch(fig, angle, y, material, size=1.0, trim="brass"):
    p, n = fig.surface(fig.torso(), y, angle, 0.040 + 0.022 * size)
    frame = on(p, n) @ Matrix.Translation((0, -0.032 * size, 0))
    hip = {"pelvis": 1.0}
    fig.add(mk.box((0, 0, 0), (0.036 * size, 0.044 * size, 0.022 * size), 0.009 * size, 2, frame), material, weights=lambda p: hip)
    fig.add(mk.box((0, 0.026 * size, 0.003), (0.039 * size, 0.022 * size, 0.024 * size), 0.007 * size, 1, frame), "leather_dark", weights=lambda p: hip)
    fig.add(mk.box((0, 0.004 * size, 0.027 * size), (0.008 * size, 0.011 * size, 0.004), 0.002, 1, frame), trim, "pelvis", max_lod=0)


def vial(fig, angle, y):
    p, n = fig.surface(fig.torso(), y, angle, 0.052)
    frame = on(p, n) @ Matrix.Rotation(-math.pi / 2, 4, "X")
    fig.add(mk.tube(0.011, -0.040, 0.012, 9, 0.004, frame), "crystal", "pelvis")
    fig.add([mk.tube(0.0125, 0.010, 0.024, 9, 0.002, frame), mk.ring(0.0135, 0.0105, -0.046, -0.036, 9, frame)], "brass", "pelvis", max_lod=1)


def crystal_shards(scale=1.0, matrix=None):
    shards = []
    for x, z, h, r, lean_x, lean_z in ((0, 0, 0.135, 0.020, 0.0, 0.05), (0.028, 0.008, 0.090, 0.015, 0.30, 0.1), (-0.026, 0.012, 0.100, 0.016, -0.28, 0.06),
                                       (0.004, -0.028, 0.080, 0.014, 0.05, -0.34), (-0.008, 0.032, 0.070, 0.013, -0.10, 0.36)):
        profile = [(0, 0), (r * 0.75, 0.004), (r, h * 0.62), (0, h)]
        m = Matrix.Translation((x, 0, z)) @ Matrix.Rotation(lean_z, 4, "X") @ Matrix.Rotation(-lean_x, 4, "Z") @ Matrix.Rotation(-math.pi / 2, 4, "X")
        shards.append(mk.lathe(profile, 6, (matrix or Matrix()) @ Matrix.Scale(scale, 4) @ m))
    return shards


def crystal_basket(fig, bone, size=1.15):
    """Carried on a raised forearm, so its up is the hand's front in the bind pose."""
    hand = fig.joints[bone]
    down = (fig.rot[bone] @ Vector((0, -1, 0))).normalized()
    m = Matrix.Translation(hand + down * 0.095 + Vector((0, 0, 0.115))) @ Matrix.Rotation(math.pi / 2, 4, "X") @ Matrix.Scale(size, 4)
    up = m @ Matrix.Rotation(-math.pi / 2, 4, "X")
    fig.add([mk.lathe([(0, -0.060), (0.036, -0.056), (0.052, -0.030), (0.056, -0.018), (0.044, -0.018), (0, -0.030)], 14, up),
             mk.ring(0.066, 0.055, 0.006, 0.020, 16, up), mk.ring(0.030, 0.012, -0.074, -0.056, 10, up)], "brass", bone)
    for k in range(6):
        a = 2 * math.pi * k / 6
        d = Vector((math.cos(a), 0, math.sin(a)))
        fig.add(mk.sweep(0.0055, [d * 0.050 + Vector((0, -0.024, 0)), d * 0.064 + Vector((0, 0.016, 0)), d * 0.068 + Vector((0, 0.044, 0)),
                                  d * 0.056 + Vector((0, 0.056, 0))], 5, m), "brass", bone, max_lod=1)
    fig.add(crystal_shards(1.3, m @ Matrix.Translation((0, -0.024, 0))), "crystal", bone)


def knee_plate(fig, material, trim="brass", size=1.0):
    knee = fig.joints["shin_l"]
    axis = (Vector(fig.joints["thigh_l"]), Vector(knee))
    p, n = fig.limb_surface(axis, 1.0, 0.1, 0.012)
    frame = on(p, n)
    fig.add([dome(0.066 * size, 0.040 * size, 12, 4, frame), mk.ring(0.072 * size, 0.056 * size, -0.006, 0.008, 12, frame)], material, "shin_l", mirror=True)
    fig.add(dome(0.018 * size, 0.012 * size, 8, 2, frame @ Matrix.Translation((0, 0, 0.038 * size))), trim, "shin_l", mirror=True, max_lod=1)
    shin = (Vector(knee), Vector(fig.joints["foot_l"]))
    fig.band(shin, 0.18, 0.80, material, lift=0.026, thickness=0.010, angles=(-1.0, 1.0), nu=8, nv=5, bone="shin_l", mirror=True, bulge=0.008)
    fig.add(rivets([(s[0], s[1]) for s in (fig.limb_surface(shin, t, a, 0.040) for t in (0.24, 0.5, 0.75) for a in (-0.8, 0.8))], 0.007), trim, "shin_l", mirror=True, max_lod=0)


def scrap_patch(fig, y, angle, half, material, thread="leather_dark", turn=0.0):
    """A square of other leather sewn onto the torso with coarse stitches."""
    axis = fig.torso()
    radius = 0.16

    def spot(u, v):
        a, b = (u - 0.5) * 2 * half[0], (v - 0.5) * 2 * half[1]
        return fig.surface(axis, y + a * math.sin(turn) + b * math.cos(turn), angle + (a * math.cos(turn) - b * math.sin(turn)) / radius, 0.014)

    fig.add(mk.shell(spot, 3, 3, 0.004), material)
    stitches = []
    for k in range(4):
        for u, v in ((k / 3.5 + 0.07, 0.0), (k / 3.5 + 0.07, 1.0), (0.0, k / 3.5 + 0.07), (1.0, k / 3.5 + 0.07)):
            p, n = spot(u, v)
            stitches.append(mk.box((0, 0, 0.004), (0.002, 0.007, 0.002) if v in (0.0, 1.0) else (0.007, 0.002, 0.002), 0, 1, on(p, n)))
    fig.add(stitches, thread, max_lod=0)


def tabard(fig, material, top, hem, half_angle, ragged=0.05, lift=0.030, settled=False):
    """A torn cloth hanging from the belt at the front."""
    fig.skirt(material, top, hem, (-half_angle, half_angle), nu=9, nv=7, lift=lift, flare=0.05, folds=11, fold_depth=0.012, thickness=0.006,
              jag=torn(ragged), settled=settled)


def lapels(fig, waist, neck, cloth, border, inner=0.52, spread=0.78, lift=0.030):
    """Open coat fronts from the collar to the belt, edged with a sewn border."""
    axis = fig.torso()
    for side in (1, -1):
        def front(u, v, s=side, raised=0.0):
            y = waist - 0.03 + (neck - 0.06 - waist) * v
            edge = inner + 0.10 * math.sin(math.pi * v)
            return fig.surface(axis, y, s * (edge + spread * u), lift + raised + 0.010 * (1 - u))
        fig.add(mk.shell(front, 8, 9, 0.009), cloth)
        fig.add(mk.sweep(0.0085, [front(0.0, k / 9)[0] for k in range(10)], 6), border, max_lod=1)
        fig.add(rivets([front(0.22, k / 6 + 0.08, raised=0.010) for k in range(5)], 0.009), "brass", max_lod=1)

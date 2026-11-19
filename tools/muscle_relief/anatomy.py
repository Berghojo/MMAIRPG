"""Phase 2 prototype (docs/concept/PIPELINE.md): heroic muscle relief as an analytic height field on the
MakeHuman base mesh (metres, bind pose, +z front). Grooves and bulges per region, masked by skin weights,
mirrored left/right; depths differ for the male and female body layer. surface_slopes() gives the tangent-space
slopes a normal-map bake needs."""
import numpy as np

PI = np.pi

REGIONS = {
    "torso": ("pelvis", "spine", "chest", "shoulder"),
    "upperarm": ("upperarm", "shoulder"),
    "forearm": ("forearm",),
    "thigh": ("thigh",),
    "shin": ("shin",),
    "neck": ("neck", "chest"),
}


def region_weights(groups, weights):
    out = {}
    gid = np.array([[g.rsplit("_", 1)[0] if g.endswith(("_l", "_r")) else g for g in groups]])[0]
    for region, names in REGIONS.items():
        member = np.isin(gid, names).astype(np.float64)
        idx = weights[:, :4].astype(int)
        wt = weights[:, 4:].astype(np.float64) / 255.0
        out[region] = np.clip((member[idx] * wt).sum(1), 0, 1)
    return out


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3 - 2 * t)


def polyline_distance(q, pts):
    pts = np.asarray(pts, dtype=np.float64)
    best = np.full(q.shape[0], 1e9)
    for a, b in zip(pts[:-1], pts[1:]):
        ab = b - a
        t = np.clip(((q - a) @ ab) / max(ab @ ab, 1e-12), 0, 1)
        d = np.linalg.norm(q - (a + t[:, None] * ab), axis=1)
        best = np.minimum(best, d)
    return best


def groove(q, pts, width, depth):
    d = polyline_distance(q, pts)
    return -depth * np.exp(-(d / width) ** 2)


def ridge(q, pts, width, height):
    return -groove(q, pts, width, height)


def bump(q, center, radii, amp):
    r2 = (((q - np.asarray(center)) / np.asarray(radii)) ** 2).sum(1)
    return amp * np.clip(1 - r2, 0, 1) ** 2


class Limb:
    def __init__(self, a, b, forward):
        self.a = np.asarray(a, dtype=np.float64)
        axis = np.asarray(b, dtype=np.float64) - self.a
        self.length = np.linalg.norm(axis)
        self.u = axis / self.length
        f = np.asarray(forward, dtype=np.float64)
        f = f - self.u * (f @ self.u)
        self.f = f / np.linalg.norm(f)
        self.s = np.cross(self.u, self.f)
        if self.s[0] < 0:
            self.s = -self.s

    def coords(self, P):
        rel = P - self.a
        t = rel @ self.u / self.length
        radial = rel - np.outer(rel @ self.u, self.u)
        R = np.linalg.norm(radial, axis=1)
        theta = np.arctan2(radial @ self.s, radial @ self.f)
        theta = np.where(theta < -PI / 2, theta + 2 * PI, theta)
        return t, theta, R

    def metric(self, P, radius):
        t, theta, _ = self.coords(P)
        return np.stack([theta * radius, t * self.length], 1), t

    def path(self, pts, radius):
        return [(th * radius, t * self.length) for th, t in pts]


def mirrored(P):
    return np.stack([np.abs(P[:, 0]), P[:, 1], P[:, 2]], 1)


class Anatomy:
    def __init__(self, joints):
        j = lambda n: joints[n + "____head"]
        self.arm = Limb(j("upperarm01.L"), j("lowerarm01.L"), (0, 0, 1))
        self.fore = Limb(j("lowerarm01.L"), j("wrist.L"), (0, 1, 0))
        self.thigh = Limb(j("upperleg01.L"), j("lowerleg01.L"), (0, 0, 1))
        self.shin = Limb(j("lowerleg01.L"), j("foot.L"), (0, 0, 1))

    def height(self, P, N, region, male):
        side = np.where(P[:, 0] < 0, -1.0, 1.0)
        P = mirrored(P)
        N = np.stack([N[:, 0] * side, N[:, 1], N[:, 2]], 1)
        sex = 1.0 if male else 0.0
        h = np.zeros(len(P))
        h += self.torso_front(P, N, sex) * smoothstep(0.1, 0.4, N[:, 2]) * region["torso"]
        h += self.torso_back(P, N, sex) * smoothstep(0.1, 0.4, -N[:, 2]) * region["torso"]
        h += self.torso_side(P, N, sex) * smoothstep(0.3, 0.7, N[:, 0]) * region["torso"]
        h += self.upper_arm(P, sex) * region["upperarm"]
        h += self.forearm(P, sex) * region["forearm"]
        h += self.thigh_relief(P, sex) * region["thigh"]
        h += self.shin_relief(P, sex) * region["shin"]
        h += self.neck(P, sex) * region["neck"] * smoothstep(0.0, 0.3, N[:, 2])
        return h

    def torso_front(self, P, N, sex):
        q = P[:, :2]
        abs_depth = 0.0022 + 0.0018 * sex
        h = groove(q, [(0, 0.405), (0, 0.30), (0, 0.205)], 0.006, abs_depth * 1.2)
        h += groove(q, [(0, 0.185), (0, 0.11)], 0.007, abs_depth * 0.5)
        for y, lift in ((0.335, 0.012), (0.285, 0.008), (0.237, 0.006)):
            h += groove(q, [(0.004, y), (0.03, y + lift * 0.25), (0.06, y + lift)], 0.0055, abs_depth)
        h += groove(q, [(0.088, 0.375), (0.08, 0.31), (0.07, 0.235), (0.055, 0.15), (0.035, 0.09)], 0.009, abs_depth * 1.1)
        for cy in (0.36, 0.31, 0.262, 0.212):
            h += bump(q, (0.034, cy), (0.03, 0.026), abs_depth * 0.55)
        h += bump(q, (0.034, 0.15), (0.032, 0.055), abs_depth * 0.4)
        h += groove(q, [(0.135, 0.17), (0.105, 0.11), (0.07, 0.055), (0.035, 0.02)], 0.011, 0.0025 + 0.0025 * sex)
        h += bump(q, (0.115, 0.2), (0.035, 0.07), (0.0015 + 0.002 * sex))
        pec = 0.0045 * sex
        h += groove(q, [(0.002, 0.405), (0.05, 0.392), (0.1, 0.398), (0.135, 0.418), (0.158, 0.452)], 0.011, pec)
        h += bump(q, (0.075, 0.445), (0.08, 0.055), pec * 0.8)
        h += groove(q, [(0, 0.41), (0, 0.505)], 0.008, 0.0012 + 0.0025 * sex)
        h += groove(q, [(0.105, 0.518), (0.135, 0.485), (0.155, 0.45)], 0.008, 0.0015 + 0.002 * sex)
        h += ridge(q, [(0.025, 0.522), (0.075, 0.528), (0.125, 0.538)], 0.006, 0.0012 + 0.0008 * sex)
        return h

    def torso_back(self, P, N, sex):
        q = P[:, :2]
        k = 0.6 + 0.4 * sex
        h = groove(q, [(0, 0.52), (0, 0.35), (0, 0.2), (0, 0.09)], 0.011, 0.005 * k)
        h += bump(q, (0.032, 0.19), (0.026, 0.12), 0.0045 * k)
        h += groove(q, [(0.058, 0.5), (0.068, 0.44), (0.088, 0.385)], 0.009, 0.003 * k)
        h += groove(q, [(0.088, 0.385), (0.12, 0.405), (0.155, 0.44)], 0.01, 0.0028 * k)
        h += bump(q, (0.11, 0.45), (0.045, 0.05), 0.002 * k)
        h += groove(q, [(0.162, 0.43), (0.14, 0.34), (0.105, 0.25), (0.06, 0.17)], 0.014, 0.0028 * k)
        h += groove(q, [(0.0, 0.33), (0.06, 0.395), (0.12, 0.49)], 0.012, 0.0018 * k)
        return h

    def torso_side(self, P, N, sex):
        q = P[:, 1:3]
        k = 0.4 + 0.6 * sex
        h = np.zeros(len(P))
        for i, y in enumerate((0.395, 0.365, 0.335, 0.305)):
            z = 0.03 - 0.005 * i
            h += groove(q, [(y + 0.012, z - 0.03), (y - 0.008, z + 0.02)], 0.005, 0.0022 * k)
        return h

    def upper_arm(self, P, sex):
        R = 0.045
        q, t = self.arm.metric(P, R)
        k = 0.65 + 0.35 * sex
        path = lambda pts: self.arm.path(pts, R)
        h = groove(q, path([(-0.5, 0.02), (0.3, 0.22), (1.1, 0.42), (1.57, 0.5), (2.1, 0.42), (2.8, 0.22), (3.4, 0.05)]), 0.009, 0.0042 * k)
        h += bump(q, (1.4 * R, 0.2 * self.arm.length), (1.7 * R, 0.28 * self.arm.length), 0.004 * k)
        h += groove(q, path([(1.62, 0.48), (1.6, 0.7), (1.5, 0.95)]), 0.008, 0.0032 * k)
        h += groove(q, path([(-1.3, 0.25), (-1.35, 0.6), (-1.3, 0.92)]), 0.008, 0.0025 * k)
        h += bump(q, (0.0, 0.66 * self.arm.length), (1.1 * R, 0.25 * self.arm.length), 0.0042 * k)
        h += groove(q, path([(2.6, 0.62), (3.0, 0.68), (3.5, 0.62)]), 0.008, 0.0022 * k)
        h += bump(q, (3.1 * R, 0.45 * self.arm.length), (1.0 * R, 0.25 * self.arm.length), 0.003 * k)
        return h

    def forearm(self, P, sex):
        R = 0.038
        q, t = self.fore.metric(P, R)
        k = 0.6 + 0.4 * sex
        path = lambda pts: self.fore.path(pts, R)
        h = groove(q, path([(0.9, 0.05), (0.75, 0.35), (0.5, 0.7)]), 0.008, 0.003 * k)
        h += groove(q, path([(-0.5, 0.1), (-0.4, 0.45), (-0.2, 0.75)]), 0.008, 0.0022 * k)
        h += bump(q, (1.2 * R, 0.22 * self.fore.length), (1.0 * R, 0.25 * self.fore.length), 0.0038 * k)
        h += bump(q, (-0.8 * R, 0.25 * self.fore.length), (1.1 * R, 0.28 * self.fore.length), 0.003 * k)
        return h * smoothstep(1.02, 0.85, t)

    def thigh_relief(self, P, sex):
        R = 0.07
        q, t = self.thigh.metric(P, R)
        L = self.thigh.length
        k = 0.6 + 0.4 * sex
        path = lambda pts: self.thigh.path(pts, R)
        h = groove(q, path([(1.0, 0.03), (0.4, 0.3), (-0.4, 0.6), (-1.1, 0.88)]), 0.011, 0.004 * k)
        h += groove(q, path([(0.75, 0.32), (0.6, 0.62), (0.35, 0.88)]), 0.01, 0.0035 * k)
        h += bump(q, (-0.45 * R, 0.84 * L), (0.5 * R, 0.13 * L), 0.0065 * k)
        h += bump(q, (1.1 * R, 0.55 * L), (0.55 * R, 0.33 * L), 0.004 * k)
        h += bump(q, (0.1 * R, 0.5 * L), (0.5 * R, 0.35 * L), 0.0035 * k)
        h += groove(q, path([(1.65, 0.3), (1.65, 0.65), (1.6, 0.95)]), 0.012, 0.0028 * k)
        h += groove(q, path([(-0.7, 0.93), (0.0, 0.95), (0.75, 0.92)]), 0.009, 0.0025 * k)
        h += groove(q, path([(3.15, 0.3), (3.12, 0.62), (3.1, 0.85)]), 0.01, 0.0025 * k)
        return h

    def shin_relief(self, P, sex):
        R = 0.05
        q, t = self.shin.metric(P, R)
        L = self.shin.length
        k = 0.65 + 0.35 * sex
        path = lambda pts: self.shin.path(pts, R)
        h = bump(q, ((PI - 0.5) * R, 0.24 * L), (0.65 * R, 0.17 * L), 0.0065 * k)
        h += bump(q, ((PI + 0.5) * R, 0.22 * L), (0.6 * R, 0.15 * L), 0.0065 * k)
        h += groove(q, path([(PI, 0.08), (PI, 0.38)]), 0.008, 0.0025 * k)
        h += groove(q, path([(PI - 1.3, 0.3), (PI - 0.6, 0.44), (PI - 0.1, 0.52)]), 0.01, 0.003 * k)
        h += groove(q, path([(PI + 1.3, 0.26), (PI + 0.6, 0.4), (PI + 0.1, 0.5)]), 0.01, 0.003 * k)
        h += groove(q, path([(0.45, 0.1), (0.4, 0.45), (0.3, 0.7)]), 0.008, 0.0022 * k)
        h += bump(q, (0.9 * R, 0.25 * L), (0.4 * R, 0.25 * L), 0.0025 * k)
        return h * smoothstep(0.98, 0.8, t)

    def neck(self, P, sex):
        q = P[:, :2]
        k = 0.6 + 0.4 * sex
        h = ridge(q, [(0.052, 0.655), (0.035, 0.6), (0.016, 0.535)], 0.008, 0.0025 * k)
        h += groove(q, [(0.0, 0.53), (0.0, 0.56)], 0.007, 0.002 * k)
        return h * smoothstep(0.67, 0.62, P[:, 1])


def surface_slopes(anat, P, N, T, B, region, male, eps=0.0015):
    h0 = anat.height(P, N, region, male)
    dT = (anat.height(P + T * eps, N, region, male) - anat.height(P - T * eps, N, region, male)) / (2 * eps)
    dB = (anat.height(P + B * eps, N, region, male) - anat.height(P - B * eps, N, region, male)) / (2 * eps)
    return h0, dT, dB

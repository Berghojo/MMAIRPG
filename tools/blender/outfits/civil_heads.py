"""Head wear: hats, caps, headscarf, headband, hood, goggles and helmets, fitted to the measured head.
Run: python -I civil_heads.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from civil_kit import (FRONT, UP, Mesh, Surface, both, box, buckle, cylinder, disc_studs, grid_mesh, loft, math, merge, np,
                       panel, pick, revolve, run, tube, unit)

HEAD_EASE = 0.013


def on_head(g, lod, slot, shape):
    g.stiff(lod, slot, shape, "head", ("head",))


def draped(g, lod, slot, shape):
    """Cloth that follows the head above and the neck and shoulders below."""
    g.part(lod, "drape", slot, shape, ("head", "neck", "chest", "shoulder"))


def tilted(shape, pivot, degrees):
    """Turned about the sideways axis through pivot: positive raises the front."""
    a = math.radians(degrees)
    rel = shape.v - pivot
    y = rel[:, 1] * math.cos(a) + rel[:, 2] * math.sin(a)
    z = -rel[:, 1] * math.sin(a) + rel[:, 2] * math.cos(a)
    return Mesh(np.stack([rel[:, 0], y, z], axis=1) + pivot, shape.f)


class Hat:
    def __init__(self, g, band_drop, tilt, ease=HEAD_EASE):
        head = g.head_shape()
        self.z = head.z
        self.y = head.top - band_drop
        self.rx, self.rz = head.rx + ease, head.rz + ease
        self.pivot = np.array([0.0, self.y, self.z])
        self.tilt = tilt

    def ring(self, scale, height, grow=0.0):
        return (self.rx * scale + grow, self.rz * scale + grow, self.y + height)

    def turned(self, shape):
        return tilted(shape, self.pivot, self.tilt)

    def revolved(self, profile, sides, squash=None):
        return self.turned(revolve(profile, self.z, sides, 0.0, squash))

    def around(self, height, scale, thickness, sides):
        t = np.arange(sides) * 2 * math.pi / sides
        line = np.stack([self.rx * scale * np.sin(t), np.full(sides, self.y + height), self.z + self.rz * scale * np.cos(t)], axis=1)
        return self.turned(tube(line, thickness, 4, closed=True))

    def front(self, height, scale):
        return self.turned(Mesh(np.array([[0.0, self.y + height, self.z + self.rz * scale]]), np.zeros((0, 3), int))).v[0]


def band_ring(hat, height, width, scale, sides):
    return hat.revolved([(hat.rx * scale, hat.rz * scale, hat.y + height + width), (hat.rx * scale + 0.004, hat.rz * scale + 0.004, hat.y + height + width - 0.003),
                         (hat.rx * scale + 0.004, hat.rz * scale + 0.004, hat.y + height + 0.002), (hat.rx * scale, hat.rz * scale, hat.y + height)], sides)


def curled(lift):
    """Raises a brim at the sides."""
    def squash(a, x, y, z):
        return x, y + lift * math.sin(a) ** 4, z
    return squash


def hat_with_brim(hat, crown, brim, sides, side_lift):
    """crown: [(scale, height)] from the top down to the band; brim: width; the underside comes back to the band."""
    profile = [(0.0, 0.0, hat.y + crown[0][1])] + [hat.ring(s, h) for s, h in crown]
    edge = [(hat.rx + brim * 0.55, hat.rz + brim * 0.65, hat.y - 0.002), (hat.rx + brim, hat.rz + brim * 1.15, hat.y + 0.004),
            (hat.rx + brim, hat.rz + brim * 1.15, hat.y - 0.006), (hat.rx + brim * 0.5, hat.rz + brim * 0.55, hat.y - 0.010), hat.ring(0.97, -0.008)]

    def squash(a, x, y, z):
        reach = math.hypot(x, z - hat.z)
        share = max(0.0, min(1.0, (reach - hat.rx) / max(brim, 1e-6)))
        return x, y + side_lift * share * math.sin(a) ** 2, z

    return hat.revolved(profile + edge, sides, squash)


def top_hat(g, lod):
    hat = Hat(g, 0.052, 7.0)
    sides = pick(lod, 28, 16, 10)
    crown = [(0.86, 0.178), (1.05, 0.172), (1.07, 0.160), (0.94, 0.080), (0.99, 0.012)] if lod < 2 else [(1.02, 0.172), (0.97, 0.012)]
    on_head(g, lod, "PRIMARY", hat_with_brim(hat, crown, 0.055, sides, 0.028))
    if lod < 2:
        on_head(g, lod, "ACCENT", band_ring(hat, 0.014, 0.034, 0.99, sides))
    if lod == 0:
        on_head(g, lod, "TRIM", buckle((hat.front(0.030, 1.03), (np.array([1.0, 0, 0]), UP, FRONT)), 0.020, 0.018))


def bowler(g, lod):
    hat = Hat(g, 0.052, 8.0)
    sides = pick(lod, 28, 16, 10)
    crown = [(0.36, 0.122), (0.68, 0.112), (0.92, 0.088), (1.03, 0.052), (1.03, 0.012)] if lod < 2 else [(0.70, 0.112), (1.03, 0.012)]
    on_head(g, lod, "PRIMARY", hat_with_brim(hat, crown, 0.038, sides, 0.024))
    if lod < 2:
        on_head(g, lod, "ACCENT", band_ring(hat, 0.012, 0.022, 1.02, sides))
        on_head(g, lod, "PRIMARY", hat.around(0.004, 1.33, 0.004, sides))


def brim_hat(g, lod):
    hat = Hat(g, 0.050, 6.0)
    sides = pick(lod, 30, 17, 10)
    crown = [(0.45, 0.106), (0.80, 0.100), (0.93, 0.072), (1.0, 0.030), (1.02, 0.012)] if lod < 2 else [(0.75, 0.100), (1.0, 0.012)]
    profile = [(0.0, 0.0, hat.y + 0.094)] + [hat.ring(s, h) for s, h in crown]
    profile += [(hat.rx + 0.045, hat.rz + 0.048, hat.y + 0.004), (hat.rx + 0.092, hat.rz + 0.098, hat.y - 0.016),
                (hat.rx + 0.092, hat.rz + 0.098, hat.y - 0.024), (hat.rx + 0.040, hat.rz + 0.042, hat.y - 0.006), hat.ring(0.97, -0.008)]

    def wave(a, x, y, z):
        reach = max(0.0, math.hypot(x / (hat.rx + 0.09), (z - hat.z) / (hat.rz + 0.095)) - 0.65) / 0.35
        return x, y + reach * (0.012 * math.sin(3.0 * a + 0.6) + 0.018 * max(0.0, -math.cos(a))), z

    on_head(g, lod, "PRIMARY", hat.revolved(profile, sides, wave))
    if lod < 2:
        on_head(g, lod, "STRAP", band_ring(hat, 0.012, 0.022, 1.02, sides))


def feather(root, length, width, lean):
    spine = [root + np.array([lean * (0.04 * t + 0.02 * t * t), length * (t - 0.28 * t * t), -length * 0.75 * t * t]) for t in np.linspace(0, 1, 8)]
    rows = []
    for k, p in enumerate(spine):
        t = k / 7
        half = width * math.sin(math.pi * min(0.95, 0.12 + 0.86 * t)) * (1.0 - 0.3 * t)
        jag = 1.0 - 0.22 * (k % 2)
        rows.append([p + np.array([0, -half * 0.35 * jag, half * jag]), p, p + np.array([0, half * 0.55 * jag, -half * 0.75 * jag])])
    return panel(rows, 0.003, lambda q: np.tile(np.array([1.0 if lean > 0 else -1.0, 0, 0]), (len(q), 1))), np.array(spine)


def feather_hat(g, lod):
    hat = Hat(g, 0.040, 13.0, 0.010)
    sides = pick(lod, 26, 15, 9)
    crown = [(0.50, 0.078), (0.78, 0.074), (0.90, 0.052), (0.96, 0.012)] if lod < 2 else [(0.70, 0.074), (0.96, 0.012)]
    on_head(g, lod, "PRIMARY", hat_with_brim(hat, crown, 0.040, sides, 0.016))
    if lod < 2:
        on_head(g, lod, "STRAP", band_ring(hat, 0.010, 0.022, 0.965, sides))
    root = np.array([hat.rx * 0.96, hat.y + 0.030, hat.z - 0.005])
    plume, spine = feather(root, 0.19, 0.030, 1.0)
    on_head(g, lod, "ACCENT", hat.turned(plume))
    if lod == 0:
        on_head(g, lod, "TRIM", hat.turned(tube(spine, 0.0028, 4)))
        on_head(g, lod, "TRIM", hat.turned(cylinder(root + np.array([0.008, 0.0, 0.0]), (1, 0, 0), 0.017, 0.010, 8)))


def flat_cap(g, lod):
    hat = Hat(g, 0.062, 4.0, 0.012)
    sides = pick(lod, 26, 15, 9)

    def forward(a, x, y, z):
        height = max(0.0, y - hat.y) / 0.07
        front = max(0.0, math.cos(a))
        return x, y - 0.022 * front * height, z + 0.032 * front * min(1.0, height * 1.4)

    profile = [(0.0, 0.0, hat.y + 0.078), hat.ring(0.55, 0.075), hat.ring(0.98, 0.062), hat.ring(1.14, 0.040), hat.ring(1.08, 0.022), hat.ring(1.0, 0.002)]
    if lod == 2:
        profile = [profile[0], profile[2], profile[5]]
    on_head(g, lod, "PRIMARY", hat.revolved(profile, sides, forward))
    on_head(g, lod, "PRIMARY", visor(hat, lod, 0.050, 0.95, 0.006, 0.012))
    if lod < 2:
        on_head(g, lod, "ACCENT", band_ring(hat, 0.0, 0.016, 1.0, sides))
    if lod == 0:
        on_head(g, lod, "ACCENT", disc_studs([hat.turned(Mesh(np.array([[0.0, hat.y + 0.074, hat.z + 0.02]]), np.zeros((0, 3), int))).v[0]], [UP], 0.011, 0.006))


def visor(hat, lod, reach, spread, height, droop):
    cols = pick(lod, 10, 6, 3)
    rows = []
    for t in pick(lod, (0.0, 0.5, 1.0), (0.0, 1.0), (0.0, 1.0)):
        row = []
        for a in np.linspace(-spread, spread, cols + 1):
            out = reach * t * math.cos(a / spread * math.pi / 2) ** 0.6
            row.append([(hat.rx + out * 0.55) * math.sin(a), hat.y + height - droop * t, hat.z + (hat.rz - 0.004 + out) * math.cos(a)])
        rows.append(row)
    return hat.turned(grid_mesh(rows, lambda p: np.tile(UP, (len(p), 1)), 0.006, rimless=lod == 2))


def peaked_cap(g, lod):
    hat = Hat(g, 0.062, 5.0, 0.012)
    sides = pick(lod, 26, 15, 9)

    def raised(a, x, y, z):
        high = 1.0 if y > hat.y + 0.045 else 0.0
        return x, y + 0.016 * high * math.cos(a), z

    profile = [(0.0, 0.0, hat.y + 0.078), hat.ring(0.80, 0.080), hat.ring(1.17, 0.074), hat.ring(1.18, 0.062), hat.ring(1.02, 0.046), hat.ring(1.01, 0.002)]
    if lod == 2:
        profile = [profile[0], profile[2], profile[5]]
    on_head(g, lod, "PRIMARY", hat.revolved(profile, sides, raised))
    on_head(g, lod, "STRAP", visor(hat, lod, 0.050, 0.90, 0.008, 0.016))
    if lod < 2:
        on_head(g, lod, "ACCENT", band_ring(hat, 0.004, 0.028, 1.012, sides))
        on_head(g, lod, "TRIM", disc_studs([hat.front(0.050, 1.07)], [unit(np.array([0, 0.2, 1.0]))], 0.018, 0.009, pick(lod, 8, 6, 4)))
    if lod == 0:
        t = np.linspace(-0.85, 0.85, 9)
        cord = np.stack([hat.rx * 1.06 * np.sin(t), np.full(9, hat.y + 0.012), hat.z + hat.rz * 1.06 * np.cos(t)], axis=1)
        on_head(g, lod, "TRIM", hat.turned(tube(cord, 0.0035, 4)))


def scalp_shell(g, lod, key, front_drop, back_drop, ease, targets):
    head = g.head_shape()
    from civil_kit import Cut
    front = np.array([0.0, head.top - front_drop, head.z + head.rz])
    back = np.array([0.0, head.top - back_drop, head.z - head.rz])
    along = front - back
    normal = np.array([0.0, along[2], -along[1]])
    shell = g.shell(key, {"head": [Cut(back, normal)]}, lambda p, base: ease, smooth=20)
    return g.shaped(shell, lod, targets, 0.003)


def headscarf(g, lod):
    head = g.head_shape()
    on_head(g, lod, "PRIMARY", scalp_shell(g, lod, "headscarf", 0.045, 0.150, 0.014, (900, 320, 110)))
    skin = g.body(("head", "neck"))
    nape = skin.cast((0.0, head.top - 0.135, head.z - 0.3), (0, 0, 1), 0.016)[0]
    on_head(g, lod, "PRIMARY", cylinder(nape + np.array([0, 0.0, -0.008]), (1, 0, 0), 0.020, 0.062, pick(lod, 9, 6, 4), 0.012))
    if lod < 2:
        for side, fall, out in ((-1.0, 0.115, 0.030), (1.0, 0.085, 0.055)):
            rows = [[nape + np.array([side * (0.008 + out * t + s * (0.014 + 0.018 * t)), -fall * t, -0.014 - 0.020 * math.sin(t * math.pi)]) for s in (-1.0, 0.0, 1.0)]
                    for t in np.linspace(0, 1, pick(lod, 6, 3, 0))]
            draped(g, lod, "PRIMARY", panel(rows, 0.004, lambda p: np.tile(-FRONT, (len(p), 1))))
    if lod == 0:
        edge = [skin.cast((math.sin(a) * 0.4, head.top - 0.055 - 0.030 * (1 - math.cos(a)), head.z + math.cos(a) * 0.4), (-math.sin(a), 0, -math.cos(a)), 0.017)[0]
                for a in np.linspace(-1.1, 1.1, 11)]
        on_head(g, lod, "ACCENT", tube(edge, (0.008, 0.003), 4))


def head_ring(g, lod, height_front, height_back, lift, sides):
    """Points round the head just off the skin."""
    head = g.head_shape()
    skin = g.body(("head",))
    points, normals = [], []
    for a in np.arange(sides) * 2 * math.pi / sides:
        y = head.top - height_front - (height_back - height_front) * (1 - math.cos(a)) / 2
        direction = np.array([math.sin(a), 0.0, math.cos(a)])
        centre = np.array([0.0, y, head.z])
        hit = skin.tree.ray_cast(tuple(centre + direction * 0.3), tuple(-direction))[0]
        reach = np.linalg.norm(np.array(hit) - centre) if hit else head.rz
        reach = min(reach, head.rz + 0.006)
        points.append(centre + direction * (reach + lift))
        normals.append(direction)
    return np.array(points), np.array(normals)


def ring_band(points, normals, width, thickness):
    rows = [list(points + np.array([0, width / 2, 0])), list(points - np.array([0, width / 2, 0]))]
    rows = [r + r[:1] for r in rows]
    centre = points.mean(axis=0)
    outward = lambda p: np.stack([p[:, 0] - centre[0], np.zeros(len(p)), p[:, 2] - centre[2]], axis=1)
    return panel(rows, thickness, outward)


def headband(g, lod):
    head = g.head_shape()
    sides = pick(lod, 30, 16, 10)
    points, normals = head_ring(g, lod, 0.046, 0.105, 0.012, sides)
    on_head(g, lod, "PRIMARY", ring_band(points, normals, 0.034, 0.006))
    back = points[sides // 2]
    on_head(g, lod, "PRIMARY", cylinder(back - FRONT * 0.006, (1, 0, 0), 0.015, 0.045, pick(lod, 8, 6, 4), 0.008))
    if lod < 2:
        for side in (-1.0, 1.0):
            rows = [[back + np.array([side * (0.006 + 0.024 * t + s * 0.010), -0.085 * t, -0.012 - 0.012 * t]) for s in (-1.0, 1.0)] for t in np.linspace(0, 1, 3)]
            draped(g, lod, "PRIMARY", panel(rows, 0.004, lambda p: np.tile(-FRONT, (len(p), 1))))
        on_head(g, lod, "ACCENT", tube(points + normals * 0.005, 0.0035, 4, closed=True))


def hood(g, lod):
    fit, head = g.fit, g.head_shape()
    top, z = head.top, head.z
    levels = [(top + 0.030, 0.008, 0.045, 0.045, 0.0), (top + 0.022, 0.048, 0.094, 0.088, 0.0), (top - 0.006, 0.088, 0.128, 0.122, 0.28),
              (top - 0.055, 0.112, 0.137, 0.148, 0.74), (top - 0.130, 0.118, 0.122, 0.128, 0.92), (top - 0.205, 0.108, 0.094, 0.120, 0.78),
              (fit.neck.top + 0.020, 0.118, 0.104, 0.130, 0.42), (fit.shoulder - 0.010, 0.190, 0.168, 0.150, 0.24), (fit.shoulder - 0.085, 0.215, 0.186, 0.166, 0.20)]
    if lod == 1:
        levels = [levels[i] for i in (0, 2, 3, 5, 6, 8)]
    if lod == 2:
        levels = [levels[i] for i in (0, 2, 4, 6, 8)]
    cols = pick(lod, 24, 12, 6)
    grid = []
    for y, rx, front, back, gap in levels:
        angles = np.linspace(gap, math.pi, cols + 1)
        depth = np.where(np.cos(angles) > 0, front, back)
        x = rx * np.sin(angles)
        x[-1] = 0.0
        grid.append(np.stack([x, np.full(cols + 1, y), z - 0.012 + depth * np.cos(angles)], axis=1))
    grid = np.array(grid)
    body = g.body(("spine", "chest", "neck", "shoulder", "upperarm"))
    for row in grid[-3:]:
        for k, p in enumerate(row):
            near, normal = body.nearest(p, 0.034)
            if np.dot(p - near, normal) < 0:
                row[k] = near
    centre = np.array([0.0, z])
    outward = lambda p: np.stack([p[:, 0], np.maximum(p[:, 1] - (top - 0.09), 0.0), p[:, 2] - centre[1]], axis=1)
    draped(g, lod, "PRIMARY", both(grid_mesh(grid, outward, 0.007, rimless=lod == 2)))
    if lod < 2:
        edge = grid[:, 0]
        edge = edge[1:] if lod == 0 else edge
        draped(g, lod, "ACCENT", both(tube(edge, 0.008, pick(lod, 5, 3, 3), caps=False)))
        draped(g, lod, "ACCENT", both(tube(grid[-1], 0.005, pick(lod, 4, 3, 3), caps=False)))
    if lod == 0:
        patch = [[grid[j][i] + unit(outward(grid[j][i][None])[0]) * 0.006 for i in (14, 16, 18)] for j in (3, 4)]
        draped(g, lod, "STRAP", panel(patch, 0.003, outward))


def goggles(g, lod):
    head = g.head_shape()
    skin = g.body(("head",))
    height = head.top - 0.050
    points, normals = head_ring(g, lod, 0.050, 0.095, 0.013, pick(lod, 26, 14, 8))
    on_head(g, lod, "STRAP", ring_band(points, normals, 0.022, 0.005))
    sides = pick(lod, 14, 9, 5)
    for side in (-1.0, 1.0):
        centre, normal = skin.front(side * 0.034, height, 0.026)
        normal = unit(np.array([side * 0.22, 0.42, 1.0]))
        on_head(g, lod, "PRIMARY", cylinder(centre, normal, 0.029, 0.022, sides, 0.005))
        on_head(g, lod, "ACCENT", cylinder(centre + normal * 0.0125, normal, 0.022, 0.004, sides))
        if lod < 2:
            across_ = unit(np.cross(UP, normal))
            up = np.cross(normal, across_)
            rim = [centre + normal * 0.012 + (across_ * math.cos(a) + up * math.sin(a)) * 0.025 for a in np.arange(sides) * 2 * math.pi / sides]
            on_head(g, lod, "TRIM", tube(rim, 0.0055, 4, closed=True))
        if lod == 0:
            on_head(g, lod, "TRIM", box((centre + across_ * side * 0.030, (across_, up, normal)), (0.006, 0.010, 0.008), 0.2))
    if lod < 2:
        bridge, _ = skin.front(0.0, height + 0.004, 0.030)
        on_head(g, lod, "TRIM", tube([bridge - np.array([0.012, 0, 0]), bridge + UP * 0.006, bridge + np.array([0.012, 0, 0])], 0.004, 4))


def dome(hat, sides, lod, heights):
    profile = [(0.0, 0.0, hat.y + heights)] + [hat.ring(s, h * heights) for s, h in ((0.45, 0.95), (0.78, 0.80), (0.98, 0.52), (1.06, 0.20), (1.07, 0.0))]
    if lod == 2:
        profile = [profile[0], profile[3], profile[5]]
    return profile


def crest(hat, lod, height, width, thick):
    t = np.linspace(-1.25, 1.25, pick(lod, 11, 6, 4))
    line = np.stack([np.zeros(len(t)), hat.y + height * np.cos(t * 0.98) ** 0.75 + 0.002, hat.z + (hat.rz * 1.06) * np.sin(t)], axis=1)
    return hat.turned(tube(line, (width, thick), pick(lod, 6, 4, 3)))


def hardhat(g, lod):
    hat = Hat(g, 0.060, 6.0, 0.016)
    sides = pick(lod, 28, 16, 10)
    profile = dome(hat, sides, lod, 0.112)
    profile += [(hat.rx + 0.026, hat.rz + 0.036, hat.y - 0.006), (hat.rx + 0.026, hat.rz + 0.036, hat.y - 0.013), hat.ring(0.98, -0.006)]
    on_head(g, lod, "PRIMARY", hat.revolved(profile, sides))
    on_head(g, lod, "PRIMARY", crest(hat, lod, 0.112, 0.016, 0.008))
    lamp = hat.front(0.046, 1.08)
    on_head(g, lod, "METAL", cylinder(lamp, (0, 0.1, 1), 0.026, 0.030, pick(lod, 12, 8, 5), 0.006))
    on_head(g, lod, "GLOW", cylinder(lamp + FRONT * 0.017, (0, 0.1, 1), 0.018, 0.005, pick(lod, 12, 8, 5)))
    if lod < 2:
        on_head(g, lod, "STRAP", band_ring(hat, 0.012, 0.018, 1.07, sides))


def helmet_rescue(g, lod):
    head = g.head_shape()
    hat = Hat(g, 0.070, 5.0, 0.018)
    sides = pick(lod, 28, 16, 10)
    profile = dome(hat, sides, lod, 0.124)
    profile += [(hat.rx + 0.018, hat.rz + 0.026, hat.y - 0.008), (hat.rx + 0.018, hat.rz + 0.026, hat.y - 0.016), hat.ring(0.98, -0.008)]
    on_head(g, lod, "PRIMARY", hat.revolved(profile, sides))
    on_head(g, lod, "TRIM", crest(hat, lod, 0.126, 0.007, 0.022))
    flap = []
    for t in pick(lod, (0.0, 0.5, 1.0), (0.0, 1.0), (0.0, 1.0)):
        a = np.linspace(1.75, 2 * math.pi - 1.75, pick(lod, 12, 7, 4))
        grow = 0.006 + 0.028 * t
        flap.append(np.stack([(hat.rx + grow) * np.sin(a), np.full(len(a), hat.y - 0.012 - 0.090 * t), hat.z + (hat.rz + grow) * np.cos(a)], axis=1))
    draped(g, lod, "ACCENT", hat.turned(grid_mesh(flap, lambda p: np.stack([p[:, 0], np.zeros(len(p)), p[:, 2] - hat.z], axis=1), 0.006, rimless=lod == 2)))
    on_head(g, lod, "TRIM", disc_studs([hat.front(0.050, 1.085)], [unit(np.array([0, 0.25, 1.0]))], 0.026, 0.010, pick(lod, 8, 6, 4)))
    if lod < 2:
        on_head(g, lod, "TRIM", band_ring(hat, 0.006, 0.012, 1.07, sides))
        for side in (-1.0, 1.0):
            chin = [np.array([side * (hat.rx + 0.004), hat.y - 0.008, head.z + 0.010]), np.array([side * 0.080, head.top - 0.170, head.z + 0.030]),
                    np.array([side * 0.045, head.top - 0.232, head.z + 0.062]), np.array([0.0, head.top - 0.254, head.z + 0.072])]
            draped(g, lod, "STRAP", tube(chin, (0.008, 0.003), 4))


PIECES = {"top_hat": top_hat, "bowler": bowler, "flat_cap": flat_cap, "peaked_cap": peaked_cap, "brim_hat": brim_hat,
          "feather_hat": feather_hat, "headscarf": headscarf, "headband": headband, "hood": hood, "goggles": goggles,
          "hardhat": hardhat, "helmet_rescue": helmet_rescue}

if __name__ == "__main__":
    run(PIECES)

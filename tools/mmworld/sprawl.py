"""Grows a hand-laid district core into a town of about 3.5 x 2.5 km.

The core (about 300 m across) keeps its streets, landmarks and stations. Around it the generator lays arterial roads
from the core's edge streets out to the foot of the border mountains, two ring roads between them, lanes branching off
both, and bridges wherever a road would ride high above a ravine or a valley. The frontage is filled by quarter: a
dense old town round the core, neighbourhoods further out, a works quarter of halls, hamlets and farms in the
outskirts and woods with conifers on the fringe. Every choice is hashed from the district id, so one id always grows
the same town.
"""

import math

import numpy as np

from .buildings import fixed_hash
from .city import Street, bridge, chaikin, profile, resample, tree
from .lots import frontage
from .terrain import Terrain, fbm_2d, ridged_2d, smoothstep

HALF_X, HALF_Z = 1750.0, 1250.0
BOUNDS = (-HALF_X, -HALF_Z, HALF_X, HALF_Z)
URBAN = (-1104.0, -816.0, 1104.0, 816.0)
CORE = (-176.0, -176.0, 176.0, 176.0)
ASPECT = HALF_X / HALF_Z
SPACING = 4.0
BRIDGE_FILL = 6.5
BRIDGE_SPAN = 36.0
WILD = 0.80


def edge(x, z):
    return np.maximum(np.abs(x) / HALF_X, np.abs(z) / HALF_Z)


def ring_radius(x, z):
    return np.hypot(np.asarray(x) / ASPECT, z)


def ring_mean(relief, r):
    a = np.linspace(0.0, 2.0 * math.pi, 64, endpoint=False)
    return float(np.mean(relief(r * np.cos(a), r * np.sin(a))))


def landscape(seed, base, hills=14.0, mountains=170.0, ravines=(), sea=None):
    """Rolling land round a district: hills, ravines (angle, offset, depth, half width) and border mountains.
    `sea` = (z0, depth) sinks the land south of z0 under the sea."""

    def land(X, Z):
        y = base + hills * fbm_2d(X, Z, 520.0, 4, seed) + 3.5 * fbm_2d(X, Z, 120.0, 3, seed + 1) + 0.7 * fbm_2d(X, Z, 23.0, 2, seed + 5)
        r = np.hypot(X, Z)
        for k, (angle, offset, depth, half) in enumerate(ravines):
            c, s = math.cos(angle), math.sin(angle)
            along = X * c + Z * s
            across = -X * s + Z * c - offset - 70.0 * np.sin(along / 260.0 + k) - 25.0 * fbm_2d(X, Z, 90.0, 2, seed + 11 + k)
            y = y - depth * (1.0 - smoothstep(half, half + 55.0, np.abs(across))) * smoothstep(300.0, 480.0, r)
        if sea is not None:
            z0, depth = sea
            coast = z0 + 60.0 * fbm_2d(X, Z * 0.0, 300.0, 3, seed + 7)
            y = y - depth * smoothstep(coast - 40.0, coast + 60.0, Z)
            y = y + mountains * smoothstep(0.80, 1.06, np.abs(X) / HALF_X) * smoothstep(coast, coast - 200.0, Z) * (0.45 + 0.55 * ridged_2d(X, Z, 340.0, 4, seed + 2))
            y = y + mountains * smoothstep(0.80, 1.06, -Z / HALF_Z) * (0.45 + 0.55 * ridged_2d(X, Z, 340.0, 4, seed + 2))
            return y
        return y + mountains * smoothstep(0.80, 1.06, edge(X, Z)) * (0.45 + 0.55 * ridged_2d(X, Z, 340.0, 4, seed + 2))

    return land


def terrain(core_relief, land, core_r=200.0, blend=220.0):
    def relief(X, Z):
        w = smoothstep(core_r, core_r + blend, np.hypot(X, Z))
        return core_relief(X, Z) * (1.0 - w) + land(X, Z) * w

    return Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE)


class Plan:
    """What a district grows into: styles and uses per quarter, road materials and the works quarter's direction."""

    def __init__(self, styles, uses, home_styles=None, home_uses=("home", "home", "home", "shop", "tavern", "workshop"),
                 works_styles=("soot", "brick"), works_uses=("warehouse", "workshop", "factory"), fringe_style="rural",
                 fringe_uses=("home", "home", "workshop", "warehouse"), arterials=8, works_angle=None, works_spread=0.55,
                 material="cobble", lane_material="cobble", track_material="dirt", bridge_kind="stone", blocked=None,
                 awning=None, sign=None, lamps=True, conifers=0.3, rings=(188.0, 340.0, 620.0), dense_r=620.0, homes_r=980.0, angle0=0.3,
                 underground=False, ceiling=None, tree_kinds=("tree_a", "tree_b", "tree_c"), shrub_kinds=("bush_wild",),
                 street_flora=None, tree_density=1.0, landmark_kinds=(), landmark_target=99):
        self.styles, self.uses = styles, uses
        self.home_styles = home_styles or styles
        self.home_uses, self.works_styles, self.works_uses = home_uses, works_styles, works_uses
        self.fringe_style, self.fringe_uses = fringe_style, fringe_uses
        self.arterials, self.works_angle, self.works_spread = arterials, works_angle, works_spread
        self.material, self.lane_material, self.track_material = material, lane_material, track_material
        self.bridge_kind, self.blocked = bridge_kind, blocked
        self.awning, self.sign, self.lamps, self.conifers = awning, sign, lamps, conifers
        self.rings, self.dense_r, self.homes_r, self.angle0 = rings, dense_r, homes_r, angle0
        self.underground, self.ceiling = underground, ceiling
        self.tree_kinds, self.shrub_kinds = tree_kinds, shrub_kinds
        self.street_flora, self.tree_density = street_flora, tree_density
        self.landmark_kinds, self.landmark_target = landmark_kinds, landmark_target


class Grower:
    def __init__(self, d, plan):
        self.d, self.plan = d, plan
        self.core_streets = list(d.streets)
        self.roads = []
        self.arterials = []
        self.bridges = 0

    def is_blocked(self, x, z):
        if edge(x, z) > WILD:
            return True
        return bool(self.plan.blocked is not None and self.plan.blocked(x, z))

    def zone(self, x, z):
        if self.is_blocked(x, z) or edge(x, z) > WILD - 0.04:
            return "wild"
        rn = float(ring_radius(x, z))
        if rn < self.plan.dense_r:
            return "dense"
        if self.plan.works_angle is not None and rn < self.plan.homes_r + 80.0:
            a = math.atan2(z, x / ASPECT)
            da = abs((a - self.plan.works_angle + math.pi) % (2 * math.pi) - math.pi)
            if da < self.plan.works_spread:
                return "works"
        if rn < self.plan.homes_r:
            return "homes"
        if fbm_2d(np.array([x]), np.array([z]), 240.0, 2, fixed_hash(self.d.id) % 997)[0] > 0.12:
            return "hamlet"
        return "farm"

    def clear(self, x, z, reach, skip=()):
        d = self.d
        for st in d.streets_near(x - reach - 8, z - reach - 8, x + reach + 8, z + reach + 8):
            if st in skip:
                continue
            if np.hypot(st.pts[:, 0] - x, st.pts[:, 1] - z).min() < st.width / 2 + reach:
                return False
        for x0, z0, x1, z1 in d.keep_clear:
            if x0 - reach < x < x1 + reach and z0 - reach < z < z1 + reach:
                return False
        for poly, _, _ in d.plazas:
            xs, zs = [p[0] for p in poly], [p[1] for p in poly]
            if min(xs) - reach < x < max(xs) + reach and min(zs) - reach < z < max(zs) + reach:
                return False
        probe = [(x - reach, z - reach), (x + reach, z - reach), (x + reach, z + reach), (x - reach, z + reach)]
        return not d.overlaps(probe)

    def path_clear(self, pts, hw, skip_start=10.0, skip_end=0.0, skip=()):
        """Index of the first sample along pts that runs into something, len(pts) if the whole path is free."""
        run = 0.0
        total = float(np.sum(np.hypot(np.diff(pts[:, 0]), np.diff(pts[:, 1]))))
        for i in range(len(pts)):
            if i:
                run += math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1])
            if run < skip_start or run > total - skip_end:
                continue
            x, z = float(pts[i][0]), float(pts[i][1])
            if self.is_blocked(x, z) or not self.clear(x, z, hw + 2.5, skip):
                return i
        return len(pts)

    def road(self, path, width, ends=(None, None), material=None, curb="flagstone", max_grade=0.09, name="", walls=True):
        d = self.d
        material = material or self.plan.material
        raw = chaikin([tuple(p) for p in path], 2)
        p2 = resample(raw, SPACING)
        if len(p2) < 3:
            return None
        y = profile(d.terrain, p2, max_grade, ends)
        ground = d.terrain.heights(p2[:, 0], p2[:, 1])
        high = (y - ground) > BRIDGE_FILL
        for wet in d.wet:
            high |= np.asarray(wet(p2[:, 0], p2[:, 1]), dtype=bool)
        spans = []
        i = 0
        n = len(p2)
        while i < n:
            if not high[i]:
                i += 1
                continue
            j = i
            while j + 1 < n and high[j + 1]:
                j += 1
            a, b = max(1, i - 1), min(n - 2, j + 1)
            if (b - a) * SPACING >= 16.0:
                spans.append((a, b))
            i = j + 1
        streets = []
        cursor = 0
        for a, b in spans:
            if a - cursor >= 2:
                streets.append(Street(d, p2[cursor:a + 1], width, heights=y[cursor:a + 1], material=material, curb=curb, smooth=False,
                                      name=name, walls=walls, spacing=SPACING))
            else:
                a = cursor
            step = max(2, int(BRIDGE_SPAN / SPACING))
            k = a
            while k < b:
                e = min(b, k + step)
                bridge(d, (p2[k][0], y[k], p2[k][1]), (p2[e][0], y[e], p2[e][1]), width, self.plan.bridge_kind)
                self.bridges += 1
                k = e
            cursor = b
        if n - 1 - cursor >= 2:
            streets.append(Street(d, p2[cursor:], width, heights=y[cursor:], material=material, curb=curb, smooth=False, name=name, walls=walls,
                                  spacing=SPACING))
        self.roads.extend(streets)
        return streets, p2, y

    def gate(self, u, probe_len=110.0, skip=()):
        """Start of a road leaving the core towards u: a point on a core street edge with a free way outwards."""
        cands = []
        for st in self.core_streets:
            for i in range(0, len(st.pts), 2):
                p = st.pts[i]
                along = p[0] * u[0] + p[1] * u[1]
                if along < 40.0:
                    continue
                across = abs(p[0] * u[1] - p[1] * u[0])
                cands.append((along - 0.6 * across, st, i))
        cands.sort(key=lambda c: -c[0])
        for _, st, i in cands[:80]:
            n = st.normals[i]
            facing = n[0] * u[0] + n[1] * u[1]
            if abs(facing) < 0.3:
                continue
            sgn = 1.0 if facing >= 0 else -1.0
            hw = st.width / 2 - 0.2
            sx, sz = st.pts[i][0] + n[0] * hw * sgn, st.pts[i][1] + n[1] * hw * sgn
            ox, oz = n[0] * sgn, n[1] * sgn
            probe = np.array([(sx + ox * t + u[0] * max(0.0, t - 20.0), sz + oz * t + u[1] * max(0.0, t - 20.0))
                              for t in np.arange(4.0, probe_len, 4.0)])
            if self.path_clear(probe, 4.0, skip_start=6.0, skip=(st,) + tuple(skip)) == len(probe):
                return (sx, sz), float(st.y[i]), (ox, oz)
        return None

    def junction(self, f, radius):
        x, z = math.cos(f) * ASPECT * radius, math.sin(f) * radius
        if self.is_blocked(x, z) or any(bool(np.any(wet(np.array([x]), np.array([z])))) for wet in self.d.wet):
            return None
        a = np.linspace(0.0, 2.0 * math.pi, 12, endpoint=False)
        ys = self.d.terrain.natural_heights(x + 40.0 * np.cos(a), z + 40.0 * np.sin(a))
        return (x, z, round(float(np.median(ys)), 2))

    def build_network(self):
        p = self.plan
        h = fixed_hash(self.d.id, "network")
        n = p.arterials
        angles = [p.angle0 + 2.0 * math.pi * k / n + ((h >> (k * 3)) % 7 - 3) * 0.04 for k in range(n)]
        rings = []
        for ri, radius in enumerate(p.rings):
            radii = [radius * (1.0 + ((fixed_hash(self.d.id, "ring", ri, k) % 9) - 4) * 0.05) for k in range(n)]
            js = [self.junction(f, r) for f, r in zip(angles, radii)]
            rings.append(js)
            hw = 4.5
            for k in range(n):
                ja, jb = js[k], js[(k + 1) % n]
                if ja is None or jb is None:
                    continue
                fa, fb = angles[k], angles[(k + 1) % n]
                if fb <= fa:
                    fb += 2.0 * math.pi
                steps = max(3, int((fb - fa) * radius * 1.2 / 50.0))
                pts = [(ja[0], ja[1])]
                for j in range(1, steps):
                    f = fa + (fb - fa) * j / steps
                    base = radii[k] + (radii[(k + 1) % n] - radii[k]) * j / steps
                    wob = 1.0 + 0.16 * fbm_2d(np.array([f * 160.0]), np.array([radius]), 70.0, 3, 7 + ri)[0]
                    pts.append((math.cos(f) * ASPECT * base * wob, math.sin(f) * base * wob))
                pts.append((jb[0], jb[1]))
                arr = resample(pts, 8.0)
                if any(self.is_blocked(float(x), float(z)) for x, z in arr):
                    continue
                if self.path_clear(arr, hw, skip_start=12.0, skip_end=12.0) < len(arr):
                    continue
                self.road(pts, hw * 2, ends=(ja[2], jb[2]), name="Ringstrasse")
        for k in range(n):
            chain = [rings[ri][k] for ri in range(len(rings))]
            for ri in range(len(chain) - 1):
                ja, jb = chain[ri], chain[ri + 1]
                if ja is None or jb is None:
                    break
                pts = self._wiggle((ja[0], ja[1]), (jb[0], jb[1]), 5.0, 30.0 + 10 * k)
                if pts is None:
                    pts = self._wiggle((ja[0], ja[1]), (jb[0], jb[1]), 5.0, 30.0 + 10 * k, amp=0.0)
                if pts is None:
                    break
                self.road(pts, 10.0, ends=(ja[2], jb[2]), name="Landstrasse")
            last = chain[-1] if chain and all(c is not None for c in chain) else None
            if last is None:
                continue
            heading = math.atan2(last[1], last[0])
            x, z = last[0], last[1]
            pts = [(x, z)]
            for step in range(60):
                heading += 0.2 * fbm_2d(np.array([x]), np.array([z]), 300.0, 2, k + 101)[0]
                x, z = x + math.cos(heading) * 45.0, z + math.sin(heading) * 45.0
                if self.is_blocked(x, z):
                    break
                pts.append((x, z))
            arr = resample(pts, 8.0)
            stop = self.path_clear(arr, 5.0, skip_start=14.0)
            if stop * 8.0 > 80.0:
                self.road([tuple(q) for q in arr[:stop:5]] + [tuple(arr[stop - 1])], 10.0, ends=(last[2], None), name="Landstrasse")
                self.arterials.append(k)
        self.connect_core(rings[0] if rings else [])

    def _wiggle(self, a, b, hw, seed, amp=22.0):
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        steps = max(2, int(L / 60.0))
        tx, tz = (b[0] - a[0]) / L, (b[1] - a[1]) / L
        pts = [a]
        for j in range(1, steps):
            f = j / steps
            off = amp * fbm_2d(np.array([f * 50.0]), np.array([seed]), 9.0, 2, int(seed))[0]
            pts.append((a[0] + (b[0] - a[0]) * f - tz * off, a[1] + (b[1] - a[1]) * f + tx * off))
        pts.append(b)
        arr = resample(pts, 8.0)
        if self.path_clear(arr, hw, skip_start=12.0, skip_end=12.0) < len(arr):
            return None
        return pts

    def route(self, a, b, skip, cell=8.0, budget=30000):
        """Grid A* from a to b round buildings, streets, squares and track zones; climbing costs extra."""
        import heapq

        def key(x, z):
            return (int(round(x / cell)), int(round(z / cell)))

        ka, kb = key(*a), key(*b)
        free_cache, height = {}, {}

        def free(k):
            if k not in free_cache:
                x, z = k[0] * cell, k[1] * cell
                if math.hypot(x - a[0], z - a[1]) < 9.0 or math.hypot(x - b[0], z - b[1]) < 10.0:
                    free_cache[k] = True
                else:
                    free_cache[k] = not self.is_blocked(x, z) and self.clear(x, z, 4.5, skip)
            return free_cache[k]

        def y(k):
            if k not in height:
                height[k] = float(self.d.terrain.natural_height(k[0] * cell, k[1] * cell))
            return height[k]

        heap = [(0.0, 0.0, ka)]
        best = {ka: 0.0}
        came = {}
        n = 0
        while heap and n < budget:
            _, g, k = heapq.heappop(heap)
            if k == kb:
                path = [k]
                while path[-1] in came:
                    path.append(came[path[-1]])
                path.reverse()
                return [a] + [(q[0] * cell, q[1] * cell) for q in path[1:-1]] + [b]
            if g > best.get(k, 1e18):
                continue
            n += 1
            for dx in (-1, 0, 1):
                for dz in (-1, 0, 1):
                    if dx == 0 and dz == 0:
                        continue
                    q = (k[0] + dx, k[1] + dz)
                    if not free(q):
                        continue
                    g2 = g + cell * math.hypot(dx, dz) + 9.0 * abs(y(q) - y(k))
                    if g2 < best.get(q, 1e18):
                        best[q] = g2
                        came[q] = k
                        heapq.heappush(heap, (g2 + cell * math.hypot(q[0] - kb[0], q[1] - kb[1]), g2, q))
        return None

    def connect_core(self, inner):
        ring_streets = [st for st in self.roads if st.name == "Ringstrasse"]
        self.gates = 0
        if not ring_streets:
            return
        cands = []
        for st in self.core_streets:
            for i in range(0, len(st.pts), 2):
                r = math.hypot(st.pts[i][0], st.pts[i][1])
                if r > 50.0:
                    cands.append((-r, len(cands), i, st))
        cands.sort(key=lambda c: (c[0], c[1]))
        ends = []
        for st in self.core_streets:
            for k, kk in ((0, 1), (len(st.pts) - 1, len(st.pts) - 2)):
                e = st.pts[k]
                t = (e - st.pts[kk]) / max(np.linalg.norm(e - st.pts[kk]), 1e-6)
                ends.append((-math.hypot(e[0], e[1]), len(ends), k, st, (float(t[0]), float(t[1]))))
        ends.sort(key=lambda c: (c[0], c[1]))
        starts = []
        for _, _, i, st, tangent in ends + [c + (None,) for c in cands]:
            if len(starts) >= 4:
                break
            p = st.pts[i]
            ang0 = math.atan2(p[1], p[0])
            if any(math.hypot(p[0] - a, p[1] - b) < 60.0 or abs((ang0 - c + math.pi) % (2 * math.pi) - math.pi) < 0.6 for a, b, c in starts):
                continue
            if tangent is not None:
                sx, sz = float(p[0]), float(p[1])
                out = (sx + tangent[0] * 8.0, sz + tangent[1] * 8.0)
            else:
                n = st.normals[i]
                facing = n[0] * math.cos(ang0) + n[1] * math.sin(ang0)
                if abs(facing) < 0.3:
                    continue
                sgn = 1.0 if facing > 0 else -1.0
                hw = st.width / 2 - 0.2
                sx, sz = p[0] + n[0] * hw * sgn, p[1] + n[1] * hw * sgn
                out = (sx + n[0] * sgn * 10.0, sz + n[1] * sgn * 10.0)
            if not self.clear(out[0], out[1], 3.5, (st,)):
                continue
            best = None
            for rs in ring_streets:
                dd = np.hypot(rs.pts[:, 0] - out[0], rs.pts[:, 1] - out[1])
                j = int(np.argmin(dd))
                if 3 <= j < len(rs.pts) - 3 and (best is None or dd[j] < best[0]):
                    best = (float(dd[j]), rs, j)
            if best is None:
                continue
            _, rs, j = best
            (ex, ez), ey = self._edge_toward(rs, j, out)
            path = self.route(out, (ex, ez), (st, rs))
            if path is None:
                continue
            pts = [(sx, sz)] + path[::2] + ([path[-1]] if len(path) % 2 == 0 else [])
            if self.road(pts, 8.0, ends=(float(st.y[i]), ey), name="Torstrasse", max_grade=0.11):
                starts.append((p[0], p[1], ang0))
        self.gates = len(starts)

    @staticmethod
    def _edge_toward(st, i, toward):
        n = st.normals[i]
        p = st.pts[i]
        sgn = 1.0 if (toward[0] - p[0]) * n[0] + (toward[1] - p[1]) * n[1] >= 0 else -1.0
        hw = st.width / 2 - 0.2
        return (p[0] + n[0] * hw * sgn, p[1] + n[1] * hw * sgn), float(st.y[i])

    def build_lanes(self):
        parents = list(self.roads)
        count = 0
        for pi, st in enumerate(parents):
            s = 30.0
            k = 0
            while s < st.length - 30.0:
                h = fixed_hash(self.d.id, "lane", pi, k)
                k += 1
                x, y, z, t = st.point(s)
                zone = self.zone(x, z)
                gap = {"dense": 44.0, "homes": 72.0, "works": 92.0, "hamlet": 180.0, "farm": 360.0}.get(zone, 0.0)
                if gap == 0.0:
                    s += 60.0
                    continue
                s += gap * (0.75 + (h % 50) / 100.0)
                side = 1 if (h >> 7) & 1 else -1
                nx, nz = -t[1] * side, t[0] * side
                hw = st.width / 2 - 0.2
                start = (x + nx * hw, z + nz * hw)
                length = {"dense": 140.0, "homes": 145.0, "works": 140.0}.get(zone, 180.0) * (0.7 + ((h >> 9) % 60) / 100.0)
                bend = ((h >> 15) % 61 - 30) / 100.0
                heading = math.atan2(nz, nx)
                pts = [start]
                px, pz = start
                travelled = 0.0
                while travelled < length:
                    heading += bend * 0.35
                    px, pz = px + math.cos(heading) * 20.0, pz + math.sin(heading) * 20.0
                    pts.append((px, pz))
                    travelled += 20.0
                arr = resample(pts, 4.0)
                stop = self.path_clear(arr, 3.5, skip_start=8.0, skip=(st,))
                stop = stop - 3 if stop < len(arr) else stop
                if stop * 4.0 < 40.0:
                    continue
                track = zone in ("hamlet", "farm")
                width = 6.0 if not track else 5.0
                material = self.plan.track_material if track else self.plan.lane_material
                self.road([tuple(p) for p in arr[:stop:3]] + [tuple(arr[stop - 1])], width, ends=(y, None), material=material,
                          curb=None if track else "flagstone", max_grade=0.12, name="Gasse", walls=not track)
                count += 1
        return count

    def fill(self):
        p = self.plan
        for ri, st in enumerate(self.roads):
            for side in (1, -1):
                s = 9.0
                k = 0
                while s < st.length - 9.0:
                    s1 = min(st.length - 9.0, s + 110.0)
                    x, _, z, t = st.point((s + s1) / 2)
                    zx, zz = x - t[1] * side * (st.width / 2 + 8.0), z + t[0] * side * (st.width / 2 + 8.0)
                    zone = self.zone(zx, zz)
                    h = fixed_hash(self.d.id, "lots", ri, side, k)
                    prefix = f"sp{ri}{'a' if side > 0 else 'b'}{k}_"
                    k += 1
                    if zone == "dense":
                        dense_floors = (4, 5, 5, 6) if (p.underground or p.fringe_style == "rural" and p.styles == ("rural",)) else (5, 6, 6, 7, 8)
                        frontage(self.d, st, side, s, s1, p.styles[h % len(p.styles)], p.uses, prefix, widths=(2, 3, 3, 4), depths=(3, 4, 5),
                                 floors=dense_floors, gap=0.15, balconies=bool(h & 16), awning=p.awning, sign=p.sign)
                    elif zone == "homes":
                        home_floors = (2, 3, 4) if p.home_styles[h % len(p.home_styles)] == "rural" else (4, 4, 5, 6)
                        frontage(self.d, st, side, s, s1, p.home_styles[h % len(p.home_styles)], p.home_uses, prefix, widths=(2, 3, 4),
                                 depths=(3, 4), floors=home_floors, gap=3.5 + (h >> 5) % 4, setback=1.2, awning=p.awning, sign=p.sign)
                    elif zone == "works":
                        frontage(self.d, st, side, s, s1, p.works_styles[h % len(p.works_styles)], p.works_uses, prefix, widths=(4, 5, 6),
                                 depths=(4, 5), floors=(2, 3, 4), gap=4.0, setback=2.0, hall=True, dormers=False, roof="gable")
                    elif zone == "hamlet":
                        frontage(self.d, st, side, s, s1, p.fringe_style, p.fringe_uses, prefix, widths=(2, 3), depths=(2, 3),
                                 floors=(2, 3, 3), gap=16.0 + (h >> 5) % 10, setback=3.0, dormers=False)
                    elif zone == "farm" and h % 3 == 0:
                        frontage(self.d, st, side, s, s1, p.fringe_style, p.fringe_uses, prefix, widths=(3, 4), depths=(3,),
                                 floors=(2, 2, 3), gap=52.0, setback=5.0, dormers=False)
                    s = s1

    def infill(self):
        p = self.plan
        if p.styles == ("rural",):
            return 0
        d = self.d
        step = 19.0
        added = 0
        cap = 550 if not p.underground else 320
        for gz in np.arange(-540.0, 540.0, step):
            for gx in np.arange(-720.0, 720.0, step):
                if added >= cap:
                    return added
                h = fixed_hash(d.id, "infill", int(gx), int(gz))
                x = float(gx + ((h % 100) / 100.0 - 0.5) * 6.0)
                z = float(gz + (((h >> 8) % 100) / 100.0 - 0.5) * 6.0)
                if self.zone(x, z) != "dense":
                    continue
                if self.is_blocked(x, z) or any(bool(wet(np.array([x]), np.array([z]))[0]) for wet in d.wet):
                    continue
                bw = (3, 3, 4)[(h >> 16) % 3]
                bd = (3, 4)[(h >> 19) % 2]
                W, D = bw * 3.0, bd * 3.0
                reach = max(W, D) * 0.58 + 1.2
                if not self.clear(x, z, reach):
                    continue
                yaw = ((h >> 21) % 4) * (math.pi / 2)
                c, s = math.cos(yaw), math.sin(yaw)
                cx = x - (c * W * 0.5 - s * D * 0.5)
                cz = z - (-s * W * 0.5 - c * D * 0.5)
                y = float(d.terrain.height(x, z))
                floors = (4, 5, 5, 6) if p.underground else (4, 5, 6, 6, 7)
                nf = floors[(h >> 23) % len(floors)]
                style = p.styles[(h >> 26) % len(p.styles)]
                use = p.uses[(h >> 29) % len(p.uses)]
                d.building(f"inf_{added}", cx, cz, yaw, bw, bd, nf, y, style, use,
                           doors=[("front", bw // 2, 0)], roof="flat" if p.underground else "gable",
                           balconies=bool(h & 32), dormers=not p.underground)
                added += 1
        return added

    def furnish_streets(self):
        if not self.plan.lamps and not self.plan.street_flora:
            return
        flora = self.plan.street_flora
        for idx, st in enumerate(self.roads):
            x, _, z, _ = st.point(st.length / 2)
            if st.width < 9.0 or self.zone(x, z) not in ("dense", "homes", "works"):
                continue
            s, k = 20.0, 0
            while s < st.length - 6.0:
                x, y, z, t = st.point(s)
                sd = 1 if k % 2 == 0 else -1
                nx, nz = -t[1] * sd, t[0] * sd
                d_edge = st.width / 2 - 0.9
                if self.plan.lamps:
                    self.d.lamp(x + nx * d_edge, z + nz * d_edge, math.atan2(-nx, -nz), y)
                if flora and s + 23.0 < st.length - 6.0:
                    fx, fy, fz, ft = st.point(s + 23.0)
                    fnx, fnz = -ft[1] * (-sd), ft[0] * (-sd)
                    fd = st.width / 2 - 0.85
                    kind = flora[(idx + k) % len(flora)]
                    self.d.prop(kind, fx + fnx * fd, fz + fnz * fd, math.atan2(ft[0], ft[1]), fy, "deco")
                s += 46.0
                k += 1

    def woods(self):
        d = self.d
        seed = fixed_hash(d.id, "woods") % 991
        step = 15.0
        gz, gx = np.meshgrid(np.arange(-HALF_Z * 0.97, HALF_Z * 0.97, step), np.arange(-HALF_X * 0.97, HALF_X * 0.97, step), indexing="ij")
        gx, gz = gx.ravel(), gz.ravel()
        hs = np.array([fixed_hash(d.id, "tree", int(a), int(b)) for a, b in zip(gx, gz)], dtype=np.int64)
        x = gx + (hs % 1000) / 1000.0 * step * 0.8
        z = gz + ((hs >> 10) % 1000) / 1000.0 * step * 0.8
        e, rn = edge(x, z), ring_radius(x, z)
        forest = fbm_2d(x, z, 210.0, 3, seed)
        pocket = fbm_2d(x, z, 68.0, 2, seed + 37)
        cut = max(12, int(28 / max(0.35, self.plan.tree_density)))
        want = ((e > 0.70) & (forest > -0.25)) | ((e > 0.55) & (forest > 0.15)) | ((rn > self.plan.homes_r) & (forest > 0.32))
        want |= (rn >= 115.0) & (rn <= self.plan.homes_r) & (pocket > 0.18)
        want &= (rn >= 115.0) & (e <= 0.97) & ((hs >> 20) % 100 >= cut)
        for wet in d.wet:
            want &= ~np.asarray(wet(x, z), dtype=bool)
        planted = 0
        kinds = self.plan.tree_kinds or ("tree_a", "tree_b", "tree_c")
        shrubs = self.plan.shrub_kinds or ()
        for i in np.nonzero(want)[0]:
            xi, zi, hi = float(x[i]), float(z[i]), int(hs[i])
            if self.plan.blocked is not None and self.plan.blocked(xi, zi):
                continue
            if self.clear(xi, zi, 2.9):
                if e[i] > 0.78 or (hi >> 24) % 100 < self.plan.conifers * 100:
                    kind = "conifer"
                else:
                    kind = kinds[(hi >> 24) % len(kinds)]
                tree(d, xi, zi, 0.9 + ((hi >> 27) % 6) * 0.12, kind=kind)
                planted += 1
            elif shrubs and self.clear(xi, zi, 1.7) and (hi >> 29) % 3 == 0:
                sk = shrubs[(hi >> 24) % len(shrubs)]
                sc = 0.85 + ((hi >> 27) % 5) * 0.12
                d.prop(sk, xi, zi, (hi % 628) / 100.0, None, "deco", (sc, sc, sc))
                planted += 1
        return planted

    def cavern_flora(self):
        d = self.d
        seed = fixed_hash(d.id, "cavern-flora") % 991
        step = 18.0
        gz, gx = np.meshgrid(np.arange(-HALF_Z * 0.88, HALF_Z * 0.88, step), np.arange(-HALF_X * 0.88, HALF_X * 0.88, step), indexing="ij")
        gx, gz = gx.ravel(), gz.ravel()
        hs = np.array([fixed_hash(d.id, "fungus", int(a), int(b)) for a, b in zip(gx, gz)], dtype=np.int64)
        x = gx + (hs % 1000) / 1000.0 * step * 0.8
        z = gz + ((hs >> 10) % 1000) / 1000.0 * step * 0.8
        rn = ring_radius(x, z)
        grove = fbm_2d(x, z, 95.0, 2, seed)
        want = (rn >= 92.0) & (edge(x, z) <= 0.88) & (grove > 0.08) & ((hs >> 20) % 100 >= 42)
        for wet in d.wet:
            want &= ~np.asarray(wet(x, z), dtype=bool)
        planted = 0
        for i in np.nonzero(want)[0]:
            xi, zi, hi = float(x[i]), float(z[i]), int(hs[i])
            if self.is_blocked(xi, zi):
                continue
            if self.clear(xi, zi, 3.0) and (hi >> 24) % 3 != 0:
                tree(d, xi, zi, 0.85 + ((hi >> 27) % 5) * 0.14, kind="mushroom_giant")
                planted += 1
            elif self.clear(xi, zi, 1.7):
                sc = 0.9 + ((hi >> 27) % 5) * 0.14
                d.prop("fungus_cluster", xi, zi, (hi % 628) / 100.0, None, "deco", (sc, sc, sc))
                planted += 1
        return planted

    def pillars(self):
        """Rock pillars from the cavern floor up into the roof, on a jittered grid clear of roads and houses."""
        d, step, planted = self.d, 170.0, 0
        for gz in np.arange(-HALF_Z * 0.9, HALF_Z * 0.9, step):
            for gx in np.arange(-HALF_X * 0.9, HALF_X * 0.9, step):
                h = fixed_hash(d.id, "pillar", int(gx), int(gz))
                x = float(gx + (h % 1000) / 1000.0 * step * 0.6)
                z = float(gz + ((h >> 10) % 1000) / 1000.0 * step * 0.6)
                if ring_radius(x, z) < 300.0 or edge(x, z) > 0.86 or (h >> 20) % 100 < 35:
                    continue
                radius = 6.0 + (h >> 24) % 5
                if self.is_blocked(x, z) or not self.clear(x, z, radius + 3.0):
                    continue
                y = float(d.terrain.height(x, z)) - 1.5
                top = float(self.plan.ceiling(np.array([x]), np.array([z]))[0]) + 3.0
                d.structure.cylinder("rock_dark", (x, y, z), radius, top - y, 12, top_radius=radius * 0.65)
                d.collider_cylinder(x, y, z, radius, top - y)
                d.keep_clear.append((x - radius - 2, z - radius - 2, x + radius + 2, z + radius + 2))
                planted += 1
        return planted


    def place_landmarks(self):
        kinds = self.plan.landmark_kinds
        target = int(self.plan.landmark_target)
        if not kinds or target <= 0:
            return 0
        from .landmarks import LANDMARK_RADIUS
        d = self.d
        placed = []
        for min_dist, step, edge_max in ((185.0, 115.0, 0.86), (125.0, 75.0, 0.90), (88.0, 55.0, 0.92)):
            if len(placed) >= target:
                break
            cands = []
            for gz in np.arange(-HALF_Z * 0.92, HALF_Z * 0.92, step):
                for gx in np.arange(-HALF_X * 0.92, HALF_X * 0.92, step):
                    h = fixed_hash(d.id, "lm", int(step), int(gx), int(gz))
                    x = float(gx + ((h % 1000) / 1000.0 - 0.5) * step * 0.72)
                    z = float(gz + (((h >> 10) % 1000) / 1000.0 - 0.5) * step * 0.72)
                    rn = float(ring_radius(x, z))
                    ev = float(edge(x, z))
                    if rn < 145.0 or ev > edge_max:
                        continue
                    cands.append((rn, h, x, z))
            cands.sort(key=lambda item: (item[0] > self.plan.homes_r, item[1]))
            for _, h, x, z in cands:
                if len(placed) >= target:
                    break
                if self.is_blocked(x, z):
                    continue
                if any(bool(wet(x, z)) for wet in d.wet):
                    continue
                if any((x - px) ** 2 + (z - pz) ** 2 < min_dist ** 2 for px, pz in placed):
                    continue
                kind = kinds[(h >> 18) % len(kinds)]
                rad = LANDMARK_RADIUS.get(kind, 6.5)
                if not self.clear(x, z, rad + 3.5):
                    continue
                y = float(d.terrain.height(x, z))
                sc = 0.88 + ((h >> 24) % 7) * 0.05
                if self.plan.underground and self.plan.ceiling is not None:
                    headroom = float(self.plan.ceiling(np.array([x]), np.array([z]))[0]) - y
                    if headroom < 26.0:
                        continue
                    sc = min(sc, (headroom - 4.0) / 36.0)
                yaw = ((h >> 20) % 628) / 100.0
                d.prop(kind, x, z, yaw, round(y, 2), "solid", (sc, sc, sc))
                d.collider_cylinder(x, y, z, rad * sc, 28.0 * sc)
                pad = rad * sc + 3.0
                d.keep_clear.append((x - pad, z - pad, x + pad, z + pad))
                placed.append((x, z))
        return len(placed)


def grow(d, plan):
    g = Grower(d, plan)
    g.build_network()
    lanes = g.build_lanes()
    landmarks = g.place_landmarks()
    before = len(d.buildings)
    g.fill()
    infilled = g.infill()
    g.furnish_streets()
    trees = (g.pillars() + g.cavern_flora()) if plan.underground else g.woods()
    return {"gates": getattr(g, "gates", 0), "arterials": len(g.arterials), "roads": len(g.roads), "lanes": lanes, "bridges": g.bridges,
            "landmarks": landmarks, "buildings": len(d.buildings) - before, "infill": infilled, "trees": trees}

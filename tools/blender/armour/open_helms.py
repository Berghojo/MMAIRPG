"""The women's heavy helms: forged from bevelled plates over a dark lining, with the whole face open, to go with armour that
shows skin. `Forged` is the shape of the skull (corners instead of a dome), `OpenParts` the kit: skull plates, layered brow,
hinged cheek pieces, lames at the nape, scrollwork, crest blades. Every helm has a build of its own."""
import math

import bpy  # noqa: F401 (makes bmesh and mathutils importable)
import bmesh
import mathutils
from face_helms import FaceParts
from heavy_helm import HALF_DEPTH, HALF_WIDTH, HeavyHelm, height
from helm_fittings import SKIN, ring
from mm_castings import casting
from mm_steam import hex_bolt
from plate_kit import frame, lathe, lifted, shell, sweep, tube
from relic_badges import badge, facing, horn, leaf_plate

BROW, FULL_TURN, MIDDLE = 0.100, 2 * math.pi, -0.008
"""Closer to the head than a closed helm: the game deepens open headgear together with the skull (`HeadDepth`)."""
WIDTH, FRONT, BACK = 0.955 * HALF_WIDTH, 0.83 * HALF_DEPTH, 0.77 * HALF_DEPTH
"""Half the opening as an angle by height."""
OPENING = ((-0.135, 0.70), (-0.060, 0.84), (0.020, 1.06), (BROW, 1.12))
LINING_EDGE = ((0.0, 0.000), (0.62, 0.008), (0.80, -0.050), (1.0, -0.060))


def along(stops, x):
    for (x0, y0), (x1, y1) in zip(stops, stops[1:]):
        if x <= x1:
            return y0 + (y1 - y0) * max(0.0, (x - x0) / (x1 - x0))
    return stops[-1][1]


def peaked(ends, middle, sharp=1.0):
    """A height that runs from `ends` to a point in the middle."""
    return lambda t: ends + (middle - ends) * max(0.0, 1.0 - abs(2 * t - 1)) ** sharp


def cast(model, name, slot, sculpture, place, size, lod, depth=1.0, mirrored=False):
    v, f = casting(sculpture, place, size, lod, depth, mirrored)
    bm = bmesh.new()
    points = [bm.verts.new(p) for p in v]
    for a, b, c in f:
        if bm.faces.get((points[a], points[b], points[c])) is None:
            bm.faces.new((points[a], points[b], points[c]))
    model.add(name, slot, [bm])


class Forged(HeavyHelm):
    """A skull of `sides` flat faces under a profile of straight stretches, leaning back by `lean` towards the top."""

    def __init__(self, sides, profile, corner_in_front=True, lean=0.0, keel=0.0):
        super().__init__(profile[-1][0])
        self.sides, self.profile, self.lean, self.keel = sides, profile, lean, keel
        self.turned = 0.0 if corner_in_front else math.pi / sides

    def middle(self, k):
        """Angle of the middle of face k."""
        return math.remainder((k + 0.5) * FULL_TURN / self.sides - self.turned, FULL_TURN)

    def place(self, a, y):
        step = FULL_TURN / self.sides
        r = along(self.profile, y) / math.cos((a + self.turned) % step - 0.5 * step)
        rise = max(y - BROW, 0.0)
        ridge = self.keel * max(0.0, 1.0 - abs(math.remainder(a, FULL_TURN)) / 0.42) * min(1.0, r)
        depth = FRONT if math.cos(a) > 0 else BACK
        return WIDTH * r * math.sin(a), height(y), MIDDLE + depth * r * math.cos(a) + ridge - self.lean * rise


class OpenParts(FaceParts):
    def lining(self):
        """What holds the plates and shows dark in their joints."""
        h = self.helm

        def bowl(u, v):
            k = v * (len(tops) - 1)
            i = min(int(k), len(tops) - 2)
            return self._skin(FULL_TURN * u - h.turned, tops[i] + (tops[i + 1] - tops[i]) * (k - i), 0.001)

        def guard(u, v):
            y = along(LINING_EDGE, abs(2 * u - 1))
            y += (BROW + 0.004 - y) * v
            side = along(OPENING, y) + 0.02
            return self._skin(side + (FULL_TURN - 2 * side) * u, y, 0.001)

        tops = [BROW] + [y for y, _ in h.profile if y > BROW + 0.004]
        tops[-1] -= 0.0005
        around = h.sides * (2 if h.sides < 8 and self.lod < 2 else 1)
        self.far(self.dark, [shell(bowl, around, len(tops) - 1, 0.003), shell(guard, (14, 14, 8)[self.lod], (2, 2, 1)[self.lod], 0.003)])

    def skull(self, slots=None, low=BROW + 0.012, high=None, gap=0.05, point=0.0, ribs=0.0052, rise=0.0055, split=None):
        """One plate per face, ribs over the corners; `split` cuts the plates in two rows, `point` lets them end in a peak."""
        h = self.helm
        high = high or h.top - 0.010
        half = math.pi / h.sides - gap
        rows = [(low, high)] if split is None or self.lod == 2 else [(low, split - 0.003), (split + 0.003, high)]
        for k in range(h.sides):
            a = h.middle(k)
            for row, (y0, y1) in enumerate(rows):
                slot = (slots or [self.metal])[(k + row) % len(slots or [1])]
                self.forged_plate(slot, a - half, a + half, y0, peaked(y1 - point, y1) if point else y1, rise=rise, grid=(3, 5) if split is None else (3, 4))
        if ribs and self.lod < 2:
            for k in range(h.sides):
                self.edge_line([(h.middle(k) - math.pi / h.sides, y) for y in (low - 0.010, 0.5 * (low + h.top), h.top - 0.003)], ribs, SKIN + 0.002, count=9)

    def brow(self, dip=0.022, point=0.040, arc=1.16, tall=0.024, sweep_up=0.012, slot=None):
        """Two layers: a broad brow that dips between the eyes and rises to a point, a narrower one on top of it."""
        def low(t):
            return BROW - 0.004 - dip * max(0.0, 1.0 - abs(2 * t - 1) / 0.32) + sweep_up * abs(2 * t - 1) ** 2

        def high(t):
            return low(t) + tall + dip * max(0.0, 1.0 - abs(2 * t - 1) / 0.32) + point * max(0.0, 1.0 - abs(2 * t - 1) / 0.40)

        self.forged_plate(slot or self.trim, -arc, arc, low, high, SKIN + 0.005, 0.0075, 0.10, (16, 4))
        if self.lod < 2:
            self.forged_plate(self.metal, -0.80 * arc, 0.80 * arc, lambda t: low(0.1 + 0.8 * t) + 0.007, lambda t: high(0.1 + 0.8 * t) - 0.007, SKIN + 0.0115, 0.0040, 0.10, (14, 3), everywhere=False)

    def cheeks(self, tip=-0.150, back=1.62, slot=None, inlay=None, notch=0.10, hinge=True):
        """Hinged cheek pieces: the front edge is cut back at the mouth, the lower end runs to a point."""
        def front(v):
            return along(OPENING, tip + (0.084 - tip) * v) + 0.03 + notch * max(0.0, 1.0 - abs(v - 0.42) / 0.20)

        def behind(v):
            return front(v) + (back - front(1.0)) * (0.10 + 0.90 * min(1.0, v / 0.62))

        for side in (-1, 1):
            def edges(lo, hi, side=side):
                return ((lambda v: side * lo(v)), (lambda v: side * hi(v))) if side > 0 else ((lambda v: side * hi(v)), (lambda v: side * lo(v)))

            left, right = edges(front, behind)
            self.forged_plate(slot or self.metal, left, right, tip, 0.084, SKIN + 0.002, 0.0060, 0.13, (6, 10))
            if self.lod == 2:
                continue
            left, right = edges(lambda v: front(0.16 + 0.70 * v) + 0.07, lambda v: behind(0.16 + 0.70 * v) - 0.07)
            self.forged_plate(inlay or self.trim, left, right, tip + 0.16 * (0.084 - tip), tip + 0.86 * (0.084 - tip), SKIN + 0.0075, 0.0030, 0.12, (4, 8), everywhere=False)
            if hinge:
                self.hinge(side, 1.44, 0.052, 0.024, 10, lift=0.010)

    def nape(self, rows=3, top=0.094, step=0.033, flare=0.017, point=0.020, slot=None):
        """Lames that overlap downwards and stand away from the neck, each cut to a point in the middle."""
        for k in range(rows):
            high, side = top - step * k, 1.62 + 0.13 * k

            def low(t, high=high):
                return high - step - 0.012 - point * (1.0 - abs(2 * t - 1))

            surface = self.forged_plate(slot or self.metal, side, FULL_TURN - side, low, high, SKIN + 0.003 + 0.45 * flare * k, 0.0045, 0.12, (8, 3), flare=flare)
            if self.lod < 2:
                self.add(self.trim, [sweep(0.0042, [lifted(*surface(j / 8, 0.0), 0.004) for j in range(9)], 5)])

    def scroll(self, a, y, size, side=1, turns=1.5, up=1, lift=SKIN + 0.0135, radius=0.0024, slot=None):
        """An engraved volute with a leaf at its root."""
        if self.lod == 2:
            return
        path, count = [], 15 if self.near else 9
        for k in range(count):
            t = k / (count - 1)
            r, w = size * (1.0 - 0.86 * t), FULL_TURN * turns * t
            path.append(self.helm.spot(side * (a + r * math.cos(w) / 0.115), y + up * r * math.sin(w), lift)[0])
        self.add(slot or self.trim, [sweep(radius, path, 4)])

    def blades(self, name, spots, width, slot=None, back=0.35, y=None):
        """Forged blades in a row over the crown, front to back: (angle over the crown, length)."""
        h, plates = self.helm, []
        for turn, length in spots if self.lod < 2 else spots[::2]:
            reach = max(h.profile[-1][1], 0.10)
            low = (y or h.top) - 0.055 * (1.0 - math.cos(turn))
            a = 0.0 if turn < 0 else math.pi
            root = self._skin(a, min(low, h.top - 0.004), 0.0)[0] if abs(turn) > 0.25 else (0.0, height(h.top) - 0.004, MIDDLE - h.lean * (h.top - BROW) + 0.05 * reach)
            lean = -math.sin(turn) - back
            plates.append(leaf_plate(root, (0, root[1] + length * math.cos(turn) * 0.9, root[2] + length * lean), width, (1, 0, 0), 0.009, 0.22))
        self.model.add(name, slot or self.trim, plates)

    def on_brow(self, sculpture, size, y=0.150, lift=0.004, slot=None, depth=0.9):
        point, normal = self.helm.spot(0.0, y, lift)
        cast(self.model, "brow_" + sculpture, slot or self.trim, sculpture, _upright(point, normal), size, self.lod, depth)

    def wings(self, size, y=0.105, a=1.42, back=0.62, slot=None):
        """Steel feathers that sweep back from both temples."""
        if self.lod == 2:
            return
        for side in (-1, 1):
            point, _ = self.helm.spot(side * a, y, 0.010)
            outward = mathutils.Vector((side * 0.92, 0.10, 0.38)).normalized()
            across = mathutils.Vector((side * (1.0 - back) * 0.6, 0.30, -back - 0.3))
            across = (across - outward * across.dot(outward)).normalized()
            up = outward.cross(across) * side
            cast(self.model, f"wing_{'l' if side > 0 else 'r'}", slot or self.trim, "wing", (point, (across * side, up, outward)), size, self.lod, 1.0, side < 0)


def _upright(point, normal):
    n = mathutils.Vector((normal[0], 0.35 * normal[1], normal[2])).normalized()
    across = mathutils.Vector((0, 1, 0)).cross(n).normalized()
    return point, (across, n.cross(across), n)


def chimneys(parts):
    lod = parts.lod
    for side in (-1, 1):
        parts.far(parts.trim, [sweep(0.016, [(side * 0.070, height(0.150), -0.060), (side * 0.096, height(0.235), -0.076), (side * 0.100, height(0.300), -0.086)], 8 if lod < 2 else 5),
                               tube(0.022, -0.008, 0.012, 9 if lod < 2 else 5, 0.0, frame((side * 0.100, height(0.296), -0.086), (0, 1, -0.1)))])


def raised_visor(parts, half=0.62, low=0.120, tall=0.112, lean=0.060, slits=2, window="GLOW", slot=None):
    """The face plate pushed up onto the forehead: a folded wedge with glowing slits, a rolled rim and its two arms."""
    h, lod = parts.helm, parts.lod

    def wedge(u, v, out=0.0):
        s = 2 * u - 1
        fold = 0.026 * (1.0 - abs(s)) * (1.0 - 0.5 * v)
        a = s * half
        x = WIDTH * 1.06 * math.sin(a) / math.cos(0.5 * a) * (1.0 + 0.14 * v - 0.10 * v * v)
        lip = 0.010 * max(0.0, 1.0 - abs(v - 0.30) / 0.14)
        z = MIDDLE + FRONT * math.cos(a) + 0.016 + fold + lip + lean * math.sin(2.1 * v) - h.lean * tall * v
        normal = (0.75 * s / max(abs(s), 1e-6) * min(1.0, abs(s) * 9), -0.30, 1.0)
        return lifted((x, height(low) + tall * v, z), normal, out), normal

    def corner(s, v):
        """The upper corners are cut off, the lower edge dips to a point."""
        return v * (1.0 - 0.20 * max(0.0, abs(s) - 0.62) / 0.38) - 0.10 * (1.0 - abs(s)) * (1.0 - v)

    def plate(u, v, out=0.0):
        return wedge(u, corner(2 * u - 1, v), out)

    parts.far(slot or parts.metal, [shell(plate, (8, 8, 4)[lod], (8, 6, 3)[lod], 0.006)])
    for k in range(slits if lod < 2 else 1):
        for s in (0.08, 0.56):
            v0 = 0.50 + 0.17 * k
            parts.far(window, [shell(lambda u, v: plate(s + 0.36 * u, v0 + (0.09 if slits > 1 else 0.16) * v, 0.0052), 2, 1, 0.0022)])
    if lod == 2:
        return
    edge = [plate(k / 10, 0.0, 0.003)[0] for k in range(11)] + [plate(1.0, k / 4, 0.003)[0] for k in range(1, 5)] + [plate(1 - k / 10, 1.0, 0.003)[0] for k in range(1, 11)] + [plate(0.0, 1 - k / 4, 0.003)[0] for k in range(1, 4)]
    parts.add(parts.trim, [sweep(0.0050, edge, 5, closed=True), sweep(0.0040, [plate(0.5, k / 5, 0.006)[0] for k in range(6)], 5)])
    if parts.near:
        parts.add(parts.trim, [bolt for s in (0.10, 0.26, 0.74, 0.90) for bolt in hex_bolt(*plate(s, 0.18, 0.006), 0.0052, 0.004, False)])
    for side in (-1, 1):
        parts.add(parts.metal, [sweep(0.0080, [plate(0.5 + side * 0.49, 0.40)[0], h.spot(side * 1.00, 0.128, 0.020)[0], h.spot(side * 1.44, 0.058, 0.020)[0]], 6)])


def plume_of(parts, slot="CLOTH2"):
    """Three rows of feathers that spread to both sides."""
    count = (9, 5, 3)[parts.lod]
    feathers = []
    for side in (-1, 0, 1) if parts.lod < 2 else (0,):
        for k in range(count):
            t = (k + (0.5 if side else 0.0)) / count
            root = (side * 0.005, height(0.258 - 0.10 * t * t), 0.046 - 0.186 * t)
            length = 1.0 if not side else 0.86
            feathers.append(leaf_plate(root, (side * 0.034, root[1] + (0.110 - 0.055 * t) * length, root[2] - (0.075 + 0.040 * t) * length), 0.022, (1, 0, 0), 0.012, 0.35))
    parts.model.add("plume", slot, feathers)


def antlers_of(parts, slot="LEATHER"):
    lod, antlers = parts.lod, []
    for s in (-1, 1):
        antlers += horn([(s * 0.085, 0.160, 0.0), (s * 0.150, 0.225, -0.015), (s * 0.170, 0.310, -0.005), (s * 0.140, 0.390, 0.010)], 0.016, 7 if lod < 2 else 3)
        if lod < 2:
            antlers += horn([(s * 0.155, 0.245, -0.012), (s * 0.205, 0.285, 0.010), (s * 0.225, 0.335, 0.020)], 0.011, 6)
            antlers += horn([(s * 0.165, 0.320, -0.004), (s * 0.200, 0.360, -0.020), (s * 0.205, 0.405, -0.022)], 0.009, 5)
    parts.model.add("antlers", slot, antlers)


def spikes_round(parts, spots, y=0.122, slot=None):
    """A crown standing on the brow, each blade with a smaller one laid on it: (angle, height, width)."""
    for layer, (name, share) in enumerate((("spikes", 1.0), ("spike_ridges", 0.62))):
        if layer and parts.lod == 2:
            return
        plates = []
        for a, tall, wide in spots if parts.lod < 2 else spots[::2]:
            root, normal = parts.helm.spot(a, y, SKIN + 0.007 + 0.005 * layer)
            plates.append(leaf_plate(root, (root[0] * (1.0 + 0.12 * share), root[1] + tall * share, root[2] * (1.0 + 0.08 * share)), wide * (0.5 if layer else 1.0), (normal[0], 0.0, normal[2]), 0.006, 0.10))
        parts.model.add(name, (slot or parts.trim) if not layer else parts.metal, plates)


def erzbischof(model, lod):
    """A bishop's mitre in steel: a tall split point, lion on the brow, a crown of blades."""
    parts = OpenParts(model, lod, Forged(8, ((-0.170, 1.0), (0.105, 1.02), (0.165, 0.96), (0.230, 0.60), (0.292, 0.05)), lean=0.10, keel=0.010))
    parts.lining()
    parts.skull(["METAL", "CLOTH2"], split=0.182)
    parts.brow(point=0.020)
    parts.cheeks(inlay="CLOTH2")
    parts.nape()
    parts.on_brow("lion", 0.096, 0.150, 0.012)
    spikes_round(parts, [(s * a, tall, 0.015) for a, tall in ((0.50, 0.075), (0.80, 0.115), (1.12, 0.085), (1.50, 0.060)) for s in (-1, 1)])
    for side in (-1, 1):
        parts.scroll(1.20, -0.020, 0.020, side)
        parts.scroll(1.00, -0.076, 0.015, side, up=-1)


def schmiedefuerst(model, lod):
    """A furnace door as visor, pushed up under a stepped iron roof with two chimneys."""
    parts = OpenParts(model, lod, Forged(6, ((-0.170, 1.0), (0.112, 1.02), (0.170, 0.94), (0.176, 0.80), (0.214, 0.62), (0.222, 0.03)), False))
    parts.lining()
    parts.skull(split=0.170, rise=0.0075)
    raised_visor(parts, slits=3)
    chimneys(parts)
    parts.cheeks(tip=-0.118, notch=0.04, inlay=parts.dark, hinge=False)
    parts.nape(2, step=0.038, flare=0.020, point=0.0)
    for side in (-1, 1):
        parts.temple(side)
        parts.louvres(side * 2.62, 0.158, 3, 0.20)
    parts.rivets([(-3.05, 0.108), (-1.25, 0.108)], 9, SKIN + 0.004, 0.0062)
    parts.rivets([(3.05, 0.108), (1.25, 0.108)], 9, SKIN + 0.004, 0.0062)


def admiral(model, lod):
    """A figurehead: a sharp keel, wings from the temples and a plume."""
    parts = OpenParts(model, lod, Forged(8, ((-0.170, 1.0), (0.105, 1.02), (0.160, 0.95), (0.215, 0.66), (0.262, 0.10)), lean=0.16, keel=0.020))
    parts.lining()
    parts.skull(point=0.020)
    parts.brow(dip=0.030, point=0.060)
    parts.cheeks(inlay="CLOTH2", hinge=False)
    parts.nape(3, flare=0.019)
    parts.wings(0.225, y=0.098)
    plume_of(parts)
    if lod < 2:
        point, _ = parts.helm.spot(0.0, 0.128, 0.013)
        model.add("helm_anchor", "TRIM", badge("admiral", facing(point, (0, 0.35, 1)), 0.040, lod))
        for side in (-1, 1):
            parts.hinge(side, 1.42, 0.074, 0.026, 8, lift=0.010)
            parts.scroll(1.16, -0.030, 0.019, side)


def schrottbaron(model, lod):
    """Beaten together from whatever lay about: no two plates alike."""
    parts = OpenParts(model, lod, Forged(7, ((-0.170, 1.0), (0.120, 1.05), (0.186, 1.00), (0.202, 0.70), (0.208, 0.03)), False))
    h = parts.helm
    parts.lining()
    half = math.pi / h.sides
    for k, (slot, low, high, tilt, rise) in enumerate((("METAL", 0.106, 0.196, 0.0, 0.006), ("TRIM", 0.098, 0.188, 0.012, 0.010), ("METAL", 0.112, 0.200, -0.010, 0.005), ("LEATHER", 0.100, 0.184, 0.008, 0.008),
                                                       ("METAL", 0.108, 0.198, -0.012, 0.011), ("TRIM", 0.110, 0.190, 0.006, 0.005), ("METAL", 0.098, 0.200, -0.008, 0.008))):
        a = h.middle(k)
        parts.forged_plate(slot, a - half * 1.02, a + half * 1.02, lambda t, low=low, tilt=tilt: low + tilt * (t - 0.5), lambda t, high=high, tilt=tilt: high - tilt * (t - 0.5), rise=rise, grid=(4, 4))
        if parts.near:
            parts.rivets([(a - half * 0.80, low + 0.012), (a + half * 0.80, low + 0.012)], 3, SKIN + rise + 0.003, 0.0060)
            parts.rivets([(a - half * 0.80, high - 0.012), (a + half * 0.80, high - 0.012)], 2, SKIN + rise + 0.003, 0.0060)
    raised_visor(parts, 0.50, 0.112, 0.074, 0.034, 1)
    parts.cheeks(tip=-0.128, notch=0.13, inlay=parts.dark)
    parts.nape(2, step=0.038, point=-0.010, slot="LEATHER")
    parts.lamp(-1, radius=0.029)
    if lod < 2:
        parts.dial(1.02, 0.158, 0.022, lift=SKIN + 0.012)
        parts.pipe([(1.70, 0.060), (2.10, 0.120), (2.60, 0.150), (3.05, 0.070)], 0.0085, 0.016)
    parts.blades("scrap_comb", [(-0.55, 0.050), (0.0, 0.074), (0.50, 0.058), (0.95, 0.066)], 0.024, "METAL")


def uhrwerkmonarch(model, lod):
    """The crowned clock: ten narrow plates like the case of a watch, a gear as crown."""
    parts = OpenParts(model, lod, Forged(10, ((-0.170, 1.0), (0.110, 1.02), (0.168, 0.93), (0.214, 0.66), (0.240, 0.26), (0.244, 0.03)), False))
    parts.lining()
    parts.skull(["METAL", "METAL", "CLOTH2"], gap=0.035, ribs=0.0040)
    parts.brow(dip=0.014, point=0.014, tall=0.028)
    parts.cheeks(tip=-0.138, inlay="CLOTH2")
    parts.nape()
    spikes_round(parts, [(s * a, tall, 0.013) for a, tall in ((0.52, 0.066), (0.90, 0.104), (1.36, 0.080)) for s in (-1, 1)])
    point, normal = parts.helm.spot(0.0, 0.158, 0.008)
    model.add("brow_clock", "TRIM", badge("uhrwerkmonarch", facing(point, (0, 0.35, 1)), 0.054, lod))
    for side in (-1, 1):
        parts.scroll(1.18, -0.030, 0.018, side)


def hueter(model, lod):
    """Layered like bark and leaves, with antlers."""
    parts = OpenParts(model, lod, Forged(8, ((-0.170, 1.0), (0.105, 1.02), (0.165, 0.94), (0.225, 0.58), (0.270, 0.05)), lean=0.12, keel=0.012))
    h = parts.helm
    parts.lining()
    parts.skull(point=0.030, ribs=0.0)
    for k in range(h.sides if lod < 2 else 0):
        a = h.middle(k) - math.pi / h.sides
        if abs(math.remainder(a, FULL_TURN)) > 0.2:
            parts.forged_plate("CLOTH", a - 0.30, a + 0.30, 0.108, peaked(0.112, 0.200, 0.8), SKIN + 0.006, 0.0045, 0.14, (6, 4), everywhere=False)
    parts.brow(dip=0.026, point=0.070, slot="TRIM")
    parts.cheeks(tip=-0.156, notch=0.06, inlay="CLOTH")
    parts.nape(3, flare=0.020, point=0.026)
    antlers_of(parts)
    for side in (-1, 1):
        parts.scroll(1.12, -0.040, 0.017, side, up=-1)


def reaktorkoloss(model, lod):
    """A pressure vessel: stepped rings, a bolted porthole over the brow, hoses to the temples."""
    parts = OpenParts(model, lod, Forged(8, ((-0.170, 1.0), (0.112, 1.03), (0.160, 1.00), (0.166, 0.86), (0.204, 0.74), (0.210, 0.56), (0.234, 0.40), (0.238, 0.03)), False))
    parts.lining()
    parts.skull(high=0.160, ribs=0.0, rise=0.008)
    if lod < 2:
        parts.skull(low=0.170, high=0.204, ribs=0.0, slots=["LEATHER", "METAL"])
        for y, radius in ((0.163, 0.0065), (0.207, 0.0060)):
            parts.edge_line([(-math.pi, y), (0.0, y), (math.pi, y)], radius, SKIN + 0.003, count=24)
    port = frame((0, height(0.182), 0.146), (0, 0.55, 1))
    segments = (22, 14, 8)[lod]
    model.add("porthole", "GLOW", lathe([(0, -0.010), (0.040, -0.010), (0.038, 0.010), (0.026, 0.018), (0, 0.022)], segments, port, False))
    for side in (-1, 1):
        parts.lamp(side, 1.10, 0.150)
        parts.temple(side)
    parts.cheeks(tip=-0.112, notch=0.02, inlay=parts.dark, hinge=False)
    parts.nape(2, step=0.038, point=0.0)
    if lod < 2:
        parts.brow(dip=0.0, point=0.0, tall=0.022)
        parts.add("TRIM", [ring(0.058, 0.037, -0.030, 0.014, 18 if lod == 0 else 11, port)])
        parts.add("METAL", [bolt for k in range(8) for bolt in hex_bolt(tuple(port @ mathutils.Vector((0.048 * math.cos(0.785 * k), 0.048 * math.sin(0.785 * k), 0.013))), (0, 0.55, 1), 0.0056, 0.005, False)])
        for side in (-1, 1):
            parts.add("LEATHER", [sweep(0.0090, [tuple(port @ mathutils.Vector((side * 0.052, 0.010, -0.006))), parts.helm.spot(side * 0.72, 0.176, 0.030)[0], parts.helm.spot(side * 1.55, 0.120, 0.034)[0], parts.helm.spot(side * 1.62, 0.060, 0.012)[0]], 7)])


def great(model, lod):
    """The bull: a square brow, horns, plates bolted on."""
    parts = OpenParts(model, lod, Forged(8, ((-0.170, 1.0), (0.110, 1.03), (0.172, 0.98), (0.208, 0.70), (0.222, 0.03)), False), "PRIMARY", "ACCENT", "STRAP")
    parts.lining()
    parts.skull(split=0.166, rise=0.0070)
    parts.brow(dip=0.016, point=0.024, tall=0.030)
    parts.cheeks(tip=-0.136, inlay="STRAP")
    parts.nape()
    parts.on_brow("bull", 0.088, 0.158, 0.012)
    horns = []
    for s in (-1, 1):
        horns += horn([(s * 0.104, 0.150, 0.010), (s * 0.150, 0.166, 0.018), (s * 0.182, 0.204, 0.028), (s * 0.186, 0.256, 0.040)], 0.021, (9, 7, 4)[lod])
    model.add("horns", "ACCENT", horns)
    if lod < 2:
        for side in (-1, 1):
            parts.scroll(1.18, -0.030, 0.019, side)


def knight(model, lod):
    """Night steel: six long faces swept back to a point, a row of blades over the crown, wings and a skull."""
    parts = OpenParts(model, lod, Forged(6, ((-0.170, 1.0), (0.105, 1.02), (0.165, 0.90), (0.225, 0.52), (0.268, 0.05)), lean=0.26, keel=0.010), "PRIMARY", "ACCENT", "STRAP")
    parts.lining()
    parts.skull(split=0.178, point=0.012)
    parts.brow(dip=0.032, point=0.024)
    parts.cheeks(tip=-0.162, notch=0.13, inlay="STRAP")
    parts.nape(3, flare=0.022, point=0.030)
    parts.on_brow("skull", 0.076, 0.150, 0.010)
    parts.wings(0.180, back=0.80)
    parts.blades("crest", [(0.30, 0.085), (0.62, 0.100), (0.94, 0.095), (1.26, 0.080)], 0.019)


RELICS = {"erzbischof": erzbischof, "schmiedefuerst": schmiedefuerst, "admiral": admiral, "schrottbaron": schrottbaron,
          "uhrwerkmonarch": uhrwerkmonarch, "hueter": hueter, "reaktorkoloss": reaktorkoloss}
CLASSIC = {"helm_great_open": great, "helm_knight_open": knight}

"""The women's heavy helms: the bowl and the cheek plates of a war helm with the whole face open, to go with armour that shows skin.
Every one has a brow of its own: a cast lion, a raised welding visor, wings, a clock crown ... The castings are in ../castings."""
import math

import bpy  # noqa: F401 (makes bmesh and mathutils importable)
import bmesh
import mathutils
from face_helms import FaceParts, PotHelm, Smooth
from heavy_helm import DiverHelm, HeavyHelm, Z, height
from helm_fittings import SKIN, ring
from mm_castings import casting
from mm_steam import hex_bolt
from plate_kit import frame, lathe, lifted, shell, sweep, tube
from relic_badges import badge, facing, horn, leaf_plate

BROW, FULL_TURN, MIDDLE = 0.100, 2 * math.pi, -0.008
"""Half the opening as an angle by height: wide at the eyes, closing along the jaw."""
WIDE = ((-0.130, 0.62), (-0.090, 0.72), (-0.040, 0.90), (0.030, 1.04), (BROW, 1.08))
SLENDER = ((-0.130, 0.86), (-0.060, 0.98), (0.030, 1.10), (BROW, 1.14))
"""Lower edge by the way round the head: 0 = nape, 1 = beside the face."""
JAW_LINE = ((0.0, -0.006), (0.40, 0.004), (0.66, 0.010), (0.84, -0.098), (1.0, -0.116))
SHORT = ((0.0, 0.004), (0.40, 0.010), (0.68, 0.014), (0.86, -0.066), (1.0, -0.080))


def along(stops, x):
    for (x0, y0), (x1, y1) in zip(stops, stops[1:]):
        if x <= x1:
            t = max(0.0, (x - x0) / (x1 - x0))
            return y0 + (y1 - y0) * t * t * (3 - 2 * t)
    return stops[-1][1]


def cast(model, name, slot, sculpture, place, size, lod, depth=1.0, mirrored=False):
    v, f = casting(sculpture, place, size, lod, depth, mirrored)
    bm = bmesh.new()
    points = [bm.verts.new(p) for p in v]
    for a, b, c in f:
        if bm.faces.get((points[a], points[b], points[c])) is None:
            bm.faces.new((points[a], points[b], points[c]))
    model.add(name, slot, [bm])


def slender(helm):
    """Closer to the head than a closed helm: the game deepens open headgear together with the skull (`HeadDepth`)."""
    wide = helm.place

    def place(a, y):
        x, high, z = wide(a, y)
        return x * 0.965, high, MIDDLE + (z - Z) * (0.84 if z > Z else 0.78)
    helm.place = place
    return helm


class OpenParts(FaceParts):
    def __init__(self, model, lod, helm, *slots):
        super().__init__(model, lod, slender(helm), *slots)

    def open_bowl(self, opening=WIDE, lower=JAW_LINE, edge=0.0058):
        """Skull bowl, cheek plates and nape in one line, framed by one rolled edge that runs round the face."""
        h, near = self.helm, self.near

        def bowl(u, v):
            a = FULL_TURN * u
            return self._skin(a, BROW + (h.top - 0.0004 - BROW) * math.sin(0.5 * math.pi * v))

        def guard(u, v):
            low = along(lower, abs(2 * u - 1))
            y = low + (BROW + 0.004 - low) * v
            side = along(opening, y)
            return self._skin(side + (FULL_TURN - 2 * side) * u, y)

        self.far(self.metal, [shell(bowl, (44, 24, 12)[self.lod], (9, 5, 3)[self.lod], 0.005), shell(guard, (36, 20, 10)[self.lod], (8, 4, 2)[self.lod], 0.005)])
        if self.lod == 2:
            return
        n, m = (36, 6) if near else (18, 3)
        side = along(opening, BROW)
        loop = [guard(k / n, 0.0) for k in range(n + 1)] + [guard(1.0, (k + 1) / m) for k in range(m)]
        loop += [self._skin(-side + 2 * side * (k + 1) / (n // 2), BROW) for k in range(n // 2 - 1)] + [guard(0.0, 1 - k / m) for k in range(m)]
        self.add(self.trim, [sweep(edge, [lifted(p, normal, 0.002) for p, normal in loop], 6 if near else 5, closed=True)])
        for side in (-1, 1):
            self.edge_line([(side * 1.25, 0.106), (side * 2.2, 0.100), (side * math.pi, 0.098)], 0.0095, count=12)
            self.rivets([(side * 1.40, 0.088), (side * 3.05, 0.080)], 7)

    def comb(self, front=0.176, back=0.112, radius=0.0085):
        """A ridge over the crown from the forehead to the nape."""
        if self.lod < 2:
            top = self.helm.top - 0.004
            for a, low in ((0.0, front), (math.pi, back)):
                self.edge_line([(a, low), (a, 0.5 * (low + top)), (a, top)], radius, count=8)

    def _skin(self, a, y):
        point, normal = self.helm.at(a, y)
        return lifted(point, normal, SKIN), normal

    def brow_ridge(self, reach=0.020, tall=0.030, arc=1.05, slot=None):
        """A thick ledge over the eyes that throws a shadow on the open face."""
        def ledge(u, v):
            a = (2 * u - 1) * arc
            point, normal = self._skin(a, BROW + tall * v)
            return lifted(point, normal, 0.002 + reach * max(math.cos(a / arc * 1.45), 0.0) * (1.0 - v) ** 1.4), normal
        self.far(slot or self.trim, [shell(ledge, (18, 10, 6)[self.lod], (4, 2, 1)[self.lod], 0.005)])

    def on_brow(self, sculpture, size, y=0.150, lift=-0.006, slot=None, depth=0.9):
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


def raised_visor(parts, half=0.56, low=0.128, tall=0.105, lean=0.052, window="GLOW"):
    """The face plate pushed up onto the forehead: it stands off the bowl and still glows behind its slit."""
    h, lod = parts.helm, parts.lod

    def plate(u, v):
        a = (2 * u - 1) * half
        point, normal = parts._skin(a, low)
        return (point[0] * (1.0 + 0.10 * v), point[1] + tall * v, point[2] + 0.014 + lean * math.sin(math.pi * 0.62 * v)), (0.6 * math.sin(a), -0.25, math.cos(a))

    def slit(u, v):
        point, normal = plate(0.16 + 0.68 * u, 0.52 + 0.20 * v)
        return lifted(point, normal, 0.0055), normal

    parts.far(parts.metal, [shell(plate, (12, 8, 4)[lod], (6, 3, 2)[lod], 0.007)])
    parts.far(window, [shell(slit, (8, 5, 2)[lod], 1, 0.002)])
    if lod < 2:
        edge = [plate(k / 10, 0.0)[0] for k in range(11)] + [plate(1.0, k / 4)[0] for k in range(1, 5)] + [plate(1 - k / 10, 1.0)[0] for k in range(1, 11)] + [plate(0.0, 1 - k / 4)[0] for k in range(1, 4)]
        parts.add(parts.trim, [sweep(0.0055, edge, 5, closed=True)])
        parts.add(parts.metal, [sweep(0.0075, [plate(0.5 + side * 0.48, 0.35)[0], h.spot(side * 1.02, 0.120, 0.018)[0], h.spot(side * 1.40, 0.062, 0.012)[0]], 6) for side in (-1, 1)])


def plume_of(parts, slot="CLOTH2"):
    count = (9, 5, 3)[parts.lod]
    feathers = []
    for k in range(count):
        t = k / (count - 1)
        root = (0, height(0.250 - 0.10 * t * t), 0.050 - 0.180 * t)
        feathers.append(leaf_plate(root, (0, root[1] + 0.105 - 0.055 * t, root[2] - 0.075 - 0.040 * t), 0.026, (1, 0, 0), 0.016, 0.35))
    parts.model.add("plume", slot, feathers)


def antlers_of(parts, slot="LEATHER"):
    lod, antlers = parts.lod, []
    for s in (-1, 1):
        antlers += horn([(s * 0.085, 0.160, 0.0), (s * 0.150, 0.225, -0.015), (s * 0.170, 0.310, -0.005), (s * 0.140, 0.390, 0.010)], 0.016, 7 if lod < 2 else 3)
        if lod < 2:
            antlers += horn([(s * 0.155, 0.245, -0.012), (s * 0.205, 0.285, 0.010), (s * 0.225, 0.335, 0.020)], 0.011, 6)
            antlers += horn([(s * 0.165, 0.320, -0.004), (s * 0.200, 0.360, -0.020), (s * 0.205, 0.405, -0.022)], 0.009, 5)
    parts.model.add("antlers", slot, antlers)


def spikes_round(parts, spots, y=0.118, slot=None):
    """A crown standing on the brow: (angle, height, width) per spike."""
    plates = []
    for a, tall, wide in spots if parts.lod < 2 else spots[::2]:
        root, normal = parts.helm.spot(a, y, SKIN + 0.004)
        plates.append(leaf_plate(root, (root[0] * 1.10, root[1] + tall, root[2] * 1.06), wide, (normal[0], 0.0, normal[2]), 0.007, 0.05))
    parts.model.add("spikes", slot or parts.trim, plates)


def erzbischof(model, lod):
    parts = OpenParts(model, lod, Smooth(0.262, 2.0, 1.8))
    parts.open_bowl()
    parts.brow_ridge()
    parts.on_brow("lion", 0.105, 0.156, 0.002)
    spikes_round(parts, [(s * a, tall, 0.014) for a, tall in ((0.62, 0.085), (0.86, 0.110), (1.10, 0.085)) for s in (-1, 1)])
    if lod < 2:
        parts.comb(0.190)
        parts.ribs(6, 0.130, 0.240, 0.0040)


def schmiedefuerst(model, lod):
    parts = OpenParts(model, lod, HeavyHelm())
    parts.open_bowl(lower=SHORT)
    raised_visor(parts)
    chimneys(parts)
    parts.comb(0.215)
    for side in (-1, 1):
        parts.temple(side)


def admiral(model, lod):
    parts = OpenParts(model, lod, Smooth(0.258, 2.0, 1.8))
    parts.open_bowl(SLENDER)
    parts.brow_ridge(0.026, 0.024)
    parts.wings(0.205)
    plume_of(parts)
    if lod < 2:
        point, _ = parts.helm.spot(0.0, 0.152, 0.010)
        model.add("helm_anchor", "TRIM", badge("admiral", facing(point, (0, 0.5, 1)), 0.046, lod))
        for side in (-1, 1):
            parts.hinge(side, 1.42, 0.080, 0.026, 8)


def schrottbaron(model, lod):
    parts = OpenParts(model, lod, PotHelm())
    parts.open_bowl(lower=((0.0, 0.010), (0.40, -0.006), (0.70, 0.012), (0.86, -0.092), (1.0, -0.080)), edge=0.0066)
    parts.lamp(-1, radius=0.031)
    raised_visor(parts, 0.44, 0.118, 0.070, 0.030)
    if lod < 2:
        parts.edge_line([(-math.pi, 0.176), (0.0, 0.184), (math.pi, 0.176)], 0.0085, count=26)
        parts.dial(1.70, 0.070, 0.024)
        parts.rivets([(-2.9, 0.120), (-1.3, 0.128)], 6)
        parts.rivets([(2.9, 0.120), (1.3, 0.128)], 6)


def uhrwerkmonarch(model, lod):
    parts = OpenParts(model, lod, Smooth(0.250))
    parts.open_bowl(SLENDER)
    parts.brow_ridge(0.014, 0.028)
    spikes_round(parts, [(a, 0.066 + 0.044 * (1 - abs(k % 2)), 0.015) for k, a in enumerate((-2.2, -1.65, -1.12, -0.62, 0.62, 1.12, 1.65, 2.2))])
    parts.comb(0.195)
    point, normal = parts.helm.spot(0.0, 0.155, 0.012)
    model.add("brow_clock", "TRIM", badge("uhrwerkmonarch", facing(point, (0, 0.35, 1)), 0.058, lod))
    if lod < 2:
        for side in (-1, 1):
            parts.hinge(side, 1.45, 0.060, 0.034, 12)


def hueter(model, lod):
    parts = OpenParts(model, lod, Smooth(0.268, 2.0, 1.8))
    parts.open_bowl(lower=((0.0, -0.020), (0.40, 0.006), (0.70, 0.002), (0.86, -0.128), (1.0, -0.078)))
    parts.brow_ridge(0.016, 0.034)
    antlers_of(parts)
    if lod < 2:
        parts.comb(0.130)
        green = []
        for k in range(9):
            a = -1.6 + 0.4 * k
            point, normal = parts.helm.spot(a, 0.138 + 0.014 * (k % 2), 0.008)
            green.append(leaf_plate(point, (point[0] * 1.06 + 0.012 * math.copysign(1, a), point[1] + (0.046 if k % 2 else -0.030), point[2] * 1.05), 0.015, normal, 0.005, 0.10))
        model.add("leaves", "CLOTH", green)


def reaktorkoloss(model, lod):
    parts = OpenParts(model, lod, DiverHelm())
    parts.open_bowl(lower=SHORT)
    parts.comb(0.215, radius=0.0110)
    port = frame((0, height(0.196), 0.166), (0, 0.55, 1))
    segments = (22, 14, 8)[lod]
    model.add("porthole", "GLOW", lathe([(0, -0.010), (0.044, -0.010), (0.042, 0.010), (0.028, 0.018), (0, 0.022)], segments, port, False))
    for side in (-1, 1):
        parts.lamp(side, 1.10, 0.158)
        parts.temple(side)
    if lod < 2:
        parts.add("TRIM", [ring(0.062, 0.041, -0.014, 0.014, 18 if lod == 0 else 11, port)])
        parts.add("METAL", [sweep(0.0085, [tuple(port @ mathutils.Vector((side * 0.056, 0, 0))), parts.helm.spot(side * 0.80, 0.130, 0.016)[0], parts.helm.spot(side * 1.40, 0.062, 0.012)[0]], 6) for side in (-1, 1)])
        parts.add("METAL", [bolt for k in range(8) for bolt in hex_bolt(tuple(port @ mathutils.Vector((0.052 * math.cos(0.785 * k), 0.052 * math.sin(0.785 * k), 0.013))), (0, 0.55, 1), 0.0056, 0.005, False)])


def great(model, lod):
    parts = OpenParts(model, lod, Smooth(0.246), "PRIMARY", "ACCENT", "STRAP")
    parts.open_bowl()
    parts.brow_ridge()
    parts.on_brow("bull", 0.092, 0.150, 0.002)
    for side in (-1, 1):
        parts.lamp(side, 1.18, 0.150, 0.022, 0.036)
    if lod < 2:
        parts.comb(0.195)
        parts.edge_line([(-3.14, 0.190), (0.0, 0.200), (3.14, 0.190)], 0.0060, count=26)
        parts.rivets([(-2.9, 0.120), (-1.3, 0.124)], 6)
        parts.rivets([(2.9, 0.120), (1.3, 0.124)], 6)


def knight(model, lod):
    parts = OpenParts(model, lod, Smooth(0.262, 2.0, 1.7), "PRIMARY", "ACCENT", "STRAP")
    parts.open_bowl(SLENDER, ((0.0, -0.024), (0.35, 0.000), (0.66, 0.006), (0.86, -0.134), (1.0, -0.086)))
    parts.brow_ridge(0.022, 0.026)
    parts.on_brow("skull", 0.082, 0.150, 0.0)
    parts.wings(0.170, back=0.80)
    parts.comb(0.190)
    if lod < 2:
        parts.ribs(6, 0.130, 0.240, 0.0040)


RELICS = {"erzbischof": erzbischof, "schmiedefuerst": schmiedefuerst, "admiral": admiral, "schrottbaron": schrottbaron,
          "uhrwerkmonarch": uhrwerkmonarch, "hueter": hueter, "reaktorkoloss": reaktorkoloss}
CLASSIC = {"helm_great_open": great, "helm_knight_open": knight}

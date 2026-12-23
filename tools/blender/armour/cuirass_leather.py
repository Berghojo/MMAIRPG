import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, frame, lathe, lifted, rivet, shell, surface_rim, sweep, torso_normal, torso_point, box, rotate

LODS = [
    {"across": 12, "along": 7, "rim": 5, "rivets": True, "strap": 14, "gauge": 20},
    {"across": 8, "along": 4, "rim": 3, "rivets": False, "strap": 8, "gauge": 12},
    {"across": 5, "along": 2, "rim": 0, "rivets": False, "strap": 0, "gauge": 0},
]

PECTORAL_TOP, PECTORAL_BOTTOM = 0.175, -0.025
BELLY_TOP, BELLY_BOTTOM = -0.035, -0.24
BACK_TOP, BACK_BOTTOM = 0.145, -0.035
PLATE = 0.0045
BASE_LIFT = 0.015
FLANK_START, FLANK_TOP, FLANK_TOP_LIFT, FLANK_LIFT = 0.70, 0.135, -0.004, 0.002
LAME_STARTS = (0.0, 0.28, 0.56)
LAME_LENGTH = 0.44


def pectoral(side):
    def surface(u, v):
        cut = 0.14 * u * u + 0.12 * (1 - u) ** 2
        vv = v * (1.0 - cut) + cut
        a = side * (0.08 + 0.76 * u)
        keel = 0.005 * math.sin(math.pi * u) * math.sin(math.pi * vv)
        return torso_point(a, PECTORAL_TOP + (PECTORAL_BOTTOM - PECTORAL_TOP) * vv, BASE_LIFT + keel), torso_normal(a)
    return surface


def lame(centre, half, index, top, bottom):
    w0 = LAME_STARTS[index]
    w1 = min(1.0, w0 + LAME_LENGTH)

    def surface(u, v):
        a = centre + half * (2 * u - 1)
        w = w0 + (w1 - w0) * v
        return torso_point(a, top + (bottom - top) * w, BASE_LIFT - 0.002 + 0.0035 * index + 0.0025 * math.sin(math.pi * u)), torso_normal(a)
    return surface


def back_plate(u, v):
    q = (2 * u - 1) ** 2
    vv = v * (1 - 0.22 * q) + 0.22 * q
    a = math.pi + 0.8 * (2 * u - 1)
    return torso_point(a, BACK_TOP + (BACK_BOTTOM - BACK_TOP) * vv, BASE_LIFT + 0.004 * math.sin(math.pi * u)), torso_normal(a)


def flank(side):
    """Laced leather side panel: tucked under both plates and lying on the body along its upper edge."""
    def surface(u, v):
        a = side * (FLANK_START + (math.pi - 2 * FLANK_START) * u)
        dip = 0.050 * math.sin(math.pi * u)
        y = FLANK_TOP - dip * (1 - v) + (BELLY_BOTTOM - FLANK_TOP) * v
        settled = min(1.0, v / 0.35)
        return torso_point(a, y, FLANK_TOP_LIFT + (FLANK_LIFT - FLANK_TOP_LIFT) * settled), torso_normal(a)
    return surface


def edge(surface, v, count, lift):
    path = []
    for k in range(count + 1):
        point, normal = surface(k / count, v)
        path.append(lifted(point, normal, lift))
    return path


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim, straps = [], [], []
    surfaces = [pectoral(1.0), pectoral(-1.0), back_plate]
    for i in range(3):
        surfaces.append(lame(0.0, 0.95, i, BELLY_TOP, BELLY_BOTTOM))
        surfaces.append(lame(math.pi, 0.95, i, BELLY_TOP, BELLY_BOTTOM))
    for surface in surfaces:
        plates.append(shell(surface, d["across"], d["along"] if surface in surfaces[:3] else 2, PLATE))
        if d["rim"]:
            trim.append(sweep(0.003, edge(surface, 1.0, d["across"], PLATE + 0.001), d["rim"]))
            if surface in surfaces[:2]:
                trim.append(sweep(0.0032, edge(surface, 0.0, d["across"], PLATE + 0.001), d["rim"]))
        if d["rivets"]:
            for u in (0.08, 0.92):
                point, normal = surface(u, 0.5)
                trim.append(rivet(lifted(point, normal, PLATE), normal, 0.0034))
    model.add("plates", "PRIMARY", plates)
    for side in (1.0, -1.0):
        straps.append(shell(flank(side), d["across"], d["along"], 0.003))
    if not d["rim"]:
        model.add("straps", "STRAP", straps)
        return
    spine = []
    for k in range(9):
        point, normal = back_plate(0.5, 0.04 + 0.92 * k / 8)
        spine.append(lifted(point, normal, 0.006))
    trim.append(sweep(0.0055, spine, 5))
    for sx in (1.0, -1.0):
        for y in (-0.075, -0.17):
            path = [torso_point(sx * (0.90 + (math.pi - 1.8) * k / 10), y, BASE_LIFT - 0.002) for k in range(11)]
            straps.append(sweep(0.006, path, 4))
            mid = torso_point(sx * math.pi / 2, y, BASE_LIFT + 0.003)
            trim.append(box((0, 0, 0), (0.009, 0.009, 0.0025), 0.0008, 1, frame(mid, torso_normal(sx * math.pi / 2))))
    if d["gauge"]:
        at = frame(torso_point(0.0, 0.055, BASE_LIFT + 0.004), torso_normal(0.0))
        trim.append(lathe([(0.020, 0.0), (0.024, 0.004), (0.024, 0.009), (0.018, 0.009), (0.018, 0.004)], d["gauge"], at))
        trim.append(lathe([(0.0, 0.0), (0.019, 0.0), (0.019, 0.002), (0.0, 0.002)], d["gauge"], at))
        model.add("dial", "GLOW", [lathe([(0.0, 0.004), (0.0175, 0.004), (0.0175, 0.0065), (0.0, 0.008)], d["gauge"], at)])
    model.add("trim", "ACCENT", trim)
    model.add("straps", "STRAP", straps)


if __name__ == "__main__":
    finish("cuirass_leather", LODS, build)

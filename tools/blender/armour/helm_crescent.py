"""The Sichelkessel set's open helm: ribbed bowl, short peak, three flared neck rows and a brass half moon."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, lifted, rotate, shell, sweep, translate
from mm_kit import blade  # noqa: E402, plate_kit adds its folder to the path

LODS = [{"round": 32, "rows": 8, "trim": 6, "moon": 18, "ribs": 8}, {"round": 20, "rows": 5, "trim": 4, "moon": 9, "ribs": 4},
        {"round": 12, "rows": 3, "trim": 0, "moon": 5, "ribs": 0}]
HALF_WIDTH, HALF_DEPTH, RIM_Y, HEIGHT, Z = 0.118, 0.136, 0.108, 0.112, -0.004
FACE_OPENING = 1.02
NECK_ROWS = 3
MOON_CENTRE = (0.0, 0.222, Z + HALF_DEPTH + 0.012)
MOON_RADIUS, MOON_SHIFT, MOON_TIP = 0.066, 0.018, math.radians(52)


def rim_height(a):
    return RIM_Y + 0.016 * math.cos(a)


def bowl(u, v):
    a, lift = 2 * math.pi * u, 0.5 * math.pi * v
    puff = math.cos(lift) ** 0.66
    point = (HALF_WIDTH * puff * math.sin(a), rim_height(a) + (HEIGHT - 0.016 * math.cos(a) * v) * math.sin(lift), Z + HALF_DEPTH * puff * math.cos(a))
    return point, (math.sin(a) * math.cos(lift), math.sin(lift) + 0.05, math.cos(a) * math.cos(lift))


def flared(a, y, grow):
    return ((HALF_WIDTH + grow) * math.sin(a), y, Z + (HALF_DEPTH + grow) * math.cos(a))


def peak(u, v):
    a = (2 * u - 1) * 0.98
    reach = 0.004 + 0.036 * v * math.cos(a * 1.35) ** 0.6
    x, _, z = flared(a, 0.0, reach)
    return (x, rim_height(a) + 0.004 - 0.016 * v, z), (0.0, 1.0, 0.0)


def neck_row(k):
    first, last = FACE_OPENING + 0.05 * k, 2 * math.pi - FACE_OPENING - 0.05 * k

    def surface(u, v):
        a = first + (last - first) * u
        y = rim_height(a) + 0.006 - 0.036 * k - 0.046 * v
        return flared(a, y, 0.005 + 0.013 * k + 0.021 * v), (math.sin(a), 0.4, math.cos(a))
    return surface


def edge_of(surface, v, count, lift):
    return [lifted(*surface(k / count, v), lift) for k in range(count + 1)]


def cheek_flap(side):
    def surface(u, v):
        a = side * (FACE_OPENING - 0.02 + 0.20 * v)
        x, y, z = flared(a, rim_height(a) + 0.004 - 0.040 * u, 0.010 + 0.030 * (1.0 - v) + 0.010 * u)
        return (x, y, z), (math.sin(a) * 0.4, 0.0, 1.0)
    return surface


def half_moon(steps):
    tip = (MOON_RADIUS * math.cos(MOON_TIP), MOON_RADIUS * math.sin(MOON_TIP))
    inner_radius = math.hypot(tip[0], tip[1] - MOON_SHIFT)
    inner_tip = math.atan2(tip[1] - MOON_SHIFT, tip[0])
    outer = [(MOON_RADIUS * math.cos(a), MOON_RADIUS * math.sin(a)) for a in spread(MOON_TIP, -math.pi - MOON_TIP, steps)]
    inner = [(inner_radius * math.cos(a), MOON_SHIFT + inner_radius * math.sin(a)) for a in spread(-math.pi - inner_tip, inner_tip, steps)]
    return outer + inner[1:-1]


def spread(start, end, steps):
    return [start + (end - start) * k / steps for k in range(steps + 1)]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    rows = [shell(neck_row(k), d["round"], 2 if lod == 0 else 1, 0.005) for k in range(NECK_ROWS)]
    flaps = [shell(cheek_flap(side), 2, 3 if lod < 2 else 1, 0.004) for side in (-1, 1)]
    model.add("bowl", "PRIMARY", [shell(bowl, d["round"], d["rows"], 0.005), shell(peak, 14 if lod < 2 else 6, 3 if lod < 2 else 1, 0.005)] + rows + flaps)
    moon = blade(half_moon(d["moon"]), (), 0.0035, translate(*MOON_CENTRE) @ rotate(-8, "X") @ rotate(90, "Y"))
    model.add("moon", "ACCENT", [moon])
    if not d["trim"]:
        return
    trims = [sweep(0.0042, edge_of(neck_row(k), 1.0, d["round"], 0.003), d["trim"]) for k in range(NECK_ROWS)]
    trims.append(sweep(0.0050, edge_of(peak, 1.0, 16, 0.002), d["trim"]))
    trims.append(sweep(0.0055, edge_of(bowl, 0.0, d["round"], 0.005), d["trim"]))
    for k in range(d["ribs"]):
        u = (k + 0.5) / d["ribs"]
        trims.append(sweep(0.0030, [lifted(*bowl(u, v / 8 * 0.96), 0.005) for v in range(9)], d["trim"]))
    top = translate(0.0, RIM_Y + HEIGHT, Z) @ rotate(-90, "X")
    trims.append(lathe([(0.0, 0.0), (0.026, 0.0), (0.026, 0.006), (0.016, 0.010), (0.014, 0.022), (0.008, 0.028), (0.0, 0.028)], 12, top))
    trims.append(box((0.0, MOON_CENTRE[1] - MOON_RADIUS + 0.004, Z + HALF_DEPTH - 0.004), (0.011, 0.016, 0.018), 0.003, 1))
    model.add("trim", "ACCENT", trims)
    for side in (-1.0, 1.0):
        cord = [(side * 0.092, 0.050, 0.060), (side * 0.082, -0.010, 0.070), (side * 0.056, -0.062, 0.082), (0.0, -0.092, 0.088)]
        model.add("cord_left" if side > 0 else "cord_right", "CLOTH", [sweep(0.0040, cord, 5)])


if __name__ == "__main__":
    finish("helm_crescent", LODS, build)

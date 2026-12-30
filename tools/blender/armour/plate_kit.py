import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))

from mm_kit import Model, arguments, blade, box, frame, lathe, new_scene, preview, reference_body, limb_normal, limb_point, rotate, save_and_export, scale, shell, sweep, translate, tube  # noqa: E402,F401

OUT_DIR = os.environ.get("MM_OUT_DIR") or os.path.join(HERE, "..", "..", "..", "assets", "models", "armour")


class Dome:
    """Ellipsoid patch: o outward, y up, z forward; ph runs round y from o towards z, th from the top."""

    def __init__(self, centre, outward, radii, up=(0.0, 1.0, 0.0), forward=(0.0, 0.0, 1.0)):
        self.c, self.r, self.y, self.z = centre, radii, up, forward
        self.o = (outward, 0.0, 0.0) if isinstance(outward, (int, float)) else outward

    def at(self, th, ph):
        st, ct, sp, cp = math.sin(th), math.cos(th), math.sin(ph), math.cos(ph)
        a, b, c = self.r[0] * st * cp, self.r[1] * ct, self.r[2] * st * sp
        p = tuple(self.c[k] + self.o[k] * a + self.y[k] * b + self.z[k] * c for k in range(3))
        n = tuple(self.o[k] * st * cp / self.r[0] + self.y[k] * ct / self.r[1] + self.z[k] * st * sp / self.r[2] for k in range(3))
        return p, n


def lifted(point, normal, amount):
    length = math.sqrt(sum(c * c for c in normal)) or 1.0
    return tuple(p + n / length * amount for p, n in zip(point, normal))


def rivet(position, normal, radius, segments=6):
    return lathe([(0, 0), (radius, 0), (radius * 0.92, radius * 0.35), (radius * 0.6, radius * 0.72), (0, radius * 0.85)],
                 segments, frame(position, normal), rounded=True)


def surface_rim(surface, v, count, lift, radius, segments):
    path = []
    for k in range(count + 1):
        point, normal = surface(k / count, v)
        path.append(lifted(point, normal, lift))
    return sweep(radius, path, segments)


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def finish(name, lods, build, previews=None):
    new_scene(len(lods))
    for lod in range(len(lods)):
        build(lod)
    save_and_export(os.path.join(OUT_DIR, name + ".blend"), os.path.join(OUT_DIR, name + ".mmm"))


TORSO_RADIUS = 0.16


def torso_point(angle, y, height):
    r = TORSO_RADIUS + height
    return (r * math.sin(angle), y, r * math.cos(angle))


def torso_normal(angle):
    return (math.sin(angle), 0.0, math.cos(angle))

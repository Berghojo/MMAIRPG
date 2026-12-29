"""Heavy cloth for the titans: gathered folds laid onto an authored garment shape, and how freely each point hangs.

A garment is a function shape(u, v) -> point with v running from the held edge (0) to the hem (1). `drape` returns
another such function, so traces, ornaments and hems follow the folds.
"""

import math

from mathutils import Vector
from mathutils.kdtree import KDTree

TAU = math.tau
STEP = 0.004
GRIPPED = 0.9
LOOSE = 3.0


def ease(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def hem_axis(shape, v, closed):
    count = 12
    ring = [Vector(shape(k / count if closed else 0.04 + 0.92 * k / (count - 1), v)) for k in range(count)]
    return sum(ring, Vector()) / count


def drape(shape, folds, depth, closed=False, start=0.0, lean=0.42, phase=0.0, centre=None, slack=0.5):
    """Gathered cloth: `folds` rounded tubes with narrow valleys, `depth` metres high at the hem.

    Neighbours differ in width and height, every third one only opens further down, all of them roll over to one
    side, and drag lines run between them. Folds begin at v = `start`; `centre` is a point inside the garment.
    """
    folds = max(1, round(folds))
    middle = 0.62
    inside = Vector(centre) if centre is not None else (hem_axis(shape, middle, True) if closed else Vector((0, 0, hem_axis(shape, middle, False).z)))

    def frame(u, v):
        if closed:
            left, right = Vector(shape((u - STEP) % 1.0, v)), Vector(shape((u + STEP) % 1.0, v))
        else:
            left, right = Vector(shape(max(0.0, u - STEP), v)), Vector(shape(min(1.0, u + STEP), v))
        across = right - left
        down = Vector(shape(u, min(1.0, v + STEP))) - Vector(shape(u, max(0.0, v - STEP)))
        n = across.cross(down)
        return across.normalized() if across.length > 1e-7 else Vector((1, 0, 0)), n.normalized() if n.length > 1e-9 else Vector((0, 0, 1))

    sample = Vector(shape(0.5, middle))
    outward = 1 if frame(0.5, middle)[1].dot(sample - inside) > 0 else -1

    def draped(u, v):
        q = Vector(shape(u % 1.0 if closed and u != 1.0 else u, v))
        fall = ease((v - start) / max(0.05, 1 - start))
        reach = max(0.0, (v - start) / max(0.05, 1 - start)) ** 0.75
        if reach <= 0:
            return tuple(q)
        drift = 0.20 * math.sin(TAU * 2 * u + phase + 1.6 * v) + 0.13 * math.sin(TAU * 5 * u + 2.1 * phase - 2.2 * v)
        at = u * folds + drift * (1 if closed else math.sin(math.pi * u)) * slack * 2
        k = math.floor(at)
        t = at - k
        k = k % folds if closed else k
        late = 0.42 if k % 3 == 1 else 0.10 if k % 3 == 0 else 0.0
        size = (0.80 + 0.26 * math.sin(k * 2.399 + phase)) * ease((v - start - late * (1 - start)) / (0.55 * (1 - start)) + 0.12)
        tube = math.sin(math.pi * t) ** 0.72 if 0 < t < 1 else 0.0
        crease = 0.13 * math.sin(TAU * (t * 2 + v * 3 + k * 0.37)) * tube * fall
        across, n = frame(u, v)
        roll = lean * math.sin(TAU * t) * (1 if math.sin(k * 1.7 + phase) > -0.35 else -1)
        swing = 0.16 * math.sin(v * 5.3 + k * 1.9 + phase) * tube
        q += n * outward * depth * reach * (size * (tube + crease) - 0.42)
        q += across * depth * reach * size * (roll + swing)
        q.z += depth * 0.30 * fall * v ** 6 * (tube * size - 0.4)
        return tuple(q)

    return draped


class Hanging:
    """Remembers how many metres of cloth hang freely above each point, for the wind in the engine."""

    def __init__(self):
        self.points = []

    def add(self, faces, held):
        """`faces`: grids of points (rows from the held edge to the hem); above v = `held` the cloth lies still."""
        for grid in faces:
            rows, column = len(grid) - 1, len(grid[0]) // 2
            lengths = [0.0]
            for j in range(rows):
                lengths.append(lengths[-1] + sum((grid[j + 1][i] - grid[j][i]).length for i in (column // 2, column, column + column // 2)) / 3)
            still = lengths[min(rows, round(held * rows))]
            self.points += [(q.copy(), max(0.0, lengths[j] - still)) for j, row in enumerate(grid) for q in row]

    def transform(self, first, matrix):
        size = matrix.to_scale().length / math.sqrt(3)
        self.points[first:] = [(matrix @ q, free * size) for q, free in self.points[first:]]

    def weigh(self, parts):
        """Writes the free length onto every vertex; what is sewn onto a cloth goes along with it."""
        if not any(free > 0 for _, free in self.points):
            return
        tree = KDTree(len(self.points))
        for k, (q, _) in enumerate(self.points):
            tree.insert(q, k)
        tree.balance()
        for bm in parts.values():
            layer = bm.verts.layers.float.new("_HANG")
            for vert in bm.verts:
                _, k, distance = tree.find(vert.co)
                vert[layer] = self.points[k][1] * (1 - ease((distance - GRIPPED) / (LOOSE - GRIPPED)))

"""Cloth that really hangs: a garment is laid out as a grid, falls in Blender's cloth simulation and is read back as a shape.

`settle` takes a shape(u, v) like `drape` and returns another one, so sheets, hems, traces and ornaments follow the
folds. The simulation runs at human size, because the settings of the solver are made for it.
"""

import math

import bpy
import numpy as np
from mathutils import Vector

HUMAN = 1 / 27.0
FRAMES = 45


def grid_of(shape, cols, rows, closed):
    us = [k / cols if closed else k / (cols - 1) for k in range(cols)]
    return np.array([[tuple(shape(u, r / (rows - 1))) for u in us] for r in range(rows)], float)


def mesh_of(name, grid, closed):
    rows, cols = grid.shape[:2]
    faces = [(r * cols + c, r * cols + (c + 1) % cols, (r + 1) * cols + (c + 1) % cols, (r + 1) * cols + c)
             for r in range(rows - 1) for c in range(cols if closed else cols - 1)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(p) for p in (grid * HUMAN).reshape(-1, 3)], [], faces)
    made = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(made)
    return made


def calmed(grid, closed, passes=4):
    """Rounds the sharpest creases, which a sheet with a thickness cannot follow."""
    for _ in range(passes):
        left, right = np.roll(grid, 1, axis=1), np.roll(grid, -1, axis=1)
        if not closed:
            left[:, 0], right[:, -1] = grid[:, 0], grid[:, -1]
        up, down = np.vstack((grid[:1], grid[:-1])), np.vstack((grid[1:], grid[-1:]))
        grid = grid * 0.5 + (left + right) * 0.175 + (up + down) * 0.075
    return grid


def read(grid, closed):
    """Smooth surface through the settled points."""
    rows, cols = grid.shape[:2]

    def weights(t):
        return (0.5 * (-t + 2 * t * t - t ** 3), 0.5 * (2 - 5 * t * t + 3 * t ** 3), 0.5 * (t + 4 * t * t - 3 * t ** 3), 0.5 * (t ** 3 - t * t))

    def shape(u, v):
        x = (u % 1.0) * cols if closed else min(1.0, max(0.0, u)) * (cols - 1)
        y = min(1.0, max(0.0, v)) * (rows - 1)
        i, j = min(int(x), cols - 1 if closed else cols - 2), min(int(y), rows - 2)
        out = np.zeros(3)
        for a, wa in enumerate(weights(y - j)):
            r = min(rows - 1, max(0, j + a - 1))
            for b, wb in enumerate(weights(x - i)):
                c = (i + b - 1) % cols if closed else min(cols - 1, max(0, i + b - 1))
                out += wa * wb * grid[r, c]
        return tuple(out)

    return shape


def outwards(shape, closed, centre=None):
    """Returns q(u, v), n(u, v): the point and the direction that leads away from the inside of the garment (`centre`, or the middle of each ring)."""
    rings = [np.mean([shape(k / 24, v) for k in range(24)], axis=0) for v in np.linspace(0, 1, 13)]
    step = 0.004

    def frame(u, v):
        q = np.array(shape(u, v))
        across = np.array(shape(u + step, v) if closed or u < 0.5 else shape(u, v)) - np.array(shape(u, v) if closed or u < 0.5 else shape(u - step, v))
        w = min(v, 1 - step)
        down = np.array(shape(u, w + step)) - np.array(shape(u, w))
        n = np.cross(across, down)
        n /= max(np.linalg.norm(n), 1e-9)
        inside = rings[round(v * 12)] if centre is None else np.array(centre)
        return q, n if n.dot(q - inside) > 0 else -n

    return frame


def gathered(shape, folds, closed, held, tubes=9, centre=None):
    """The same garment with more cloth across: uneven folds, `folds` metres deep at the hem and about `tubes` across, are cut in, so nothing gets longer."""
    frame = outwards(shape, closed, centre)
    counts = [tubes * share if not closed else round(tubes * share) for share in (1.0, 14 / 9, 23 / 9)]

    def fuller(u, v):
        q, n = frame(u, v)
        waves = sum(math.sin(math.tau * k * u + shift) * high for k, shift, high in zip(counts, (0.4, 2.1, 4.0), (0.4, 0.55, 0.35)))
        return q + n * waves * folds * max(0.0, v - held)

    return fuller


def petticoat(shape, top, low, closed=False, centre=None):
    """A stiff form inside the garment, `top` metres below it at the held edge and `low` at the hem: the cloth falls over it and keeps its cut."""
    frame = outwards(shape, closed, centre)

    def under(u, v):
        q, n = frame(u, v)
        return q - n * (top + (low - top) * v)

    return under


def settle(shape, cols, rows, over=(), closed=False, folds=1.0, holds=0.0, held=0.0, wind=(0, 0, 0), stiff=0.6, frames=FRAMES, held_edges=0.0, grips=None, tubes=9, centre=None, calm=4):
    """Lets the garment fall. `over` are shapes (function, closed) it may not pass, `folds` the depth of the extra cloth at the hem, `held` the share of v that stays
    where it was cut, `holds` how firmly the rest remembers the cut, `held_edges` the same for the two front edges,
    `grips` (u, v) the same for any other place, `calm` how often the creases are rounded afterwards."""
    scene = bpy.context.scene
    around = list(scene.collection.objects)
    grid = grid_of(gathered(shape, folds, closed, held, tubes, centre), cols, rows, closed)
    cloth = mesh_of("garment", grid, closed)
    group = cloth.vertex_groups.new(name="held")
    for r in range(rows):
        v = r / (rows - 1)
        for c in range(cols):
            edge = 0.0 if closed else max(0.0, 1 - min(c, cols - 1 - c) / 2)
            grip = 1.0 if v <= held + 1e-6 else max(holds * (1 - 0.6 * v), held_edges * edge)
            if grips:
                grip = max(grip, grips(c / cols if closed else c / (cols - 1), v))
            group.add([r * cols + c], grip, "REPLACE")
    blocks = []
    for body, turned in over:
        block = mesh_of("body", grid_of(body, 48, 24, turned), turned)
        push = block.modifiers.new("hit", "COLLISION")
        push.settings.thickness_outer = 0.012
        push.settings.cloth_friction = 6
        push.settings.use_culling = False
        blocks.append(block)
    made = cloth.modifiers.new("cloth", "CLOTH")
    how = made.settings
    how.quality = 8
    how.mass = 0.35
    how.tension_stiffness = how.compression_stiffness = 40
    how.shear_stiffness = 5
    how.bending_stiffness = stiff
    how.air_damping = 1.4
    how.vertex_group_mass = "held"
    how.pin_stiffness = 1.0
    how.use_dynamic_mesh = False
    made.collision_settings.distance_min = 0.012
    made.collision_settings.use_self_collision = False
    made.point_cache.frame_start, made.point_cache.frame_end = 1, frames
    if any(wind):
        blow = bpy.data.objects.new("wind", None)
        scene.collection.objects.link(blow)
        blow.rotation_euler = Vector(wind).to_track_quat("Z", "Y").to_euler()
        with bpy.context.temp_override(object=blow, active_object=blow, selected_objects=[blow]):
            bpy.ops.object.forcefield_toggle()
        blow.field.type = "WIND"
        blow.field.strength = Vector(wind).length
        blow.field.noise = 0.0
    scene.frame_start, scene.frame_end = 1, frames
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
    seen = cloth.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
    fallen = np.array([v.co for v in seen.vertices], float).reshape(rows, cols, 3) / HUMAN
    for left in [o for o in scene.collection.objects if o not in around]:
        bpy.data.objects.remove(left, do_unlink=True)
    scene.frame_set(1)
    return read(calmed(fallen, closed, calm), closed)


def hang(shape, depth, closed=False, held=0.05, holds=0.02, held_edges=0.3, centre=None, over=(), frames=40, grips=None, tube=11.0, calm=4):
    """`settle` with a grid and folds that suit the size of the garment; `depth` is about the depth of its folds at the hem and `tube` the width of one in metres."""
    count = 40
    ring = [Vector(shape(k / count, 0.8)) for k in range(count + 1)]
    wide = sum((b - a).length for a, b in zip(ring, ring[1:]))
    line = [Vector(shape(0.5, k / count)) for k in range(count + 1)]
    long = sum((b - a).length for a, b in zip(line, line[1:]))
    cols, rows = min(150, max(18, round(wide / 0.45))), min(60, max(18, round(long / 0.7)))
    tubes = max(1.4, wide / tube)
    under = (petticoat(shape, 0.3 * depth, 1.1 * depth, closed, centre), closed)
    return settle(shape, cols, rows, [under, *over], closed=closed, folds=1.6 * depth, held=held, holds=holds, held_edges=held_edges, frames=frames,
                  grips=grips, tubes=round(tubes) if closed else tubes, centre=centre, calm=calm)

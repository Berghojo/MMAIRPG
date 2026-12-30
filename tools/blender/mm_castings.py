"""Cast badges for armour: sculptures by other authors (castings/README.md) set onto our own plates."""
import os

import numpy as np

_FILE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "castings", "castings.npz")
_ALL = {}


def casting(name, place, size, lod=0, depth=1.0, mirrored=False):
    """Points and triangles of `name`, `size` tall. place: (point, (across, along, outward)); `depth` flattens the relief."""
    if not _ALL:
        _ALL.update(np.load(_FILE))
    point, axes = place
    v, f = _ALL[f"{name}{lod}_v"].astype(float) * size, _ALL[f"{name}{lod}_f"]
    if mirrored:
        v, f = v * (-1.0, 1.0, 1.0), f[:, ::-1]
    return np.asarray(point, float) + v @ np.array([axes[0], axes[1], np.asarray(axes[2]) * depth], float), f

"""Writes the steam train, its doors, the station platform and the lift shaft (assets/models/env/transit/).

Run: python -I tools/author_transit_models.py
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mmworld import ENV_DIR, TEX_DIR  # noqa: E402
from mmworld.glb import write_glb  # noqa: E402
from mmworld.textures import write_material_textures  # noqa: E402
from mmworld import transit  # noqa: E402

OUT = os.path.join(ENV_DIR, "transit")


def main():
    tex = write_material_textures(TEX_DIR)
    models = {
        "train.glb": transit.train(),
        "train_doors.glb": transit.train_doors(),
        "station_platform.glb": transit.station_platform(),
        "lift_shaft.glb": transit.lift_shaft(),
    }
    for name, mesh in models.items():
        tris = write_glb(os.path.join(OUT, name), mesh, TEX_DIR, tex)
        print(f"{name}: {tris} Dreiecke")


if __name__ == "__main__":
    main()

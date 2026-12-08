"""Builds the hand-laid districts (tools/districts/<id>.py) into glTF meshes, kit modules and scene.json.

Run: python -I tools/author_districts.py [district ...]   (default: all)
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mmworld.scene import write_kit  # noqa: E402

DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")


def main():
    args = sys.argv[1:]
    no_kit = "--no-kit" in args
    wanted = [a for a in args if a != "--no-kit"] or DISTRICTS
    import importlib
    for name in wanted:
        t0 = time.time()
        mod = importlib.import_module(f"districts.{name}")
        district = mod.build()
        stats = district.write()
        print(f"{name}: {len(district.buildings)} Gebaeude, {len(district.instances)} Module, {len(district.nodes)} Wegpunkte, "
              f"Dreiecke {stats}, Wachstum {getattr(district, 'sprawl', None)}, {time.time() - t0:.1f} s")
    if not no_kit:
        print(f"Baukasten: {write_kit()} Module")


if __name__ == "__main__":
    main()

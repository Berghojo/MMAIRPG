"""Builds the hand-authored districts (tools/districts/<id>.py) into glTF meshes, kit modules and scene.json.

Run: python -I tools/author_districts.py [--no-kit] [district ...]   (default: all)
"""

import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mmworld.scene import KIT_MODULES, write_kit  # noqa: E402

DISTRICTS = ("innenstadt", "industriebezirk", "hafenviertel", "dietiefe", "wissenschaftsbezirk", "aussenbezirk", "atoxic")


def _build_one(name):
    import importlib
    t0 = time.time()
    mod = importlib.import_module(f"districts.{name}")
    district = mod.build()
    stats = district.write()
    line = (f"{name}: {len(district.buildings)} Gebaeude, {len(district.instances)} Module, {len(district.nodes)} Wegpunkte, "
            f"Dreiecke {stats}, {time.time() - t0:.1f} s")
    return line, dict(KIT_MODULES)


def main():
    args = sys.argv[1:]
    no_kit = "--no-kit" in args
    wanted = [a for a in args if a != "--no-kit"] or list(DISTRICTS)
    if len(wanted) > 1:
        from concurrent.futures import ProcessPoolExecutor
        workers = min(len(wanted), max(1, os.cpu_count() or 2))
        with ProcessPoolExecutor(max_workers=workers) as ex:
            for line, modules in ex.map(_build_one, wanted):
                KIT_MODULES.update(modules)
                print(line, flush=True)
    else:
        for name in wanted:
            print(_build_one(name)[0], flush=True)
    if not no_kit:
        print(f"Baukasten: {write_kit()} Module", flush=True)


if __name__ == "__main__":
    main()

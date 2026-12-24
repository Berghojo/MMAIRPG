"""Refreshes atlas maps from the committed .blend files without rebuilding geometry, UVs or the .glb:
python tools/blender/enemies/rebake.py <faction> [--maps albedo,orm] [asset ...]
Run one process per faction at a time: the assets of a faction share an atlas."""
import json
import os
import struct
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import enemy_kit  # noqa: E402

MODELS = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "enemies"))


def atlas_prefix(glb):
    with open(glb, "rb") as f:
        f.seek(12)
        length = struct.unpack("<I4s", f.read(8))[0]
        images = json.loads(f.read(length))["images"]
    return next(i["uri"] for i in images if i["uri"].endswith("_albedo.png"))[: -len("_albedo.png")]


def tile_of(obj):
    corners = obj.data.uv_layers["atlas"].data
    u = sum(c.uv.x for c in corners) / len(corners)
    v = sum(c.uv.y for c in corners) / len(corners)
    return int(u * enemy_kit.ATLAS_TILES) + int(v * enemy_kit.ATLAS_TILES) * enemy_kit.ATLAS_TILES


def main():
    from PIL import Image
    faction, *rest = sys.argv[1:]
    maps = ("albedo", "orm")
    if rest[:1] == ["--maps"]:
        maps, rest = tuple(rest[1].split(",")), rest[2:]
    folder = os.path.join(MODELS, faction)
    for asset in rest or sorted(f[:-6] for f in os.listdir(folder) if f.endswith(".blend")):
        bpy.ops.wm.open_mainfile(filepath=os.path.join(folder, asset + ".blend"))
        prefix = atlas_prefix(os.path.join(folder, asset + ".glb"))
        detailed = next(o for o in bpy.data.objects if o.type == "MESH" and "@0" in o.name)
        pixels = Image.open(os.path.join(folder, prefix + "_albedo.png")).width // enemy_kit.ATLAS_TILES
        enemy_kit.bake(detailed, tile_of(detailed), folder, prefix, pixels, int(os.environ.get("MM_SAMPLES", "24")), maps)
        print(f"{faction}/{asset}: {', '.join(maps)} -> {prefix}, tile {tile_of(detailed)}", flush=True)


main()

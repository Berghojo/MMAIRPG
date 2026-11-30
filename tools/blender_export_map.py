"""Blender 4.x map exporter for MMAIRPG.

Exports architectural kit pieces as binary glTF 2.0 (.glb) with Y-up/+Z-forward
orientation and embedded PNG PBR maps (BaseColor, Normal, ORM, Emissive), and
writes scene placement metadata to assets/maps/<map_id>/scene.json.

Usage:
    blender -b district.blend --python tools/blender_export_map.py -- --map innenstadt
"""

import argparse
import json
import math
import os
import sys

try:
    import bpy
except ImportError:
    bpy = None


def blender_to_engine_pos(co):
    return [round(float(co[0]), 4), round(float(co[2]), 4), round(float(-co[1]), 4)]


def export_map(map_id: str, out_dir: str):
    if bpy is None:
        raise RuntimeError("Run inside Blender 4.x: blender -b <file.blend> --python tools/blender_export_map.py")

    env_dir = os.path.join("assets", "models", "env")
    map_dir = os.path.join(out_dir, map_id)
    os.makedirs(env_dir, exist_ok=True)
    os.makedirs(map_dir, exist_ok=True)

    exported_meshes = {}
    props = []
    lights = []
    probes = []
    pois = []

    for obj in bpy.context.scene.objects:
        if obj.type == "MESH":
            kit_key = obj.get("kit_glb", obj.data.name.split(".")[0])
            glb_rel = f"models/env/{kit_key}.glb"
            if kit_key not in exported_meshes:
                bpy.ops.object.select_all(action="DESELECT")
                obj.select_set(True)
                bpy.context.view_layer.objects.active = obj
                saved_loc = tuple(obj.location)
                saved_rot = tuple(obj.rotation_euler)
                obj.location = (0.0, 0.0, 0.0)
                obj.rotation_euler = (0.0, 0.0, 0.0)
                bpy.ops.export_scene.gltf(
                    filepath=os.path.join("assets", glb_rel),
                    use_selection=True,
                    export_format="GLB",
                    export_yup=True,
                    export_tangents=True,
                    export_materials="EXPORT",
                )
                obj.location = saved_loc
                obj.rotation_euler = saved_rot
                exported_meshes[kit_key] = glb_rel

            props.append({
                "glb": glb_rel,
                "pos": blender_to_engine_pos(obj.location),
                "rot": [round(float(obj.rotation_euler[0]), 4), round(float(obj.rotation_euler[2]), 4), round(float(-obj.rotation_euler[1]), 4)],
                "scale": [round(float(obj.scale[0]), 4), round(float(obj.scale[2]), 4), round(float(obj.scale[1]), 4)],
                "collides": bool(obj.get("collides", True)),
                "walkable": bool(obj.get("walkable", False)),
                "castsShadow": bool(obj.get("castsShadow", True)),
            })
        elif obj.type == "LIGHT":
            ld = obj.data
            lights.append({
                "pos": blender_to_engine_pos(obj.location),
                "color": [round(float(c), 3) for c in ld.color],
                "radius": round(float(ld.cutoff_distance if ld.use_custom_distance else 16.0), 2),
                "intensity": round(float(ld.energy / 100.0), 3),
            })
        elif obj.type == "LIGHT_PROBE":
            probes.append({
                "pos": blender_to_engine_pos(obj.location),
                "radius": round(float(obj.data.influence_distance), 2),
                "tint": [1.0, 1.0, 1.0],
            })
        elif obj.type == "EMPTY" and "poi_kind" in obj:
            pois.append({
                "id": obj.name,
                "kind": str(obj["poi_kind"]),
                "pos": blender_to_engine_pos(obj.location),
                "yaw": round(float(obj.rotation_euler[2]), 4),
                "targetMap": str(obj.get("target_map", "")),
                "targetSite": int(obj.get("target_site", -1)),
            })

    scene_data = {
        "id": map_id,
        "name": map_id.upper(),
        "motto": "Aetherhaven" if map_id != "atoxic" else "Atoxic",
        "skybox": "maps/sky_atoxic.png" if map_id == "atoxic" else "maps/sky_aetherhaven.png",
        "navmesh": f"maps/{map_id}/navmesh.bin",
        "sunDir": [-0.35, -0.45, 0.55] if map_id == "atoxic" else [0.50, 0.45, 0.74],
        "sunColor": [0.22, 0.45, 0.46] if map_id == "atoxic" else [2.8, 2.1, 1.4],
        "fogColor": [0.06, 0.16, 0.17] if map_id == "atoxic" else [0.76, 0.70, 0.60],
        "fogDensity": 0.0095 if map_id == "atoxic" else 0.0038,
        "ambientBounce": [0.05, 0.16, 0.15] if map_id == "atoxic" else [0.22, 0.17, 0.13],
        "iblIntensity": 0.9 if map_id == "atoxic" else 1.25,
        "timeOfDay": 0.08 if map_id == "atoxic" else 0.68,
        "groundY": 0.0,
        "bounds": [-96.0, -96.0, 96.0, 96.0],
        "playerSpawn": [0.0, 0.25, 0.0],
        "spawnYaw": 0.0,
        "props": props,
        "lights": lights,
        "probes": probes,
        "steamVents": [],
        "pois": pois,
    }
    with open(os.path.join(map_dir, "scene.json"), "w", encoding="utf-8") as f:
        json.dump(scene_data, f, indent=2)


def main():
    argv = sys.argv[sys.argv.index("--") + 1 :] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", required=True)
    ap.add_argument("--out", default="assets/maps")
    args = ap.parse_args(argv)
    export_map(args.map, args.out)


if __name__ == "__main__":
    main()

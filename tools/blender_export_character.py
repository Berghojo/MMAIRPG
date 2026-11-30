import bpy
import os
import sys

CANONICAL_BONES = {
    "pelvis", "spine", "chest", "neck", "head",
    "shoulder_l", "upperarm_l", "forearm_l", "hand_l",
    "thigh_l", "shin_l", "foot_l",
    "shoulder_r", "upperarm_r", "forearm_r", "hand_r",
    "thigh_r", "shin_r", "foot_r",
}

def validate_armature(arm_obj):
    bones = {b.name.lower() for b in arm_obj.data.bones}
    missing = sorted(CANONICAL_BONES - bones)
    if missing:
        print(f"WARNING: Armature '{arm_obj.name}' missing canonical bones: {missing}")

def export_selected_glb(filepath, body_region="", hide_mask=0, shading_model="standard"):
    os.makedirs(os.path.dirname(os.path.abspath(filepath)), exist_ok=True)
    for obj in bpy.context.selected_objects:
        if obj.type == "ARMATURE":
            validate_armature(obj)
        elif obj.type == "MESH":
            if body_region:
                obj["bodyRegion"] = body_region
            for mat in obj.data.materials:
                if mat is None:
                    continue
                if shading_model != "standard":
                    mat["shadingModel"] = shading_model
                if hide_mask:
                    mat["hideBodyMask"] = int(hide_mask)

    bpy.ops.export_scene.gltf(
        filepath=filepath,
        export_format="GLB",
        use_selection=True,
        export_apply=True,
        export_yup=True,
        export_texcoords=True,
        export_normals=True,
        export_tangents=True,
        export_materials="EXPORT",
        export_colors=True,
        export_skins=True,
        export_all_influences=False,
        export_extras=True,
        export_animations=False,
    )
    print(f"Exported {filepath}")

if __name__ == "__main__":
    argv = sys.argv
    if "--" in argv:
        args = argv[argv.index("--") + 1:]
        if args:
            out_path = args[0]
            region = args[1] if len(args) > 1 else ""
            hide = int(args[2]) if len(args) > 2 else 0
            shading = args[3] if len(args) > 3 else "standard"
            export_selected_glb(out_path, region, hide, shading)

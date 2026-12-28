import bpy
import json
import math
import os
import mathutils

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
META = json.load(open("/tmp/mm_cc0_models/meta.json", "r", encoding="utf-8"))
KIT_ANY = os.path.join(REPO, "assets", "models", "env", "kit", "any")
KIT_FURN = os.path.join(REPO, "assets", "models", "env", "kit", "furniture")
TEX_ENV = os.path.join(REPO, "assets", "models", "env", "tex")
MAX_IMG = 512


def clear_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def import_asset(aid, keep_filter=None, drop_filter=None):
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.gltf(filepath=META[aid]["gltf"])
    added = [o for o in bpy.context.scene.objects if o not in before]
    meshes = []
    for o in added:
        if o.type != "MESH":
            continue
        if keep_filter and not keep_filter(o.name):
            bpy.data.objects.remove(o, do_unlink=True)
            continue
        if drop_filter and drop_filter(o.name):
            bpy.data.objects.remove(o, do_unlink=True)
            continue
        meshes.append(o)
    for o in list(bpy.context.scene.objects):
        if o in added and o.type != "MESH":
            bpy.data.objects.remove(o, do_unlink=True)
    return meshes


def apply_transforms(objs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    if objs:
        bpy.context.view_layer.objects.active = objs[0]
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)


def bounds_of(objs):
    mn = mathutils.Vector((1e9, 1e9, 1e9))
    mx = mathutils.Vector((-1e9, -1e9, -1e9))
    for o in objs:
        for c in o.bound_box:
            w = o.matrix_world @ mathutils.Vector(c)
            mn.x = min(mn.x, w.x)
            mn.y = min(mn.y, w.y)
            mn.z = min(mn.z, w.z)
            mx.x = max(mx.x, w.x)
            mx.y = max(mx.y, w.y)
            mx.z = max(mx.z, w.z)
    return mn, mx


def normalize_objs(objs, target_dims=None, target_height=None, uniform=True, z_base=0.0):
    apply_transforms(objs)
    mn, mx = bounds_of(objs)
    dm = mx - mn
    cx = 0.5 * (mn.x + mx.x)
    cy = 0.5 * (mn.y + mx.y)
    sx = sy = sz = 1.0
    if target_dims is not None:
        tx, ty, tz = target_dims
        if uniform:
            s = tz / max(dm.z, 1e-4)
            sx = sy = sz = s
        else:
            sx = tx / max(dm.x, 1e-4)
            sy = ty / max(dm.y, 1e-4)
            sz = tz / max(dm.z, 1e-4)
    elif target_height is not None:
        s = target_height / max(dm.z, 1e-4)
        sx = sy = sz = s
    for o in objs:
        o.location.x = (o.location.x - cx) * sx
        o.location.y = (o.location.y - cy) * sy
        o.location.z = (o.location.z - mn.z) * sz + z_base
        o.scale = (o.scale.x * sx, o.scale.y * sy, o.scale.z * sz)
    apply_transforms(objs)
    return bounds_of(objs)


def decimate_objs(objs, max_tris):
    total = 0
    for o in objs:
        o.data.calc_loop_triangles()
        total += len(o.data.loop_triangles)
    if total <= max_tris or total == 0:
        return total
    ratio = max(0.03, float(max_tris) / float(total))
    new_total = 0
    for o in objs:
        o.data.calc_loop_triangles()
        t = len(o.data.loop_triangles)
        if t > 120:
            mod = o.modifiers.new(name="Decimate", type="DECIMATE")
            mod.ratio = ratio
            bpy.ops.object.select_all(action="DESELECT")
            o.select_set(True)
            bpy.context.view_layer.objects.active = o
            bpy.ops.object.modifier_apply(modifier=mod.name)
            o.data.calc_loop_triangles()
        new_total += len(o.data.loop_triangles)
    return new_total


def duplicate_objs(objs, dx=0.0, dy=0.0, dz=0.0, rz=0.0, scale=1.0):
    copies = []
    for o in objs:
        c = o.copy()
        c.data = o.data.copy()
        bpy.context.collection.objects.link(c)
        c.rotation_euler.z += rz
        c.scale = (c.scale.x * scale, c.scale.y * scale, c.scale.z * scale)
        c.location = (c.location.x + dx, c.location.y + dy, c.location.z + dz)
        copies.append(c)
    apply_transforms(copies)
    return copies


def make_emissive(mat_name_sub, color=(1.0, 0.78, 0.42), strength=3.0):
    for m in bpy.data.materials:
        if mat_name_sub.lower() in m.name.lower() and m.use_nodes:
            bsdf = next((n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
            if bsdf:
                if "Emission Color" in bsdf.inputs:
                    bsdf.inputs["Emission Color"].default_value = (*color, 1.0)
                if "Emission Strength" in bsdf.inputs:
                    bsdf.inputs["Emission Strength"].default_value = strength
                bsdf.inputs["Base Color"].default_value = (*color, 1.0)
                bsdf.inputs["Roughness"].default_value = 0.25


def make_alpha_clip(double_sided=True, cutoff=0.45):
    for m in bpy.data.materials:
        m.use_backface_culling = not double_sided
        if m.blend_method == "BLEND":
            m.blend_method = "CLIP"
            m.alpha_threshold = cutoff


def make_plinth(width, depth, height):
    bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.0, 0.0, height * 0.5))
    box = bpy.context.active_object
    box.scale = (width, depth, height)
    apply_transforms([box])
    mat = bpy.data.materials.new("ashlar_plinth")
    mat.use_nodes = True
    nt = mat.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    tex_bc = nt.nodes.new("ShaderNodeTexImage")
    tex_bc.image = bpy.data.images.load(os.path.join(TEX_ENV, "ashlar_bc.png"))
    nt.links.new(tex_bc.outputs["Color"], bsdf.inputs["Base Color"])
    tex_nm = nt.nodes.new("ShaderNodeTexImage")
    tex_nm.image = bpy.data.images.load(os.path.join(TEX_ENV, "ashlar_nm.png"))
    tex_nm.image.colorspace_settings.name = "Non-Color"
    nmap = nt.nodes.new("ShaderNodeNormalMap")
    nt.links.new(tex_nm.outputs["Color"], nmap.inputs["Color"])
    nt.links.new(nmap.outputs["Normal"], bsdf.inputs["Normal"])
    bsdf.inputs["Roughness"].default_value = 0.78
    box.data.materials.append(mat)
    return box


def resize_and_export(out_path):
    for img in bpy.data.images:
        if img.size[0] > MAX_IMG or img.size[1] > MAX_IMG:
            img.scale(min(img.size[0], MAX_IMG), min(img.size[1], MAX_IMG))
        if not img.packed_file:
            try:
                img.pack()
            except Exception:
                pass
    bpy.ops.export_scene.gltf(
        filepath=out_path,
        export_format="GLB",
        export_yup=True,
        export_apply=True,
        export_normals=True,
        export_tangents=True,
        export_texcoords=True,
        export_materials="EXPORT",
        export_image_format="AUTO",
        export_jpeg_quality=85,
    )
    sz = os.path.getsize(out_path) / 1024.0
    tris = 0
    for o in bpy.context.scene.objects:
        if o.type == "MESH":
            o.data.calc_loop_triangles()
            tris += len(o.data.loop_triangles)
    print(f"ok {os.path.relpath(out_path, REPO):44s} tris={tris:5d} size={sz:6.1f} KB")


LICENSE_ROWS = []


def record(out_path, aids):
    rel = os.path.relpath(out_path, os.path.join(REPO, "assets", "models", "env", "kit"))
    names = []
    authors = []
    urls = []
    for aid in aids:
        info = META[aid]
        names.append(info["name"])
        for a in info["authors"]:
            if a not in authors:
                authors.append(a)
        urls.append(info["url"])
    LICENSE_ROWS.append(f"| `{rel}` | {', '.join(names)} | {', '.join(authors)} | CC0-1.0 | {', '.join(urls)} |")


def build_all():
    out = os.path.join(KIT_ANY, "prop_bush_wild.glb")
    clear_scene()
    objs = import_asset("fern_02")
    normalize_objs(objs, target_dims=(2.4, 2.1, 1.15), uniform=False)
    decimate_objs(objs, 2400)
    make_alpha_clip(True, 0.4)
    resize_and_export(out)
    record(out, ["fern_02"])

    out = os.path.join(KIT_FURN, "lamp.glb")
    clear_scene()
    objs = import_asset("Lantern_01")
    normalize_objs(objs, target_height=0.95)
    decimate_objs(objs, 1800)
    make_emissive("glass", (1.0, 0.80, 0.44), 3.2)
    resize_and_export(out)
    record(out, ["Lantern_01"])

    out = os.path.join(KIT_FURN, "bed.glb")
    clear_scene()
    objs = import_asset("GothicBed_01")
    normalize_objs(objs, target_dims=(1.50, 2.05, 1.52), uniform=False)
    decimate_objs(objs, 2400)
    resize_and_export(out)
    record(out, ["GothicBed_01"])

    out = os.path.join(KIT_FURN, "chair.glb")
    clear_scene()
    objs = import_asset("WoodenChair_01")
    normalize_objs(objs, target_dims=(0.56, 0.54, 1.08), uniform=False)
    decimate_objs(objs, 1600)
    resize_and_export(out)
    record(out, ["WoodenChair_01"])

    lic_path = os.path.join(REPO, "assets", "models", "env", "kit", "LICENSES.md")
    lines = [
        "# Environment & Furniture Kit 3D Assets (CC0-1.0)",
        "",
        "The street props, botanical clusters, and interior furniture pieces below are imported,",
        "scale-normalized, and decimated from real artist-modelled CC0-1.0 (Public Domain) glTF",
        "assets published on Poly Haven.",
        "",
        "| Kit Asset | Source Model(s) | Author(s) | License | URL |",
        "| :--- | :--- | :--- | :--- | :--- |",
    ] + LICENSE_ROWS + [""]
    with open(lic_path, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(f"Wrote {len(LICENSE_ROWS)} Poly Haven CC0 GLB assets + LICENSES.md")


build_all()

"""Where a titan is worn: every corner of its model carries how rubbed (red), how open (green) and how clean (blue) it is.

White means untouched. The game paints bright metal on the rubbed edges and dirt into the hollows (wearColossus, shaders_pbr.hpp).
Edges come from the shape itself, openness and hollows from Cycles.
"""

import math

import bmesh
import bpy

RUBBED_WIDTH = 0.55
SMALLEST_PANEL = 1.6
SHARP = math.radians(24)
LONGEST_EDGE = 5.0
OPEN_REACH, HOLLOW_REACH = 16.0, 2.2
SAMPLES = 48
MASK = "worn"


def convex(edge):
    return len(edge.link_faces) == 2 and edge.is_convex and edge.calc_face_angle(0.0) > SHARP


def refine(bm):
    """Gives large faces points of their own near the border and in the middle, or a rubbed edge would bleed over the whole plate."""
    long = [e for e in bm.edges if e.calc_length() > LONGEST_EDGE]
    if long:
        bmesh.ops.subdivide_edges(bm, edges=long, cuts=2, use_grid_fill=True)
    panels = [f for f in bm.faces if f.calc_area() > SMALLEST_PANEL and any(convex(e) for e in f.edges)]
    for share in (1.0, 0.45):
        group = [f for f in panels if (min(e.calc_length() for e in f.edges) > 2.4 * RUBBED_WIDTH) == (share == 1.0)]
        if group:
            bmesh.ops.inset_individual(bm, faces=group, thickness=RUBBED_WIDTH * share * 0.6, use_even_offset=True)


def rubbed(mesh):
    bm = bmesh.new()
    bm.from_mesh(mesh)
    out = [0.0] * len(bm.verts)
    for edge in bm.edges:
        if convex(edge):
            worth = min(1.0, edge.calc_face_angle(0.0) / math.radians(60))
            for v in edge.verts:
                out[v.index] = max(out[v.index], worth)
    bm.free()
    return out


def hollows():
    mat = bpy.data.materials.new("hollows")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    join = nodes.new("ShaderNodeCombineColor")
    for reach, slot in ((OPEN_REACH, 1), (HOLLOW_REACH, 2)):
        ao = nodes.new("ShaderNodeAmbientOcclusion")
        ao.samples = 8
        ao.inputs["Distance"].default_value = reach
        links.new(ao.outputs["AO"], join.inputs[slot])
    glow, out = nodes.new("ShaderNodeEmission"), nodes.new("ShaderNodeOutputMaterial")
    links.new(join.outputs[0], glow.inputs[0])
    links.new(glow.outputs[0], out.inputs[0])
    return mat


def paint(objects):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = SAMPLES
    scene.render.bake.target = "VERTEX_COLORS"
    mat = hollows()
    for obj in objects:
        layer = obj.data.color_attributes.new(MASK, "FLOAT_COLOR", "CORNER")
        obj.data.color_attributes.active_color = layer
        own = obj.data.materials[0]
        obj.data.materials[0] = mat
        obj["own"] = own.name
    for obj in objects:
        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.bake(type="EMIT")
    for obj in objects:
        obj.data.materials[0] = bpy.data.materials[obj["own"]]
        del obj["own"]
        edges = rubbed(obj.data)
        data = obj.data.color_attributes[MASK].data
        for loop in obj.data.loops:
            _, open_sky, clean, _ = data[loop.index].color
            data[loop.index].color = (1.0 - edges[loop.vertex_index], open_sky, clean, 1.0)

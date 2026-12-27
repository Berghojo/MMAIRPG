"""Painted materials of the enemy models: one recipe per surface, worn on the edges and dirty in the hollows. enemy_kit
bakes them into the atlas (albedo, ORM, emissive, normal), so nothing here runs in the game."""
import math
import os

import bpy

EDGE_RADIUS = 0.006
HOLLOW_DISTANCE = 0.07


class Paint:
    """colour, edge (worn rim colour), grime (hollow colour): linear RGB; grain: bump metres and pattern size per metre."""

    def __init__(self, colour, edge, grime, rough=0.7, metal=0.0, edge_metal=None, edge_rough=None, wear=0.6, blotch=0.35,
                 bump=0.0012, size=60.0, weave=0.0, strands=0.0, stain=None, stain_amount=0.0, glow=None, texture=False):
        self.__dict__.update(locals())


def srgb(r, g, b):
    return tuple((c / 255.0 / 12.92) if c <= 10 else ((c / 255.0 + 0.055) / 1.055) ** 2.4 for c in (r, g, b))


RUST = srgb(138, 70, 34)
SOOT = srgb(22, 17, 14)
MATERIALS = {
    "leather_brown": Paint(srgb(82, 54, 36), srgb(150, 108, 74), srgb(26, 16, 11), 0.62, size=70),
    "leather_dark": Paint(srgb(52, 38, 30), srgb(112, 82, 60), srgb(22, 15, 11), 0.58, size=70),
    "leather_patch": Paint(srgb(108, 74, 47), srgb(170, 126, 86), srgb(36, 22, 14), 0.68, size=80),
    "coat_brown": Paint(srgb(74, 54, 41), srgb(124, 94, 70), srgb(32, 21, 15), 0.85, weave=0.5, size=45),
    "coat_cream": Paint(srgb(150, 130, 100), srgb(200, 180, 146), srgb(70, 50, 34), 0.82, weave=0.35, size=30, blotch=0.6,
                        stain=srgb(104, 74, 48), stain_amount=0.5),
    "cloth_red": Paint(srgb(104, 36, 30), srgb(146, 64, 52), srgb(44, 12, 11), 0.88, weave=0.8, size=60),
    "cloth_black": Paint(srgb(44, 41, 42), srgb(78, 72, 70), srgb(16, 15, 16), 0.88, weave=0.7, size=60),
    "canvas": Paint(srgb(128, 106, 74), srgb(166, 144, 106), srgb(54, 40, 26), 0.92, weave=1.0, size=40, blotch=0.55),
    "bandage": Paint(srgb(158, 138, 108), srgb(188, 170, 138), srgb(72, 54, 38), 0.92, weave=1.0, size=70),
    "iron": Paint(srgb(74, 68, 64), srgb(152, 142, 132), SOOT, 0.48, 1.0, wear=0.8, stain=RUST, stain_amount=0.35, bump=0.0008),
    "rust": Paint(srgb(116, 72, 48), srgb(204, 148, 100), srgb(48, 24, 14), 0.58, 0.85, edge_rough=0.35, wear=0.9, stain=srgb(92, 42, 22),
                  stain_amount=0.55, bump=0.001),
    "brass": Paint(srgb(178, 126, 62), srgb(240, 196, 118), srgb(62, 38, 18), 0.36, 1.0, wear=0.8, stain=srgb(96, 62, 34), stain_amount=0.4,
                   bump=0.0006),
    "fur_white": Paint(srgb(176, 162, 138), srgb(222, 212, 190), srgb(78, 62, 46), 0.95, strands=1.0, size=50, bump=0.004),
    "rat_fur": Paint(srgb(92, 74, 62), srgb(132, 110, 94), srgb(36, 27, 22), 0.9, strands=1.0, size=70, bump=0.0025, blotch=0.5),
    "rat_skin": Paint(srgb(168, 120, 104), srgb(204, 158, 140), srgb(92, 50, 42), 0.55, size=90, bump=0.0008),
    "hair_dark": Paint(srgb(52, 36, 26), srgb(98, 72, 52), srgb(18, 12, 9), 0.7, strands=1.0, size=80, bump=0.003),
    "hair_grey": Paint(srgb(112, 92, 76), srgb(168, 150, 130), srgb(46, 34, 26), 0.75, strands=1.0, size=80, bump=0.003),
    "claw": Paint(srgb(150, 128, 100), srgb(210, 192, 162), srgb(62, 44, 32), 0.45, size=40),
    "glass": Paint(srgb(58, 92, 104), srgb(150, 190, 200), srgb(18, 30, 36), 0.12, bump=0.0, blotch=0.15),
    "eye_white": Paint(srgb(214, 204, 192), srgb(214, 204, 192), srgb(120, 90, 80), 0.25, bump=0.0),
    "eye_dark": Paint(srgb(26, 16, 10), srgb(26, 16, 10), srgb(8, 5, 4), 0.12, bump=0.0),
    "eye_amber": Paint(srgb(196, 128, 40), srgb(220, 160, 60), srgb(80, 40, 10), 0.15, bump=0.0, glow=(0.35, 0.16, 0.02)),
    "crystal": Paint(srgb(70, 150, 226), srgb(190, 230, 255), srgb(24, 60, 130), 0.18, bump=0.0, blotch=0.5, glow=(0.10, 0.42, 1.0)),
    "ember": Paint(srgb(255, 140, 40), srgb(255, 210, 120), srgb(150, 40, 8), 0.5, bump=0.0, blotch=0.6, glow=(1.0, 0.32, 0.05)),
    "moss": Paint(srgb(92, 92, 40), srgb(158, 152, 82), srgb(32, 32, 14), 0.95, strands=1.0, size=55, bump=0.004, blotch=0.6, wear=0.5),
    "moss_dark": Paint(srgb(62, 66, 32), srgb(112, 112, 58), srgb(20, 23, 11), 0.95, strands=1.0, size=55, bump=0.004, blotch=0.6, wear=0.4),
    "bark": Paint(srgb(92, 72, 56), srgb(158, 130, 102), srgb(30, 21, 16), 0.88, strands=0.7, size=36, bump=0.005, blotch=0.5,
                  stain=srgb(76, 84, 38), stain_amount=0.35),
    "bark_pale": Paint(srgb(134, 108, 84), srgb(192, 166, 136), srgb(52, 38, 28), 0.86, strands=0.7, size=36, bump=0.004, blotch=0.5),
    "mushroom_cap": Paint(srgb(134, 102, 78), srgb(204, 172, 138), srgb(70, 42, 30), 0.66, size=22, bump=0.0025, blotch=0.75,
                          stain=srgb(110, 62, 40), stain_amount=0.55),
    "mushroom_flesh": Paint(srgb(186, 158, 126), srgb(224, 202, 172), srgb(92, 66, 48), 0.8, strands=0.6, size=40, bump=0.002),
    "copper_aged": Paint(srgb(116, 84, 60), srgb(200, 152, 110), srgb(38, 26, 20), 0.50, 0.9, edge_rough=0.35, wear=0.9,
                         stain=srgb(76, 112, 92), stain_amount=0.55, bump=0.001),
    "verdigris": Paint(srgb(78, 84, 70), srgb(160, 128, 88), srgb(24, 30, 26), 0.60, 0.7, wear=0.8, stain=srgb(104, 70, 46), stain_amount=0.5, bump=0.001),
    "reed_leaf": Paint(srgb(112, 112, 52), srgb(164, 158, 88), srgb(44, 46, 20), 0.8, strands=0.8, size=60, bump=0.0015),
    "cattail": Paint(srgb(104, 62, 38), srgb(150, 98, 64), srgb(44, 24, 15), 0.95, size=160, bump=0.002),
    "bog_glow": Paint(srgb(72, 206, 190), srgb(206, 255, 244), srgb(16, 92, 92), 0.16, bump=0.0, blotch=0.5, glow=(0.10, 0.92, 0.74)),
    "bog_crystal": Paint(srgb(40, 160, 128), srgb(178, 244, 220), srgb(10, 74, 66), 0.14, bump=0.0, blotch=0.6, glow=(0.012, 0.26, 0.17)),
    "gunmetal": Paint(srgb(62, 57, 57), srgb(148, 134, 122), srgb(18, 14, 13), 0.46, 1.0, wear=0.75, stain=srgb(84, 56, 42), stain_amount=0.35, blotch=0.45, bump=0.0009),
    "iron_pale": Paint(srgb(96, 90, 88), srgb(176, 164, 150), srgb(26, 21, 19), 0.44, 1.0, wear=0.8, stain=srgb(92, 62, 46), stain_amount=0.3, bump=0.0009),
    "bronze": Paint(srgb(146, 90, 58), srgb(232, 170, 116), srgb(44, 24, 16), 0.40, 1.0, wear=0.9, stain=srgb(74, 42, 30), stain_amount=0.45, bump=0.0008),
    "bronze_red": Paint(srgb(146, 70, 48), srgb(224, 142, 104), srgb(48, 20, 14), 0.46, 0.9, wear=0.85, stain=srgb(86, 34, 24), stain_amount=0.5, bump=0.001),
    "enamel_red": Paint(srgb(116, 42, 32), srgb(196, 116, 80), srgb(36, 12, 10), 0.48, 0.45, edge_rough=0.35, wear=0.9, stain=srgb(58, 26, 20), stain_amount=0.5, bump=0.0009),
    "banner_red": Paint(srgb(112, 32, 30), srgb(158, 62, 50), srgb(40, 9, 10), 0.86, weave=0.8, size=60, blotch=0.45),
    "slag": Paint(srgb(56, 50, 48), srgb(112, 100, 92), srgb(16, 12, 11), 0.88, 0.15, size=30, bump=0.006, blotch=0.6, stain=srgb(96, 48, 30), stain_amount=0.4),
    "furnace": Paint(srgb(255, 150, 44), srgb(255, 226, 140), srgb(196, 62, 10), 0.5, bump=0.0, blotch=0.75, glow=(1.0, 0.31, 0.03)),
    "black_plate": Paint(srgb(98, 96, 111), srgb(206, 201, 214), srgb(26, 24, 33), 0.44, 1.0, wear=0.6, stain=srgb(70, 60, 74), stain_amount=0.35, blotch=0.5, bump=0.0007),
    "steel_trim": Paint(srgb(145, 127, 112), srgb(244, 222, 197), srgb(41, 32, 30), 0.36, 1.0, wear=0.9, stain=srgb(86, 68, 58), stain_amount=0.45, bump=0.0007),
    "gilt": Paint(srgb(176, 124, 66), srgb(248, 204, 132), srgb(56, 34, 20), 0.34, 1.0, wear=0.9, stain=srgb(98, 62, 36), stain_amount=0.4, bump=0.0006),
    "robe_black": Paint(srgb(81, 74, 90), srgb(152, 140, 158), srgb(25, 22, 29), 0.88, weave=0.7, size=55, blotch=0.4),
    "robe_dark": Paint(srgb(56, 51, 64), srgb(116, 104, 125), srgb(16, 15, 21), 0.90, weave=0.7, size=55),
    "violet": Paint(srgb(111, 64, 144), srgb(177, 123, 208), srgb(38, 17, 54), 0.84, weave=0.7, size=60, blotch=0.45),
    "bone_mask": Paint(srgb(206, 192, 172), srgb(240, 232, 216), srgb(92, 74, 64), 0.48, wear=0.3, blotch=0.3, stain=srgb(150, 126, 104), stain_amount=0.35, bump=0.0006),
    "void": Paint(srgb(10, 9, 13), srgb(16, 14, 20), srgb(4, 4, 6), 0.7, bump=0.0),
    "arcane": Paint(srgb(70, 208, 206), srgb(214, 255, 250), srgb(18, 96, 110), 0.16, bump=0.0, blotch=0.6, glow=(0.08, 0.80, 0.86)),
    "arcane_pane": Paint(srgb(46, 116, 132), srgb(150, 214, 220), srgb(12, 40, 54), 0.14, bump=0.0, blotch=0.6, glow=(0.004, 0.045, 0.060)),
    "navy": Paint(srgb(56, 65, 95), srgb(118, 128, 160), srgb(18, 21, 33), 0.84, weave=0.6, size=55, blotch=0.4),
    "sail_white": Paint(srgb(204, 190, 164), srgb(236, 226, 204), srgb(104, 84, 62), 0.86, weave=0.5, size=45, blotch=0.4, stain=srgb(160, 134, 100), stain_amount=0.4),
    "wing_sail": Paint(srgb(196, 178, 146), srgb(230, 216, 190), srgb(98, 74, 52), 0.80, weave=0.8, size=34, blotch=0.6, stain=srgb(142, 108, 74), stain_amount=0.5),
    "ivory_enamel": Paint(srgb(214, 202, 180), srgb(244, 236, 218), srgb(96, 78, 60), 0.40, 0.15, edge_rough=0.32, wear=0.55, blotch=0.35, stain=srgb(162, 132, 98), stain_amount=0.4, bump=0.0007),
    "slops": Paint(srgb(82, 72, 64), srgb(128, 114, 100), srgb(30, 25, 22), 0.90, weave=0.7, size=50, blotch=0.45),
    "wine": Paint(srgb(120, 36, 42), srgb(172, 76, 74), srgb(44, 11, 15), 0.84, weave=0.7, size=60, blotch=0.45),
    "rope": Paint(srgb(178, 150, 106), srgb(214, 190, 146), srgb(78, 58, 36), 0.94, strands=1.0, size=120, bump=0.003, blotch=0.4),
    "plume": Paint(srgb(226, 216, 196), srgb(248, 242, 228), srgb(130, 112, 90), 0.92, strands=1.0, size=70, bump=0.003, blotch=0.3),
    "hair_white": Paint(srgb(196, 188, 176), srgb(232, 226, 216), srgb(96, 86, 78), 0.76, strands=1.0, size=80, bump=0.003),
    "spar": Paint(srgb(134, 88, 50), srgb(192, 140, 88), srgb(48, 28, 16), 0.60, strands=0.6, size=40, bump=0.0015, blotch=0.4),
    "sky_orb": Paint(srgb(64, 118, 242), srgb(196, 220, 255), srgb(22, 40, 140), 0.14, bump=0.0, blotch=0.7, glow=(0.07, 0.24, 1.0)),
    "relic_ivory": Paint(srgb(196, 184, 168), srgb(244, 238, 226), srgb(74, 60, 56), 0.42, 0.08, edge_rough=0.30, wear=0.7, blotch=0.4, stain=srgb(128, 108, 98), stain_amount=0.5, bump=0.0010),
    "relic_frame": Paint(srgb(62, 56, 68), srgb(140, 126, 140), srgb(17, 14, 21), 0.42, 0.9, wear=0.7, stain=srgb(92, 66, 52), stain_amount=0.3, bump=0.0008),
    "rune_ink": Paint(srgb(62, 56, 138), srgb(120, 116, 206), srgb(34, 30, 84), 0.46, wear=0.2, blotch=0.4, bump=0.0, glow=(0.010, 0.010, 0.060)),
    "time_crystal": Paint(srgb(92, 130, 246), srgb(224, 232, 255), srgb(40, 44, 168), 0.10, wear=0.9, bump=0.0, blotch=0.9, glow=(0.10, 0.20, 1.0)),
    "void_crystal": Paint(srgb(142, 92, 240), srgb(236, 220, 255), srgb(66, 28, 156), 0.10, wear=0.9, bump=0.0, blotch=0.9, glow=(0.17, 0.045, 0.95)),
    "time_silk": Paint(srgb(116, 82, 164), srgb(182, 146, 220), srgb(42, 24, 70), 0.72, weave=0.6, size=60, blotch=0.5),
    "enamel_petrol": Paint(srgb(22, 66, 88), srgb(206, 168, 120), srgb(7, 20, 28), 0.40, 0.45, edge_rough=0.30, wear=1.0, blotch=0.45, stain=srgb(52, 44, 40), stain_amount=0.45, bump=0.0006),
    "copper_wire": Paint(srgb(186, 98, 58), srgb(250, 176, 122), srgb(56, 24, 16), 0.32, 1.0, wear=0.7, blotch=0.3, bump=0.0004),
    "storm_glow": Paint(srgb(96, 196, 255), srgb(226, 246, 255), srgb(30, 96, 210), 0.14, bump=0.0, blotch=0.6, glow=(0.10, 0.52, 1.0)),
    "skin": Paint(srgb(170, 122, 96), srgb(196, 146, 118), srgb(96, 56, 42), 0.55, size=160, bump=0.0006, wear=0.12, texture=True),
}


def skin_image():
    name = "skin_source"
    if name in bpy.data.images:
        return bpy.data.images[name]
    from PIL import Image
    import tempfile
    root = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
    raw = open(os.path.join(root, "assets", "human", "skin.dds"), "rb").read()
    header, layer_bytes, size = 148, 0, 1024
    while size:
        layer_bytes += max(1, (size + 3) // 4) ** 2 * 16
        size //= 2
    male = raw[:header] + raw[header + layer_bytes:header + 2 * layer_bytes]
    folder = tempfile.mkdtemp()
    with open(os.path.join(folder, "male.dds"), "wb") as f:
        f.write(male)
    picture = Image.open(os.path.join(folder, "male.dds")).convert("RGB")
    picture.transpose(Image.Transpose.FLIP_TOP_BOTTOM).save(os.path.join(folder, "male.png"))
    image = bpy.data.images.load(os.path.join(folder, "male.png"))
    image.name = name
    image.pack()
    return image


class Graph:
    def __init__(self, tree):
        self.tree = tree

    def node(self, kind, name=None, **inputs):
        n = self.tree.nodes.new(kind)
        if name:
            n.name = name
        for key, value in inputs.items():
            self.plug(n.inputs[key.replace("_", " ")], value)
        return n

    def plug(self, socket, value):
        if hasattr(value, "links"):
            self.tree.links.new(value, socket)
        elif isinstance(value, tuple) and socket.type == "RGBA":
            socket.default_value = (*value[:3], 1.0)
        else:
            socket.default_value = value

    def math(self, operation, a, b=0.0, clamp=False):
        n = self.tree.nodes.new("ShaderNodeMath")
        n.operation, n.use_clamp = operation, clamp
        self.plug(n.inputs[0], a)
        self.plug(n.inputs[1], b)
        return n.outputs[0]

    def ramp(self, value, low, high):
        n = self.tree.nodes.new("ShaderNodeMapRange")
        n.interpolation_type = "SMOOTHSTEP"
        self.plug(n.inputs["Value"], value)
        n.inputs["From Min"].default_value, n.inputs["From Max"].default_value = low, high
        return n.outputs["Result"]

    def mix(self, factor, a, b, blend="MIX"):
        n = self.tree.nodes.new("ShaderNodeMix")
        n.data_type, n.blend_type = "RGBA", blend
        self.plug(n.inputs[0], factor)
        self.plug(n.inputs[6], a)
        self.plug(n.inputs[7], b)
        return n.outputs[2]

    def noise(self, coordinates, scale, detail=4.0, rough=0.6):
        n = self.tree.nodes.new("ShaderNodeTexNoise")
        self.plug(n.inputs["Vector"], coordinates)
        n.inputs["Scale"].default_value, n.inputs["Detail"].default_value, n.inputs["Roughness"].default_value = scale, detail, rough
        return n.outputs[0]


def build_material(name):
    found = bpy.data.materials.get(name)
    if found:
        return found
    paint = MATERIALS[name]
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    made.node_tree.nodes.clear()
    g = Graph(made.node_tree)
    where = g.node("ShaderNodeTexCoord").outputs["Object"]

    broad = g.noise(where, 7.0)
    fine = g.noise(where, 42.0, 6.0, 0.7)

    bevel = g.node("ShaderNodeBevel")
    bevel.samples = 6
    bevel.inputs["Radius"].default_value = EDGE_RADIUS
    geometry = g.node("ShaderNodeNewGeometry")
    product = g.node("ShaderNodeVectorMath")
    product.operation = "DOT_PRODUCT"
    g.plug(product.inputs[0], bevel.outputs[0])
    g.plug(product.inputs[1], geometry.outputs["Normal"])
    ao = g.node("ShaderNodeAmbientOcclusion")
    ao.samples = 8
    ao.inputs["Distance"].default_value = HOLLOW_DISTANCE
    openness = ao.outputs["AO"]
    sharpness = g.ramp(g.math("SUBTRACT", 1.0, product.outputs["Value"]), 0.012, 0.14)
    convex = g.math("MULTIPLY", sharpness, g.ramp(openness, 0.55, 0.85))
    worn = g.math("MULTIPLY", convex, g.math("MULTIPLY", g.ramp(fine, 0.30, 0.62), paint.wear * 1.35), True)
    hollow = g.math("SUBTRACT", 1.0, g.ramp(openness, 0.15, 0.9))

    colour = paint.colour
    if paint.texture:
        picture = g.node("ShaderNodeTexImage")
        picture.image = skin_image()
        uv = g.node("ShaderNodeUVMap")
        uv.uv_map = "skin"
        g.plug(picture.inputs["Vector"], uv.outputs[0])
        colour = g.mix(1.0, picture.outputs["Color"], srgb(196, 146, 116), "MULTIPLY")
    dark = tuple(c * 0.55 for c in paint.colour)
    light = tuple(min(c * 1.45, 1.0) for c in paint.colour)
    if not paint.texture:
        colour = g.mix(g.math("MULTIPLY", g.ramp(broad, 0.38, 0.66), paint.blotch), colour, light)
        colour = g.mix(g.math("MULTIPLY", g.ramp(broad, 0.56, 0.32), paint.blotch), colour, dark)
        colour = g.mix(g.math("MULTIPLY", g.ramp(fine, 0.45, 0.75), 0.25), colour, dark)
    stained = 0.0
    if paint.stain:
        stained = g.math("MULTIPLY", g.ramp(g.noise(where, 13.0, 6.0, 0.72), 0.50, 0.68), paint.stain_amount)
        colour = g.mix(stained, colour, paint.stain)
    colour = g.mix(g.math("MULTIPLY", hollow, 0.35 if paint.texture else 0.75), colour, paint.grime)
    colour = g.mix(worn, colour, paint.edge)

    rough = g.math("ADD", paint.rough, g.math("MULTIPLY", g.math("SUBTRACT", fine, 0.5), 0.3))
    rough = g.math("ADD", rough, g.math("MULTIPLY", hollow, 0.22))
    if paint.stain:
        rough = g.math("ADD", rough, g.math("MULTIPLY", stained, 0.3))
    rough = g.math("SUBTRACT", rough, g.math("MULTIPLY", worn, 0.16), True)
    metal = g.math("SUBTRACT", paint.metal, g.math("MULTIPLY", hollow, 0.3 * paint.metal))
    if paint.stain and paint.metal > 0:
        metal = g.math("SUBTRACT", metal, g.math("MULTIPLY", stained, 0.55), True)

    height = g.math("MULTIPLY", g.noise(where, paint.size, 5.0, 0.65), 1.0)
    if paint.weave:
        wave = g.node("ShaderNodeTexVoronoi")
        g.plug(wave.inputs["Vector"], where)
        wave.inputs["Scale"].default_value = 210.0
        height = g.math("ADD", height, g.math("MULTIPLY", wave.outputs["Distance"], 0.5 * paint.weave))
        height = g.math("ADD", height, g.math("MULTIPLY", broad, 2.2))
    if paint.strands:
        stretch = g.node("ShaderNodeMapping")
        g.plug(stretch.inputs["Vector"], where)
        stretch.inputs["Scale"].default_value = (1.0, 0.16, 0.7)
        height = g.noise(stretch.outputs[0], 150.0, 3.0, 0.7)
        colour = g.mix(g.math("MULTIPLY", g.ramp(height, 0.42, 0.7), 0.7), colour, paint.edge)
        colour = g.mix(g.math("MULTIPLY", g.ramp(height, 0.5, 0.3), 0.75), colour, paint.grime)
    bump = g.node("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.85
    bump.inputs["Distance"].default_value = max(paint.bump, 1e-5) * 2.4
    g.plug(bump.inputs["Height"], height)
    g.plug(bump.inputs["Normal"], bevel.outputs[0])

    glow = (0.0, 0.0, 0.0)
    if paint.glow:
        glow = g.mix(g.ramp(broad, 0.3, 0.7), tuple(c * 0.55 for c in paint.glow), paint.glow)

    orm = g.node("ShaderNodeCombineColor")
    g.plug(orm.inputs[0], g.ramp(openness, -0.1, 0.95))
    g.plug(orm.inputs[1], rough)
    g.plug(orm.inputs[2], metal)
    for kind, value in (("albedo", colour), ("orm", orm.outputs[0]), ("emissive", glow)):
        out = g.node("ShaderNodeMix", f"OUT_{kind}")
        out.data_type = "RGBA"
        out.inputs[0].default_value = 0.0
        g.plug(out.inputs[6], value)
        relay = g.node("ShaderNodeGamma", None)
        g.plug(relay.inputs["Color"], out.outputs[2])
        out.name, relay.name = f"MIX_{kind}", f"OUT_{kind}"
    bsdf = g.node("ShaderNodeBsdfPrincipled", "BSDF")
    g.plug(bsdf.inputs["Base Color"], colour)
    g.plug(bsdf.inputs["Roughness"], rough)
    g.plug(bsdf.inputs["Metallic"], metal)
    g.plug(bsdf.inputs["Normal"], bump.outputs[0])
    if paint.glow:
        g.plug(bsdf.inputs["Emission Color"], glow)
        bsdf.inputs["Emission Strength"].default_value = 4.0
    g.node("ShaderNodeEmission", "EMIT")
    g.node("ShaderNodeOutputMaterial", "SURFACE")
    g.node("ShaderNodeTexImage", "TARGET")
    made.node_tree.links.new(bsdf.outputs[0], made.node_tree.nodes["SURFACE"].inputs["Surface"])
    return made

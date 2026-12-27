import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, lathe, frame, new_scene, preview, reference_body, save_and_export, shell, sweep

LODS = [
    {"across": 22, "along": 14, "rim": 8, "rivets": True, "crest": True},
    {"across": 12, "along": 8, "rim": 5, "rivets": False, "crest": True},
    {"across": 6, "along": 4, "rim": 0, "rivets": False, "crest": False},
]

CAP_RADIUS = 0.106
CAP_FRONT_SQUASH = 1.06
CAP_NECK_ANGLE = -12.0
CAP_EDGE_ANGLE = 100.0
EDGE_FLARE = 0.42
PLATE = 0.0045
LAMES = 3
LAME_TOP, LAME_STEP, LAME_LENGTH = 0.010, 0.041, 0.054
LAME_RADIUS, LAME_TAPER = 0.104, 0.009
LAME_FLARE = 0.026
LAME_POINT = 0.020
LAME_SPAN = 88.0
RIM_RADIUS = 0.0042
RIVET_RADIUS = 0.0045


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def cap_half_width(alpha):
    tips = 17.0 * math.exp(-((alpha - 58.0) / 14.0) ** 2)
    taper = 56.0 - 12.0 * smoothstep(65.0, CAP_EDGE_ANGLE, alpha) - 8.0 * smoothstep(20.0, CAP_NECK_ANGLE, alpha)
    return taper + tips


def cap_radius(alpha):
    return CAP_RADIUS * (1.0 + EDGE_FLARE * smoothstep(68.0, CAP_EDGE_ANGLE, alpha))


def cap_point(alpha, gamma, lift=0.0):
    a, g = math.radians(alpha), math.radians(gamma)
    r = cap_radius(alpha) + lift
    return (r * math.sin(a) * math.cos(g), r * math.cos(a) * math.cos(g), r * math.sin(g) * CAP_FRONT_SQUASH)


def cap_normal(alpha, gamma):
    a, g = math.radians(alpha), math.radians(gamma)
    return (math.sin(a) * math.cos(g), math.cos(a) * math.cos(g), math.sin(g) / CAP_FRONT_SQUASH)


def cap_uv(u, v):
    alpha = CAP_NECK_ANGLE + (CAP_EDGE_ANGLE - CAP_NECK_ANGLE) * u
    return alpha, (2 * v - 1) * cap_half_width(alpha)


def cap_surface(u, v):
    alpha, gamma = cap_uv(u, v)
    return cap_point(alpha, gamma), cap_normal(alpha, gamma)


def cap_border(samples):
    bottom = [cap_uv(1.0, k / samples) for k in range(samples + 1)]
    front = [cap_uv(1.0 - k / samples, 1.0) for k in range(1, samples + 1)]
    back = [cap_uv(k / samples, 0.0) for k in range(samples)]
    return back + bottom + front


def crest_surface(u, v):
    gamma = (2 * u - 1) * 48.0
    horns = 0.010 * abs(2 * u - 1) ** 3
    height = 0.008 + horns
    point = cap_point(28.0, gamma, PLATE + height * v)
    tangent = cap_normal(28.0 + 90.0, 0.0)
    return point, tangent


def lame_surface(index):
    def surface(u, v):
        s = 2 * u - 1
        psi = math.radians(s * LAME_SPAN)
        middle = (1 - abs(s)) ** 1.6
        y = LAME_TOP - LAME_STEP * index - (LAME_LENGTH + LAME_POINT * middle) * v
        r = LAME_RADIUS - LAME_TAPER * index + LAME_FLARE * v ** 2 * (0.35 + 0.65 * middle)
        return (r * math.cos(psi), y, r * math.sin(psi)), (math.cos(psi), 0.25, math.sin(psi))
    return surface


def lame_bottom_edge(index, samples):
    path = []
    for k in range(samples + 1):
        point, normal = lame_surface(index)(k / samples, 1.0)
        path.append(tuple(p + n * PLATE * 0.5 for p, n in zip(point, normal)))
    return path


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates = [shell(cap_surface, d["across"], d["along"], PLATE),
              *(shell(lame_surface(i), d["along"] + 4, max(1, d["along"] // 4), PLATE) for i in range(LAMES))]
    model.add("plates", "PRIMARY", plates)
    if not d["rim"]:
        return
    brass = [sweep(RIM_RADIUS, [cap_point(a, g, PLATE * 0.5) for a, g in cap_border(d["along"])], d["rim"]),
             *(sweep(RIM_RADIUS * 0.85, lame_bottom_edge(i, d["along"] + 4), max(4, d["rim"] - 3)) for i in range(LAMES))]
    if d["crest"]:
        brass.append(shell(crest_surface, d["along"], 2, 0.004))
    if d["rivets"]:
        for gamma in (-30.0, -15.0, 0.0, 15.0, 30.0):
            position = cap_point(88.0, gamma, PLATE)
            brass.append(lathe([(0, 0), (RIVET_RADIUS, 0), (RIVET_RADIUS * 0.7, 0.0028), (0, 0.0035)], 6,
                               frame(position, cap_normal(88.0, gamma)), rounded=True))
        for gamma in (-24.0, 0.0, 24.0):
            rib = [cap_point(12.0 + 84.0 * k / 8, gamma, PLATE + (0.0045 if gamma == 0.0 else 0.0025)) for k in range(9)]
            brass.append(sweep(0.0038 if gamma == 0.0 else 0.0026, rib, 5))
    model.add("trim", "ACCENT", brass)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "armour")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "pauldron_crested.blend"), os.path.join(out_dir, "pauldron_crested.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        body = os.environ.get("MM_REFERENCE_BODY")
        if body:
            reference_body(body, "upperarm_l")
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "pauldron_crested.png"), lod,
                    views=((0.55, 0.2, 0.35), (0.6, 0.15, -0.25)), target=(0.0, 0.0, 0.0), lens=50)


if __name__ == "__main__":
    main()

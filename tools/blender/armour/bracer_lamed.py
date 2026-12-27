import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, lathe, limb_normal, limb_point, new_scene, preview, \
    reference_body, save_and_export, shell, sweep

LODS = [
    {"across": 16, "along": 3, "edge": 5, "strap": 18, "rivets": True, "buckles": True},
    {"across": 8, "along": 2, "edge": 4, "strap": 10, "rivets": False, "buckles": True},
    {"across": 5, "along": 1, "edge": 0, "strap": 0, "rivets": False, "buckles": False},
]

LAMES = 4
ELBOW_END = 0.036
COVERED_LENGTH = 0.185
OVERLAP = 1.24
SPAN_ELBOW = 2.35
SPAN_WRIST = 1.95
PLATE = 0.0032
LAME_RIDGE = 0.0030
OUTWARD = math.pi / 2
ELBOW_POINT, ELBOW_FLARE = 0.058, 0.034
WRIST_FLARE = 0.014
EDGE_RADIUS = 0.002
STRAP_STATIONS = (0.075, 0.175)
STRAP_GAP_AT_FRONT = 0.03
BUCKLE_ANGLE = 2.45


def lame_surface(index):
    length = COVERED_LENGTH / LAMES
    t0 = ELBOW_END + length * index
    t1 = t0 + length * OVERLAP
    out = 0.0022 + 0.0022 * index
    span = SPAN_ELBOW + (SPAN_WRIST - SPAN_ELBOW) * (index / max(1, LAMES - 1))

    def surface(u, v):
        s = 2 * u - 1
        a = s * span
        chevron = 0.014 * (1.0 - abs(s))
        fin = max(0.0, 1.0 - abs(a - OUTWARD) / 1.05) ** 1.4 * (1.0 - v) if index == 0 else 0.0
        t = t0 + (t1 - t0) * v - chevron - ELBOW_POINT * fin
        flare = WRIST_FLARE * v ** 2 if index == LAMES - 1 else 0.0
        crest = 0.003 * (1.0 - abs(s)) * (1.0 - abs(s))
        return limb_point(a, -t, out + crest + LAME_RIDGE * math.sin(math.pi * v) + ELBOW_FLARE * fin + flare), limb_normal(a)
    return surface


def edge(surface, v, samples, lift):
    points = []
    for k in range(samples + 1):
        point, normal = surface(k / samples, v)
        points.append(tuple(p + n * lift for p, n in zip(point, normal)))
    return points


def strap_surface(t):
    def surface(u, v):
        a = STRAP_GAP_AT_FRONT + (2 * math.pi - 2 * STRAP_GAP_AT_FRONT) * u
        return limb_point(a, -t + 0.007 - 0.014 * v, 0.0025), limb_normal(a)
    return surface


def buckle(t):
    position = limb_point(BUCKLE_ANGLE, -t, 0.006)
    place = frame(position, limb_normal(BUCKLE_ANGLE))
    pieces = [box((0, 0, 0.0015), (0.0105, 0.011, 0.0015), 0.0, 1, place)]
    pieces.append(box((0, 0, 0.0035), (0.0085, 0.0085, 0.0008), 0.0, 1, place))
    pieces.append(lathe([(0, 0), (0.002, 0), (0.0015, 0.005), (0, 0.0055)], 6, place, rounded=True))
    return pieces


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("lames", "PRIMARY", [shell(lame_surface(i), d["across"], d["along"], PLATE) for i in range(LAMES)])
    if not d["edge"]:
        return
    brass = [sweep(EDGE_RADIUS, edge(lame_surface(i), 0.0, d["across"], PLATE * 0.6), d["edge"]) for i in range(LAMES)]
    brass.append(sweep(EDGE_RADIUS, edge(lame_surface(LAMES - 1), 1.0, d["across"], PLATE * 0.6), d["edge"]))
    if d["rivets"]:
        for i in range(LAMES):
            for u in (0.25, 0.75):
                point, normal = lame_surface(i)(u, 0.3)
                head = tuple(p + n * PLATE for p, n in zip(point, normal))
                brass.append(lathe([(0, 0), (0.0042, 0), (0.0034, 0.0025), (0, 0.0034)], 6, frame(head, normal), rounded=True))
    if d["buckles"]:
        for t in STRAP_STATIONS:
            brass += buckle(t)
    model.add("trim", "ACCENT", brass)
    model.add("straps", "STRAP", [shell(strap_surface(t), d["strap"], 1, 0.003) for t in STRAP_STATIONS])


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "armour")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "bracer_lamed.blend"), os.path.join(out_dir, "bracer_lamed.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        body = os.environ.get("MM_REFERENCE_BODY")
        if body:
            reference_body(body, "forearm_l")
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "bracer_lamed.png"), lod, views=((0.45, -0.12, 0.35), (-0.2, -0.1, 0.5)),
                    target=(0.0, -0.13, 0.0), lens=50)


if __name__ == "__main__":
    main()

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, scalp_cap, skull_lock

LODS = [
    {"cap_u": 28, "cap_v": 14, "top": 18, "sides": 14, "v_segs": 12},
    {"cap_u": 18, "cap_v": 9, "top": 10, "sides": 8, "v_segs": 8},
    {"cap_u": 10, "cap_v": 5, "top": 0, "sides": 0, "v_segs": 5},
]


def build_cropped(lod, under_hat=False):
    d = LODS[lod]
    model = Model(lod)
    max_y = 0.156 if under_hat else None
    hair = []
    # Contoured natural rounded scalp cap matching heroic male skull silhouette in schuetze_body_slots.png
    hair.append(scalp_cap(d["cap_u"], d["cap_v"], lift=0.0065 if under_hat else 0.0112, hairline_el=0.38, nape_el=-0.52, ear_clear=True, max_y=max_y))

    if not under_hat and d["top"] > 0:
        n_top = d["top"]
        for i in range(n_top):
            frac = (i + 0.5) / n_top
            az_start = -1.75 + 3.50 * frac
            # Natural rounded side-swept top flow (NO tall boxy pompadour!)
            sweep = 0.34 - 0.14 * math.sin(frac * math.pi * 1.5)
            el_end = 0.22 + 0.09 * math.sin(i * 2.1) if abs(az_start) < 0.95 else -0.14
            az_end = az_start + sweep * (1.0 if abs(az_start) < 1.15 else 0.35)
            pts = [
                (az_start * 0.40, 1.24 - 0.12 * (i % 3)),
                (az_start * 0.78 + sweep * 0.42, 0.78 + 0.08 * math.cos(i)),
                (az_end, el_end),
            ]
            lift_peak = 0.0085 + 0.0038 * ((i % 3) == 1)
            hair.append(skull_lock(
                pts,
                lambda t, lp=lift_peak: 0.0085 + lp * math.sin(math.pi * (t ** 0.85)) * (1.0 - 0.32 * t),
                lambda t: 0.0185 * (0.48 + 0.74 * math.sin(math.pi * t * 0.9)) * (1.0 - 0.78 * (t ** 2.1)),
                lambda t: 0.0068 * (0.55 + 0.52 * math.sin(math.pi * t)) * (1.0 - 0.72 * (t ** 2.0)),
                v_segs=d["v_segs"],
                ridge=0.46,
                max_y=max_y,
            ))

        # Natural asymmetric sweeping forehead locks (matching schuetze_body_slots.png male fringe, NOT uniform saw-teeth!)
        fringe = [
            [(0.45, 0.64), (0.28, 0.46), (0.08, 0.25)],
            [(0.22, 0.66), (0.04, 0.45), (-0.18, 0.22)],
            [(-0.04, 0.66), (-0.22, 0.45), (-0.42, 0.26)],
            [(-0.28, 0.62), (-0.48, 0.43), (-0.66, 0.24)],
            [(0.62, 0.56), (0.54, 0.38), (0.44, 0.20)],
            [(0.78, 0.48), (0.76, 0.30), (0.72, 0.10)],
            [(-0.56, 0.52), (-0.68, 0.34), (-0.76, 0.14)],
        ]
        for fi, fpts in enumerate(fringe):
            w0 = 0.0165 if fi < 3 else 0.0130
            hair.append(skull_lock(
                fpts,
                lambda t: 0.0095 + 0.0038 * math.sin(math.pi * t) - 0.0028 * t,
                lambda t, w=w0: w * (0.48 + 0.72 * math.sin(math.pi * t * 0.88)) * (1.0 - 0.84 * (t ** 2.1)),
                lambda t: 0.0056 * (0.55 + 0.48 * math.sin(math.pi * t)) * (1.0 - 0.74 * (t ** 2.0)),
                v_segs=max(5, d["v_segs"] - 3),
                ridge=0.48,
                max_y=max_y,
            ))

    n_sides = d["sides"]
    for i in range(n_sides):
        frac = (i + 0.5) / n_sides
        az = (0.95 + (math.pi - 0.95) * (frac * 2.0)) if frac < 0.5 else -(0.95 + (math.pi - 0.95) * ((frac - 0.5) * 2.0))
        el_top = 0.16 if under_hat else 0.44
        el_bot = -0.36 if abs(az) < 1.35 else -0.58
        pts = [(az, el_top), (az * 0.99, 0.5 * (el_top + el_bot)), (az, el_bot)]
        hair.append(skull_lock(
            pts,
            lambda t: (0.0072 if under_hat else 0.0102) * (0.70 + 0.42 * math.sin(math.pi * t)) * (1.0 - 0.32 * t),
            lambda t: 0.0155 * (0.55 + 0.58 * math.sin(math.pi * t * 0.9)) * (1.0 - 0.72 * (t ** 2.0)),
            lambda t: 0.0058 * (0.58 + 0.45 * math.sin(math.pi * t)) * (1.0 - 0.65 * (t ** 2.0)),
            v_segs=max(5, d["v_segs"] - 4),
            ridge=0.46,
            max_y=max_y,
        ))

    model.add("hair", "HAIR", hair)


def main():
    finish_hair("hair_cropped", LODS, lambda lod: build_cropped(lod, False))
    finish_hair("hair_cropped_hat", LODS, lambda lod: build_cropped(lod, True))


if __name__ == "__main__":
    main()

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, hair_lock, scalp_cap, skull_lock
from mm_kit import lathe, rotate, translate

LODS = [
    {"cap_u": 28, "cap_v": 14, "crown": 16, "tail": 16, "v_segs": 14, "band": 16},
    {"cap_u": 18, "cap_v": 9, "crown": 8, "tail": 9, "v_segs": 9, "band": 10},
    {"cap_u": 10, "cap_v": 5, "crown": 0, "tail": 4, "v_segs": 5, "band": 0},
]


def build_ponytail(lod, under_hat=False):
    d = LODS[lod]
    model = Model(lod)
    max_y = 0.158 if under_hat else None
    hair = []
    # Smooth fitted scalp cap with clean lower hairline so pale forehead/temples never poke through
    hair.append(scalp_cap(d["cap_u"], d["cap_v"], lift=0.0068 if under_hat else 0.0102, hairline_el=0.34, nape_el=-0.52, ear_clear=True, max_y=max_y))

    # Sleek crown locks hugging smoothly from the side parting back to the ponytail tie (zero protruding nubs!)
    tie_el = -0.14 if under_hat else 0.44
    n_crown = d["crown"]
    for i in range(n_crown):
        frac = (i + 0.5) / n_crown
        az0 = -2.55 + 5.10 * frac
        el0 = 0.36 if abs(az0) < 1.1 else -0.26 + 0.34 * (1.0 - abs(abs(az0) - 1.8) / 1.4)
        az_mid = az0 + (math.pi - az0) * 0.52 if az0 >= 0 else az0 + (-math.pi - az0) * 0.52
        az_end = math.pi if az0 >= 0 else -math.pi
        el_mid = 0.52 * el0 + 0.48 * (tie_el + 0.36)
        pts = [(az0, el0), (az_mid, el_mid), (az_end * 0.96, tie_el + 0.08)]
        lift_base = 0.0075 if under_hat else 0.0112
        hair.append(skull_lock(
            pts,
            lambda t, lb=lift_base: lb * (0.48 + 0.65 * math.sin(math.pi * t)),
            lambda t: 0.0160 * (0.42 + 0.72 * math.sin(math.pi * t)),
            lambda t: 0.0052 * (0.40 + 0.70 * math.sin(math.pi * t)),
            v_segs=max(6, d["v_segs"] - 4),
            ridge=0.45,
            max_y=max_y,
        ))

    # Full, graceful side-swept bangs across the forehead & temples (matching schuetze_body_slots.png!)
    if lod < 2:
        bang_specs = [
            [(0.34, 0.58), (0.14, 0.46), (-0.16, 0.32), (-0.52, 0.19)],
            [(0.28, 0.56), (0.04, 0.43), (-0.28, 0.28), (-0.64, 0.14)],
            [(0.42, 0.56), (0.24, 0.42), (0.02, 0.28), (-0.22, 0.18)],
            [(0.38, 0.56), (0.56, 0.44), (0.74, 0.28), (0.86, 0.10)],
            [(0.46, 0.54), (0.64, 0.40), (0.80, 0.22), (0.90, 0.04)],
            # Smooth temple cover locks bridging forehead to side locks
            [(-0.34, 0.56), (-0.58, 0.42), (-0.78, 0.24), (-0.88, 0.05)],
            [(0.18, 0.58), (0.42, 0.46), (0.66, 0.30), (0.82, 0.12)],
        ]
        for bi, bpts in enumerate(bang_specs):
            w0 = 0.0165 if bi < 3 else 0.0135
            hair.append(skull_lock(
                bpts,
                lambda t: 0.0085 + 0.0038 * math.sin(math.pi * t) - 0.0018 * t,
                lambda t, w=w0: w * (0.48 + 0.78 * math.sin(math.pi * min(1.0, t * 0.92))) * (1.0 - 0.80 * (t ** 2.2)),
                lambda t: 0.0052 * (0.55 + 0.50 * math.sin(math.pi * t)) * (1.0 - 0.70 * (t ** 2)),
                v_segs=max(6, d["v_segs"] - 3),
                ridge=0.48,
                max_y=max_y,
            ))

        # Sleek curved face-framing side wisps tucking smoothly along cheekbones/jaw
        for side in (-1.0, 1.0):
            c_specs = [
                [
                    (side * 0.072, 0.156, 0.042),
                    (side * 0.082, 0.116, 0.040),
                    (side * 0.078, 0.070, 0.044),
                    (side * 0.065, 0.026, 0.050),
                    (side * 0.052, -0.006, 0.054),
                ],
                [
                    (side * 0.076, 0.146, 0.022),
                    (side * 0.085, 0.104, 0.020),
                    (side * 0.082, 0.060, 0.025),
                    (side * 0.070, 0.022, 0.032),
                ],
            ]
            for ci, ctrl in enumerate(c_specs):
                w = 0.0110 if ci == 0 else 0.0088
                hair.append(hair_lock(
                    ctrl,
                    lambda t, w0=w: w0 * (0.45 + 0.75 * math.sin(math.pi * t * 0.85)) * (1.0 - 0.84 * (t ** 2.0)),
                    lambda t: 0.0044 * (0.60 + 0.45 * math.sin(math.pi * t)) * (1.0 - 0.74 * (t ** 1.8)),
                    v_segs=max(6, d["v_segs"] - 3),
                    ridge=0.48,
                ))

    # Voluminous cascading layered ponytail
    tie_y = 0.112 if under_hat else 0.184
    tie_z = -0.122 if under_hat else -0.106
    n_tail = d["tail"]
    for i in range(n_tail):
        ring_layer = 0 if i < max(3, n_tail // 2) else 1
        k_in = i if ring_layer == 0 else i - max(3, n_tail // 2)
        cnt = max(3, n_tail // 2) if ring_layer == 0 else max(1, n_tail - max(3, n_tail // 2))
        ang = 2.0 * math.pi * (k_in + 0.35 * ring_layer) / cnt
        spread_x = (0.028 if ring_layer == 0 else 0.044) * math.cos(ang)
        spread_z = (0.022 if ring_layer == 0 else 0.034) * math.sin(ang)
        len_scale = (0.94 + 0.14 * math.sin(ang * 2.0 + ring_layer)) * (0.92 if under_hat else 1.0)
        rise_y = 0.008 if under_hat else 0.036 + 0.012 * (1.0 - ring_layer)
        sway = 0.014 * math.sin(ang + 0.8)
        ctrl = [
            (spread_x * 0.18, tie_y, tie_z + spread_z * 0.18),
            (spread_x * 0.65, tie_y + rise_y, tie_z - 0.045 + spread_z * 0.45),
            (spread_x * 1.15 + sway, tie_y - 0.085 * len_scale, tie_z - 0.088 + spread_z * 0.85),
            (spread_x * 0.92 - sway * 0.8, tie_y - 0.215 * len_scale, tie_z - 0.072 + spread_z * 0.72),
            (spread_x * 0.40 + sway * 0.6, tie_y - 0.330 * len_scale, tie_z - 0.056 + spread_z * 0.32),
        ]
        w_base = (0.024 if lod == 2 else 0.0195) if ring_layer == 0 else 0.0155
        hair.append(hair_lock(
            ctrl,
            lambda t, wb=w_base: wb * (0.36 + 0.95 * math.sin(math.pi * (t ** 0.75))) * (1.0 - 0.88 * (t ** 2.4)),
            lambda t: 0.0110 * (0.45 + 0.75 * math.sin(math.pi * (t ** 0.8))) * (1.0 - 0.80 * (t ** 2.2)),
            v_segs=d["v_segs"],
            ridge=0.50,
            twist=0.35 * math.sin(ang),
        ))

    model.add("hair", "HAIR", hair)

    if d["band"]:
        at = translate(0.0, tie_y, tie_z - 0.006) @ rotate(16.0 if not under_hat else -10.0, "X")
        band = lathe([
            (0.014, -0.011), (0.021, -0.010), (0.023, -0.003), (0.023, 0.004),
            (0.021, 0.011), (0.014, 0.012),
        ], d["band"], at)
        model.add("band", "LEATHER", [band])


def main():
    finish_hair("hair_ponytail", LODS, lambda lod: build_ponytail(lod, False))
    finish_hair("hair_ponytail_hat", LODS, lambda lod: build_ponytail(lod, True))


if __name__ == "__main__":
    main()

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from hair_kit import Model, finish_hair, hair_lock, jaw_point_normal

LODS = [
    {"jaw_locks": 17, "v_segs": 10},
    {"jaw_locks": 10, "v_segs": 7},
    {"jaw_locks": 5, "v_segs": 4},
]


def build_beard(lod, style="groomed"):
    d = LODS[lod]
    model = Model(lod)
    parts = []

    is_full = style == "full"
    is_goatee = style == "goatee"
    az_max = 0.46 if is_goatee else 1.30
    y_chin_bot = -0.024 if is_full else (-0.015 if is_goatee else -0.017)
    lift_base = 0.0046 if is_full else 0.0028

    # Contoured jawline & chin beard hugging closely along the jaw with clear lip opening
    n_locks = max(5, d["jaw_locks"] - (4 if is_goatee else 0))
    for i in range(n_locks):
        frac = i / max(1, n_locks - 1)
        az = -az_max + 2.0 * az_max * frac
        center_w = math.cos(min(math.pi * 0.5, abs(az) * 1.15))
        if abs(az) < 0.28:
            y_top = 0.007 - 0.003 * (1.0 - abs(az) / 0.28)
        else:
            y_top = 0.018 + 0.058 * ((abs(az) - 0.28) / max(0.01, az_max - 0.28)) ** 0.85
        y_bot = y_chin_bot + 0.026 * (1.0 - center_w)
        p0, n0 = jaw_point_normal(az, y_top, lift_base * 0.35)
        p1, n1 = jaw_point_normal(az * 0.96, 0.55 * y_top + 0.45 * y_bot, lift_base * (1.0 + 0.35 * center_w))
        p2, n2 = jaw_point_normal(az * 0.88, y_bot, lift_base * (0.80 + 0.35 * center_w))
        p3 = p2 + (p2 - p1).normalized() * 0.007 - n2 * 0.012
        w_lock = (0.0128 if is_full else 0.0108) * (0.85 + 0.22 * center_w)
        h_lock = (0.0056 if is_full else 0.0036) * (0.78 + 0.28 * center_w)
        parts.append(hair_lock(
            [p0, p1, p2, p3],
            lambda t, w=w_lock: w * (0.65 + 0.50 * math.sin(math.pi * t * 0.88)) * (1.0 - 0.52 * (t ** 2.2)),
            lambda t, h=h_lock: h * (0.55 + 0.52 * math.sin(math.pi * t * 0.85)) * (1.0 - 0.48 * (t ** 2.0)),
            normal_hint=lambda t, p, nv=n1: nv,
            v_segs=d["v_segs"],
            ridge=0.35,
        ))

    # Sleek sculpted mustache resting cleanly above upper lip with natural mouth opening
    stache_lift = lift_base + 0.0080
    stache_ctrl = [
        jaw_point_normal(-0.44, 0.013, lift_base * 0.75)[0],
        jaw_point_normal(-0.30, 0.030, lift_base + 0.0045)[0],
        jaw_point_normal(-0.15, 0.039, stache_lift)[0],
        jaw_point_normal(0.0, 0.040, stache_lift + 0.0010)[0],
        jaw_point_normal(0.15, 0.039, stache_lift)[0],
        jaw_point_normal(0.30, 0.030, lift_base + 0.0045)[0],
        jaw_point_normal(0.44, 0.013, lift_base * 0.75)[0],
    ]
    parts.append(hair_lock(
        stache_ctrl,
        lambda t: 0.0044 * (0.52 + 0.62 * math.sin(math.pi * t)),
        lambda t: 0.0028 * (0.55 + 0.45 * math.sin(math.pi * t)),
        normal_hint=lambda t, p: (0.0, 0.12, 1.0),
        v_segs=max(8, d["v_segs"] + 2),
        ridge=0.30,
    ))

    model.add("beard", "HAIR", parts)


def main():
    finish_hair("beard_groomed", LODS, lambda lod: build_beard(lod, "groomed"))
    finish_hair("beard_full", LODS, lambda lod: build_beard(lod, "full"))
    finish_hair("beard_goatee", LODS, lambda lod: build_beard(lod, "goatee"))


if __name__ == "__main__":
    main()

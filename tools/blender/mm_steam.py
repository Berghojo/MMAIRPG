import math

from mm_kit import box, frame, lathe, rotate, sweep, translate, tube

GRIP_Y = -0.06


def along_grip(z=0.0, x=0.0, y=GRIP_Y):
    return translate(x, y, z)


def grip_wrap(z0, z1, radius, segments, ridges=True, pitch=0.018):
    """Wrapped grip around the hand's axis: a raised ridge every `pitch` metres, or a plain sleeve far away."""
    profile = [(0, z0), (radius * 0.93, z0)]
    if ridges:
        wraps = max(3, int((z1 - z0) / pitch))
        for k in range(wraps):
            z = z0 + (z1 - z0) * k / wraps
            profile.append((radius * 1.04, z + (z1 - z0) / wraps * 0.5))
            profile.append((radius * 0.93, z + (z1 - z0) / wraps))
    else:
        profile.append((radius * 0.97, z1))
    profile.append((0, z1))
    return lathe(profile, segments, along_grip())


def pommel(z, radius, segments):
    profile = [(0, -radius * 1.3), (radius * 0.75, -radius * 1.2), (radius, -radius * 0.6), (radius * 1.05, 0),
               (radius * 0.7, radius * 0.5), (radius * 0.55, radius * 0.75), (0, radius * 0.8)]
    return lathe(profile, segments, along_grip(z))


def collar(radius, z, length, segments, x=0.0, y=GRIP_Y, bevel=0.0):
    return tube(radius, z - length / 2, z + length / 2, segments, bevel, along_grip(0.0, x, y))


def rivet(position, normal, radius=0.0045, segments=6):
    return lathe([(0, 0), (radius, 0), (radius * 0.7, radius * 0.6), (0, radius * 0.8)], segments,
                 frame(position, normal))


def steam_cylinder(model, name, x, y, z0, z1, radius, stroke, segments, detail=True):
    """Brass cylinder along +Z with iron end caps; its rod slides out of the front end by `stroke` at the impact."""
    brass = [tube(radius, z0, z1, segments, radius * 0.2 if detail else 0.0, along_grip(0.0, x, y))]
    model.add(f"{name}_cylinder", "TRIM", brass)
    if detail:
        model.add(f"{name}_caps", "METAL", [collar(radius * 1.18, z, 0.008, segments, x, y) for z in (z0, z1)])
    rod = [tube(radius * 0.42, z1 - 0.01, z1 + 0.045, max(5, segments - 4), 0.0, along_grip(0.0, x, y))]
    if detail:
        rod.append(collar(radius * 0.75, z1 + 0.05, 0.01, max(5, segments - 4), x, y))
    model.add(name, "METAL", rod, motion="piston", pivot=(x, y, z1), axis=(0, 0, 1), amount=stroke)


def gear(model, name, centre, axis, radius, teeth, thickness, segments, turns, slot="TRIM"):
    """Toothed wheel with a hub turning about `axis` through `centre`."""
    place = frame(centre, axis)
    pieces = [tube(radius * 0.86, -thickness / 2, thickness / 2, segments, 0.0, place)]
    for k in range(teeth):
        tooth = box((radius * 0.93, 0, 0), (radius * 0.08, radius * 0.11, thickness / 2), 0.0, 1)
        tooth.transform(place @ rotate(360.0 * k / teeth, "Z"))
        pieces.append(tooth)
    if teeth:
        pieces.append(tube(radius * 0.22, -thickness, thickness, max(6, segments // 2), 0.0, place))
    model.add(name, slot, pieces, motion="spin", pivot=centre, axis=axis, amount=turns)


def gauge(model, name, centre, normal, radius, sweep_radians, segments, detail=True):
    """Brass bezel with a glowing dial facing `normal` and a needle sweeping over it."""
    place = frame(centre, normal)
    model.add(f"{name}_bezel", "TRIM", lathe([(0, -0.004), (radius, -0.004), (radius * 1.1, 0.002),
                                               (radius * 0.9, 0.0045), (0, 0.0025)], segments, place))
    model.add(f"{name}_dial", "GLOW", tube(radius * 0.86, 0.0, 0.0038, segments, 0.0, place))
    if detail:
        needle = box((0, radius * 0.4, 0.0055), (0.0012, radius * 0.45, 0.0009), 0.0, 1)
        needle.transform(place @ rotate(-math.degrees(sweep_radians) * 0.5, "Z"))
        model.add(name, "METAL", [needle], motion="needle", pivot=centre, axis=normal, amount=sweep_radians)


def stack(base, direction, length, radius, segments):
    """Short exhaust stack: an iron pipe from `base` along `direction` with a brass lip; returns (iron, brass, mouth)."""
    d = [c / math.sqrt(sum(x * x for x in direction)) for c in direction]
    tip = tuple(b + c * length for b, c in zip(base, d))
    iron = sweep(radius, [base, tip], segments)
    lip = tube(radius * 1.3, length - 0.008, length + 0.002, segments, 0.0, frame(base, d))
    mouth = tuple(b + c * (length + 0.004) for b, c in zip(base, d))
    return iron, lip, mouth, tuple(d)

"""Korsarenadmiral (Skybrass Corsair Admiral, level 50, boss): tricorne with a white plume, flowing white beard, navy
long coat with ivory facings and gold braid, fringed epaulettes, wine-red cape and a staff crowned by an armillary sphere."""
from skybrass_common import *  # noqa: F403
from true_form import fallen

LORDLY = {"chest": (1.14, 1.02, 1.14), "spine": (1.14, 1.0, 1.16), "pelvis": (1.08, 1.0, 1.08), "upperarm_l.shift": (0.022, 0.004, 0), "upperarm_r.shift": (-0.022, 0.004, 0)}
for arm, _ in SIDES:
    LORDLY.update({f"upperarm_{arm}": (1.12, 1.02, 1.12), f"forearm_{arm}": (1.12, 1.02, 1.12), f"hand_{arm}": (1.10, 1.05, 1.10)})


def tricorne(fig):
    """Low crown, three turned-up brims with gold braid, cockade and a long white plume sweeping back."""
    c = Vector(fig.joints["head"]) + Vector((0, 0.135, 0.000))

    def brim(u, v):
        a = TURN * u
        corner = 0.5 + 0.5 * math.cos(3 * a)
        reach = 0.100 + (0.098 + 0.072 * corner) * v
        rise = 0.112 * (1 - corner) ** 1.2 * v ** 0.9 + 0.018 * corner * v
        pull = 1 - 0.32 * (1 - corner) * v
        return c + Vector((reach * pull * math.sin(a), rise, 0.004 + reach * pull * 1.06 * math.cos(a)))

    fig.add(mk.shell(solved(brim, c + Vector((0, -0.4, 0))), 48, 6, 0.010), "navy", "head")
    fig.add(mk.sweep(0.0095, [brim(k / 48, 1.0) for k in range(48)], 6, closed=True), GOLD, "head")
    fig.add(mk.sweep(0.0045, [brim(k / 48, 0.80) + Vector((0, 0.010, 0)) for k in range(48)], 5, closed=True), GOLD, "head", max_lod=0)
    fig.add(mk.lathe([(0, -0.035), (0.104, -0.030), (0.108, 0.010), (0.100, 0.060), (0.074, 0.094), (0, 0.104)], 22, Matrix.Translation(c + Vector((0, 0, 0.002))) @ Matrix.Diagonal((1, 1, 1.08, 1)) @ UPRIGHT), "navy", "head")
    fig.add(mk.ring(0.113, 0.098, -0.026, 0.006, 22, Matrix.Translation(c + Vector((0, 0, 0.002))) @ Matrix.Diagonal((1, 1, 1.08, 1)) @ UPRIGHT), GOLD, "head", max_lod=1)
    badge = on(c + Vector((-0.062, 0.070, 0.092)), (-0.55, 0.25, 0.80))
    fig.add(ellipsoid((0, 0, 0.012), (0.026, 0.026, 0.010), 12, 5, badge), GOLD, "head", max_lod=1)
    fig.add(ellipsoid((0, 0, 0.020), (0.013, 0.013, 0.008), 10, 5, badge), "sky_orb", "head", max_lod=1)
    root = c + Vector((-0.085, 0.060, 0.050))
    quill = [root + Vector(p) for p in ((0, 0, 0), (-0.050, 0.075, -0.010), (-0.115, 0.115, -0.065), (-0.180, 0.095, -0.145), (-0.225, 0.020, -0.215), (-0.235, -0.080, -0.255), (-0.215, -0.165, -0.265))]
    spine = [quill[min(int(t), 5)].lerp(quill[min(int(t), 5) + 1], t - min(int(t), 5)) for t in (6 * k / 22 for k in range(23))]
    fig.add(tapered(spine, [0.016 + 0.020 * math.sin(math.pi * min(k / 22 * 1.1, 1.0)) for k in range(23)], 8, 0.6), "plume", "head")
    for k in range(1, 22):
        p, q = spine[k], spine[k + 1]
        d = (q - p).normalized()
        out = Vector((-0.55, 0.25, 0.80))
        out = (out - d * out.dot(d)).normalized()
        long = 0.078 * math.sin(math.pi * min(0.18 + k / 24, 1.0)) + 0.016
        for s in (1, -1):
            fig.add(tapered([p, p + (out * s + d * 0.65) * long * 0.6, p + (out * s * 0.85 + d * 1.30 + Vector((0, -0.25, 0))) * long], [0.019, 0.021, 0.004], 5, 0.5), "plume", "head", max_lod=2 if k % 3 == 0 else 1)


def flowing_beard(fig):
    """Full beard falling to the breast in locks, moustache and long side hair."""
    beard(fig, "hair_white", length=0.075, width=1.25, thick=0.020)
    top, nose = face_band(fig)
    root = Vector((0, top - 0.205, nose - 0.050))
    for k, (x, long, sway) in enumerate(((0.0, 0.215, 0.0), (0.022, 0.195, 0.012), (-0.022, 0.200, -0.012), (0.042, 0.160, 0.022), (-0.042, 0.165, -0.020), (0.012, 0.225, -0.010), (-0.012, 0.220, 0.012))):
        p = root + Vector((x, 0.012, 0.010 if k < 3 else -0.004))
        path = [p, p + Vector((sway, -long * 0.35, 0.040)), p + Vector((sway * 1.6, -long * 0.72, 0.056)), p + Vector((sway * 0.8 - x * 0.35, -long, 0.050))]
        fig.add(tapered(path, [0.024, 0.026, 0.017, 0.003], 8, 0.75), "hair_white", weights=lambda q: {"head": 0.8, "neck": 0.2}, max_lod=2 if k < 5 else 1)
    for s in (1, -1):
        for k, (z, long) in enumerate(((-0.095, 0.21), (-0.125, 0.23), (-0.155, 0.22))):
            p = Vector((s * (0.074 - 0.008 * k), top - 0.125, nose + z))
            fig.add(tapered([p, p + Vector((s * 0.018, -long * 0.4, -0.004)), p + Vector((s * 0.026, -long * 0.75, 0.004)), p + Vector((s * 0.014, -long, 0.012))], [0.018, 0.021, 0.016, 0.003], 7, 0.7), "hair_white", weights=lambda q: {"head": 0.7, "neck": 0.3}, max_lod=2 if k == 1 else 1)


def epaulettes(fig):
    """Gilded shoulder boards with a hanging fringe."""
    at = Vector(fig.joints["upperarm_l"])
    board = Matrix.Translation(at + Vector((-0.015, 0.098, 0))) @ Matrix.Rotation(-0.30, 4, "Z")
    fig.add(mk.lathe([(0, -0.004), (0.088, -0.004), (0.104, 0.008), (0.096, 0.026), (0.060, 0.034), (0, 0.036)], 20, board @ Matrix.Diagonal((1.15, 1, 1.0, 1)) @ UPRIGHT), GOLD, "shoulder_l", mirror=True)
    fig.add(mk.box((-0.085, 0.012, 0), (0.070, 0.010, 0.046), 0.006, 1, board), GOLD, "shoulder_l", mirror=True, max_lod=1)
    ship_wheel(fig, board @ Matrix.Translation((0, 0.038, 0)) @ UPRIGHT, 0.050, "navy", "shoulder_l")
    for k in range(19):
        a = -2.25 + 4.5 * k / 18
        p = board @ Vector((0.112 * math.cos(a), 0.004, 0.098 * math.sin(a)))
        drop = 0.072 + 0.010 * math.cos(3 * a)
        fig.add(tapered([p, p + Vector((0.012 * math.cos(a), -drop * 0.5, 0.012 * math.sin(a))), p + Vector((0.010 * math.cos(a), -drop, 0.010 * math.sin(a)))], [0.0105, 0.0110, 0.0085], 6), GOLD, weights=lambda q: {"shoulder_l" if q.x > 0 else "shoulder_r": 0.55, "upperarm_l" if q.x > 0 else "upperarm_r": 0.45}, mirror=True, max_lod=2 if k % 2 == 0 else 1)


def coat(fig, hips):
    axis, neck = fig.torso(), fig.joints["neck"].y
    hem = lambda a: 0.30 - 0.06 * max(0.0, -math.cos(a))  # noqa: E731
    gown(fig, "navy", GOLD, hips + 0.06, hem, (0.62, TURN - 0.62), 0.20, 0.026, 8, 0.024, None, 46, 9, 0.011, 0.0105, settled=True)
    for a, b in ((0.30, 0.86), (TURN - 0.86, TURN - 0.30)):
        gown(fig, "sail_white", GOLD, hips + 0.07, lambda t: 0.36, (a, b), 0.15, 0.040, 6, 0.010, None, 10, 9, 0.011, 0.0095, settled=True)
    for s in (1, -1):
        def facing(u, v, s=s):
            y = hips + 0.06 + (neck - 0.055 - hips - 0.06) * v
            return fig.surface(axis, y, s * (0.17 + 0.09 * math.sin(math.pi * v) + (0.24 + 0.20 * v) * u), 0.030 + 0.006 * (1 - u))
        fig.add(mk.shell(facing, 6, 10, 0.010), "sail_white")
        fig.add([mk.sweep(0.0085, [facing(u, k / 12)[0] for k in range(13)], 6) for u in (0.0, 1.0)], GOLD, max_lod=1)
        fig.add(rivets([(p + n * 0.010, n) for p, n in (facing(0.5, (k + 0.6) / 6) for k in range(6))], 0.013), GOLD, max_lod=1)
        for k in range(4):
            y = hips - 0.10 - 0.105 * k
            p, n = fig.surface(axis, max(y, hips - 0.10), s * 0.52, 0.0)
            q = Vector((p.x * (1 + 0.10 * k) + s * 0.012, y, p.z + 0.062 + 0.018 * k))
            fig.add(mk.box((0, 0, 0), (0.034, 0.0095, 0.007), 0.003, 1, on(q, (s * 0.45, 0, 1))), GOLD, weights=lambda r: fig.coat_weights(r, hips + 0.05), max_lod=0)
    fig.add(mk.shell(lambda u, v: fig.surface(axis, hips + 0.05 + (neck - 0.06 - hips - 0.05) * v, (u - 0.5) * 0.72, 0.016 + 0.006 * math.sin(26 * v)), 8, 12, 0.008), "coat_cream")


def cape(fig):
    """Wine-red cape from shoulder to shoulder down to the ground, torn at the hem."""
    n, floor = Vector(fig.joints["neck"]), 0.14
    ragged = torn(0.14)

    def surface(u, v):
        s = 2 * u - 1
        wide = 0.225 + 0.260 * v ** 0.8
        ripple = 0.010 * math.cos(s * 11.0) * (0.25 + v)
        y = n.y - 0.035 - 0.055 * abs(s) ** 1.5 - (n.y - 0.035 - floor) * v + ragged(round(u * 30)) * v ** 8
        z = n.z - 0.150 - 0.260 * v ** 0.8 - 0.075 * math.sin(math.pi * min(v * 2.4, 1.0)) + 0.150 * abs(s) ** 2.6 * (1 - 0.30 * v) + ripple * 0.6
        return Vector((s * wide, y, z))

    top = n.y - 0.35

    def weights(p):
        low = smooth(top, 0.95, p.y)
        side = "coat_l" if p.x > 0 else "coat_r"
        out = 0.55 * smooth(0.12, 0.36, abs(p.x))
        return {"chest": 1 - low, "coat_back": low * (1 - out), side: low * out}

    s = solved(fallen(surface, 0.060, inside=n + Vector((0, -0.6, 0.6)), held=0.06, holds=0.07), n + Vector((0, -0.6, 0.6)))
    fig.add(mk.shell(s, 44, 26, 0.006), "wine", weights=weights)
    fig.add([mk.sweep(0.0085, [Vector(s(u, k / 14)[0]) for k in range(15)], 5) for u in (0.0, 1.0)], GOLD, weights=weights, max_lod=1)
    fig.add([mk.sweep(0.011, [Vector(s(k / 20, 0.0)[0]) for k in range(21)], 6)], GOLD, "chest", max_lod=1)


def staff(fig):
    """Held upright in the left hand: turned shaft, brass wheel and three tilted rings around the blue sphere."""
    down = (fig.rot["hand_l"] @ Vector((0, -1, 0))).normalized()
    grip = Vector(fig.joints["hand_l"]) + down * 0.085
    fig.joint("hold_hand_l", "hand_l", grip)
    m, bone = Matrix.Translation(grip) @ UPRIGHT, "hold_hand_l"
    fig.add(mk.lathe([(0, -0.90), (0.015, -0.88), (0.015, 0.40), (0, 0.41)], 10, m), "spar", bone)
    for z in (-0.86, -0.42, 0.14, 0.38):
        fig.add(mk.lathe([(0, z - 0.034), (0.018, z - 0.030), (0.029, z - 0.006), (0.021, z + 0.004), (0.028, z + 0.016), (0.016, z + 0.036), (0, z + 0.036)], 10, m), GOLD, bone, max_lod=2 if z in (-0.86, 0.38) else 1)
    centre = m @ Vector((0, 0, 0.640))
    fig.add(mk.sweep(0.011, [m @ Vector((0, 0, z)) for z in (0.40, 0.56)], 7), GOLD, bone)
    fig.add(ellipsoid(centre, (0.078, 0.078, 0.078), 18, 11), "sky_orb", bone)
    fig.add([mk.sweep(0.0045, [centre + Matrix.Rotation(t, 3, "Y") @ Vector((0.081 * math.cos(a), 0.081 * math.sin(a), 0)) for a in (TURN * k / 18 for k in range(18))], 4, closed=True) for t in (0.4, 1.97)], GOLD, bone, max_lod=1)
    for radius, thick, tilt in ((0.205, 0.0125, Matrix.Rotation(0.0, 3, "X")), (0.170, 0.0105, Matrix.Rotation(1.05, 3, "X") @ Matrix.Rotation(0.35, 3, "Y")), (0.150, 0.0090, Matrix.Rotation(-0.75, 3, "X") @ Matrix.Rotation(-0.7, 3, "Y"))):
        fig.add(mk.sweep(thick, [centre + tilt @ Vector((radius * math.cos(a), radius * math.sin(a), 0)) for a in (TURN * k / 32 for k in range(32))], 7, closed=True), GOLD, bone)
    fig.add(mk.sweep(0.010, [centre + Matrix.Rotation(1.32, 3, "X") @ Vector((0.245 * math.cos(a), 0.245 * math.sin(a), 0)) for a in (TURN * k / 32 for k in range(32))], 6, closed=True), GOLD, bone)
    for k in range(8):
        d = Vector((math.cos(TURN * k / 8 + TURN / 16), math.sin(TURN * k / 8 + TURN / 16), 0))
        spike(fig, centre + d * 0.212, d, 0.048, 0.013, GOLD, bone, max_lod=1)


def build():
    fig = Figure("corsair_admiral", body_path(), LORDLY)
    human_head(fig)
    hips = fig.joints["pelvis"].y
    trousers(fig, "cloth_black", lift=0.013)
    boots(fig, "leather_dark", top=0.44, trim=GOLD, cuff="leather_brown", cap="bronze", size=1.06)
    greaves(fig, 1.06)
    jacket(fig, "navy", lift=0.015, sleeve_end=0.9)
    coat(fig, hips)
    naval_cuffs(fig, "navy", GOLD, 0.40, 0.074)
    limb(fig, "forearm_l", "hand_l", [(0, 0.80), (0.052, 0.81), (0.058, 1.04), (0.044, 1.05), (0, 0.95)], "ivory_enamel", 14)
    gloves(fig, "leather_brown", lift=0.006)
    torso_strap(fig, [(hips + 0.14, -0.9), (hips + 0.26, -0.40), (hips + 0.40, 0.20), (fig.joints["neck"].y - 0.05, 0.75)], "leather_brown", 0.040, 0.050)
    belt(fig, hips + 0.100, "leather_brown", GOLD, 0.066, 1.7, 0.046)
    pouch(fig, 0.95, hips + 0.04, "leather_brown", 1.2, GOLD)
    pouch(fig, -0.95, hips + 0.04, "leather_brown", 1.2, GOLD)
    cape(fig)
    collar(fig, "navy", GOLD, 0.075, 0.150, 0.045, 0.45)
    epaulettes(fig)
    hair_cap(fig, "hair_white", 0.010)
    flowing_beard(fig)
    tricorne(fig)
    staff(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 3, (30000, 10500, 3000))

"""Shared form-fitted baroque PBR armor primitives reused across all 8 playable classes."""
import math
import numpy as np

from pbr_outfit_kit import PbrPart, sstep_f


def add_fitted_bracers_and_gloves(parts, body, metal_kind="dark_bronze", trim_kind="antique_gold",
                                  glove_kind="dark_leather", armored_gauntlet=False):
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        fa = f"forearm_{side_name}"
        hd = f"hand_{side_name}"
        metal = PbrPart(metal_kind, rigid_bone=fa)
        gold = PbrPart(trim_kind, rigid_bone=fa)
        leather = PbrPart(glove_kind)

        def bracer_fn(u, v):
            ang = -math.pi * 0.96 + math.pi * 1.92 * u
            t = 0.20 + 0.70 * v
            keel = (0.0065 if armored_gauntlet else 0.0045) * max(0.0, 1.0 - abs(ang - s * 0.4) / 1.1) ** 2
            p, n = body.limb_surface(fa, hd, t, ang, lift=(0.0065 if armored_gauntlet else 0.0045) + keel, side=s, filter_bones=(fa,))
            return p, n

        metal.add_shell(bracer_fn, 20, 8, 0.0042 if armored_gauntlet else 0.0036)
        gold.add_sweep(0.0034, [bracer_fn(k / 20.0, 0.0)[0] + bracer_fn(k / 20.0, 0.0)[1] * 0.0042 for k in range(21)], sides=6)
        gold.add_sweep(0.0034, [bracer_fn(k / 20.0, 1.0)[0] + bracer_fn(k / 20.0, 1.0)[1] * 0.0042 for k in range(21)], sides=6)
        if armored_gauntlet:
            gold.add_sweep(0.0032, [bracer_fn(0.5 + s * 0.14, k / 8.0)[0] + bracer_fn(0.5 + s * 0.14, k / 8.0)[1] * 0.0048 for k in range(9)], sides=5)

        def cuff_fn(u, v):
            ang = 2.0 * math.pi * u
            t = 0.78 + 0.30 * v
            p, n = body.limb_surface(fa, hd, t, ang, lift=0.0042, side=s, filter_bones=(fa, hd))
            return p, n

        leather.add_shell(cuff_fn, 18, 6, 0.0035, u_closed=True)
        h_idx = body.bone_idx[hd]
        hmask = ((body.j_idx == h_idx) & (body.j_w > 0.20)).any(axis=1)
        hand_set = set(np.nonzero(hmask)[0].tolist())
        v_map = {}
        g_verts, g_uvs, g_tris = [], [], []
        for tri in body.f:
            if int(tri[0]) in hand_set or int(tri[1]) in hand_set or int(tri[2]) in hand_set:
                if sum(1 for vi in tri if int(vi) in hand_set) < 2:
                    continue
                loc = []
                for vi in tri:
                    vi = int(vi)
                    if vi not in v_map:
                        v_map[vi] = len(g_verts)
                        p = body.v[vi] + body.n[vi] * (0.0035 if armored_gauntlet else 0.0026)
                        g_verts.append(p)
                        g_uvs.append((float(p[0] * 6.0), float(p[1] * 6.0)))
                    loc.append(v_map[vi])
                g_tris.append(tuple(loc))
        if g_tris:
            target = PbrPart(metal_kind) if armored_gauntlet else leather
            target.add_mesh(g_verts, g_uvs, g_tris)
            if armored_gauntlet:
                parts.append(target)
        parts.extend([metal, gold, leather])


def add_thigh_high_heeled_boots(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold"):
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        th = f"thigh_{side_name}"
        sh = f"shin_{side_name}"
        ft = f"foot_{side_name}"
        leather = PbrPart(leather_kind)
        metal = PbrPart(metal_kind)
        gold = PbrPart(trim_kind)

        def thigh_boot_fn(u, v):
            ang = 2.0 * math.pi * u
            t = 0.42 + 0.58 * v
            return body.limb_surface(th, sh, t, ang, lift=0.0042 + 0.002 * (1.0 - v), side=s, filter_bones=(th, sh))

        leather.add_shell(thigh_boot_fn, 24, 10, 0.0035, u_closed=True, uv_scale=(2.0, 1.5))

        def shin_boot_fn(u, v):
            ang = 2.0 * math.pi * u
            t = 0.0 + 0.96 * v
            return body.limb_surface(sh, ft, t, ang, lift=0.0040, side=s, filter_bones=(sh, ft))

        leather.add_shell(shin_boot_fn, 24, 14, 0.0035, u_closed=True, uv_scale=(2.0, 2.0))

        for t_strap in (0.28, 0.44):
            ring = [body.limb_surface(th, sh, t_strap, 2.0 * math.pi * k / 24.0, lift=0.0075, side=s, filter_bones=(th,))[0] for k in range(24)]
            leather.add_sweep(0.0082 if t_strap > 0.35 else 0.0062, ring, sides=6, closed=True)
            gold.add_sweep(0.0025, [body.limb_surface(th, sh, t_strap - 0.015, 2.0 * math.pi * k / 24.0, lift=0.0095, side=s, filter_bones=(th,))[0] for k in range(24)], sides=5, closed=True)
            pb, nb = body.limb_surface(th, sh, t_strap, s * 1.15, lift=0.012, side=s, filter_bones=(th,))
            gold.add_rivet(pb, nb, 0.0085, 0.0048, sides=6)

        def knee_fn(u, v):
            ang = (2.0 * u - 1.0) * 1.08
            t = -0.10 + 0.24 * v
            keel = max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.6)
            dome = 0.014 * math.sin(math.pi * v) * (0.6 + 0.4 * keel)
            if t < 0.0:
                return body.limb_surface(th, sh, 1.0 + t, ang, lift=0.008 + dome, side=s, filter_bones=(th, sh))
            return body.limb_surface(sh, ft, t, ang, lift=0.008 + dome, side=s, filter_bones=(th, sh))

        metal.add_shell(knee_fn, 14, 8, 0.0042)
        gold.add_sweep(0.0032, [knee_fn(k / 14.0, 0.0)[0] + knee_fn(k / 14.0, 0.0)[1] * 0.0045 for k in range(15)], sides=6)
        gold.add_sweep(0.0032, [knee_fn(k / 14.0, 1.0)[0] + knee_fn(k / 14.0, 1.0)[1] * 0.0045 for k in range(15)], sides=6)
        pk, nk = knee_fn(0.5, 0.5)
        gold.add_rivet(pk + nk * 0.005, nk, 0.010, 0.006, sides=8)

        def greave_fn(u, v):
            ang = (2.0 * u - 1.0) * 1.12
            t = 0.14 + 0.72 * v
            keel = max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.7)
            return body.limb_surface(sh, ft, t, ang, lift=0.0075 + 0.0075 * (keel ** 2), side=s, filter_bones=(sh,))

        metal.add_shell(greave_fn, 14, 10, 0.004)
        gold.add_sweep(0.0032, [greave_fn(0.5, k / 10.0)[0] + greave_fn(0.5, k / 10.0)[1] * 0.0048 for k in range(11)], sides=6)
        gold.add_sweep(0.0030, [greave_fn(k / 14.0, 0.0)[0] + greave_fn(k / 14.0, 0.0)[1] * 0.0042 for k in range(15)], sides=6)

        ft_p = body.joint(ft)
        f_idx = body.bone_idx[ft]
        fv = body.v[(body.j_idx[:, 0] == f_idx) & (body.v[:, 0] * s > 0.02)]
        if len(fv) < 4:
            fv = body.v[(body.v[:, 1] < float(ft_p[1]) + 0.03) & (body.v[:, 0] * s > 0.02)]
        floor_y = float(fv[:, 1].min())
        toe_z = float(fv[:, 2].max()) + 0.018
        heel_z = float(fv[:, 2].min()) - 0.004
        cx = float(np.median(fv[:, 0]))
        foot_w = 0.044

        foot_leather = PbrPart(leather_kind, rigid_bone=ft)
        foot_metal = PbrPart(metal_kind, rigid_bone=ft)
        foot_gold = PbrPart(trim_kind, rigid_bone=ft)

        # Conforming leather boot foot wrapping actual MakeHuman foot triangles outward by +8mm (zero skin poke-through!)
        fmask = (((body.j_idx == f_idx) & (body.j_w > 0.10)).any(axis=1) | (body.v[:, 1] < float(ft_p[1]) + 0.045)) & (body.v[:, 0] * s > 0.01)
        f_set = set(np.nonzero(fmask)[0].tolist())
        fv_map, f_verts, f_uvs, f_tris = {}, [], [], []
        for tri in body.f:
            if sum(1 for vi in tri if int(vi) in f_set) >= 2:
                loc = []
                for vi in tri:
                    vi = int(vi)
                    if vi not in fv_map:
                        fv_map[vi] = len(f_verts)
                        p = body.v[vi] + body.n[vi] * 0.0080
                        f_verts.append(p)
                        f_uvs.append((float(p[0] * 6.0), float(p[2] * 6.0)))
                    loc.append(fv_map[vi])
                f_tris.append(tuple(loc))
        if f_tris:
            foot_leather.add_mesh(f_verts, f_uvs, f_tris)

        def toe_cap_fn(u, v):
            ang = -math.pi * 0.56 + math.pi * 1.12 * u
            sa, ca = math.sin(ang), math.cos(ang)
            y = floor_y + 0.008 + 0.036 * (1.0 - v) * max(0.0, ca) ** 0.7
            rx = (foot_w * 1.12) * (1.0 - 0.54 * (v ** 1.3))
            z = toe_z - 0.056 + 0.062 * v
            return np.array([cx + rx * sa, y, z], dtype=np.float32), np.array([sa, 0.45, ca], dtype=np.float32)

        foot_metal.add_shell(toe_cap_fn, 14, 6, 0.0040)
        foot_gold.add_sweep(0.0028, [toe_cap_fn(k / 14.0, 0.0)[0] + np.array([0.0, 0.0032, 0.0], dtype=np.float32) for k in range(15)], sides=5)

        def heel_fn(u, v):
            ang = 2.0 * math.pi * u
            r = 0.016 * (1.0 - 0.35 * v)
            y = floor_y + 0.048 * (1.0 - v) + 0.002
            return np.array([cx + r * math.sin(ang), y, heel_z + 0.022 + r * math.cos(ang)], dtype=np.float32), np.array([math.sin(ang), 0.0, math.cos(ang)], dtype=np.float32)

        foot_metal.add_shell(heel_fn, 12, 4, 0.003, u_closed=True)
        foot_gold.add_box((cx, floor_y + 0.006, heel_z + 0.022), (0.013, 0.005, 0.014))
        parts.extend([leather, metal, gold, foot_leather, foot_metal, foot_gold])


def add_male_armored_legs(parts, body, trouser_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold",
                          heavy_cuisses=False):
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        th, sh, ft = f"thigh_{side_name}", f"shin_{side_name}", f"foot_{side_name}"
        trouser = PbrPart(trouser_kind)
        metal = PbrPart(metal_kind)
        gold = PbrPart(trim_kind)

        trouser.add_shell(lambda u, v, t_b=th, s_b=sh, sd=s: body.limb_surface(t_b, s_b, 0.0 + 1.0 * v, 2.0 * math.pi * u, lift=0.0065, side=sd, filter_bones=(t_b, s_b)), 22, 12, 0.004, u_closed=True, uv_scale=(2.0, 2.0))
        trouser.add_shell(lambda u, v, s_b=sh, f_b=ft, sd=s: body.limb_surface(s_b, f_b, 0.0 + 0.96 * v, 2.0 * math.pi * u, lift=0.0075, side=sd, filter_bones=(s_b, f_b)), 22, 12, 0.0045, u_closed=True, uv_scale=(2.0, 2.0))

        if heavy_cuisses:
            def cuisse_fn(u, v, t_b=th, s_b=sh, sd=s):
                ang = (2.0 * u - 1.0) * 1.40
                t = 0.14 + 0.72 * v
                keel = max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.6)
                return body.limb_surface(t_b, s_b, t, ang, lift=0.014 + 0.010 * (keel ** 2), side=sd, filter_bones=(t_b,))

            metal.add_shell(cuisse_fn, 16, 10, 0.0055)
            gold.add_sweep(0.0040, [cuisse_fn(0.5, k / 10.0)[0] + cuisse_fn(0.5, k / 10.0)[1] * 0.006 for k in range(11)], sides=6)
            gold.add_sweep(0.0038, [cuisse_fn(k / 16.0, 1.0)[0] + cuisse_fn(k / 16.0, 1.0)[1] * 0.006 for k in range(17)], sides=6)

        def m_knee_fn(u, v, t_b=th, s_b=sh, f_b=ft, sd=s):
            ang = (2.0 * u - 1.0) * (1.28 if heavy_cuisses else 1.08)
            t = -0.12 + 0.28 * v
            keel = max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.5)
            dome = (0.022 if heavy_cuisses else 0.016) * math.sin(math.pi * v) * (0.65 + 0.35 * keel)
            if t < 0.0:
                return body.limb_surface(t_b, s_b, 1.0 + t, ang, lift=(0.013 if heavy_cuisses else 0.010) + dome, side=sd, filter_bones=(t_b, s_b))
            return body.limb_surface(s_b, f_b, t, ang, lift=(0.013 if heavy_cuisses else 0.010) + dome, side=sd, filter_bones=(t_b, s_b))

        metal.add_shell(m_knee_fn, 16, 8, 0.0052)
        gold.add_sweep(0.0038, [m_knee_fn(k / 16.0, 0.0)[0] + m_knee_fn(k / 16.0, 0.0)[1] * 0.0055 for k in range(17)], sides=6)
        gold.add_sweep(0.0038, [m_knee_fn(k / 16.0, 1.0)[0] + m_knee_fn(k / 16.0, 1.0)[1] * 0.0055 for k in range(17)], sides=6)
        pk, nk = m_knee_fn(0.5, 0.5)
        gold.add_rivet(pk + nk * 0.006, nk, 0.013 if heavy_cuisses else 0.011, 0.0065, sides=8)

        def m_greave_fn(u, v, s_b=sh, f_b=ft, sd=s):
            ang = (2.0 * u - 1.0) * (1.45 if heavy_cuisses else 1.15)
            t = 0.14 + 0.72 * v
            keel = max(0.0, 1.0 - abs(2.0 * u - 1.0) * 1.7)
            return body.limb_surface(s_b, f_b, t, ang, lift=(0.014 if heavy_cuisses else 0.010) + 0.010 * (keel ** 2), side=sd, filter_bones=(s_b,))

        metal.add_shell(m_greave_fn, 16, 10, 0.0050)
        gold.add_sweep(0.0038, [m_greave_fn(0.5, k / 10.0)[0] + m_greave_fn(0.5, k / 10.0)[1] * 0.0055 for k in range(11)], sides=6)

        ft_p = body.joint(ft)
        f_idx = body.bone_idx[ft]
        fv = body.v[(body.j_idx[:, 0] == f_idx) & (body.v[:, 0] * s > 0.02)]
        if len(fv) < 4:
            fv = body.v[(body.v[:, 1] < float(ft_p[1]) + 0.03) & (body.v[:, 0] * s > 0.02)]
        floor_y = float(fv[:, 1].min())
        toe_z = float(fv[:, 2].max()) + (0.032 if heavy_cuisses else 0.024)
        heel_z = float(fv[:, 2].min()) - 0.008
        cx = float(np.median(fv[:, 0]))
        foot_w = 0.058 if heavy_cuisses else 0.052

        foot_upper = PbrPart(metal_kind if heavy_cuisses else trouser_kind, rigid_bone=ft)
        foot_metal = PbrPart(metal_kind, rigid_bone=ft)
        foot_gold = PbrPart(trim_kind, rigid_bone=ft)

        # Conforming armored boot upper wrapping actual MakeHuman foot triangles outward by +9.5mm (zero skin poke-through!)
        fmask = (((body.j_idx == f_idx) & (body.j_w > 0.10)).any(axis=1) | (body.v[:, 1] < float(ft_p[1]) + 0.048)) & (body.v[:, 0] * s > 0.01)
        f_set = set(np.nonzero(fmask)[0].tolist())
        fv_map, f_verts, f_uvs, f_tris = {}, [], [], []
        for tri in body.f:
            if sum(1 for vi in tri if int(vi) in f_set) >= 2:
                loc = []
                for vi in tri:
                    vi = int(vi)
                    if vi not in fv_map:
                        fv_map[vi] = len(f_verts)
                        p = body.v[vi] + body.n[vi] * 0.0095
                        f_verts.append(p)
                        f_uvs.append((float(p[0] * 6.0), float(p[2] * 6.0)))
                    loc.append(fv_map[vi])
                f_tris.append(tuple(loc))
        if f_tris:
            foot_upper.add_mesh(f_verts, f_uvs, f_tris)

        def m_toe_fn(u, v, fl=floor_y, tz=toe_z, c_x=cx, fw=foot_w):
            ang = -math.pi * 0.56 + math.pi * 1.12 * u
            sa, ca = math.sin(ang), math.cos(ang)
            y = fl + 0.010 + 0.044 * (1.0 - v) * max(0.0, ca) ** 0.7
            rx = (fw * 1.12) * (1.0 - 0.44 * (v ** 1.3))
            z = tz - 0.072 + 0.078 * v
            return np.array([c_x + rx * sa, y, z], dtype=np.float32), np.array([sa, 0.45, ca], dtype=np.float32)

        foot_metal.add_shell(m_toe_fn, 14, 6, 0.0045)
        foot_gold.add_sweep(0.0034, [m_toe_fn(k / 14.0, 0.0)[0] + np.array([0.0, 0.0038, 0.0], dtype=np.float32) for k in range(15)], sides=5)
        parts.extend([trouser, metal, gold, foot_upper, foot_metal, foot_gold])


def add_female_bustier_and_straps(parts, body, bodice_kind="oxblood_coat", strap_kind="dark_leather",
                                  trim_kind="antique_gold", lift=0.0058, plunge_depth=0.074,
                                  add_choker_kind=None, add_sternum_gem=False):
    """Sculpted sweetheart Gothic corset/bustier cupping the bust cleanly + diagonal pauldron straps."""
    pelvis_y = float(body.joint("pelvis")[1])
    chest_y = float(body.joint("chest")[1])
    neck_y = float(body.joint("neck")[1])

    bodice = PbrPart(bodice_kind)
    gold = PbrPart(trim_kind)
    strap = PbrPart(strap_kind)

    y_bust_top = chest_y + 0.168
    y_waist = pelvis_y + 0.068

    def corset_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        front = max(0.0, math.cos(az))
        cup_lift = 0.042 * math.exp(-((abs(az) - 0.52) / 0.34) ** 2)
        plunge = -plunge_depth * (front ** 4.0)
        side_dip = -0.048 * (math.sin(az) ** 2)
        back_dip = -0.040 * max(0.0, -math.cos(az))
        y_top = y_bust_top + cup_lift + plunge + side_dip + back_dip
        y_bot = y_waist - 0.040 * (front ** 2.4)
        y = y_top + (y_bot - y_top) * v
        return body.torso_surface(y, az, lift=lift)

    bodice.add_shell(corset_fn, 42, 16, 0.0046, u_closed=True, uv_scale=(2.0, 1.0))
    gold.add_sweep(0.0040, [corset_fn(k / 42.0, 0.0)[0] + corset_fn(k / 42.0, 0.0)[1] * 0.0052 for k in range(42)], sides=6, closed=True)
    gold.add_sweep(0.0040, [corset_fn(k / 42.0, 1.0)[0] + corset_fn(k / 42.0, 1.0)[1] * 0.0052 for k in range(42)], sides=6, closed=True)
    for az_rib in (-0.95, -0.52, -0.18, 0.18, 0.52, 0.95):
        u_rib = 0.5 + az_rib / (2.0 * math.pi)
        gold.add_sweep(0.0026, [corset_fn(u_rib, k / 10.0)[0] + corset_fn(u_rib, k / 10.0)[1] * 0.0055 for k in range(11)], sides=5)

    # Diagonal Gothic harness straps running cleanly from bust cups to inner shoulder pauldron rims!
    for sx, side_name in ((1.0, "l"), (-1.0, "r")):
        u_cup = 0.5 + sx * (0.58 / (2.0 * math.pi))
        p_start = corset_fn(u_cup, 0.0)[0]
        ua_p = body.joint(f"upperarm_{side_name}")
        p_end = np.array([float(ua_p[0]) - sx * 0.025, float(ua_p[1]) + 0.022, float(ua_p[2]) + 0.032], dtype=np.float32)
        p_mid = 0.5 * (p_start + p_end) + np.array([0.0, 0.008, 0.018], dtype=np.float32)
        strap_pts, gold_pts = [], []
        for k in range(13):
            t = k / 12.0
            mt = 1.0 - t
            raw = (mt ** 2) * p_start + 2.0 * mt * t * p_mid + (t ** 2) * p_end
            ps, ns = body.project_surface(raw, lift=0.0085)
            strap_pts.append(ps)
            gold_pts.append(ps + ns * 0.0040)
        strap.add_sweep(0.0068, strap_pts, sides=6)
        gold.add_sweep(0.0024, gold_pts, sides=5)

    if add_choker_kind is not None:
        choker = PbrPart(add_choker_kind)
        choker_pts = [body.torso_surface(neck_y + 0.004, 2.0 * math.pi * k / 28.0, lift=0.005)[0] for k in range(28)]
        choker.add_sweep(0.0085, choker_pts, sides=6, closed=True)
        pc, nc = body.torso_surface(neck_y + 0.002, 0.0, lift=0.013)
        gold.add_rivet(pc, nc, 0.0085, 0.005, sides=8)
        parts.append(choker)

    if add_sternum_gem:
        glow = PbrPart("aether_glow")
        pg, ng = corset_fn(0.5, 0.34)
        gold.add_rivet(pg + ng * 0.007, ng, 0.015, 0.006, sides=6)
        glow.add_rivet(pg + ng * 0.010, ng, 0.010, 0.007, sides=6)
        parts.append(glow)

    parts.extend([bodice, gold, strap])


def add_male_full_sleeves(parts, body, sleeve_kind="oxblood_coat"):
    """Full male sleeves + deltoid shoulder yoke wrapping seamlessly from collar/chest out over elbows under bracers."""
    sleeve = PbrPart(sleeve_kind)
    for s, side_name in ((1.0, "l"), (-1.0, "r")):
        sh, ua, fa, hd = f"shoulder_{side_name}", f"upperarm_{side_name}", f"forearm_{side_name}", f"hand_{side_name}"
        sleeve.add_shell(
            lambda u, v, s_h=sh, u_a=ua, sd=s: body.limb_surface(
                s_h, u_a, 0.25 + 0.90 * v, 2.0 * math.pi * u, lift=0.012, side=sd, filter_bones=(s_h, u_a, "chest")
            ),
            20, 8, 0.0048, u_closed=True,
        )
        sleeve.add_shell(
            lambda u, v, s_h=sh, u_a=ua, f_a=fa, sd=s: body.limb_surface(
                u_a, f_a, -0.18 + 1.18 * v, 2.0 * math.pi * u, lift=0.0098, side=sd, filter_bones=(s_h, u_a, f_a)
            ),
            20, 12, 0.0045, u_closed=True,
        )
        sleeve.add_shell(
            lambda u, v, u_a=ua, f_a=fa, h_d=hd, sd=s: body.limb_surface(
                f_a, h_d, 0.0 + 0.34 * v, 2.0 * math.pi * u, lift=0.0072, side=sd, filter_bones=(u_a, f_a)
            ),
            20, 6, 0.0040, u_closed=True,
        )
    parts.append(sleeve)


def add_female_briefs_and_belt(parts, body, leather_kind="dark_leather", metal_kind="dark_bronze", trim_kind="antique_gold",
                               add_pouches=True):
    pelvis_y = float(body.joint("pelvis")[1])
    y_belt = pelvis_y - 0.008
    y_shorts_bot = pelvis_y - 0.135
    dark = PbrPart(leather_kind)
    gold = PbrPart(trim_kind)
    metal = PbrPart(metal_kind)

    def shorts_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.024 * max(0.0, math.cos(az)) ** 2
        side_cut = 0.050 * (math.sin(az) ** 2)
        y_top = y_belt + 0.006 + dip
        y = y_top + (y_shorts_bot + side_cut - y_top) * v
        return body.torso_surface(y, az, lift=0.005)

    dark.add_shell(shorts_fn, 36, 10, 0.0042, u_closed=True)

    def belt_fn(u, v):
        az = (2.0 * u - 1.0) * math.pi
        dip = -0.022 * max(0.0, math.cos(az)) ** 2
        y = y_belt + 0.024 - 0.048 * v + dip
        return body.torso_surface(y, az, lift=0.0115)

    dark.add_shell(belt_fn, 36, 4, 0.006, u_closed=True, uv_scale=(3.0, 1.0))
    gold.add_sweep(0.0036, [belt_fn(k / 36.0, 0.0)[0] + belt_fn(k / 36.0, 0.0)[1] * 0.0065 for k in range(36)], sides=6, closed=True)
    gold.add_sweep(0.0036, [belt_fn(k / 36.0, 1.0)[0] + belt_fn(k / 36.0, 1.0)[1] * 0.0065 for k in range(36)], sides=6, closed=True)
    pb, nb = body.torso_surface(y_belt - 0.020, 0.0, lift=0.019)
    gold.add_box(pb, (0.028, 0.024, 0.008))
    metal.add_box(pb + nb * 0.004, (0.018, 0.015, 0.006))

    if add_pouches:
        for az_p in (-1.35, -0.78, 0.78, 1.35):
            pp, np_v = body.torso_surface(y_belt - 0.024, az_p, lift=0.017)
            tx = np.array([math.cos(az_p), 0.0, -math.sin(az_p)], dtype=np.float32)
            R = np.column_stack([tx, np.array([0.0, 1.0, 0.0], dtype=np.float32), np_v])
            dark.add_box(pp, (0.019, 0.025, 0.011), basis=R)
            gold.add_rivet(pp + np_v * 0.012, np_v, 0.0048, 0.0032)
    parts.extend([dark, gold, metal])
    return y_belt

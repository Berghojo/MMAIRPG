#!/usr/bin/env python3
"""Converts the MakeHuman base mesh, morph targets and default rig weights into assets/human/makehuman.mhb.

The MakeHuman *assets* (base mesh, targets, rig, skins) are CC0 since September 2020; no MakeHuman code
is used. Run with the `makehuman/data` folder of a MakeHuman checkout:

    uv run -q --with numpy python tools/import_makehuman.py <makehuman/data> [out.mhb] [eyelashes proxy dir]

With an eyelashes proxy (e.g. eyelashes/eyelashes01 of the system assets) the lash helper mesh takes the
proxy's UVs, which match its strand texture (baked by tools/bake_human_skin.py).

Binary layout (little endian), read by game/content/humanbody.cpp:
    "MMHB" u32 version
    u32 nVerts, f32[3] * nVerts            base positions in metres (+Y up, +Z forward, character's left = +X)
    u32 nMeshes, per mesh: str name, u32 nRv, (u32 vert, f32 u, f32 v) * nRv, u32 nTri, u32[3] * nTri
    u32 nTargets, per target: str name, u32 n, (u16 vert, i16 dx, dy, dz) * n   deltas in 1/50000 m
    u32 nJoints, per joint: str name, u8 n, u16[n] verts                        joint = mean of its verts
    u32 nGroups, str * nGroups                                                   pose groups (our bones, fingers)
    per vert: u8 group[4], u8 weight[4]                                          weights sum to 255
str = u8 length + bytes.
"""
import json
import os
import struct
import sys

import numpy as np

DELTA_UNIT = 1.0 / 50000.0  # metres per delta step
DM = 0.1                     # MakeHuman units are decimetres

# --- pose groups: our humanoid bones plus finger segments (curled separately, skinned to the hand)
SIDES = (("L", "l"), ("R", "r"))  # MakeHuman .L = character's left = +X = our side 0
GROUPS = ["pelvis", "spine", "chest", "neck", "head"]
for _, s in SIDES:
    GROUPS += [f"shoulder_{s}", f"upperarm_{s}", f"forearm_{s}", f"hand_{s}", f"thigh_{s}", f"shin_{s}", f"foot_{s}"]
for _, s in SIDES:
    for f in range(1, 6):
        for k in range(1, 4):
            GROUPS.append(f"finger{f}-{k}_{s}")


def group_of(bone):
    base, _, side = bone.partition(".")
    s = {"L": "l", "R": "r"}.get(side)
    if base in ("root", "spine05") or base == "pelvis":
        return "pelvis"
    if base in ("spine04", "spine03"):
        return "spine"
    if base in ("spine02", "spine01", "breast"):
        return "chest"
    if base.startswith("neck"):
        return "neck"
    if base in ("clavicle", "shoulder01"):
        return f"shoulder_{s}"
    if base.startswith("upperarm"):
        return f"upperarm_{s}"
    if base.startswith("lowerarm"):
        return f"forearm_{s}"
    if base == "wrist" or base.startswith("metacarpal"):
        return f"hand_{s}"
    if base.startswith("finger"):
        return f"{base}_{s}"
    if base.startswith("upperleg"):
        return f"thigh_{s}"
    if base.startswith("lowerleg"):
        return f"shin_{s}"
    if base == "foot" or base.startswith("toe"):
        return f"foot_{s}"
    return "head"  # head, jaw, eyes, tongue and the facial muscle bones


def load_obj(path):
    v, vt, faces = [], [], {}
    group = None
    with open(path) as f:
        for line in f:
            if line.startswith("v "):
                v.append([float(x) for x in line.split()[1:4]])
            elif line.startswith("vt "):
                vt.append([float(x) for x in line.split()[1:3]])
            elif line.startswith("g "):
                group = line.split()[1]
            elif line.startswith("f "):
                corners = []
                for c in line.split()[1:]:
                    p = c.split("/")
                    corners.append((int(p[0]) - 1, int(p[1]) - 1 if len(p) > 1 and p[1] else -1))
                faces.setdefault(group, []).append(corners)
    return np.array(v, dtype=np.float64), np.array(vt, dtype=np.float64), faces


def load_target(path):
    idx, d = [], []
    with open(path) as f:
        for line in f:
            if line.startswith("#") or not line.strip():
                continue
            p = line.split()
            idx.append(int(p[0]))
            d.append([float(p[1]), float(p[2]), float(p[3])])
    return np.array(idx, dtype=np.int64), np.array(d, dtype=np.float64).reshape(-1, 3)


def main():
    data = sys.argv[1]
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(here, "..", "assets", "human", "makehuman.mhb")
    v, vt, faces = load_obj(os.path.join(data, "3dobjs", "base.obj"))
    print(f"base: {len(v)} verts, groups {sorted(faces)}")
    lash_uv = {}  # helper vertex -> proxy UV
    if len(sys.argv) > 3:
        name = os.path.basename(os.path.normpath(sys.argv[3]))
        pv, pvt, pfaces = load_obj(os.path.join(sys.argv[3], name + ".obj"))
        refs = []
        reading = False
        for line in open(os.path.join(sys.argv[3], name + ".mhclo")):
            if line.startswith("verts"):
                reading = True
            elif reading and line.split() and line.split()[0].isdigit():
                p = line.split()
                assert len(p) == 1 or float(p[3]) > 0.99, "lash proxy vertices must follow one helper vertex"
                refs.append(int(p[0]))
        assert len(refs) == len(pv)
        for fcs in pfaces.values():
            for fc in fcs:
                for pi, ti in fc:
                    lash_uv[refs[pi]] = pvt[ti]
        print(f"lash proxy {name}: {len(lash_uv)} vertices")
    lo, hi = v.min(0), v.max(0)
    print(f"bounds (dm) {lo} .. {hi}")

    # ---- meshes: body, eyes, eyelashes (triangulated quads, split at UV seams)
    mesh_groups = {
        "body": ["body"],
        "eyes": ["helper-l-eye", "helper-r-eye"],
        "lashes": ["helper-l-eyelashes-1", "helper-l-eyelashes-2", "helper-r-eyelashes-1", "helper-r-eyelashes-2"],
    }
    skel = json.load(open(os.path.join(data, "rigs", "default.mhskel")))
    joints = skel["joints"]
    used = set()
    for gs in mesh_groups.values():
        for g in gs:
            for fc in faces[g]:
                used.update(c[0] for c in fc)
    for vs in joints.values():
        used.update(vs)
    keep = sorted(used)
    remap = {o: i for i, o in enumerate(keep)}
    assert len(keep) < 65536

    meshes = []
    for name, gs in mesh_groups.items():
        rv_index, rvs, tris = {}, [], []
        for g in gs:
            for fc in faces[g]:
                ids = []
                for vi, ti in fc:
                    key = (vi, ti)
                    if key not in rv_index:
                        rv_index[key] = len(rvs)
                        uv = vt[ti] if ti >= 0 else (0.0, 0.0)
                        if name == "lashes" and lash_uv:
                            uv = lash_uv[vi]
                        rvs.append((remap[vi], float(uv[0]), float(uv[1])))
                    ids.append(rv_index[key])
                for k in range(1, len(ids) - 1):
                    tris.append((ids[0], ids[k], ids[k + 1]))
        meshes.append((name, rvs, tris))
        print(f"mesh {name}: {len(rvs)} render verts, {len(tris)} triangles")

    # ---- targets
    T = os.path.join(data, "targets")
    targets = []

    def add_target(name, files):
        acc = {}
        for fpath in files:
            idx, d = load_target(os.path.join(T, fpath + ".target"))
            for i, dd in zip(idx, d):
                acc[i] = acc.get(i, np.zeros(3)) + dd
        entries = [(remap[i], dd) for i, dd in sorted(acc.items()) if i in remap and np.abs(dd).max() * DM >= DELTA_UNIT * 0.5]
        if not entries:
            return
        targets.append((name, entries))

    races, genders, ages = ("african", "asian", "caucasian"), ("female", "male"), ("young", "old")
    levels = ("min", "average", "max")
    for r in races:
        for g in genders:
            for a in ages:
                add_target(f"race/{r}-{g}-{a}", [f"macrodetails/{r}-{g}-{a}"])
    for g in genders:
        for a in ages:
            for m in levels:
                for w in levels:
                    add_target(f"universal/{g}-{a}-{m}muscle-{w}weight", [f"macrodetails/universal-{g}-{a}-{m}muscle-{w}weight"])
                    add_target(f"proportions/{g}-{a}-{m}muscle-{w}weight",
                               [f"macrodetails/proportions/{g}-{a}-{m}muscle-{w}weight-idealproportions"])
    for a in ages:
        for cup in levels:
            for firm in levels:
                if cup == "average" and firm == "average":
                    continue
                add_target(f"breast/{a}-{cup}cup-{firm}firmness",
                           [f"breast/female-{a}-averagemuscle-averageweight-{cup}cup-{firm}firmness"])

    def both(path):  # left + right halves of a symmetric target
        d, f = os.path.split(path)
        return [os.path.join(d, "l-" + f), os.path.join(d, "r-" + f)]

    # detail targets: one name per slider direction (see SLIDER_TARGETS in humanbody.cpp)
    details = {
        "shoulders": ("measure/measure-shoulder-dist-decr", "measure/measure-shoulder-dist-incr"),
        "chest": ("measure/measure-bust-circ-decr", "measure/measure-bust-circ-incr"),
        "waist": ("measure/measure-waist-circ-decr", "measure/measure-waist-circ-incr"),
        "hips": ("measure/measure-hips-circ-decr", "measure/measure-hips-circ-incr"),
        "buttocks": ("buttocks/buttocks-volume-decr", "buttocks/buttocks-volume-incr"),
        "arms": ("measure/measure-upperarm-circ-decr", "measure/measure-upperarm-circ-incr"),
        "legs": ("measure/measure-thigh-circ-decr", "measure/measure-thigh-circ-incr"),
        "neck": ("measure/measure-neck-circ-decr", "measure/measure-neck-circ-incr"),
        "neck-length": ("measure/measure-neck-height-decr", "measure/measure-neck-height-incr"),
        "head-horiz": ("head/head-scale-horiz-decr", "head/head-scale-horiz-incr"),
        "head-vert": ("head/head-scale-vert-decr", "head/head-scale-vert-incr"),
        "head-depth": ("head/head-scale-depth-decr", "head/head-scale-depth-incr"),
        "forehead": ("forehead/forehead-scale-vert-decr", "forehead/forehead-scale-vert-incr"),
        "jaw": ("chin/chin-bones-decr", "chin/chin-bones-incr"),
        "chin-width": ("chin/chin-width-decr", "chin/chin-width-incr"),
        "chin-length": ("chin/chin-height-decr", "chin/chin-height-incr"),
        "chin-jut": ("chin/chin-prognathism-decr", "chin/chin-prognathism-incr"),
        "cheekbones": (both("cheek/cheek-bones-decr"), both("cheek/cheek-bones-incr")),
        "cheeks": (both("cheek/cheek-volume-decr"), both("cheek/cheek-volume-incr")),
        "brow-height": ("eyebrows/eyebrows-trans-down", "eyebrows/eyebrows-trans-up"),
        "brow-depth": ("eyebrows/eyebrows-trans-backward", "eyebrows/eyebrows-trans-forward"),
        "eye-size": (both("eyes/eye-scale-decr"), both("eyes/eye-scale-incr")),
        "eye-spacing": (both("eyes/eye-trans-in"), both("eyes/eye-trans-out")),
        "eye-height": (both("eyes/eye-trans-down"), both("eyes/eye-trans-up")),
        "eye-depth": (both("eyes/eye-push1-out"), both("eyes/eye-push1-in")),
        "eye-tilt": (both("eyes/eye-corner2-down"), both("eyes/eye-corner2-up")),
        "eye-fold": (both("eyes/eye-eyefold-angle-down"), both("eyes/eye-eyefold-angle-up")),
        "eye-open": (both("eyes/eye-height2-decr"), both("eyes/eye-height2-incr")),
        "nose-length": ("nose/nose-scale-vert-decr", "nose/nose-scale-vert-incr"),
        "nose-width": ("nose/nose-scale-horiz-decr", "nose/nose-scale-horiz-incr"),
        "nose-bridge": ("nose/nose-hump-decr", "nose/nose-hump-incr"),
        "nose-tip": ("nose/nose-point-down", "nose/nose-point-up"),
        "nose-volume": ("nose/nose-volume-decr", "nose/nose-volume-incr"),
        "mouth-width": ("mouth/mouth-scale-horiz-decr", "mouth/mouth-scale-horiz-incr"),
        "mouth-height": ("mouth/mouth-trans-down", "mouth/mouth-trans-up"),
        "lip-upper": ("mouth/mouth-upperlip-volume-decr", "mouth/mouth-upperlip-volume-incr"),
        "lip-lower": ("mouth/mouth-lowerlip-volume-decr", "mouth/mouth-lowerlip-volume-incr"),
        "cupidsbow": ("mouth/mouth-cupidsbow-decr", "mouth/mouth-cupidsbow-incr"),
        "mouth-corners": ("mouth/mouth-angles-down", "mouth/mouth-angles-up"),
        "ear-size": (both("ears/ear-scale-decr"), both("ears/ear-scale-incr")),
        "ear-point": (both("ears/ear-shape-round"), both("ears/ear-shape-pointed")),
        "stomach": ("stomach/stomach-pregnant-decr", "stomach/stomach-pregnant-incr"),
        "torso-v": ("torso/torso-vshape-decr", "torso/torso-vshape-incr"),
    }
    for name, (dec, inc) in details.items():
        add_target(name + "-decr", dec if isinstance(dec, list) else [dec])
        add_target(name + "-incr", inc if isinstance(inc, list) else [inc])
    total = sum(len(e) for _, e in targets)
    print(f"{len(targets)} targets, {total} deltas ({total * 8 / 1e6:.1f} MB)")

    # ---- joints: bone heads/tails as helper vertex sets
    jnames = sorted(joints)

    # ---- weights: MakeHuman bones -> pose groups, top 4 per vertex
    weights = json.load(open(os.path.join(data, "rigs", "default_weights.mhw")))["weights"]
    acc = [dict() for _ in keep]
    missing = set()
    for bone, pairs in weights.items():
        g = group_of(bone)
        if g not in GROUPS:
            missing.add((bone, g))
            continue
        gi = GROUPS.index(g)
        for vi, w in pairs:
            if vi in remap:
                a = acc[remap[vi]]
                a[gi] = a.get(gi, 0.0) + w
    assert not missing, missing
    packed = []
    unweighted = 0
    for a in acc:
        top = sorted(a.items(), key=lambda kv: -kv[1])[:4]
        s = sum(w for _, w in top)
        if s <= 0:
            unweighted += 1
            top, s = [(GROUPS.index("head"), 1.0)], 1.0
        q = [int(round(w / s * 255)) for _, w in top]
        q[0] += 255 - sum(q)
        gs = [g for g, _ in top] + [0] * (4 - len(top))
        q += [0] * (4 - len(q))
        packed.append((gs, q))
    print(f"{unweighted} vertices without weights (joint helpers)")

    # ---- write
    def s(b, text):
        e = text.encode()
        b += struct.pack("<B", len(e)) + e

    b = bytearray(b"MMHB") + struct.pack("<I", 1)
    b += struct.pack("<I", len(keep))
    b += (v[keep] * DM).astype("<f4").tobytes()
    b += struct.pack("<I", len(meshes))
    for name, rvs, tris in meshes:
        s(b, name)
        b += struct.pack("<I", len(rvs))
        b += b"".join(struct.pack("<Iff", *rv) for rv in rvs)
        b += struct.pack("<I", len(tris))
        b += np.array(tris, dtype="<u4").tobytes()
    b += struct.pack("<I", len(targets))
    for name, entries in targets:
        s(b, name)
        b += struct.pack("<I", len(entries))
        idx = np.array([e[0] for e in entries], dtype="<u2")
        d = np.round(np.array([e[1] for e in entries]) * DM / DELTA_UNIT)
        assert np.abs(d).max() < 32767, name
        rec = np.zeros(len(entries), dtype=[("i", "<u2"), ("d", "<i2", 3)])
        rec["i"], rec["d"] = idx, d.astype(np.int16)
        b += rec.tobytes()
    b += struct.pack("<I", len(jnames))
    for j in jnames:
        s(b, j)
        vs = joints[j]
        b += struct.pack("<B", len(vs)) + np.array([remap[x] for x in vs], dtype="<u2").tobytes()
    b += struct.pack("<I", len(GROUPS))
    for g in GROUPS:
        s(b, g)
    for gs, q in packed:
        b += struct.pack("<4B4B", *gs, *q)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(b)
    print(f"wrote {out}: {len(b) / 1e6:.2f} MB")


if __name__ == "__main__":
    main()

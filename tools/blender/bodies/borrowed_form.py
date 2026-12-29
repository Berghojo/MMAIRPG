"""Carries the anatomy of the CC0 bodies in sources/ (README.md there) over to our own mesh, so weights, UVs, clothes and
animations stay valid: the bones of our body are laid into theirs, the skin is drawn onto their surface, and the result
is turned back into our bind pose. Head, hands and feet stay ours."""
import os

import numpy as np

from mm_sculpt import evened_out, smoothstep

SOURCES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sources")
CHAINS = {"pelvis": ("hips", "waist"), "spine": ("waist", "ribs"), "chest": ("ribs", "neck"), "neck": ("neck", "skull"),
          "shoulder_l": ("neck", "upperarm_l"), "upperarm_l": ("upperarm_l", "forearm_l"), "forearm_l": ("forearm_l", "hand_l"),
          "hand_l": ("forearm_l", "hand_l"), "thigh_l": ("thigh_l", "shin_l"), "shin_l": ("shin_l", "foot_l"), "foot_l": ("shin_l", "foot_l"),
          "head": ("neck", "skull")}
"""First guess of the borrowed bodies' joints (metres, left side), refined by the fit."""
JOINTS = {
    "male": {"hips": (0, 0.86, 0.02), "waist": (0, 0.98, 0.03), "ribs": (0, 1.12, 0.03), "neck": (0, 1.40, -0.01), "skull": (0, 1.50, 0.03),
             "upperarm_l": (0.185, 1.335, -0.02), "forearm_l": (0.29, 1.09, 0.0), "hand_l": (0.375, 0.88, 0.06),
             "thigh_l": (0.095, 0.86, 0.02), "shin_l": (0.155, 0.46, 0.0), "foot_l": (0.18, 0.09, -0.05)},
    "female": {"hips": (0, 0.86, 0.02), "waist": (0, 0.98, 0.04), "ribs": (0, 1.10, 0.03), "neck": (0, 1.365, 0.0), "skull": (0, 1.46, 0.03),
               "upperarm_l": (0.165, 1.30, -0.01), "forearm_l": (0.255, 1.07, -0.01), "hand_l": (0.345, 0.86, 0.05),
               "thigh_l": (0.09, 0.86, 0.02), "shin_l": (0.12, 0.45, 0.0), "foot_l": (0.13, 0.09, -0.05)}}
SURFACE_PASSES = ((24, 0.10), (16, 0.08), (12, 0.06), (8, 0.05), (6, 0.04), (4, 0.04), (3, 0.03), (2, 0.03), (2, 0.03), (1, 0.03))
SAME_SIDE = 0.35


def our_joints(body):
    neck, pelvis, thigh = body.joint("neck"), body.joint("pelvis"), body.joint("thigh_l")
    chest, spine, head = body.joint("chest"), body.joint("spine"), body.joint("head")
    found = {name: body.joint(name) for name in ("upperarm_l", "forearm_l", "hand_l", "thigh_l", "shin_l", "foot_l")}
    found.update(hips=np.array([0, thigh[1], pelvis[2]]), waist=spine, ribs=chest, neck=neck, skull=head)
    return found


def turn_between(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), a @ b
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def carried(ours, theirs, girth):
    """Per bone the affine map from our bind pose into theirs; `girth`: scale across the bone."""
    maps = {}
    for bone, (start, end) in CHAINS.items():
        way, target = ours[end] - ours[start], theirs[end] - theirs[start]
        along = way / np.linalg.norm(way)
        stretch = np.linalg.norm(target) / np.linalg.norm(way)
        across = girth if np.isscalar(girth) else girth[bone]
        scale = across * np.eye(3) + (stretch - across) * np.outer(along, along)
        matrix = turn_between(way, target) @ scale
        maps[bone] = matrix, theirs[start] - matrix @ ours[start]
    return maps


def blended(body, maps):
    """One affine map per vertex, blended like the skinning; the right side mirrors the left."""
    mirror = np.diag([-1.0, 1.0, 1.0])
    matrices, moves = np.zeros((len(body.rest), 3, 3)), np.zeros((len(body.rest), 3))
    known = np.zeros(len(body.rest))
    for bone, (matrix, move) in maps.items():
        for name, m, t in ((bone, matrix, move), (bone[:-2] + "_r", mirror @ matrix @ mirror, mirror @ move)) if bone.endswith("_l") else ((bone, matrix, move),):
            share = body.weight((name,))
            matrices += share[:, None, None] * m
            moves += share[:, None] * t
            known += share
    lost = known < 1e-6
    matrices[lost], moves[lost], known[lost] = maps["head"][0], maps["head"][1], 1
    return matrices / known[:, None, None], moves / known[:, None]


def placed(points, matrices, moves):
    return np.einsum("nij,nj->ni", matrices, points) + moves


class Surface:
    def __init__(self, name):
        from scipy.spatial import cKDTree
        source = np.load(os.path.join(SOURCES, name + ".npz"))
        self.points, faces = source["points"].astype(float), source["faces"].astype(int)
        a, b, c = (self.points[faces[:, k]] for k in range(3))
        across = np.cross(b - a, c - a)
        self.normals = np.zeros_like(self.points)
        for k in range(3):
            np.add.at(self.normals, faces[:, k], across)
        self.normals /= np.maximum(np.linalg.norm(self.normals, axis=1), 1e-12)[:, None]
        self.tree = cKDTree(self.points)

    def height(self):
        return np.ptp(self.points[:, 1])

    def gap(self, points, normals, reach, near=12):
        """Way from each point along the surface normal to the borrowed skin facing the same way; nan where none is near."""
        away, index = self.tree.query(points, k=near)
        facing = (self.normals[index] * normals[:, None]).sum(2)
        cost = np.where(facing > SAME_SIDE, away, np.inf)
        best = cost.argmin(1)
        row = np.arange(len(points))
        chosen, found = index[row, best], cost[row, best] < reach
        n = self.normals[chosen]
        step = ((self.points[chosen] - points) * n).sum(1)[:, None] * n
        return np.where(found[:, None], step, np.nan)


def kept_ours(body):
    """1 where the borrowed shape counts: fades out before the head, the hands and the feet."""
    wrist, elbow = body.joint("hand_l"), body.joint("forearm_l")
    side = np.abs(body.rest) * (1, 0, 0) + body.rest * (0, 1, 1)
    along = ((side - elbow) @ (wrist - elbow)) / ((wrist - elbow) @ (wrist - elbow))
    arm = body.weight(("forearm_l", "forearm_r", "hand_l", "hand_r"))
    hands = np.where(arm > 0.5, 1 - smoothstep(0.72, 0.96, along), 1.0)
    ankle, neck = body.joint("foot_l")[1], body.joint("neck")[1]
    feet = smoothstep(ankle + 0.03, ankle + 0.12, body.rest[:, 1])
    throat = 1 - smoothstep(neck - 0.01, neck + 0.05, body.rest[:, 1])
    face = 1 - smoothstep(0.35, 0.75, body.weight(("head",)))
    return hands * feet * throat * face


def fit_joints(body, surface, ours, guess):
    """Moves the borrowed joints and the girths until our skin lies on theirs as well as rigid bones allow."""
    from scipy.optimize import least_squares
    names = list(guess)
    limbs = [b for b in CHAINS if b not in ("head", "hand_l", "foot_l")]
    counts = (kept_ours(body) > 0.9) & (body.rest[:, 0] > -0.01)
    chosen = np.flatnonzero(counts)[::4]
    start = surface.height() / np.ptp(body.rest[:, 1])

    def opened(v):
        theirs = {n: np.array(guess[n], float) + v[3 * k:3 * k + 3] * ((0, 1, 1) if guess[n][0] == 0 else (1, 1, 1)) for k, n in enumerate(names)}
        girth = dict.fromkeys(CHAINS, start)
        girth.update({b: start * np.exp(v[3 * len(names) + k]) for k, b in enumerate(limbs)})
        return theirs, girth

    values = np.zeros(3 * len(names) + len(limbs))
    for reach in (0.12, 0.08, 0.06, 0.05):
        theirs, girth = opened(values)
        matrices, moves = blended(body, carried(ours, theirs, girth))
        body.p = placed(body.rest, matrices, moves)
        gap = surface.gap(body.p[chosen], body.normals()[chosen], reach)
        found = ~np.isnan(gap[:, 0])
        rows, aim = chosen[found], (body.p[chosen] + gap)[found]
        facing = body.normals()[rows]
        small = type("Part", (), {"rest": body.rest[rows], "weight": lambda self, n: weights[tuple(n)]})()
        weights = {(b,): body.weight((b,))[rows] for name in CHAINS for b in {name, name[:-2] + "_r" if name.endswith("_l") else name}}

        def misses(v):
            m, t = blended(small, carried(ours, *opened(v)))
            return np.concatenate([((placed(small.rest, m, t) - aim) * facing).sum(1) * 10, v[:3 * len(names)] * 6, v[3 * len(names):] * 0.6])

        values = least_squares(misses, values, max_nfev=12).x
    return opened(values)


def borrow_form(body, name):
    """Gives `body` the shape of the borrowed one."""
    ours, surface = our_joints(body), Surface(name)
    theirs, girth = fit_joints(body, surface, ours, JOINTS[name])
    counts = kept_ours(body)
    fitted, fitted_moves = blended(body, carried(ours, theirs, girth))
    body.p = placed(body.rest, fitted, fitted_moves)
    for passes, reach in SURFACE_PASSES:
        gap = surface.gap(body.p, body.normals(), reach)
        found = (~np.isnan(gap[:, 0])).astype(float)
        step = evened_out(body, np.nan_to_num(gap), passes) / np.maximum(evened_out(body, found, passes), 0.15)[:, None]
        body.p += step
    left = surface.gap(body.p, body.normals(), 0.05)
    even = surface.height() / np.ptp(body.rest[:, 1])
    matrices, moves = blended(body, carried(ours, theirs, even))
    turned_back = np.linalg.solve(matrices, (body.p - moves)[..., None])[..., 0]
    body.p = body.rest + (turned_back - body.rest) * counts[:, None]
    print(name, "rest distance mm", np.nanmean(np.linalg.norm(left[counts > 0.9], axis=1)).round(4) * 1000,
          "joints", {k: v.round(3).tolist() for k, v in theirs.items()}, "girth", {k: round(v / even, 2) for k, v in girth.items()})

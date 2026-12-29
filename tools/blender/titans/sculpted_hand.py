"""A hand from the CC0 body sculpt (bodies/sources/README.md), cut at the wrist and posed at its real joints.

Right hand of `Titan.hand`: wrist at the origin, fingers along -Z, palm towards +X, thumb towards -Y, `size` from wrist to fingertip.
"""

import functools
import heapq
import math
import os

import numpy as np

SOURCE = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "bodies", "sources", "male.npz")
PHALANGES = (0.47, 0.28, 0.25)
THUMB = (0.40, 0.33, 0.27)
VISIBLE_SHARE, THUMB_VISIBLE = 0.70, 0.62
FINGERS = 5


def unit(v):
    return v / np.linalg.norm(v)


def turn(axis, angle):
    x, y, z = unit(axis)
    k = np.array(((0, -z, y), (z, 0, -x), (-y, x, 0)))
    return np.eye(3) + math.sin(angle) * k + (1 - math.cos(angle)) * k @ k


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def cut_out():
    data = np.load(SOURCE)
    points, faces = data["points"].astype(float), data["faces"].astype(int)
    arm = points[:, 0] > 0.2
    low = points[(points[:, 0] > 0.33) & (points[:, 1] < 1.0)]
    tip = low[np.argmin(low[:, 1])]
    side = points[(points[:, 0] > 0.28) & (points[:, 1] > 1.0) & (points[:, 1] < 1.1)].mean(0)
    along = unit(tip - side)
    far = (points - tip) @ along
    keep = arm & (far > -0.215) & (points[:, 0] > 0.28)
    number = np.cumsum(keep) - 1
    chosen = faces[keep[faces].all(axis=1)]
    return points[keep], number[chosen], far[keep]


def neighbours(points, faces):
    near = [{} for _ in points]
    for a, b, c in faces:
        for i, j in ((a, b), (b, c), (c, a)):
            near[i][j] = near[j][i] = float(np.linalg.norm(points[i] - points[j]))
    return near


def walk(near, start):
    reach = np.full(len(near), np.inf)
    reach[start] = 0
    line = [(0.0, int(i)) for i in start]
    while line:
        d, i = heapq.heappop(line)
        if d > reach[i]:
            continue
        for j, w in near[i].items():
            if d + w < reach[j]:
                reach[j] = d + w
                heapq.heappush(line, (d + w, j))
    return reach


def branches(near, reach):
    """Fingers are the five branches that stay apart longest when the hand is flooded from the tips."""
    root, tips, members, done = {}, {}, {}, []

    def find(i):
        while root[i] != i:
            root[i] = root[root[i]]
            i = root[i]
        return i

    for i in np.argsort(-np.where(np.isfinite(reach), reach, -1)):
        i = int(i)
        if not np.isfinite(reach[i]):
            continue
        root[i], tips[i], members[i] = i, i, [i]
        for j in near[i]:
            if j not in root:
                continue
            a, b = find(i), find(j)
            if a == b:
                continue
            if reach[tips[a]] > reach[tips[b]]:
                a, b = b, a
            if reach[tips[a]] - reach[i] > 0.02:
                done.append((reach[tips[a]] - reach[i], tips[a], reach[i], list(members[a])))
                done.append((reach[tips[b]] - reach[i], tips[b], reach[i], list(members[b])))
            root[a] = b
            members[b] += members[a]
    best = {}
    for long, tip, level, inside in sorted(done, key=lambda d: d[0]):
        best.setdefault(tip, (long, level, inside))
    return [(tip, level, np.array(inside)) for tip, (long, level, inside) in sorted(best.items(), key=lambda b: -b[1][0])[:FINGERS]]


def middle_line(points, reach, inside, level, tip):
    high = reach[tip]
    cuts = np.linspace(level, high, 9)
    line = [points[inside][(reach[inside] >= a) & (reach[inside] < b)].mean(0) for a, b in zip(cuts[:-1], cuts[1:])]
    return np.array(line + [points[tip]])


def along_line(line, share):
    steps = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    return np.array([np.interp(share * steps[-1], steps, line[:, k]) for k in range(3)])


@functools.lru_cache(None)
def sculpt():
    points, faces, far = cut_out()
    near = neighbours(points, faces)
    reach = walk(near, np.flatnonzero(far < far.min() + 0.012))
    found = []
    for tip, level, inside in branches(near, reach):
        line = middle_line(points, reach, inside, level, tip)
        found.append(line)
    thumb = min(range(FINGERS), key=lambda k: np.dot(found[k][-1] - points[far < far.min() + 0.02].mean(0), unit(np.mean([f[-1] for f in found], 0) - points[far < far.min() + 0.02].mean(0))))
    fingers = [f for k, f in enumerate(found) if k != thumb]
    fingers.sort(key=lambda f: np.linalg.norm(f[0] - found[thumb][-1]))
    order = [found[thumb], *fingers]
    joints = []
    for k, line in enumerate(order):
        visible = THUMB_VISIBLE if k == 0 else VISIBLE_SHARE
        long = np.linalg.norm(np.diff(line, axis=0), axis=1).sum()
        whole = np.vstack((line[0] - unit(line[2] - line[0]) * long * (1 / visible - 1), line))
        shares = np.cumsum((0,) + (THUMB if k == 0 else PHALANGES))
        joints.append(np.array([along_line(whole, s) for s in shares]))
    wrist = points[far < far.min() + 0.02].mean(0)
    down = unit(joints[2][0] - wrist)
    across = joints[1][0] - joints[4][0]
    across = unit(across - down * across.dot(down))
    palm = np.cross(across, down)
    frame = np.array((palm, -across, -down))
    mirrored = np.linalg.det(frame) < 0
    size = np.linalg.norm(joints[2][-1] - wrist)
    place = lambda q: (q - wrist) @ frame.T / size
    points, joints = place(points), [place(j) for j in joints]
    inwards = np.mean([j[-1][0] - j[0][0] for j in joints[1:]])
    if inwards < 0:
        points, joints, mirrored = points * (-1, 1, 1), [j * (-1, 1, 1) for j in joints], not mirrored
    return points, faces[:, ::-1] if mirrored else faces, joints


def finer(points, faces):
    """One step of Loop's subdivision: every triangle becomes four, rounded."""
    edges = np.sort(np.concatenate((faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]])), axis=1)
    pairs, where, count = np.unique(edges, axis=0, return_inverse=True, return_counts=True)
    where = where.reshape(3, -1)
    opposite = np.zeros((len(pairs), 3))
    for k, corner in enumerate((2, 0, 1)):
        np.add.at(opposite, where[k], points[faces[:, corner]])
    ends = points[pairs].sum(1)
    inner = count == 2
    middle = np.where(inner[:, None], ends * 0.375 + opposite * 0.125, ends * 0.5)
    around, grade = np.zeros_like(points), np.zeros(len(points))
    for a, b in ((0, 1), (1, 0)):
        np.add.at(around, pairs[:, a], points[pairs[:, b]])
        np.add.at(grade, pairs[:, a], 1)
    share = np.where(grade > 3, 3 / (8 * np.maximum(grade, 1)), 3 / 16)
    rim = np.zeros(len(points), bool)
    rim[pairs[~inner].ravel()] = True
    old = np.where(rim[:, None], points, points * (1 - grade * share)[:, None] + around * share[:, None])
    e = where + len(points)
    a, b, c = faces.T
    return np.vstack((old, middle)), np.vstack((np.c_[a, e[0], e[2]], np.c_[b, e[1], e[0]], np.c_[c, e[2], e[1]], e.T))


def nearest(points, chain):
    """For every point: distance to the finger's line and how far along it lies, in lengths of the line's bones."""
    best, place = np.full(len(points), np.inf), np.zeros(len(points))
    for k, (a, b) in enumerate(zip(chain[:-1], chain[1:])):
        d = b - a
        t = (points - a) @ d / d.dot(d)
        lies = np.clip(t, -3.0 if k == 0 else 0.0, 1.0 if k < len(chain) - 2 else 1.5)
        away = np.linalg.norm(points - a - lies[:, None] * d, axis=1)
        closer = away < best
        best[closer], place[closer] = away[closer], k + lies[closer]
    return best, place


def posed(curl, spread=0.0, thumb=0.0, details=1):
    """Points, faces and for every point its finger and its place along it. `curl` as in `Titan.hand`: index to little finger."""
    points, faces, joints = sculpt()
    for _ in range(details):
        points, faces = finer(points, faces)
    found = [nearest(points, chain) for chain in joints]
    away = np.array([f[0] for f in found])
    finger = np.argmin(away, axis=0)
    place = np.choose(finger, [f[1] for f in found])
    out, bent = points.copy(), []
    curls = list(curl) if isinstance(curl, (list, tuple)) else [curl] * 4
    for k, chain in enumerate(joints):
        mine = finger == k
        moved, line = points[mine].copy(), chain.copy()
        where = place[mine]
        for bone in range(3):
            first = line[bone + 1] - line[bone]
            if k == 0:
                axis, angle = np.array((0.0, 0.35, 1.0)), (-thumb * 0.8, 0, 0)[bone]
                if bone:
                    axis, angle = np.cross(first, (1.0, 0.4, 0.0)), thumb * 0.35
            else:
                want = curls[k - 1] * (0.7 + bone)
                has = math.atan2(first[0], -first[2])
                axis, angle = np.array((0.0, -1.0, 0.0)), want - has
            r = turn(axis, angle)
            if bone == 0 and k and spread:
                r = turn((1.0, 0, 0), spread * (k - 2.5) / 1.5) @ r
            share = smooth((where - bone) / 0.36 + 0.5)
            pivot = line[bone].copy()
            turned = (moved - pivot) @ r.T + pivot
            moved += (turned - moved) * share[:, None]
            line[bone:] = (line[bone:] - pivot) @ r.T + pivot
        out[mine] = moved
        bent.append(line)
    return out, faces, finger, place, bent


def outward(points, faces):
    a, b, c = (points[faces[:, k]] for k in range(3))
    n = np.zeros_like(points)
    flat = np.cross(b - a, c - a)
    for k in range(3):
        np.add.at(n, faces[:, k], flat)
    return n / np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]

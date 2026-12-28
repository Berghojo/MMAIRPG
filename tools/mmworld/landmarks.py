import math

from .mesh import Mesh


def _ring_segments(m, mat, center, radius, segs, w, h, tilt_x=0.0, tilt_z=0.0):
    cx, cy, cz = center
    tx, tz = math.sin(tilt_x), math.sin(tilt_z)
    for k in range(segs):
        a0 = 2.0 * math.pi * k / segs
        a1 = 2.0 * math.pi * (k + 1) / segs
        x0, z0 = math.cos(a0) * radius, math.sin(a0) * radius
        x1, z1 = math.cos(a1) * radius, math.sin(a1) * radius
        y0 = cy + z0 * tx + x0 * tz
        y1 = cy + z1 * tx + x1 * tz
        m.segment_box(mat, (cx + x0, y0, cz + z0), (cx + x1, y1, cz + z1), w, h)


def _cogwheel(m, mat, center, radius, teeth, axis="z", thick=0.55):
    cx, cy, cz = center
    segs = max(16, teeth * 2)
    for k in range(segs):
        a0 = 2.0 * math.pi * k / segs
        a1 = 2.0 * math.pi * (k + 1) / segs
        if axis == "z":
            p0 = (cx + math.cos(a0) * radius, cy + math.sin(a0) * radius, cz)
            p1 = (cx + math.cos(a1) * radius, cy + math.sin(a1) * radius, cz)
        else:
            p0 = (cx, cy + math.sin(a0) * radius, cz + math.cos(a0) * radius)
            p1 = (cx, cy + math.sin(a1) * radius, cz + math.cos(a1) * radius)
        m.segment_box(mat, p0, p1, thick, thick)
    for k in range(teeth):
        a = 2.0 * math.pi * k / teeth
        r0, r1 = radius * 0.96, radius * 1.15
        if axis == "z":
            p0 = (cx + math.cos(a) * r0, cy + math.sin(a) * r0, cz)
            p1 = (cx + math.cos(a) * r1, cy + math.sin(a) * r1, cz)
        else:
            p0 = (cx, cy + math.sin(a) * r0, cz + math.cos(a) * r0)
            p1 = (cx, cy + math.sin(a) * r1, cz + math.cos(a) * r1)
        m.segment_box(mat, p0, p1, thick * 0.85, thick * 0.85)
    for k in range(8):
        a = k * math.pi / 4.0
        if axis == "z":
            p1 = (cx + math.cos(a) * radius, cy + math.sin(a) * radius, cz)
        else:
            p1 = (cx, cy + math.sin(a) * radius, cz + math.cos(a) * radius)
        m.segment_box("iron", center, p1, thick * 0.55, thick * 0.55)
    m.dome("brass", center, radius * 0.22, thick * 1.2, 10, 3)


def clocktower_imperial():
    m = Mesh()
    m.box("ashlar_dark", (-6.2, -1.5, -6.2), (6.2, 2.2, 6.2))
    m.box("ashlar", (-5.5, 2.2, -5.5), (5.5, 9.2, 5.5))
    m.box("brass", (-5.8, 9.0, -5.8), (5.8, 9.6, 5.8))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box("ashlar_dark", (sx * 4.8 - 1.1, 0.0, sz * 4.8 - 1.1), (sx * 4.8 + 1.1, 11.0, sz * 4.8 + 1.1))
            m.cone("copper", (sx * 4.8, 11.0, sz * 4.8), 1.35, 3.2, 8)
            m.cylinder("brass", (sx * 4.8, 14.2, sz * 4.8), 0.14, 1.4, 6, top_radius=0.04)
    m.box("ashlar", (-4.4, 9.6, -4.4), (4.4, 34.0, 4.4))
    for y in (16.0, 23.0, 30.0, 34.0):
        m.box("brass", (-4.8, y - 0.35, -4.8), (4.8, y + 0.35, 4.8))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box("ashlar_dark", (sx * 4.2 - 0.55, 9.6, sz * 4.2 - 0.55), (sx * 4.2 + 0.55, 34.2, sz * 4.2 + 0.55))
    for wy0, wy1 in ((11.2, 15.0), (17.4, 21.8), (24.4, 28.8)):
        for offset in (-1.3, 1.3):
            m.box("lamp_glow", (offset - 0.48, wy0, -4.48), (offset + 0.48, wy1, 4.48), faces="zZ")
            m.box("lamp_glow", (-4.48, wy0, offset - 0.48), (4.48, wy1, offset + 0.48), faces="xX")
    m.box("ashlar_dark", (-4.9, 34.0, -4.9), (4.9, 42.2, 4.9))
    m.box("brass", (-5.3, 42.0, -5.3), (5.3, 42.7, 5.3))
    cy = 38.1
    for face in range(4):
        ang = face * math.pi / 2.0
        nx, nz = math.sin(ang), math.cos(ang)
        tx, tz = math.cos(ang), -math.sin(ang)
        fc = (nx * 4.96, cy, nz * 4.96)
        for k in range(16):
            a0 = 2.0 * math.pi * k / 16.0
            a1 = 2.0 * math.pi * (k + 1) / 16.0
            r = 3.25
            p0 = (fc[0] + tx * math.cos(a0) * r, cy + math.sin(a0) * r, fc[2] + tz * math.cos(a0) * r)
            p1 = (fc[0] + tx * math.cos(a1) * r, cy + math.sin(a1) * r, fc[2] + tz * math.cos(a1) * r)
            m.segment_box("brass", p0, p1, 0.28, 0.28)
            m.poly("lamp_glow", [fc, p0, p1], facing=(nx, 0.0, nz))
        m.segment_box("iron", (fc[0] + nx * 0.14, cy, fc[2] + nz * 0.14),
                      (fc[0] + nx * 0.14 + tx * 0.4, cy + 2.4, fc[2] + nz * 0.14 + tz * 0.4), 0.18, 0.18)
        m.segment_box("iron", (fc[0] + nx * 0.16, cy, fc[2] + nz * 0.16),
                      (fc[0] + nx * 0.16 + tx * 1.9, cy + 0.9, fc[2] + nz * 0.16 + tz * 1.9), 0.20, 0.20)
    m.cylinder("ashlar", (0, 42.7, 0), 3.9, 0.9, 16)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder("brass", (math.cos(a) * 3.2, 43.4, math.sin(a) * 3.2), 0.32, 5.2, 8)
    m.cylinder("lamp_glow", (0, 43.8, 0), 1.85, 4.4, 14)
    m.dome("brass", (0, 45.8, 0), 1.05, 1.3, 12, 4)
    m.cylinder("brass", (0, 48.5, 0), 4.1, 0.65, 16)
    m.dome("copper", (0, 49.0, 0), 3.9, 5.8, 16, 6)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * 3.98 * math.cos(t), 49.0 + 5.9 * math.sin(t), sa * 3.98 * math.cos(t))
               for t in (0.0, 0.38, 0.78, 1.18, 1.52)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.18, 0.18)
    m.cylinder("brass", (0, 54.6, 0), 0.34, 4.2, 8, top_radius=0.06)
    m.dome("lamp_glow", (0, 56.6, 0), 0.55, 0.55, 10, 4)
    m.dome("lamp_glow", (0, 56.6, 0), 0.55, -0.55, 10, 3, flip=True)
    for sx in (-1, 1):
        bx = sx * 9.2
        m.box("ashlar_dark", (bx - 2.6, -1.5, -2.8), (bx + 2.6, 2.2, 2.8))
        m.box("ashlar", (bx - 2.2, 2.2, -2.4), (bx + 2.2, 22.0, 2.4))
        m.box("brass", (bx - 2.5, 21.8, -2.6), (bx + 2.5, 22.5, 2.6))
        m.cone("copper", (bx, 22.5, 0.0), 2.6, 13.5, 8)
        m.cylinder("brass", (bx, 35.8, 0.0), 0.14, 3.0, 6, top_radius=0.03)
        m.segment_box("ashlar", (bx - sx * 2.0, 14.0, 0.0), (sx * 4.4, 21.0, 0.0), 1.4, 1.8)
        m.box("lamp_glow", (bx - 0.65, 11.0, -2.48), (bx + 0.65, 18.0, 2.48), faces="zZ")
        m.quad("fabric_red", (bx - 0.9, 10.2, 2.55), (bx + 0.9, 10.2, 2.55), (bx + 0.9, 3.6, 2.55), (bx - 0.9, 3.6, 2.55), facing=(0, 0, 1))
        m.quad("fabric_red", (bx + 0.9, 10.2, -2.55), (bx - 0.9, 10.2, -2.55), (bx - 0.9, 3.6, -2.55), (bx + 0.9, 3.6, -2.55), facing=(0, 0, -1))
    return m


def blast_furnace_titan():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 8.2, 3.5, 12)
    m.cylinder("iron", (0, 2.0, 0), 7.2, 16.0, 12, top_radius=5.8)
    m.cylinder("molten", (0, 3.2, 0), 5.2, 10.5, 12)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("iron", (ca * 7.6, 1.5, sa * 7.6), (ca * 6.0, 18.5, sa * 6.0), 0.85, 0.85)
    for y in (6.5, 12.5, 18.0):
        m.cylinder("brass", (0, y, 0), 7.4 - y * 0.08, 0.75, 16)
    m.cylinder("brick_soot", (0, 18.0, 0), 5.6, 15.0, 12, top_radius=3.8)
    m.cylinder("iron", (0, 33.0, 0), 4.6, 1.4, 14)
    m.cylinder("iron", (0, 34.4, 0), 3.6, 9.0, 12, top_radius=2.5)
    m.cylinder("molten", (0, 42.6, 0), 2.3, 1.4, 12)
    m.cone("iron_rust", (0, 44.5, 0), 3.2, 2.2, 12)
    _cogwheel(m, "brass", (0.0, 15.5, 6.7), 6.2, 12, axis="z", thick=0.58)
    for sx in (-1, 1):
        m.cylinder("brick_soot", (sx * 7.4, -1.0, -3.2), 2.1, 46.0, 12, top_radius=1.35)
        m.cylinder("iron", (sx * 7.4, 45.0, -3.2), 1.65, 1.2, 12)
        m.cylinder("molten", (sx * 7.4, 46.0, -3.2), 1.15, 0.9, 10)
        for y in (14.0, 26.0, 38.0):
            m.cylinder("brass", (sx * 7.4, y, -3.2), 2.25 - y * 0.015, 0.5, 12)
        m.segment_box("iron_rust", (sx * 4.4, 24.0, -1.0), (sx * 7.4, 30.0, -3.2), 1.15, 1.15)
        m.segment_box("iron_rust", (sx * 5.2, 14.0, -0.5), (sx * 7.4, 18.0, -3.2), 1.15, 1.15)
        m.segment_box("brass", (sx * 3.8, 33.5, 0.0), (sx * 7.4, 38.0, -3.2), 0.45, 0.45)
    m.cylinder("brass", (0, 46.6, 0), 0.35, 7.5, 8, top_radius=0.08)
    return m


def lighthouse_harbor():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -7.0, 0), 7.8, 9.5, 8, top_radius=6.8)
    m.cylinder("ashlar", (0, 2.5, 0), 6.9, 2.2, 8, top_radius=6.2)
    m.cylinder("brass", (0, 4.5, 0), 6.6, 0.55, 12)
    m.box("ashlar_dark", (-2.2, 2.2, -7.2), (2.2, 7.2, -4.6))
    m.box("planks_dark", (-1.3, 2.2, -7.32), (1.3, 5.6, -7.1))
    tiers = ((4.7, 5.4, 4.9, 7.5, "ashlar"), (12.2, 4.9, 4.4, 7.5, "brick_red"),
             (19.7, 4.4, 3.9, 7.5, "ashlar"), (27.2, 3.9, 3.4, 7.5, "brick_red"),
             (34.7, 3.4, 3.0, 4.8, "ashlar"))
    for y0, r0, r1, h, mat in tiers:
        m.cylinder(mat, (0, y0, 0), r0, h, 16, top_radius=r1)
        m.cylinder("brass", (0, y0 + h - 0.25, 0), r1 + 0.22, 0.42, 16)
    for y in (9.5, 17.0, 24.5, 32.0):
        r = 5.2 - (y - 4.7) * 0.068
        for k in range(4):
            a = k * math.pi / 2.0 + y * 0.1
            m.box("lamp_glow", (math.cos(a) * r - 0.55, y - 0.9, math.sin(a) * r - 0.55),
                  (math.cos(a) * r + 0.55, y + 0.9, math.sin(a) * r + 0.55))
    m.cylinder("ashlar_dark", (0, 39.5, 0), 3.3, 1.6, 16, top_radius=4.8)
    m.cylinder("iron", (0, 41.1, 0), 4.9, 0.45, 16)
    _ring_segments(m, "brass", (0, 42.3, 0), 4.75, 16, 0.16, 0.16)
    for k in range(16):
        a = 2.0 * math.pi * k / 16.0
        m.cylinder("iron", (math.cos(a) * 4.7, 41.5, math.sin(a) * 4.7), 0.10, 1.0, 6)
    m.cylinder("lamp_glow", (0, 41.8, 0), 2.55, 5.2, 16)
    m.cylinder("reactor", (0, 43.2, 0), 2.70, 2.4, 16)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder("brass", (math.cos(a) * 3.05, 41.5, math.sin(a) * 3.05), 0.22, 5.8, 8)
    m.cylinder("brass", (0, 47.2, 0), 3.5, 0.55, 16)
    m.dome("copper", (0, 47.6, 0), 3.4, 4.4, 16, 6)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * 3.48 * math.cos(t), 47.6 + 4.48 * math.sin(t), sa * 3.48 * math.cos(t))
               for t in (0.0, 0.45, 0.95, 1.45)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.16, 0.16)
    m.cylinder("brass", (0, 51.8, 0), 0.26, 3.6, 8, top_radius=0.05)
    return m


def aether_observatory():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 10.6, 3.6, 20)
    m.cylinder("ashlar", (0, 1.6, 0), 9.6, 11.4, 20)
    m.cylinder("brass", (0, 12.8, 0), 10.2, 0.75, 20)
    for k in range(12):
        a = 2.0 * math.pi * k / 12.0
        ca, sa = math.cos(a), math.sin(a)
        m.cylinder("ashlar", (ca * 9.8, 1.6, sa * 9.8), 0.62, 11.2, 8)
        m.cylinder("brass", (ca * 9.8, 12.4, sa * 9.8), 0.78, 0.4, 8)
        a_mid = a + math.pi / 12.0
        m.box("reactor", (math.cos(a_mid) * 9.45 - 0.75, 4.2, math.sin(a_mid) * 9.45 - 0.75),
              (math.cos(a_mid) * 9.45 + 0.75, 10.6, math.sin(a_mid) * 9.45 + 0.75))
    m.cylinder("ashlar_dark", (0, 13.5, 0), 8.8, 5.0, 20)
    m.cylinder("brass", (0, 18.3, 0), 9.3, 0.65, 20)
    m.dome("copper", (0, 18.8, 0), 9.0, 9.6, 20, 7)
    for k in range(12):
        a = 2.0 * math.pi * k / 12.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * 9.15 * math.cos(t), 18.8 + 9.75 * math.sin(t), sa * 9.15 * math.cos(t))
               for t in (0.0, 0.35, 0.72, 1.10, 1.48)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.22, 0.22)
    m.segment_box("iron", (0.0, 22.0, 2.5), (0.0, 32.5, 14.5), 2.2, 2.2)
    m.segment_box("brass", (0.0, 25.0, 6.0), (0.0, 26.2, 7.4), 2.55, 2.55)
    m.segment_box("brass", (0.0, 31.4, 13.3), (0.0, 32.8, 14.9), 2.65, 2.65)
    m.dome("reactor", (0.0, 32.6, 14.7), 1.45, 1.2, 12, 4)
    sx, sz = -7.6, -5.8
    m.cylinder("ashlar_dark", (sx, 0.0, sz), 2.9, 28.0, 12, top_radius=2.1)
    m.cylinder("iron", (sx, 28.0, sz), 1.6, 18.0, 10, top_radius=0.55)
    for ry, rr in ((31.0, 4.2), (36.0, 3.3), (41.0, 2.4)):
        _ring_segments(m, "reactor", (sx, ry, sz), rr, 16, 0.34, 0.34)
        _ring_segments(m, "brass", (sx, ry - 0.45, sz), rr + 0.15, 16, 0.16, 0.16)
    m.cylinder("brass", (sx, 45.8, sz), 0.32, 6.4, 8, top_radius=0.06)
    m.dome("reactor", (sx, 50.8, sz), 0.95, 0.95, 12, 4)
    m.dome("reactor", (sx, 50.8, sz), 0.95, -0.95, 12, 3, flip=True)
    return m


def viaduct_arch_gate():
    m = Mesh()
    for sx in (-1, 1):
        tx = sx * 19.5
        m.box("ashlar_dark", (tx - 3.6, -2.0, -4.6), (tx + 3.6, 18.0, 4.6))
        m.box("iron", (tx - 3.9, 17.8, -4.9), (tx + 3.9, 19.0, 4.9))
        m.box("brick_soot", (tx - 3.1, 19.0, -4.1), (tx + 3.1, 36.0, 4.1))
        m.box("brass", (tx - 3.4, 35.8, -4.4), (tx + 3.4, 36.6, 4.4))
        m.box("lamp_glow", (tx - 1.2, 24.0, -4.22), (tx + 1.2, 30.0, 4.22), faces="zZ")
        m.box("neon_red", (tx - 1.8, 13.0, -4.75), (tx + 1.8, 14.6, 4.75), faces="zZ")
        m.cone("iron", (tx, 36.6, 0.0), 4.0, 10.5, 8)
        m.cylinder("brass", (tx, 46.8, 0.0), 0.25, 3.6, 8, top_radius=0.06)
    m.box("iron", (-19.5, 22.0, -3.4), (19.5, 25.4, 3.4))
    m.box("brass", (-19.5, 25.2, -3.7), (19.5, 26.0, 3.7))
    m.box("iron", (-19.5, 31.0, -2.8), (19.5, 33.4, 2.8))
    m.box("brass", (-19.5, 33.2, -3.1), (19.5, 33.9, 3.1))
    for k in range(14):
        a0 = math.pi * k / 14.0
        a1 = math.pi * (k + 1) / 14.0
        p0 = (-math.cos(a0) * 16.5, 11.0 + math.sin(a0) * 11.5, 0.0)
        p1 = (-math.cos(a1) * 16.5, 11.0 + math.sin(a1) * 11.5, 0.0)
        for sz in (-2.6, 2.6):
            m.segment_box("iron", (p0[0], p0[1], sz), (p1[0], p1[1], sz), 0.85, 0.95)
            if k % 2 == 0:
                m.segment_box("iron_rust", (p0[0], p0[1], sz), (p0[0], 22.2, sz), 0.42, 0.42)
    for x in (-12.0, -6.0, 0.0, 6.0, 12.0):
        for sz in (-2.4, 2.4):
            m.segment_box("iron", (x, 25.4, sz), (x, 31.2, sz), 0.45, 0.45)
        m.box("lamp_glow", (x - 0.6, 27.0, -2.95), (x + 0.6, 29.8, 2.95), faces="zZ")
    _cogwheel(m, "brass", (0.0, 28.4, 0.0), 5.6, 12, axis="z", thick=0.55)
    for sx in (-1, 1):
        m.box("neon_red", (sx * 8.5 - 1.4, 22.8, -3.65), (sx * 8.5 + 1.4, 24.4, 3.65), faces="zZ")
    return m


def grand_wind_mill():
    m = Mesh()
    m.cylinder("ashlar", (0, -2.5, 0), 7.6, 7.5, 8, top_radius=6.6)
    m.cylinder("timber", (0, 5.0, 0), 6.8, 0.6, 8)
    m.cylinder("plaster_cream", (0, 5.6, 0), 6.2, 22.0, 8, top_radius=4.1)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("timber", (ca * 6.3, 5.4, sa * 6.3), (ca * 4.2, 27.8, sa * 4.2), 0.42, 0.42)
    for y in (12.0, 19.0, 26.5):
        r = 6.2 - (y - 5.6) * 0.095
        m.cylinder("timber", (0, y, 0), r + 0.25, 0.45, 8)
    for y in (10.0, 16.5, 22.8):
        r = 6.1 - (y - 5.6) * 0.095
        for k in range(4):
            a = k * math.pi / 2.0 + math.pi / 4.0
            m.box("lamp_glow", (math.cos(a) * r - 0.55, y - 0.9, math.sin(a) * r - 0.55),
                  (math.cos(a) * r + 0.55, y + 0.9, math.sin(a) * r + 0.55))
    m.cylinder("planks_dark", (0, 11.4, 0), 7.6, 0.5, 12)
    _ring_segments(m, "timber", (0, 12.6, 0), 7.45, 12, 0.16, 0.16)
    m.dome("copper", (0, 27.6, 0), 4.6, 6.8, 12, 5)
    m.cylinder("brass", (0, 34.2, 0), 1.4, 3.0, 10)
    m.cylinder("lamp_glow", (0, 34.6, 0), 1.1, 2.2, 10)
    m.cone("copper", (0, 37.2, 0), 1.8, 4.8, 10)
    m.cylinder("brass", (0, 41.8, 0), 0.18, 2.8, 6, top_radius=0.05)
    hy, hz = 26.2, 4.8
    m.segment_box("iron", (0.0, hy, 2.8), (0.0, hy, hz + 0.8), 0.7, 0.7)
    m.dome("brass", (0.0, hy, hz + 0.6), 1.15, 0.9, 10, 4)
    for k in range(4):
        ang = k * math.pi / 2.0 + 0.35
        dx, dy = math.cos(ang), math.sin(ang)
        sx, sy = -dy, dx
        tip = (dx * 16.0, hy + dy * 16.0, hz)
        m.segment_box("timber", (0.0, hy, hz), tip, 0.38, 0.28)
        m.segment_box("brass", (dx * 2.5, hy + dy * 2.5, hz), (dx * 15.6, hy + dy * 15.6, hz), 0.14, 0.34)
        p0 = (dx * 3.0, hy + dy * 3.0, hz + 0.14)
        p1 = (dx * 15.8, hy + dy * 15.8, hz + 0.14)
        p2 = (dx * 15.8 + sx * 2.8, hy + dy * 15.8 + sy * 2.8, hz + 0.14)
        p3 = (dx * 3.0 + sx * 2.2, hy + dy * 3.0 + sy * 2.2, hz + 0.14)
        sail = "fabric_red" if k % 2 == 0 else "plaster_cream"
        m.quad(sail, p0, p1, p2, p3, facing=(0, 0, 1))
        m.quad(sail, p3, p2, p1, p0, facing=(0, 0, -1))
        for j in range(3, 16, 2):
            m.segment_box("timber", (dx * j, hy + dy * j, hz),
                          (dx * j + sx * (2.2 + 0.6 * (j - 3) / 13.0), hy + dy * j + sy * (2.2 + 0.6 * (j - 3) / 13.0), hz),
                          0.12, 0.12)
    return m


def reactor_cathedral():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 12.6, 3.2, 16)
    m.cylinder("iron", (0, 1.2, 0), 10.8, 3.4, 16, top_radius=9.4)
    m.cylinder("brass", (0, 4.4, 0), 9.8, 0.75, 16)
    m.cylinder("reactor", (0, 4.6, 0), 4.6, 38.0, 20)
    for y in (10.5, 18.0, 25.5, 33.0, 40.5):
        m.cylinder("iron", (0, y, 0), 7.8, 1.25, 20)
        m.cylinder("brass", (0, y + 0.25, 0), 8.2, 0.7, 20)
        _ring_segments(m, "reactor", (0, y + 0.6, 0), 8.5, 20, 0.22, 0.22)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * (10.4 - 2.2 * math.sin(t)), 2.5 + 39.5 * (t / math.pi), sa * (10.4 - 2.2 * math.sin(t)))
               for t in (0.0, 0.55, 1.15, 1.85, 2.5, math.pi)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.62, 0.62)
        m.cylinder("iron", (ca * 9.6, 1.2, sa * 9.6), 0.72, 41.5, 8)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        m.box("ashlar_dark", (ca * 14.0 - 1.8, -1.5, sa * 14.0 - 1.8), (ca * 14.0 + 1.8, 6.0, sa * 14.0 + 1.8))
        m.segment_box("iron", (ca * 14.0, 4.5, sa * 14.0), (ca * 8.2, 26.0, sa * 8.2), 1.1, 1.1)
        m.segment_box("reactor", (ca * 13.0, 7.5, sa * 13.0), (ca * 8.6, 24.5, sa * 8.6), 0.45, 0.45)
        m.dome("reactor", (ca * 14.0, 6.4, sa * 14.0), 1.35, 1.4, 10, 4)
    m.cylinder("brass", (0, 42.4, 0), 9.4, 0.9, 20)
    m.dome("copper", (0, 43.2, 0), 9.2, 8.6, 20, 6)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * 9.35 * math.cos(t), 43.2 + 8.75 * math.sin(t), sa * 9.35 * math.cos(t))
               for t in (0.0, 0.4, 0.85, 1.35)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.28, 0.28)
    m.cylinder("iron", (0, 51.4, 0), 1.2, 7.2, 10, top_radius=0.22)
    m.dome("reactor", (0, 58.2, 0), 1.4, 1.4, 12, 4)
    m.dome("reactor", (0, 58.2, 0), 1.4, -1.4, 12, 3, flip=True)
    for k in range(4):
        a = k * math.pi / 2.0
        ca, sa = math.cos(a), math.sin(a)
        tx, tz = -sa, ca
        r = 10.1
        cx, cz = ca * r, sa * r
        p0 = (cx - tx * 1.1, 17.5, cz - tz * 1.1)
        p1 = (cx + tx * 1.1, 17.5, cz + tz * 1.1)
        p2 = (cx + tx * 1.1, 9.2, cz + tz * 1.1)
        p3 = (cx - tx * 1.1, 9.2, cz - tz * 1.1)
        m.quad("fabric_red", p0, p1, p2, p3, facing=(ca, 0.0, sa))
        m.quad("fabric_red", p1, p0, p3, p2, facing=(-ca, 0.0, -sa))
    return m


def triumphal_arch():
    m = Mesh()
    for sx in (-1, 1):
        m.box("ashlar_dark", (sx * 5.2 - 2.4, -1.5, -2.6), (sx * 5.2 + 2.4, 2.2, 2.6))
        m.box("ashlar", (sx * 5.2 - 2.1, 2.2, -2.3), (sx * 5.2 + 2.1, 13.5, 2.3))
        for cx in (-1.4, 1.4):
            for cz in (-2.35, 2.35):
                m.cylinder("ashlar", (sx * 5.2 + cx, 2.2, cz), 0.36, 10.6, 8)
                m.cylinder("brass", (sx * 5.2 + cx, 12.6, cz), 0.48, 0.35, 8)
    m.box("ashlar", (-7.6, 12.0, -2.4), (7.6, 16.5, 2.4))
    m.box("brass", (-8.0, 16.3, -2.8), (8.0, 17.0, 2.8))
    m.box("ashlar_dark", (-6.4, 17.0, -2.0), (6.4, 19.6, 2.0))
    for k in range(10):
        a0 = math.pi * k / 10.0
        a1 = math.pi * (k + 1) / 10.0
        for sz in (-2.2, 2.2):
            m.segment_box("brass", (-math.cos(a0) * 3.0, 8.6 + math.sin(a0) * 3.0, sz),
                          (-math.cos(a1) * 3.0, 8.6 + math.sin(a1) * 3.0, sz), 0.28, 0.28)
    m.dome("copper", (0, 19.6, 0), 2.8, 3.2, 12, 4)
    m.cylinder("brass", (0, 22.8, 0), 0.22, 3.4, 8, top_radius=0.05)
    for sx in (-4.8, 4.8):
        m.box("lamp_glow", (sx - 0.55, 19.6, -0.55), (sx + 0.55, 21.4, 0.55))
        m.quad("fabric_red", (sx - 0.8, 12.2, 2.42), (sx + 0.8, 12.2, 2.42), (sx + 0.8, 6.4, 2.42), (sx - 0.8, 6.4, 2.42), facing=(0, 0, 1))
        m.quad("fabric_red", (sx + 0.8, 12.2, -2.42), (sx - 0.8, 12.2, -2.42), (sx - 0.8, 6.4, -2.42), (sx + 0.8, 6.4, -2.42), facing=(0, 0, -1))
    return m


def rotunda_pavilion():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 7.2, 2.4, 16)
    m.cylinder("ashlar", (0, 0.9, 0), 6.4, 0.8, 16)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder("ashlar", (math.cos(a) * 5.2, 1.7, math.sin(a) * 5.2), 0.48, 8.4, 8)
        m.cylinder("brass", (math.cos(a) * 5.2, 9.9, math.sin(a) * 5.2), 0.62, 0.35, 8)
    m.cylinder("ashlar", (0, 10.2, 0), 6.0, 1.4, 16)
    m.cylinder("brass", (0, 11.4, 0), 6.3, 0.5, 16)
    m.dome("copper", (0, 11.8, 0), 5.6, 6.4, 16, 6)
    for k in range(8):
        a = k * math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        pts = [(ca * 5.7 * math.cos(t), 11.8 + 6.5 * math.sin(t), sa * 5.7 * math.cos(t)) for t in (0.0, 0.5, 1.0, 1.48)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.16, 0.16)
    m.cylinder("lamp_glow", (0, 18.0, 0), 1.0, 2.2, 10)
    m.cone("brass", (0, 20.2, 0), 1.35, 2.8, 10)
    m.cylinder("brass", (0, 1.7, 0), 0.8, 2.2, 10)
    m.dome("lamp_glow", (0, 4.4, 0), 0.85, 0.85, 10, 4)
    return m


def bell_campanile():
    m = Mesh()
    m.box("ashlar_dark", (-3.8, -1.5, -3.8), (3.8, 3.0, 3.8))
    m.box("brick_red", (-3.2, 3.0, -3.2), (3.2, 23.0, 3.2))
    for y in (9.0, 16.0, 22.8):
        m.box("ashlar", (-3.5, y - 0.35, -3.5), (3.5, y + 0.35, 3.5))
    for wy in (7.0, 13.5, 19.5):
        m.box("lamp_glow", (-0.65, wy, -3.28), (0.65, wy + 2.6, 3.28), faces="zZ")
        m.box("lamp_glow", (-3.28, wy, -0.65), (3.28, wy + 2.6, 0.65), faces="xX")
    for sx in (-2.4, 2.4):
        for sz in (-2.4, 2.4):
            m.cylinder("ashlar", (sx, 23.2, sz), 0.42, 5.4, 8)
    m.dome("brass", (0, 25.0, 0), 1.05, 1.35, 10, 4)
    m.box("brass", (-3.4, 28.4, -3.4), (3.4, 29.1, 3.4))
    m.cone("copper", (0, 29.1, 0), 3.4, 8.2, 8)
    m.cylinder("brass", (0, 37.2, 0), 0.16, 2.6, 6, top_radius=0.04)
    return m


def obelisk_monument():
    m = Mesh()
    m.box("ashlar_dark", (-4.4, -1.5, -4.4), (4.4, 1.4, 4.4))
    m.box("ashlar", (-3.2, 1.4, -3.2), (3.2, 4.8, 3.2))
    m.box("brass", (-3.5, 4.6, -3.5), (3.5, 5.2, 3.5))
    m.cylinder("ashlar", (0, 5.2, 0), 2.1, 18.0, 4, top_radius=0.95)
    for y in (10.0, 16.0, 21.5):
        r = 2.1 - (y - 5.2) * 0.064
        m.cylinder("brass", (0, y, 0), r + 0.16, 0.36, 4)
    m.cone("brass", (0, 23.2, 0), 1.15, 3.6, 4)
    for sx in (-3.2, 3.2):
        for sz in (-3.2, 3.2):
            m.cylinder("iron", (sx, 1.4, sz), 0.34, 2.4, 8)
            m.dome("lamp_glow", (sx, 4.0, sz), 0.55, 0.55, 8, 3)
    return m


def airship_mooring_mast():
    m = Mesh()
    m.box("ashlar_dark", (-4.8, -1.5, -4.8), (4.8, 3.2, 4.8))
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("iron", (ca * 4.4, 3.0, sa * 4.4), (ca * 1.4, 31.0, sa * 1.4), 0.55, 0.55)
    for y in (9.0, 16.0, 23.0, 29.5):
        r = 4.4 - (y - 3.0) * 0.107
        _ring_segments(m, "brass", (0, y, 0), r, 8, 0.25, 0.25)
    m.cylinder("iron", (0, 3.0, 0), 1.1, 28.0, 10, top_radius=0.75)
    m.cylinder("brass", (0, 30.8, 0), 5.6, 0.65, 16)
    m.cylinder("iron", (0, 31.4, 0), 5.2, 0.35, 16)
    _ring_segments(m, "brass", (0, 32.5, 0), 5.4, 16, 0.16, 0.16)
    m.cylinder("lamp_glow", (0, 32.0, 0), 1.6, 3.4, 12)
    m.cone("copper", (0, 35.4, 0), 2.1, 3.2, 12)
    m.cylinder("brass", (0, 38.4, 0), 0.24, 3.4, 8, top_radius=0.06)
    return m


def statue_colossus():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 5.4, 2.2, 12)
    m.cylinder("ashlar", (0, 0.7, 0), 4.2, 7.6, 12, top_radius=3.5)
    m.cylinder("brass", (0, 8.2, 0), 4.0, 0.65, 12)
    for sx in (-0.9, 0.9):
        m.cylinder("brass", (sx, 8.8, 0), 0.68, 5.2, 10, top_radius=0.56)
    m.cylinder("brass", (0, 14.0, 0), 1.9, 4.8, 12, top_radius=1.55)
    m.dome("brass", (0, 18.9, 0), 1.05, 1.35, 12, 4)
    _cogwheel(m, "brass", (0.0, 16.4, -1.7), 2.8, 10, axis="z", thick=0.35)
    m.segment_box("brass", (1.6, 17.8, 0.0), (3.4, 22.4, 0.8), 0.42, 0.42)
    m.dome("reactor", (3.6, 23.6, 0.9), 1.05, 1.15, 10, 4)
    m.segment_box("fabric_red", (-1.5, 17.8, -0.9), (-2.6, 10.6, -1.6), 1.8, 0.18)
    return m


def tesla_spire():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 5.2, 2.8, 12)
    m.cylinder("iron", (0, 1.3, 0), 3.6, 14.0, 12, top_radius=2.1)
    m.cylinder("brass", (0, 15.2, 0), 2.5, 0.7, 12)
    m.cylinder("iron", (0, 15.8, 0), 1.5, 15.5, 10, top_radius=0.55)
    for y, r in ((18.5, 4.4), (22.5, 3.6), (26.5, 2.8), (30.0, 2.0)):
        _ring_segments(m, "reactor", (0, y, 0), r, 16, 0.34, 0.34)
        _ring_segments(m, "brass", (0, y - 0.4, 0), r + 0.15, 16, 0.16, 0.16)
    for k in range(4):
        a = k * math.pi / 2.0
        m.segment_box("brass", (math.cos(a) * 4.2, 1.4, math.sin(a) * 4.2), (math.cos(a) * 1.8, 16.0, math.sin(a) * 1.8), 0.35, 0.35)
    m.dome("reactor", (0, 32.4, 0), 1.6, 1.6, 12, 4)
    m.dome("reactor", (0, 32.4, 0), 1.6, -1.6, 12, 3, flip=True)
    return m


def glass_conservatory():
    m = Mesh()
    m.cylinder("ashlar", (0, -1.5, 0), 7.6, 3.2, 14)
    m.cylinder("brass", (0, 1.7, 0), 7.8, 0.45, 14)
    m.cylinder("glass_teal", (0, 2.1, 0), 7.2, 8.2, 14)
    m.dome("glass_teal", (0, 10.3, 0), 7.2, 7.2, 14, 5)
    for k in range(10):
        a = 2.0 * math.pi * k / 10.0
        ca, sa = math.cos(a), math.sin(a)
        m.cylinder("brass", (ca * 7.35, 1.8, sa * 7.35), 0.22, 8.6, 6)
        pts = [(ca * 7.35 * math.cos(t), 10.3 + 7.35 * math.sin(t), sa * 7.35 * math.cos(t)) for t in (0.0, 0.48, 0.96, 1.44)]
        for j in range(len(pts) - 1):
            m.segment_box("brass", pts[j], pts[j + 1], 0.18, 0.18)
    m.cylinder("bark", (0, 1.8, 0), 0.55, 6.2, 8, top_radius=0.32)
    m.dome("foliage_lush", (0, 8.4, 0), 4.2, 3.6, 10, 4)
    m.dome("fungus_glow", (0, 12.2, 0), 1.3, 1.2, 8, 3)
    m.cone("copper", (0, 17.6, 0), 1.8, 3.6, 10)
    return m


def celestial_armillary():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 6.2, 2.6, 12)
    m.cylinder("ashlar", (0, 1.1, 0), 5.0, 1.4, 12)
    m.cylinder("brass", (0, 2.5, 0), 1.1, 6.2, 10, top_radius=0.55)
    cy = 14.2
    for r, tx, tz in ((6.2, 0.0, 0.0), (5.6, 0.65, 0.2), (5.0, -0.55, 0.55), (4.3, 0.35, -0.7)):
        _ring_segments(m, "brass", (0, cy, 0), r, 20, 0.28, 0.28, tx, tz)
    m.segment_box("iron", (0, cy - 6.6, -2.0), (0, cy + 7.4, 2.2), 0.22, 0.22)
    m.dome("reactor", (0, cy, 0), 1.75, 1.75, 12, 4)
    m.dome("reactor", (0, cy, 0), 1.75, -1.75, 12, 3, flip=True)
    return m


def alchemical_alembic():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -1.5, 0), 5.8, 3.0, 12)
    m.cylinder("copper", (0, 1.5, 0), 4.6, 9.0, 14, top_radius=3.8)
    m.dome("copper", (0, 10.5, 0), 3.8, 3.4, 14, 4)
    m.cylinder("reactor", (0, 13.8, 0), 2.1, 8.4, 12)
    for y in (15.5, 18.5, 21.5):
        m.cylinder("brass", (0, y, 0), 2.55, 0.5, 14)
    m.dome("copper", (0, 22.2, 0), 2.4, 2.6, 12, 4)
    m.cylinder("brass", (0, 24.8, 0), 0.45, 3.6, 8, top_radius=0.12)
    for k in range(3):
        a = k * 2.0 * math.pi / 3.0
        ca, sa = math.cos(a), math.sin(a)
        m.cylinder("copper", (ca * 4.8, 1.5, sa * 4.8), 1.35, 11.5, 10)
        m.dome("reactor", (ca * 4.8, 13.2, sa * 4.8), 1.25, 1.25, 10, 4)
        m.segment_box("brass", (ca * 4.8, 14.2, sa * 4.8), (ca * 2.2, 19.5, sa * 2.2), 0.36, 0.36)
    return m


def gasholder_frame():
    m = Mesh()
    m.cylinder("brick_soot", (0, -1.5, 0), 8.6, 3.2, 16)
    m.cylinder("iron_rust", (0, 1.7, 0), 7.6, 17.5, 16)
    m.dome("iron", (0, 19.2, 0), 7.6, 3.8, 16, 4)
    for k in range(10):
        a = 2.0 * math.pi * k / 10.0
        ca, sa = math.cos(a), math.sin(a)
        m.cylinder("iron", (ca * 8.4, 1.5, sa * 8.4), 0.34, 23.0, 8)
    for y in (7.0, 13.5, 20.0, 24.2):
        _ring_segments(m, "brass" if y > 23 else "iron", (0, y, 0), 8.45, 16, 0.30, 0.36)
    m.cylinder("molten", (0, 23.0, 0), 1.6, 1.8, 10)
    return m


def steam_hammer_gantry():
    m = Mesh()
    m.box("ashlar_dark", (-6.2, -1.5, -4.4), (6.2, 1.8, 4.4))
    for sx in (-1, 1):
        m.box("iron", (sx * 4.8 - 1.1, 1.8, -1.4), (sx * 4.8 + 1.1, 21.5, 1.4))
        m.segment_box("iron_rust", (sx * 5.8, 1.8, 3.6), (sx * 4.8, 18.0, 1.0), 0.65, 0.65)
        m.segment_box("iron_rust", (sx * 5.8, 1.8, -3.6), (sx * 4.8, 18.0, -1.0), 0.65, 0.65)
    m.box("iron", (-6.2, 19.5, -2.0), (6.2, 23.0, 2.0))
    m.box("brass", (-6.5, 22.8, -2.2), (6.5, 23.5, 2.2))
    m.cylinder("iron_rust", (0, 9.5, 0), 1.6, 10.5, 12)
    m.box("iron", (-2.2, 7.2, -2.2), (2.2, 10.2, 2.2))
    m.box("molten", (-2.6, 1.8, -2.6), (2.6, 4.0, 2.6))
    _cogwheel(m, "brass", (5.4, 15.5, 0.0), 4.2, 10, axis="x", thick=0.45)
    return m


def cooling_tower_hyper():
    m = Mesh()
    m.cylinder("brick_soot", (0, -1.5, 0), 8.2, 11.5, 16, top_radius=5.8)
    m.cylinder("brick_soot", (0, 10.0, 0), 5.8, 12.0, 16, top_radius=4.9)
    m.cylinder("brick_soot", (0, 22.0, 0), 4.9, 11.5, 16, top_radius=6.0)
    for y, r in ((10.0, 6.0), (22.0, 5.1), (33.0, 6.2)):
        m.cylinder("brass", (0, y, 0), r, 0.65, 16)
    m.cylinder("molten", (0, 32.8, 0), 5.2, 0.9, 14)
    return m


def cogwheel_monument():
    m = Mesh()
    m.box("ashlar_dark", (-5.4, -1.5, -3.8), (5.4, 2.6, 3.8))
    for sx in (-3.6, 3.6):
        m.box("iron", (sx - 0.9, 2.6, -1.2), (sx + 0.9, 18.0, 1.2))
    m.box("molten", (-2.4, 2.6, -2.0), (2.4, 6.2, 2.0))
    _cogwheel(m, "brass", (0.0, 13.5, 0.0), 6.2, 12, axis="z", thick=0.58)
    _cogwheel(m, "iron", (-4.8, 21.8, 0.6), 3.6, 10, axis="z", thick=0.42)
    _cogwheel(m, "brass", (4.4, 21.2, -0.6), 3.2, 10, axis="z", thick=0.42)
    return m


def harbor_gantry_crane():
    m = Mesh()
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.segment_box("iron", (sx * 4.4, -1.5, sz * 4.4), (sx * 1.8, 19.0, sz * 1.8), 0.65, 0.65)
    m.box("brass", (-3.2, 18.2, -3.2), (3.2, 21.8, 3.2))
    m.box("lamp_glow", (-3.3, 19.4, -2.0), (3.3, 21.0, 2.0), faces="xX")
    m.segment_box("iron", (0, 21.4, -9.0), (0, 26.8, 14.0), 0.75, 0.95)
    m.segment_box("brass", (0, 21.8, 0.0), (0, 29.8, -1.5), 0.55, 0.55)
    m.segment_box("iron", (0, 29.5, -1.5), (0, 26.6, 13.5), 0.22, 0.22)
    m.segment_box("iron", (0, 26.2, 12.5), (0, 11.5, 12.5), 0.14, 0.14)
    m.box("planks_dark", (-1.8, 8.8, 10.7), (1.8, 11.8, 14.3))
    return m


def sea_watch_bastion():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 6.6, 9.0, 8, top_radius=5.8)
    m.cylinder("ashlar", (0, 7.0, 0), 5.6, 12.0, 8, top_radius=4.8)
    m.cylinder("brass", (0, 18.8, 0), 5.3, 0.65, 8)
    m.cylinder("lamp_glow", (0, 19.5, 0), 3.1, 3.6, 10)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder("iron", (math.cos(a) * 3.8, 19.2, math.sin(a) * 3.8), 0.28, 4.2, 6)
    m.dome("copper", (0, 23.2, 0), 4.2, 4.2, 12, 5)
    m.cylinder("brass", (0, 27.2, 0), 0.22, 3.0, 6, top_radius=0.05)
    return m


def maritime_signal_mast():
    m = Mesh()
    m.box("ashlar_dark", (-3.6, -1.5, -3.6), (3.6, 3.4, 3.6))
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        m.segment_box("iron", (math.cos(a) * 3.2, 3.2, math.sin(a) * 3.2), (math.cos(a) * 0.8, 28.0, math.sin(a) * 0.8), 0.42, 0.42)
    m.cylinder("brass", (0, 27.6, 0), 2.4, 0.55, 12)
    m.dome("lamp_glow", (0, 29.4, 0), 1.45, 1.45, 10, 4)
    m.dome("lamp_glow", (0, 29.4, 0), 1.45, -1.45, 10, 3, flip=True)
    m.segment_box("brass", (-7.5, 22.0, 0), (7.5, 22.0, 0), 0.26, 0.26)
    m.segment_box("fabric_red", (-7.0, 22.0, 0), (-7.0, 16.5, 0), 1.3, 0.14)
    m.segment_box("fabric_blue", (7.0, 22.0, 0), (7.0, 16.5, 0), 1.3, 0.14)
    m.cylinder("iron", (0, 30.8, 0), 0.2, 4.0, 6, top_radius=0.05)
    return m


def drydock_arch():
    m = Mesh()
    for sx in (-1, 1):
        m.box("iron", (sx * 6.8 - 1.3, -1.5, -2.0), (sx * 6.8 + 1.3, 21.0, 2.0))
        m.box("brass", (sx * 6.8 - 1.5, 20.6, -2.2), (sx * 6.8 + 1.5, 21.4, 2.2))
    m.box("iron", (-8.2, 21.4, -2.2), (8.2, 24.0, 2.2))
    for k in range(10):
        a0 = math.pi * k / 10.0
        a1 = math.pi * (k + 1) / 10.0
        m.segment_box("iron_rust", (-math.cos(a0) * 6.2, 15.0 + math.sin(a0) * 6.2, 0),
                      (-math.cos(a1) * 6.2, 15.0 + math.sin(a1) * 6.2, 0), 0.65, 0.65)
    for sx in (-3.6, 3.6):
        m.segment_box("iron", (sx, 21.2, 0), (sx, 14.5, 0), 0.14, 0.14)
        m.dome("lamp_glow", (sx, 14.2, 0), 0.72, 0.72, 8, 3)
    return m


def stone_watch_keep():
    m = Mesh()
    m.box("ashlar_dark", (-4.2, -2.0, -4.2), (4.2, 6.0, 4.2))
    m.box("ashlar", (-3.6, 6.0, -3.6), (3.6, 18.0, 3.6))
    m.box("timber", (-4.3, 17.8, -4.3), (4.3, 21.2, 4.3))
    m.box("lamp_glow", (-1.1, 18.6, -4.38), (1.1, 20.2, 4.38), faces="zZ")
    m.box("lamp_glow", (-4.38, 18.6, -1.1), (4.38, 20.2, 1.1), faces="xX")
    m.cone("slate", (0, 21.2, 0), 5.6, 6.8, 4)
    m.cylinder("brass", (0, 27.8, 0), 0.18, 2.4, 6, top_radius=0.04)
    return m


def chapel_bell_gable():
    m = Mesh()
    m.box("ashlar", (-4.6, -2.0, -6.2), (4.6, 8.6, 6.2))
    m.box("roof_tile", (-5.0, 8.6, -6.4), (5.0, 12.2, 6.4))
    m.box("ashlar", (-2.6, 8.6, 2.2), (2.6, 17.6, 6.0))
    m.dome("lamp_glow", (0, 6.4, 6.26), 1.45, 1.45, 10, 4)
    m.cone("copper", (0, 17.6, 4.1), 2.8, 8.4, 8)
    m.cylinder("brass", (0, 25.8, 4.1), 0.14, 2.2, 6, top_radius=0.04)
    return m


def granary_silo_pair():
    m = Mesh()
    for sx in (-4.4, 4.4):
        m.cylinder("ashlar", (sx, -2.0, 0), 3.6, 16.0, 14)
        m.cylinder("timber", (sx, 14.0, 0), 3.8, 0.55, 14)
        m.cone("roof_tile", (sx, 14.5, 0), 4.1, 5.2, 14)
    m.box("timber", (-4.4, 11.2, -1.3), (4.4, 14.0, 1.3))
    m.box("lamp_glow", (-0.8, 12.0, -1.38), (0.8, 13.2, 1.38), faces="zZ")
    return m


def wooden_wind_pump():
    m = Mesh()
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        m.segment_box("timber", (math.cos(a) * 3.4, -1.5, math.sin(a) * 3.4), (math.cos(a) * 1.1, 19.5, math.sin(a) * 1.1), 0.36, 0.36)
    m.cylinder("planks_dark", (0, 12.5, 0), 2.4, 3.8, 12)
    m.cone("roof_tile", (0, 16.3, 0), 2.6, 1.8, 12)
    hy, hz = 20.4, 1.8
    m.dome("brass", (0, hy, hz), 0.85, 0.65, 8, 3)
    _ring_segments(m, "brass", (0, hy, hz), 4.8, 16, 0.16, 0.16, tilt_x=math.pi / 2.0)
    for k in range(8):
        a = k * math.pi / 4.0
        m.segment_box("timber", (0, hy, hz), (math.cos(a) * 5.2, hy + math.sin(a) * 5.2, hz), 0.24, 0.16)
    return m


def canyon_lift_tower():
    m = Mesh()
    for sx in (-3.2, 3.2):
        for sz in (-3.2, 3.2):
            m.cylinder("iron", (sx, -2.0, sz), 0.36, 33.0, 8)
    for y in (6.0, 13.0, 20.0, 27.0, 31.0):
        m.box("iron_rust", (-3.4, y, -3.4), (3.4, y + 0.55, 3.4))
    m.box("planks_dark", (-2.4, 14.0, -2.4), (2.4, 18.2, 2.4))
    m.box("lamp_glow", (-2.48, 15.2, -1.2), (2.48, 17.2, 1.2), faces="xX")
    _cogwheel(m, "brass", (-1.8, 32.8, 0.0), 3.2, 10, axis="x", thick=0.35)
    _cogwheel(m, "brass", (1.8, 32.8, 0.0), 3.2, 10, axis="x", thick=0.35)
    m.box("neon_red", (-1.2, 35.8, -1.2), (1.2, 37.2, 1.2))
    return m


def sewer_siphon_dome():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 6.4, 7.5, 14)
    m.dome("iron_rust", (0, 5.5, 0), 6.2, 6.2, 14, 5)
    for k in range(6):
        a = k * math.pi / 3.0
        m.segment_box("brass", (math.cos(a) * 6.5, 2.0, math.sin(a) * 6.5), (math.cos(a) * 3.8, 12.2, math.sin(a) * 3.8), 0.55, 0.55)
    m.cylinder("iron", (0, 11.4, 0), 2.1, 6.8, 12)
    m.cylinder("reactor", (0, 15.8, 0), 1.75, 2.4, 10)
    m.cone("brass", (0, 18.2, 0), 2.3, 2.2, 10)
    return m


def hanging_lantern_pylon():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 3.4, 3.2, 10)
    m.cylinder("iron", (0, 1.2, 0), 1.4, 26.0, 10, top_radius=0.55)
    for k in range(4):
        a = k * math.pi / 2.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("brass", (0, 23.0, 0), (ca * 6.2, 25.4, sa * 6.2), 0.34, 0.34)
        m.segment_box("iron", (ca * 5.8, 25.2, sa * 5.8), (ca * 5.8, 19.6, sa * 5.8), 0.14, 0.14)
        m.dome("lamp_glow", (ca * 5.8, 18.6, sa * 5.8), 1.15, 1.4, 10, 4)
        m.cone("iron", (ca * 5.8, 19.8, sa * 5.8), 1.45, 1.2, 10)
    m.dome("neon_red", (0, 28.0, 0), 1.2, 1.4, 10, 4)
    return m


def aether_condenser_tower():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -2.0, 0), 6.2, 3.4, 12)
    m.cylinder("reactor", (0, 1.4, 0), 2.8, 26.0, 14)
    for k in range(6):
        a = k * math.pi / 3.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("iron", (ca * 5.4, 1.4, sa * 5.4), (ca * 3.8, 28.0, sa * 3.8), 0.55, 0.55)
    for y in (8.0, 15.0, 22.0, 27.6):
        m.cylinder("brass", (0, y, 0), 4.6, 0.65, 14)
    m.dome("copper", (0, 28.2, 0), 4.4, 4.8, 14, 5)
    m.cylinder("brass", (0, 32.8, 0), 0.32, 4.4, 8, top_radius=0.06)
    return m


def cavern_drill_rig():
    m = Mesh()
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        m.segment_box("iron", (ca * 5.8, -2.0, sa * 5.8), (ca * 1.8, 30.0, sa * 1.8), 0.68, 0.68)
    for y in (8.0, 16.0, 24.0, 29.5):
        r = 5.6 - y * 0.12
        _ring_segments(m, "brass", (0, y, 0), r, 8, 0.32, 0.32)
    m.cylinder("iron_rust", (0, 0.0, 0), 0.25, 14.0, 10, top_radius=2.8)
    m.cylinder("reactor", (0, 14.0, 0), 1.8, 14.0, 12)
    m.dome("reactor", (0, 31.8, 0), 1.4, 1.4, 10, 4)
    return m


def spore_cultivation_vat():
    m = Mesh()
    m.cylinder("iron", (0, -2.0, 0), 5.6, 3.6, 14)
    m.cylinder("glass_teal", (0, 1.6, 0), 4.8, 16.0, 14)
    m.cylinder("fungus_glow", (0, 3.2, 0), 2.2, 11.0, 10)
    m.dome("fungus_cap", (0, 13.8, 0), 3.6, 2.4, 12, 4)
    for k in range(6):
        a = k * math.pi / 3.0
        m.cylinder("brass", (math.cos(a) * 5.05, 1.6, math.sin(a) * 5.05), 0.28, 16.5, 6)
    m.cylinder("brass", (0, 17.6, 0), 5.3, 0.75, 14)
    m.dome("copper", (0, 18.2, 0), 5.0, 5.2, 14, 5)
    return m


def subterranean_relay_arch():
    m = Mesh()
    for sx in (-1, 1):
        m.box("iron", (sx * 6.8 - 1.6, -2.0, -2.2), (sx * 6.8 + 1.6, 22.0, 2.2))
        m.cylinder("brass", (sx * 6.8, 22.0, 0), 1.8, 3.2, 10)
        m.dome("reactor", (sx * 6.8, 26.0, 0), 1.35, 1.35, 10, 4)
    for k in range(12):
        a0 = math.pi * k / 12.0
        a1 = math.pi * (k + 1) / 12.0
        m.segment_box("iron", (-math.cos(a0) * 6.8, 18.0 + math.sin(a0) * 7.2, 0),
                      (-math.cos(a1) * 6.8, 18.0 + math.sin(a1) * 7.2, 0), 0.78, 0.78)
        m.segment_box("reactor", (-math.cos(a0) * 5.9, 18.0 + math.sin(a0) * 6.3, 0),
                      (-math.cos(a1) * 5.9, 18.0 + math.sin(a1) * 6.3, 0), 0.28, 0.28)
    return m


def city_wall_tower():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -6.0, 0), 7.8, 12.0, 12, top_radius=6.8)
    m.cylinder("ashlar", (0, 6.0, 0), 6.6, 22.0, 12, top_radius=6.1)
    m.cylinder("ashlar_dark", (0, 27.2, 0), 7.1, 2.4, 12)
    for k in range(12):
        a = 2 * math.pi * k / 12.0
        ca, sa = math.cos(a), math.sin(a)
        m.box("ashlar", (ca * 6.4 - 0.85, 29.6, sa * 6.4 - 0.85), (ca * 6.4 + 0.85, 31.4, sa * 6.4 + 0.85))
        if k % 2 == 0:
            m.segment_box("iron", (ca * 6.0, 25.2, sa * 6.0), (ca * 6.9, 27.6, sa * 6.9), 0.45, 0.45)
    m.cone("copper", (0, 29.8, 0), 5.6, 8.5, 12)
    m.cylinder("brass", (0, 38.0, 0), 0.25, 4.2, 8, top_radius=0.06)
    m.dome("lamp_glow", (0, 32.0, 0), 1.2, 1.2, 10, 4)
    return m


def city_wall_gatehouse():
    m = Mesh()
    for sx in (-1, 1):
        m.cylinder("ashlar_dark", (sx * 10.5, -6.0, 0), 7.6, 12.0, 12, top_radius=6.8)
        m.cylinder("ashlar", (sx * 10.5, 6.0, 0), 6.6, 26.0, 12, top_radius=6.2)
        m.cylinder("ashlar_dark", (sx * 10.5, 31.5, 0), 7.2, 2.5, 12)
        m.cone("copper", (sx * 10.5, 34.0, 0), 6.4, 9.5, 12)
        m.cylinder("brass", (sx * 10.5, 43.2, 0), 0.28, 4.5, 8, top_radius=0.06)
        m.dome("lamp_glow", (sx * 6.2, 12.5, 4.6), 0.75, 0.9, 8, 4)
        m.dome("lamp_glow", (sx * 6.2, 12.5, -4.6), 0.75, 0.9, 8, 4)
    m.box("ashlar", (-10.5, 14.5, -5.2), (10.5, 29.0, 5.2))
    m.box("ashlar_dark", (-11.0, 29.0, -5.6), (11.0, 31.2, 5.6))
    for bx in (-8.5, -5.0, -1.5, 1.5, 5.0, 8.5):
        m.box("ashlar", (bx - 0.85, 31.2, -5.4), (bx + 0.85, 33.2, -4.1))
        m.box("ashlar", (bx - 0.85, 31.2, 4.1), (bx + 0.85, 33.2, 5.4))
    for k in range(10):
        a0, a1 = math.pi * k / 10.0, math.pi * (k + 1) / 10.0
        m.segment_box("ashlar_dark", (-math.cos(a0) * 6.4, 8.2 + math.sin(a0) * 6.2, 5.2),
                      (-math.cos(a1) * 6.4, 8.2 + math.sin(a1) * 6.2, 5.2), 0.7, 0.9)
        m.segment_box("ashlar_dark", (-math.cos(a0) * 6.4, 8.2 + math.sin(a0) * 6.2, -5.2),
                      (-math.cos(a1) * 6.4, 8.2 + math.sin(a1) * 6.2, -5.2), 0.7, 0.9)
    for px in (-4.8, -3.2, -1.6, 0.0, 1.6, 3.2, 4.8):
        m.cylinder("iron", (px, 10.5, 0.0), 0.14, 4.2, 6)
    _cogwheel(m, "brass", (0.0, 22.0, 5.35), 2.8, 12, axis="z", thick=0.35)
    return m


def breakwater_bastion():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -8.0, 0), 12.5, 14.0, 10, top_radius=11.0)
    m.cylinder("ashlar", (0, 6.0, 0), 10.4, 16.0, 10, top_radius=9.6)
    m.cylinder("ashlar_dark", (0, 21.5, 0), 10.8, 2.2, 10)
    for k in range(10):
        a = 2 * math.pi * k / 10.0
        ca, sa = math.cos(a), math.sin(a)
        m.box("ashlar", (ca * 9.8 - 1.1, 23.7, sa * 9.8 - 1.1), (ca * 9.8 + 1.1, 25.8, sa * 9.8 + 1.1))
    m.cylinder("iron", (0, 23.5, 0), 4.2, 8.5, 10)
    m.cylinder("lamp_glow", (0, 32.0, 0), 3.4, 3.6, 10)
    m.cone("copper", (0, 35.6, 0), 4.6, 5.2, 10)
    return m


def street_clock_kiosk():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -0.3, 0), 1.35, 1.1, 10)
    m.cylinder("iron", (0, 0.8, 0), 1.05, 3.2, 10, top_radius=0.95)
    m.cylinder("brass", (0, 3.85, 0), 1.18, 0.32, 10)
    m.dome("copper", (0, 4.15, 0), 1.15, 0.95, 10, 4)
    m.cylinder("iron", (0, 5.0, 0), 0.24, 1.6, 8)
    m.box("iron", (-0.62, 6.4, -0.62), (0.62, 7.65, 0.62))
    for axis in ("x", "z"):
        for sgn in (-1, 1):
            if axis == "z":
                m.box("lamp_glow", (-0.46, 6.56, sgn * 0.63), (0.46, 7.48, sgn * 0.66))
            else:
                m.box("lamp_glow", (sgn * 0.63, 6.56, -0.46), (sgn * 0.66, 7.48, 0.46))
    m.cone("brass", (0, 7.65, 0), 0.72, 0.95, 8)
    return m


def steam_grate_vent():
    m = Mesh()
    m.box("ashlar_dark", (-1.15, -0.2, -1.15), (1.15, 0.14, 1.15))
    m.box("iron", (-0.95, 0.12, -0.95), (0.95, 0.22, 0.95))
    for k in range(-3, 4):
        m.box("iron_rust", (k * 0.24 - 0.05, 0.20, -0.88), (k * 0.24 + 0.05, 0.27, 0.88))
    m.cylinder("brass", (0.85, 0.14, 0.85), 0.12, 0.75, 8)
    _cogwheel(m, "brass", (0.85, 0.92, 0.85), 0.28, 8, axis="y", thick=0.07)
    return m


def lantern_arch():
    m = Mesh()
    for sx in (-1, 1):
        m.cylinder("ashlar_dark", (sx * 4.4, -0.3, 0), 0.42, 0.9, 8)
        m.cylinder("iron", (sx * 4.4, 0.6, 0), 0.16, 4.6, 8, top_radius=0.11)
        m.cylinder("brass", (sx * 4.4, 5.1, 0), 0.22, 0.24, 8)
    for k in range(10):
        a0, a1 = math.pi * k / 10.0, math.pi * (k + 1) / 10.0
        m.segment_box("iron", (-math.cos(a0) * 4.4, 5.1 + math.sin(a0) * 1.9, 0),
                      (-math.cos(a1) * 4.4, 5.1 + math.sin(a1) * 1.9, 0), 0.14, 0.14)
    for lx in (-2.2, 0.0, 2.2):
        ly = 5.1 + math.sqrt(max(0.0, 1.0 - (lx / 4.4) ** 2)) * 1.9
        m.segment_box("brass", (lx, ly, 0), (lx, ly - 0.85, 0), 0.05, 0.05)
        m.dome("lamp_glow", (lx, ly - 1.15, 0), 0.24, 0.32, 8, 4)
        m.cone("iron", (lx, ly - 0.92, 0), 0.30, 0.22, 8)
    return m


def market_gazebo():
    m = Mesh()
    m.cylinder("ashlar", (0, -0.4, 0), 4.6, 0.75, 8)
    for k in range(8):
        a = 2 * math.pi * k / 8.0
        ca, sa = math.cos(a), math.sin(a)
        m.cylinder("iron", (ca * 3.9, 0.35, sa * 3.9), 0.14, 3.6, 8)
        m.cylinder("brass", (ca * 3.9, 3.85, sa * 3.9), 0.22, 0.22, 8)
    m.cylinder("brass", (0, 3.95, 0), 4.45, 0.26, 8)
    m.cone("fabric_red", (0, 4.2, 0), 4.65, 2.4, 8)
    m.cylinder("brass", (0, 6.5, 0), 0.16, 1.1, 6, top_radius=0.04)
    m.dome("lamp_glow", (0, 3.7, 0), 0.35, 0.35, 8, 4)
    return m


def water_pump_fountain():
    m = Mesh()
    m.cylinder("ashlar", (0, -0.3, 0), 1.85, 0.85, 10)
    m.cylinder("water", (0, 0.45, 0), 1.55, 0.16, 10)
    m.cylinder("ashlar_dark", (0, 0.45, 0), 0.48, 1.85, 8, top_radius=0.36)
    m.cylinder("brass", (0, 2.3, 0), 0.42, 0.24, 8)
    m.segment_box("brass", (0, 1.7, 0), (0, 1.55, 0.82), 0.11, 0.11)
    m.dome("copper", (0, 2.54, 0), 0.44, 0.42, 8, 4)
    return m


def notice_board():
    m = Mesh()
    for sx in (-1, 1):
        m.box("timber", (sx * 1.15 - 0.1, -0.2, -0.1), (sx * 1.15 + 0.1, 2.65, 0.1))
    m.box("planks_dark", (-1.1, 1.05, -0.07), (1.1, 2.45, 0.07))
    for px, py in ((-0.7, 1.95), (-0.15, 1.85), (0.5, 2.0), (-0.5, 1.38), (0.35, 1.42)):
        m.box("plaster_cream", (px - 0.22, py - 0.22, 0.075), (px + 0.22, py + 0.22, 0.09))
        m.box("plaster_cream", (px - 0.22, py - 0.22, -0.09), (px + 0.22, py + 0.22, -0.075))
    m.box("copper", (-1.35, 2.55, -0.38), (1.35, 2.75, 0.38))
    return m


def park_pergola():
    m = Mesh()
    for sz in (-2.4, 0.0, 2.4):
        for sx in (-1.8, 1.8):
            m.cylinder("ashlar", (sx, -0.2, sz), 0.26, 0.65, 8)
            m.cylinder("timber", (sx, 0.45, sz), 0.15, 2.85, 8)
        m.box("timber", (-2.1, 3.2, sz - 0.12), (2.1, 3.44, sz + 0.12))
    for sx in (-1.5, -0.75, 0.0, 0.75, 1.5):
        m.box("timber", (sx - 0.07, 3.42, -2.75), (sx + 0.07, 3.56, 2.75))
    for vx, vz in ((-1.6, -1.2), (1.6, 1.1), (-0.6, 2.0), (0.8, -1.9)):
        m.dome("foliage_lush", (vx, 3.55, vz), 0.95, 0.42, 8, 3)
    return m


def dock_bollard_cluster():
    m = Mesh()
    for bx, bz in ((-1.1, 0.0), (1.1, 0.0)):
        m.cylinder("iron", (bx, -0.2, bz), 0.28, 0.85, 8, top_radius=0.22)
        m.cylinder("iron", (bx, 0.65, bz), 0.34, 0.16, 8)
    m.box("planks_dark", (-0.65, 0.0, -1.25), (0.65, 0.72, -0.35))
    m.box("timber", (-0.52, 0.72, -1.15), (0.48, 1.32, -0.45))
    m.cylinder("planks_dark", (0.85, 0.0, -0.95), 0.36, 0.92, 8)
    return m


def steam_boiler_unit():
    m = Mesh()
    m.box("ashlar_dark", (-1.8, -0.2, -1.2), (1.8, 0.65, 1.2))
    m.cylinder("iron_rust", (0, 0.65, 0), 1.05, 2.6, 12)
    m.dome("iron", (0, 3.25, 0), 1.05, 0.65, 12, 4)
    m.cylinder("iron", (0.45, 3.4, 0.0), 0.28, 2.2, 8)
    m.cylinder("brass", (-0.95, 1.1, 0.65), 0.14, 1.6, 8)
    _cogwheel(m, "brass", (-0.95, 2.0, 0.85), 0.38, 8, axis="z", thick=0.08)
    m.box("lamp_glow", (-0.35, 1.25, 1.02), (0.35, 1.75, 1.12))
    return m


def aether_brazier():
    m = Mesh()
    m.cylinder("ashlar_dark", (0, -0.2, 0), 0.95, 0.55, 8)
    for k in range(3):
        a = 2 * math.pi * k / 3.0
        m.segment_box("brass", (math.cos(a) * 0.72, 0.55, math.sin(a) * 0.72),
                      (math.cos(a) * 0.42, 2.1, math.sin(a) * 0.42), 0.1, 0.1)
    m.cylinder("iron", (0, 2.05, 0), 0.68, 0.42, 8, top_radius=0.82)
    m.dome("reactor", (0, 2.45, 0), 0.58, 0.85, 8, 4)
    return m


def rural_cart_well():
    m = Mesh()
    m.cylinder("ashlar", (0, -0.2, 0), 1.05, 1.05, 10)
    m.cylinder("water", (0, 0.72, 0), 0.82, 0.12, 10)
    for sx in (-1, 1):
        m.box("timber", (sx * 0.92 - 0.09, 0.95, -0.09), (sx * 0.92 + 0.09, 2.65, 0.09))
    m.cone("roof_tile", (0, 2.55, 0), 1.45, 1.15, 6)
    m.box("planks_dark", (1.6, 0.55, -0.75), (3.1, 1.15, 0.75))
    for wz in (-0.82, 0.82):
        m.cylinder("timber", (2.35, 0.52, wz), 0.52, 0.12, 10)
    return m


def cafe_table_set():
    m = Mesh()
    m.cylinder("iron", (0.0, 0.0, 0.0), 0.28, 0.06, 10)
    m.cylinder("iron", (0.0, 0.06, 0.0), 0.06, 0.78, 8)
    m.cylinder("planks", (0.0, 0.84, 0.0), 0.72, 0.06, 14)
    m.cylinder("brass", (0.0, 0.90, 0.0), 0.05, 1.95, 8)
    m.cone("fabric_red", (0.0, 2.55, 0.0), 1.48, 0.62, 10)
    m.cylinder("brass", (0.0, 3.14, 0.0), 0.08, 0.14, 8)
    for k in range(3):
        a = k * (2.0 * math.pi / 3.0) + 0.3
        cx, cz = math.cos(a) * 1.05, math.sin(a) * 1.05
        m.cylinder("iron", (cx, 0.0, cz), 0.20, 0.46, 8)
        m.cylinder("timber", (cx, 0.46, cz), 0.28, 0.05, 10)
        bx, bz = cx + math.cos(a) * 0.24, cz + math.sin(a) * 0.24
        m.box("iron", (bx - 0.18, 0.46, bz - 0.04), (bx + 0.18, 0.92, bz + 0.04))
    return m


def flower_cart():
    m = Mesh()
    m.box("timber", (-1.15, 0.62, -0.62), (1.15, 1.08, 0.62))
    m.box("planks", (-1.05, 1.08, -0.52), (1.05, 1.18, 0.52))
    for lx in (-0.85, 0.85):
        for lz in (-0.52, 0.52):
            m.cylinder("timber", (lx, 1.08, lz), 0.05, 1.38, 6)
    m.box("fabric_green", (-1.22, 2.38, -0.74), (1.22, 2.52, 0.74))
    m.box("brass", (-1.26, 2.34, -0.78), (1.26, 2.40, 0.78))
    for fx, mat in ((-0.68, "fabric_red"), (-0.22, "amber_window"), (0.24, "fabric_blue"), (0.68, "fabric_red")):
        m.box("field", (fx - 0.18, 1.18, -0.40), (fx + 0.18, 1.36, 0.40))
        m.dome(mat, (fx, 1.38, -0.14), 0.18, 0.22, 8, 3)
        m.dome(mat, (fx, 1.36, 0.18), 0.17, 0.20, 8, 3)
    for wz in (-0.68, 0.68):
        m.cylinder("iron", (-0.55, 0.46, wz), 0.46, 0.10, 12)
        m.cylinder("timber", (0.72, 0.0, wz * 0.7), 0.07, 0.62, 6)
    return m


def street_shrine():
    m = Mesh()
    m.box("ashlar_dark", (-0.95, 0.0, -0.95), (0.95, 0.42, 0.95))
    m.box("ashlar", (-0.68, 0.42, -0.68), (0.68, 2.15, 0.68))
    m.box("brass", (-0.74, 2.15, -0.74), (0.74, 2.32, 0.74))
    for cx in (-0.46, 0.46):
        for cz in (-0.46, 0.46):
            m.cylinder("brass", (cx, 2.32, cz), 0.07, 1.25, 8)
    m.cylinder("amber_window", (0.0, 2.48, 0.0), 0.26, 0.85, 10)
    m.cone("copper", (0.0, 3.57, 0.0), 0.92, 1.05, 8)
    m.cylinder("brass", (0.0, 4.60, 0.0), 0.05, 0.48, 6)
    return m


def market_stall_cluster():
    m = Mesh()
    for ox, canopy in ((-1.35, "fabric_red"), (1.35, "fabric_blue")):
        for px in (-1.05, 1.05):
            for pz in (-0.75, 0.75):
                m.box("timber", (ox + px - 0.06, 0.0, pz - 0.06), (ox + px + 0.06, 2.55, pz + 0.06))
        m.box("planks", (ox - 1.15, 0.85, -0.78), (ox + 1.15, 0.96, 0.78))
        m.box("timber", (ox - 1.12, 0.0, -0.72), (ox + 1.12, 0.85, 0.72))
        m.box(canopy, (ox - 1.28, 2.48, -1.02), (ox + 1.28, 2.68, 1.02))
        m.box("amber_window", (ox - 0.14, 2.18, 0.65), (ox + 0.14, 2.46, 0.85))
        for bx in (-0.65, 0.0, 0.65):
            m.box("field" if bx < 0 else "brass", (ox + bx - 0.24, 0.96, -0.35), (ox + bx + 0.24, 1.28, 0.35))
    m.box("timber", (-0.38, 0.0, -0.45), (0.38, 0.68, 0.45))
    m.cylinder("planks", (0.0, 0.0, 0.78), 0.32, 0.78, 10)
    return m


def cargo_handcart():
    m = Mesh()
    m.box("timber", (-1.10, 0.55, -0.68), (1.10, 0.92, 0.68))
    m.box("timber", (-0.82, 0.92, -0.52), (-0.05, 1.62, 0.52))
    m.cylinder("planks", (0.48, 0.92, -0.22), 0.30, 0.76, 10)
    m.cylinder("planks", (0.48, 0.92, 0.32), 0.28, 0.72, 10)
    m.box("iron", (-1.75, 0.65, -0.46), (-1.10, 0.75, -0.36))
    m.box("iron", (-1.75, 0.65, 0.36), (-1.10, 0.75, 0.46))
    for wz in (-0.74, 0.74):
        rim = [(0.15 + math.cos(k * math.pi / 6) * 0.46, 0.48 + math.sin(k * math.pi / 6) * 0.46, wz) for k in range(12)]
        for k in range(12):
            m.segment_box("iron", rim[k], rim[(k + 1) % 12], 0.10, 0.07)
        for k in range(3):
            m.segment_box("timber", rim[k * 2], rim[k * 2 + 6], 0.06, 0.06)
        m.segment_box("iron", (0.15, 0.48, 0.0), (0.15, 0.48, wz * 1.1), 0.09, 0.09)
    return m


def overhead_garland():
    m = Mesh()
    span = 9.2
    m.segment_box("iron", (-span * 0.5, 5.95, 0.0), (0.0, 5.25, 0.0), 0.06, 0.06)
    m.segment_box("iron", (0.0, 5.25, 0.0), (span * 0.5, 5.95, 0.0), 0.06, 0.06)
    mats = ("fabric_red", "fabric_blue", "fabric_green", "amber_window")
    for k in range(-4, 5):
        x = k * 0.92
        sag = 5.25 + 0.70 * (abs(k) / 4.5) ** 2
        if k % 2 == 0:
            m.cylinder("amber_window", (x, sag - 0.36, 0.0), 0.14, 0.28, 8)
            m.cylinder("brass", (x, sag - 0.08, 0.0), 0.16, 0.08, 8)
        else:
            mat = mats[abs(k) % 3]
            m.box(mat, (x - 0.18, sag - 0.44, -0.04), (x + 0.18, sag - 0.04, 0.04))
    return m


LANDMARKS = {
    "clocktower_imperial": clocktower_imperial,
    "blast_furnace_titan": blast_furnace_titan,
    "lighthouse_harbor": lighthouse_harbor,
    "aether_observatory": aether_observatory,
    "viaduct_arch_gate": viaduct_arch_gate,
    "grand_wind_mill": grand_wind_mill,
    "reactor_cathedral": reactor_cathedral,
    "triumphal_arch": triumphal_arch,
    "rotunda_pavilion": rotunda_pavilion,
    "bell_campanile": bell_campanile,
    "obelisk_monument": obelisk_monument,
    "airship_mooring_mast": airship_mooring_mast,
    "statue_colossus": statue_colossus,
    "tesla_spire": tesla_spire,
    "glass_conservatory": glass_conservatory,
    "celestial_armillary": celestial_armillary,
    "alchemical_alembic": alchemical_alembic,
    "gasholder_frame": gasholder_frame,
    "steam_hammer_gantry": steam_hammer_gantry,
    "cooling_tower_hyper": cooling_tower_hyper,
    "cogwheel_monument": cogwheel_monument,
    "harbor_gantry_crane": harbor_gantry_crane,
    "sea_watch_bastion": sea_watch_bastion,
    "maritime_signal_mast": maritime_signal_mast,
    "drydock_arch": drydock_arch,
    "stone_watch_keep": stone_watch_keep,
    "chapel_bell_gable": chapel_bell_gable,
    "granary_silo_pair": granary_silo_pair,
    "wooden_wind_pump": wooden_wind_pump,
    "canyon_lift_tower": canyon_lift_tower,
    "sewer_siphon_dome": sewer_siphon_dome,
    "hanging_lantern_pylon": hanging_lantern_pylon,
    "aether_condenser_tower": aether_condenser_tower,
    "cavern_drill_rig": cavern_drill_rig,
    "spore_cultivation_vat": spore_cultivation_vat,
    "subterranean_relay_arch": subterranean_relay_arch,
    "city_wall_tower": city_wall_tower,
    "city_wall_gatehouse": city_wall_gatehouse,
    "breakwater_bastion": breakwater_bastion,
}

AMBIENT_PROPS = {
    "street_clock_kiosk": street_clock_kiosk,
    "steam_grate_vent": steam_grate_vent,
    "lantern_arch": lantern_arch,
    "market_gazebo": market_gazebo,
    "water_pump_fountain": water_pump_fountain,
    "notice_board": notice_board,
    "park_pergola": park_pergola,
    "dock_bollard_cluster": dock_bollard_cluster,
    "steam_boiler_unit": steam_boiler_unit,
    "aether_brazier": aether_brazier,
    "rural_cart_well": rural_cart_well,
    "cafe_table_set": cafe_table_set,
    "flower_cart": flower_cart,
    "street_shrine": street_shrine,
    "market_stall_cluster": market_stall_cluster,
    "cargo_handcart": cargo_handcart,
    "overhead_garland": overhead_garland,
}

HAND_MODELLED_ARCHITECTURE = (
    "senate_palace", "river_gate", "rolling_mill", "coal_tipple", "trade_exchange", "tide_clock", "lantern_tenement", "scrap_temple",
    "aether_wheel_hall", "grand_library", "twin_minster", "aether_clock_spire", "steam_works", "great_barn", "field_shrine", "smelter_cascade", "colossus_archive",
    "city_wall_tower", "city_wall_gatehouse", "bell_campanile", "triumphal_arch", "rotunda_pavilion", "obelisk_monument",
    "airship_mooring_mast", "tesla_spire", "glass_conservatory", "alchemical_alembic", "orrery", "celestial_armillary",
    "cooling_tower_hyper", "gasholder_frame", "cogwheel_monument", "steam_hammer_gantry", "water_tank",
    "drydock_arch", "tunnel", "maritime_signal_mast", "breakwater_bastion", "sea_watch_bastion",
    "granary_silo_pair", "wooden_wind_pump", "chapel_bell_gable", "stone_watch_keep",
    "hanging_lantern_pylon", "canyon_lift_tower", "sewer_siphon_dome", "aether_condenser_tower",
    "cavern_drill_rig", "spore_cultivation_vat", "subterranean_relay_arch",
)
HAND_MODELLED_DECORATION = (
    "wreck_wood", "wreck_stone", "wreck_metal", "shard_plank", "shard_stone", "shard_plate", "repair_hammer",
    "square_candelabra",
    "window_shutters_green", "window_shutters_blue", "window_shutters_red", "window_flowers_red", "window_flowers_white",
    "guild_sign_key", "guild_sign_boot", "guild_sign_tankard", "guild_sign_pretzel", "guild_sign_cogwheel",
    "imperial_colonnade", "royal_carriage", "ladle_wagon", "pipe_bridge", "net_drying_rack", "whale_skeleton", "noodle_stall",
    "neon_gateway", "aether_orrery", "specimen_dome", "steam_harvester", "hay_wagon", "containment_coil", "crystal_lantern",
    "lantern_arch", "banner", "notice_board", "overhead_garland", "water_pump_fountain", "cargo_handcart", "street_shrine",
    "steam_grate_vent", "steam_boiler_unit", "flower_cart", "cafe_table_set", "aether_brazier", "dock_bollard_cluster",
    "park_pergola", "rural_cart_well", "street_clock_kiosk", "market_stall_cluster", "stall", "market_gazebo",
    "fountain", "hedge_trimmed", "wall_ivy", "planter_botanical", "planter_atoxic", "planter_baroque", "planter_iron",
    "barrels", "bush_moss", "crane", "harbor_gantry_crane",
    "newspaper_kiosk", "fountain_bench_ring", "tool_rack_workbench", "coal_heap_barrow", "cargo_crate_stack", "lobster_pot_pile",
    "scrap_heap_shrine", "laundry_line_posts", "telescope_stand", "specimen_cabinet", "milk_churn_cart", "scarecrow_haystack",
    "crystal_sampler_station", "filter_mask_stand",
    "gully_grate", "manhole_cover", "litter_leaves", "litter_papers", "litter_straw", "crack_weeds",
    "fungus_cluster", "mushroom_giant", "bush_coastal", "tree_a", "tree_b", "tree_c", "tree_autumn", "tree_soot",
    "tree_botanical", "tree_coastal", "cypress", "conifer", "bench", "crates", "lamp_post", "statue",
)

LANDMARK_RADIUS = {
    "triumphal_arch": 8.0, "rotunda_pavilion": 7.5, "bell_campanile": 4.5, "obelisk_monument": 4.8,
    "airship_mooring_mast": 5.5, "statue_colossus": 5.8, "tesla_spire": 5.5, "glass_conservatory": 8.0,
    "celestial_armillary": 6.6, "alchemical_alembic": 6.4, "gasholder_frame": 9.0, "steam_hammer_gantry": 6.8,
    "cooling_tower_hyper": 8.6, "cogwheel_monument": 6.2, "harbor_gantry_crane": 6.0, "sea_watch_bastion": 7.0,
    "maritime_signal_mast": 4.5, "drydock_arch": 8.4, "stone_watch_keep": 5.0, "chapel_bell_gable": 6.6,
    "granary_silo_pair": 8.6, "wooden_wind_pump": 4.2, "canyon_lift_tower": 4.5, "sewer_siphon_dome": 6.8,
    "hanging_lantern_pylon": 4.2, "aether_condenser_tower": 6.6, "cavern_drill_rig": 6.4, "spore_cultivation_vat": 6.0,
    "subterranean_relay_arch": 8.6, "city_wall_tower": 8.2, "city_wall_gatehouse": 16.0, "breakwater_bastion": 12.5,
}


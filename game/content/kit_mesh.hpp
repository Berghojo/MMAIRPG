#pragma once
#include <algorithm>
#include <cmath>

#include "engine/render/mesh.hpp"
#include "game/content/materials.hpp"

namespace game::detail {

using namespace mm;

struct M {
    MeshData d;
    uint8_t layer = C_BRICK, flags = 0;
    float ao = 1;
    Vec3 tint{1, 1, 1};

    M& mat(int l, uint8_t f = 0, Vec3 t = {1, 1, 1}, float a = 1) {
        layer = uint8_t(l), flags = f, tint = t, ao = a;
        return *this;
    }
    uint32_t v(Vec3 p, Vec3 n, float u, float w) {
        const uint32_t i = d.vertex(p, n, u, w, layer, flags, 0, ao);
        MeshVertex& mv = d.vertices[i];
        auto b = [](float x) { return uint8_t(std::lround(std::clamp(x, 0.0f, 1.0f) * 255)); };
        mv.r = b(tint.x), mv.g = b(tint.y), mv.b = b(tint.z), mv.a = 255;
        return i;
    }
        void quad(Vec3 a, Vec3 b, Vec3 c, Vec3 e, Vec3 n) {
        if (dot(cross(b - a, c - a), n) < 0) std::swap(b, e);
        const Vec3 t = normalize(b - a), bt = cross(n, t);
        auto uv = [&](Vec3 p, float& u, float& w) { u = dot(p - a, t), w = dot(p - a, bt); };
        float u0, w0, u1, w1, u2, w2, u3, w3;
        uv(a, u0, w0), uv(b, u1, w1), uv(c, u2, w2), uv(e, u3, w3);
        d.quad(v(a, n, u0, w0), v(b, n, u1, w1), v(c, n, u2, w2), v(e, n, u3, w3));
    }
    void quadAuto(Vec3 a, Vec3 b, Vec3 c, Vec3 e, Vec3 outward) {
        Vec3 n = cross(b - a, e - a);
        if (length(n) < 1e-9f) n = cross(c - b, e - b);
        n = normalize(n);
        if (dot(n, outward) < 0) n = -n;
        quad(a, b, c, e, n);
    }
    void tri(Vec3 a, Vec3 b, Vec3 c, Vec3 outward) {
        Vec3 n = normalize(cross(b - a, c - a));
        if (dot(n, outward) < 0) {
            std::swap(b, c);
            n = -n;
        }
        const Vec3 t = normalize(b - a), bt = cross(n, t);
        d.tri(v(a, n, 0, 0), v(b, n, dot(b - a, t), dot(b - a, bt)), v(c, n, dot(c - a, t), dot(c - a, bt)));
    }
        void box(Vec3 lo, Vec3 hi, int skip = 0) {
        const float x0 = lo.x, y0 = lo.y, z0 = lo.z, x1 = hi.x, y1 = hi.y, z1 = hi.z;
        if (!(skip & 1)) quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0});
        if (!(skip & 2)) quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0});
        if (!(skip & 4)) quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, {0, -1, 0});
        if (!(skip & 8)) quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, {0, 1, 0});
        if (!(skip & 16)) quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1});
        if (!(skip & 32)) quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1});
    }
        void obox(Vec3 c, Vec3 X, Vec3 Y, Vec3 Z, float hx, float hy, float hz) {
        for (int s = -1; s <= 1; s += 2) {
            const float f = float(s);
            const Vec3 cx = c + X * (hx * f), cy = c + Y * (hy * f), cz = c + Z * (hz * f);
            quad(cx - Y * hy - Z * hz, cx + Y * hy - Z * hz, cx + Y * hy + Z * hz, cx - Y * hy + Z * hz, X * f);
            quad(cy - X * hx - Z * hz, cy + X * hx - Z * hz, cy + X * hx + Z * hz, cy - X * hx + Z * hz, Y * f);
            quad(cz - X * hx - Y * hy, cz + X * hx - Y * hy, cz + X * hx + Y * hy, cz - X * hx + Y * hy, Z * f);
        }
    }
        void tube(Vec3 a, Vec3 b, float r0, float r1, int segs, bool caps = true) {
        const Vec3 w = normalize(b - a);
        const Vec3 helper = std::abs(w.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
        const Vec3 u = normalize(cross(w, helper)), vv = cross(w, u);
        const float len = length(b - a);
        const float slope = (r0 - r1) / std::max(len, 1e-4f);
        const uint32_t base = uint32_t(d.vertices.size());
        for (int i = 0; i <= segs; ++i) {
            const float t = float(i) / float(segs) * 2 * mm::PI;
            const Vec3 dir = u * std::cos(t) + vv * std::sin(t);
            const Vec3 n = normalize(dir + w * slope);
            v(a + dir * r0, n, t * r0, 0);
            v(b + dir * r1, n, t * r1, len);
        }
        for (int i = 0; i < segs; ++i) {
            const uint32_t i0 = base + uint32_t(i) * 2;
            d.quad(i0, i0 + 2, i0 + 3, i0 + 1);
        }
        if (!caps) return;
        for (int e = 0; e < 2; ++e) {
            const Vec3 c = e ? b : a, n = e ? w : -w;
            const float r = e ? r1 : r0;
            if (r <= 0.001f) continue;
            const uint32_t ci = v(c, n, 0, 0);
            const uint32_t rb = uint32_t(d.vertices.size());
            for (int i = 0; i <= segs; ++i) {
                const float t = float(i) / float(segs) * 2 * mm::PI;
                const Vec3 dir = u * std::cos(t) + vv * std::sin(t);
                v(c + dir * r, n, std::cos(t) * r, std::sin(t) * r);
            }
            for (int i = 0; i < segs; ++i) {
                if (e) d.tri(ci, rb + uint32_t(i), rb + uint32_t(i) + 1);
                else d.tri(ci, rb + uint32_t(i) + 1, rb + uint32_t(i));
            }
        }
    }
        void dome(Vec3 c, float r, int segs, int rings, float squash = 1) {
        const uint32_t base = uint32_t(d.vertices.size());
        for (int j = 0; j <= rings; ++j) {
            const float ph = float(j) / float(rings) * mm::PI / 2;
            for (int i = 0; i <= segs; ++i) {
                const float t = float(i) / float(segs) * 2 * mm::PI;
                const Vec3 dir{std::cos(ph) * std::cos(t), std::sin(ph), -std::cos(ph) * std::sin(t)};
                v(c + Vec3{dir.x * r, dir.y * r * squash, dir.z * r}, normalize(Vec3{dir.x, dir.y / squash, dir.z}), t * r, ph * r);
            }
        }
        const uint32_t row = uint32_t(segs + 1);
        for (int j = 0; j < rings; ++j)
            for (int i = 0; i < segs; ++i) {
                const uint32_t a = base + uint32_t(j) * row + uint32_t(i);
                d.quad(a, a + 1, a + row + 1, a + row);
            }
    }
};

}

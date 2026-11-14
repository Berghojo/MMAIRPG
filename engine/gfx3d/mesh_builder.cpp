#include "engine/gfx3d/mesh_builder.hpp"

#include <cmath>

namespace mm {
namespace {
int8_t packN(float v) { return int8_t(std::lround(v * 127.f)); }
}  // namespace

void MeshBuilder::quad(const Vec3 p[4], const float uv[4][2], Vec3 n, const QuadStyle& s, const float ao[4], const float windW[4]) {
    const auto base = uint32_t(vertices.size());
    for (int i = 0; i < 4; ++i) {
        Vertex3D v{};
        v.px = p[i].x;
        v.py = p[i].y;
        v.pz = p[i].z;
        v.u = uv[i][0];
        v.v = uv[i][1];
        v.layer = s.layer;
        v.nx = packN(n.x);
        v.ny = packN(n.y);
        v.nz = packN(n.z);
        v.r = uint8_t(s.color);
        v.g = uint8_t(s.color >> 8);
        v.b = uint8_t(s.color >> 16);
        v.a = uint8_t(s.color >> 24);
        v.ao = uint8_t(std::lround((ao ? ao[i] : 1.f) * 255));
        v.frames = s.frames;
        v.flags = s.flags;
        // wind weight is stored in the spare byte (0 = rooted, 255 = sways fully)
        v._m = uint8_t(std::lround((windW ? windW[i] : 0.f) * 255));
        vertices.push_back(v);
    }
    // flip the diagonal so AO interpolates without anisotropy artefacts
    const bool flip = ao && ao[0] + ao[2] < ao[1] + ao[3];
    if (flip) indices.insert(indices.end(), {base + 1, base + 2, base + 3, base + 1, base + 3, base});
    else indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

void MeshBuilder::boxFace(Vec3 lo, Vec3 hi, int dir, const QuadStyle& s, const float ao[4]) {
    static const float sideUv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    Vec3 p[4];
    Vec3 n;
    switch (dir) {
        case 0: p[0] = {hi.x, lo.y, hi.z}; p[1] = {hi.x, lo.y, lo.z}; p[2] = {hi.x, hi.y, lo.z}; p[3] = {hi.x, hi.y, hi.z}; n = {1, 0, 0}; break;
        case 1: p[0] = {lo.x, lo.y, lo.z}; p[1] = {lo.x, lo.y, hi.z}; p[2] = {lo.x, hi.y, hi.z}; p[3] = {lo.x, hi.y, lo.z}; n = {-1, 0, 0}; break;
        case 2: p[0] = {lo.x, hi.y, hi.z}; p[1] = {hi.x, hi.y, hi.z}; p[2] = {hi.x, hi.y, lo.z}; p[3] = {lo.x, hi.y, lo.z}; n = {0, 1, 0}; break;
        case 3: p[0] = {lo.x, lo.y, lo.z}; p[1] = {hi.x, lo.y, lo.z}; p[2] = {hi.x, lo.y, hi.z}; p[3] = {lo.x, lo.y, hi.z}; n = {0, -1, 0}; break;
        case 4: p[0] = {lo.x, lo.y, hi.z}; p[1] = {hi.x, lo.y, hi.z}; p[2] = {hi.x, hi.y, hi.z}; p[3] = {lo.x, hi.y, hi.z}; n = {0, 0, 1}; break;
        default: p[0] = {hi.x, lo.y, lo.z}; p[1] = {lo.x, lo.y, lo.z}; p[2] = {lo.x, hi.y, lo.z}; p[3] = {hi.x, hi.y, lo.z}; n = {0, 0, -1}; break;
    }
    quad(p, sideUv, n, s, ao);
}

void MeshBuilder::box(Vec3 lo, Vec3 hi, const QuadStyle& top, const QuadStyle& side, const QuadStyle& bottom) {
    boxFace(lo, hi, 2, top);
    boxFace(lo, hi, 3, bottom);
    for (int d : {0, 1, 4, 5}) boxFace(lo, hi, d, side);
}

void MeshBuilder::cross(Vec3 b, float hw, float h, const QuadStyle& s) {
    static const float uv[4][2] = {{0, 1}, {1, 1}, {1, 0}, {0, 0}};
    static const float wind[4] = {0, 0, 1, 1};
    const float d = hw * 0.7071f;
    const Vec3 dirs[2] = {{d, 0, d}, {d, 0, -d}};
    // foliage is lit with an upward normal on both sides -> soft, even shading
    const Vec3 up{0, 1, 0};
    for (const Vec3& a : dirs) {
        Vec3 p[4] = {b - a, b + a, b + a + Vec3{0, h, 0}, b - a + Vec3{0, h, 0}};
        quad(p, uv, up, s, nullptr, wind);
        Vec3 q[4] = {b + a, b - a, b - a + Vec3{0, h, 0}, b + a + Vec3{0, h, 0}};
        quad(q, uv, up, s, nullptr, wind);
    }
}

}  // namespace mm

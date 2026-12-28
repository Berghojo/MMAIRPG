#include "engine/render/mesh.hpp"

#include <algorithm>
#include <cmath>

namespace mm {

void MeshData::append(const MeshData& o, const Mat4& xf) {
    const auto base = uint32_t(vertices.size());
    const Mat4 inv = xf.inverse();
    for (MeshVertex v : o.vertices) {
        const Vec3 p = xf.transformPoint({v.px, v.py, v.pz});
        const Vec3 on = unpackPackedVec3(v.normal);
        const Vec3 n = normalize(Vec3{inv(0, 0) * on.x + inv(1, 0) * on.y + inv(2, 0) * on.z,
                                      inv(0, 1) * on.x + inv(1, 1) * on.y + inv(2, 1) * on.z,
                                      inv(0, 2) * on.x + inv(1, 2) * on.y + inv(2, 2) * on.z});
        v.px = p.x;
        v.py = p.y;
        v.pz = p.z;
        v.normal = packNormal(n);
        if (v.tangent != 0) {
            const Vec3 ot = unpackPackedVec3(v.tangent);
            const Vec3 wt = xf.transformDir(ot);
            const float wl = length(wt);
            const Vec3 t = wl > 1e-6f ? (wt / wl) : Vec3{1.0f, 0.0f, 0.0f};
            const float sign = unpackTangentSign(v.tangent);
            v.tangent = packTangent(t, sign);
        }
        vertices.push_back(v);
    }
    for (uint32_t i : o.indices) indices.push_back(base + i);
    if (!o.skin.empty() || !skin.empty()) {
        skin.resize(base);
        if (o.skin.size() == o.vertices.size()) skin.insert(skin.end(), o.skin.begin(), o.skin.end());
        else skin.resize(vertices.size());
    }
}

void MeshData::bounds(Vec3& center, float& radius) const {
    Vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (const MeshVertex& v : vertices) {
        lo = {std::min(lo.x, v.px), std::min(lo.y, v.py), std::min(lo.z, v.pz)};
        hi = {std::max(hi.x, v.px), std::max(hi.y, v.py), std::max(hi.z, v.pz)};
    }
    center = (lo + hi) * 0.5f;
    radius = 0;
    for (const MeshVertex& v : vertices) radius = std::max(radius, length(Vec3{v.px, v.py, v.pz} - center));
}

Vec3 MeshData::halfExtent(Vec3 center) const {
    Vec3 half;
    for (const MeshVertex& v : vertices)
        half = {std::max(half.x, std::abs(v.px - center.x)), std::max(half.y, std::abs(v.py - center.y)), std::max(half.z, std::abs(v.pz - center.z))};
    return half;
}

void MeshData::computeNormals() {
    std::vector<Vec3> acc(vertices.size());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const MeshVertex &a = vertices[indices[i]], &b = vertices[indices[i + 1]], &c = vertices[indices[i + 2]];
        const Vec3 n = cross(Vec3{b.px - a.px, b.py - a.py, b.pz - a.pz}, Vec3{c.px - a.px, c.py - a.py, c.pz - a.pz});
        for (int k = 0; k < 3; ++k) acc[indices[i + size_t(k)]] += n;
    }
    for (size_t i = 0; i < vertices.size(); ++i) vertices[i].normal = packNormal(normalize(acc[i]));
}

void MeshData::computeTangents() {
    if (vertices.empty()) return;
    std::vector<Vec3> tan1(vertices.size());
    std::vector<Vec3> tan2(vertices.size());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
        const MeshVertex& v0 = vertices[i0];
        const MeshVertex& v1 = vertices[i1];
        const MeshVertex& v2 = vertices[i2];
        const float x1 = v1.px - v0.px, y1 = v1.py - v0.py, z1 = v1.pz - v0.pz;
        const float x2 = v2.px - v0.px, y2 = v2.py - v0.py, z2 = v2.pz - v0.pz;
        const float s1 = v1.u - v0.u, t1 = v1.v - v0.v;
        const float s2 = v2.u - v0.u, t2 = v2.v - v0.v;
        const float det = s1 * t2 - s2 * t1;
        if (std::abs(det) < 1e-12f) continue;
        const float r = 1.0f / det;
        const Vec3 sd{(t2 * x1 - t1 * x2) * r, (t2 * y1 - t1 * y2) * r, (t2 * z1 - t1 * z2) * r};
        const Vec3 td{(s1 * x2 - s2 * x1) * r, (s1 * y2 - s2 * y1) * r, (s1 * z2 - s2 * z1) * r};
        tan1[i0] += sd;
        tan1[i1] += sd;
        tan1[i2] += sd;
        tan2[i0] += td;
        tan2[i1] += td;
        tan2[i2] += td;
    }
    for (size_t i = 0; i < vertices.size(); ++i) {
        const Vec3 n = normalize(unpackPackedVec3(vertices[i].normal));
        Vec3 t = tan1[i];
        t = t - n * dot(n, t);
        if (dot(t, t) < 1e-10f) {
            const Vec3 up = std::abs(n.y) < 0.99f ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
            t = normalize(cross(up, n));
        } else {
            t = normalize(t);
        }
        const float sign = dot(cross(n, t), tan2[i]) < 0.0f ? -1.0f : 1.0f;
        vertices[i].tangent = packTangent(t, sign);
    }
}

}  // namespace mm

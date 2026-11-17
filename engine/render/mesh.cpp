#include "engine/render/mesh.hpp"

#include <algorithm>

namespace mm {

void MeshData::append(const MeshData& o, const Mat4& xf) {
    const auto base = uint32_t(vertices.size());
    // normals take the inverse transpose: with uneven scale (stretched domes, vaults) M itself would tilt them
    const Mat4 inv = xf.inverse();
    for (MeshVertex v : o.vertices) {
        const Vec3 p = xf.transformPoint({v.px, v.py, v.pz});
        auto unpack = [](uint32_t n, int s) {
            int32_t c = int32_t((n >> s) & 0x3ff);
            if (c & 0x200) c -= 0x400;
            return float(c) / 511.f;
        };
        const Vec3 on{unpack(v.normal, 0), unpack(v.normal, 10), unpack(v.normal, 20)};
        const Vec3 n = normalize(Vec3{inv(0, 0) * on.x + inv(1, 0) * on.y + inv(2, 0) * on.z, inv(0, 1) * on.x + inv(1, 1) * on.y + inv(2, 1) * on.z,
                                      inv(0, 2) * on.x + inv(1, 2) * on.y + inv(2, 2) * on.z});
        v.px = p.x;
        v.py = p.y;
        v.pz = p.z;
        v.normal = packNormal(n);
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

void MeshData::computeNormals() {
    std::vector<Vec3> acc(vertices.size());
    for (size_t i = 0; i + 2 < indices.size(); i += 3) {
        const MeshVertex &a = vertices[indices[i]], &b = vertices[indices[i + 1]], &c = vertices[indices[i + 2]];
        const Vec3 n = cross(Vec3{b.px - a.px, b.py - a.py, b.pz - a.pz}, Vec3{c.px - a.px, c.py - a.py, c.pz - a.pz});
        for (int k = 0; k < 3; ++k) acc[indices[i + size_t(k)]] += n;
    }
    for (size_t i = 0; i < vertices.size(); ++i) vertices[i].normal = packNormal(normalize(acc[i]));
}

}  // namespace mm

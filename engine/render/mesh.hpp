#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/gpu.hpp"

namespace mm {

struct MeshVertex {
    float px, py, pz;
    uint32_t normal;
    uint32_t tangent;
    float u, v;
    uint8_t wind, ao, r, g;
    uint8_t layer, flags, b, a;
};
static_assert(sizeof(MeshVertex) == 36);

enum MeshFlags : uint8_t {
    MF_CUTOUT = 1,
    MF_TRANSLUCENT = 2,
    MF_TRIPLANAR = 4,
};

inline uint32_t packNormal(Vec3 n) {
    auto c = [](float v) { return uint32_t(int32_t(std::lround(std::clamp(v, -1.0f, 1.0f) * 511.0f)) & 0x3ff); };
    return c(n.x) | (c(n.y) << 10) | (c(n.z) << 20);
}
inline Vec3 unpackNormal10(uint32_t pk) {
    auto s10 = [](uint32_t u) {
        int32_t v = int32_t(u & 0x3ffu);
        if (v & 0x200) v -= 1024;
        return float(v) / 511.0f;
    };
    const Vec3 n{s10(pk), s10(pk >> 10), s10(pk >> 20)};
    const float ln = length(n);
    return ln > 1e-5f ? n / ln : Vec3{0.0f, 1.0f, 0.0f};
}

inline uint32_t packTangent(Vec3 t, float sign = 1.0f) {
    auto c = [](float v) { return uint32_t(int32_t(std::lround(std::clamp(v, -1.0f, 1.0f) * 511.0f)) & 0x3ff); };
    const uint32_t w = sign < 0.0f ? 3u : 1u;
    return c(t.x) | (c(t.y) << 10) | (c(t.z) << 20) | (w << 30);
}

inline Vec3 unpackPackedVec3(uint32_t packed) {
    auto u = [](uint32_t v, int s) {
        int32_t c = int32_t((v >> s) & 0x3ff);
        if (c & 0x200) c -= 0x400;
        return float(c) / 511.0f;
    };
    return {u(packed, 0), u(packed, 10), u(packed, 20)};
}

inline float unpackTangentSign(uint32_t packed) {
    const uint32_t w = (packed >> 30) & 3u;
    return (w & 2u) ? -1.0f : 1.0f;
}

/** Up to four bone influences of a skinned vertex (weights in 1/255, summing to 255). */
struct SkinInfluence {
    uint8_t bone[4] = {0, 0, 0, 0};
    uint8_t weight[4] = {0, 0, 0, 0};
};
static_assert(sizeof(SkinInfluence) == 8);

/** CPU mesh under construction. */
struct MeshData {
    std::vector<MeshVertex> vertices;
    std::vector<uint32_t> indices;
    /** Empty for rigid meshes, otherwise one entry per vertex. */
    std::vector<SkinInfluence> skin;

    uint32_t vertex(Vec3 p, Vec3 n, float u, float v, uint8_t layer = 0, uint8_t flags = 0, float wind = 0, float ao = 1) {
        MeshVertex mv{};
        mv.px = p.x;
        mv.py = p.y;
        mv.pz = p.z;
        mv.normal = packNormal(normalize(n));
        mv.u = u;
        mv.v = v;
        mv.wind = uint8_t(std::lround(std::clamp(wind, 0.f, 1.f) * 255));
        mv.ao = uint8_t(std::lround(std::clamp(ao, 0.f, 1.f) * 255));
        mv.layer = layer;
        mv.flags = flags;
        vertices.push_back(mv);
        return uint32_t(vertices.size() - 1);
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { indices.insert(indices.end(), {a, b, c}); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { indices.insert(indices.end(), {a, b, c, a, c, d}); }
    void append(const MeshData& o, const Mat4& xf);
    void bounds(Vec3& center, float& radius) const;
    Vec3 halfExtent(Vec3 center) const;
    void computeNormals();
    void computeTangents();
};

/** Location of a mesh inside the shared pool. */
struct MeshHandle {
    uint32_t firstIndex = 0, indexCount = 0;
    int32_t baseVertex = 0;
    Vec3 center;
    float radius = 1;
    Vec3 half;
};

struct MeshRegion {
    uint32_t firstVertex = 0, vertexCapacity = 0;
    uint32_t firstIndex = 0, indexCapacity = 0;
};

/** All static meshes live in one vertex + one index buffer -> any mix can be drawn by one multi-draw. */
class MeshPool {
public:
    MeshHandle add(const MeshData& m);
    MeshRegion reserve(uint32_t vertices, uint32_t indices);
    bool rewrite(const MeshRegion& region, const std::vector<MeshVertex>& vertices, const std::vector<SkinInfluence>& skin,
                 const std::vector<uint32_t>& indices);
    struct Mark {
        size_t vertices = 0, indices = 0;
    };
    /** Everything added after mark() can be dropped with truncate() and replaced, e.g. per map. */
    Mark mark() const { return {vertices_.size(), indices_.size()}; }
    void truncate(Mark m);
    /** Uploads everything added so far; may be called again after truncate()/add(). Late pieces go into spare room, so a single
        model costs next to nothing; only when generation() changes must VAOs that bind the pool rebind. */
    void upload();
    uint32_t generation() const { return generation_; }
    gl::GLuint vao() const { return vao_; }
    gl::GLuint vbo() const { return vbo_.id(); }
    gl::GLuint ibo() const { return ibo_.id(); }
    /** Bytes of vertex, index and skin data in the pool (GPU memory once uploaded). */
    size_t bytes() const { return vertices_.size() * sizeof(MeshVertex) + indices_.size() * sizeof(uint32_t) + skin_.size() * sizeof(SkinInfluence); }
    /** Second vertex stream with the SkinInfluence of every vertex (same indexing as vbo()). */
    gl::GLuint skinVbo() const { return skinVbo_.id(); }
    ~MeshPool();

private:
    std::vector<MeshVertex> vertices_;
    std::vector<uint32_t> indices_;
    std::vector<SkinInfluence> skin_;  // parallel to vertices_ (zero for rigid meshes)
    static Buffer withSpare(const void* data, size_t bytes, size_t spareBytes);
    bool append();

    Buffer vbo_, ibo_, skinVbo_;
    Mark uploaded_, room_;
    gl::GLuint vao_ = 0;
    uint32_t generation_ = 0;
};

void setupMeshVertexFormat(gl::GLuint vao);
void setupPbrVertexFormat(gl::GLuint vao);

}  // namespace mm

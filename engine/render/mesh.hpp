#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/gpu.hpp"

namespace mm {

/** 32-byte static mesh vertex. */
struct MeshVertex {
    float px, py, pz;
    uint32_t normal;    // INT_2_10_10_10_REV
    float u, v;
    uint8_t wind, ao, r, g;   // wind weight, baked occlusion, free (characters: r beard density, g piece tag)
    uint8_t layer, flags, b, a;
};
static_assert(sizeof(MeshVertex) == 32);

enum MeshFlags : uint8_t {
    MF_CUTOUT = 1,       // alpha tested
    MF_TRANSLUCENT = 2,  // thin foliage, lit from behind
    MF_TRIPLANAR = 4,    // world-space triplanar rock material
};

inline uint32_t packNormal(Vec3 n) {
    auto c = [](float v) { return uint32_t(int32_t(std::lround(std::clamp(v, -1.0f, 1.0f) * 511.0f)) & 0x3ff); };
    return c(n.x) | (c(n.y) << 10) | (c(n.z) << 20);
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
    /** Bounding sphere (centre, radius). */
    void bounds(Vec3& center, float& radius) const;
    void computeNormals();
};

/** Location of a mesh inside the shared pool. */
struct MeshHandle {
    uint32_t firstIndex = 0, indexCount = 0;
    int32_t baseVertex = 0;
    Vec3 center;
    float radius = 1;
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
    /** Uploads everything added so far (call once after loading). */
    void upload();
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
    Buffer vbo_, ibo_, skinVbo_;
    gl::GLuint vao_ = 0;
};

/** Configures attributes 0..4 of a VAO for MeshVertex on binding 0. */
void setupMeshVertexFormat(gl::GLuint vao);

}  // namespace mm

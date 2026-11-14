#pragma once
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

/** 36-byte vertex shared by all voxel/world geometry. */
struct Vertex3D {
    float px, py, pz;
    float u, v, layer;      // texture-array coordinates
    int8_t nx, ny, nz, _n;  // normalized normal
    uint8_t r, g, b, a;     // tint
    uint8_t ao, frames, flags, _m;
};
static_assert(sizeof(Vertex3D) == 36);

enum VertexFlags : uint8_t {
    VF_EMISSIVE = 1,  // self-lit (strength in colour alpha)
    VF_CUTOUT = 2,    // alpha-tested
    VF_WIND = 4,      // sways (top vertices only)
    VF_LIQUID = 8,    // waves + shimmer
    VF_CUTAWAY = 16,  // may be dithered away when it hides the player (tree crowns)
};

struct QuadStyle {
    float layer = 0;
    uint32_t color = 0xffffffff;  // packed RGBA (alpha = emissive strength / 4 for emissive quads)
    uint8_t flags = 0;
    uint8_t frames = 1;
};

/** CPU-side triangle mesh builder (indexed quads). */
class MeshBuilder {
public:
    std::vector<Vertex3D> vertices;
    std::vector<uint32_t> indices;

    void clear() {
        vertices.clear();
        indices.clear();
    }
    bool empty() const { return indices.empty(); }

    /** Corners counter-clockwise as seen from the side `n` points to. uv per corner, ao 0..1. */
    void quad(const Vec3 p[4], const float uv[4][2], Vec3 n, const QuadStyle& s, const float ao[4] = nullptr, const float windW[4] = nullptr);
    /** Axis-aligned box with all six faces (tops/sides/bottom may use different layers). */
    void box(Vec3 lo, Vec3 hi, const QuadStyle& top, const QuadStyle& side, const QuadStyle& bottom);
    void box(Vec3 lo, Vec3 hi, const QuadStyle& s) { box(lo, hi, s, s, s); }
    /** One face of a box: dir 0=+X 1=-X 2=+Y 3=-Y 4=+Z 5=-Z; uv maps the full texture per face. */
    void boxFace(Vec3 lo, Vec3 hi, int dir, const QuadStyle& s, const float ao[4] = nullptr);
    /** Two crossed, double-sided vertical quads centred at `base` (plants, crystals). */
    void cross(Vec3 base, float halfWidth, float height, const QuadStyle& s);
};

}  // namespace mm

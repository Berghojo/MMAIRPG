#pragma once
#include <array>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/gaslight_math.hpp"
#include "engine/world/mesh_collision.hpp"

namespace mm {

constexpr int BOUNCE_LAYERS = 6;
constexpr int BOUNCE_SUNS = 10;
constexpr float BOUNCE_HEIGHT = 40.0f;

/** Height of a probe layer above the ground: dense near the street, sparse at the roofs (mirrored in glsl::BOUNCE). */
constexpr float bounceLayerHeight(int layer) {
    const float t = (float(layer) + 0.5f) / float(BOUNCE_LAYERS);
    return BOUNCE_HEIGHT * t * t;
}

/** One column of light probes. A Vec4 is a first-order light field: (x, y, z) towards the light, w the mean. */
struct BounceColumn {
    float ground = 0.0f;
    std::array<Vec4, BOUNCE_LAYERS> sky;
    std::array<Vec4, BOUNCE_LAYERS> lamps;
    std::array<Vec4, size_t(BOUNCE_LAYERS) * size_t(BOUNCE_SUNS)> suns;
};

/** Lamps sorted into square cells, so that a hit point only looks at those that can reach it. */
class LampGrid {
public:
    explicit LampGrid(std::vector<PointLight> lamps = {});
    /** Light arriving at a surface, without shadows. */
    Vec3 arriving(Vec3 at, Vec3 normal) const;

private:
    int cellOf(float x, float z) const;

    std::vector<PointLight> lamps_;
    std::vector<uint32_t> starts_;
    std::vector<uint32_t> members_;
    float x0_ = 0, z0_ = 0;
    int cols_ = 0, rows_ = 0;
};

/** `suns` holds the light directions of the day slices; a slice with the sun below the horizon stays dark. */
BounceColumn bakeBounceColumn(const MeshCollisionBvh& world, const LampGrid& lamps, const std::array<Vec3, BOUNCE_SUNS>& suns, float x, float z,
                              float fallbackGround);

}  // namespace mm

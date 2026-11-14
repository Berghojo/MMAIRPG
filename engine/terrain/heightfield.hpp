#pragma once
#include <cstdint>
#include <string>

#include "engine/core/vecmath.hpp"

namespace mm {

/**
 * The world's height function, evaluated identically on the CPU (physics, placement) and the
 * GPU (terrain vertices, grass). Eroded fBm built from value noise with analytic derivatives:
 * accumulated slopes damp finer octaves, which produces ridges, gullies and smooth valleys.
 * Pure function of (seed, x, z) - nothing is stored, the world is endless.
 */
struct Heightfield {
    static constexpr int OCTAVES = 9;
    static constexpr float SEA_LEVEL = 0.0f;

    uint32_t seed = 1337;

    float height(float x, float z, int octaves = OCTAVES) const;
    /** Central-difference normal. */
    Vec3 normal(float x, float z, float eps = 0.5f, int octaves = OCTAVES) const;
    Vec2 seedOffset() const;
    /** Forest density in [0,1] (shared by tree placement and the forest-floor material). */
    float forest(float x, float z) const;

    /** GLSL implementation (expects `uniform vec2 u_seedOffset;` to be declared by the includer). */
    static const std::string& glsl();
};

}  // namespace mm

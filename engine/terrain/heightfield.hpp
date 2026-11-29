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

    /**
     * Flat building ground (the steam city district): inside the rectangle the height is `height`,
     * within `blend` metres outside it the natural terrain fades back in (smoothstep on the distance to
     * the rectangle). blend <= 0 disables it. The GPU reads the same values from the Plateau uniform
     * block (binding PLATEAU_UBO, filled by the renderer from this struct every frame).
     */
    struct Plateau {
        float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
        float height = 0, blend = 0;
        float tierStep = 0.0f;
        float tierSpan = 90.0f;
        float crossAmp = 0.0f;
        float mode = 0.0f;
        float dirX = 0.0f, dirZ = 1.0f;
        float focusX = 0.0f, focusZ = 0.0f;
    } plateau;
    struct Basin {
        float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
        float depth = -5.5f, blend = 0.0f;
    } basin;
    static constexpr int PLATEAU_UBO = 5;

    static float evalPlateau(const Plateau& pl, float x, float z);
    float plateauElevation(float x, float z) const;
    float height(float x, float z, int octaves = OCTAVES) const;
    /** Height without the plateau (site selection). */
    float naturalHeight(float x, float z, int octaves = OCTAVES) const;
    /** 1 inside the plateau, fading to 0 at `blend` metres outside it; 0 without a plateau. */
    float plateauMask(float x, float z) const;
    float basinMask(float x, float z) const;
    /** Central-difference normal. */
    Vec3 normal(float x, float z, float eps = 0.5f, int octaves = OCTAVES) const;
    Vec2 seedOffset() const;
    /** Forest density in [0,1] (shared by tree placement and the forest-floor material). */
    float forest(float x, float z) const;

    /** GLSL implementation (expects `u_seedOffset` from the Frame block; declares the Plateau block). */
    static const std::string& glsl();
};

}  // namespace mm

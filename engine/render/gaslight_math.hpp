#pragma once
// GPU-free half of the gaslight renderer (clustered point lights, steam particles). The compute and
// fragment shaders in shaders_gaslight.hpp / glsl.hpp mirror these functions by hand: keep them in
// sync (same formulas, same integer hash), the tests in test_engine.cpp check the C++ side.
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

/** A point light (gas lamp, brazier, furnace). Linear HDR colour = radiance at 1 m. */
struct PointLight {
    Vec3 pos;
    float radius = 8;  // influence ends here (windowed falloff reaches exactly 0)
    Vec3 colour{3.0f, 1.9f, 0.8f};
    float flicker = 0.3f;  // 0 steady .. 1 strongly guttering gas flame
};

/** A steam vent: particles rise along `dir` with `rate` particles/s, starting `size` metres wide. */
struct SteamEmitter {
    Vec3 pos;
    Vec3 dir{0, 1, 0};
    float rate = 12;
    float size = 0.4f;
};

/**
 * Froxel grid of the clustered lighting: nx * ny screen tiles, nz slices distributed logarithmically
 * in view depth between `near` and `far` (reverse-Z infinite projection: view depth = zNear / depth).
 * Slice 0 starts at the camera, slice k >= 1 at near * (far / near)^(k / nz).
 */
struct ClusterGrid {
    int nx = 16, ny = 9, nz = 24;
    float near = 0.5f, far = 200.0f;

    int count() const { return nx * ny * nz; }
    /** Continuous slice coordinate of a view depth (0 at the camera, nz at `far`). */
    float sliceCoord(float viewDepth) const;
    /** Slice of a view depth; -1 beyond `far` (no point lights there). */
    int slice(float viewDepth) const;
    /** View depth where slice k starts (k = nz: far). */
    float sliceStart(int k) const;
    int index(int x, int y, int z) const { return (z * ny + y) * nx + x; }
    /** View-space AABB (camera looks down -Z) of a cluster; p00, p11 = projection scale x, y. */
    void aabb(int x, int y, int z, float p00, float p11, Vec3& lo, Vec3& hi) const;
};

/** View depth of a reverse-Z infinite-far depth buffer value (1 = near plane, 0 = infinity). */
inline float viewDepthFromReverseZ(float depth, float zNear) { return zNear / (depth > 1e-7f ? depth : 1e-7f); }

/** Sphere vs axis-aligned box (squared distance from the centre to the box). */
bool sphereIntersectsAabb(Vec3 c, float r, Vec3 lo, Vec3 hi);

/** Windowed inverse-square falloff: (1 - (d/r)^4)^2 / (d^2 + LIGHT_SOFT2), exactly 0 from d >= r. */
constexpr float LIGHT_SOFT2 = 0.1f;
float lightAttenuation(float dist, float radius);

/**
 * Per-cluster light list (SSBO 7, mirrored by GAS_CLUSTER_CS and gasLightIndex in glsl.hpp): `stride`
 * uints per cluster, the first holds the count, then 16-bit light indices packed two per uint (low half
 * first; an odd count leaves the high half of the last uint unused).
 */
constexpr int CLUSTER_LIST_MAX_INDEX = 65535;
inline int clusterStride(int lightsPerCluster) {
    const int n = lightsPerCluster < 2 ? 2 : lightsPerCluster > 510 ? 510 : lightsPerCluster;
    return 1 + (n + 1) / 2;
}
inline int clusterMaxLights(int stride) { return (stride - 1) * 2; }
/** Writes one cluster's list (truncated to clusterMaxLights); returns the stored count. */
int packClusterList(const std::vector<uint32_t>& indices, uint32_t* list, int stride);
/** Light index `i` of a packed cluster list. */
inline uint32_t clusterListIndex(const uint32_t* list, int i) { return (list[1 + i / 2] >> ((i & 1) * 16)) & 0xFFFFu; }

/** One steam particle as spawned: start position, velocity, lifetime and start size. */
struct SteamSpawn {
    Vec3 pos, vel;
    float life = 1, size = 0.1f;
};
/** PCG-style integer hash shared with the GLSL (gasHash). */
uint32_t gasHash(uint32_t x);
/** Spawn of pool slot `slot` in its `cycle`-th life: a pure function, identical on the GPU. */
SteamSpawn steamSpawn(const SteamEmitter& e, uint32_t slot, uint32_t cycle);
/** Mean lifetime of a steam particle (seconds); steamSpawn varies it by +-30 %. */
constexpr float STEAM_LIFE = 3.2f;
/** Pool slots per emitter (~ rate * lifetime, scaled down to fit `pool`); sum <= pool. */
std::vector<int> steamSlots(const std::vector<SteamEmitter>& emitters, int pool);

}  // namespace mm

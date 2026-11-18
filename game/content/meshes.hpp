#pragma once
#include <cstdint>

#include "engine/render/mesh.hpp"

namespace game {

// ---- vegetation (layer ids refer to the vegetation material array)
mm::MeshData makeSpruce(int lod, uint32_t seed);
mm::MeshData makeBirch(int lod, uint32_t seed);
mm::MeshData makeRock(int lod, uint32_t seed);

// ---- primitives for characters and props (local space, y up)
/** Tapered capsule from (0,0,0) down to (0,-length,0). */
mm::MeshData makeLimb(float r0, float r1, float length, int segments = 12);
/** Superellipsoid: exponent 1 = ellipsoid, < 1 = rounded box. */
mm::MeshData makeBlob(mm::Vec3 radii, float exponent, int segments = 16);
/** Longsword along +Z from the hand (0,0,0): grip, guard, pommel are separate meshes. */
mm::MeshData makeBlade(float length, float width);
/** Cross-section of a flat single-edged blade at hand-frame z: the spine at height spineY, the edge at edgeY,
 * spine half thickness `thick` (the flats bevel down to a sharp edge). */
struct BladeStation {
    float z, spineY, edgeY, thick;
};
/** Flat single-edged blade through the stations (>= 2, z increasing, blade plane = yz): spine, two flats and two
 * edge bevels with crisp (per-face) normals, capped at both ends. Curving the stations' y gives sabres and cleavers. */
mm::MeshData makeBladeProfile(const std::vector<BladeStation>& stations);
mm::MeshData makeCylinder(float radius, float height, int segments = 12);
/** Unit box: x, z in [-0.5, 0.5], y in [0, 1] (scaled per instance for ruin blocks, slabs, steps). */
mm::MeshData makeBox();
/** Tapered square obelisk with a pyramid tip, unit footprint, height 1. */
mm::MeshData makeObelisk();

// ---- Undercity pump works (unit size, scaled per instance; see PropKind)
/** Inner surface of a barrel vault: span x in [-0.5, 0.5], rise y in [0, 1], length z in [-0.5, 0.5], facing down. */
mm::MeshData makeVault(int segments = 16);
/** Toothed flywheel facing +z: diameter 1 in x/y, thickness 1 in z (centred), hub and spokes. */
mm::MeshData makeGear(int teeth = 14);
/** Valve handwheel facing +z: rim diameter 1, four spokes, hub. */
mm::MeshData makeValveWheel();

}  // namespace game

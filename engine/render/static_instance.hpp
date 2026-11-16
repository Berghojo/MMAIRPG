#pragma once
// GL-free records of the static prop system (shared by game/content/buildings and engine/render/static_props).
#include "engine/render/mesh.hpp"

namespace mm {

/** One placed module: affine 3x4 (rows: x, y, z; column 3 = translation) + parameters. 64 bytes. */
struct StaticInstance {
    float m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    /** x = type index, y = variation seed [0,1), z = lit bit mask (emissive windows), w = layer override (-1 = mesh layer). */
    float params[4] = {0, 0, 0, -1};
};
static_assert(sizeof(StaticInstance) == 64);

/** Kit piece with up to three LODs (an empty LOD mesh = not drawn at that distance). */
struct StaticPropType {
    MeshHandle lod[3];
    float lodDistance[2] = {40, 120};  // switch to LOD1 / LOD2 beyond these camera distances
    float maxDistance = 1500;
    bool castsShadow = true;
};

}  // namespace mm

#pragma once
#include "engine/render/mesh.hpp"

namespace game {

/** Splits the edges of a skinned mesh whose surface bends away from them, following the vertex normals. The decision
 * depends only on the two ends of an edge, so meshes that share an edge stay closed. */
mm::MeshData roundedAlongNormals(const mm::MeshData& md);

}  // namespace game

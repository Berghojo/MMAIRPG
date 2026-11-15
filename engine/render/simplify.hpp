#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

/**
 * Quadric error mesh simplification (Garland-Heckbert edge collapses) of an indexed triangle mesh.
 * Collapses edges while the quadric error stays below `maxError` (metres, roughly the allowed
 * deviation from the original surface) and the mesh has more than `targetTriangles` triangles.
 * Rejects collapses that would flip a face or break manifold topology; vertices on open
 * boundaries stay in place. `pos` and `idx` are replaced by the compacted result; `origin` (optional)
 * receives the input vertex every output vertex grew from (to carry UVs, skin weights etc. along).
 */
void simplifyMesh(std::vector<Vec3>& pos, std::vector<uint32_t>& idx, float maxError, size_t targetTriangles = 0,
                  std::vector<uint32_t>* origin = nullptr);

}  // namespace mm

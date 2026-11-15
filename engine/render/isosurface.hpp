#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

/** Triangle mesh extracted from a signed distance field. */
struct IsoMesh {
    std::vector<Vec3> positions, normals;
    std::vector<uint32_t> indices;  // counter-clockwise seen from outside
};

/**
 * Surface nets polygonisation of the zero set of `sdf` (negative inside) inside [lo, hi].
 * One vertex per cell that straddles the surface (mean of its edge crossings, then projected onto
 * the surface along the gradient), one quad per crossing grid edge. Produces closed, well-shaped
 * meshes for shapes thicker than ~1.5 cells; thinner features break up. Normals are the normalised
 * SDF gradient, so smooth surfaces stay smooth regardless of the cell size.
 */
IsoMesh polygonize(const std::function<float(Vec3)>& sdf, Vec3 lo, Vec3 hi, float cell);

}  // namespace mm

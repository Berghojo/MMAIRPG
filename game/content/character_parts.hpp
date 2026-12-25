#pragma once
#include <cstddef>

#include "engine/render/mesh.hpp"

namespace game {

namespace sculpt {
class Sculptor;
}

mm::MeshData simplifyMakeHuman(const mm::MeshData& md, float maxError, size_t targetTriangles = 0);
void leaveFeetBare(const sculpt::Sculptor& S, mm::MeshData& boot);
void bareHandsAndFeet(const sculpt::Sculptor& S, mm::MeshData& skin);

}  // namespace game

#pragma once
#include <cstdint>

#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct HumanBody;

void beardShadow(const HumanBody& hb, FacialHair kind, int headBone, mm::MeshData& body);

}  // namespace game

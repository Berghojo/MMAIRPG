#pragma once
#include <cstdint>
#include <string>

#include "engine/world/mesh_collision.hpp"

namespace game {

enum class FloorKind : uint8_t { Unknown = mm::UNKNOWN_MATERIAL, Stone, Metal, Wood, Grass, Dirt, Water, Glass };

FloorKind floorKindOf(const std::string& materialName);

}  // namespace game

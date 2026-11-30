#pragma once
#include <cstdint>

#include "engine/terrain/heightfield.hpp"
#include "game/content/city.hpp"
#include "game/content/maps.hpp"

namespace game {

bool loadHandPlacedCity(MapId id, const mm::Heightfield& hf, uint32_t seed, mm::Vec2 near, bool openGates, CityPlan& out);
bool loadHandPlacedNature(MapId id, const mm::Heightfield& hf, uint32_t worldSeed, MapPlan& out);

}

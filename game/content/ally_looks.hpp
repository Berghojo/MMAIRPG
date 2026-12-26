#pragma once
#include <array>
#include <cstdint>

#include "game/content/ally_defs.hpp"
#include "game/content/npc_appearance.hpp"

namespace game {

/** Face, build and clothes of one defender: the unit fixes profession, race and sex, the seed the person. */
CivilianLook allyLook(const AllyUnit& unit, uint32_t seed);

/** Force colours of each worn layer (primary, accent, strap; sRGB); layers the unit does not name keep the garment's own. */
struct AllyDye {
    bool set = false;
    std::array<mm::Vec3, 3> colours{};
};
std::array<AllyDye, CIVIL_LAYERS> allyDyes(const AllyUnit& unit, const CivilianLook& look);

}  // namespace game

#pragma once
#include <string>
#include <vector>

#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/sim/district_world.hpp"

namespace game {

std::vector<int> damagedStructures(const EventDef& event, const DistrictDef& district, const DistrictStatus& status);
Consequence consequenceAt(const Consequence& consequence, const std::string& place);
std::string nameAt(std::string text, const std::string& place);

}

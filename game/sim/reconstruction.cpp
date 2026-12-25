#include "game/sim/reconstruction.hpp"

#include <algorithm>

namespace game {

namespace {
constexpr float WORTH_REPAIRING = 0.67f;

bool needsHands(const StructureStatus& s, DistrictPhase phase) {
    return phase == DistrictPhase::Reconstruction ? s.rebuilding : s.integrity < WORTH_REPAIRING;
}

template <typename Pairs>
Pairs renamed(Pairs pairs, const std::string& place) {
    for (auto& entry : pairs) entry.first = nameAt(entry.first, place);
    return pairs;
}
}

std::vector<int> damagedStructures(const EventDef& event, const DistrictDef& district, const DistrictStatus& status) {
    std::vector<int> out;
    for (size_t i = 0; i < district.structures.size() && i < status.structures.size(); ++i) {
        const bool wanted = std::find(event.ruins.begin(), event.ruins.end(), district.structures[i].kind) != event.ruins.end();
        if (wanted && needsHands(status.structures[i], status.phase)) out.push_back(int(i));
    }
    return out;
}

std::string nameAt(std::string text, const std::string& place) {
    if (const size_t mark = text.find(THIS_PLACE); mark != std::string::npos && !place.empty()) text.replace(mark, 1, place);
    return text;
}

Consequence consequenceAt(const Consequence& consequence, const std::string& place) {
    Consequence c = consequence;
    c.flags = renamed(c.flags, place);
    c.repair = renamed(c.repair, place);
    c.damage = renamed(c.damage, place);
    for (std::string& id : c.guard) id = nameAt(id, place);
    return c;
}

}

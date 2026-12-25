#pragma once
#include "game/sim/classes.hpp"
#include "game/sim/party.hpp"

namespace game {

constexpr float FORMATION_LANE_SPACING = 1.7f;
constexpr float FORMATION_ROW_DEPTH = 3.2f;
constexpr float FORMATION_TANK_BACK = 1.0f;
constexpr float FORMATION_BLADE_BACK = 1.4f;
constexpr float FORMATION_SUPPORT_BACK = 2.6f;

struct FormationSpot {
    float side = 0;
    float back = 0;
};

constexpr int formationLane(int slot) {
    const int index = slot % GROUP_SIZE;
    const int ring = (index + 1) / 2;
    return index % 2 == 1 ? ring : -ring;
}

inline float formationBack(ClassId cls) {
    if (cls == ClassId::Klinge || cls == ClassId::Ronin) return FORMATION_BLADE_BACK;
    return classDef(cls).role == PartyRole::Tank ? FORMATION_TANK_BACK : FORMATION_SUPPORT_BACK;
}

inline FormationSpot formationSpot(int slot, ClassId cls) {
    return {float(formationLane(slot)) * FORMATION_LANE_SPACING, formationBack(cls) + float(groupOf(slot)) * FORMATION_ROW_DEPTH};
}

}  // namespace game

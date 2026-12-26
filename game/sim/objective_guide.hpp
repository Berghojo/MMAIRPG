#pragma once
#include <optional>
#include <string>

#include "engine/core/vecmath.hpp"

namespace game {

struct Actor;
struct WorldEvent;
class WorldSim;

struct ObjectiveGuide {
    std::string instruction;
    std::string target;
    mm::Vec2 at;
    float ring = 0;
    bool urgent = false;
    bool unlabelled = false;
};

ObjectiveGuide guideThroughEvent(const WorldSim& sim, const WorldEvent& event, const Actor& hero);
ObjectiveGuide guideThroughTitanFight(const WorldSim& sim, const Actor& hero);
bool titanPartAttackable(const WorldSim& sim, size_t part);
std::optional<mm::Vec3> attackableTitanFoot(const WorldSim& sim, mm::Vec2 from);

}

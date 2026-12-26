#pragma once
#include <string>
#include <vector>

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
    std::vector<mm::Vec3> strikes;
};

ObjectiveGuide guideThroughEvent(const WorldSim& sim, const WorldEvent& event, const Actor& hero);
ObjectiveGuide guideThroughTitanFight(const WorldSim& sim, const Actor& hero);

}

#pragma once
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

struct Actor;
class WorldSim;

struct GroundMark {
    enum Kind { Shade, Target };
    Kind kind = Shade;
    mm::Vec3 at;
    float radius = 1;
    float strength = 1;
};

GroundMark hoverShade(mm::Vec3 ground, float bodyScale, float height);
void appendFlightShades(const WorldSim& sim, std::vector<GroundMark>& marks);
void appendTargetRings(const WorldSim& sim, const Actor* focus, std::vector<GroundMark>& marks);

}

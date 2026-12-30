#pragma once
#include <vector>

#include "engine/core/vecmath.hpp"

namespace game {

struct Actor;
class WorldSim;

struct GroundMark {
    enum Kind { Shade, Target, Boundary, Own };
    Kind kind = Shade;
    mm::Vec3 at;
    float radius = 1;
    float strength = 1;
};

GroundMark hoverShade(mm::Vec3 ground, float bodyScale, float height);
void appendFlightShades(const WorldSim& sim, std::vector<GroundMark>& marks);
void appendBossBoundaries(const WorldSim& sim, std::vector<GroundMark>& marks);
/** How close the hero is to leaving the ground a fighting boss defends: 0 inside, 1 on the edge. */
float boundaryStrain(const WorldSim& sim);
int foesAround(const WorldSim& sim, float metres);
/** While foes are near, a thin ring on the floor tells the player's hero apart from everybody else. */
void appendOwnRing(const WorldSim& sim, std::vector<GroundMark>& marks);
void appendTargetRings(const WorldSim& sim, const Actor* focus, std::vector<GroundMark>& marks);

}

#pragma once
#include <string>
#include <vector>

#include "engine/gfx3d/renderer3d.hpp"
#include "game/content/art.hpp"

namespace game {

/** Pose of a voxel character for one frame. */
struct Pose {
    double x, y, z;       // feet position (world)
    float facing = 0;     // radians, 0 = +Z
    float walkPhase = 0;  // advances while moving
    float move = 0;       // 0 idle .. 1 walking
    float lunge = 0;      // attack thrust 0..1
    float time = 0;
    bool flash = false;   // hit flash
    bool torch = false;   // carries a burning torch (night)
};

/** Builds procedural voxel models out of boxes (no meshes or files). */
void addHumanoid(std::vector<mm::BoxInstance>& out, const Palette& pal, const Pose& pose);
void addSlime(std::vector<mm::BoxInstance>& out, uint32_t color, const Pose& pose);
void addBat(std::vector<mm::BoxInstance>& out, const Pose& pose);
/** Glowing outline around a tile (the facing-tile cursor). */
void addTileCursor(std::vector<mm::BoxInstance>& out, int tx, int tz, double y, float pulse);

}  // namespace game

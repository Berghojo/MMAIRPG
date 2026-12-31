#pragma once
#include <array>

#include "engine/core/vecmath.hpp"
#include "game/sim/move_forms.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {

/** Where a dodge goes, as a unit vector x to the left (as the rig has it), y ahead. */
mm::Vec2 wayInTheRig(mm::Vec2 dodgeDir);
/** The figure a hero draws while dodging; `dodgeDir` is x to the right, y ahead. Empty for the plain dash. */
SkillPose dodgePose(DodgeMove move, mm::Vec2 dodgeDir, float sec, float burst, float length);

struct FlightPosture {
    float armFwd = 0, armOut = 1.05f, elbow = 0.25f;
    float chestPitch = -0.12f, chestYaw = 0;
    float bodyPitch = 0, bodyRoll = 0, bodyTurn = 0;
    std::array<float, 2> hip{}, knee{};
};
/** How a hero hangs in the air: `speedK` 0 standing to 1 at full speed, `airtime` seconds since the flight began. */
FlightPosture flightPosture(FlightMove move, float speedK, float airtime);

}  // namespace game

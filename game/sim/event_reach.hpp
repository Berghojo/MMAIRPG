#pragma once
#include "game/content/event_defs.hpp"

namespace game {

inline constexpr float ANNOUNCE_RANGE = 400.0f;
inline constexpr float ESCORT_REACH = 13.0f, HOLD_RADIUS = 13.0f, JUMP_RANGE = 10.0f, WORK_REACH = 9.0f;
/** Raiders inside the circle slow the work down, they never stop it: heroes are meant to fight in there. */
inline constexpr float CONTESTED_PACE = 0.5f;
inline constexpr float HAND_REACH = 3.2f, HAND_PAUSE = 0.9f, HAND_WORK_SECONDS = 1.5f, HAND_MENDS = 4.0f;
inline constexpr float DROP_OFF_REACH = 4.5f;

inline float workReach(const EventStage& stage) { return stage.reach > 0 ? stage.reach : WORK_REACH; }

}

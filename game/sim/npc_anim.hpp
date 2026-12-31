#pragma once
// Procedural body language of townsfolk (no GPU): relaxed walk/run with arm swing, idle breathing,
// the shared idle layer (breathing, weight shifts, glances, idle variants per NPC seed), species styles,
// sitting, vendor gestures, carrying, cowering, the lamplighter's raised pole, waving, lying down,
// and a head that turns towards whoever the NPC looks at. Same rig as HumanoidAnimator.
#include "engine/anim/skeleton.hpp"
#include "game/sim/character.hpp"
#include "game/sim/npc.hpp"

namespace game {

/** Distance covered per half stride cycle at `speed` m/s. The sim advances walkPhase with it and the
 * animator plants the feet with the same value, so feet do not slide. */
inline float npcStepLength(float speed) { return 0.6f + 0.14f * std::min(speed, 5.0f); }

/** The hammer of a repair comes down once per beat, at this share of it. */
constexpr float HAMMER_BEAT = 0.72f, HAMMER_LANDS = 0.62f;
inline int hammerBlows(float postureTime) { return int(postureTime / HAMMER_BEAT + 1.0f - HAMMER_LANDS); }

struct NpcPoseInput {
    mm::Vec3 pos;
    float yaw = 0, speed = 0, walkPhase = 0, headYaw = 0, time = 0, scale = 1;
    NpcPosture posture = NpcPosture::Stand;
    float postureTime = 0;
    uint32_t seed = 0;
    Species species = Species::Human;  // movement style (hunched ratfolk, stiff automatons)
    bool feminine = false;             // women stand and walk with clips of their own
    /** Foot IK onto the ground (near NPCs only; far ones assume flat ground under the root). */
    const Ground* ground = nullptr;
};

void evaluateNpcPose(const NpcPoseInput& in, mm::Pose& out, mm::Mat4& root);

}  // namespace game

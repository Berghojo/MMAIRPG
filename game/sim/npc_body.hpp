#pragma once
#include "engine/anim/skeleton.hpp"
#include "game/sim/clip_anim.hpp"
#include "game/sim/npc_anim.hpp"

namespace game {

/** How a civilian holds the arms while standing about. */
enum class CivilStance : uint8_t { Relaxed, HandOnHip, HandsOnHips, ArmsCrossed, HandsClasped, HandsBehindBack, HandAtChin, ThumbInBelt, Telling, Count };

struct StanceChange {
    CivilStance from = CivilStance::Relaxed, to = CivilStance::Relaxed;
    float share = 1;
};
/** The stance of a person at a moment: a pure function, everybody changes at times of their own. */
StanceChange civilStanceAt(uint32_t seed, Species species, float time);

struct TownBody {
    bool active = false;
    const mm::Pose* pose = nullptr;
    ClipFeet feet{};
};
/** Standing, walking and running as keyed by hand, mixed by speed; valid until the next call on this thread. */
TownBody townBodyOf(const NpcPoseInput& in, float moveShare, float runShare);

/** Lays the keyed body under the posture and brings the arms into the stance. */
void layTownBody(const NpcPoseInput& in, const TownBody& body, float moveShare, mm::Pose& pose);

}

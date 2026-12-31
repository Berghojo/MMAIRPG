#pragma once
#include <cstdint>
#include <string>

#include "game/sim/skill_anim.hpp"

namespace game {

/** The figure a basic attack draws with the whole body. Shapes, not weapons: any class may use any of them. */
enum class AttackMove : uint8_t {
    None,
    CutAcross, CutBack, CutRising, CutFalling, Cleave, SpinCut, LeapCleave, Thrust, LowSweep, DrawCut,
    LeftCut, LeftRising, TwinFall, TwinOpen, TwinSpin, TwinStab,
    ShieldBash, ShieldUpper, ShieldSlam,
    StaffSweep, StaffThrust, StaffSlam, StaffTwirl, StaffLift,
    Shot, ShotKneeling, ShotSlide, ShotTurn, ShotBraced, Vent,
    Count
};
const char* attackMoveName(AttackMove move);
bool parseAttackMove(const std::string& name, AttackMove& out);

/** Moments of a swing in seconds: the wind-up is full, the blow lands, the weapon has swung out, all is over. */
struct SwingBeats {
    float wind = 0.2f, hit = 0.26f, follow = 0.36f, end = 0.6f;
};

/** Pose `sec` seconds into the move: a wind-up that is held for a blink, a strike of a few frames that shoots past its mark, a weight that settles. */
SkillPose attackPose(AttackMove move, float sec, const SwingBeats& beats);

/** Exaggeration of a few frames: the body gathers before the blow, is drawn long through it and compressed as it lands. */
struct SwingStretch {
    float limb = 0;    // 0..1 how far the striking arm and its weapon are drawn out
    float body = 0;    // -1..1 squashed .. stretched along the height of the body
};
SwingStretch swingStretch(AttackMove move, float sec, const SwingBeats& beats);

bool strikesWithLeft(AttackMove move);
bool strikesWithBoth(AttackMove move);
bool shootsWith(AttackMove move);
bool leadsWithShield(AttackMove move);

}  // namespace game

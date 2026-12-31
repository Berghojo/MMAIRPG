#include "game/sim/npc_body.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/sim/anim_layers.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SHORTEST_STANCE = 9.0f, STANCE_SPREAD = 9.0f, CHANGE_SECONDS = 1.1f, HAND_LAG = 0.18f;
constexpr float LEAST_SWING = 0.7f, SWING_SPREAD = 0.4f, SLOW_WALK = 0.7f, BRISK_WALK = 1.5f, SLOW_SWING = 0.7f;
constexpr float LEAST_TEMPO = 0.85f, TEMPO_SPREAD = 0.3f, CLOCK_SPREAD = 600.0f;
constexpr float POSTURE_LEAN = 0.06f, SHOULDER_SLOPE = 0.07f, ARMS_CLOSER = 0.13f, FEET_CLOSER = 0.78f;

float share01(uint32_t seed, uint32_t salt) { return float(hashToFloat(hashU32(seed ^ salt * 0x9e3779b9u))); }

struct Layering {
    float torso = 0;
    std::array<float, 2> arm{0, 0};
};

Layering layeringOf(NpcPosture posture) {
    switch (posture) {
        case NpcPosture::Stand: return {0.8f, {0.9f, 0.9f}};
        case NpcPosture::Look: return {0.6f, {0.8f, 0.0f}};
        case NpcPosture::Wave: return {0.5f, {0.8f, 0.0f}};
        case NpcPosture::Carry: return {0.55f, {0, 0}};
        case NpcPosture::Vend:
        case NpcPosture::LampPole: return {0.4f, {0, 0}};
        default: return {};
    }
}

struct HandSpot {
    Vec3 wrist, fingers, palm;
};
struct Stance {
    HandSpot hand;
    bool held = false;
};

constexpr HandSpot ON_HIP{{0.25f, -0.21f, 0.02f}, {-0.30f, -0.45f, 0.84f}, {-1, 0, -0.3f}};
constexpr HandSpot BEHIND_BACK{{0.05f, -0.25f, -0.20f}, {-0.80f, -0.60f, 0}, {0, 0, -1}};
constexpr HandSpot CLASPED{{0.085f, -0.27f, 0.23f}, {-0.70f, -0.70f, 0.1f}, {0, 0, -1}};
constexpr HandSpot IN_BELT{{0.19f, -0.27f, 0.13f}, {-0.35f, -0.92f, 0.1f}, {-0.6f, 0, -0.8f}};
constexpr HandSpot CROSSED_INNER{{0.0f, 0.0f, 0.23f}, {-0.80f, 0.35f, -0.45f}, {0, 0, -1}};
constexpr HandSpot CROSSED_OUTER{{0.0f, -0.04f, 0.28f}, {-0.80f, 0.40f, -0.45f}, {0, 0, -1}};
constexpr HandSpot UNDER_ELBOW{{-0.05f, -0.09f, 0.21f}, {-1, 0, 0}, {0, 0.5f, -0.8f}};
constexpr HandSpot AT_CHIN{{0.045f, 0.165f, 0.19f}, {-0.25f, 0.90f, -0.25f}, {-0.3f, 0, -1}};
constexpr HandSpot IN_THE_AIR{{0.22f, -0.10f, 0.28f}, {-0.10f, 0.25f, 0.95f}, {-0.55f, 0.75f, 0}};

HandSpot telling(float time, uint32_t seed) {
    HandSpot spot = IN_THE_AIR;
    const float t = time + 40.0f * share01(seed, 17), eager = 0.5f + 0.5f * std::sin(t * 0.7f);
    spot.wrist = spot.wrist + Vec3{0.05f * std::sin(t * 1.9f), 0.045f * eager * std::sin(t * 4.3f) + 0.03f * std::sin(t * 1.3f), 0.03f * std::sin(t * 2.3f + 1.0f)};
    spot.fingers = spot.fingers + Vec3{0.25f * std::sin(t * 1.9f + 0.6f), 0.30f * eager * std::sin(t * 4.3f - 0.8f), 0};
    return spot;
}

/** Hands are described for the left side, `leading` is the side that does the more visible part. */
Stance stanceOf(CivilStance stance, bool leading, float time, uint32_t seed) {
    switch (stance) {
        case CivilStance::HandOnHip: return {ON_HIP, leading};
        case CivilStance::HandsOnHips: return {ON_HIP, true};
        case CivilStance::ArmsCrossed: return {leading ? CROSSED_OUTER : CROSSED_INNER, true};
        case CivilStance::HandsClasped: return {CLASPED, true};
        case CivilStance::HandsBehindBack: return {BEHIND_BACK, true};
        case CivilStance::HandAtChin: return {leading ? AT_CHIN : UNDER_ELBOW, true};
        case CivilStance::ThumbInBelt: return {IN_BELT, leading};
        case CivilStance::Telling: return {telling(time, seed), leading};
        case CivilStance::Relaxed:
        case CivilStance::Count: break;
    }
    return {};
}

Vec3 mirroredFor(size_t side, Vec3 v) { return side == 0 ? v : Vec3{-v.x, v.y, v.z}; }

Quat shortestTurn(Vec3 from, Vec3 to) {
    const Vec3 axis = cross(from, to);
    const float sine = length(axis);
    return sine < 1e-5f ? Quat{} : Quat::axisAngle(axis * (1.0f / sine), std::atan2(sine, dot(from, to)));
}

/** A hanging hand points its fingers down and its thumb ahead. */
Quat handTurned(size_t side, const HandSpot& spot) {
    const Vec3 fingers = normalize(mirroredFor(side, spot.fingers)), palm = mirroredFor(side, spot.palm);
    const Vec3 thumb = normalize(cross(palm, fingers)) * (side == 0 ? 1.0f : -1.0f);
    const Quat pointed = shortestTurn({0, -1, 0}, fingers);
    const Vec3 ahead = pointed.rotate({0, 0, 1});
    return Quat::axisAngle(fingers, std::atan2(dot(cross(ahead, thumb), fingers), dot(ahead, thumb))) * pointed;
}

ArmPose armIn(const Stance& stance, size_t side, const Quat& collarbone, const ArmPose& hanging) {
    if (!stance.held) return hanging;
    return reachWithArm(side, collarbone, mirroredFor(side, stance.hand.wrist), handTurned(side, stance.hand));
}

ArmPose between(const ArmPose& a, const ArmPose& b, float share) { return {Quat::slerp(a.upper, b.upper, share), Quat::slerp(a.fore, b.fore, share), Quat::slerp(a.hand, b.hand, share)}; }

void takeStance(const NpcPoseInput& in, float weight, Pose& pose) {
    const StanceChange change = civilStanceAt(in.seed, in.species, in.time);
    if (weight <= 0.001f || (change.from == CivilStance::Relaxed && change.to == CivilStance::Relaxed)) return;
    const HumanoidRig& r = humanoidRig();
    const size_t leader = share01(in.seed, 5) < 0.7f ? 1 : 0;
    for (size_t side = 0; side < 2; ++side) {
        const bool leading = side == leader;
        const float late = leading ? 0.0f : HAND_LAG;
        const float share = smoothRange(late, 1.0f, change.share);
        Quat &upper = pose.rotation[size_t(r.upperArm[side])], &fore = pose.rotation[size_t(r.foreArm[side])], &hand = pose.rotation[size_t(r.hand[side])];
        const ArmPose hanging{upper, fore, hand};
        const Quat& collarbone = pose.rotation[size_t(r.shoulder[side])];
        const ArmPose before = armIn(stanceOf(change.from, leading, in.time, in.seed), side, collarbone, hanging);
        const ArmPose after = armIn(stanceOf(change.to, leading, in.time, in.seed), side, collarbone, hanging);
        const ArmPose now = between(hanging, between(before, after, share), weight);
        upper = now.upper, fore = now.fore, hand = now.hand;
    }
}

struct BodyScratch {
    Pose body, sample;
    BodyScratch() : body(humanoidRig().skel.size()), sample(body.rotation.size()) {}
};

void mixInto(Pose& pose, const Pose& other, float share) {
    for (size_t i = 0; i < pose.rotation.size(); ++i) pose.rotation[i] = Quat::slerp(pose.rotation[i], other.rotation[i], share);
    pose.rootOffset = pose.rootOffset + (other.rootOffset - pose.rootOffset) * share;
}

void sampleGait(const LocoClip& gait, float walkPhase, Pose& out) { sampleClip(*gait.clip, clipTime(*gait.clip, (walkPhase + gait.plantPhase) * gait.clip->duration()), out); }

/** Slow walkers and calm people swing their arms less: part of the way back to how they hang at rest. */
float swingOf(const NpcPoseInput& in) {
    const float own = LEAST_SWING + SWING_SPREAD * share01(in.seed, 3);
    return own * (SLOW_SWING + (1.0f - SLOW_SWING) * smoothRange(SLOW_WALK, BRISK_WALK, in.speed)) * std::min(1.0f, speciesStyle(in.species).armSwing);
}
}

StanceChange civilStanceAt(uint32_t seed, Species species, float time) {
    constexpr CivilStance HABITS[] = {CivilStance::Relaxed,     CivilStance::HandOnHip,       CivilStance::Relaxed,    CivilStance::ArmsCrossed, CivilStance::Telling,     CivilStance::HandsClasped,
                                      CivilStance::Relaxed,     CivilStance::HandsBehindBack, CivilStance::HandAtChin, CivilStance::ThumbInBelt, CivilStance::HandsOnHips, CivilStance::Telling};
    constexpr CivilStance MACHINE_HABITS[] = {CivilStance::Relaxed, CivilStance::HandsBehindBack, CivilStance::Relaxed, CivilStance::HandsClasped};
    const float period = SHORTEST_STANCE + STANCE_SPREAD * share01(seed, 11);
    const float clock = std::max(0.0f, time) / period + 50.0f * share01(seed, 12);
    const auto stanceOfTurn = [&](int turn) {
        const uint32_t draw = hash2(seed, uint32_t(turn), 913);
        return species == Species::Automaton ? MACHINE_HABITS[draw % std::size(MACHINE_HABITS)] : HABITS[draw % std::size(HABITS)];
    };
    const int turn = int(std::floor(clock));
    return {stanceOfTurn(turn - 1), stanceOfTurn(turn), smoothRange(0.0f, CHANGE_SECONDS, (clock - float(turn)) * period)};
}

TownBody townBodyOf(const NpcPoseInput& in, float moveShare, float runShare) {
    const HumanoidClips& clips = humanoidClips(in.feminine);
    if (!clipAnimationEnabled() || !clips.hasLocomotion()) return {};
    const Layering layers = layeringOf(in.posture);
    if (layers.torso <= 0) return {};
    thread_local BodyScratch scratch;
    const LocoClip& idle = clips.loco[size_t(LocoGait::Idle)];
    const float tempo = LEAST_TEMPO + TEMPO_SPREAD * share01(in.seed, 1), clock = in.time * tempo + CLOCK_SPREAD * share01(in.seed, 2);
    sampleClip(*idle.clip, clipTime(*idle.clip, clock), scratch.body);
    if (share01(in.seed, 4) < 0.5f) mirrorPose(scratch.body);
    TownBody out;
    out.active = true;
    out.pose = &scratch.body;
    out.feet = clipFeetOf(scratch.body);
    for (ClipFoot& foot : out.feet) foot.x *= FEET_CLOSER;
    const HumanoidRig& r = humanoidRig();
    std::array<Quat, 8> hanging;
    const std::array<int, 8> arms{r.shoulder[0], r.shoulder[1], r.upperArm[0], r.upperArm[1], r.foreArm[0], r.foreArm[1], r.hand[0], r.hand[1]};
    for (size_t side = 0; side < 2; ++side) {
        Quat& upper = scratch.body.rotation[size_t(r.upperArm[side])];
        upper = Quat::axisAngle({0, 0, 1}, side == 0 ? -ARMS_CLOSER : ARMS_CLOSER) * upper;
    }
    if (moveShare <= 0) return out;
    for (size_t i = 0; i < arms.size(); ++i) hanging[i] = scratch.body.rotation[size_t(arms[i])];
    sampleGait(clips.loco[size_t(LocoGait::Walk)], in.walkPhase, scratch.sample);
    mixInto(scratch.body, scratch.sample, moveShare);
    if (runShare > 0) {
        sampleGait(clips.loco[size_t(LocoGait::Run)], in.walkPhase, scratch.sample);
        mixInto(scratch.body, scratch.sample, runShare);
    }
    const float swing = std::max(runShare, swingOf(in));
    for (size_t i = 0; i < arms.size(); ++i) scratch.body.rotation[size_t(arms[i])] = Quat::slerp(hanging[i], scratch.body.rotation[size_t(arms[i])], std::min(1.0f, swing));
    return out;
}

void layTownBody(const NpcPoseInput& in, const TownBody& body, float moveShare, Pose& pose) {
    if (!body.active) return;
    const HumanoidRig& r = humanoidRig();
    const Layering layers = layeringOf(in.posture);
    const auto lay = [&](int bone, float weight, const Quat& habit) {
        Quat& q = pose.rotation[size_t(bone)];
        q = Quat::slerp(q, body.pose->rotation[size_t(bone)] * habit, weight);
    };
    const float lean = POSTURE_LEAN * (2.0f * share01(in.seed, 6) - 1.0f) + 0.5f * speciesStyle(in.species).hunch, slope = SHOULDER_SLOPE * (share01(in.seed, 7) - 0.3f);
    lay(r.pelvis, layers.torso, {});
    lay(r.spine, layers.torso, Quat::axisAngle({1, 0, 0}, lean));
    lay(r.chest, layers.torso, Quat::axisAngle({1, 0, 0}, lean));
    lay(r.neck, 0.35f * layers.torso, Quat::axisAngle({1, 0, 0}, -lean));
    for (size_t side = 0; side < 2; ++side) {
        lay(r.shoulder[side], layers.arm[side], Quat::axisAngle({0, 0, 1}, side == 0 ? -slope : slope));
        lay(r.upperArm[side], layers.arm[side], {});
        lay(r.foreArm[side], layers.arm[side], {});
        lay(r.hand[side], layers.arm[side], {});
    }
    if (in.posture == NpcPosture::Stand) takeStance(in, 1.0f - moveShare, pose);
}

}

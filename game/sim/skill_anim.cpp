#include "game/sim/skill_anim.hpp"

#include <algorithm>

#include "engine/core/vecmath.hpp"
#include "game/sim/anim_layers.hpp"

namespace game {

namespace {
using E = Ease;
constexpr float TAU = 2.0f * mm::PI;

float lerpf(float a, float b, float t) { return a + (b - a) * t; }

float envelope(float sec, float length, float fadeIn, float fadeOut) { return bump(0.0f, fadeIn, length - fadeOut, length, sec); }

float decayingShake(float sec, float since, float decay, float frequency) {
    const float after = sec - since;
    return after > 0 ? std::exp(-after * decay) * std::sin(after * frequency) : 0.0f;
}

float arc(float sec, float from, float to) {
    return std::max(0.0f, std::sin(std::clamp((sec - from) / std::max(to - from, 1e-3f), 0.0f, 1.0f) * mm::PI));
}

void armR(SkillPose& p, float fwd, float out, float elbow, float twist = 0) { p.rFwd = fwd, p.rOut = out, p.rElbow = elbow, p.rTwist = twist; }
void armL(SkillPose& p, float fwd, float out, float elbow) { p.lFwd = fwd, p.lOut = out, p.lElbow = elbow; }
void feet(SkillPose& p, float fwdL, float fwdR, float sideL = 0, float sideR = 0) {
    p.footFwd[0] = fwdL, p.footFwd[1] = fwdR, p.footSide[0] = sideL, p.footSide[1] = sideR;
}
void braced(SkillPose& p, float k, float fwdL, float fwdR, float wide) { feet(p, fwdL * k, fwdR * k, wide * k, -wide * k); }

float kneelLegs(SkillPose& p, float t, float kneelAt, float riseAt, float end) {
    const float k = track(t, {{0, 0}, {kneelAt, 1, E::Smooth}, {riseAt, 1}, {end, 0}});
    p.drop = 0.43f * k;
    p.legOverride = k;
    feet(p, 0.32f * k, -0.36f * k, 0.03f * k, -0.02f * k);
    const float stepDown = bump(0.0f, 0.3f * kneelAt, 0.45f * kneelAt, kneelAt, t);
    const float stepUp = bump(riseAt, riseAt + 0.1f, end - 0.1f, end, t);
    p.footLift[0] = 0.05f * stepDown;
    p.footLift[1] = 0.03f * k + 0.06f * (stepDown + stepUp);
    p.footPitch[1] = 1.15f * k;
    return k;
}

void shieldRam(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, hit = tm.impact(), end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    p.rightWeight = envelope(t, end, 0.1f, 0.25f) * 0.8f;
    const float after = t - hit;
    const float jolt = after > 0 ? std::exp(-after * 14.0f) * (1.0f - std::exp(-after * 90.0f)) : 0.0f;
    armL(p, track(t, {{0, 1.0f}, {r, 0.82f}, {r + 0.08f, 1.42f, E::Out}, {hit, 1.48f}, {end, 1.1f}}) - 0.25f * jolt, -0.05f,
         track(t, {{0, 1.5f}, {r, 2.02f}, {r + 0.08f, 1.05f, E::Out}, {hit, 0.96f}, {end, 1.4f}}) + 0.4f * jolt);
    armR(p, 0.12f, -0.48f, 1.25f, 0.3f);
    p.spinePitch = track(t, {{0, 0}, {r, 0.44f}, {r + 0.08f, 0.62f}, {hit, 0.56f}, {hit + 0.12f, 0.14f, E::Out}, {end, 0}}) - 0.25f * jolt;
    p.chestYaw = track(t, {{0, 0}, {r, -0.34f}, {hit, -0.46f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r, 0.20f}, {r + 0.06f, 0.14f}, {hit, 0.16f}, {hit + 0.1f, 0.20f}, {end, 0}});
    p.lunge = -0.12f * jolt + track(t, {{0, 0}, {r, -0.08f}, {r + 0.06f, 0.10f}, {hit, 0.12f}, {end, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r, 0.12f}, {hit, 0.22f}, {hit + 0.12f, 0.04f}, {end, 0}});
    const float travel = bump(r - 0.04f, r + 0.03f, hit - 0.03f, hit + 0.06f, t);
    const float bound = arc(t, r, hit);
    p.legOverride = travel;
    feet(p, track(t, {{0, 0}, {r, 0.1f}, {hit, 0.38f}, {end, 0.25f}}), track(t, {{0, 0}, {r, -0.25f}, {hit, -0.42f}, {end, -0.2f}}), 0.02f, -0.02f);
    p.footLift[0] = 0.07f * travel + 0.05f * bound * travel;
    p.footLift[1] = 0.14f * travel * bound;
    p.footPitch[1] = 0.6f * travel;
    p.hop = 0.06f * bound * travel;
}

void ventSlam(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.1f, 0.25f);
    p.leftWeight = envelope(t, end, 0.1f, 0.25f) * 0.85f;
    const float shudder = decayingShake(t, r, 9.0f, 75.0f);
    armR(p, track(t, {{0, 1.2f}, {r - 0.09f, 2.65f}, {r, 0.55f, E::In}, {end, 0.6f}}), track(t, {{0, -0.3f}, {r - 0.09f, -0.2f}, {r, -0.45f}, {end, -0.45f}}),
         track(t, {{0, 1.0f}, {r - 0.09f, 1.2f}, {r, 0.25f, E::In}, {end, 0.4f}}));
    armL(p, track(t, {{0, 1.0f}, {r - 0.09f, 1.5f}, {r, 0.7f, E::In}, {end, 0.85f}}), 0.25f,
         track(t, {{0, 1.5f}, {r - 0.09f, 1.7f}, {r, 1.1f, E::In}, {end, 1.2f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.09f, -0.2f}, {r, 0.52f, E::In}, {end - 0.3f, 0.4f}, {end, 0}}) + 0.05f * shudder;
    p.spineRoll = 0.04f * shudder;
    p.drop = track(t, {{0, 0}, {r - 0.09f, -0.04f}, {r, 0.3f, E::In}, {r + 0.08f, 0.26f}, {end - 0.25f, 0.24f}, {end, 0}}) + 0.015f * shudder;
    p.headPitch = track(t, {{0, 0}, {r - 0.09f, -0.15f}, {r, 0.1f}, {end, 0}});
    braced(p, bump(r - 0.12f, r, end - 0.25f, end, t), 0.06f, -0.04f, 0.12f);
    p.footLift[0] = p.footLift[1] = 0.04f * bump(r - 0.15f, r - 0.1f, r - 0.05f, r, t);
}

void anchorHaul(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.22f);
    const float haul = bump(r + 0.08f, r + 0.18f, end - 0.25f, end - 0.08f, t);
    p.rightWeight = envelope(t, end, 0.12f, 0.22f) * (0.5f + 0.5f * haul);
    const float tug = 0.5f - 0.5f * std::cos(std::clamp((t - r - 0.1f) / 0.22f, 0.0f, 2.0f) * mm::PI);
    const float jolt = decayingShake(t, r, 18.0f, 50.0f);
    armL(p, track(t, {{0, 1.0f}, {r - 0.08f, 0.75f}, {r, 1.55f, E::Out}, {r + 0.1f, 1.5f}, {end, 1.0f}}) - 0.5f * tug * haul + 0.06f * jolt,
         track(t, {{0, -0.05f}, {r, -0.15f}, {end, -0.1f}}),
         track(t, {{0, 1.4f}, {r - 0.08f, 1.9f}, {r, 0.2f, E::Out}, {r + 0.1f, 0.3f}, {end, 1.2f}}) + 1.3f * tug * haul);
    armR(p, lerpf(0.35f, 1.05f, haul) - 0.3f * (1.0f - tug) * haul, lerpf(-0.35f, -0.05f, haul), lerpf(1.3f, 1.1f, haul) + 0.6f * (1.0f - tug) * haul, 0.3f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, 0.2f}, {r, -0.25f, E::Out}, {r + 0.15f, -0.1f}, {end - 0.2f, 0.3f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, 0.12f}, {r, 0.2f}, {r + 0.2f, -0.12f}, {end - 0.2f, -0.2f}, {end, 0}});
    p.drop = 0.1f * haul + 0.04f * bump(r - 0.1f, r, r, r + 0.1f, t);
    p.lunge = track(t, {{0, 0}, {r, 0.05f}, {r + 0.2f, -0.06f}, {end - 0.2f, -0.12f}, {end, 0}});
    braced(p, bump(r - 0.1f, r + 0.1f, end - 0.2f, end, t), 0.2f, -0.22f, 0.05f);
}

void shieldEdgeChop(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    p.leftWeight = envelope(t, end, 0.06f, 0.22f);
    p.rightWeight = envelope(t, end, 0.08f, 0.22f) * 0.8f;
    const float tau = std::clamp((t - r) / std::max(land - r, 1e-3f), 0.0f, 1.0f);
    const float air = t > r && t < land ? 1.0f : 0.0f;
    p.hop = 3.4f * tau * (1.0f - tau) * air;
    const float shudder = decayingShake(t, land, 20.0f, 65.0f);
    armL(p, track(t, {{0, 1.1f}, {r - 0.06f, 0.6f}, {r + 0.06f, 2.6f, E::Out}, {land - 0.06f, 2.7f}, {land, 0.95f, E::In}, {end, 1.0f}}) + 0.08f * shudder,
         track(t, {{0, -0.05f}, {r, 0.2f}, {land - 0.06f, 0.1f}, {land, -0.15f}, {end, -0.1f}}),
         track(t, {{0, 1.4f}, {r - 0.06f, 1.9f}, {r + 0.06f, 1.0f}, {land - 0.06f, 1.2f}, {land, 0.55f, E::In}, {end, 1.0f}}));
    armR(p, track(t, {{0, 0.4f}, {r, -0.4f}, {land, 0.1f}, {end, 0.4f}}), -0.45f, 1.3f, 0.3f);
    p.spinePitch = track(t, {{0, 0}, {r - 0.06f, 0.3f}, {r + 0.06f, -0.2f, E::Out}, {land - 0.06f, -0.12f}, {land, 0.55f, E::In}, {land + 0.12f, 0.4f}, {end, 0}}) + 0.05f * shudder;
    p.chestYaw = track(t, {{0, 0}, {r, 0.15f}, {land, -0.2f, E::In}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.06f, 0.1f}, {land, 0.14f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.06f, 0.3f}, {r + 0.06f, 0.0f}, {land, 0.0f}, {land + 0.05f, 0.36f, E::Out}, {land + 0.16f, 0.28f}, {end, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r, 0.14f}, {r + 0.1f, -0.08f}, {land, 0.14f}, {end, 0}});
    const float tuck = air * std::sin(tau * mm::PI);
    p.legOverride = bump(r - 0.03f, r + 0.02f, land + 0.08f, land + 0.2f, t);
    feet(p, track(t, {{0, 0}, {r, 0.06f}, {land, 0.3f}, {end, 0.2f}}), track(t, {{0, 0}, {r, -0.1f}, {land, -0.3f}, {end, -0.18f}}), 0.1f, -0.1f);
    p.footLift[0] = 0.3f * tuck;
    p.footLift[1] = 0.22f * tuck;
    p.footPitch[1] = 0.4f * tuck;
}

void ironRescue(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, arrive = tm.impact(), end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    p.rightWeight = envelope(t, end, 0.1f, 0.25f);
    const float run = bump(r - 0.05f, r + 0.03f, arrive - 0.04f, arrive + 0.05f, t);
    const float challenge = bump(arrive, arrive + 0.1f, end - 0.25f, end, t);
    const float stride = std::sin(std::clamp((t - r) / std::max(arrive - r, 1e-3f), 0.0f, 1.0f) * 2.0f * TAU);
    armL(p, lerpf(1.5f, 1.3f, challenge), lerpf(-0.05f, -0.15f, challenge), lerpf(1.3f, 1.2f, challenge));
    armR(p, lerpf(lerpf(0.4f, -0.4f + 0.3f * stride, run), 2.5f, challenge), lerpf(-0.3f, -0.15f, challenge), lerpf(1.1f, 0.5f, challenge), 0.3f);
    p.spinePitch = track(t, {{0, 0}, {r, 0.3f}, {r + 0.06f, 0.45f}, {arrive, 0.4f}, {arrive + 0.08f, -0.12f, E::Out}, {end - 0.25f, -0.06f}, {end, 0}});
    p.headPitch = -0.12f * challenge;
    p.drop = track(t, {{0, 0}, {r, 0.1f}, {arrive, 0.06f}, {arrive + 0.07f, 0.22f, E::Out}, {end - 0.25f, 0.16f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r, -0.04f}, {arrive, 0.08f}, {arrive + 0.08f, -0.08f, E::Out}, {end, 0}});
    p.legOverride = bump(r - 0.05f, r + 0.02f, arrive + 0.08f, arrive + 0.22f, t);
    feet(p, 0.22f * stride * run + 0.3f * challenge, -0.22f * stride * run - 0.3f * challenge, 0.03f + 0.05f * challenge, -0.03f - 0.05f * challenge);
    p.footLift[0] = 0.12f * std::max(stride, 0.0f) * run;
    p.footLift[1] = 0.12f * std::max(-stride, 0.0f) * run;
    p.footPitch[0] = 0.4f * std::max(-stride, 0.0f) * run;
    p.footPitch[1] = 0.4f * std::max(stride, 0.0f) * run;
    p.hop = 0.05f * std::abs(stride) * run;
}

void tinctureFlick(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.2f);
    armL(p, track(t, {{0, 0.1f}, {r - 0.14f, -0.3f}, {r - 0.06f, 0.2f}, {r, 1.35f, E::Out}, {r + 0.1f, 1.45f}, {end, 0.8f}}),
         track(t, {{0, 0.1f}, {r - 0.14f, -0.15f}, {r - 0.06f, -0.2f}, {r, 0.45f, E::Out}, {r + 0.1f, 0.55f}, {end, 0.3f}}),
         track(t, {{0, 0.6f}, {r - 0.14f, 1.4f}, {r - 0.06f, 1.9f}, {r, 0.2f, E::Out}, {end, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.06f, -0.4f}, {r, 0.3f, E::Out}, {r + 0.12f, 0.35f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, 0.08f}, {r, -0.02f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.14f, 0.25f}, {r - 0.04f, 0.0f}, {end, 0}});
    p.drop = 0.04f * bump(r - 0.08f, r, r + 0.05f, end, t);
}

void mistPlant(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.1f, 0.25f);
    p.rightWeight = envelope(t, end, 0.12f, 0.25f) * 0.7f;
    const float back = r - 0.2f;
    armL(p, track(t, {{0, 0.3f}, {back, -0.5f}, {r - 0.08f, 1.6f, E::In}, {r, 2.75f, E::Out}, {r + 0.14f, 1.6f}, {end, 0.5f}}),
         track(t, {{0, 0.15f}, {back, 0.3f}, {r, 0.2f, E::Out}, {end, 0.15f}}),
         track(t, {{0, 0.6f}, {back, 1.3f}, {r - 0.08f, 1.5f}, {r, 0.2f, E::Out}, {end, 0.5f}}));
    armR(p, 0.9f, -0.4f, 1.0f, 0.3f);
    p.chestYaw = track(t, {{0, 0}, {back, 0.5f}, {r, -0.3f, E::Out}, {r + 0.14f, -0.4f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {back, -0.1f}, {r - 0.08f, -0.2f}, {r, 0.2f, E::Out}, {r + 0.14f, 0.22f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {back, 0.1f}, {r, -0.14f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {back, 0.1f}, {r - 0.08f, 0.14f}, {r, 0.0f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {back, -0.06f}, {r + 0.05f, 0.1f}, {end, 0}});
    braced(p, bump(0.0f, back, r + 0.15f, end, t), -0.08f, 0.18f, 0.0f);
}

void valveBurst(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.1f, 0.22f);
    p.leftWeight = envelope(t, end, 0.08f, 0.22f);
    const float cock = r - 0.14f;
    const float fwd = track(t, {{0, 0.5f}, {cock, 2.9f, E::In}, {r - 0.03f, 2.95f}, {r + 0.07f, 1.1f, E::Out}, {r + 0.2f, 0.9f}, {end, 0.5f}});
    const float elbow = track(t, {{0, 0.7f}, {cock, 2.1f}, {r - 0.03f, 2.1f}, {r + 0.07f, 0.3f, E::Out}, {end, 0.5f}});
    armR(p, fwd, -0.15f, elbow, 0.2f);
    armL(p, fwd, 0.15f, elbow);
    p.spinePitch = track(t, {{0, 0}, {cock, -0.38f, E::In}, {r - 0.03f, -0.4f}, {r + 0.07f, 0.45f, E::Out}, {r + 0.22f, 0.36f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {cock, -0.18f}, {r + 0.07f, 0.12f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {cock, -0.03f}, {r - 0.03f, -0.03f}, {r + 0.08f, 0.2f, E::Out}, {r + 0.25f, 0.14f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {cock, -0.1f}, {r + 0.07f, 0.14f, E::Out}, {end, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {cock, -0.14f}, {r + 0.07f, 0.15f}, {end, 0}});
    braced(p, bump(0.0f, cock, end - 0.25f, end, t), -0.1f, 0.2f, 0.02f);
    p.hop = 0.04f * bump(r - 0.06f, r, r + 0.02f, r + 0.1f, t);
}

void vialThrow(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.06f, 0.18f);
    armL(p, track(t, {{0, 0.3f}, {r - 0.08f, 2.75f}, {r, 1.7f, E::Out}, {r + 0.12f, 0.75f}, {end, 0.4f}}),
         track(t, {{0, 0.2f}, {r - 0.08f, 0.45f}, {r, 0.15f, E::Out}, {r + 0.12f, -0.15f}, {end, 0.1f}}),
         track(t, {{0, 0.6f}, {r - 0.08f, 1.9f}, {r, 0.35f, E::Out}, {r + 0.12f, 0.4f}, {end, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, 0.42f}, {r, -0.3f, E::Out}, {r + 0.12f, -0.42f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, -0.14f}, {r, 0.18f, E::Out}, {r + 0.12f, 0.22f}, {end, 0}});
    p.spineRoll = track(t, {{0, 0}, {r - 0.08f, 0.08f}, {r + 0.1f, -0.06f}, {end, 0}});
    braced(p, bump(0.0f, r - 0.05f, r + 0.15f, end, t), -0.08f, 0.14f, 0.0f);
    p.lunge = track(t, {{0, 0}, {r - 0.08f, -0.05f}, {r + 0.05f, 0.06f}, {end, 0}});
}

void lanternFlash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, arrive = tm.impact(), end = tm.length;
    p.rightWeight = envelope(t, end, 0.08f, 0.25f);
    p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    const float run = bump(r - 0.04f, r + 0.03f, arrive - 0.03f, arrive + 0.05f, t);
    const float stride = std::sin(std::clamp((t - r) / std::max(arrive - r, 1e-3f), 0.0f, 1.0f) * 2.0f * TAU);
    const float glare = bump(arrive, arrive + 0.08f, end - 0.3f, end - 0.1f, t);
    armR(p, track(t, {{0, 0.5f}, {r - 0.05f, 1.9f, E::Out}, {arrive, 2.7f}, {arrive + 0.08f, 3.0f, E::Out}, {end - 0.2f, 2.85f}, {end, 0.6f}}), -0.12f,
         track(t, {{0, 1.0f}, {r - 0.05f, 0.6f}, {arrive, 0.25f}, {end - 0.2f, 0.2f}, {end, 1.0f}}), 0.4f);
    armL(p, lerpf(lerpf(0.4f, -0.9f * stride - 0.2f, run), 1.75f, glare), lerpf(0.15f, -0.5f, glare), lerpf(lerpf(0.6f, 1.5f, run), 2.35f, glare));
    p.spinePitch = track(t, {{0, 0}, {r - 0.05f, 0.25f}, {r, 0.55f}, {arrive, 0.5f}, {arrive + 0.08f, -0.2f, E::Out}, {end - 0.2f, -0.16f}, {end, 0}});
    p.chestYaw = -0.22f * glare + 0.12f * stride * run;
    p.headPitch = 0.3f * glare - 0.2f * run;
    p.drop = track(t, {{0, 0}, {r - 0.05f, 0.1f}, {r, 0.16f}, {arrive, 0.14f}, {arrive + 0.08f, -0.04f, E::Out}, {end - 0.2f, -0.03f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r, 0.06f}, {arrive, 0.1f}, {arrive + 0.1f, 0}, {end, 0}});
    p.legOverride = bump(r - 0.05f, r + 0.02f, arrive + 0.04f, arrive + 0.16f, t);
    feet(p, 0.3f * stride * run, -0.3f * stride * run, 0.02f, -0.02f);
    p.footLift[0] = 0.16f * std::max(stride, 0.0f) * run;
    p.footLift[1] = 0.16f * std::max(-stride, 0.0f) * run;
    p.footPitch[0] = 0.5f * std::max(-stride, 0.0f) * run;
    p.footPitch[1] = 0.5f * std::max(stride, 0.0f) * run;
    p.hop = 0.04f * std::abs(stride) * run;
    braced(p, bump(arrive + 0.02f, arrive + 0.1f, end - 0.25f, end, t), 0.08f, -0.08f, 0.08f);
}

void hookLeap(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.06f, 0.25f);
    const float tau = std::clamp((t - r) / std::max(land - r, 1e-3f), 0.0f, 1.0f);
    const float air = t > r && t < land ? 1.0f : 0.0f;
    p.hop = 4.0f * tau * (1.0f - tau) * air;
    const float arms = track(t, {{0, 0.3f}, {r, -0.65f}, {r + 0.1f, 2.75f, E::Out}, {land - 0.06f, 2.85f}, {land, 0.55f, E::In}, {land + 0.12f, 0.45f}, {end, 0.4f}});
    const float elbow = track(t, {{0, 0.5f}, {r, 0.35f}, {r + 0.1f, 0.95f}, {land - 0.06f, 1.15f}, {land, 0.1f, E::In}, {end, 0.4f}});
    const float spread = track(t, {{0, 0.3f}, {r, 0.25f}, {land - 0.06f, 0.32f}, {land, 0.52f}, {end, 0.45f}});
    armR(p, arms, -spread, elbow);
    armL(p, arms, spread, elbow);
    p.spinePitch = track(t, {{0, 0}, {r, 0.48f}, {r + 0.08f, -0.18f}, {land - 0.06f, -0.12f}, {land, 0.65f, E::In}, {land + 0.12f, 0.52f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r, 0.26f}, {r + 0.06f, 0.0f}, {land, 0.0f}, {land + 0.05f, 0.32f, E::Out}, {land + 0.15f, 0.26f}, {end, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r, 0.14f}, {r + 0.1f, -0.08f}, {land, 0.14f}, {end, 0}});
    const float tuck = air * std::sin(tau * mm::PI);
    p.legOverride = bump(r - 0.03f, r + 0.02f, land + 0.08f, land + 0.2f, t);
    feet(p, track(t, {{0, 0}, {r, 0.04f}, {land, 0.22f}, {end, 0.15f}}), track(t, {{0, 0}, {r, -0.12f}, {land, -0.2f}, {end, -0.12f}}), 0.03f, -0.03f);
    p.footLift[0] = 0.36f * tuck;
    p.footLift[1] = 0.24f * tuck;
    p.footPitch[0] = -0.22f * tuck;
    p.footPitch[1] = 0.54f * tuck + 0.4f * bump(r - 0.1f, r - 0.02f, r, r + 0.06f, t);
}

void spinCleave(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    const float turnStart = r - 0.12f, turnEnd = r + 0.2f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.08f, 0.2f);
    const float out = bump(0.0f, turnStart, turnEnd, end - 0.05f, t);
    armR(p, 1.38f, -1.32f * out - 0.2f, 0.28f, -0.45f);
    armL(p, 1.38f, 1.32f * out + 0.2f, 0.28f);
    p.chestYaw = track(t, {{0, 0}, {turnStart, 0.65f}, {r, 0.0f}, {turnEnd, -0.32f}, {end, 0}});
    p.spin = track(t, {{0, 0}, {turnStart, 0.18f}, {turnEnd, -TAU, E::Smooth}});
    p.spinePitch = track(t, {{0, 0}, {turnStart, 0.16f}, {r, 0.24f}, {turnEnd, 0.18f}, {end, 0}});
    p.spineRoll = 0.16f * bump(turnStart, r, r, turnEnd, t);
    p.drop = track(t, {{0, 0}, {turnStart, 0.16f}, {turnEnd, 0.12f}, {end, 0}});
    p.legOverride = bump(turnStart - 0.06f, turnStart, turnEnd, turnEnd + 0.1f, t);
    feet(p, 0.0f, 0.0f, -0.02f, 0.02f);
    const float pivot = bump(turnStart, r - 0.04f, r + 0.04f, turnEnd, t);
    p.footLift[0] = 0.07f * pivot;
    p.footLift[1] = 0.035f * pivot;
}

void axeThrow(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.06f, 0.18f);
    p.leftWeight = envelope(t, end, 0.08f, 0.18f);
    armR(p, track(t, {{0, 1.0f}, {r - 0.08f, 2.85f}, {r, 1.6f, E::Out}, {r + 0.12f, 0.6f}, {end, 0.7f}}),
         track(t, {{0, -0.3f}, {r - 0.08f, -0.45f}, {r, -0.1f, E::Out}, {r + 0.12f, 0.25f}, {end, -0.2f}}),
         track(t, {{0, 0.6f}, {r - 0.08f, 2.1f}, {r, 0.2f, E::Out}, {r + 0.12f, 0.3f}, {end, 0.5f}}), 0.3f);
    armL(p, track(t, {{0, 1.0f}, {r - 0.08f, 2.7f}, {r, 1.5f, E::Out}, {r + 0.12f, 0.6f}, {end, 0.7f}}), track(t, {{0, 0.3f}, {r - 0.08f, 0.35f}, {r, 0.1f}, {end, 0.3f}}),
         track(t, {{0, 0.6f}, {r - 0.08f, 2.0f}, {r, 0.2f, E::Out}, {r + 0.12f, 0.3f}, {end, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, -0.5f}, {r, 0.35f, E::Out}, {r + 0.12f, 0.5f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, -0.18f}, {r, 0.2f, E::Out}, {r + 0.12f, 0.3f}, {end, 0}});
    p.spineRoll = track(t, {{0, 0}, {r - 0.08f, -0.1f}, {r + 0.1f, 0.08f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.08f, -0.06f}, {r + 0.06f, 0.1f}, {end, 0}});
    p.hop = 0.04f * bump(r - 0.12f, r - 0.06f, r - 0.04f, r + 0.02f, t);
    braced(p, bump(0.0f, r - 0.05f, r + 0.15f, end, t), 0.2f, -0.08f, 0.0f);
}

void bloodLetting(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.08f, 0.22f);
    const float hold = bump(r, r + 0.12f, end - 0.3f, end - 0.12f, t);
    const float tremble = std::sin(t * 58.0f) * 0.03f * hold;
    const float fwd = track(t, {{0, 0.5f}, {r - 0.06f, 1.35f, E::In}, {r, 1.3f}, {r + 0.12f, -0.35f, E::Out}, {end, -0.2f}});
    const float out = track(t, {{0, 0.3f}, {r - 0.06f, -0.15f, E::In}, {r, -0.1f}, {r + 0.12f, 0.95f, E::Out}, {end, 0.8f}});
    const float elbow = track(t, {{0, 0.6f}, {r - 0.06f, 0.3f, E::In}, {r, 0.4f}, {r + 0.12f, 1.4f, E::Out}, {end, 1.2f}});
    armR(p, fwd + tremble, -out, elbow, -0.3f);
    armL(p, fwd - tremble, out, elbow);
    p.spinePitch = track(t, {{0, 0}, {r - 0.06f, 0.3f}, {r, 0.25f}, {r + 0.12f, -0.28f, E::Out}, {end - 0.25f, -0.22f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.06f, 0.1f}, {r + 0.12f, -0.3f}, {end - 0.25f, -0.25f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.06f, 0.12f}, {r + 0.12f, -0.08f, E::Out}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.06f, 0.1f}, {r + 0.12f, 0.04f}, {end, 0}});
    p.spineRoll = tremble;
    braced(p, bump(r - 0.15f, r, end - 0.2f, end, t), 0.2f, -0.12f, 0.04f);
}

void butcherChop(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float second = tm.release, first = second - 0.16f, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.06f, 0.22f);
    const float shudder = decayingShake(t, first, 20.0f, 60.0f) + decayingShake(t, second, 16.0f, 60.0f);
    armR(p, track(t, {{0, 0.5f}, {first - 0.1f, 2.85f}, {first, 0.85f, E::In}, {second, 0.7f}, {end, 0.6f}}) + 0.05f * shudder, -0.3f,
         track(t, {{0, 0.6f}, {first - 0.1f, 1.5f}, {first, 0.15f, E::In}, {end, 0.4f}}));
    armL(p, track(t, {{0, 0.5f}, {first, 0.6f}, {second - 0.08f, 2.85f}, {second, 0.85f, E::In}, {end, 0.6f}}) + 0.05f * shudder, 0.3f,
         track(t, {{0, 0.6f}, {first, 0.8f}, {second - 0.08f, 1.5f}, {second, 0.15f, E::In}, {end, 0.4f}}));
    p.chestYaw = track(t, {{0, 0}, {first - 0.1f, 0.15f}, {first, -0.3f, E::In}, {second - 0.08f, -0.15f}, {second, 0.3f, E::In}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {first - 0.1f, -0.15f}, {first, 0.35f, E::In}, {second - 0.08f, -0.05f}, {second, 0.5f, E::In}, {second + 0.15f, 0.42f}, {end, 0}}) +
                   0.04f * shudder;
    p.drop = track(t, {{0, 0}, {first - 0.1f, -0.02f}, {first, 0.12f, E::In}, {second - 0.08f, 0.06f}, {second, 0.2f, E::In}, {second + 0.15f, 0.18f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {first, 0.08f}, {second, 0.14f}, {end, 0}});
    braced(p, bump(first - 0.12f, first, end - 0.2f, end, t), 0.22f, -0.1f, 0.06f);
    p.footLift[0] = 0.05f * bump(first - 0.14f, first - 0.1f, first - 0.05f, first, t);
}

void hipFan(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rifleAim = true;
    p.rifleGrip = true;
    p.riflePitch = -0.08f;
    p.recoil = 2.0f * recoilKick(t - r);
    p.chestYaw = track(t, {{0, 0}, {r - 0.1f, -0.52f}, {r + 0.12f, 0.48f, E::Linear}, {r + 0.2f, 0.52f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.14f}, {end - 0.2f, 0.1f}, {end, 0}}) - 0.12f * recoilKick(t - r);
    const float stance = bump(0.0f, r - 0.1f, end - 0.2f, end, t);
    p.drop = 0.12f * stance;
    p.lunge = -0.06f * recoilKick(t - r);
    braced(p, stance, 0.1f, -0.1f, 0.08f);
}

void grenadeLob(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.06f, 0.2f);
    p.rightWeight = envelope(t, end, 0.1f, 0.2f) * 0.85f;
    armR(p, 0.18f, -0.24f, 1.35f, 0.45f);
    p.riflePitch = -0.45f;
    const float yank = bump(0.12f, 0.15f, 0.17f, 0.22f, t);
    armL(p, track(t, {{0, 0.2f}, {0.12f, 0.55f}, {0.2f, 0.7f}, {r - 0.06f, 2.7f}, {r, 2.0f, E::Out}, {r + 0.14f, 1.1f}, {end, 0.5f}}),
         track(t, {{0, 0.1f}, {0.12f, -0.25f}, {0.2f, 0.1f}, {r - 0.06f, 0.35f}, {r, 0.2f}, {end, 0.15f}}) + 0.2f * yank,
         track(t, {{0, 0.6f}, {0.12f, 1.9f}, {0.2f, 1.6f}, {r - 0.06f, 1.7f}, {r, 0.35f, E::Out}, {end, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {0.15f, -0.1f}, {r - 0.06f, 0.4f}, {r, -0.25f, E::Out}, {r + 0.14f, -0.35f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {0.15f, 0.12f}, {r - 0.06f, -0.2f}, {r, 0.1f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {0.13f, 0.3f}, {0.22f, 0.0f}, {r, -0.12f}, {end, 0}});
    braced(p, bump(0.1f, r - 0.05f, r + 0.15f, end, t), -0.06f, 0.16f, 0.0f);
    p.lunge = track(t, {{0, 0}, {r - 0.06f, -0.05f}, {r + 0.06f, 0.06f}, {end, 0}});
}

void recoilJump(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    p.rifleAim = t < land + 0.1f;
    p.rifleGrip = p.rifleAim;
    p.riflePitch = -0.58f * bump(0.0f, r * 0.6f, land - 0.05f, land + 0.12f, t);
    p.recoil = 2.5f * recoilKick(t - r);
    const float tau = std::clamp((t - r) / std::max(land - r, 1e-3f), 0.0f, 1.0f);
    const float air = t > r && t < land ? 1.0f : 0.0f;
    p.hop = 2.2f * tau * (1.0f - tau) * air;
    p.rightWeight = bump(land, land + 0.08f, end - 0.2f, end, t) * 0.8f;
    armR(p, 0.22f, -0.25f, 1.45f, 0.65f);
    p.spinePitch = track(t, {{0, 0}, {r - 0.05f, 0.20f}, {r + 0.06f, -0.32f, E::Out}, {land - 0.05f, -0.14f}, {land + 0.06f, 0.45f, E::Out}, {end, 0}});
    p.chestYaw = 0.22f * air * std::sin(tau * mm::PI);
    p.headPitch = -0.14f * bump(r, r + 0.05f, land - 0.05f, land + 0.05f, t);
    p.drop = track(t, {{0, 0}, {r - 0.02f, 0.14f}, {r + 0.06f, 0.0f}, {land, 0.0f}, {land + 0.06f, 0.34f, E::Out}, {land + 0.2f, 0.25f}, {end, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r + 0.06f, -0.15f}, {land, -0.05f}, {land + 0.08f, 0.1f}, {end, 0}});
    const float fling = air * std::sin(tau * mm::PI);
    p.legOverride = bump(r - 0.03f, r + 0.02f, land + 0.1f, land + 0.25f, t);
    feet(p, track(t, {{0, 0}, {r, 0.05f}, {land, 0.12f}, {end, 0.1f}}) + 0.25f * fling, track(t, {{0, 0}, {r, -0.05f}, {land, -0.25f}, {end, -0.15f}}) + 0.3f * fling,
         0.04f, -0.04f);
    p.footLift[0] = 0.15f * fling;
    p.footLift[1] = 0.25f * fling;
    p.footPitch[1] = 0.35f * bump(land, land + 0.06f, end - 0.2f, end, t);
}

void scopeShot(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    const float k = kneelLegs(p, t, r - 0.2f, end - 0.3f, end);
    p.rifleAim = true;
    const bool cycling = t > r + 0.12f && t < r + 0.38f;
    p.rifleGrip = !cycling;
    const float bolt = bump(r + 0.12f, r + 0.18f, r + 0.3f, r + 0.38f, t);
    p.leftWeight = bolt;
    armL(p, 0.85f - 0.22f * bump(r + 0.18f, r + 0.22f, r + 0.26f, r + 0.3f, t), -0.35f, 1.85f);
    p.recoil = 2.3f * recoilKick(t - r);
    const float settle = bump(0.1f, r - 0.25f, r - 0.05f, r, t) * std::sin(t * 9.0f) * 0.025f;
    p.chestYaw = settle;
    p.spinePitch = 0.12f * k - 0.12f * recoilKick(t - r);
    p.headPitch = 0.16f * k;
    p.lunge = -0.05f * recoilKick(t - r);
}

void slugBlast(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rifleAim = true;
    p.rifleGrip = true;
    const float kick = recoilKick(t - r);
    p.recoil = 2.6f * kick;
    const float thrown = track(t, {{0, 0}, {r, 0}, {r + 0.1f, 1, E::Out}, {end - 0.15f, 0.4f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.18f}, {r, 0.16f}, {end, 0}}) - 0.25f * thrown;
    p.headPitch = -0.1f * thrown;
    p.lunge = track(t, {{0, 0}, {r - 0.1f, 0.1f, E::Out}, {r, 0.1f}, {end, 0}}) - 0.16f * thrown;
    p.drop = 0.08f * bump(0.0f, r - 0.1f, end - 0.2f, end, t);
    const float stance = bump(0.0f, r - 0.1f, end - 0.15f, end, t);
    feet(p, 0.24f * stance, -0.1f * stance - 0.12f * thrown, 0.04f * stance, -0.04f * stance);
    p.footLift[0] = 0.05f * bump(0.0f, 0.06f, r - 0.14f, r - 0.1f, t);
    p.footLift[1] = 0.04f * bump(r, r + 0.04f, r + 0.1f, r + 0.16f, t);
}

using PoseFn = void (*)(SkillPose&, float, const SkillAnimTiming&);

PoseFn poseFunction(SkillAnim anim) {
    switch (anim) {
        case SkillAnim::ShieldRam: return shieldRam;
        case SkillAnim::VentSlam: return ventSlam;
        case SkillAnim::AnchorHaul: return anchorHaul;
        case SkillAnim::ShieldEdgeChop: return shieldEdgeChop;
        case SkillAnim::IronRescue: return ironRescue;
        case SkillAnim::TinctureFlick: return tinctureFlick;
        case SkillAnim::MistPlant: return mistPlant;
        case SkillAnim::ValveBurst: return valveBurst;
        case SkillAnim::VialThrow: return vialThrow;
        case SkillAnim::LanternFlash: return lanternFlash;
        case SkillAnim::HookLeap: return hookLeap;
        case SkillAnim::SpinCleave: return spinCleave;
        case SkillAnim::AxeThrow: return axeThrow;
        case SkillAnim::BloodLetting: return bloodLetting;
        case SkillAnim::ButcherChop: return butcherChop;
        case SkillAnim::HipFan: return hipFan;
        case SkillAnim::GrenadeLob: return grenadeLob;
        case SkillAnim::RecoilJump: return recoilJump;
        case SkillAnim::ScopeShot: return scopeShot;
        case SkillAnim::SlugBlast: return slugBlast;
        case SkillAnim::None:
        case SkillAnim::Count: break;
    }
    return nullptr;
}
}  // namespace

SkillPose skillPose(SkillAnim anim, float sec) {
    SkillPose p;
    const SkillAnimTiming& tm = skillAnimTiming(anim);
    const PoseFn pose = poseFunction(anim);
    if (!pose || tm.length <= 0 || sec < 0 || sec > tm.length) return p;
    pose(p, sec, tm);
    p.weight = envelope(sec, tm.length, 0.06f, 0.15f);
    return p;
}

}  // namespace game

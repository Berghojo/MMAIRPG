#include "game/sim/skill_anim.hpp"

#include <algorithm>

#include "engine/core/vecmath.hpp"
#include "game/sim/ability.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/classes.hpp"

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

using Def = SkillDef;

struct Beats {
    float wind, arrive, hit, recover, end;
    explicit Beats(const Def& d) : wind(d.motion.start), arrive(d.motion.end), hit(d.impact), recover(d.recovery), end(d.length) {}
};

void bothArms(SkillPose& p, float t, const Beats& b) {
    p.rightWeight = envelope(t, b.end, 0.06f, 0.2f);
    p.leftWeight = envelope(t, b.end, 0.06f, 0.2f);
}

struct Stride {
    float forward = 1, side = 0;  // travel direction in the body's frame (side + = to the left)
    float reach = 0.32f, lift = 0.1f;
    int steps = 2;
    int first = 0;  // foot that carries the first step
    float width = 0;
};

/** Feet of the travel: the carrying foot stays where it stands while the body passes over it, the other one swings. */
void strideLegs(SkillPose& p, float t, const Def& d, const Stride& s) {
    const float fraction = travelFraction(d.motion, t);
    const float phase = std::min(fraction * float(s.steps), float(s.steps) - 1e-3f);
    const int step = int(phase);
    const float u = phase - float(step);
    const size_t planted = size_t((step + s.first) % 2), swinging = 1 - planted;
    const float along[2] = {lerpf(s.reach, -s.reach, u), lerpf(-s.reach, s.reach, ease(E::Smooth, u))};
    p.legOverride = bump(d.motion.start - 0.07f, d.motion.start, d.motion.end + 0.06f, std::min(d.length, d.motion.end + 0.26f), t);
    for (const auto& [foot, offset] : {std::pair{planted, along[0]}, std::pair{swinging, along[1]}}) {
        p.footFwd[foot] = s.forward * offset;
        p.footSide[foot] = s.side * offset + (foot == 0 ? s.width : -s.width);
    }
    p.footLift[planted] = 0;
    p.footLift[swinging] = s.lift * std::sin(u * mm::PI);
    p.footPitch[planted] = 0.5f * ease(E::In, u) * s.forward;
    p.footPitch[swinging] = -0.2f * std::sin(u * mm::PI);
}

void rifleHeld(SkillPose& p, float t, float from, float to) {
    p.rifleAim = t >= from && t < to;
    p.rifleGrip = p.rifleAim;
}

void pistonStrike(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float cock = b.wind, up = b.hit + 0.08f;
    const float jolt = decayingShake(t, b.hit, 15.0f, 66.0f);
    armR(p, track(t, {{0, 0.3f}, {cock, -0.85f}, {b.hit - 0.05f, 0.38f, E::In}, {b.hit, 1.55f, E::Linear}, {up, 2.65f, E::Out}, {b.recover, 2.25f}, {b.end, 0.4f}}) + 0.09f * jolt,
         track(t, {{0, -0.3f}, {cock, -0.74f}, {b.hit, -0.32f}, {up, 0.28f}, {b.end, -0.3f}}),
         track(t, {{0, 0.7f}, {cock, 0.45f}, {b.hit, 0.1f}, {up, 0.4f}, {b.end, 0.7f}}),
         track(t, {{0, 0}, {cock, -0.65f}, {b.hit, 0.35f, E::In}, {up, 0.72f, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.8f}, {cock, 1.25f}, {b.hit, 0.32f, E::Out}, {b.recover, 0.42f}, {b.end, 0.8f}}),
         track(t, {{0, 0.05f}, {cock, -0.14f}, {b.hit, 0.65f, E::Out}, {b.recover, 0.5f}, {b.end, 0.05f}}),
         track(t, {{0, 1.3f}, {cock, 1.45f}, {b.hit, 0.95f}, {b.end, 1.3f}}));
    p.chestYaw = track(t, {{0, 0}, {cock, -0.98f}, {b.hit, 0.42f, E::In}, {up, 0.88f, E::Out}, {b.recover, 0.68f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {cock, -0.18f}, {b.hit, 0.12f, E::In}, {up, 0.22f, E::Out}, {b.end, 0}});
    p.spinePitch = track(t, {{0, 0}, {cock, 0.48f}, {b.hit, 0.1f, E::In}, {up, -0.28f, E::Out}, {b.end, 0}}) + 0.06f * jolt;
    p.headPitch = track(t, {{0, 0}, {cock, 0.16f}, {up, -0.22f}, {b.end, 0}});
    p.drop = track(t, {{0, 0}, {cock, 0.28f}, {b.hit, 0.18f}, {up, 0.04f}, {b.end, 0}});
    p.lunge = track(t, {{0, 0}, {cock, -0.12f}, {b.hit, 0.2f, E::In}, {b.recover, 0.12f}, {b.end, 0}});
    strideLegs(p, t, d, {.reach = 0.42f, .lift = 0.13f, .steps = 2, .first = 1, .width = 0.07f});
}

void ironBastion(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float brace = bump(0.0f, b.wind, b.recover, b.end, t);
    const float pulse = bump(b.hit - 0.05f, b.hit + 0.02f, b.hit + 0.1f, b.recover, t);
    const float breath = 0.018f * std::sin(t * 3.4f) * brace;
    const float jolt = decayingShake(t, b.hit, 14.0f, 58.0f);
    armL(p, lerpf(0.8f, 1.62f, brace) + 0.18f * pulse + 0.09f * jolt + breath, lerpf(0.08f, -0.22f, brace) + 0.14f * pulse, lerpf(1.4f, 1.05f, brace) - 0.3f * pulse);
    armR(p, track(t, {{0, 0.3f}, {b.wind, -0.45f}, {b.arrive, -0.25f}, {b.hit + 0.06f, 0.55f, E::Out}, {b.end, 0.3f}}),
         lerpf(-0.35f, -0.62f, brace) - 0.32f * pulse, lerpf(0.95f, 1.25f, brace) - 0.45f * pulse, -0.4f * brace + 0.55f * pulse);
    p.chestYaw = -0.48f * brace + 0.68f * pulse;
    p.spineRoll = -0.12f * brace + 0.2f * pulse;
    p.spinePitch = 0.32f * brace + 0.14f * pulse - breath;
    p.drop = 0.3f * brace + 0.08f * pulse;
    p.headPitch = -0.16f * brace;
    p.lunge = 0.08f * brace + 0.12f * pulse;
    strideLegs(p, t, d, {.reach = 0.32f, .lift = 0.09f, .steps = 3, .first = 1, .width = 0.1f});
}

void steamCharge(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float run = bump(b.wind - 0.05f, b.wind + 0.04f, b.arrive - 0.02f, b.arrive + 0.08f, t);
    const float slam = bump(b.arrive - 0.03f, b.arrive + 0.03f, b.recover, b.end, t);
    const float jolt = decayingShake(t, b.arrive, 13.0f, 64.0f);
    armL(p, track(t, {{0, 0.9f}, {b.wind, 0.65f}, {b.wind + 0.06f, 1.68f, E::Out}, {b.arrive, 1.78f}, {b.recover, 1.42f}, {b.end, 0.9f}}) + 0.12f * jolt,
         track(t, {{0, 0.05f}, {b.wind + 0.06f, -0.2f}, {b.arrive, -0.14f}, {b.arrive + 0.08f, 0.32f, E::Out}, {b.end, 0.05f}}),
         track(t, {{0, 1.4f}, {b.wind, 2.05f}, {b.wind + 0.06f, 0.92f, E::Out}, {b.arrive, 0.7f}, {b.end, 1.4f}}));
    armR(p, track(t, {{0, 0.2f}, {b.wind, -0.95f}, {b.arrive, -1.08f}, {b.arrive + 0.08f, 0.85f, E::Out}, {b.end, 0.3f}}),
         track(t, {{0, -0.35f}, {b.wind, -0.65f}, {b.arrive, -0.68f}, {b.arrive + 0.08f, -0.25f}, {b.end, -0.35f}}),
         track(t, {{0, 0.8f}, {b.wind, 0.55f}, {b.arrive + 0.08f, 0.35f}, {b.end, 0.8f}}),
         -0.55f * run + 0.45f * slam);
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.54f}, {b.wind + 0.08f, 0.86f}, {b.arrive, 0.82f}, {b.arrive + 0.1f, 0.22f, E::Out}, {b.end, 0}}) + 0.07f * jolt;
    p.pelvisPitch = 0.24f * run;
    p.spineRoll = -0.18f * run + 0.22f * slam;
    p.headPitch = -0.44f * run;
    p.chestYaw = -0.52f * run + 0.48f * slam;
    p.drop = 0.24f * bump(0.0f, b.wind, b.wind + 0.02f, b.wind + 0.1f, t) + 0.18f * run + 0.26f * slam;
    strideLegs(p, t, d, {.reach = 0.58f, .lift = 0.26f, .steps = 4, .first = 1, .width = 0.04f});
}

void seismicHammer(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float shudder = decayingShake(t, b.hit, 11.0f, 62.0f);
    const float air = bump(b.wind, b.wind + 0.06f, b.arrive - 0.06f, b.arrive, t);
    armR(p, track(t, {{0, 0.5f}, {b.wind, 2.55f}, {b.arrive - 0.1f, 3.15f}, {b.arrive, 0.58f, E::In}, {b.recover, 0.48f}, {b.end, 0.4f}}) + 0.09f * shudder,
         track(t, {{0, -0.3f}, {b.arrive - 0.1f, -0.35f}, {b.arrive, 0.06f, E::In}, {b.end, -0.3f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.25f}, {b.arrive - 0.1f, 1.55f}, {b.arrive, 0.08f, E::In}, {b.recover, 0.18f}, {b.end, 0.7f}}),
         track(t, {{0, 0}, {b.arrive - 0.1f, -0.55f}, {b.arrive, 0.65f, E::In}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.8f}, {b.wind, 1.95f}, {b.arrive - 0.1f, 2.25f}, {b.arrive, 0.55f, E::In}, {b.end, 0.8f}}),
         track(t, {{0, 0.15f}, {b.arrive - 0.1f, 0.78f}, {b.arrive, 0.48f, E::In}, {b.end, 0.15f}}),
         track(t, {{0, 1.3f}, {b.arrive - 0.1f, 1.05f}, {b.arrive, 0.62f, E::In}, {b.end, 1.3f}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, -0.45f}, {b.arrive - 0.1f, -0.62f}, {b.arrive, 0.44f, E::In}, {b.recover, 0.3f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.arrive - 0.1f, -0.18f}, {b.arrive, 0.16f, E::In}, {b.end, 0}});
    p.spinePitch = track(t, {{0, 0}, {b.wind, -0.22f}, {b.arrive - 0.1f, -0.46f}, {b.arrive, 0.88f, E::In}, {b.recover, 0.68f}, {b.end, 0}}) + 0.09f * shudder;
    p.headPitch = track(t, {{0, 0}, {b.arrive - 0.1f, 0.28f}, {b.arrive, -0.24f}, {b.end, 0}});
    p.drop = track(t, {{0, 0}, {b.wind - 0.06f, 0.34f}, {b.wind + 0.04f, 0.0f}, {b.arrive - 0.02f, 0.0f}, {b.arrive + 0.05f, 0.44f, E::Out}, {b.recover, 0.36f}, {b.end, 0}}) + 0.025f * shudder;
    p.legOverride = bump(b.wind - 0.04f, b.wind + 0.02f, b.arrive + 0.1f, b.end, t);
    feet(p, track(t, {{0, 0}, {b.wind, 0.14f}, {b.arrive, 0.38f}, {b.end, 0.1f}}), track(t, {{0, 0}, {b.wind, -0.2f}, {b.arrive, -0.36f}, {b.end, -0.1f}}), 0.12f, -0.12f);
    p.footLift[0] = 0.38f * air;
    p.footLift[1] = 0.24f * air;
    p.footPitch[1] = 0.65f * air;
}

void fortressProtocol(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float gather = bump(0.0f, b.wind * 0.8f, b.wind, b.wind + 0.14f, t);
    const float rally = bump(b.wind, b.arrive, b.hit - 0.04f, b.hit + 0.06f, t);
    const float plant = bump(b.hit - 0.04f, b.hit + 0.04f, b.recover, b.end, t);
    const float jolt = decayingShake(t, b.hit, 12.0f, 56.0f);
    armR(p, track(t, {{0, 0.4f}, {b.wind, 0.95f}, {b.arrive, 2.55f, E::Out}, {b.hit, 0.72f, E::In}, {b.recover, 0.82f}, {b.end, 0.4f}}) + 0.07f * jolt,
         track(t, {{0, -0.3f}, {b.arrive, -0.58f}, {b.hit, -0.82f, E::Out}, {b.end, -0.3f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.65f}, {b.arrive, 0.32f}, {b.hit, 0.2f, E::In}, {b.end, 0.8f}}),
         -0.4f * rally + 0.55f * plant);
    armL(p, track(t, {{0, 0.8f}, {b.wind, 1.3f}, {b.arrive, 1.85f}, {b.hit, 1.15f, E::In}, {b.recover, 1.12f}, {b.end, 0.8f}}) + 0.08f * jolt,
         0.1f + 0.42f * rally - 0.28f * plant,
         track(t, {{0, 1.25f}, {b.arrive, 0.85f}, {b.hit, 1.05f}, {b.end, 1.25f}}));
    p.chestYaw = -0.28f * gather + 0.22f * rally - 0.34f * plant;
    p.spineRoll = 0.14f * rally - 0.12f * plant;
    p.spinePitch = 0.42f * gather - 0.28f * rally + 0.24f * plant + 0.05f * jolt;
    p.headPitch = 0.28f * gather - 0.32f * rally - 0.12f * plant;
    p.drop = 0.3f * gather + 0.04f * rally + 0.32f * plant;
    strideLegs(p, t, d, {.reach = 0.34f, .lift = 0.12f, .steps = 3, .first = 1, .width = 0.14f});
}

void lanternPulse(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float jolt = decayingShake(t, b.hit, 16.0f, 64.0f);
    armR(p, track(t, {{0, 0.6f}, {b.wind, 0.55f}, {b.hit - 0.05f, 1.65f}, {b.hit, 2.08f, E::Out}, {b.recover, 1.88f}, {b.end, 0.6f}}) + 0.06f * jolt,
         track(t, {{0, -0.3f}, {b.wind, -0.88f}, {b.hit, 0.14f, E::Out}, {b.recover, 0.04f}, {b.end, -0.3f}}),
         track(t, {{0, 0.9f}, {b.wind, 1.85f}, {b.hit, 0.22f, E::Out}, {b.end, 0.9f}}),
         track(t, {{0, 0}, {b.wind, 0.45f}, {b.hit, -0.52f, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.3f}, {b.wind, 1.15f}, {b.hit, 0.42f}, {b.end, 0.3f}}),
         track(t, {{0, 0.1f}, {b.wind, -0.25f}, {b.hit, 1.15f, E::Out}, {b.recover, 0.85f}, {b.end, 0.1f}}),
         track(t, {{0, 0.6f}, {b.wind, 1.65f}, {b.hit, 0.28f}, {b.end, 0.6f}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, -0.62f}, {b.hit, 0.48f, E::Out}, {b.recover, 0.34f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.wind, -0.16f}, {b.hit, 0.18f, E::Out}, {b.end, 0}});
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.24f}, {b.hit, -0.16f, E::Out}, {b.end, 0}}) + 0.04f * jolt;
    p.headPitch = track(t, {{0, 0}, {b.wind, 0.14f}, {b.hit, -0.16f, E::Out}, {b.end, 0}});
    p.drop = 0.18f * bump(0.0f, b.wind, b.wind, b.hit, t);
    p.lunge = 0.15f * bump(b.wind, b.hit, b.recover, b.end, t);
    strideLegs(p, t, d, {.reach = 0.3f, .lift = 0.09f, .steps = 2, .first = 1, .width = 0.08f});
}

void aetherInfusion(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    bothArms(p, t, b);
    armR(p, track(t, {{0, 0.6f}, {b.wind, 1.38f}, {b.hit - 0.06f, 1.92f}, {b.hit, 2.32f, E::Out}, {b.recover, 2.12f}, {b.end, 0.6f}}),
         track(t, {{0, -0.3f}, {b.wind, -0.58f}, {b.hit, -0.18f, E::Out}, {b.end, -0.3f}}),
         track(t, {{0, 0.7f}, {b.wind, 1.25f}, {b.hit, 0.28f, E::Out}, {b.end, 0.7f}}),
         track(t, {{0, 0}, {b.wind, 0.4f}, {b.hit, -0.42f * side, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.4f}, {b.wind * 0.6f, 1.02f}, {b.wind, 1.24f}, {b.hit - 0.08f, 0.92f}, {b.hit, 1.55f, E::Out}, {b.recover, 1.4f}, {b.end, 0.4f}}),
         track(t, {{0, 0.1f}, {b.wind, -0.28f}, {b.hit - 0.08f, 0.58f}, {b.hit, 0.92f, E::Out}, {b.end, 0.1f}}),
         track(t, {{0, 0.7f}, {b.wind, 1.65f}, {b.hit, 0.22f, E::Out}, {b.end, 0.7f}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, 0.42f}, {b.hit, -0.46f, E::Out}, {b.recover, -0.32f}, {b.end, 0}});
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.16f}, {b.hit, -0.14f, E::Out}, {b.end, 0}});
    p.headPitch = track(t, {{0, 0}, {b.wind, 0.22f}, {b.hit, -0.1f, E::Out}, {b.end, 0}});
    p.spineRoll = 0.22f * side * bump(b.wind, b.wind + 0.08f, b.arrive, b.arrive + 0.12f, t);
    p.drop = 0.16f * bump(b.wind - 0.05f, b.wind + 0.05f, b.hit, b.recover, t);
    p.lunge = 0.1f * bump(b.wind, b.hit, b.recover, b.end, t);
    strideLegs(p, t, d, {.forward = 0.12f, .side = -side, .reach = 0.3f, .lift = 0.11f, .steps = 2, .first = side > 0 ? 0 : 1, .width = 0.1f});
}

void restorationBeacon(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float lift = std::max(b.wind + 0.05f, b.arrive - 0.1f);
    const float crouch = bump(0.0f, b.wind * 0.7f, b.wind, b.wind + 0.1f, t);
    const float hoist = bump(b.wind * 0.6f, lift, lift, b.hit, t);
    const float plant = bump(b.arrive - 0.08f, b.hit, b.recover, b.end, t);
    const float jolt = decayingShake(t, b.hit, 16.0f, 68.0f);
    armL(p, track(t, {{0, 0.4f}, {b.wind, 0.52f}, {lift, 1.65f}, {b.hit, 0.68f, E::In}, {b.recover, 0.66f}, {b.end, 0.4f}}) + 0.06f * jolt,
         track(t, {{0, 0.1f}, {b.wind, 0.38f}, {lift, 0.24f}, {b.hit, -0.22f, E::In}, {b.end, 0.1f}}),
         track(t, {{0, 0.7f}, {b.wind, 1.65f}, {lift, 0.45f}, {b.hit, 0.18f, E::In}, {b.end, 0.7f}}));
    armR(p, track(t, {{0, 0.6f}, {b.wind, 0.15f}, {lift, 1.85f}, {b.hit, 1.22f, E::In}, {b.recover, 1.48f}, {b.end, 0.6f}}) + 0.07f * jolt,
         track(t, {{0, -0.3f}, {b.wind, -0.82f}, {lift, -0.52f}, {b.hit, -0.28f, E::In}, {b.end, -0.3f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.35f}, {lift, 0.35f}, {b.hit, 0.42f, E::In}, {b.end, 0.8f}}),
         track(t, {{0, 0}, {b.wind, 0.55f}, {lift, 0.25f}, {b.hit, -0.48f, E::In}, {b.end, 0}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, -0.42f}, {lift, -0.26f}, {b.hit, 0.46f, E::In}, {b.recover, 0.36f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.wind, -0.16f}, {b.hit, 0.22f, E::In}, {b.recover, 0.16f}, {b.end, 0}});
    p.spinePitch = 0.38f * crouch - 0.16f * hoist + 0.64f * plant + 0.05f * jolt;
    p.headPitch = -0.18f * crouch - 0.16f * hoist - 0.12f * plant;
    p.drop = 0.28f * crouch + 0.42f * plant;
    p.lunge = 0.12f * plant;
    strideLegs(p, t, d, {.reach = 0.38f, .lift = 0.13f, .steps = 3, .first = 1, .width = 0.12f});
    p.footPitch[1] += 0.7f * plant * p.legOverride;
}

void emergencyWard(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float hop = arc(t, b.wind, b.arrive);
    const float jolt = decayingShake(t, b.hit, 15.0f, 62.0f);
    p.hop = 0.28f * hop;
    armR(p, track(t, {{0, 0.6f}, {b.wind, 1.35f}, {b.arrive - 0.06f, 1.12f}, {b.hit, 2.05f, E::Out}, {b.recover, 1.88f}, {b.end, 0.6f}}) + 0.06f * jolt,
         track(t, {{0, -0.3f}, {b.wind, -0.68f}, {b.hit, -0.78f, E::Out}, {b.recover, -0.62f}, {b.end, -0.3f}}),
         track(t, {{0, 0.7f}, {b.wind, 1.25f}, {b.hit, 0.22f, E::Out}, {b.end, 0.7f}}),
         track(t, {{0, 0}, {b.wind, 0.42f}, {b.hit, -0.52f, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.4f}, {b.wind, 1.62f, E::Out}, {b.arrive, 1.68f}, {b.recover, 1.52f}, {b.end, 0.4f}}),
         track(t, {{0, 0.1f}, {b.wind, 0.18f}, {b.hit, 0.95f, E::Out}, {b.recover, 0.78f}, {b.end, 0.1f}}),
         track(t, {{0, 0.7f}, {b.wind, 0.45f}, {b.hit, 0.2f, E::Out}, {b.end, 0.7f}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, -0.34f}, {b.arrive - 0.06f, -0.18f}, {b.hit, 0.36f, E::Out}, {b.recover, 0.24f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.wind, -0.14f}, {b.hit, 0.18f, E::Out}, {b.recover, 0.12f}, {b.end, 0}});
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.34f}, {b.wind + 0.08f, -0.26f, E::Out}, {b.arrive, 0.36f}, {b.recover, 0.14f}, {b.end, 0}}) + 0.04f * jolt;
    p.headPitch = track(t, {{0, 0}, {b.wind, 0.18f}, {b.wind + 0.08f, -0.22f, E::Out}, {b.hit, -0.12f}, {b.end, 0}});
    p.drop = track(t, {{0, 0}, {b.wind, 0.24f}, {b.wind + 0.08f, 0.0f}, {b.arrive, 0.12f}, {b.arrive + 0.06f, 0.32f, E::Out}, {b.end, 0}});
    p.legOverride = bump(b.wind - 0.05f, b.wind + 0.02f, b.arrive + 0.06f, b.recover + 0.1f, t);
    feet(p, 0.16f + 0.26f * hop, -0.3f + 0.22f * hop, 0.08f, -0.08f);
    p.footLift[0] = 0.22f * hop;
    p.footLift[1] = 0.14f * hop;
    p.footPitch[1] = 0.38f * bump(b.arrive - 0.05f, b.arrive, b.recover, b.end, t);
}

void lifelineProtocol(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float gather = bump(0.0f, b.wind * 0.65f, b.wind * 0.85f, b.wind + 0.08f, t);
    const float raised = bump(0.05f, b.wind, b.recover, b.end, t);
    const float beat = std::sin((t - b.wind) / 0.16f * TAU) * bump(b.wind, b.wind + 0.06f, b.arrive, b.recover, t);
    armR(p, lerpf(0.6f, 2.85f, raised) - 0.35f * gather + 0.08f * beat,
         lerpf(-0.3f, -0.2f, raised) - 0.25f * gather,
         lerpf(0.9f, 0.22f, raised) + 0.45f * gather,
         lerpf(0.0f, -0.45f, raised) + 0.1f * beat);
    armL(p, lerpf(0.4f, 1.32f, raised) + 0.05f * beat,
         lerpf(0.1f, 1.08f, raised) + 0.08f * beat,
         lerpf(0.7f, 0.32f, raised));
    p.spinePitch = 0.24f * gather - 0.24f * raised + 0.04f * beat;
    p.headPitch = 0.16f * gather - 0.32f * raised;
    p.chestYaw = -0.24f * gather + 0.28f * raised + 0.05f * beat;
    p.spineRoll = -0.12f * gather + 0.14f * raised;
    p.drop = 0.2f * gather + 0.08f * raised;
    strideLegs(p, t, d, {.reach = 0.38f, .lift = 0.12f, .steps = 5, .first = 0, .width = 0.12f});
}

void twinArc(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    bothArms(p, t, b);
    const float first = 0.24f, second = b.hit;
    armL(p, track(t, {{0, 0.6f}, {b.wind, 1.55f}, {first - 0.05f, 1.72f}, {first + 0.03f, 1.25f, E::Out}, {second, 0.38f}, {b.end, 0.5f}}),
         track(t, {{0, 0.3f}, {b.wind, 1.45f}, {first - 0.05f, 1.52f}, {first + 0.03f, -0.68f, E::Out}, {second, -0.35f}, {b.recover, 0.75f}, {b.end, 0.3f}}),
         track(t, {{0, 0.7f}, {b.wind, 1.15f}, {first, 0.14f}, {second, 0.75f}, {b.end, 0.7f}}));
    armR(p, track(t, {{0, 0.6f}, {first, 1.78f}, {second - 0.05f, 1.85f}, {second + 0.03f, 1.18f, E::Out}, {b.recover, 0.62f}, {b.end, 0.5f}}),
         track(t, {{0, -0.3f}, {first, -1.52f}, {second - 0.05f, -1.58f}, {second + 0.03f, 0.68f, E::Out}, {b.recover, 0.45f}, {b.end, -0.3f}}),
         track(t, {{0, 0.7f}, {first, 1.1f}, {second, 0.12f}, {b.recover, 0.55f}, {b.end, 0.7f}}),
         track(t, {{0, 0}, {first, -0.65f}, {second + 0.03f, 0.75f, E::Out}, {b.end, 0}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind, 0.82f}, {first + 0.03f, -0.78f, E::Out}, {second - 0.04f, -0.82f}, {second + 0.04f, 0.85f, E::Out}, {b.end, 0}});
    p.spinePitch = 0.38f * bump(0.0f, b.wind, b.recover, b.end, t);
    p.spineRoll = track(t, {{0, 0}, {first + 0.03f, -0.18f * side}, {second + 0.04f, 0.24f * side}, {b.end, 0}});
    p.headPitch = -0.16f * bump(0.0f, b.wind, b.recover, b.end, t);
    p.drop = 0.28f * bump(0.0f, b.wind, b.recover, b.end, t);
    strideLegs(p, t, d, {.forward = 0.88f, .side = -0.48f * side, .reach = 0.48f, .lift = 0.14f, .steps = 2, .first = side > 0 ? 0 : 1, .width = 0.05f});
}

void shadowstep(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float coil = bump(0.0f, b.wind, b.hit - 0.03f, b.hit + 0.03f, t);
    const float rip = bump(b.hit - 0.03f, b.hit + 0.04f, b.recover, b.end, t);
    armR(p, track(t, {{0, 0.5f}, {b.wind, 1.05f}, {b.hit - 0.02f, 2.25f}, {b.hit + 0.06f, 0.52f, E::Out}, {b.end, 0.5f}}),
         track(t, {{0, -0.3f}, {b.wind, 0.45f}, {b.hit - 0.02f, -0.95f}, {b.hit + 0.06f, -1.28f, E::Out}, {b.end, -0.3f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.35f}, {b.hit + 0.04f, 0.16f, E::Out}, {b.end, 0.8f}}),
         -0.55f * coil + 0.82f * rip);
    armL(p, track(t, {{0, 0.5f}, {b.wind, 1.05f}, {b.hit, 0.15f}, {b.hit + 0.06f, -0.68f, E::Out}, {b.end, 0.4f}}),
         track(t, {{0, 0.3f}, {b.wind, -0.45f}, {b.hit + 0.06f, 1.15f, E::Out}, {b.end, 0.3f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.3f}, {b.hit + 0.05f, 0.22f, E::Out}, {b.end, 0.8f}}));
    p.chestYaw = -0.82f * coil + 0.96f * rip;
    p.spineRoll = -0.18f * coil + 0.24f * rip;
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.68f}, {b.hit, 0.58f}, {b.recover, 0.32f}, {b.end, 0}});
    p.drop = track(t, {{0, 0}, {b.wind, 0.38f}, {b.hit, 0.34f}, {b.recover, 0.2f}, {b.end, 0}});
    p.headPitch = -0.34f * bump(0.0f, b.wind, b.hit, b.recover, t);
    p.legOverride = bump(0.0f, b.wind * 0.7f, b.recover - 0.05f, b.end, t);
    feet(p, 0.46f, -0.5f, 0.08f, -0.08f);
    p.footPitch[1] = 0.6f;
}

void whirlwind(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    bothArms(p, t, b);
    const float turnFrom = b.wind - 0.05f, turnTo = b.arrive + 0.06f;
    const float coil = bump(0.0f, turnFrom * 0.6f, turnFrom, b.wind + 0.04f, t);
    const float out = bump(0.0f, turnFrom, turnTo, b.end - 0.03f, t);
    const float bank = bump(turnFrom, b.wind + 0.08f, b.arrive - 0.04f, turnTo, t);
    armR(p, lerpf(0.6f, 1.65f, out) - 0.25f * coil, -0.2f + 0.5f * coil - 1.42f * out, lerpf(0.8f, 0.16f, out) + 0.5f * coil, -0.68f * out);
    armL(p, lerpf(0.6f, 1.32f, out) - 0.25f * coil, 0.2f - 0.5f * coil + 1.42f * out, lerpf(0.8f, 0.2f, out) + 0.5f * coil);
    p.chestYaw = track(t, {{0, 0}, {turnFrom, -0.78f * side}, {turnTo, 0.55f * side}, {b.end, 0}});
    constexpr float SECONDS_PER_TURN = 0.31f;
    const float turns = std::max(2.0f, std::round((turnTo - turnFrom) / SECONDS_PER_TURN));
    p.spin = track(t, {{0, 0}, {turnFrom, 0.16f * side}, {turnTo, -side * turns * TAU, E::Smooth}});
    p.spinePitch = 0.32f * out;
    p.spineRoll = 0.28f * side * bank;
    p.headPitch = -0.18f * out;
    p.drop = 0.24f * out + 0.08f * coil;
    p.legOverride = bump(turnFrom - 0.05f, turnFrom, turnTo, turnTo + 0.12f, t);
    const float pivot = bump(turnFrom, b.wind + 0.04f, b.arrive, turnTo, t);
    feet(p, 0.2f * pivot, -0.2f * pivot, 0.1f, -0.1f);
    p.footLift[0] = 0.08f * pivot * (0.5f + 0.5f * std::sin(t * 30.0f));
    p.footLift[1] = 0.08f * pivot * (0.5f - 0.5f * std::sin(t * 30.0f));
}

void phantomGuard(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    bothArms(p, t, b);
    const float slash = d.markers[size_t(d.markerCount - 1)].time;
    const float crossed = bump(-0.05f, 0.05f, slash - 0.08f, slash, t);
    const float riposte = bump(slash - 0.02f, slash + 0.04f, b.recover, b.end, t);
    armR(p, track(t, {{0, 1.2f}, {0.05f, 1.48f}, {slash - 0.06f, 1.54f}, {slash + 0.03f, 2.25f, E::Out}, {b.recover, 1.92f}, {b.end, 0.5f}}),
         lerpf(-1.25f, 0.34f, crossed), lerpf(0.18f, 1.42f, crossed), 0.72f * crossed - 0.65f * riposte);
    armL(p, track(t, {{0, 1.2f}, {0.05f, 1.44f}, {slash - 0.06f, 1.46f}, {slash + 0.03f, 1.88f, E::Out}, {b.recover, 1.58f}, {b.end, 0.5f}}),
         lerpf(1.25f, -0.34f, crossed), lerpf(0.18f, 1.42f, crossed));
    p.chestYaw = track(t, {{0, 0}, {b.arrive, -0.42f * side}, {slash + 0.04f, 0.58f * side, E::Out}, {b.end, 0}});
    p.spinePitch = 0.28f * crossed - 0.24f * riposte;
    p.spineRoll = 0.24f * side * bump(b.wind, b.wind + 0.05f, b.arrive - 0.04f, b.arrive + 0.08f, t) - 0.16f * side * riposte;
    p.headPitch = -0.14f * crossed - 0.1f * riposte;
    p.drop = 0.3f * bump(0.0f, 0.05f, slash, b.end, t);
    strideLegs(p, t, d, {.forward = 0, .side = -side, .reach = 0.34f, .lift = 0.1f, .steps = 2, .first = side > 0 ? 0 : 1, .width = 0.12f});
}

void eclipseDance(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    bothArms(p, t, b);
    const float dance = bump(b.wind - 0.06f, b.wind, b.arrive, b.hit, t);
    constexpr float FIRST_JUMP = 0.25f, JUMP_EVERY = 0.15f;
    const float beat = (t - FIRST_JUMP) / JUMP_EVERY;
    const float swing = std::sin(beat * mm::PI);
    const float finish = bump(b.hit - 0.08f, b.hit, b.recover, b.end, t);
    const float snap = 0.18f + 0.45f * (1.0f - std::abs(swing)) * dance;
    armR(p, lerpf(track(t, {{0, 0.5f}, {b.wind, 1.95f}, {b.end, 0.5f}}), 1.52f + 0.78f * swing, dance) * (1.0f - finish) + 0.28f * finish,
         lerpf(lerpf(-0.3f, -0.78f + 0.92f * swing, dance), -1.32f, finish), lerpf(snap, 0.16f, finish), -0.58f * swing * dance - 0.6f * finish);
    armL(p, lerpf(track(t, {{0, 0.5f}, {b.wind, 1.95f}, {b.end, 0.5f}}), 1.52f - 0.78f * swing, dance) * (1.0f - finish) + 0.28f * finish,
         lerpf(lerpf(0.3f, 0.78f + 0.92f * swing, dance), 1.32f, finish), lerpf(snap, 0.16f, finish));
    p.chestYaw = 0.72f * swing * dance;
    p.spineRoll = 0.26f * swing * dance;
    p.spin = track(t, {{0, 0}, {b.wind, 0}, {b.arrive, -side * 2.0f * TAU, E::Smooth}});
    p.hop = 0.32f * arc(t, b.wind, b.wind + 0.3f) + 0.46f * arc(t, b.arrive - 0.25f, b.hit);
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.44f}, {b.hit - 0.08f, -0.06f}, {b.hit, 0.66f, E::In}, {b.recover, 0.52f}, {b.end, 0}});
    p.headPitch = -0.22f * dance - 0.18f * finish;
    p.drop = 0.32f * bump(0.0f, b.wind - 0.05f, b.wind - 0.02f, b.wind + 0.05f, t) + 0.4f * finish;
    p.legOverride = bump(b.wind - 0.1f, b.wind, b.recover, b.end, t);
    const float leap = std::clamp(p.hop / 0.46f, 0.0f, 1.0f);
    feet(p, 0.24f + 0.18f * swing * dance, -0.28f - 0.18f * swing * dance, 0.12f, -0.12f);
    p.footLift[0] = 0.26f * leap;
    p.footLift[1] = 0.38f * leap;
    p.footPitch[1] = 0.55f * leap;
}

void leftHandLetsGo(SkillPose& p, float t, float from, float to, float end) {
    if (t < from || t >= to) return;
    p.rifleGrip = false;
    p.leftWeight = bump(from, from + 0.07f, to, end, t);
}

void aetherPulse(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    rifleHeld(p, t, 0.0f, b.end - 0.05f);
    const float held = d.charge.active() ? d.charge.at : b.wind;
    const float kick = recoilKick(t - b.hit), jolt = decayingShake(t, b.hit, 14.0f, 58.0f);
    const float braced = bump(0.0f, held, b.hit, b.end, t);
    p.recoil = 2.0f * kick;
    p.scope = bump(0.0f, held, b.recover, b.end, t);
    p.chestYaw = track(t, {{0, 0}, {held, -0.1f}, {b.hit - 0.08f, -0.26f}, {b.hit, 0.02f, E::Out}, {b.hit + 0.07f, 0.4f, E::Out}, {b.recover, 0.2f}, {b.end, 0}});
    p.spineRoll = 0.22f * side * bump(held, b.wind + 0.05f, b.arrive, b.arrive + 0.1f, t) + 0.05f * jolt;
    p.spinePitch = track(t, {{0, 0}, {held, 0.2f}, {b.hit, 0.3f}, {b.hit + 0.06f, -0.16f, E::Out}, {b.recover, 0.08f}, {b.end, 0}}) + 0.05f * jolt;
    p.headPitch = 0.1f * braced - 0.12f * kick;
    p.riflePitch = track(t, {{0, 0}, {held, 0}, {b.hit - 0.08f, -0.2f}, {b.hit - 0.01f, 0, E::Out}, {b.hit + 0.06f, 0.06f, E::Out}, {b.recover, 0.02f}, {b.end, 0}});
    p.drop = 0.2f * braced + 0.12f * bump(b.hit, b.hit + 0.06f, b.hit + 0.1f, b.end, t);
    p.lunge = track(t, {{0, 0}, {b.hit, 0.07f}, {b.hit + 0.06f, -0.14f, E::Out}, {b.recover, -0.05f}, {b.end, 0}});
    strideLegs(p, t, d, {.forward = 0, .side = -side, .reach = 0.36f, .lift = 0.12f, .steps = 2, .first = side > 0 ? 0 : 1, .width = 0.14f});
    p.legOverride *= track(t, {{held, 0}, {held + 0.06f, 1}});
}

void powderMine(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float draw = bump(0.0f, b.wind, b.wind + 0.05f, b.arrive, t), set = bump(b.arrive - 0.1f, b.hit, b.recover, b.end, t);
    const float jolt = decayingShake(t, b.hit, 16.0f, 64.0f);
    armL(p, track(t, {{0, 0.5f}, {b.wind, -0.35f}, {b.arrive - 0.1f, 2.15f, E::Out}, {b.hit, 0.72f, E::In}, {b.recover, 0.85f}, {b.end, 0.4f}}) + 0.06f * jolt,
         track(t, {{0, 0.1f}, {b.wind, 0.42f}, {b.arrive - 0.1f, 0.5f}, {b.hit, -0.12f, E::In}, {b.end, 0.1f}}),
         track(t, {{0, 0.8f}, {b.wind, 1.75f}, {b.arrive - 0.1f, 0.85f}, {b.hit, 0.1f, E::In}, {b.recover, 0.5f}, {b.end, 0.7f}}));
    armR(p, track(t, {{0, 0.4f}, {b.wind, 0.55f}, {b.arrive - 0.1f, 0.1f}, {b.hit, -0.62f, E::In}, {b.recover, -0.4f}, {b.end, 0.4f}}),
         track(t, {{0, -0.45f}, {b.wind, -0.3f}, {b.hit, -0.95f, E::In}, {b.recover, -0.8f}, {b.end, -0.45f}}),
         track(t, {{0, 1.2f}, {b.hit, 0.55f, E::In}, {b.recover, 0.7f}, {b.end, 1.2f}}), 0.4f);
    p.chestYaw = track(t, {{0, 0}, {b.wind, 0.62f}, {b.arrive - 0.1f, 0.5f}, {b.hit, -0.68f, E::In}, {b.recover, -0.45f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.wind, 0.12f}, {b.hit, -0.2f, E::In}, {b.recover, -0.12f}, {b.end, 0}});
    p.spinePitch = 0.18f * draw + 0.62f * set + 0.05f * jolt;
    p.headPitch = 0.2f * draw - 0.24f * set;
    p.riflePitch = 0.62f * set;
    p.drop = 0.2f * draw + 0.44f * set;
    p.lunge = 0.1f * set;
    strideLegs(p, t, d, {.reach = 0.42f, .lift = 0.15f, .steps = 2, .first = 1, .width = 0.08f});
    p.footPitch[1] += 0.8f * set * p.legOverride;
}

void scatterShot(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    rifleHeld(p, t, 0.0f, b.end - 0.06f);
    const float kick = recoilKick(t - b.hit), flight = arc(t, b.wind, b.arrive);
    const float loaded = bump(0.0f, 0.08f, b.hit - 0.01f, b.hit + 0.03f, t), landed = bump(b.arrive - 0.03f, b.arrive + 0.04f, b.recover, b.end, t);
    const float jolt = decayingShake(t, b.arrive, 15.0f, 60.0f);
    p.recoil = 3.0f * kick;
    p.scope = bump(0.0f, 0.07f, b.hit + 0.02f, b.hit + 0.1f, t);
    p.chestYaw = track(t, {{0, 0}, {0.08f, -0.42f}, {b.hit, 0, E::In}, {b.hit + 0.09f, 0.66f, E::Out}, {b.arrive, 0.42f}, {b.recover, 0.26f}, {b.end, 0}});
    p.spinePitch = 0.36f * loaded - 0.42f * kick - 0.3f * flight + 0.42f * landed + 0.05f * jolt;
    p.pelvisPitch = -0.26f * flight + 0.1f * landed;
    p.spineRoll = 0.16f * flight - 0.14f * landed;
    p.headPitch = 0.2f * flight - 0.26f * landed;
    p.riflePitch = -0.14f * loaded + 0.12f * bump(b.hit + 0.04f, b.hit + 0.12f, b.hit + 0.14f, b.arrive, t);
    p.hop = 0.34f * flight;
    p.drop = 0.3f * loaded + 0.42f * landed;
    p.lunge = track(t, {{0, 0}, {b.hit, 0.08f}, {b.hit + 0.05f, -0.1f, E::Out}, {b.arrive, 0}, {b.end, 0}});
    leftHandLetsGo(p, t, b.hit + 0.1f, b.recover, b.end - 0.04f);
    armL(p, track(t, {{0, 1.0f}, {b.hit + 0.1f, 1.0f}, {b.arrive - 0.06f, 1.7f}, {b.arrive + 0.05f, 0.45f, E::In}, {b.recover, 0.55f}, {b.end, 1.0f}}),
         track(t, {{0, 0.2f}, {b.arrive - 0.06f, 1.2f, E::Out}, {b.arrive + 0.05f, 0.85f, E::In}, {b.end, 0.2f}}), track(t, {{0, 0.9f}, {b.arrive - 0.06f, 0.25f}, {b.recover, 0.2f}, {b.end, 0.9f}}));
    p.legOverride = bump(0.02f, 0.08f, b.arrive + 0.06f, b.end - 0.02f, t);
    feet(p, 0.3f + 0.3f * flight + 0.16f * landed, -0.32f + 0.2f * flight - 0.12f * landed, 0.1f + 0.05f * landed, -0.1f - 0.05f * landed);
    p.footLift[0] = 0.32f * flight;
    p.footLift[1] = 0.18f * flight;
    p.footPitch[0] = -0.35f * flight;
    p.footPitch[1] = 0.5f * landed;
}

/** The hero stands against the rope and hauls the catch in, hand over hand, instead of flying along it. */
void haulIn(SkillPose& p, float t, const Beats& b) {
    bothArms(p, t, b);
    const float braced = bump(b.wind - 0.05f, b.wind + 0.06f, b.arrive - 0.02f, b.end, t), heave = braced * (0.5f + 0.5f * std::sin((t - b.wind) * 17.0f)), landed = bump(b.arrive - 0.05f, b.hit, b.hit + 0.05f, b.end, t);
    armL(p, track(t, {{0, 0.3f}, {0.07f, -0.9f}, {0.14f, 1.68f, E::Out}, {b.arrive, 1.3f}, {b.recover, 0.7f}, {b.end, 0.4f}}) - 0.5f * heave, track(t, {{0, 0.1f}, {0.07f, 0.55f}, {0.14f, 0.05f, E::Out}, {b.end, 0.1f}}), 0.1f + 1.15f * heave);
    armR(p, lerpf(0.3f, 1.4f - 0.5f * (braced - heave), braced), lerpf(-0.4f, -0.12f, braced), lerpf(0.9f, 0.2f + 1.1f * (braced - heave), braced), 0.3f);
    p.chestYaw = track(t, {{0, 0}, {0.07f, 0.72f}, {0.14f, -0.55f, E::Out}, {b.wind + 0.08f, 0.1f}, {b.arrive, 0.1f}, {b.hit, 0.5f, E::Out}, {b.end, 0}}) + 0.5f * (heave - 0.5f * braced);
    p.spinePitch = 0.2f * bump(0.0f, 0.08f, b.wind - 0.05f, b.wind, t) - 0.46f * braced - 0.12f * heave + 0.3f * landed;
    p.spineRoll = 0.16f * (heave - 0.5f * braced);
    p.pelvisPitch = -0.14f * braced;
    p.headPitch = 0.26f * braced;
    p.drop = 0.16f * bump(0.0f, 0.1f, b.wind - 0.02f, b.wind + 0.03f, t) + 0.36f * braced + 0.05f * heave;
    p.lunge = -0.1f * braced - 0.05f * heave;
    p.legOverride = bump(b.wind - 0.06f, b.wind + 0.05f, b.hit + 0.04f, b.end - 0.03f, t);
    feet(p, 0.48f, -0.36f, 0.14f, -0.14f);
    p.footPitch[0] = -0.28f * braced;
}

void grappleHook(SkillPose& p, float t, const Def& d, float side) {
    const Beats b(d);
    if (side < 0) return haulIn(p, t, b);
    bothArms(p, t, b);
    const float flight = bump(b.wind, b.wind + 0.08f, b.arrive - 0.14f, b.arrive - 0.02f, t), brace = bump(b.arrive - 0.16f, b.arrive - 0.05f, b.arrive - 0.02f, b.hit + 0.03f, t);
    const float land = bump(b.arrive - 0.03f, b.hit + 0.02f, b.hit + 0.05f, b.end, t), throwing = bump(0.0f, 0.08f, b.wind - 0.02f, b.wind + 0.04f, t);
    const float jolt = decayingShake(t, b.hit, 15.0f, 62.0f);
    armL(p, track(t, {{0, 0.3f}, {0.07f, -0.95f}, {0.14f, 1.72f, E::Out}, {b.wind + 0.1f, 2.3f}, {b.arrive - 0.14f, 2.2f}, {b.arrive, 1.2f}, {b.hit + 0.04f, 0.55f, E::In}, {b.end, 0.4f}}),
         track(t, {{0, 0.1f}, {0.07f, 0.6f}, {0.14f, 0.05f, E::Out}, {b.arrive - 0.1f, 0.1f}, {b.hit + 0.04f, 0.7f, E::Out}, {b.end, 0.1f}}),
         track(t, {{0, 0.6f}, {0.07f, 1.6f}, {0.14f, 0.05f}, {b.arrive - 0.14f, 0.2f}, {b.arrive, 0.7f}, {b.end, 0.6f}}));
    armR(p, track(t, {{0, 0.3f}, {0.14f, 0.1f}, {b.wind + 0.1f, -0.85f}, {b.arrive - 0.12f, -0.75f}, {b.hit + 0.04f, -0.5f}, {b.end, 0.3f}}), track(t, {{0, -0.4f}, {b.wind + 0.1f, -0.5f}, {b.hit + 0.04f, -1.0f, E::Out}, {b.end, -0.4f}}),
         track(t, {{0, 0.9f}, {b.wind + 0.1f, 0.3f}, {b.hit, 0.45f}, {b.end, 0.9f}}), 0.3f);
    p.chestYaw = track(t, {{0, 0}, {0.07f, 0.75f}, {0.14f, -0.62f, E::Out}, {b.wind + 0.1f, -0.48f}, {b.arrive - 0.1f, -0.4f}, {b.hit + 0.02f, 0.45f, E::Out}, {b.recover, 0.3f}, {b.end, 0}});
    p.pelvisPitch = 0.42f * flight - 0.3f * brace;
    p.spinePitch = 0.24f * throwing + 0.34f * flight - 0.1f * brace + 0.52f * land + 0.05f * jolt;
    p.spineRoll = -0.16f * flight + 0.14f * land;
    p.headPitch = -0.5f * flight - 0.2f * land;
    p.drop = 0.2f * throwing + 0.44f * land;
    p.legOverride = bump(b.wind - 0.04f, b.wind + 0.05f, b.hit + 0.04f, b.end - 0.04f, t);
    feet(p, lerpf(0.26f, -0.32f, flight) + 0.24f * brace, lerpf(-0.32f, -0.6f, flight) + 0.4f * brace, 0.09f, -0.09f);
    p.footLift[0] = 0.4f * flight + 0.24f * brace;
    p.footLift[1] = 0.2f * flight + 0.14f * brace;
    p.footPitch[0] = 0.65f * flight - 0.3f * brace;
    p.footPitch[1] = 0.75f * flight + 0.45f * land;
}

/** A flare from the knee straight into the sky, then the free arm brings the bombs down on the target. */
void airStrike(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    rifleHeld(p, t, 0.0f, b.end - 0.06f);
    const float kick = recoilKick(t - b.hit), jolt = decayingShake(t, b.hit, 14.0f, 58.0f);
    const float command = b.hit + 0.17f, coil = bump(0.0f, b.wind, b.wind + 0.06f, b.arrive, t), aloft = bump(b.wind, b.arrive, b.hit + 0.05f, command, t), called = bump(command - 0.07f, command + 0.02f, b.recover + 0.06f, b.end, t);
    p.riflePitch = -0.45f * coil + 1.12f * aloft + 0.1f * called;
    p.recoil = 3.0f * kick;
    p.chestYaw = track(t, {{0, 0}, {b.wind + 0.04f, -0.5f}, {b.arrive, 0.06f, E::Out}, {b.hit, 0}, {command - 0.05f, 0.36f}, {command + 0.03f, -0.46f, E::Out}, {b.recover + 0.06f, -0.38f}, {b.end, 0}});
    p.spinePitch = 0.34f * coil - 0.34f * aloft + 0.12f * kick + 0.3f * called + 0.05f * jolt;
    p.spineRoll = -0.1f * coil + 0.12f * aloft - 0.1f * called;
    p.headPitch = 0.12f * coil - 0.4f * aloft - 0.16f * called;
    p.drop = 0.26f * coil + 0.2f * aloft + 0.12f * kick + 0.24f * called;
    p.lunge = -0.1f * aloft + 0.14f * called;
    leftHandLetsGo(p, t, b.hit + 0.05f, b.recover + 0.08f, b.end - 0.05f);
    armL(p, track(t, {{0, 1.0f}, {b.hit + 0.05f, 1.2f}, {command - 0.03f, 2.75f, E::Out}, {command + 0.04f, 1.5f, E::In}, {b.recover + 0.08f, 1.45f}, {b.end, 1.0f}}),
         track(t, {{0, 0.1f}, {command - 0.03f, 0.4f}, {command + 0.04f, 0.06f, E::In}, {b.end, 0.1f}}), track(t, {{0, 0.9f}, {command - 0.03f, 0.5f}, {command + 0.04f, 0.06f, E::In}, {b.recover + 0.08f, 0.1f}, {b.end, 0.9f}}));
    p.legOverride = bump(0.0f, b.wind + 0.05f, b.recover + 0.08f, b.end - 0.02f, t);
    feet(p, 0.3f + 0.08f * called, -0.34f, 0.12f, -0.12f);
    p.footPitch[1] = 0.55f * std::max(aloft, called);
}

void greatArc(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float charge = bump(0.05f, b.wind * 0.75f, b.wind, b.hit, t), after = b.hit + 0.13f;
    const float tremble = charge * 0.022f * std::sin(t * 58.0f);
    armR(p, track(t, {{0, 0.5f}, {b.wind * 0.75f, 1.2f}, {b.wind, 1.32f}, {b.hit, 1.48f, E::In}, {after, 0.92f, E::Out}, {b.recover, 0.68f}, {b.end, 0.5f}}) + tremble,
         track(t, {{0, -0.2f}, {b.wind * 0.75f, -1.32f}, {b.wind, -1.48f}, {b.hit, 0.42f, E::In}, {after, 0.88f, E::Out}, {b.recover, 0.48f}, {b.end, -0.2f}}),
         track(t, {{0, 0.85f}, {b.wind, 1.35f}, {b.hit, 0.1f, E::In}, {b.recover, 0.48f}, {b.end, 0.85f}}),
         track(t, {{0, 0}, {b.wind, -0.55f}, {b.hit, 0.75f, E::In}, {after, 0.9f, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.65f}, {b.wind, 1.26f}, {b.hit, 1.32f, E::In}, {after, 0.78f}, {b.end, 0.65f}}),
         track(t, {{0, -0.2f}, {b.wind, -0.82f}, {b.hit, 0.18f, E::In}, {after, 0.55f}, {b.end, -0.2f}}),
         track(t, {{0, 0.95f}, {b.wind, 1.15f}, {b.hit, 0.45f, E::In}, {b.end, 0.95f}}));
    p.chestYaw = track(t, {{0, 0}, {b.wind * 0.75f, -1.02f}, {b.wind, -1.18f}, {b.hit, 0.72f, E::In}, {after, 1.14f, E::Out}, {b.recover, 0.72f}, {b.end, 0}});
    p.spineRoll = track(t, {{0, 0}, {b.wind, -0.18f}, {b.hit, 0.14f, E::In}, {after, 0.22f, E::Out}, {b.recover, 0.1f}, {b.end, 0}});
    p.spinePitch = 0.28f * charge + track(t, {{0, 0}, {b.wind, 0}, {b.hit, 0.34f, E::In}, {b.recover, 0.22f}, {b.end, 0}});
    p.headPitch = -0.16f * charge - 0.14f * bump(b.wind, b.hit, b.recover, b.end, t);
    p.drop = 0.24f * charge + 0.22f * bump(b.wind, b.hit, b.recover, b.end, t);
    p.lunge = track(t, {{0, 0}, {b.wind, -0.14f}, {b.hit, 0.22f, E::In}, {b.recover, 0.12f}, {b.end, 0}});
    strideLegs(p, t, d, {.reach = 0.56f, .lift = 0.11f, .steps = 2, .first = 1, .width = 0.1f});
}

/** Gathers with the blade upright before the chest, then flings both arms wide open as the spirit rises around the body. */
void steamMoon(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float gather = bump(0.04f, b.arrive - 0.06f, b.hit - 0.04f, b.hit + 0.04f, t);
    const float open = track(t, {{0, 0}, {b.hit - 0.05f, 0}, {b.hit + 0.08f, 1.0f, E::Out}, {b.recover + 0.1f, 0.92f}, {b.end, 0}});
    // Note: R_OUT negative = right arm outward to the right; L_OUT positive = left arm outward to the left.
    armR(p, 0.5f + 0.98f * gather + 0.25f * open, -0.2f + 0.44f * gather - 1.15f * open, 0.85f + 0.65f * gather - 0.58f * open, 1.1f * gather - 0.55f * open);
    armL(p, 0.65f + 0.78f * gather + 0.2f * open, -0.2f - 0.04f * gather + 1.38f * open, 0.95f + 0.6f * gather - 0.68f * open);
    p.offhandFree = open;
    p.chestYaw = -0.22f * gather + 0.08f * open;
    p.spinePitch = 0.28f * gather - 0.28f * open;
    p.headPitch = 0.14f * gather - 0.22f * open;
    p.drop = 0.2f * gather + 0.1f * open;
}

/** Holds the blade coiled across the body; on parry or release whips the odachi wide outward in a forceful counter-sweep. */
void ironStance(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    const float release = b.recover - PARRY_RELEASE;
    p.rightWeight = p.leftWeight = envelope(t, b.end, 0.07f, 0.24f);
    const float held = track(t, {{0, 0}, {0.14f, 1.12f, E::Out}, {0.24f, 1.0f}, {b.recover, 1.0f}, {b.end, 0}}), breathing = 0.022f * std::sin(t * 3.4f) * held;
    const float thrown = track(t, {{0, 0}, {release, 0}, {release + 0.09f, 1.0f, E::Out}, {b.recover, 0.84f}, {b.end, 0}});
    armR(p, lerpf(0.5f, 1.46f, held) + breathing - 0.28f * thrown, lerpf(-0.2f, 0.28f, held) - 1.38f * thrown, lerpf(0.85f, 1.42f, held) - 1.18f * thrown, 1.35f * held * (1.0f - thrown) - 0.6f * thrown);
    armL(p, lerpf(0.65f, 1.52f, held) + breathing - 0.35f * thrown, lerpf(-0.2f, -0.12f, held) + 0.92f * thrown, lerpf(0.95f, 1.12f, held) - 0.72f * thrown);
    p.offhandFree = thrown;
    p.chestYaw = -0.44f * held + 1.02f * thrown;
    p.spineRoll = -0.1f * held + 0.28f * thrown;
    p.spinePitch = 0.18f * held - breathing + 0.14f * thrown;
    p.headPitch = -0.1f * held - 0.06f * thrown;
    p.drop = 0.16f * held - 0.5f * breathing + 0.12f * thrown;
    if (d.motion.distance >= 1) strideLegs(p, t, d, {.reach = 0.24f, .lift = 0.06f, .steps = 2, .first = 1, .width = 0.12f});
}

void cloudPath(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    const float run = bump(b.wind - 0.05f, b.wind + 0.05f, b.arrive - 0.06f, b.arrive + 0.04f, t), stop = bump(b.arrive - 0.05f, b.arrive + 0.05f, b.recover, b.end, t);
    armR(p, track(t, {{0, 0.5f}, {b.wind, -0.34f}, {b.arrive - 0.08f, -0.5f}, {b.arrive + 0.05f, 1.38f, E::Out}, {b.end, 0.5f}}),
         track(t, {{0, -0.2f}, {b.wind, -0.58f}, {b.arrive - 0.08f, -1.24f}, {b.arrive + 0.05f, 0.96f, E::Out}, {b.end, -0.2f}}),
         track(t, {{0, 0.85f}, {b.wind, 0.58f}, {b.arrive, 0.14f}, {b.end, 0.85f}}),
         track(t, {{0, 0}, {b.wind, -0.5f}, {b.arrive + 0.05f, 0.88f, E::Out}, {b.end, 0}}));
    armL(p, track(t, {{0, 0.65f}, {b.wind, 0.42f}, {b.arrive - 0.08f, 0.36f}, {b.arrive + 0.05f, 1.26f, E::Out}, {b.end, 0.65f}}),
         track(t, {{0, -0.2f}, {b.wind, -0.35f}, {b.arrive - 0.08f, -0.45f}, {b.arrive + 0.05f, 0.25f, E::Out}, {b.end, -0.2f}}),
         track(t, {{0, 0.9f}, {b.wind, 1.05f}, {b.arrive + 0.05f, 0.42f, E::Out}, {b.end, 0.9f}}));
    p.spinePitch = 0.66f * run - 0.06f * stop;
    p.pelvisPitch = 0.2f * run;
    p.spineRoll = -0.16f * run + 0.24f * stop;
    p.headPitch = -0.38f * run;
    p.chestYaw = track(t, {{0, 0}, {b.wind, -0.72f}, {b.arrive - 0.06f, -1.04f}, {b.arrive + 0.05f, 1.12f, E::Out}, {b.end, 0}});
    p.drop = 0.25f * run + 0.28f * stop;
    strideLegs(p, t, d, {.reach = 0.56f, .lift = 0.2f, .steps = 3, .first = 1, .width = 0.04f});
}

/** -1 wound up to the right .. +1 swung through to the left; every cut of the flurry starts where the last one ended. */
float flurrySwing(float t, const Def& d, int& cuts) {
    constexpr float THROUGH = 0.05f;
    float from = 0, side = -1, swing = track(t, {{0, 0}, {d.motion.start, -0.4f}, {d.impact - 0.06f, -1.0f}});
    cuts = 0;
    for (int i = 0; i < d.markerCount; ++i) {
        const AbilityMarker& m = d.markers[size_t(i)];
        if (m.cue != AbilityCue::Strike || m.recast || m.scale > 1) continue;
        const float begins = cuts == 0 ? m.time - 0.06f : from, ends = m.time + THROUGH;
        if (t < begins) break;
        swing = lerpf(side, -side, ease(E::Smooth, std::clamp((t - begins) / (ends - begins), 0.0f, 1.0f)));
        side = -side, from = ends, ++cuts;
    }
    return swing;
}

void skySeal(SkillPose& p, float t, const Def& d, float) {
    const Beats b(d);
    bothArms(p, t, b);
    float finish = b.arrive;
    for (int i = 0; i < d.markerCount; ++i)
        if (d.markers[size_t(i)].cue == AbilityCue::Strike && d.markers[size_t(i)].scale > 1) finish = d.markers[size_t(i)].time;
    int cuts = 0;
    const float last = bump(finish - 0.2f, finish - 0.12f, b.recover, b.end, t), swing = flurrySwing(t, d, cuts) * (1.0f - last), open = 1.0f - swing * swing;
    const float raised = track(t, {{0, 0}, {finish - 0.2f, 0}, {finish - 0.06f, 1.12f, E::Out}, {finish + 0.03f, -0.95f, E::In}, {b.recover, -0.62f}, {b.end, 0}});
    const float slant = cuts % 3 == 1 ? 0.48f : cuts % 3 == 2 ? -0.44f : 0.0f;
    const float air = bump(b.wind, b.wind + 0.1f, b.arrive - 0.08f, b.arrive, t), flurry = bump(b.wind, b.hit, finish, b.end, t);
    armR(p, lerpf(0.5f, 1.38f + slant * swing, flurry) + 1.22f * raised, lerpf(-0.2f, 1.16f * swing - 0.28f, flurry) * (1.0f - last),
         lerpf(0.85f, 0.92f - 0.82f * open, flurry) * (1.0f - 0.7f * last), 0.65f * swing * flurry * (1.0f - last));
    armL(p, lerpf(0.65f, 1.32f + slant * swing, flurry) + 1.12f * raised, lerpf(-0.2f, 0.68f * swing - 0.1f, flurry) * (1.0f - last), lerpf(0.95f, 1.0f - 0.42f * open, flurry));
    p.chestYaw = 1.18f * swing * flurry;
    p.spineRoll = 0.26f * slant * swing + 0.14f * swing * flurry;
    p.spinePitch = track(t, {{0, 0}, {b.wind, 0.42f}, {b.hit, -0.14f}, {finish - 0.2f, 0.05f}, {finish - 0.06f, -0.48f, E::Out}, {finish + 0.04f, 0.66f, E::In}, {b.recover, 0.52f}, {b.end, 0}}) + 0.12f * open * flurry * (1.0f - last);
    p.headPitch = -0.14f * flurry + 0.22f * last;
    p.drop = track(t, {{0, 0}, {b.wind - 0.05f, 0.38f}, {b.wind + 0.06f, 0}, {b.arrive - 0.02f, 0}, {b.arrive + 0.05f, 0.45f, E::Out}, {b.recover + 0.08f, 0.32f}, {b.end, 0}});
    p.legOverride = bump(b.wind - 0.05f, b.wind + 0.03f, b.recover, b.end, t);
    feet(p, 0.32f + 0.11f * swing, -0.36f - 0.11f * swing, 0.15f, -0.15f);
    p.footLift[0] = (0.36f + 0.09f * std::max(0.0f, swing) + 0.12f * std::max(0.0f, raised)) * air;
    p.footLift[1] = (0.18f + 0.09f * std::max(0.0f, -swing) + 0.1f * std::max(0.0f, raised)) * air;
    p.footPitch[0] = 0.35f * air;
    p.footPitch[1] = 0.72f * air;
}

using PoseFn = void (*)(SkillPose&, float, const Def&, float side);

PoseFn poseFunction(AbilityId id) {
    switch (id) {
        case AbilityId::PistonStrike: return pistonStrike;
        case AbilityId::IronBastion: return ironBastion;
        case AbilityId::SteamCharge: return steamCharge;
        case AbilityId::SeismicHammer: return seismicHammer;
        case AbilityId::FortressProtocol: return fortressProtocol;
        case AbilityId::LanternPulse: return lanternPulse;
        case AbilityId::AetherInfusion: return aetherInfusion;
        case AbilityId::RestorationBeacon: return restorationBeacon;
        case AbilityId::EmergencyWard: return emergencyWard;
        case AbilityId::LifelineProtocol: return lifelineProtocol;
        case AbilityId::TwinArc: return twinArc;
        case AbilityId::Shadowstep: return shadowstep;
        case AbilityId::Whirlwind: return whirlwind;
        case AbilityId::PhantomGuard: return phantomGuard;
        case AbilityId::EclipseDance: return eclipseDance;
        case AbilityId::AetherPulse: return aetherPulse;
        case AbilityId::PowderMine: return powderMine;
        case AbilityId::ScatterShot: return scatterShot;
        case AbilityId::GrappleHook: return grappleHook;
        case AbilityId::AirStrike: return airStrike;
        case AbilityId::GreatArc: return greatArc;
        case AbilityId::SteamMoon: return steamMoon;
        case AbilityId::IronStance: return ironStance;
        case AbilityId::CloudPath: return cloudPath;
        case AbilityId::SkySeal: return skySeal;
        case AbilityId::None:
        case AbilityId::Count: break;
    }
    return nullptr;
}
}  // namespace

namespace {
float clipEffectEnd(const SkillDef& clip) {
    float end = std::max(clip.motion.end, clip.impact);
    for (int i = 0; i < clip.markerCount; ++i) end = std::max(end, clip.markers[size_t(i)].time);
    return end;
}

float along(float t, float t0, float t1, float v0, float v1) { return t1 > t0 ? v0 + (v1 - v0) * std::clamp((t - t0) / (t1 - t0), 0.0f, 1.0f) : v1; }

void applyClassReach(SkillPose& pose, ClassId cls, float open) {
    switch (cls) {
        case ClassId::Bollwerk:
            pose.rOut -= 0.55f * open;
            pose.rFwd += 0.18f * open;
            pose.lFwd += 0.14f * open;
            return;
        case ClassId::Feldscher:
            pose.rFwd += 0.32f * open;
            pose.lOut += 0.48f * open;
            return;
        case ClassId::Klinge:
            pose.lOut += 0.62f * open;
            pose.rOut -= 0.62f * open;
            return;
        case ClassId::Schuetze:
            if (pose.rifleGrip || pose.rifleAim) {
                pose.scope = std::min(1.0f, pose.scope + 0.25f * open);
                pose.spinePitch -= 0.08f * open;
                return;
            }
            pose.lOut += 0.35f * open;
            return;
        case ClassId::Ronin:
            pose.chestYaw += 0.36f * open;
            pose.rFwd += 0.16f * open;
            pose.lFwd += 0.16f * open;
            return;
        case ClassId::Count: return;
    }
}

void applyThemePosture(SkillPose& pose, ClassId cls, const std::array<float, EVOLUTION_DIRECTIONS>& theme, float travel, float impact) {
    const float flow = theme[0], power = theme[1], anchor = theme[2];
    switch (cls) {
        case ClassId::Bollwerk:
            pose.spinePitch += 0.12f * flow * travel;
            pose.rFwd += 0.16f * power * impact;
            pose.lFwd += 0.18f * anchor * impact;
            pose.drop += 0.05f * anchor * std::max(travel, impact);
            return;
        case ClassId::Feldscher:
            pose.spineRoll += 0.08f * flow * travel;
            pose.rFwd += 0.22f * power * impact;
            pose.spinePitch -= 0.07f * anchor * impact;
            pose.lOut += 0.16f * anchor * impact;
            return;
        case ClassId::Klinge:
            pose.spinePitch += 0.14f * flow * travel;
            pose.drop += 0.05f * flow * travel + 0.04f * anchor * impact;
            pose.chestYaw += 0.16f * power * impact;
            pose.lOut += 0.14f * power * impact;
            pose.rOut -= 0.14f * power * impact;
            return;
        case ClassId::Schuetze:
            pose.spinePitch += 0.12f * flow * travel;
            if (pose.rifleGrip || pose.rifleAim) {
                pose.scope = std::min(1.0f, pose.scope + 0.2f * power * impact);
                pose.spinePitch -= 0.06f * anchor * impact;
            }
            pose.drop += 0.035f * anchor * std::max(travel, impact);
            return;
        case ClassId::Ronin:
            pose.spinePitch += 0.11f * flow * travel;
            pose.chestYaw += 0.22f * power * impact;
            pose.rFwd += 0.12f * power * impact;
            pose.lFwd += 0.12f * power * impact;
            pose.drop += 0.055f * anchor * std::max(travel, impact);
            return;
        case ClassId::Count: return;
    }
}
}  // namespace

namespace {
constexpr float RISE_BEGINS = -0.36f, RISE_ENDS = 0.4f;

/** Out of a low crouch the blade is ripped up through the ground until it stands over the head; `t` = seconds from the cut. */
void risingCut(SkillPose& p, float t) {
    const float w = bump(RISE_BEGINS, -0.2f, 0.26f, RISE_ENDS, t);
    if (w <= 0) return;
    const float up = track(t, {{RISE_BEGINS, 0}, {-0.05f, 0}, {0.07f, 1, E::Out}, {RISE_ENDS, 0.92f}});
    const auto towards = [&](float& value, float low, float high) { value = lerpf(value, lerpf(low, high, up), w); };
    towards(p.rFwd, -0.75f, 2.75f), towards(p.rOut, 0.35f, 0.1f), towards(p.rElbow, 0.25f, 0.2f);
    towards(p.lFwd, -0.1f, 2.6f), towards(p.lOut, -0.45f, 0.05f), towards(p.lElbow, 0.6f, 0.35f);
    towards(p.chestYaw, -0.85f, 0.45f), towards(p.spinePitch, 0.62f, -0.34f), towards(p.headPitch, -0.25f, -0.15f), towards(p.spineRoll, 0.18f, -0.1f);
    towards(p.drop, 0.42f, 0.02f);
    p.rightWeight = std::max(p.rightWeight, w), p.leftWeight = std::max(p.leftWeight, w);
}
}  // namespace

float AnimationEventController::clipTime(const SkillDef& evolved, const SkillDef& clip, float sec) {
    constexpr float LONGEST_REPLAY = 1.2f;
    const float effectEnd = clipEffectEnd(clip), replayFrom = std::max(clip.motion.start, effectEnd - LONGEST_REPLAY);
    if (sec * evolved.tempo <= effectEnd) return sec * evolved.tempo;
    float from = effectEnd / evolved.tempo;
    for (int k = 0; k < evolved.stageCount; ++k) {
        const MotionDef& stage = evolved.stages[size_t(k)];
        if (sec < stage.start) return along(sec, from, stage.start, effectEnd, replayFrom);
        if (sec < stage.end) return along(sec, stage.start, stage.end, replayFrom, effectEnd);
        from = stage.end;
    }
    return along(sec, from, evolved.length, effectEnd, clip.length);
}

void AnimationEventController::addAccent(SkillPose& pose, const SkillDef& evolved, const SkillDef& clip, float sec) {
    const AnimationAccent& accent = evolved.accent;
    const ClassId cls = classOfAbility(evolved.look);
    float travelSwell = 0;
    if (const MotionDef* stage = movingStage(evolved, sec)) {
        const float share = (sec - stage->start) / std::max(stage->end - stage->start, 1e-3f);
        travelSwell = std::sin(share * mm::PI);
        const bool main = stage == &evolved.motion;
        pose.spinePitch += accent.lean * travelSwell;
        pose.drop += accent.crouch * travelSwell;
        pose.chestYaw += accent.twist * travelSwell * (main ? 1.0f : -1.0f);
        const float spins = cls == ClassId::Klinge ? std::min(std::round(accent.spins), 2.0f) : 0.0f;
        if (main && spins > 0 && stage->mode != MotionMode::Teleport) pose.spin += 2 * mm::PI * spins * share * share * (3 - 2 * share);
        if (!main && stage->mode == MotionMode::Leap) pose.legOverride = std::max(pose.legOverride, travelSwell);
    }
    constexpr float REACH_SECONDS = 0.22f, WIDEST = 0.55f;
    const float impactPulse = std::exp(-std::pow((sec - evolved.impact) / REACH_SECONDS, 2.0f));
    if (evolved.look == AbilityId::GreatArc && evolved.halfAngle >= FULL_CIRCLE_CONE) {
        const float s0 = evolved.motion.start, s1 = evolved.impact + 0.16f;
        if (sec > s0 && sec < s1) {
            const float u = std::clamp((sec - s0) / std::max(s1 - s0, 1e-3f), 0.0f, 1.0f);
            pose.spin += 2 * mm::PI * u * u * (3 - 2 * u);
        }
    }
    if (accent.reach > 0) applyClassReach(pose, cls, impactPulse * std::min(accent.reach, 1.0f) * WIDEST);
    applyThemePosture(pose, cls, evolved.evolution.theme, travelSwell, impactPulse);
    for (int i = 0; i < evolved.markerCount; ++i) {
        const AbilityMarker& m = evolved.markers[size_t(i)];
        if (m.cue == AbilityCue::Evolve && m.trigger >= 0)
            if (const int zone = evolved.triggers[size_t(m.trigger)].zone; zone >= 0 && evolved.zones[size_t(zone)].kind == ZoneKind::Rift) risingCut(pose, sec - m.time);
        if (m.cue == AbilityCue::Shot && m.time > clipEffectEnd(clip)) pose.recoil = std::max(pose.recoil, recoilKick(sec - m.time));
    }
}

SkillPose skillPose(AbilityId id, float sec, float side, const AbilityBuild& build) {
    SkillPose p;
    const SkillDef& def = abilityDef(id, build);
    const SkillDef& clip = abilityDef(def.look);
    const PoseFn pose = poseFunction(def.look);
    if (!pose || def.length <= 0 || sec < 0 || sec > def.length) return p;
    pose(p, build.invested() ? AnimationEventController::clipTime(def, clip, sec) : sec, clip, side);
    if (build.invested()) AnimationEventController::addAccent(p, def, clip, sec);
    p.weight = envelope(sec, def.length, 0.045f, 0.14f);
    return p;
}

}  // namespace game

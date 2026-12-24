#include <algorithm>
#include <array>

#include "engine/core/vecmath.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {

namespace {
using E = Ease;
constexpr float VANISH_SECONDS = 0.13f;

float envelope(float sec, float length, float fadeIn, float fadeOut) { return bump(0.0f, fadeIn, length - fadeOut, length, sec); }

float shake(float sec, float since, float decay, float frequency) {
    const float after = sec - since;
    return after > 0 ? std::exp(-after * decay) * std::sin(after * frequency) : 0.0f;
}

float tremble(float sec, float from, float to, float frequency) { return bump(from, to, to, to + 0.05f, sec) * std::sin(sec * frequency); }

void armR(SkillPose& p, float fwd, float out, float elbow, float twist = 0) { p.rFwd = fwd, p.rOut = out, p.rElbow = elbow, p.rTwist = twist; }
void armL(SkillPose& p, float fwd, float out, float elbow) { p.lFwd = fwd, p.lOut = out, p.lElbow = elbow; }
void stance(SkillPose& p, float k, float left, float right, float wide) {
    p.footFwd[0] = left * k, p.footFwd[1] = right * k;
    p.footSide[0] = wide * k, p.footSide[1] = -wide * k;
}

void alert(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.08f, 0.25f);
    p.leftWeight = 0.7f * p.rightWeight;
    armR(p, track(t, {{0, 0.3f}, {r * 0.5f, 0.9f}, {r, 2.6f, E::Out}, {end - 0.25f, 2.45f}, {end, 0.6f}}), -0.35f,
         track(t, {{0, 0.8f}, {r * 0.5f, 1.9f}, {r, 0.35f, E::Out}, {end, 0.7f}}) + 0.12f * std::sin(t * 26.0f) * bump(r, r + 0.05f, end - 0.3f, end - 0.2f, t));
    armL(p, 0.55f, 0.45f, 1.15f);
    p.spinePitch = track(t, {{0, 0}, {r * 0.5f, 0.24f}, {r, -0.26f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r * 0.4f, 0.18f}, {r, -0.34f, E::Out}, {end - 0.2f, -0.22f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r * 0.5f, 0.12f}, {r, 0.0f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r, end - 0.3f, end, t), 0.12f, -0.12f, 0.06f);
}

void burstOut(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.02f, 0.25f);
    const float unfold = track(t, {{0, 0}, {r * 0.45f, 0.1f}, {r * 0.8f, 1.0f, E::Out}});
    armR(p, track(t, {{0, 0.9f}, {r * 0.45f, 1.1f}, {r * 0.8f, 2.7f, E::Out}, {end, 0.5f}}), -0.25f - 0.45f * unfold, 2.0f - 1.3f * unfold);
    armL(p, track(t, {{0, 0.9f}, {r * 0.45f, 1.1f}, {r * 0.8f, 2.5f, E::Out}, {end, 0.5f}}), 0.25f + 0.45f * unfold, 2.0f - 1.2f * unfold);
    p.spinePitch = track(t, {{0, 0.95f}, {r * 0.45f, 1.0f}, {r * 0.8f, -0.24f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0.4f}, {r * 0.45f, 0.45f}, {r * 0.8f, -0.3f, E::Out}, {end, 0}});
    p.drop = track(t, {{0, 0.46f}, {r * 0.45f, 0.44f}, {r * 0.8f, 0.0f, E::Out}, {end, 0}});
    p.spineRoll = 0.10f * std::sin(t * 34.0f) * bump(0.0f, 0.05f, r * 0.4f, r * 0.55f, t);
    p.hop = 0.22f * bump(r * 0.55f, r * 0.72f, r * 0.76f, r, t);
}

void clawSwipe(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.05f, 0.2f);
    p.leftWeight = 0.8f * p.rightWeight;
    armR(p, track(t, {{0, 0.7f}, {r - 0.06f, 2.05f}, {r + 0.06f, 0.55f, E::Out}, {end, 0.4f}}),
         track(t, {{0, -0.3f}, {r - 0.06f, -0.95f}, {r + 0.08f, 0.5f, E::Out}, {end, -0.1f}}), track(t, {{0, 1.2f}, {r - 0.06f, 1.4f}, {r + 0.04f, 0.25f, E::Out}, {end, 0.8f}}));
    armL(p, track(t, {{0, 0.6f}, {r, 0.95f}, {r + 0.18f, 0.3f}, {end, 0.4f}}), 0.35f, 1.4f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.06f, -0.55f}, {r + 0.09f, 0.65f, E::Out}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.06f, -0.12f}, {r + 0.06f, 0.36f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.06f, -0.08f}, {r + 0.05f, 0.24f, E::Out}, {end, 0}});
    p.drop = 0.10f * bump(0.05f, r, r + 0.15f, end, t);
    stance(p, bump(r - 0.05f, r + 0.05f, end - 0.25f, end, t), 0.26f, -0.18f, 0.03f);
}

void pounce(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    const float air = std::clamp((t - r) / tm.dash, 0.0f, 1.0f);
    const float flying = t > r && t < land ? 1.0f : 0.0f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.06f, 0.22f);
    const float reachUp = track(t, {{0, 0.4f}, {r, -0.75f}, {r + 0.1f, 2.5f, E::Out}, {land - 0.03f, 2.3f}, {land + 0.05f, 0.7f, E::In}, {end, 0.5f}});
    armR(p, reachUp, -0.35f, track(t, {{0, 0.9f}, {r, 0.6f}, {land, 0.8f}, {land + 0.05f, 0.25f}, {end, 0.9f}}));
    armL(p, reachUp, 0.35f, track(t, {{0, 0.9f}, {r, 0.6f}, {land, 0.8f}, {land + 0.05f, 0.25f}, {end, 0.9f}}));
    p.spinePitch = track(t, {{0, 0}, {r, 0.72f}, {r + 0.1f, 0.05f, E::Out}, {land, 0.35f}, {land + 0.06f, 0.75f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r, -0.5f}, {land, -0.35f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r, 0.40f}, {r + 0.06f, 0.0f, E::Out}, {land, 0.0f}, {land + 0.05f, 0.36f, E::Out}, {end, 0}}) + 0.012f * tremble(t, 0.1f, r, 60.0f);
    p.hop = 2.8f * air * (1.0f - air) * flying;
    p.legOverride = bump(r - 0.02f, r + 0.03f, land, land + 0.12f, t);
    stance(p, p.legOverride, 0.22f, -0.30f, 0.09f);
    p.footLift[0] = 0.22f * flying, p.footLift[1] = 0.28f * flying;
    p.footPitch[1] = 0.6f * flying;
}

void scrapToss(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.06f, 0.2f);
    p.leftWeight = 0.6f * bump(0.05f, r * 0.6f, r + 0.05f, end - 0.2f, t);
    armR(p, track(t, {{0, 0.5f}, {r * 0.45f, -0.45f}, {r - 0.08f, 2.7f}, {r + 0.05f, 1.35f, E::Out}, {end - 0.15f, 0.5f}, {end, 0.4f}}),
         track(t, {{0, -0.2f}, {r - 0.08f, -0.55f}, {r + 0.05f, 0.05f}, {end, -0.15f}}), track(t, {{0, 1.0f}, {r - 0.08f, 1.9f}, {r + 0.02f, 0.15f, E::Out}, {end, 0.7f}}));
    armL(p, 1.25f, 0.25f, 0.45f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, -0.62f}, {r + 0.06f, 0.42f, E::Out}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, -0.22f}, {r + 0.06f, 0.36f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.1f, -0.10f}, {r + 0.05f, 0.14f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r - 0.05f, end - 0.25f, end, t), 0.24f, -0.22f, 0.03f);
}

void signalLob(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.07f, 0.2f);
    p.leftWeight = 0.35f * p.rightWeight;
    armR(p, track(t, {{0, 0.9f}, {r * 0.4f, 1.15f}, {r - 0.12f, -0.75f}, {r + 0.04f, 2.45f, E::Out}, {end - 0.2f, 2.2f}, {end, 0.4f}}),
         track(t, {{0, 0.45f}, {r * 0.4f, 0.5f}, {r - 0.12f, -0.3f}, {r + 0.04f, -0.12f}, {end, -0.15f}}),
         track(t, {{0, 1.5f}, {r * 0.4f, 1.7f}, {r - 0.12f, 0.25f}, {r + 0.04f, 0.2f}, {end, 0.7f}}));
    armL(p, 1.1f, 0.2f, 1.45f);
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, 0.38f}, {r + 0.06f, -0.24f, E::Out}, {end, 0}});
    p.chestYaw = track(t, {{0, 0}, {r * 0.4f, 0.22f}, {r - 0.12f, -0.4f}, {r + 0.06f, 0.2f, E::Out}, {end, 0}});
    p.headPitch = -0.25f * bump(r - 0.05f, r + 0.05f, end - 0.3f, end, t);
    p.drop = track(t, {{0, 0}, {r - 0.12f, 0.20f}, {r + 0.05f, 0.0f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r - 0.1f, end - 0.25f, end, t), 0.22f, -0.20f, 0.04f);
}

void trapPlant(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    const float down = track(t, {{0, 0}, {r * 0.55f, 1}, {r + 0.12f, 1}, {end, 0}});
    p.rightWeight = envelope(t, end, 0.08f, 0.22f);
    p.leftWeight = 0.7f * p.rightWeight;
    const float press = bump(r - 0.14f, r - 0.02f, r + 0.05f, r + 0.15f, t);
    armR(p, 0.35f + 0.55f * down + 0.3f * press, -0.05f, 1.1f - 0.85f * press);
    armL(p, 0.35f + 0.6f * down, 0.05f, 1.2f - 0.5f * down);
    p.spinePitch = 0.62f * down + 0.12f * press;
    p.headPitch = 0.15f * down;
    p.drop = 0.42f * down;
    p.legOverride = down;
    stance(p, down, 0.30f, -0.34f, 0.05f);
    p.footPitch[1] = 1.0f * down;
}

void heavySwing(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.08f, 0.25f);
    p.leftWeight = 0.85f * p.rightWeight;
    const float recoil = shake(t, r, 13.0f, 60.0f);
    armR(p, track(t, {{0, 0.3f}, {r - 0.14f, 0.95f}, {r, 1.45f, E::In}, {r + 0.14f, 1.2f}, {end, 0.4f}}) + 0.05f * recoil,
         track(t, {{0, -0.3f}, {r - 0.14f, -1.35f}, {r, -0.15f, E::In}, {r + 0.14f, 0.55f, E::Out}, {end, -0.1f}}),
         track(t, {{0, 0.8f}, {r - 0.14f, 1.35f}, {r, 0.30f, E::In}, {end, 0.7f}}));
    armL(p, track(t, {{0, 0.4f}, {r - 0.14f, 1.0f}, {r + 0.1f, -0.35f}, {end, 0.2f}}), 0.4f, 1.35f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.14f, -0.78f}, {r + 0.08f, 0.72f, E::Out}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.14f, -0.10f}, {r, 0.30f, E::In}, {r + 0.12f, 0.36f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.14f, 0.05f}, {r, 0.17f, E::In}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.14f, -0.12f}, {r, 0.26f, E::In}, {end, 0}});
    stance(p, bump(r - 0.1f, r, end - 0.3f, end, t), -0.20f, 0.34f, 0.08f);
}

void boilerSlam(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float strain = 0.035f * tremble(t, 0.2f, r - 0.14f, 48.0f), jolt = shake(t, r, 9.0f, 62.0f);
    const float raise = track(t, {{0, 0.4f}, {r - 0.3f, 2.95f}, {r - 0.13f, 3.05f}, {r, 0.62f, E::In}, {end - 0.35f, 0.7f}, {end, 0.4f}});
    armR(p, raise + strain + 0.05f * jolt, track(t, {{0, -0.3f}, {r - 0.2f, -0.12f}, {r, -0.08f}, {end, -0.2f}}), track(t, {{0, 0.7f}, {r - 0.2f, 0.85f}, {r, 0.15f, E::In}, {end, 0.5f}}));
    armL(p, raise - strain + 0.05f * jolt, track(t, {{0, 0.3f}, {r - 0.2f, 0.12f}, {r, 0.08f}, {end, 0.2f}}), track(t, {{0, 0.7f}, {r - 0.2f, 0.85f}, {r, 0.15f, E::In}, {end, 0.5f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.13f, -0.42f}, {r, 0.92f, E::In}, {end - 0.4f, 0.80f}, {end, 0}}) + 0.05f * jolt;
    p.headPitch = track(t, {{0, 0}, {r - 0.13f, -0.25f}, {r, -0.25f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.13f, -0.05f}, {r, 0.42f, E::In}, {end - 0.4f, 0.36f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.13f, -0.10f}, {r, 0.16f, E::In}, {end, 0}});
    stance(p, bump(0.15f, r - 0.2f, end - 0.35f, end, t), 0.10f, -0.10f, 0.17f);
}

void steamCharge(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, arrive = tm.impact(), end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float rush = bump(r - 0.04f, r + 0.05f, arrive - 0.03f, arrive + 0.08f, t);
    const float gather = tremble(t, 0.15f, r, 55.0f);
    const float stride = std::sin((t - r) * 26.0f);
    armR(p, track(t, {{0, 0.3f}, {r - 0.1f, -0.65f}, {r + 0.08f, 1.35f, E::Out}, {arrive, 1.45f}, {arrive + 0.12f, 0.8f}, {end, 0.4f}}), -0.12f,
         track(t, {{0, 0.9f}, {r, 1.7f}, {arrive, 1.75f}, {end, 0.7f}}));
    armL(p, track(t, {{0, 0.3f}, {r - 0.1f, 0.85f}, {arrive, -0.45f}, {end, 0.3f}}) - 0.25f * stride * rush, 0.35f, 1.35f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.1f, -0.35f}, {r + 0.08f, 0.62f, E::Out}, {arrive, 0.62f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.48f}, {r + 0.06f, 0.75f, E::Out}, {arrive, 0.70f}, {arrive + 0.14f, -0.15f, E::Out}, {end, 0}}) + 0.02f * gather;
    p.headPitch = track(t, {{0, 0}, {r, -0.4f}, {arrive, -0.42f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.1f, 0.30f}, {r + 0.08f, 0.16f}, {arrive, 0.16f}, {arrive + 0.1f, 0.28f}, {end, 0}}) + 0.01f * gather;
    p.legOverride = rush;
    p.footFwd[0] = track(t, {{0, 0}, {r - 0.1f, 0.24f}, {r, 0.24f}}) * (1.0f - rush) + 0.42f * stride * rush;
    p.footFwd[1] = track(t, {{0, 0}, {r - 0.1f, -0.34f}, {r, -0.34f}}) * (1.0f - rush) - 0.42f * stride * rush;
    p.footSide[0] = 0.08f, p.footSide[1] = -0.08f;
    const float back = bump(r + 0.05f, r + 0.1f, end - 0.3f, end, t);
    if (t > arrive) stance(p, back, 0.36f, -0.22f, 0.10f);
    p.footLift[0] = 0.20f * std::max(0.0f, std::cos((t - r) * 26.0f)) * rush;
    p.footLift[1] = 0.20f * std::max(0.0f, -std::cos((t - r) * 26.0f)) * rush;
}

void steamVent(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float blow = bump(r - 0.02f, r + 0.05f, end - 0.45f, end - 0.2f, t), rattle = std::sin(t * 70.0f);
    armR(p, track(t, {{0, 0.3f}, {r - 0.15f, 1.1f}, {r, -0.55f, E::Out}, {end, 0.3f}}), track(t, {{0, -0.2f}, {r - 0.15f, 0.35f}, {r, -0.9f, E::Out}, {end, -0.2f}}),
         track(t, {{0, 0.8f}, {r - 0.15f, 2.1f}, {r, 0.75f, E::Out}, {end, 0.6f}}));
    armL(p, track(t, {{0, 0.3f}, {r - 0.15f, 1.1f}, {r, -0.55f, E::Out}, {end, 0.3f}}), track(t, {{0, 0.2f}, {r - 0.15f, -0.35f}, {r, 0.9f, E::Out}, {end, 0.2f}}),
         track(t, {{0, 0.8f}, {r - 0.15f, 2.1f}, {r, 0.75f, E::Out}, {end, 0.6f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.15f, -0.30f}, {r, 0.62f, E::Out}, {end - 0.4f, 0.55f}, {end, 0}}) + 0.02f * rattle * blow;
    p.headPitch = track(t, {{0, 0}, {r - 0.15f, -0.2f}, {r, -0.35f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.15f, 0.04f}, {r, 0.28f, E::Out}, {end - 0.4f, 0.24f}, {end, 0}});
    p.lunge = -0.05f * blow + 0.010f * rattle * blow;
    stance(p, bump(0.1f, r - 0.1f, end - 0.35f, end, t), 0.20f, -0.22f, 0.14f);
}

void pistonRoar(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float pound = std::sin(std::clamp((t - 0.1f) / (r - 0.1f), 0.0f, 1.0f) * 3.0f * mm::PI);
    const float winding = 1.0f - smoothRange(r - 0.1f, r, t), bellow = bump(r, r + 0.08f, end - 0.5f, end - 0.2f, t), rattle = std::sin(t * 58.0f);
    armR(p, winding * (1.15f + 0.45f * std::max(pound, 0.0f)) + (1 - winding) * 0.25f, -0.25f * winding - 1.15f * bellow, 1.9f * winding + 1.35f * (1 - winding));
    armL(p, winding * (1.15f + 0.45f * std::max(-pound, 0.0f)) + (1 - winding) * 0.25f, 0.25f * winding + 1.15f * bellow, 1.9f * winding + 1.35f * (1 - winding));
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.30f}, {r + 0.08f, -0.38f, E::Out}, {end - 0.4f, -0.30f}, {end, 0}}) + 0.015f * rattle * bellow;
    p.headPitch = track(t, {{0, 0}, {r - 0.1f, 0.2f}, {r + 0.08f, -0.5f, E::Out}, {end - 0.4f, -0.42f}, {end, 0}});
    p.drop = 0.14f * bump(0.1f, r - 0.1f, end - 0.4f, end, t);
    p.chestYaw = 0.12f * pound * winding;
    stance(p, bump(0.1f, r - 0.1f, end - 0.35f, end, t), 0.06f, -0.06f, 0.18f);
}

void cannonVolley(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    constexpr float SHOT_GAP = 0.18f;
    p.rightWeight = envelope(t, end, 0.1f, 0.25f);
    p.leftWeight = 0.9f * p.rightWeight;
    float kick = 0;
    for (int shot = 0; shot < 4; ++shot) kick += recoilKick(t - r - SHOT_GAP * float(shot));
    armR(p, track(t, {{0, 0.3f}, {r - 0.3f, 1.55f}, {r, 1.62f}, {end - 0.35f, 1.62f}, {end, 0.4f}}) + 0.28f * kick, -0.04f,
         track(t, {{0, 0.8f}, {r - 0.3f, 0.12f}, {end - 0.35f, 0.12f}, {end, 0.7f}}) + 0.45f * kick);
    armL(p, 1.35f, -0.45f, 1.25f);
    p.chestYaw = 0.30f * bump(0.1f, r - 0.2f, end - 0.4f, end, t) - 0.14f * kick;
    p.spinePitch = track(t, {{0, 0}, {r - 0.2f, 0.16f}, {end - 0.4f, 0.14f}, {end, 0}}) - 0.10f * kick;
    p.lunge = -0.05f * kick;
    p.drop = 0.16f * bump(0.1f, r - 0.2f, end - 0.4f, end, t);
    stance(p, bump(0.1f, r - 0.2f, end - 0.35f, end, t), 0.30f, -0.32f, 0.10f);
}

void scrapMagnet(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float hum = 0.03f * tremble(t, 0.2f, r, 64.0f);
    armR(p, track(t, {{0, 0.3f}, {0.4f, 1.55f}, {r - 0.05f, 1.6f}, {r + 0.12f, 0.35f, E::Out}, {end, 0.4f}}) + hum, track(t, {{0, -0.2f}, {0.4f, -0.45f}, {r, -0.4f}, {end, -0.2f}}),
         track(t, {{0, 0.8f}, {0.4f, 0.2f}, {r - 0.05f, 0.15f}, {r + 0.12f, 1.9f, E::Out}, {end, 0.8f}}));
    armL(p, track(t, {{0, 0.3f}, {0.4f, 0.9f}, {r + 0.12f, -0.3f}, {end, 0.3f}}), 0.75f, 0.8f);
    p.spinePitch = track(t, {{0, 0}, {0.4f, 0.10f}, {r - 0.05f, 0.24f}, {r + 0.12f, -0.34f, E::Out}, {end, 0}});
    p.chestYaw = track(t, {{0, 0}, {r - 0.05f, 0.34f}, {r + 0.12f, -0.48f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.05f, 0.10f}, {r + 0.12f, -0.16f, E::Out}, {end, 0}});
    p.drop = 0.15f * bump(0.1f, 0.5f, end - 0.4f, end, t);
    stance(p, bump(0.1f, 0.5f, end - 0.35f, end, t), 0.30f, -0.26f, 0.12f);
}

void overpressure(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.15f, 0.35f);
    const float pressure = smoothRange(0.2f, r - 0.1f, t) * (1.0f - smoothRange(r - 0.05f, r, t)), quake = pressure * std::sin(t * (40.0f + 18.0f * t));
    const float open = smoothRange(r - 0.03f, r + 0.10f, t) * (1.0f - smoothRange(end - 0.4f, end, t));
    armR(p, 0.95f - 0.5f * open + 0.05f * quake, 0.35f * pressure - 1.45f * open, 2.1f - 1.75f * open);
    armL(p, 0.95f - 0.5f * open - 0.05f * quake, -0.35f * pressure + 1.45f * open, 2.1f - 1.75f * open);
    p.spinePitch = 0.72f * pressure - 0.42f * open + 0.03f * quake;
    p.spineRoll = 0.03f * quake;
    p.headPitch = 0.35f * pressure - 0.55f * open;
    p.drop = 0.36f * pressure + 0.06f * open + 0.01f * quake;
    p.hop = 0.10f * bump(r - 0.02f, r + 0.06f, r + 0.08f, r + 0.2f, t);
    stance(p, bump(0.1f, 0.5f, end - 0.35f, end, t), 0.10f, -0.10f, 0.19f);
}

void sporePuff(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    const float swell = 0.03f * tremble(t, 0.1f, r - 0.1f, 52.0f);
    const float hug = track(t, {{0, 0.3f}, {r - 0.12f, 1.0f}, {r + 0.06f, 0.35f, E::Out}, {end, 0.3f}});
    const float open = track(t, {{0, 0.2f}, {r - 0.12f, -0.35f}, {r + 0.06f, 1.35f, E::Out}, {end - 0.3f, 1.1f}, {end, 0.2f}});
    armR(p, hug + swell, -open, track(t, {{0, 0.8f}, {r - 0.12f, 1.9f}, {r + 0.06f, 0.2f, E::Out}, {end, 0.6f}}));
    armL(p, hug - swell, open, track(t, {{0, 0.8f}, {r - 0.12f, 1.9f}, {r + 0.06f, 0.2f, E::Out}, {end, 0.6f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, 0.55f}, {r + 0.06f, -0.20f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.12f, 0.30f}, {r + 0.06f, 0.42f, E::Out}, {end - 0.3f, 0.30f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.12f, 0.24f}, {r + 0.04f, 0.0f, E::Out}, {r + 0.26f, 0.12f}, {end, 0}}) + 0.2f * swell;
    p.hop = 0.24f * bump(r - 0.04f, r + 0.08f, r + 0.10f, r + 0.24f, t);
    stance(p, bump(0.05f, r - 0.1f, end - 0.3f, end, t), 0.0f, 0.0f, 0.08f);
}

void reedLash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.07f, 0.25f);
    p.leftWeight = 0.7f * p.rightWeight;
    armR(p, track(t, {{0, 0.3f}, {r - 0.15f, 1.75f}, {r + 0.05f, 1.35f, E::Out}, {r + 0.2f, 0.6f}, {end, 0.3f}}),
         track(t, {{0, -0.2f}, {r - 0.15f, -1.55f}, {r + 0.05f, 0.25f, E::Out}, {r + 0.2f, 0.85f}, {end, -0.1f}}),
         track(t, {{0, 0.6f}, {r - 0.15f, 1.15f}, {r + 0.03f, 0.02f, E::Out}, {end, 0.5f}}));
    armL(p, track(t, {{0, 0.3f}, {r - 0.15f, 0.7f}, {r + 0.08f, -0.8f}, {end, 0.2f}}), 0.5f, 0.6f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.15f, -0.95f}, {r + 0.08f, 0.85f, E::Out}, {end, 0}});
    p.headPitch = -0.08f * bump(0.1f, r, end - 0.3f, end, t);
    p.spinePitch = track(t, {{0, 0}, {r - 0.15f, -0.08f}, {r + 0.06f, 0.40f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.15f, -0.10f}, {r + 0.05f, 0.28f, E::Out}, {end, 0}});
    p.drop = 0.12f * bump(0.1f, r, r + 0.15f, end, t);
    stance(p, bump(r - 0.15f, r + 0.03f, end - 0.3f, end, t), -0.24f, 0.36f, 0.05f);
}

void eyeBolt(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    const float gather = 0.02f * tremble(t, 0.1f, r - 0.05f, 58.0f);
    const float push = track(t, {{0, 0.4f}, {r - 0.1f, 0.95f}, {r + 0.05f, 1.45f, E::Out}, {end - 0.25f, 1.2f}, {end, 0.3f}});
    const float bent = track(t, {{0, 0.7f}, {r - 0.1f, 2.05f}, {r + 0.05f, 0.15f, E::Out}, {end, 0.6f}});
    armR(p, push + gather, track(t, {{0, -0.2f}, {r - 0.1f, -0.45f}, {r + 0.05f, 0.05f}, {end, -0.2f}}), bent);
    armL(p, push - gather, track(t, {{0, 0.2f}, {r - 0.1f, 0.45f}, {r + 0.05f, -0.05f}, {end, 0.2f}}), bent);
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, -0.24f}, {r + 0.05f, 0.30f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.1f, -0.20f}, {r + 0.05f, -0.12f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.1f, -0.07f}, {r + 0.05f, 0.10f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r - 0.1f, end - 0.25f, end, t), 0.20f, -0.22f, 0.04f);
}

void rootDrink(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.35f);
    const float down = track(t, {{0, 0}, {0.45f, 1, E::In}, {r, 1}, {r + 0.25f, 0, E::Out}});
    const float pulse = down * std::sin(std::max(0.0f, t - 0.45f) * 9.0f);
    const float risen = bump(r + 0.05f, r + 0.25f, end - 0.45f, end, t);
    armR(p, 0.4f + 0.75f * down - 0.55f * risen, -0.30f * down - 0.95f * risen, 0.6f - 0.45f * down + 0.5f * risen + 0.05f * pulse);
    armL(p, 0.4f + 0.75f * down - 0.55f * risen, 0.30f * down + 0.95f * risen, 0.6f - 0.45f * down + 0.5f * risen + 0.05f * pulse);
    p.spinePitch = 0.78f * down - 0.32f * risen + 0.04f * pulse;
    p.headPitch = 0.20f * down - 0.40f * risen;
    p.drop = 0.44f * down + 0.02f * pulse;
    stance(p, bump(0.05f, 0.4f, end - 0.3f, end, t), 0.16f, -0.20f, 0.18f);
}

void gauntletSweep(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.1f, 0.3f);
    const float reach = track(t, {{0, 0.3f}, {r - 0.15f, 1.15f}, {r + 0.05f, 1.45f, E::In}, {end - 0.35f, 0.9f}, {end, 0.3f}});
    const float spread = track(t, {{0, 0.3f}, {r - 0.15f, 1.45f}, {r + 0.05f, -0.45f, E::In}, {r + 0.2f, -0.65f}, {end, 0.2f}});
    const float elbow = track(t, {{0, 0.6f}, {r - 0.15f, 0.65f}, {r + 0.05f, 0.35f}, {r + 0.2f, 0.9f}, {end, 0.5f}});
    armR(p, reach, -spread, elbow);
    armL(p, reach - 0.12f, spread, elbow);
    p.spinePitch = track(t, {{0, 0}, {r - 0.15f, -0.28f}, {r + 0.05f, 0.42f, E::In}, {end - 0.35f, 0.34f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.15f, -0.18f}, {r + 0.05f, -0.10f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.15f, -0.12f}, {r + 0.05f, 0.24f, E::In}, {end, 0}});
    p.drop = 0.12f * bump(r - 0.1f, r + 0.05f, r + 0.2f, end, t);
    stance(p, bump(0.1f, r, end - 0.35f, end, t), 0.18f, -0.18f, 0.12f);
}

void lanternRain(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.35f);
    const float raise = track(t, {{0, 0.3f}, {r * 0.55f, 0.8f}, {r, 2.65f, E::Out}, {end - 0.6f, 2.55f}, {end - 0.35f, 1.3f, E::In}, {end, 0.3f}});
    const float sway = 0.07f * std::sin(t * 7.0f) * bump(r * 0.5f, r, end - 0.6f, end - 0.4f, t);
    const float open = track(t, {{0, -0.3f}, {r * 0.55f, -0.7f}, {r, 0.6f, E::Out}, {end - 0.6f, 0.6f}, {end - 0.35f, -0.5f}, {end, -0.2f}});
    armR(p, raise + sway, open, 0.45f);
    armL(p, raise - sway, -open, 0.45f);
    p.spinePitch = track(t, {{0, 0}, {r * 0.55f, 0.22f}, {r, -0.28f, E::Out}, {end - 0.6f, -0.24f}, {end - 0.35f, 0.20f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r, -0.38f, E::Out}, {end - 0.6f, -0.34f}, {end, 0}});
    p.spineRoll = 0.6f * sway;
    p.drop = 0.10f * bump(0.0f, r * 0.5f, r * 0.6f, r, t);
    stance(p, bump(0.1f, r * 0.5f, end - 0.35f, end, t), 0.10f, -0.10f, 0.10f);
}

void rootGrasp(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.3f);
    const float strain = 0.03f * tremble(t, r * 0.55f, r, 46.0f);
    const float reach = track(t, {{0, 0.3f}, {r * 0.35f, 2.2f}, {r * 0.6f, 0.75f, E::In}, {r - 0.05f, 0.85f}, {r + 0.18f, 1.9f, E::Out}, {end - 0.35f, 1.6f}, {end, 0.3f}});
    const float elbow = track(t, {{0, 0.6f}, {r * 0.35f, 0.9f}, {r * 0.6f, 0.1f, E::In}, {r, 0.15f}, {r + 0.18f, 1.7f, E::Out}, {end, 0.6f}});
    armR(p, reach + strain, -0.28f, elbow);
    armL(p, reach - strain, 0.28f, elbow);
    p.spinePitch = track(t, {{0, 0}, {r * 0.35f, -0.25f}, {r * 0.6f, 0.80f, E::In}, {r, 0.74f}, {r + 0.18f, -0.30f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r * 0.6f, -0.35f}, {r + 0.18f, -0.20f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r * 0.6f, 0.34f, E::In}, {r, 0.32f}, {r + 0.18f, 0.02f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r * 0.6f, 0.12f}, {r, 0.12f}, {r + 0.18f, -0.14f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r * 0.5f, end - 0.35f, end, t), 0.12f, -0.14f, 0.14f);
}

void furnaceBreath(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, stop = end - 0.45f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.3f);
    const float roar = 0.035f * tremble(t, r, stop, 52.0f);
    const float back = track(t, {{0, 0.2f}, {r * 0.8f, 0.9f}, {r + 0.1f, -0.75f, E::Out}, {stop, -0.70f}, {end, 0.2f}});
    armR(p, back + roar, track(t, {{0, -0.2f}, {r * 0.8f, 0.35f}, {r + 0.1f, -0.75f, E::Out}, {stop, -0.75f}, {end, -0.2f}}), track(t, {{0, 0.7f}, {r * 0.8f, 1.6f}, {r + 0.1f, 0.45f, E::Out}, {end, 0.7f}}));
    armL(p, back - roar, track(t, {{0, 0.2f}, {r * 0.8f, -0.35f}, {r + 0.1f, 0.75f, E::Out}, {stop, 0.75f}, {end, 0.2f}}), track(t, {{0, 0.7f}, {r * 0.8f, 1.6f}, {r + 0.1f, 0.45f, E::Out}, {end, 0.7f}}));
    p.spinePitch = track(t, {{0, 0}, {r * 0.8f, -0.38f}, {r + 0.1f, 0.30f, E::Out}, {stop, 0.26f}, {end, 0}});
    p.chestYaw = track(t, {{r, -0.30f}, {stop, 0.30f}, {end, 0}}) * bump(r - 0.1f, r + 0.1f, stop, end, t);
    p.headPitch = track(t, {{0, 0}, {r * 0.8f, -0.25f}, {r + 0.1f, 0.05f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r * 0.8f, 0.10f}, {r + 0.1f, 0.18f, E::Out}, {stop, 0.18f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r * 0.8f, -0.12f}, {r + 0.1f, 0.10f, E::Out}, {stop, 0.06f}, {end, 0}});
    stance(p, bump(0.1f, r * 0.6f, stop, end, t), 0.20f, -0.20f, 0.12f);
}

void forgeRain(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.35f);
    const float strain = 0.04f * tremble(t, r * 0.4f, r, 48.0f);
    const float lift = track(t, {{0, 0.3f}, {r * 0.45f, 0.65f}, {r - 0.1f, 1.0f}, {r + 0.12f, 2.9f, E::Out}, {end - 0.6f, 2.75f}, {end, 0.3f}});
    const float open = track(t, {{0, 0.2f}, {r * 0.45f, 1.25f}, {r - 0.1f, 1.35f}, {r + 0.12f, -0.55f, E::Out}, {end - 0.6f, -0.6f}, {end, 0.2f}});
    const float elbow = track(t, {{0, 0.6f}, {r - 0.1f, 1.1f}, {r + 0.12f, 0.15f, E::Out}, {end - 0.6f, 0.2f}, {end, 0.6f}});
    armR(p, lift + strain, -open, elbow);
    armL(p, lift - strain, open, elbow);
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.34f}, {r + 0.12f, -0.32f, E::Out}, {end - 0.6f, -0.28f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.1f, 0.20f}, {r + 0.12f, -0.42f, E::Out}, {end - 0.6f, -0.36f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.1f, 0.26f}, {r + 0.12f, 0.0f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r * 0.5f, end - 0.4f, end, t), 0.12f, -0.12f, 0.15f);
}

void overheat(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, rise = end - 0.5f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.3f);
    const float jolt = 0.10f * shake(t, 0.05f, 5.0f, 38.0f) + 0.02f * tremble(t, r, rise, 40.0f);
    const float heave = 0.05f * std::sin(t * 5.0f) * bump(r, r + 0.3f, rise - 0.2f, rise, t);
    const float limp = track(t, {{0, 0}, {0.12f, -0.4f, E::Out}, {r + 0.1f, 1, E::In}, {rise, 1}, {end, 0}});
    armR(p, 0.30f + 0.25f * limp + jolt, -0.22f - 0.12f * limp, 0.65f - 0.45f * limp);
    armL(p, 0.30f + 0.25f * limp - jolt, 0.22f + 0.12f * limp, 0.65f - 0.45f * limp);
    p.spinePitch = 0.58f * limp + heave;
    p.spineRoll = 0.10f * limp + 0.5f * jolt;
    p.headPitch = 0.45f * limp;
    p.drop = 0.24f * std::max(limp, 0.0f) - 0.3f * heave;
    stance(p, bump(0.05f, r, rise, end, t), 0.16f, -0.12f, 0.10f);
}

void swordCleave(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.06f, 0.22f);
    p.leftWeight = 0.7f * p.rightWeight;
    armR(p, track(t, {{0, 0.4f}, {r - 0.12f, 1.35f}, {r, 1.55f, E::In}, {r + 0.12f, 1.25f, E::Out}, {end, 0.3f}}),
         track(t, {{0, -0.3f}, {r - 0.12f, -1.45f}, {r, -0.1f, E::In}, {r + 0.12f, 0.80f, E::Out}, {end, -0.1f}}), track(t, {{0, 0.7f}, {r - 0.12f, 1.1f}, {r, 0.12f, E::In}, {end, 0.6f}}));
    armL(p, track(t, {{0, 0.2f}, {r - 0.12f, 0.7f}, {r + 0.12f, -0.45f}, {end, 0.1f}}), 0.62f, 0.55f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.12f, -0.70f}, {r + 0.10f, 0.66f, E::Out}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, -0.06f}, {r + 0.05f, 0.24f, E::In}, {end, 0}});
    p.headPitch = -0.4f * p.spinePitch;
    p.lunge = track(t, {{0, 0}, {r - 0.12f, -0.10f}, {r, 0.32f, E::In}, {end - 0.2f, 0.22f}, {end, 0}});
    p.drop = 0.14f * bump(r - 0.1f, r, r + 0.15f, end, t);
    stance(p, bump(r - 0.15f, r, end - 0.25f, end, t), -0.24f, 0.36f, 0.06f);
}

void hexCast(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.28f);
    const float murmur = 0.03f * tremble(t, r * 0.3f, r, 34.0f);
    armL(p, track(t, {{0, 0.4f}, {r * 0.6f, 0.95f}, {r + 0.06f, 1.55f, E::Out}, {end - 0.25f, 1.40f}, {end, 0.4f}}), track(t, {{0, 0.1f}, {r * 0.6f, 0.45f}, {r + 0.06f, 0.0f, E::Out}, {end, 0.1f}}),
         track(t, {{0, 1.1f}, {r * 0.6f, 0.75f}, {r + 0.06f, 0.05f, E::Out}, {end, 1.0f}}));
    armR(p, track(t, {{0, 0.3f}, {r * 0.6f, 1.75f}, {r + 0.06f, 1.05f, E::Out}, {end, 0.3f}}) + murmur, track(t, {{0, -0.2f}, {r * 0.6f, 0.55f}, {r + 0.06f, -0.45f, E::Out}, {end, -0.2f}}),
         track(t, {{0, 0.6f}, {r * 0.6f, 1.55f}, {r + 0.06f, 0.55f, E::Out}, {end, 0.6f}}));
    p.spinePitch = track(t, {{0, 0}, {r * 0.6f, -0.16f}, {r + 0.06f, 0.24f, E::Out}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r * 0.6f, 0.22f}, {r + 0.06f, -0.12f, E::Out}, {end, 0}});
    p.chestYaw = track(t, {{0, 0}, {r * 0.6f, 0.24f}, {r + 0.06f, -0.22f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r * 0.6f, -0.05f}, {r + 0.06f, 0.10f, E::Out}, {end, 0}});
    stance(p, bump(0.1f, r * 0.7f, end - 0.25f, end, t), 0.18f, -0.18f, 0.04f);
}

void shieldBash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    p.rightWeight = 0.8f * p.leftWeight;
    armL(p, track(t, {{0, 0.2f}, {r - 0.12f, -0.35f}, {r + 0.04f, 0.75f, E::Out}, {end - 0.25f, 0.55f}, {end, 0.2f}}), track(t, {{0, 0.1f}, {r - 0.12f, 0.35f}, {r + 0.04f, -0.10f, E::Out}, {end, 0.1f}}), 0.25f);
    armR(p, track(t, {{0, 0.2f}, {r - 0.12f, 0.6f}, {r + 0.04f, -0.6f, E::Out}, {end, 0.2f}}), -0.5f, 0.9f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.12f, 0.55f}, {r + 0.04f, -0.70f, E::Out}, {end - 0.25f, -0.5f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, 0.10f}, {r + 0.04f, 0.26f, E::Out}, {end, 0}});
    p.headPitch = -0.6f * p.spinePitch;
    p.drop = track(t, {{0, 0}, {r - 0.12f, 0.16f}, {r + 0.04f, 0.10f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.12f, -0.16f}, {r + 0.04f, 0.42f, E::Out}, {end - 0.25f, 0.30f}, {end, 0}});
    stance(p, bump(r - 0.2f, r, end - 0.3f, end, t), 0.40f, -0.26f, 0.08f);
}

void wardRaise(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, hold = end - 0.45f;
    p.rightWeight = envelope(t, end, 0.10f, 0.30f);
    p.leftWeight = 0.9f * p.rightWeight;
    armR(p, track(t, {{0, 0.3f}, {r * 0.5f, 0.7f}, {r, 2.75f, E::Out}, {hold, 2.65f}, {end, 0.3f}}), track(t, {{0, -0.2f}, {r * 0.5f, -0.5f}, {r, 0.20f, E::Out}, {hold, 0.18f}, {end, -0.2f}}),
         track(t, {{0, 0.6f}, {r * 0.5f, 1.4f}, {r, 0.15f, E::Out}, {end, 0.6f}}));
    armL(p, track(t, {{0, 0.4f}, {r, 0.75f}, {hold, 0.75f}, {end, 0.4f}}), track(t, {{0, 0.1f}, {r, 0.40f, E::Out}, {hold, 0.40f}, {end, 0.1f}}), 0.80f);
    p.spinePitch = track(t, {{0, 0}, {r * 0.5f, 0.20f}, {r, -0.20f, E::Out}, {hold, -0.16f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r * 0.5f, 0.26f}, {r, -0.32f, E::Out}, {hold, -0.28f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r * 0.5f, 0.14f}, {r, 0, E::Out}, {end, 0}});
    p.hop = 0.03f * bump(r - 0.05f, r, r, r + 0.12f, t);
    stance(p, bump(0.1f, r, hold, end, t), 0.08f, -0.10f, 0.10f);
}

void staffVerdict(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, lifted = r - 0.16f, stay = end - 0.45f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.12f, 0.35f);
    const float strain = 0.035f * tremble(t, r * 0.3f, lifted, 40.0f);
    armL(p, track(t, {{0, 0.5f}, {r * 0.35f, 1.55f, E::Out}, {lifted, 1.95f}, {r, 0.55f, E::In}, {stay, 0.55f}, {end, 0.5f}}) + strain, track(t, {{0, 0.1f}, {lifted, 0.30f}, {r, 0.05f, E::In}, {end, 0.1f}}),
         track(t, {{0, 1.0f}, {r * 0.35f, 0.15f, E::Out}, {lifted, 0.05f}, {r, 1.0f, E::In}, {end, 1.0f}}));
    armR(p, track(t, {{0, 0.3f}, {r * 0.35f, 1.3f, E::Out}, {lifted, 2.35f}, {r, 0.55f, E::In}, {stay, 0.4f}, {end, 0.3f}}) - strain, track(t, {{0, -0.2f}, {r * 0.35f, -0.9f}, {lifted, 0.55f}, {r, -0.8f, E::In}, {end, -0.2f}}), 0.45f);
    p.spinePitch = track(t, {{0, 0}, {lifted, -0.30f}, {r, 0.42f, E::In}, {stay, 0.32f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {lifted, -0.40f}, {r, 0.05f, E::In}, {end, 0}});
    p.drop = track(t, {{0, 0}, {lifted, 0}, {r, 0.24f, E::In}, {stay, 0.20f}, {end, 0}});
    p.hop = 0.14f * bump(r * 0.35f, lifted, lifted, r, t);
    p.lunge = track(t, {{lifted, 0}, {r, 0.12f, E::In}, {stay, 0.10f}, {end, 0}});
    stance(p, bump(lifted, r, stay, end, t), 0.26f, -0.24f, 0.08f);
}

void barrierBreak(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, rise = end - 0.55f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.05f, 0.35f);
    const float recoil = bump(0.0f, 0.10f, 0.18f, r + 0.1f, t);
    const float slump = track(t, {{0, 0}, {r * 0.6f, 0}, {r + 0.25f, 1, E::In}, {rise, 1}, {end, 0}});
    const float breath = 0.04f * std::sin(t * 6.0f) * slump;
    armR(p, 0.25f + 0.55f * recoil + 0.20f * slump, -0.25f - 0.85f * recoil - 0.10f * slump, 0.5f + 0.2f * recoil);
    armL(p, 0.25f + 0.55f * recoil + 0.15f * slump, 0.25f + 0.85f * recoil + 0.10f * slump, 0.5f + 0.2f * recoil);
    p.spinePitch = -0.42f * recoil + 0.52f * slump + breath;
    p.headPitch = -0.35f * recoil + 0.42f * slump;
    p.spineRoll = 0.12f * slump + 0.08f * shake(t, 0.0f, 6.0f, 30.0f);
    p.lunge = -0.16f * recoil + 0.05f * slump;
    p.drop = 0.30f * slump - 0.3f * breath;
    stance(p, bump(0.02f, 0.15f, rise, end, t), 0.24f, -0.26f, 0.08f);
}

void ropeLash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.06f, 0.22f);
    p.leftWeight = 0.7f * p.rightWeight;
    armR(p, track(t, {{0, 0.4f}, {r - 0.12f, 2.55f}, {r + 0.05f, 1.15f, E::Out}, {r + 0.28f, 0.45f}, {end, 0.3f}}), track(t, {{0, -0.2f}, {r - 0.12f, -0.75f}, {r + 0.10f, 0.70f, E::Out}, {end, -0.1f}}),
         track(t, {{0, 0.7f}, {r - 0.12f, 1.25f}, {r + 0.05f, 0.10f, E::Out}, {end, 0.6f}}));
    armL(p, track(t, {{0, 0.3f}, {r - 0.12f, 0.95f}, {r + 0.10f, -0.35f, E::Out}, {end, 0.3f}}), 0.40f, 0.95f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.12f, -0.60f}, {r + 0.10f, 0.62f, E::Out}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, -0.18f}, {r + 0.06f, 0.30f, E::Out}, {end, 0}});
    p.headPitch = -0.5f * p.spinePitch;
    p.lunge = track(t, {{0, 0}, {r - 0.12f, -0.10f}, {r + 0.06f, 0.24f, E::Out}, {end, 0}});
    p.drop = 0.09f * bump(0.05f, r, r + 0.2f, end, t);
    stance(p, bump(r - 0.1f, r + 0.04f, end - 0.3f, end, t), 0.30f, -0.22f, 0.05f);
}

void hookThrow(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.06f, 0.25f);
    p.leftWeight = p.rightWeight * bump(0.02f, 0.2f, end - 0.3f, end, t);
    const float winding = bump(0.08f, 0.2f, r - 0.16f, r - 0.04f, t);
    armR(p, track(t, {{0, 0.5f}, {0.16f, 2.35f}, {r - 0.10f, 2.75f}, {r + 0.05f, 1.35f, E::Out}, {r + 0.30f, 0.55f}, {end, 0.4f}}) + 0.22f * winding * std::sin(t * 21.0f),
         -0.25f + 0.32f * winding * std::cos(t * 21.0f), track(t, {{0, 0.7f}, {0.16f, 0.55f}, {r - 0.10f, 0.9f}, {r + 0.05f, 0.05f, E::Out}, {r + 0.30f, 1.5f}, {end, 0.7f}}));
    armL(p, track(t, {{0, 0.3f}, {r - 0.1f, 1.30f}, {r + 0.10f, 0.50f, E::Out}, {end, 0.3f}}), 0.20f, track(t, {{0, 0.8f}, {r - 0.1f, 0.25f}, {r + 0.30f, 1.4f}, {end, 0.8f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.1f, -0.50f}, {r + 0.08f, 0.45f, E::Out}, {r + 0.32f, -0.30f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, -0.20f}, {r + 0.06f, 0.30f, E::Out}, {r + 0.32f, -0.12f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.1f, -0.08f}, {r + 0.06f, 0.18f, E::Out}, {r + 0.32f, -0.12f}, {end, 0}});
    stance(p, bump(0.1f, r, end - 0.3f, end, t), 0.26f, -0.24f, 0.05f);
}

void vaultOver(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    const float air = std::clamp((t - r) / tm.dash, 0.0f, 1.0f);
    const float flying = bump(r - 0.02f, r + 0.05f, land - 0.05f, land + 0.04f, t);
    p.rightWeight = p.leftWeight = envelope(t, end, 0.06f, 0.25f);
    const float swing = track(t, {{0, 0.3f}, {r, -0.70f}, {r + 0.14f, 2.45f, E::Out}, {land - 0.04f, 1.3f}, {land + 0.10f, 0.25f}, {end, 0.3f}});
    armR(p, swing, -0.45f, track(t, {{0, 0.7f}, {r + 0.14f, 0.35f}, {land, 0.9f}, {end, 0.7f}}));
    armL(p, swing, 0.45f, track(t, {{0, 0.7f}, {r + 0.14f, 0.35f}, {land, 0.9f}, {end, 0.7f}}));
    p.spinePitch = track(t, {{0, 0}, {r, 0.50f}, {r + 0.14f, -0.15f, E::Out}, {land - 0.12f, 0.65f}, {land + 0.08f, 0.55f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r, -0.3f}, {land, 0.2f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r, 0.34f}, {r + 0.07f, 0, E::Out}, {land, 0}, {land + 0.07f, 0.32f, E::Out}, {end, 0}});
    p.hop = 5.0f * air * (1.0f - air);
    p.legOverride = flying;
    stance(p, flying, 0.26f, -0.10f, 0.08f);
    p.footLift[0] = 0.42f * flying, p.footLift[1] = 0.34f * flying;
    p.footPitch[1] = 0.5f * flying;
}

void wingDive(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.30f);
    const float forward = track(t, {{0, 0.4f}, {r - 0.1f, -0.85f}, {r + 0.12f, 1.75f, E::Out}, {land, 1.55f}, {land + 0.08f, 0.55f, E::Out}, {end, 0.4f}});
    armR(p, forward, track(t, {{0, -0.3f}, {r - 0.1f, -0.75f}, {r + 0.12f, -0.10f}, {end, -0.2f}}), 0.35f);
    armL(p, forward, track(t, {{0, 0.3f}, {r - 0.1f, 0.75f}, {r + 0.12f, 0.10f}, {end, 0.2f}}), 0.35f);
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, -0.42f}, {r + 0.12f, 0.95f, E::Out}, {land, 0.80f}, {land + 0.10f, 0.60f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.1f, 0.10f}, {r + 0.12f, -0.65f, E::Out}, {land, -0.55f}, {end, 0}});
    p.hop = 0.35f * bump(0.05f, r - 0.05f, r, r + 0.2f, t);
    p.drop = track(t, {{0, 0}, {land - 0.02f, 0}, {land + 0.07f, 0.40f, E::Out}, {land + 0.3f, 0.34f}, {end, 0}});
    stance(p, bump(land - 0.08f, land + 0.04f, end - 0.35f, end, t), 0.34f, -0.34f, 0.06f);
}

void gliderCrash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, rise = end - 0.60f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.05f, 0.40f);
    const float flail = bump(0.0f, 0.08f, r * 0.7f, r, t);
    const float slump = track(t, {{0, 0}, {r * 0.7f, 0}, {r + 0.12f, 1, E::In}, {rise, 1}, {end, 0}});
    const float breath = 0.03f * std::sin(t * 5.0f) * slump;
    armR(p, 1.6f * flail + 0.75f * slump + 0.35f * flail * std::sin(t * 32.0f), -0.90f * flail - 0.25f * slump, 0.35f + 0.25f * slump);
    armL(p, 1.6f * flail + 0.95f * slump - 0.35f * flail * std::sin(t * 32.0f), 0.90f * flail + 0.20f * slump, 0.35f + 0.10f * slump);
    p.spinePitch = -0.30f * flail + 0.85f * slump + breath;
    p.headPitch = -0.20f * flail + 0.25f * slump + 0.10f * slump * std::sin(t * 3.0f);
    p.spineRoll = 0.16f * flail * std::sin(t * 18.0f) + 0.10f * slump;
    p.drop = 0.42f * slump - 0.3f * breath;
    stance(p, bump(r * 0.6f, r + 0.05f, rise, end, t), 0.30f, -0.36f, 0.10f);
}

void pistonPunch(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = envelope(t, end, 0.08f, 0.25f);
    p.leftWeight = 0.8f * p.rightWeight;
    const float pressure = 0.04f * tremble(t, r * 0.35f, r - 0.05f, 58.0f);
    armR(p, track(t, {{0, 0.4f}, {r - 0.10f, -0.55f}, {r + 0.03f, 1.50f, E::Out}, {r + 0.25f, 1.40f}, {end, 0.4f}}) + pressure, track(t, {{0, -0.2f}, {r - 0.10f, -0.45f}, {r + 0.03f, 0.15f, E::Out}, {end, -0.2f}}),
         track(t, {{0, 0.9f}, {r - 0.10f, 1.95f}, {r + 0.03f, 0.05f, E::Out}, {r + 0.25f, 0.10f}, {end, 0.9f}}));
    armL(p, track(t, {{0, 0.4f}, {r - 0.10f, 1.15f}, {r + 0.05f, 0.20f, E::Out}, {end, 0.4f}}), 0.30f, 1.55f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.10f, -0.72f}, {r + 0.03f, 0.62f, E::Out}, {r + 0.25f, 0.50f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.10f, 0.08f}, {r + 0.03f, 0.28f, E::Out}, {end, 0}});
    p.headPitch = -0.5f * p.spinePitch;
    p.lunge = track(t, {{0, 0}, {r - 0.10f, -0.18f}, {r + 0.03f, 0.40f, E::Out}, {r + 0.25f, 0.34f}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.10f, 0.18f}, {r + 0.03f, 0.10f}, {end, 0}});
    stance(p, bump(r - 0.18f, r, end - 0.35f, end, t), 0.42f, -0.28f, 0.07f);
}

void signalCall(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, hold = end - 0.40f;
    p.rightWeight = envelope(t, end, 0.08f, 0.30f);
    p.leftWeight = 0.75f * p.rightWeight;
    const float waving = bump(r * 0.5f, r * 0.7f, hold, hold + 0.1f, t) * std::sin(t * 13.0f);
    armR(p, track(t, {{0, 0.3f}, {r * 0.45f, 1.0f}, {r * 0.75f, 2.75f, E::Out}, {hold, 2.70f}, {end, 0.3f}}), -0.10f + 0.28f * waving, track(t, {{0, 0.6f}, {r * 0.45f, 1.5f}, {r * 0.75f, 0.12f, E::Out}, {end, 0.6f}}));
    armL(p, track(t, {{0, 0.3f}, {r, 0.55f}, {end, 0.3f}}), 0.45f, 1.55f);
    p.spinePitch = track(t, {{0, 0}, {r * 0.45f, 0.14f}, {r * 0.75f, -0.24f, E::Out}, {hold, -0.20f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {r * 0.75f, -0.48f, E::Out}, {hold, -0.42f}, {end, 0}});
    stance(p, bump(0.1f, r * 0.7f, hold, end, t), 0.14f, -0.12f, 0.08f);
}

void staffSweep(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.leftWeight = envelope(t, end, 0.08f, 0.25f);
    p.rightWeight = 0.8f * p.leftWeight;
    armL(p, track(t, {{0, 0.5f}, {r - 0.14f, 0.95f}, {r + 0.06f, 1.30f, E::Out}, {end - 0.25f, 0.9f}, {end, 0.5f}}), track(t, {{0, 0.1f}, {r - 0.14f, 1.15f}, {r + 0.06f, -0.55f, E::Out}, {end - 0.25f, -0.35f}, {end, 0.1f}}),
         track(t, {{0, 0.9f}, {r - 0.14f, 0.35f}, {r + 0.06f, 0.10f}, {end, 0.9f}}));
    armR(p, track(t, {{0, 0.2f}, {r - 0.14f, 1.10f}, {r + 0.06f, -0.45f, E::Out}, {end, 0.2f}}), -0.55f, 0.75f);
    p.chestYaw = track(t, {{0, 0}, {r - 0.14f, 0.70f}, {r + 0.06f, -0.75f, E::Out}, {end - 0.25f, -0.45f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.14f, -0.08f}, {r + 0.06f, 0.24f, E::Out}, {end, 0}});
    p.headPitch = -0.5f * p.spinePitch;
    p.lunge = track(t, {{0, 0}, {r - 0.14f, -0.10f}, {r + 0.06f, 0.26f, E::Out}, {end, 0}});
    stance(p, bump(r - 0.15f, r, end - 0.3f, end, t), -0.20f, 0.30f, 0.07f);
}

void broadside(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, raised = r * 0.45f, hold = end - 0.45f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.32f);
    const float strain = 0.02f * tremble(t, raised, r - 0.1f, 36.0f);
    armL(p, track(t, {{0, 0.5f}, {raised, 1.75f, E::Out}, {r - 0.1f, 1.85f}, {hold, 1.7f}, {end, 0.5f}}) + strain, track(t, {{0, 0.1f}, {raised, 0.65f}, {hold, 0.55f}, {end, 0.1f}}), track(t, {{0, 0.9f}, {raised, 0.10f, E::Out}, {hold, 0.15f}, {end, 0.9f}}));
    armR(p, track(t, {{0, 0.3f}, {raised, 2.85f, E::Out}, {r - 0.12f, 2.95f}, {r + 0.05f, 1.40f, E::Out}, {hold, 1.35f}, {end, 0.3f}}), track(t, {{0, -0.2f}, {raised, -0.10f}, {r + 0.05f, 0.0f}, {end, -0.2f}}),
         track(t, {{0, 0.6f}, {raised, 0.10f, E::Out}, {r + 0.05f, 0.0f}, {end, 0.6f}}));
    p.spinePitch = track(t, {{0, 0}, {raised, -0.24f, E::Out}, {r - 0.12f, -0.28f}, {r + 0.05f, 0.22f, E::Out}, {hold, 0.16f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {raised, -0.35f}, {r + 0.05f, -0.10f, E::Out}, {end, 0}});
    p.chestYaw = track(t, {{0, 0}, {raised, -0.20f}, {r + 0.05f, 0.35f, E::Out}, {hold, 0.28f}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.12f, -0.06f}, {r + 0.05f, 0.18f, E::Out}, {hold, 0.15f}, {end, 0}});
    stance(p, bump(raised, r, hold, end, t), 0.28f, -0.20f, 0.07f);
}

void blinkStep(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.06f, 0.25f);
    const float gathered = track(t, {{0, 0}, {r - 0.06f, 1}, {r + 0.10f, 0, E::Out}, {end, 0}});
    const float opened = track(t, {{0, 0}, {r - 0.02f, 0}, {r + 0.14f, 1, E::Out}, {end - 0.1f, 0}});
    armR(p, 0.35f + 0.75f * gathered - 0.25f * opened, -0.15f + 0.70f * gathered - 0.65f * opened, 0.5f + 1.2f * gathered - 0.3f * opened);
    armL(p, 0.35f + 0.75f * gathered - 0.25f * opened, 0.15f - 0.70f * gathered + 0.65f * opened, 0.5f + 1.2f * gathered - 0.3f * opened);
    p.spinePitch = 0.30f * gathered - 0.16f * opened;
    p.headPitch = 0.30f * gathered - 0.12f * opened;
    p.chestYaw = 0.30f * gathered - 0.20f * opened;
    p.drop = 0.16f * gathered;
    stance(p, bump(r, r + 0.1f, end - 0.2f, end, t), 0.18f, -0.14f, 0.05f);
}

void rewindTime(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, hold = r * 0.35f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.30f);
    const float held = bump(0.05f, hold, r - 0.08f, r + 0.10f, t);
    const float turning = (t < r ? t / r : 1.0f) * 2.0f * mm::PI;
    const float fling = track(t, {{0, 0}, {r - 0.08f, 0}, {r + 0.10f, 1, E::Out}, {end, 0}});
    armR(p, 0.35f + held * (1.15f + 0.42f * std::sin(-turning)) + 0.2f * fling, -0.15f + held * 0.42f * std::cos(turning) - 0.75f * fling, 0.6f - 0.30f * held);
    armL(p, 0.35f + held * (1.15f - 0.42f * std::sin(-turning)) + 0.2f * fling, 0.15f + held * 0.42f * std::cos(turning) + 0.75f * fling, 0.6f - 0.30f * held);
    p.spinePitch = -0.10f * held - 0.18f * fling;
    p.headPitch = 0.14f * held - 0.24f * fling;
    p.chestYaw = 0.12f * held * std::sin(-turning);
    p.lunge = -0.08f * held;
    stance(p, bump(0.1f, hold, end - 0.35f, end, t), 0.14f, -0.16f, 0.07f);
}

void hourStrike(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, raised = r * 0.55f, hold = end - 0.45f;
    p.rightWeight = p.leftWeight = envelope(t, end, 0.10f, 0.32f);
    const float strain = 0.025f * tremble(t, raised, r - 0.10f, 32.0f);
    const float lift = track(t, {{0, 0.3f}, {raised, 2.75f, E::Out}, {r - 0.10f, 2.95f}, {r + 0.05f, 0.75f, E::Out}, {hold, 0.70f}, {end, 0.3f}}) + strain;
    const float wide = track(t, {{0, 0.1f}, {raised, 0.55f}, {r - 0.10f, 0.12f}, {r + 0.05f, 0.62f, E::Out}, {hold, 0.55f}, {end, 0.1f}});
    const float bent = track(t, {{0, 0.6f}, {raised, 0.35f}, {r + 0.05f, 0.10f, E::Out}, {hold, 0.2f}, {end, 0.6f}});
    armR(p, lift, -wide, bent);
    armL(p, lift, wide, bent);
    p.spinePitch = track(t, {{0, 0}, {raised, -0.26f, E::Out}, {r - 0.10f, -0.30f}, {r + 0.05f, 0.34f, E::Out}, {hold, 0.26f}, {end, 0}});
    p.headPitch = track(t, {{0, 0}, {raised, -0.36f}, {r + 0.05f, 0.10f, E::Out}, {end, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.10f, 0}, {r + 0.05f, 0.16f, E::Out}, {hold, 0.12f}, {end, 0}});
    p.hop = 0.05f * bump(raised, r - 0.12f, r - 0.10f, r + 0.02f, t);
    stance(p, bump(raised, r, hold, end, t), 0.16f, -0.16f, 0.12f);
}

void voidLance(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, end = tm.length, drawn = r * 0.65f;
    p.rightWeight = envelope(t, end, 0.06f, 0.24f);
    p.leftWeight = 0.85f * p.rightWeight;
    armR(p, track(t, {{0, 0.4f}, {drawn, 0.15f}, {r + 0.05f, 1.55f, E::Out}, {end - 0.25f, 1.45f}, {end, 0.4f}}), track(t, {{0, -0.1f}, {drawn, -0.55f}, {r + 0.05f, 0.08f, E::Out}, {end, -0.1f}}),
         track(t, {{0, 0.7f}, {drawn, 2.0f}, {r + 0.05f, 0.05f, E::Out}, {end - 0.25f, 0.12f}, {end, 0.7f}}));
    armL(p, track(t, {{0, 0.4f}, {drawn, 1.45f}, {r + 0.05f, 0.35f, E::Out}, {end, 0.4f}}), track(t, {{0, 0.1f}, {drawn, 0.10f}, {r + 0.05f, 0.65f, E::Out}, {end, 0.1f}}), track(t, {{0, 0.7f}, {drawn, 0.25f}, {r + 0.05f, 0.9f}, {end, 0.7f}}));
    p.chestYaw = track(t, {{0, 0}, {drawn, -0.50f}, {r + 0.05f, 0.42f, E::Out}, {end - 0.25f, 0.34f}, {end, 0}});
    p.spinePitch = track(t, {{0, 0}, {drawn, -0.06f}, {r + 0.05f, 0.20f, E::Out}, {end, 0}});
    p.lunge = track(t, {{0, 0}, {drawn, -0.08f}, {r + 0.05f, 0.18f, E::Out}, {end, 0}});
    stance(p, bump(r - 0.05f, r + 0.06f, end - 0.25f, end, t), 0.24f, -0.20f, 0.03f);
}

using PoseFn = void (*)(SkillPose&, float, const SkillAnimTiming&);

PoseFn poseFunction(SkillAnim anim) {
    switch (anim) {
        case SkillAnim::EnemyAlert: return alert;
        case SkillAnim::EnemySpawn: return burstOut;
        case SkillAnim::ClawSwipe: return clawSwipe;
        case SkillAnim::Pounce: return pounce;
        case SkillAnim::ScrapToss: return scrapToss;
        case SkillAnim::SignalLob: return signalLob;
        case SkillAnim::TrapPlant: return trapPlant;
        case SkillAnim::HeavySwing: return heavySwing;
        case SkillAnim::BoilerSlam: return boilerSlam;
        case SkillAnim::SteamCharge: return steamCharge;
        case SkillAnim::SteamVent: return steamVent;
        case SkillAnim::PistonRoar: return pistonRoar;
        case SkillAnim::CannonVolley: return cannonVolley;
        case SkillAnim::ScrapMagnet: return scrapMagnet;
        case SkillAnim::Overpressure: return overpressure;
        case SkillAnim::SporePuff: return sporePuff;
        case SkillAnim::ReedLash: return reedLash;
        case SkillAnim::EyeBolt: return eyeBolt;
        case SkillAnim::RootDrink: return rootDrink;
        case SkillAnim::GauntletSweep: return gauntletSweep;
        case SkillAnim::LanternRain: return lanternRain;
        case SkillAnim::RootGrasp: return rootGrasp;
        case SkillAnim::FurnaceBreath: return furnaceBreath;
        case SkillAnim::ForgeRain: return forgeRain;
        case SkillAnim::Overheat: return overheat;
        case SkillAnim::SwordCleave: return swordCleave;
        case SkillAnim::HexCast: return hexCast;
        case SkillAnim::ShieldBash: return shieldBash;
        case SkillAnim::WardRaise: return wardRaise;
        case SkillAnim::StaffVerdict: return staffVerdict;
        case SkillAnim::BarrierBreak: return barrierBreak;
        case SkillAnim::RopeLash: return ropeLash;
        case SkillAnim::HookThrow: return hookThrow;
        case SkillAnim::Vault: return vaultOver;
        case SkillAnim::WingDive: return wingDive;
        case SkillAnim::GliderCrash: return gliderCrash;
        case SkillAnim::PistonPunch: return pistonPunch;
        case SkillAnim::SignalCall: return signalCall;
        case SkillAnim::StaffSweep: return staffSweep;
        case SkillAnim::Broadside: return broadside;
        case SkillAnim::Blink: return blinkStep;
        case SkillAnim::Rewind: return rewindTime;
        case SkillAnim::HourStrike: return hourStrike;
        case SkillAnim::VoidLance: return voidLance;
        default: return nullptr;
    }
}
}  // namespace

const SkillAnimTiming& skillAnimTiming(SkillAnim anim) {
    static const auto table = [] {
        std::array<SkillAnimTiming, size_t(SkillAnim::Total)> timing{};
        auto set = [&](SkillAnim which, float release, float dash, float length) { timing[size_t(which)] = {release, dash, length}; };
        set(SkillAnim::EnemyAlert, 0.45f, 0, 1.0f);
        set(SkillAnim::EnemySpawn, 0.9f, 0, 1.25f);
        set(SkillAnim::ClawSwipe, 0.3f, 0, 0.75f);
        set(SkillAnim::Pounce, 0.38f, 0.35f, 1.15f);
        set(SkillAnim::ScrapToss, 0.42f, 0, 0.9f);
        set(SkillAnim::SignalLob, 0.52f, 0, 1.05f);
        set(SkillAnim::TrapPlant, 0.65f, 0, 1.15f);
        set(SkillAnim::HeavySwing, 0.55f, 0, 1.15f);
        set(SkillAnim::BoilerSlam, 0.95f, 0, 1.75f);
        set(SkillAnim::SteamCharge, 0.85f, 0.55f, 1.95f);
        set(SkillAnim::SteamVent, 0.85f, 0, 1.75f);
        set(SkillAnim::PistonRoar, 0.8f, 0, 1.9f);
        set(SkillAnim::CannonVolley, 0.9f, 0, 2.1f);
        set(SkillAnim::ScrapMagnet, 1.1f, 0, 2.1f);
        set(SkillAnim::Overpressure, 1.7f, 0, 2.8f);
        set(SkillAnim::SporePuff, 0.75f, 0, 1.35f);
        set(SkillAnim::ReedLash, 0.55f, 0, 1.15f);
        set(SkillAnim::EyeBolt, 0.55f, 0, 1.05f);
        set(SkillAnim::RootDrink, 1.6f, 0, 2.5f);
        set(SkillAnim::GauntletSweep, 0.65f, 0, 1.35f);
        set(SkillAnim::LanternRain, 1.1f, 0, 2.3f);
        set(SkillAnim::RootGrasp, 1.2f, 0, 2.2f);
        set(SkillAnim::FurnaceBreath, 1.0f, 0, 2.3f);
        set(SkillAnim::ForgeRain, 1.2f, 0, 2.5f);
        set(SkillAnim::Overheat, 0.5f, 0, 3.0f);
        set(SkillAnim::SwordCleave, 0.42f, 0, 0.95f);
        set(SkillAnim::HexCast, 0.60f, 0, 1.15f);
        set(SkillAnim::ShieldBash, 0.50f, 0, 1.05f);
        set(SkillAnim::WardRaise, 0.75f, 0, 1.55f);
        set(SkillAnim::StaffVerdict, 1.5f, 0, 2.6f);
        set(SkillAnim::BarrierBreak, 0.35f, 0, 2.4f);
        set(SkillAnim::RopeLash, 0.50f, 0, 1.10f);
        set(SkillAnim::HookThrow, 0.70f, 0, 1.40f);
        set(SkillAnim::Vault, 0.26f, 0.55f, 1.15f);
        set(SkillAnim::WingDive, 0.80f, 0.45f, 1.75f);
        set(SkillAnim::GliderCrash, 0.40f, 0, 2.6f);
        set(SkillAnim::PistonPunch, 0.60f, 0, 1.30f);
        set(SkillAnim::SignalCall, 0.80f, 0, 1.75f);
        set(SkillAnim::StaffSweep, 0.55f, 0, 1.25f);
        set(SkillAnim::Broadside, 1.10f, 0, 2.5f);
        set(SkillAnim::Blink, 0.50f, 0, 1.05f);
        set(SkillAnim::Rewind, 1.20f, 0, 2.1f);
        set(SkillAnim::HourStrike, 1.05f, 0, 2.2f);
        set(SkillAnim::VoidLance, 0.55f, 0, 1.15f);
        return timing;
    }();
    return table[std::min(size_t(anim), table.size() - 1)];
}

SkillPose enemySkillPose(SkillAnim anim, float sec) {
    SkillPose p;
    const SkillAnimTiming& tm = skillAnimTiming(anim);
    const PoseFn pose = poseFunction(anim);
    if (!pose || sec < 0 || sec > tm.length) return p;
    pose(p, sec, tm);
    const bool startsFolded = anim == SkillAnim::EnemySpawn;
    p.weight = startsFolded ? 1.0f - smoothRange(tm.length - 0.2f, tm.length, sec) : envelope(sec, tm.length, 0.06f, 0.15f);
    return p;
}

float bodyPresence(const CharacterState& state) {
    if (state.action != Action::Skill || (state.skillAnim != SkillAnim::Blink && state.skillAnim != SkillAnim::Rewind)) return 1.0f;
    return smoothRange(0.0f, VANISH_SECONDS, std::abs(state.actionTime - skillAnimTiming(state.skillAnim).release));
}

}  // namespace game

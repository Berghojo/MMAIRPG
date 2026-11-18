#include "game/sim/skill_anim.hpp"

#include <algorithm>

#include "engine/core/vecmath.hpp"  // PI
#include "game/sim/anim_layers.hpp"

namespace game {

namespace {
using E = Ease;
constexpr float TAU = 2.0f * mm::PI;

/** A layer weight that rises over [0, in] and falls over the last `out` seconds of `len`. */
float envelope(float sec, float len, float in, float out) { return bump(0.0f, in, len - out, len, sec); }

void armR(SkillPose& p, float fwd, float out, float elbow, float twist = 0) { p.rFwd = fwd, p.rOut = out, p.rElbow = elbow, p.rTwist = twist; }
void armL(SkillPose& p, float fwd, float out, float elbow) { p.lFwd = fwd, p.lOut = out, p.lElbow = elbow; }
void feet(SkillPose& p, float fwdL, float fwdR, float sideL = 0, float sideR = 0) {
    p.footFwd[0] = fwdL, p.footFwd[1] = fwdR, p.footSide[0] = sideL, p.footSide[1] = sideR;
}

// ---------------------------------------------------------------------------- Bollwerk (sabre right, tower shield left)

/** Kesselpfeife: inhale (rises, leans back), the sabre hand brings the brass whistle to the mouth, then the blast:
 * chest thrown out, shield swung wide, a tremble while the steam screams. */
void hornBlast(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wR = envelope(t, L, 0.14f, 0.25f);
    p.wL = envelope(t, L, 0.18f, 0.25f) * 0.6f;
    const float blow = bump(r - 0.03f, r + 0.04f, L - 0.3f, L - 0.12f, t);
    const float tremble = std::sin(t * 70.0f) * 0.025f * blow;
    armR(p, track(t, {{0, 1.6f}, {r - 0.07f, 2.1f}, {L, 2.0f}}) + tremble, -0.35f, 2.35f, 0.3f);
    armL(p, 0.55f, 0.55f + 0.1f * blow, 1.2f);  // the shield swung wide: the chest opens
    p.spinePitch = track(t, {{0, 0}, {r - 0.05f, -0.24f}, {r + 0.03f, -0.08f, E::Out}, {L - 0.3f, -0.12f}, {L, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.05f, -0.18f}, {r + 0.05f, -0.1f}, {L - 0.25f, -0.1f}, {L, 0}});
    p.chestYaw = track(t, {{0, 0}, {r - 0.05f, 0.12f}, {r + 0.05f, 0.0f, E::Out}, {L, 0}}) + tremble;
    p.drop = track(t, {{0, 0}, {r - 0.06f, -0.025f}, {r + 0.04f, 0.07f, E::Out}, {L - 0.25f, 0.06f}, {L, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.06f, -0.04f}, {r + 0.04f, 0.03f, E::Out}, {L, 0}});
    const float st = bump(0.05f, r, L - 0.25f, L, t);  // feet set wide for the blast
    feet(p, 0.12f * st, -0.1f * st, 0.06f * st, -0.06f * st);
}

/** Dampfschild: the shield is lifted, slammed down in front and braced: low, wide, the sabre tucked behind. */
void shieldPlant(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wL = envelope(t, L, 0.08f, 0.22f);
    p.wR = envelope(t, L, 0.12f, 0.22f) * 0.8f;
    const float since = t - r;
    const float shudder = since > 0 ? std::exp(-since * 22.0f) * std::sin(since * 60.0f) : 0.0f;
    armL(p, track(t, {{0, 1.0f}, {r - 0.08f, 1.65f}, {r, 1.2f, E::In}, {L, 1.15f}}) + 0.06f * shudder,
         track(t, {{0, -0.1f}, {r - 0.08f, -0.05f}, {r, -0.2f, E::In}, {L, -0.2f}}),
         track(t, {{0, 1.5f}, {r - 0.08f, 2.0f}, {r, 1.3f, E::In}, {L, 1.35f}}));
    armR(p, 0.55f, -0.25f, 1.45f, 0.4f);  // the sabre drawn in behind the shield
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, -0.06f}, {r, 0.3f, E::In}, {L - 0.25f, 0.24f}, {L, 0}}) + 0.05f * shudder;
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, 0.1f}, {r, -0.18f, E::In}, {L - 0.25f, -0.15f}, {L, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.08f, -0.03f}, {r, 0.2f, E::In}, {r + 0.12f, 0.17f}, {L - 0.25f, 0.17f}, {L, 0}});
    p.headPitch = -0.15f * bump(r - 0.05f, r, L - 0.3f, L, t);  // eyes over the shield's rim
    const float st = bump(r - 0.1f, r, L - 0.25f, L, t);
    feet(p, 0.2f * st, -0.18f * st, 0.06f * st, -0.06f * st);
}

/** Kolbenramme: crouch behind the shield, the shield-first lunge (the sim's dash carries the body), the impact
 * jolts the body back, recover. The feet bound through the travel instead of striding. */
void shieldRam(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, hit = tm.impact(), L = tm.length;
    p.wL = envelope(t, L, 0.08f, 0.25f);
    p.wR = envelope(t, L, 0.1f, 0.25f) * 0.8f;
    const float since = t - hit;
    const float jolt = since > 0 ? std::exp(-since * 14.0f) * (1.0f - std::exp(-since * 90.0f)) : 0.0f;
    armL(p, track(t, {{0, 1.0f}, {r, 0.85f}, {r + 0.08f, 1.35f, E::Out}, {hit, 1.4f}, {L, 1.1f}}) - 0.25f * jolt, 0.0f,
         track(t, {{0, 1.5f}, {r, 1.95f}, {r + 0.08f, 1.1f, E::Out}, {hit, 1.0f}, {L, 1.4f}}) + 0.4f * jolt);
    armR(p, 0.15f, -0.45f, 1.2f, 0.3f);
    p.spinePitch = track(t, {{0, 0}, {r, 0.38f}, {r + 0.08f, 0.55f}, {hit, 0.5f}, {hit + 0.12f, 0.12f, E::Out}, {L, 0}}) - 0.25f * jolt;
    p.chestYaw = track(t, {{0, 0}, {r, -0.3f}, {hit, -0.4f}, {L, 0}});  // the shield shoulder leads
    p.drop = track(t, {{0, 0}, {r, 0.16f}, {r + 0.06f, 0.1f}, {hit, 0.12f}, {hit + 0.1f, 0.16f}, {L, 0}});
    p.lunge = -0.12f * jolt + track(t, {{0, 0}, {r, -0.06f}, {r + 0.06f, 0.08f}, {hit, 0.1f}, {L, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r, 0.1f}, {hit, 0.18f}, {hit + 0.12f, 0.02f}, {L, 0}});
    // travel: a low bound, lead (left) foot reaching, the rear leg pushing; the feet clear the ground (21 m/s)
    const float travel = bump(r - 0.04f, r + 0.03f, hit - 0.03f, hit + 0.06f, t);
    const float bound = std::sin(std::clamp((t - r) / std::max(hit - r, 1e-3f), 0.0f, 1.0f) * mm::PI);
    p.legOverride = travel;
    feet(p, track(t, {{0, 0}, {r, 0.1f}, {hit, 0.38f}, {L, 0.25f}}), track(t, {{0, 0}, {r, -0.25f}, {hit, -0.42f}, {L, -0.2f}}), 0.02f, -0.02f);
    p.footLift[0] = 0.07f * travel + 0.05f * bound * travel;
    p.footLift[1] = 0.14f * travel * bound;
    p.footPitch[1] = 0.6f * travel;
    p.hop = 0.06f * bound * travel;
}

/** Ueberdruckventil: rise on the toes with the sabre fist high and the shield up, slam both down, the vent bursts
 * out of the armour: a deep, wide, shuddering stance. */
void ventSlam(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wR = envelope(t, L, 0.1f, 0.25f);
    p.wL = envelope(t, L, 0.1f, 0.25f) * 0.85f;
    const float since = t - r;
    const float shudder = since > 0 ? std::exp(-since * 9.0f) * std::sin(since * 75.0f) : 0.0f;
    armR(p, track(t, {{0, 1.2f}, {r - 0.09f, 2.65f}, {r, 0.55f, E::In}, {L, 0.6f}}), track(t, {{0, -0.3f}, {r - 0.09f, -0.2f}, {r, -0.45f}, {L, -0.45f}}),
         track(t, {{0, 1.0f}, {r - 0.09f, 1.2f}, {r, 0.25f, E::In}, {L, 0.4f}}));
    armL(p, track(t, {{0, 1.0f}, {r - 0.09f, 1.5f}, {r, 0.7f, E::In}, {L, 0.85f}}), 0.25f, track(t, {{0, 1.5f}, {r - 0.09f, 1.7f}, {r, 1.1f, E::In}, {L, 1.2f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.09f, -0.2f}, {r, 0.52f, E::In}, {L - 0.3f, 0.4f}, {L, 0}}) + 0.05f * shudder;
    p.spineRoll = 0.04f * shudder;
    p.drop = track(t, {{0, 0}, {r - 0.09f, -0.04f}, {r, 0.3f, E::In}, {r + 0.08f, 0.26f}, {L - 0.25f, 0.24f}, {L, 0}}) + 0.015f * shudder;
    p.headPitch = track(t, {{0, 0}, {r - 0.09f, -0.15f}, {r, 0.1f}, {L, 0}});
    const float st = bump(r - 0.12f, r, L - 0.25f, L, t);
    feet(p, 0.06f * st, -0.04f * st, 0.12f * st, -0.12f * st);
    p.footLift[0] = p.footLift[1] = 0.04f * bump(r - 0.15f, r - 0.1f, r - 0.05f, r, t);  // the stamp
}

// ---------------------------------------------------------------------------- Feldscher (lantern staff right, left hand free)

/** Heiltinktur: the free hand pulls the tincture from the belt, then a quick backhand flick towards the ally. */
void tinctureFlick(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wL = envelope(t, L, 0.08f, 0.2f);
    armL(p, track(t, {{0, 0.1f}, {r - 0.14f, -0.3f}, {r - 0.06f, 0.2f}, {r, 1.35f, E::Out}, {r + 0.1f, 1.45f}, {L, 0.8f}}),
         track(t, {{0, 0.1f}, {r - 0.14f, -0.15f}, {r - 0.06f, -0.2f}, {r, 0.45f, E::Out}, {r + 0.1f, 0.55f}, {L, 0.3f}}),
         track(t, {{0, 0.6f}, {r - 0.14f, 1.4f}, {r - 0.06f, 1.9f}, {r, 0.2f, E::Out}, {L, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.06f, -0.4f}, {r, 0.3f, E::Out}, {r + 0.12f, 0.35f}, {L, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, 0.08f}, {r, -0.02f}, {L, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.14f, 0.25f}, {r - 0.04f, 0.0f}, {L, 0}});  // a glance down at the belt
    p.drop = 0.04f * bump(r - 0.08f, r, r + 0.05f, L, t);
}

/** Heilnebel: the lantern staff is raised high in both hands, then driven into the ground; the mist pours out. */
void mistPlant(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wR = envelope(t, L, 0.12f, 0.25f);
    p.wL = envelope(t, L, 0.14f, 0.25f);
    const float since = t - r;
    const float jar = since > 0 ? std::exp(-since * 20.0f) * std::sin(since * 55.0f) : 0.0f;
    armR(p, track(t, {{0, 0.5f}, {r - 0.13f, 2.3f}, {r, 0.85f, E::In}, {L, 0.8f}}) + 0.05f * jar, track(t, {{0, -0.25f}, {r - 0.13f, -0.15f}, {r, -0.12f}, {L, -0.2f}}),
         track(t, {{0, 1.0f}, {r - 0.13f, 0.55f}, {r, 0.6f}, {L, 0.75f}}), 0.3f);
    armL(p, track(t, {{0, 0.3f}, {r - 0.13f, 2.1f}, {r, 1.05f, E::In}, {L, 1.1f}}), track(t, {{0, 0.2f}, {r - 0.13f, -0.05f}, {r, 0.55f}, {L, 0.6f}}),
         track(t, {{0, 0.6f}, {r - 0.13f, 0.7f}, {r, 0.25f}, {L, 0.3f}}));
    p.spinePitch = track(t, {{0, 0}, {r - 0.13f, -0.18f}, {r, 0.3f, E::In}, {L - 0.25f, 0.2f}, {L, 0}}) + 0.04f * jar;
    p.headPitch = track(t, {{0, 0}, {r - 0.13f, -0.2f}, {r, 0.15f}, {L, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.13f, -0.03f}, {r, 0.13f, E::In}, {L - 0.25f, 0.1f}, {L, 0}});
    const float st = bump(r - 0.15f, r, L - 0.25f, L, t);
    feet(p, 0.16f * st, -0.06f * st, 0.03f * st, -0.03f * st);
}

/** Notventil: drop to one knee (right knee down), the free hand reaches out and presses the valve, hold, rise. */
void kneelTreat(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    const float k = track(t, {{0, 0}, {r - 0.1f, 1, E::Smooth}, {L - 0.3f, 1}, {L, 0}});  // kneel weight
    p.wL = envelope(t, L, 0.15f, 0.3f);
    p.wR = envelope(t, L, 0.15f, 0.3f) * 0.8f;
    const float press = bump(r - 0.06f, r, r + 0.12f, r + 0.3f, t);
    armL(p, 0.95f + 0.25f * press, 0.15f, 0.7f - 0.55f * press);
    armR(p, 0.45f, -0.35f, 0.55f, 0.2f);  // the staff planted at the side
    p.spinePitch = 0.38f * k + 0.1f * press;
    p.headPitch = 0.3f * k;
    p.drop = 0.43f * k;
    p.legOverride = k;
    feet(p, 0.32f * k, -0.36f * k, 0.03f * k, -0.02f * k);
    p.footLift[1] = 0.03f * k + 0.06f * bump(0.0f, 0.12f, 0.18f, r - 0.1f, t) + 0.06f * bump(L - 0.3f, L - 0.2f, L - 0.12f, L, t);
    p.footLift[0] = 0.05f * bump(0.0f, 0.08f, 0.14f, r - 0.12f, t);  // the step forward
    p.footPitch[1] = 1.15f * k;  // the rear foot on its toes, knee on the ground
}

/** Saeurephiole: the free hand winds back over the shoulder and hurls the vial overhand; the staff hand balances. */
void vialThrow(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wL = envelope(t, L, 0.06f, 0.18f);
    armL(p, track(t, {{0, 0.3f}, {r - 0.08f, 2.75f}, {r, 1.7f, E::Out}, {r + 0.12f, 0.75f}, {L, 0.4f}}),
         track(t, {{0, 0.2f}, {r - 0.08f, 0.45f}, {r, 0.15f, E::Out}, {r + 0.12f, -0.15f}, {L, 0.1f}}),
         track(t, {{0, 0.6f}, {r - 0.08f, 1.9f}, {r, 0.35f, E::Out}, {r + 0.12f, 0.4f}, {L, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, 0.42f}, {r, -0.3f, E::Out}, {r + 0.12f, -0.42f}, {L, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, -0.14f}, {r, 0.18f, E::Out}, {r + 0.12f, 0.22f}, {L, 0}});
    p.spineRoll = track(t, {{0, 0}, {r - 0.08f, 0.08f}, {r + 0.1f, -0.06f}, {L, 0}});
    const float st = bump(0.0f, r - 0.05f, r + 0.15f, L, t);
    feet(p, -0.08f * st, 0.14f * st);  // right foot forward: the throw steps over it
    p.lunge = track(t, {{0, 0}, {r - 0.08f, -0.05f}, {r + 0.05f, 0.06f}, {L, 0}});
}

// ---------------------------------------------------------------------------- Klinge (cleavers in both hands)

/** Hakensprung: deep crouch, arms swung back; take-off with both cleavers swung up overhead; the arc (the sim's dash
 * carries the body forward, the animation lifts it); landing strike with both blades driven down; recover. */
void hookLeap(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), L = tm.length;
    p.wR = p.wL = envelope(t, L, 0.06f, 0.25f);
    const float tau = std::clamp((t - r) / std::max(land - r, 1e-3f), 0.0f, 1.0f);
    const float air = t > r && t < land ? 1.0f : 0.0f;
    p.hop = 4.0f * 1.0f * tau * (1.0f - tau) * air;
    const float arms = track(t, {{0, 0.3f}, {r, -0.55f}, {r + 0.1f, 2.6f, E::Out}, {land - 0.06f, 2.75f}, {land, 0.6f, E::In}, {land + 0.12f, 0.45f}, {L, 0.4f}});
    const float elbow = track(t, {{0, 0.5f}, {r, 0.35f}, {r + 0.1f, 1.0f}, {land - 0.06f, 1.2f}, {land, 0.1f, E::In}, {L, 0.4f}});
    armR(p, arms, track(t, {{0, -0.3f}, {r, -0.25f}, {land - 0.06f, -0.35f}, {land, -0.5f}, {L, -0.45f}}), elbow);
    armL(p, arms, track(t, {{0, 0.3f}, {r, 0.25f}, {land - 0.06f, 0.35f}, {land, 0.5f}, {L, 0.45f}}), elbow);
    p.spinePitch = track(t, {{0, 0}, {r, 0.42f}, {r + 0.08f, -0.15f}, {land - 0.06f, -0.12f}, {land, 0.6f, E::In}, {land + 0.12f, 0.5f}, {L, 0}});
    p.drop = track(t, {{0, 0}, {r, 0.24f}, {r + 0.06f, 0.0f}, {land, 0.0f}, {land + 0.05f, 0.3f, E::Out}, {land + 0.15f, 0.26f}, {L, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r, 0.12f}, {r + 0.1f, -0.05f}, {land, 0.12f}, {L, 0}});
    // feet: planted in the crouch, tucked in the air (left knee leads), staggered landing
    const float tuck = air * std::sin(tau * mm::PI);
    p.legOverride = bump(r - 0.03f, r + 0.02f, land + 0.08f, land + 0.2f, t);
    feet(p, track(t, {{0, 0}, {r, 0.04f}, {land, 0.22f}, {L, 0.15f}}), track(t, {{0, 0}, {r, -0.12f}, {land, -0.2f}, {L, -0.12f}}), 0.03f, -0.03f);
    p.footLift[0] = 0.32f * tuck;
    p.footLift[1] = 0.22f * tuck;
    p.footPitch[0] = -0.2f * tuck;
    p.footPitch[1] = 0.5f * tuck + 0.4f * bump(r - 0.1f, r - 0.02f, r, r + 0.06f, t);  // toes push off
}

/** Kreiselhieb: wind the torso to the left with both cleavers flung out wide, then the whole body whirls once round
 * (the blades sweep everything around), feet pivoting close together; settle back into the guard. */
void spinCleave(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    const float s0 = r - 0.12f, s1 = r + 0.2f;  // the turn: its middle is the release (the hit all around)
    p.wR = p.wL = envelope(t, L, 0.08f, 0.2f);
    const float out = bump(0.0f, s0, s1, L - 0.05f, t);
    armR(p, 1.35f, -1.25f * out - 0.2f, 0.3f, -0.4f);
    armL(p, 1.35f, 1.25f * out + 0.2f, 0.3f);
    p.chestYaw = track(t, {{0, 0}, {s0, 0.55f}, {r, 0.0f}, {s1, -0.25f}, {L, 0}});
    p.spin = track(t, {{0, 0}, {s0, 0.15f}, {s1, -TAU, E::Smooth}});
    p.spinePitch = track(t, {{0, 0}, {s0, 0.12f}, {r, 0.2f}, {s1, 0.15f}, {L, 0}});
    p.spineRoll = 0.12f * bump(s0, r, r, s1, t);  // leans out of the turn
    p.drop = track(t, {{0, 0}, {s0, 0.12f}, {s1, 0.1f}, {L, 0}});
    p.legOverride = bump(s0 - 0.06f, s0, s1, s1 + 0.1f, t);
    feet(p, 0.0f, 0.0f, -0.02f, 0.02f);
    p.footLift[0] = 0.07f * bump(s0, r - 0.04f, r + 0.04f, s1, t);  // pivot on the right foot, the left sweeps round
    p.footLift[1] = 0.035f * bump(s0, r - 0.04f, r + 0.04f, s1, t);
}

/** Saegezahn: the right cleaver wound high behind the shoulder, a heavy diagonal hack down across the body, then
 * the serrated edge saws on through (two short drags) before the blade is torn free. */
void sawSlash(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wR = envelope(t, L, 0.06f, 0.22f);
    p.wL = envelope(t, L, 0.1f, 0.22f) * 0.8f;
    const float saw = bump(r, r + 0.03f, r + 0.22f, r + 0.3f, t) * std::sin((t - r) * 2.0f * TAU);
    armR(p, track(t, {{0, 1.2f}, {r - 0.08f, 2.55f, E::Smooth}, {r, 1.0f, E::In}, {r + 0.25f, 0.85f}, {L, 0.9f}}) + 0.12f * saw,
         track(t, {{0, -0.4f}, {r - 0.08f, -0.95f}, {r, 0.3f, E::In}, {r + 0.25f, 0.45f}, {L, 0.2f}}),
         track(t, {{0, 0.6f}, {r - 0.08f, 1.45f}, {r, 0.25f, E::In}, {L, 0.4f}}) - 0.18f * saw, 0.4f);
    armL(p, -0.25f, 0.65f, 0.5f);  // the off blade swung back for balance
    p.chestYaw = track(t, {{0, 0}, {r - 0.08f, -0.65f}, {r, 0.45f, E::In}, {r + 0.25f, 0.6f}, {L, 0}}) + 0.05f * saw;
    p.spinePitch = track(t, {{0, 0}, {r - 0.08f, -0.14f}, {r, 0.38f, E::In}, {r + 0.25f, 0.32f}, {L, 0}});
    p.spineRoll = track(t, {{0, 0}, {r - 0.08f, -0.1f}, {r, 0.12f}, {L, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.08f, 0.0f}, {r, 0.16f, E::In}, {r + 0.25f, 0.14f}, {L, 0}});
    p.lunge = track(t, {{0, 0}, {r - 0.08f, -0.03f}, {r, 0.12f}, {L, 0}});
    const float st = bump(r - 0.15f, r, L - 0.2f, L, t);
    feet(p, 0.24f * st, -0.06f * st);
    p.footLift[0] = 0.05f * bump(r - 0.16f, r - 0.1f, r - 0.06f, r, t);  // the step into the hack
}

/** Ueberdruck: both cleavers crossed in front, gathering (hunched, low); the blades are scraped apart in a shower of
 * sparks, arms flung out and down, chest out, a roar; a trembling hold. */
void powerUp(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wR = p.wL = envelope(t, L, 0.1f, 0.25f);
    const float hold = bump(r, r + 0.05f, L - 0.3f, L - 0.15f, t);
    const float tremble = std::sin(t * 63.0f) * 0.03f * hold;
    const float fwd = track(t, {{0, 0.5f}, {r - 0.12f, 1.35f}, {r - 0.03f, 1.3f}, {r + 0.05f, 0.45f, E::Out}, {L, 0.4f}});
    const float in = track(t, {{0, 0.0f}, {r - 0.12f, -0.5f}, {r - 0.03f, -0.42f}, {r + 0.05f, 1.05f, E::Out}, {L, 0.9f}});  // + = out
    const float elbow = track(t, {{0, 0.5f}, {r - 0.12f, 1.3f}, {r - 0.03f, 1.2f}, {r + 0.05f, 0.35f, E::Out}, {L, 0.4f}});
    armR(p, fwd + tremble, -in, elbow, -0.3f);
    armL(p, fwd - tremble, in, elbow);
    p.spinePitch = track(t, {{0, 0}, {r - 0.12f, 0.28f}, {r - 0.03f, 0.3f}, {r + 0.05f, -0.22f, E::Out}, {L - 0.25f, -0.18f}, {L, 0}});
    p.headPitch = track(t, {{0, 0}, {r - 0.12f, 0.2f}, {r + 0.05f, -0.25f}, {L - 0.25f, -0.2f}, {L, 0}});
    p.drop = track(t, {{0, 0}, {r - 0.12f, 0.1f}, {r + 0.05f, 0.14f}, {L - 0.25f, 0.12f}, {L, 0}});
    p.spineRoll = tremble;
    const float st = bump(r - 0.1f, r + 0.05f, L - 0.25f, L, t);
    feet(p, 0.04f * st, -0.04f * st, 0.08f * st, -0.08f * st);
}

// ---------------------------------------------------------------------------- Schuetze (rifle in both hands)

/** Dampfbuechse: the rifle comes up to the shoulder, a breath, the heavy shot kicks the muzzle up and the shoulder
 * back, then the tank vents with the rifle tilted off the shoulder. */
void aimedShot(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.rifleAim = true;
    p.rifleGrip = t < L - 0.32f || t > L - 0.06f;  // the off hand lets go for the vent
    const float vent = bump(L - 0.32f, L - 0.22f, L - 0.12f, L - 0.02f, t);
    p.wR = vent;
    armR(p, 0.85f, -0.35f, 1.5f, 0.8f);
    p.kick = 1.6f * recoilKick(t - r);
    p.spinePitch = track(t, {{0, 0}, {r - 0.06f, 0.08f}, {r, 0.06f}, {L, 0}}) - 0.05f * vent;
    p.headPitch = 0.08f * bump(0.05f, r - 0.06f, r + 0.1f, L - 0.3f, t);  // cheek on the stock
    p.lunge = -0.04f * recoilKick(t - r) * 1.6f;
    const float st = bump(0.0f, r - 0.08f, L - 0.2f, L, t);
    feet(p, 0.14f * st, -0.12f * st, 0.03f * st, -0.04f * st);  // bladed, braced
    p.drop = 0.05f * st;
}

/** Schrotfaecher: rifle dropped to the hip in both hands, a sweep from right to left across the arc, the five-ball
 * blast fired in the middle of it with a big kick, the sweep carries on and settles. */
void hipFan(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.rifleAim = true;
    p.rifleGrip = true;
    p.wR = envelope(t, L, 0.08f, 0.2f);
    armR(p, 0.75f, -0.3f, 1.45f, 0.2f);
    p.kick = 2.2f * recoilKick(t - r);
    p.chestYaw = track(t, {{0, 0}, {r - 0.1f, -0.5f}, {r + 0.12f, 0.5f, E::Linear}, {r + 0.2f, 0.55f}, {L, 0}});
    p.spinePitch = track(t, {{0, 0}, {r - 0.1f, 0.12f}, {L - 0.2f, 0.1f}, {L, 0}}) - 0.12f * recoilKick(t - r);
    p.drop = 0.1f * bump(0.0f, r - 0.1f, L - 0.2f, L, t);
    p.lunge = -0.06f * recoilKick(t - r);
    const float st = bump(0.0f, r - 0.1f, L - 0.2f, L, t);
    feet(p, 0.1f * st, -0.1f * st, 0.08f * st, -0.08f * st);
}

/** Druckgranate: the free hand pulls the grenade off the belt and yanks the pin, winds back overhead, lobs it high;
 * the rifle hangs in the right hand. */
void grenadeLob(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, L = tm.length;
    p.wL = envelope(t, L, 0.06f, 0.2f);
    p.wR = envelope(t, L, 0.1f, 0.2f) * 0.8f;
    armR(p, 0.45f, -0.3f, 0.75f, 0.3f);  // the rifle lowered in the right hand
    const float yank = bump(0.12f, 0.15f, 0.17f, 0.22f, t);
    armL(p, track(t, {{0, 0.2f}, {0.12f, 0.55f}, {0.2f, 0.7f}, {r - 0.06f, 2.7f}, {r, 2.0f, E::Out}, {r + 0.14f, 1.1f}, {L, 0.5f}}),
         track(t, {{0, 0.1f}, {0.12f, -0.25f}, {0.2f, 0.1f}, {r - 0.06f, 0.35f}, {r, 0.2f}, {L, 0.15f}}) + 0.2f * yank,
         track(t, {{0, 0.6f}, {0.12f, 1.9f}, {0.2f, 1.6f}, {r - 0.06f, 1.7f}, {r, 0.35f, E::Out}, {L, 0.5f}}));
    p.chestYaw = track(t, {{0, 0}, {0.15f, -0.1f}, {r - 0.06f, 0.4f}, {r, -0.25f, E::Out}, {r + 0.14f, -0.35f}, {L, 0}});
    p.spinePitch = track(t, {{0, 0}, {0.15f, 0.12f}, {r - 0.06f, -0.2f}, {r, 0.1f, E::Out}, {L, 0}});
    p.headPitch = track(t, {{0, 0}, {0.13f, 0.3f}, {0.22f, 0.0f}, {r, -0.12f}, {L, 0}});  // looks at the pin, then the arc
    const float st = bump(0.1f, r - 0.05f, r + 0.15f, L, t);
    feet(p, -0.06f * st, 0.16f * st);
    p.lunge = track(t, {{0, 0}, {r - 0.06f, -0.05f}, {r + 0.06f, 0.06f}, {L, 0}});
}

/** Rueckstoss: the rifle snaps up and fires; the recoil throws the body backwards (the sim's dash carries it, the
 * animation adds the arc and the legs flung forward), landing in a deep crouch that absorbs it. */
void recoilJump(SkillPose& p, float t, const SkillAnimTiming& tm) {
    const float r = tm.release, land = tm.impact(), L = tm.length;
    p.rifleAim = t < land + 0.1f;
    p.rifleGrip = p.rifleAim;
    p.kick = 2.5f * recoilKick(t - r);
    const float tau = std::clamp((t - r) / std::max(land - r, 1e-3f), 0.0f, 1.0f);
    const float air = t > r && t < land ? 1.0f : 0.0f;
    p.hop = 4.0f * 0.55f * tau * (1.0f - tau) * air;
    p.wR = bump(land, land + 0.08f, L - 0.2f, L, t) * 0.8f;  // the rifle lowered while landing
    armR(p, 0.6f, -0.35f, 1.1f, 0.2f);
    p.spinePitch = track(t, {{0, 0}, {r - 0.05f, 0.18f}, {r + 0.06f, -0.35f, E::Out}, {land - 0.05f, -0.15f}, {land + 0.06f, 0.45f, E::Out}, {L, 0}});
    p.headPitch = -0.12f * bump(r, r + 0.05f, land - 0.05f, land + 0.05f, t);
    p.drop = track(t, {{0, 0}, {r - 0.02f, 0.12f}, {r + 0.06f, 0.0f}, {land, 0.0f}, {land + 0.06f, 0.32f, E::Out}, {land + 0.2f, 0.25f}, {L, 0}});
    p.pelvisPitch = track(t, {{0, 0}, {r + 0.06f, -0.15f}, {land, -0.05f}, {land + 0.08f, 0.1f}, {L, 0}});
    const float fling = air * std::sin(tau * mm::PI);
    p.legOverride = bump(r - 0.03f, r + 0.02f, land + 0.1f, land + 0.25f, t);
    feet(p, track(t, {{0, 0}, {r, 0.05f}, {land, 0.12f}, {L, 0.1f}}), track(t, {{0, 0}, {r, -0.05f}, {land, -0.25f}, {L, -0.15f}}), 0.04f, -0.04f);
    p.footFwd[0] += 0.25f * fling, p.footFwd[1] += 0.3f * fling;  // legs flung forward by the kick
    p.footLift[0] = 0.15f * fling, p.footLift[1] = 0.25f * fling;
    p.footPitch[1] = 0.35f * bump(land, land + 0.06f, L - 0.2f, L, t);  // the rear foot on its toes in the crouch
}
}  // namespace

SkillPose skillPose(SkillAnim a, float sec) {
    SkillPose p;
    const SkillAnimTiming& tm = skillAnimTiming(a);
    if (a == SkillAnim::None || tm.length <= 0 || sec < 0 || sec > tm.length) return p;
    switch (a) {
        case SkillAnim::HornBlast: hornBlast(p, sec, tm); break;
        case SkillAnim::ShieldPlant: shieldPlant(p, sec, tm); break;
        case SkillAnim::ShieldRam: shieldRam(p, sec, tm); break;
        case SkillAnim::VentSlam: ventSlam(p, sec, tm); break;
        case SkillAnim::TinctureFlick: tinctureFlick(p, sec, tm); break;
        case SkillAnim::MistPlant: mistPlant(p, sec, tm); break;
        case SkillAnim::KneelTreat: kneelTreat(p, sec, tm); break;
        case SkillAnim::VialThrow: vialThrow(p, sec, tm); break;
        case SkillAnim::HookLeap: hookLeap(p, sec, tm); break;
        case SkillAnim::SpinCleave: spinCleave(p, sec, tm); break;
        case SkillAnim::SawSlash: sawSlash(p, sec, tm); break;
        case SkillAnim::PowerUp: powerUp(p, sec, tm); break;
        case SkillAnim::AimedShot: aimedShot(p, sec, tm); break;
        case SkillAnim::HipFan: hipFan(p, sec, tm); break;
        case SkillAnim::GrenadeLob: grenadeLob(p, sec, tm); break;
        case SkillAnim::RecoilJump: recoilJump(p, sec, tm); break;
        default: break;
    }
    p.w = envelope(sec, tm.length, 0.06f, 0.15f);
    return p;
}

}  // namespace game

#include "game/sim/character.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
/** Positive = swing a hanging limb forward (towards +Z). */
Quat fwd(float a) { return rx(-a); }
float smooth(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/** Piecewise-smooth keyframe track over normalised time. */
float track(float t, std::initializer_list<std::pair<float, float>> keys) {
    auto it = keys.begin();
    auto prev = *it;
    if (t <= prev.first) return prev.second;
    for (++it; it != keys.end(); ++it) {
        if (t <= it->first) return lerpf(prev.second, it->second, smooth(prev.first, it->first, t));
        prev = *it;
    }
    return prev.second;
}
}  // namespace

const HumanoidRig& humanoidRig() {
    static const HumanoidRig rig = [] {
        HumanoidRig r;
        Skeleton& s = r.skel;
        r.pelvis = s.add("pelvis", -1, {0, 1.0f, 0});
        r.spine = s.add("spine", r.pelvis, {0, 0.12f, 0});
        r.chest = s.add("chest", r.spine, {0, 0.2f, 0});
        r.neck = s.add("neck", r.chest, {0, 0.24f, 0});
        r.head = s.add("head", r.neck, {0, 0.08f, 0});
        for (int side = 0; side < 2; ++side) {
            const float sx = side == 0 ? 1.0f : -1.0f;
            r.shoulder[size_t(side)] = s.add(side ? "shoulder_r" : "shoulder_l", r.chest, {0.19f * sx, 0.19f, 0});
            r.upperArm[size_t(side)] = s.add(side ? "upperarm_r" : "upperarm_l", r.shoulder[size_t(side)], {0.03f * sx, 0, 0});
            r.foreArm[size_t(side)] = s.add(side ? "forearm_r" : "forearm_l", r.upperArm[size_t(side)], {0, -0.29f, 0});
            r.hand[size_t(side)] = s.add(side ? "hand_r" : "hand_l", r.foreArm[size_t(side)], {0, -0.26f, 0});
            r.thigh[size_t(side)] = s.add(side ? "thigh_r" : "thigh_l", r.pelvis, {0.1f * sx, -0.05f, 0});
            r.shin[size_t(side)] = s.add(side ? "shin_r" : "shin_l", r.thigh[size_t(side)], {0, -r.thighLen, 0});
            r.foot[size_t(side)] = s.add(side ? "foot_r" : "foot_l", r.shin[size_t(side)], {0, -r.shinLen, 0});
        }
        return r;
    }();
    return rig;
}

float actionDuration(Action a) {
    switch (a) {
        case Action::Attack1: return 0.62f;
        case Action::Attack2: return 0.62f;
        case Action::Attack3: return 0.9f;
        case Action::Dodge: return 0.62f;
        case Action::Hit: return 0.38f;
        case Action::Death: return 1.2f;
        case Action::Cast: return 0.42f;
        default: return 0;
    }
}

bool inHitWindow(Action a, float t) {
    if (a == Action::Attack1 || a == Action::Attack2) return t > 0.3f && t < 0.5f;
    if (a == Action::Attack3) return t > 0.42f && t < 0.58f;
    return false;
}

namespace {
// springed upper-body parameters (AnimDynamics::pose)
enum UpperParam { SPINE_PITCH, SPINE_ROLL, CHEST_YAW, R_FWD, R_OUT, R_ELBOW, R_TWIST, L_FWD, L_OUT, L_ELBOW, CROUCH };
static_assert(CROUCH + 1 == AnimDynamics::POSE);
using Upper = std::array<float, AnimDynamics::POSE>;

bool isSwing(Action a) { return a == Action::Attack1 || a == Action::Attack2 || a == Action::Attack3; }

struct Gait {
    float speed, moveK, runK, sprintK, ph;
    Vec2 dir;   // local movement direction (+Y forward, +X left)
    bool jump;  // airborne pose (a roll or death keeps its own legs)
};
Gait gaitOf(const CharacterState& s) {
    Gait g;
    g.speed = length(s.velocity);
    g.jump = s.airborne && s.action != Action::Dodge && s.action != Action::Death;
    g.moveK = g.jump ? 0.0f : smooth(0.1f, 1.2f, g.speed);
    g.runK = smooth(2.5f, 5.0f, g.speed);
    g.sprintK = smooth(4.8f, 6.4f, g.speed);
    g.ph = s.walkPhase * 2 * PI;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    g.dir = g.speed > 0.05f ? Vec2{s.velocity.x * cy - s.velocity.y * sy, s.velocity.x * sy + s.velocity.y * cy} * (1.0f / g.speed) : Vec2{0, 1};
    return g;
}
/** Swing weight: the attack layer blends in and out over 0.08 s (a combo passes the guard between swings). */
float swingWeight(const CharacterState& s) {
    if (!isSwing(s.action)) return 0;
    const float dur = actionDuration(s.action);
    return smooth(0.0f, 0.08f, s.actionTime) * (1.0f - smooth(dur - 0.08f, dur, s.actionTime));
}

/**
 * Target upper-body pose (before the springs): gait arms (relaxed when the weapon is stowed, guard when
 * drawn), the attack layer over the locomotion, hit reaction, jump arms and the reach to the holster.
 */
Upper upperTarget(const CharacterState& s, const Gait& g) {
    const float dur = actionDuration(s.action);
    const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0;
    const float drawn = std::clamp(s.weaponDrawn, 0.0f, 1.0f);
    const float still = 1.0f - g.moveK;
    // arms lag the legs a little; bigger swing when running and sprinting
    const float swingA = std::sin(g.ph - 0.5f) * (0.25f + 0.35f * g.runK + 0.25f * g.sprintK) * g.moveK;
    Upper u{};
    u[SPINE_PITCH] = (0.05f * g.moveK + 0.14f * g.runK + 0.16f * g.sprintK) * (0.35f + 0.65f * std::max(g.dir.y, 0.0f)) + 0.06f * drawn;
    u[CROUCH] = -0.035f * drawn * still;  // combat stance sinks a little
    u[L_FWD] = 0.1f + swingA + 0.2f * drawn * still;
    u[L_OUT] = 0.12f;
    u[L_ELBOW] = 0.35f + 0.5f * g.runK + 0.4f * g.sprintK + 0.3f * drawn * still;
    // right arm: free swing in counter-phase when stowed, sword guard when drawn
    u[R_FWD] = lerpf(0.1f - swingA, 0.35f - swingA * 0.3f, drawn);
    u[R_OUT] = lerpf(-0.12f, -0.15f, drawn);
    u[R_ELBOW] = lerpf(0.35f + 0.5f * g.runK + 0.4f * g.sprintK, 1.15f, drawn);
    const Upper base = u;
    // swings: anticipation (wind-up) -> fast strike -> follow-through -> recovery; the torso drives them
    switch (s.action) {
        case Action::Attack1:  // forehand slash, right -> left
            u[CHEST_YAW] = track(t, {{0.0f, 0.0f}, {0.28f, -0.8f}, {0.42f, 0.75f}, {0.7f, 0.45f}, {1.0f, 0.0f}});
            u[R_FWD] = track(t, {{0.0f, 0.35f}, {0.28f, 1.2f}, {0.42f, 1.5f}, {1.0f, 0.35f}});
            u[R_OUT] = track(t, {{0.0f, -0.15f}, {0.28f, -1.3f}, {0.42f, 0.4f}, {0.7f, 0.5f}, {1.0f, -0.15f}});
            u[R_ELBOW] = track(t, {{0.0f, 1.15f}, {0.28f, 1.55f}, {0.42f, 0.2f}, {1.0f, 1.15f}});
            u[SPINE_PITCH] += track(t, {{0.0f, 0.0f}, {0.28f, -0.06f}, {0.45f, 0.2f}, {1.0f, 0.0f}});
            u[CROUCH] += track(t, {{0.0f, 0.0f}, {0.42f, -0.05f}, {1.0f, 0.0f}});
            break;
        case Action::Attack2:  // backhand, left -> right
            u[CHEST_YAW] = track(t, {{0.0f, 0.4f}, {0.28f, 0.85f}, {0.42f, -0.7f}, {0.7f, -0.4f}, {1.0f, 0.0f}});
            u[R_FWD] = track(t, {{0.0f, 0.5f}, {0.28f, 1.3f}, {0.42f, 1.4f}, {1.0f, 0.35f}});
            u[R_OUT] = track(t, {{0.0f, 0.4f}, {0.28f, 0.8f}, {0.42f, -1.15f}, {0.7f, -0.9f}, {1.0f, -0.15f}});
            u[R_ELBOW] = track(t, {{0.0f, 1.0f}, {0.28f, 1.7f}, {0.42f, 0.2f}, {1.0f, 1.15f}});
            u[R_TWIST] = track(t, {{0.0f, 0.0f}, {0.3f, 1.2f}, {0.6f, 1.2f}, {1.0f, 0.0f}});
            u[SPINE_PITCH] += track(t, {{0.0f, 0.0f}, {0.28f, -0.05f}, {0.45f, 0.17f}, {1.0f, 0.0f}});
            u[CROUCH] += track(t, {{0.0f, 0.0f}, {0.42f, -0.05f}, {1.0f, 0.0f}});
            break;
        case Action::Attack3:  // overhead chop
            u[R_FWD] = track(t, {{0.0f, 0.35f}, {0.38f, 3.0f}, {0.5f, 0.9f}, {0.75f, 0.7f}, {1.0f, 0.35f}});
            u[R_OUT] = track(t, {{0.0f, -0.15f}, {0.38f, -0.3f}, {0.5f, -0.05f}, {1.0f, -0.15f}});
            u[R_ELBOW] = track(t, {{0.0f, 1.15f}, {0.38f, 1.6f}, {0.5f, 0.15f}, {0.75f, 0.3f}, {1.0f, 1.15f}});
            u[L_FWD] = track(t, {{0.0f, 0.1f}, {0.38f, 2.6f}, {0.5f, 0.8f}, {1.0f, 0.1f}});
            u[L_ELBOW] = track(t, {{0.0f, 0.35f}, {0.38f, 1.4f}, {0.5f, 0.3f}, {1.0f, 0.35f}});
            u[SPINE_PITCH] += track(t, {{0.0f, 0.0f}, {0.38f, -0.3f}, {0.53f, 0.5f}, {0.8f, 0.3f}, {1.0f, 0.0f}});
            u[CROUCH] += track(t, {{0.0f, 0.0f}, {0.38f, 0.02f}, {0.55f, -0.14f}, {1.0f, 0.0f}});
            break;
        case Action::Dodge:  // forward roll (root pitch and drop are applied directly in evaluate)
            u[SPINE_PITCH] += std::sin(t * PI) * 0.9f;
            u[R_FWD] = u[L_FWD] = 0.9f * std::sin(t * PI) + 0.3f;
            u[R_ELBOW] = u[L_ELBOW] = 1.4f;
            break;
        case Action::Hit: {  // twist away from the blow, bend back on frontal hits
            const float k = std::sin(t * PI);
            u[SPINE_PITCH] -= k * 0.35f * std::max(0.3f, std::cos(s.hitDir));
            u[CHEST_YAW] += k * 0.45f * std::sin(s.hitDir);
            u[SPINE_ROLL] -= k * 0.15f * std::sin(s.hitDir);
            u[R_FWD] -= k * 0.4f;
            break;
        }
        case Action::Death:
            u[R_FWD] = lerpf(u[R_FWD], 1.6f, smooth(0.0f, 0.6f, t));
            u[L_FWD] = lerpf(u[L_FWD], 1.4f, smooth(0.0f, 0.6f, t));
            u[R_OUT] = lerpf(u[R_OUT], -0.9f, t);
            u[L_OUT] = lerpf(u[L_OUT], 0.9f, t);
            u[R_ELBOW] = u[L_ELBOW] = 0.2f;
            break;
        case Action::Cast: {  // off hand thrust forward (shot, throw, heal, whistle) on the upper layer; legs keep striding
            const float k = track(t, {{0.0f, 0.0f}, {0.25f, 1.0f}, {0.7f, 1.0f}, {1.0f, 0.0f}});
            u[L_FWD] = lerpf(u[L_FWD], 1.45f, k);
            u[L_OUT] = lerpf(u[L_OUT], -0.15f, k);
            u[L_ELBOW] = lerpf(u[L_ELBOW], 0.15f, k);
            u[CHEST_YAW] += 0.35f * k;
            u[SPINE_PITCH] += track(t, {{0.0f, 0.0f}, {0.3f, -0.08f}, {0.5f, 0.06f}, {1.0f, 0.0f}});
            break;
        }
        default: break;
    }
    if (isSwing(s.action)) {
        const float w = swingWeight(s);
        for (size_t i = 0; i < u.size(); ++i) u[i] = lerpf(base[i], u[i], w);
    }
    // jump: arms up at take-off, free arm out for balance in the air
    if (g.jump) {
        const float up = smooth(0.3f, 1.0f, s.vertVel / 7.0f);
        u[L_FWD] = lerpf(u[L_FWD], 0.75f + 0.6f * up, 0.8f);
        u[L_OUT] = 0.55f;
        u[L_ELBOW] = 0.9f - 0.4f * up;
        u[SPINE_PITCH] += 0.1f - 0.15f * up;
        if (s.action == Action::None) u[R_OUT] -= 0.3f, u[R_FWD] += 0.25f + 0.4f * up * (1 - drawn);
    }
    // draw / stow: the sword hand reaches the holster at weaponDrawn = 0.5, where the weapon changes socket
    const float reach = s.weaponDrawn > 0.0f && s.weaponDrawn < 1.0f ? 1.0f - std::abs(2.0f * s.weaponDrawn - 1.0f) : 0.0f;
    if (reach > 0 && s.stowReach > 0 && s.action != Action::Dodge && s.action != Action::Death) {
        Upper r = u;
        switch (s.stowReach) {
            case 1: r[R_FWD] = 0.3f, r[R_OUT] = 0.55f, r[R_ELBOW] = 1.1f, r[CHEST_YAW] = 0.35f, r[SPINE_PITCH] += 0.08f; break;  // left hip
            case 2: r[R_FWD] = 2.7f, r[R_OUT] = -0.2f, r[R_ELBOW] = 2.1f, r[CHEST_YAW] = -0.2f, r[SPINE_PITCH] -= 0.05f; break; // over the shoulder
            default: r[R_FWD] = -0.6f, r[R_OUT] = -0.3f, r[R_ELBOW] = 1.3f, r[CHEST_YAW] = -0.25f; break;                     // lower back
        }
        const float w = smooth(0.0f, 1.0f, reach);
        for (size_t i = 0; i < u.size(); ++i) u[i] = lerpf(u[i], r[i], w);
    }
    return u;
}

/** Semi-implicit damped spring (zeta 1 = critically damped, below = slight overshoot). */
void spring(float& x, float& v, float target, float omega, float zeta, float dt) {
    v += (omega * omega * (target - x) - 2.0f * zeta * omega * v) * dt;
    x += v * dt;
}
}  // namespace

void stepAnimation(CharacterState& s, float dt) {
    AnimDynamics& d = s.dyn;
    const Gait g = gaitOf(s);
    const Upper target = upperTarget(s, g);
    if (!d.init) {
        d = AnimDynamics{};
        d.init = true;
        d.pose = target;
        d.lastVel = s.velocity;
        d.lastYaw = s.yaw;
        d.wasAirborne = s.airborne;
        d.lastVertVel = s.vertVel;
    }
    if (dt <= 0) return;
    for (size_t i = 0; i < target.size(); ++i) spring(d.pose[i], d.poseVel[i], target[i], 30.0f, 0.72f, dt);  // limbs overshoot a little
    // momentum lean: into acceleration and turns, back when stopping (critically damped)
    const Vec2 acc = (s.velocity - d.lastVel) * (1.0f / dt);
    const float accFwd = acc.x * std::sin(s.yaw) + acc.y * std::cos(s.yaw);
    const float yawRate = std::remainder(s.yaw - d.lastYaw, 2 * PI) / dt;
    Vec2 lean{std::clamp(yawRate * g.speed * 0.03f, -0.3f, 0.3f), std::clamp(accFwd * 0.03f, -0.22f, 0.22f)};
    if (s.airborne || s.action == Action::Dodge || s.action == Action::Death) lean = {0, 0};
    spring(d.lean.x, d.leanVel.x, lean.x, 9.0f, 1.0f, dt);
    spring(d.lean.y, d.leanVel.y, lean.y, 9.0f, 1.0f, dt);
    // landing compression scaled by the fall speed, short springy recovery
    if (d.wasAirborne && !s.airborne) d.landVel -= std::min(std::max(-d.lastVertVel, 0.0f), 14.0f) * 0.4f;
    spring(d.land, d.landVel, 0.0f, 15.0f, 0.55f, dt);
    d.land = std::max(d.land, -0.25f);
    d.look += (std::clamp(s.lookW, 0.0f, 1.0f) - d.look) * (1.0f - std::exp(-dt * 6.0f));
    d.wasAirborne = s.airborne;
    d.lastVertVel = s.vertVel;
    d.lastVel = s.velocity;
    d.lastYaw = s.yaw;
}

void HumanoidAnimator::evaluate(const CharacterState& s, const Ground& ground, Pose& p, Mat4& root) const {
    const HumanoidRig& r = humanoidRig();
    p = Pose(r.skel.size());
    const AnimDynamics& d = s.dyn;
    const Gait g = gaitOf(s);
    const Upper u = d.init ? d.pose : upperTarget(s, g);
    const float speed = g.speed, moveK = g.moveK, runK = g.runK, ph = g.ph;
    const bool jump = g.jump;
    const float dur = actionDuration(s.action);
    const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0;

    // ---- legs: foot targets from the stride cycle along the actual movement (which may differ from the
    // facing: strafing / backpedalling while swinging), IK onto the terrain; stride and cadence grow with speed
    const float stride = std::clamp(speed * 0.36f, 0.0f, 1.25f);
    const float lift = 0.07f + 0.13f * runK + 0.05f * g.sprintK;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    auto toWorld = [&](float lx, float lz) { return Vec2{s.pos.x + lx * cy + lz * sy, s.pos.z - lx * sy + lz * cy}; };
    const Vec2 dir = g.dir;
    float footGround[2], footFwd[2], footSide[2], footLift[2];
    for (int side = 0; side < 2; ++side) {
        float phase = std::fmod(s.walkPhase + (side ? 0.5f : 0.0f), 1.0f);
        float f, up;
        if (phase < 0.6f) {  // stance: foot moves backwards on the ground
            f = lerpf(0.5f, -0.5f, phase / 0.6f) * stride;
            up = 0;
        } else {             // swing: forward through the air
            const float k = (phase - 0.6f) / 0.4f;
            f = lerpf(-0.5f, 0.5f, smooth(0, 1, k)) * stride;
            up = std::sin(k * PI) * lift * moveK;
        }
        const float lx = side == 0 ? 0.11f : -0.11f;
        const Vec2 w = toWorld(lx + dir.x * f, dir.y * f);
        footGround[side] = ground.height(w.x, w.y) - s.pos.y;   // terrain relative to the root
        footFwd[side] = dir.y * f;
        footSide[side] = dir.x * f;
        footLift[side] = up;
    }
    // pelvis: bob while moving, sink so that the lower foot can reach the ground, landing compression
    const float bob = -std::abs(std::sin(ph)) * (0.03f + 0.04f * runK) * moveK;
    const float sink = std::min(0.0f, std::min(footGround[0], footGround[1]));
    float pelvisDrop = bob + sink - 0.03f * moveK - 0.06f * runK - 0.04f * g.sprintK + u[CROUCH] + (d.init ? d.land : 0.0f);
    float spinePitch = u[SPINE_PITCH] + (d.init ? d.lean.y : 0.0f);
    const float spineRoll = u[SPINE_ROLL] + (d.init ? d.lean.x : 0.0f);
    const float chestYaw = u[CHEST_YAW];
    float rootPitch = 0, rootRoll = std::sin(ph) * 0.04f * moveK;  // hips sway over the stance leg
    Vec3 rootShift{0, 0, 0};
    // idle: small weight shifts (phase from the position so a group does not sway in sync)
    if (s.action == Action::None && !jump) {
        const float idle = 1.0f - moveK;
        const float w = std::sin(s.time * 0.37f + (s.pos.x * 0.37f + s.pos.z * 0.61f));
        rootRoll += w * 0.03f * idle;
        rootShift.x = w * 0.018f * idle;
    }
    // swing: a slight step and lunge into the hit
    if (isSwing(s.action)) rootShift.z = track(t, {{0.0f, 0.0f}, {0.28f, -0.03f}, {0.45f, 0.09f}, {0.75f, 0.05f}, {1.0f, 0.0f}}) * swingWeight(s);
    if (s.action == Action::Dodge) {  // forward roll around the pelvis
        rootPitch = smooth(0.05f, 0.85f, t) * 2 * PI;
        pelvisDrop -= std::sin(t * PI) * 0.45f;
    } else if (s.action == Action::Death) {
        rootPitch = -smooth(0.0f, 0.7f, t) * (PI / 2 - 0.08f);
        rootRoll = smooth(0.2f, 0.8f, t) * 0.15f;
        pelvisDrop -= smooth(0.0f, 0.7f, t) * 0.75f;
    }
    // jump legs: extended at take-off, tucked at the apex, reaching for the ground when falling
    float tuck = 0;
    if (jump) {
        const float k = std::clamp(s.vertVel / 7.0f, -1.0f, 1.0f);
        tuck = k > 0 ? 1.0f - 0.85f * smooth(0.4f, 1.0f, k) : 1.0f - 0.55f * smooth(0.0f, 1.0f, -k);
        pelvisDrop = -0.04f * tuck;  // no terrain under the feet to sink towards
    }
    const float breathe = std::sin(s.time * 1.9f) * 0.015f * (1 - moveK);

    // head: stays steady against the torso swing and looks at the nearest foe within limits
    const float torsoYaw = chestYaw * 1.15f;
    float lookYaw = 0, lookPitch = 0;
    const float lookW = d.init ? d.look : std::clamp(s.lookW, 0.0f, 1.0f);
    if (lookW > 0.01f && s.action != Action::Death && s.action != Action::Dodge) {
        const Vec3 eye = s.pos + Vec3{0, 1.6f * s.scale, 0};
        const Vec3 to = s.lookAt - eye;
        const float lx = to.x * cy - to.z * sy, lz = to.x * sy + to.z * cy;
        lookYaw = std::clamp(std::atan2(lx, lz), -1.1f, 1.1f) * lookW;
        lookPitch = -std::clamp(std::atan2(to.y, std::max(1e-3f, std::sqrt(lx * lx + lz * lz))), -0.4f, 0.4f) * lookW;
    }

    p.rootOffset = rootShift + Vec3{0, pelvisDrop, 0};
    p.rotation[size_t(r.pelvis)] = ry(std::sin(ph) * 0.12f * moveK + chestYaw * 0.45f) * rx(rootPitch) * rz(rootRoll);
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f + breathe) * ry(-std::sin(ph) * 0.08f * moveK + chestYaw * 0.35f) * rz(spineRoll * 0.5f);
    // shoulders counter-rotate against the hips
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f + breathe) * ry(chestYaw * 0.35f - std::sin(ph) * (0.1f + 0.06f * runK) * moveK) * rz(spineRoll * 0.5f);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f + lookPitch * 0.4f) * ry((lookYaw - torsoYaw) * 0.5f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f + lookPitch * 0.6f) * ry((lookYaw - torsoYaw) * 0.5f);

    // arms ([0] left, [1] right)
    p.rotation[size_t(r.upperArm[0])] = rz(u[L_OUT]) * fwd(u[L_FWD]);
    p.rotation[size_t(r.foreArm[0])] = fwd(u[L_ELBOW]);
    p.rotation[size_t(r.upperArm[1])] = rz(u[R_OUT]) * fwd(u[R_FWD]) * ry(u[R_TWIST]);
    p.rotation[size_t(r.foreArm[1])] = fwd(u[R_ELBOW]);
    p.rotation[size_t(r.hand[1])] = fwd(-0.35f);

    // legs via IK (in the pelvis-yaw-free leg plane); skip IK while rolling / dead / airborne
    const bool ik = s.action != Action::Dodge && s.action != Action::Death && !jump;
    for (int side = 0; side < 2; ++side) {
        float hipA, knee, roll = 0;
        if (jump) {  // left leg leads higher
            hipA = 0.15f + (side == 0 ? 0.85f : 0.45f) * tuck;
            knee = 0.25f + (side == 0 ? 1.35f : 0.95f) * tuck;
        } else if (ik) {
            const float down = r.hipHeight + pelvisDrop - (footGround[side] + footLift[side]) - 0.08f;
            roll = std::atan2(footSide[side], down);  // sideways step: swing the leg out of the sagittal plane
            twoBoneIK(r.thighLen, r.shinLen, {footFwd[side] - rootShift.z, std::sqrt(down * down + footSide[side] * footSide[side])}, hipA, knee);
            hipA -= spinePitch * 0.15f;
        } else {
            hipA = s.action == Action::Dodge ? 1.6f * std::sin(t * PI) : 0.3f;
            knee = s.action == Action::Dodge ? 2.0f * std::sin(t * PI) : 0.2f;
        }
        p.rotation[size_t(r.thigh[size_t(side)])] = rz(roll) * fwd(hipA);
        p.rotation[size_t(r.shin[size_t(side)])] = rx(knee);
        p.rotation[size_t(r.foot[size_t(side)])] = rx(hipA - knee) * rz(-roll);  // keep the sole level
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}

}  // namespace game

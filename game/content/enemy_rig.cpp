#include "game/content/enemy_rig.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "game/sim/enemy_motion.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CARRY_FORWARD = 0.42f, CARRY_OUT = 0.40f, CARRY_ELBOW = 1.62f;
constexpr float FALLEN_BODY_DEPTH = 0.10f;
constexpr float TAIL_RADIUS = 0.05f;
constexpr const char* HAND_LAMP = "dangle_hand_l";
constexpr const char* HAND_ROPE = "dangle_hand_r";
constexpr const char* HAND_HELD = "hold_hand_l";
constexpr float LAMP_RADIUS = 0.09f, LAMP_TIPPED = 1.45f;
constexpr float COAT_CLEARANCE = 0.10f;
constexpr float FULL_RUN = 5.0f, LEG_METRES = 0.88f;
constexpr float WING_FOLD_DOWN = 1.05f, WING_FOLD_BACK = 0.45f, WING_RAISED = 0.18f;
constexpr float WING_BEAT = 0.16f, WING_BEAT_RATE = 5.5f;
constexpr std::pair<const char*, float> WALKING_LEGS[] = {{"leg_fl_", 0.0f}, {"leg_br_", 0.0f}, {"leg_fr_", 0.5f}, {"leg_bl_", 0.5f}};
constexpr float LEG_LIFT = 0.16f;
constexpr float CURLED_IN = 0.35f, CURLED_UNDER = 0.75f;
constexpr float LEG_REACH = 0.985f;
constexpr float REAR_LEGS_BACK = 0.45f;

constexpr const char* FLOATING_CORE = "core";
constexpr std::string_view ORBIT = "orbit_", FLOAT = "float_";
constexpr size_t ORBIT_PARENT = 8;
constexpr float ORBIT_RATE = 0.55f, ORBIT_RATE_STEP = 0.16f, FLOURISH_TURNS = 1.0f;
constexpr float FLOAT_SWING = 0.026f, FLOAT_RATE = 1.7f;
constexpr float LOOSE_METRES = 0.75f, LOOSE_HOP = 0.35f, LOOSE_TIPPED = 1.35f, LOOSE_SPREAD = 2.4f, LOOSE_RADIUS = 0.07f, THINNEST = 0.004f, HOVER_FALLS_BY = 0.3f;
constexpr float HOVER_SWING = 0.035f, HOVER_RATE = 1.4f;
constexpr float ARMLESS_LIFE = 4.0f, ARMLESS_BREATH = 0.012f, ARMLESS_BREATH_RATE = 2.4f;
constexpr float CORE_SWING = 0.055f, CORE_LEAN = 0.22f, CORE_FALLEN_HEIGHT = 0.36f, CORE_TIPPED = 0.95f;

Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }

int parentIndex(const EnemyRig& rig, const std::string& name) {
    const HumanoidRig& human = humanoidRig();
    if (const int h = human.skel.find(name); h >= 0) {
        const int parent = human.skel.bones()[size_t(h)].parent;
        return parent < 0 ? -1 : rig.find(human.skel.bones()[size_t(parent)].name);
    }
    if (name.starts_with(ORBIT)) return rig.find(name.substr(ORBIT_PARENT, name.rfind('_') - ORBIT_PARENT));
    if (name.starts_with(FLOAT)) return rig.find(name.substr(FLOAT.size(), name.rfind('_') - FLOAT.size()));
    if (name == HAND_ROPE) return rig.find("hand_r");
    if (name == HAND_LAMP || name == HAND_HELD) return rig.find("hand_l");
    if (name == "sack" || name.rfind("wing_", 0) == 0 || name.rfind("dangle_", 0) == 0) return rig.find("chest");
    if (name.rfind("leg_", 0) == 0 && name.back() != '1') return rig.find(name.substr(0, name.size() - 1) + char(name.back() - 1));
    if (name.rfind("tail_", 0) == 0 && name != "tail_1") return rig.find("tail_" + std::to_string(std::stoi(name.substr(5)) - 1));
    return rig.find("pelvis");
}

EnemyRig::Cloth clothOf(const std::string& name) {
    if (name.starts_with(FLOAT)) return EnemyRig::Cloth::Float;
    if (name.starts_with(ORBIT)) return name[ORBIT.size()] == 'x' ? EnemyRig::Cloth::OrbitX : name[ORBIT.size()] == 'y' ? EnemyRig::Cloth::OrbitY : EnemyRig::Cloth::OrbitZ;
    if (name == "coat_front") return EnemyRig::Cloth::CoatFront;
    if (name == "coat_back") return EnemyRig::Cloth::CoatBack;
    if (name == "coat_l") return EnemyRig::Cloth::CoatLeft;
    if (name == "coat_r") return EnemyRig::Cloth::CoatRight;
    if (name == "sack") return EnemyRig::Cloth::Sack;
    if (name == "wing_l") return EnemyRig::Cloth::WingLeft;
    if (name == "wing_r") return EnemyRig::Cloth::WingRight;
    if (name == HAND_LAMP || name == HAND_ROPE) return EnemyRig::Cloth::HandLamp;
    if (name == HAND_HELD) return EnemyRig::Cloth::HandHeld;
    if (name.rfind("dangle_", 0) == 0) return EnemyRig::Cloth::Dangle;
    if (name.rfind("leg_", 0) == 0) return EnemyRig::Cloth::Leg;
    return name.rfind("tail_", 0) == 0 ? EnemyRig::Cloth::Tail : EnemyRig::Cloth::None;
}

Vec3 position(const Mat4& m) { return {m.m[12], m.m[13], m.m[14]}; }
Vec3 inParentFrame(const Mat4& parent, Vec3 d) {
    return {parent.m[0] * d.x + parent.m[1] * d.y + parent.m[2] * d.z, parent.m[4] * d.x + parent.m[5] * d.y + parent.m[6] * d.z,
            parent.m[8] * d.x + parent.m[9] * d.y + parent.m[10] * d.z};
}

struct Stride {
    float forward[2] = {0, 0};
    float gait = 0;
    float speed = 0;
    float time = 0;
    float wings = 0;
    float turning = 0, flourish = 0;
};

float eased(float from, float to, float x) {
    const float t = std::clamp((x - from) / std::max(to - from, 1e-3f), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

float orbitFlourish(const CharacterState& state) {
    if (state.action != Action::Skill) return 0;
    const float turn = 2 * PI * FLOURISH_TURNS * eased(0.0f, skillAnimTiming(state.skillAnim).length, state.actionTime);
    return state.skillAnim == SkillAnim::Rewind ? -2.0f * turn : turn;
}

Stride strideOf(const CharacterState& state, const Pose& pose) {
    const HumanoidRig& human = humanoidRig();
    Stride s;
    s.speed = std::clamp(length(state.velocity) / FULL_RUN, 0.0f, 1.0f);
    s.gait = state.walkPhase * 2 * PI;
    s.time = state.time;
    s.turning = state.action == Action::Death ? state.time - state.actionTime : state.time;
    s.flourish = orbitFlourish(state);
    s.wings = state.wings * state.wings * (3.0f - 2.0f * state.wings);
    for (int side = 0; side < 2; ++side) s.forward[side] = std::asin(std::clamp(pose.rotation[size_t(human.thigh[size_t(side)])].rotate({0, -1, 0}).z, -1.0f, 1.0f));
    return s;
}

Quat wingRotation(float side, const Stride& s) {
    const float folded = 1.0f - s.wings;
    const float beat = s.wings * WING_BEAT * std::sin(s.time * WING_BEAT_RATE) + folded * 0.03f * std::sin(s.time * 1.3f);
    return ry(side * WING_FOLD_BACK * folded) * rz(side * (WING_RAISED * s.wings - WING_FOLD_DOWN * folded + beat));
}

Quat orbitRotation(const EnemyRig::Joint& joint, const Stride& s, Vec3 axis) {
    const float way = joint.link % 2 == 1 ? 1.0f : -1.0f;
    return Quat::axisAngle(axis, way * (s.turning * (ORBIT_RATE + ORBIT_RATE_STEP * float(joint.link - 1)) + s.flourish));
}

Vec3 floating(const EnemyRig::Joint& joint, const Stride& s) {
    if (joint.cloth != EnemyRig::Cloth::Float) return {};
    return {0, FLOAT_SWING * std::sin(s.time * FLOAT_RATE + float(joint.link) * 1.9f), 0};
}

Quat clothRotation(const EnemyRig::Joint& joint, const Stride& s) {
    const float flutter = std::sin(s.gait * 2.0f + 0.6f) * 0.07f * s.speed + std::sin(s.time * 1.3f) * 0.015f;
    const float furthest = std::max(s.forward[0], s.forward[1]), rearmost = std::min(s.forward[0], s.forward[1]);
    switch (joint.cloth) {
        case EnemyRig::Cloth::CoatFront: return rx(-std::max(0.0f, furthest * 0.85f + COAT_CLEARANCE * s.speed) + flutter * 0.5f);
        case EnemyRig::Cloth::CoatBack: return rx(std::max(0.0f, -rearmost * 0.7f) + 0.35f * s.speed + flutter);
        case EnemyRig::Cloth::CoatLeft: return rz(0.06f * s.speed + flutter * 0.6f) * rx(-s.forward[0] * 0.4f + 0.1f * s.speed);
        case EnemyRig::Cloth::CoatRight: return rz(-0.06f * s.speed - flutter * 0.6f) * rx(-s.forward[1] * 0.4f + 0.1f * s.speed);
        case EnemyRig::Cloth::Tail: {
            const float lag = float(joint.link) * 0.7f;
            return ry((0.10f + 0.10f * s.speed) * std::sin(s.time * 2.1f - lag) + 0.12f * s.speed * std::sin(s.gait - lag)) *
                   rx((joint.link == 1 ? 0.30f * s.speed : -0.08f * s.speed) + 0.05f * std::sin(s.time * 1.4f - lag));
        }
        case EnemyRig::Cloth::HandLamp:
        case EnemyRig::Cloth::Dangle:
            return rz((0.05f + 0.12f * s.speed) * std::sin(s.time * 2.3f + joint.offset.x * 3.0f)) * rx((0.04f + 0.14f * s.speed) * std::sin(s.time * 1.9f + joint.offset.x));
        case EnemyRig::Cloth::Sack: return rz(0.05f * s.speed * std::sin(s.gait + 0.8f)) * rx(0.06f * s.speed * std::cos(s.gait * 2.0f));
        case EnemyRig::Cloth::WingLeft: return wingRotation(1.0f, s);
        case EnemyRig::Cloth::WingRight: return wingRotation(-1.0f, s);
        case EnemyRig::Cloth::OrbitX: return orbitRotation(joint, s, {1, 0, 0});
        case EnemyRig::Cloth::OrbitY: return orbitRotation(joint, s, {0, 1, 0});
        case EnemyRig::Cloth::OrbitZ: return orbitRotation(joint, s, {0, 0, 1});
        default: return {};
    }
}

float fallProgress(const CharacterState& state) { return std::clamp(state.actionTime / (DEATH_IMPACT * actionDuration(Action::Death)), 0.0f, 1.0f); }

float postureWeight(const CharacterState& state, bool ownDeath) {
    if (state.action == Action::Death) return ownDeath ? 1.0f : 1.0f - std::min(1.0f, state.actionTime * 4.0f);
    if (state.action != Action::Skill) return 1.0f;
    const SkillPose p = enemySkillPose(state);
    return 1.0f - 0.75f * p.weight * std::max(p.rightWeight, p.leftWeight);
}

bool staysUpright(EnemyRig::Cloth cloth) { return cloth == EnemyRig::Cloth::HandLamp || cloth == EnemyRig::Cloth::HandHeld; }

Mat4 hangUpright(const Mat4& root, const Mat4& held, const Quat& sway) {
    Mat4 upright = root;
    for (int k = 12; k < 15; ++k) upright.m[k] = held.m[k];
    return upright * Mat4::rotate(sway);
}

float leftArmFree(const CharacterState& state) {
    if (state.action == Action::Death) return 1.0f - std::min(1.0f, state.actionTime * 4.0f);
    if (state.action != Action::Skill) return 1.0f;
    const SkillPose p = enemySkillPose(state);
    return 1.0f - p.weight * p.leftWeight;
}

void applyMotion(const RestingShift& shift, Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    auto turn = [&](int bone, const Quat& q) { pose.rotation[size_t(bone)] = q * pose.rotation[size_t(bone)]; };
    auto bend = [&](MotionPart part, float share) { return ry(share * shift.of(part, 1)) * rx(share * shift.of(part, 0)) * rz(share * shift.of(part, 2)); };
    for (int bone : {r.spine, r.chest}) turn(bone, bend(MotionPart::Torso, 0.5f));
    for (int bone : {r.neck, r.head}) turn(bone, bend(MotionPart::Head, 0.5f));
    const float knees = std::acos(1.0f - std::clamp(shift.of(MotionPart::Stand, 0), 0.0f, 0.5f * LEG_METRES) / LEG_METRES);
    const float sway = std::asin(std::clamp(shift.of(MotionPart::Stand, 2) / LEG_METRES, -0.5f, 0.5f));
    for (size_t side = 0; side < 2; ++side) {
        const MotionPart arm = side == 0 ? MotionPart::LeftArm : MotionPart::RightArm;
        turn(r.upperArm[side], rz(shift.of(arm, 1)) * rx(-shift.of(arm, 0)));
        turn(r.foreArm[side], rx(-shift.of(arm, 2)));
        turn(r.thigh[side], rz(-sway) * rx(-knees));
        turn(r.shin[side], rx(2.0f * knees));
        turn(r.foot[side], rx(-knees) * rz(sway));
    }
    pose.rootOffset.x += shift.of(MotionPart::Stand, 2);
}

void applyPosture(const EnemyPosture& posture, const CharacterState& state, bool ownDeath, Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    const float w = postureWeight(state, ownDeath);
    auto turn = [&](int bone, const Quat& q) { pose.rotation[size_t(bone)] = q * pose.rotation[size_t(bone)]; };
    turn(r.spine, rx(posture.spine * 0.5f * w));
    turn(r.chest, rx(posture.spine * 0.5f * w));
    turn(r.neck, rx(posture.neck * 0.5f * w));
    turn(r.head, rx(posture.neck * 0.5f * w));
    for (int side = 0; side < 2; ++side) {
        const float outward = side == 0 ? 1.0f : -1.0f;
        turn(r.upperArm[size_t(side)], rz(outward * posture.spread * w) * rx(-posture.arms * w));
        turn(r.foreArm[size_t(side)], rx(-posture.elbows * w));
        const float bend = posture.crouch * w;
        turn(r.thigh[size_t(side)], rx(-bend));
        turn(r.shin[size_t(side)], rx(2.0f * bend));
        turn(r.foot[size_t(side)], rx(-bend));
    }
    if (state.action == Action::Death && !ownDeath) {
        const float limp = fallProgress(state);
        for (int side = 0; side < 2; ++side) {
            const float outward = side == 0 ? 1.0f : -1.0f;
            Quat& upper = pose.rotation[size_t(r.upperArm[size_t(side)])];
            Quat& fore = pose.rotation[size_t(r.foreArm[size_t(side)])];
            upper = Quat::slerp(upper, rz(outward * (side == 0 ? 0.75f : 1.15f)), limp);
            fore = Quat::slerp(fore, rz(outward * (side == 0 ? 0.7f : -0.35f)), limp);
        }
    }
    const float carry = posture.carryLeft * leftArmFree(state);
    if (carry <= 0) return;
    Quat& upper = pose.rotation[size_t(r.upperArm[0])];
    Quat& fore = pose.rotation[size_t(r.foreArm[0])];
    upper = Quat::slerp(upper, rx(-CARRY_FORWARD) * rz(CARRY_OUT), carry);
    fore = Quat::slerp(fore, rx(-CARRY_ELBOW), carry);
}

struct WalkerPose {
    Vec3 shift;
    float pitch = 0, roll = 0, yaw = 0;
    float frontLift = 0;
    float splay = 0, curl = 0;
};

WalkerPose walkerAttack(SkillAnim anim, float t) {
    const SkillAnimTiming& timing = skillAnimTiming(anim);
    const float r = timing.release, land = timing.impact(), end = timing.length;
    const float coil = eased(0.0f, r * 0.8f, t) * (1.0f - eased(r - 0.04f, r + 0.08f, t));
    const float strike = eased(r - 0.04f, r + 0.08f, t) * (1.0f - eased(land + 0.1f, end, t));
    const float tremor = coil * 0.012f * std::sin(t * 70.0f);
    WalkerPose p;
    switch (anim) {
        case SkillAnim::EnemySpawn: {
            const float rise = eased(r * 0.35f, r, t);
            p.shift = {0.02f * std::sin(t * 45.0f) * (1.0f - rise), -0.36f * (1.0f - rise) + 0.10f * std::sin(PI * eased(r * 0.6f, end, t)), 0};
            p.splay = 0.25f * (1.0f - rise);
            return p;
        }
        case SkillAnim::EnemyAlert:
            p.pitch = -0.30f * eased(0.0f, r, t) * (1.0f - eased(end - 0.3f, end, t));
            p.frontLift = 0.26f * bump(r * 0.4f, r, end - 0.35f, end - 0.1f, t);
            p.roll = 0.05f * std::sin(t * 24.0f) * bump(0.1f, r, end - 0.3f, end, t);
            return p;
        case SkillAnim::Overheat: {
            const float slump = eased(0.08f, r, t) * (1.0f - eased(end - 0.5f, end, t));
            p.shift = {0.014f * std::sin(t * 52.0f) * slump, -0.24f * slump + 0.015f * std::sin(t * 6.0f) * slump, 0};
            p.pitch = 0.16f * slump, p.roll = 0.10f * slump;
            p.splay = 0.10f * slump;
            return p;
        }
        case SkillAnim::FurnaceBreath:
        case SkillAnim::SteamVent:
            p.shift = {tremor, -0.10f * coil - 0.05f * strike, -0.14f * coil + 0.05f * strike};
            p.pitch = -0.22f * coil + 0.10f * strike;
            p.yaw = 0.22f * strike * std::sin((t - r) * 5.0f);
            return p;
        case SkillAnim::Pounce:
        case SkillAnim::SteamCharge: {
            const float air = std::clamp((t - r) / std::max(timing.dash, 0.05f), 0.0f, 1.0f);
            p.shift = {tremor, -0.20f * coil + 1.1f * air * (1.0f - air), -0.12f * coil + 0.10f * strike};
            p.pitch = -0.18f * coil + 0.45f * (air - 0.5f) * (air > 0.0f && air < 1.0f ? 1.0f : 0.0f);
            return p;
        }
        default:
            p.shift = {tremor, -0.05f * coil + 0.03f * strike, -0.20f * coil + 0.32f * strike};
            p.pitch = -0.30f * coil + 0.26f * strike;
            p.frontLift = 0.16f * coil;
            return p;
    }
}

void addShift(WalkerPose& p, const PartShift& body, const PartShift& front) {
    p.pitch += body[0], p.yaw += body[1], p.roll += body[2];
    p.shift = p.shift + Vec3{body[3], body[4], body[5]};
    p.frontLift += front[0], p.splay += front[1], p.curl += front[2];
}

WalkerPose walkerPose(const CharacterState& state, const RestingShift& moved, bool ownDeath) {
    WalkerPose p;
    if (const EnemyClip* clip = clipOf(state)) addShift(p, shiftDuring(*clip, MotionPart::Body, state.actionTime), shiftDuring(*clip, MotionPart::Front, state.actionTime));
    else if (state.action == Action::Skill) p = walkerAttack(state.skillAnim, state.actionTime);
    addShift(p, moved.parts[size_t(MotionPart::Body)], moved.parts[size_t(MotionPart::Front)]);
    if (state.action == Action::Hit) {
        const float jolt = std::exp(-state.actionTime * 7.0f);
        p.shift = {0, -0.06f * jolt, -0.12f * jolt};
        p.pitch = -0.20f * jolt, p.roll = 0.14f * jolt * std::sin(state.actionTime * 30.0f);
    }
    if (state.action == Action::Death && !ownDeath) {
        const float fall = eased(0.10f, DEATH_IMPACT * actionDuration(Action::Death), state.actionTime);
        p.shift = {0, -0.33f * fall, 0};
        p.roll = 0.30f * fall, p.pitch = 0.12f * fall;
        p.splay = 0.32f * fall;
    }
    if (state.action != Action::Death) {
        const BodyLife life = heldPoseLife(state.seed, state.time, ARMLESS_LIFE, 0.0f);
        p.pitch += life.spinePitch, p.roll += life.spineRoll, p.yaw += life.chestYaw;
        p.shift.y += ARMLESS_BREATH * std::sin(state.time * ARMLESS_BREATH_RATE + float(state.seed % 7));
    }
    return p;
}

Mat4 limbTurn(Vec3 boneFrom, Vec3 boneTo, Vec3 poleFrom, Vec3 poleTo) {
    auto frame = [](Vec3 along, Vec3 pole) {
        const Vec3 y = normalize(along), x = normalize(cross(pole, y)), z = cross(x, y);
        Mat4 m;
        m.m[0] = x.x, m.m[1] = x.y, m.m[2] = x.z;
        m.m[4] = y.x, m.m[5] = y.y, m.m[6] = y.z;
        m.m[8] = z.x, m.m[9] = z.y, m.m[10] = z.z;
        return m;
    };
    return frame(boneTo, poleTo) * frame(boneFrom, poleFrom).inverse();
}

void poseWalker(const EnemyRig& rig, const EnemyDef& def, const CharacterState& state, const RestingShift& moved, const Mat4& root, std::vector<Mat4>& world) {
    const float speed = length(state.velocity), moving = eased(0.05f, 0.5f, speed);
    const float travel = actorStepLength(speed) * def.stride * moving;
    const Vec2 course = speed > 0.05f ? state.velocity * (1.0f / speed) : Vec2{0, 1};
    const float ahead = state.yaw, forward = course.x * std::sin(ahead) + course.y * std::cos(ahead), sideways = course.x * std::cos(ahead) - course.y * std::sin(ahead);
    WalkerPose p = walkerPose(state, moved, deathOf(def.motions.get(), state));
    const float gait = state.walkPhase * 2 * PI;
    p.shift.y += 0.018f * moving * std::sin(gait * 2.0f) + 0.006f * std::sin(state.time * 2.2f) * (state.action == Action::Death ? 0.0f : 1.0f);
    p.roll += 0.030f * moving * std::sin(gait);
    const Vec3 pivot = position(rig.joints[size_t(rig.find("pelvis"))].bind);
    const Mat4 body = Mat4::translate(pivot + p.shift) * Mat4::rotate(ry(p.yaw) * rx(p.pitch) * rz(p.roll)) * Mat4::translate(pivot * -1.0f);
    world.resize(rig.joints.size());
    for (size_t i = 0; i < rig.joints.size(); ++i) world[i] = root * body * rig.joints[i].bind;
    for (const EnemyRig::Leg& leg : rig.legs) {
        const Vec3 hip = position(rig.joints[size_t(leg.hip)].bind), knee = position(rig.joints[size_t(leg.knee)].bind), rest = position(rig.joints[size_t(leg.foot)].bind);
        const bool front = rest.z > hip.z;
        const float phase = state.walkPhase + leg.beat - std::floor(state.walkPhase + leg.beat);
        const bool planted = phase < 0.5f;
        const float along = planted ? 0.5f - phase * 2.0f : eased(0.5f, 1.0f, phase) - 0.5f;
        Vec3 foot = rest + Vec3{sideways * travel * along, 0, forward * travel * along};
        foot.y += planted ? 0.0f : LEG_LIFT * moving * std::sin((phase - 0.5f) * 2 * PI);
        foot = foot + Vec3{rest.x * p.splay, 0, rest.z * p.splay};
        if (front) foot = foot + Vec3{0, p.frontLift, 0.6f * p.frontLift};
        if (state.action == Action::Skill && p.shift.y > 0.1f) foot.y += p.shift.y * (front ? 1.0f : 1.0f - REAR_LEGS_BACK * 0.5f);
        const Vec3 newHip = body.transformPoint(hip);
        const Vec3 curled = body.transformPoint(hip + Vec3{(rest.x - hip.x) * CURLED_IN, (rest.y - hip.y) * CURLED_UNDER, (rest.z - hip.z) * CURLED_IN});
        foot = foot + (curled - foot) * std::clamp(p.curl, 0.0f, 1.0f);
        const float upper = length(knee - hip), lower = length(rest - knee), reach = (upper + lower) * LEG_REACH;
        Vec3 span = foot - newHip;
        if (length(span) > reach) span = normalize(span) * reach, foot = newHip + span;
        const float d = std::max(length(span), std::abs(upper - lower) + 0.01f);
        const Vec3 direction = normalize(span);
        const Vec3 out = normalize(Vec3{rest.x - hip.x, 0, rest.z - hip.z});
        foot = newHip + direction * d;
        const Vec3 upward = Vec3{0, 1, 0} + out * 0.05f;
        const Vec3 pole = normalize(upward - direction * dot(upward, direction));
        const float cosine = std::clamp((upper * upper + d * d - lower * lower) / (2.0f * upper * d), -1.0f, 1.0f);
        const Vec3 newKnee = newHip + direction * (upper * cosine) + pole * (upper * std::sqrt(1.0f - cosine * cosine));
        const Vec3 axis = Vec3{out.z, 0, -out.x}, newAxis = normalize(cross(pole, direction)) * (dot(cross(pole, direction), axis) < 0 ? -1.0f : 1.0f);
        const Mat4 turnUpper = limbTurn(knee - hip, newKnee - newHip, axis, newAxis), turnLower = limbTurn(rest - knee, foot - newKnee, axis, newAxis);
        world[size_t(leg.hip)] = root * Mat4::translate(newHip) * turnUpper * Mat4::translate(hip * -1.0f) * rig.joints[size_t(leg.hip)].bind;
        world[size_t(leg.knee)] = root * Mat4::translate(newKnee) * turnLower * Mat4::translate(knee * -1.0f) * rig.joints[size_t(leg.knee)].bind;
        world[size_t(leg.foot)] = root * Mat4::translate(foot - rest) * rig.joints[size_t(leg.foot)].bind;
    }
}

void poseFloater(const EnemyRig& rig, bool ownDeath, const CharacterState& state, const RestingShift& moved, const Pose& pose, const Mat4& root, std::vector<Mat4>& world) {
    const Stride stride = strideOf(state, pose);
    WalkerPose p = walkerPose(state, moved, ownDeath);
    const Vec3 pivot = position(rig.joints[size_t(rig.core)].bind);
    if (state.action == Action::Death && !ownDeath) {
        const float fall = fallProgress(state) * fallProgress(state);
        p.shift = {0, (CORE_FALLEN_HEIGHT - pivot.y) * fall, 0};
        p.roll = CORE_TIPPED * fall, p.pitch = 0.3f * fall;
    } else if (!ownDeath) {
        p.shift.y += CORE_SWING * std::sin(state.time * HOVER_RATE + float(state.seed % 7));
        p.pitch += CORE_LEAN * stride.speed;
    }
    const Mat4 body = Mat4::translate(pivot + p.shift) * Mat4::rotate(ry(p.yaw) * rx(p.pitch) * rz(p.roll)) * Mat4::translate(pivot * -1.0f);
    world.resize(rig.joints.size());
    for (size_t i = 0; i < rig.joints.size(); ++i) {
        const EnemyRig::Joint& joint = rig.joints[i];
        const bool rides = joint.parent == rig.core && joint.cloth != EnemyRig::Cloth::None;
        world[i] = rides ? world[size_t(joint.parent)] * Mat4::translate(joint.offset + floating(joint, stride)) * Mat4::rotate(clothRotation(joint, stride)) : root * body * joint.bind;
    }
}

void hangLegs(Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    for (size_t side = 0; side < 2; ++side) {
        pose.rotation[size_t(r.thigh[side])] = rx(0.06f);
        pose.rotation[size_t(r.shin[side])] = rx(0.12f);
        pose.rotation[size_t(r.foot[side])] = rx(0.40f);
    }
}

float restRadius(const std::string& bone, float bulk) {
    constexpr std::pair<std::string_view, float> TRUNK[] = {{"chest", 0.15f}, {"spine", 0.13f}, {"pelvis", 0.14f}, {"shoulder", 0.10f}};
    constexpr std::pair<std::string_view, float> LIMBS[] = {{"head", 0.12f}, {"neck", 0.07f}, {"upper", 0.07f}, {"fore", 0.06f}, {"hand", 0.05f}, {"thigh", 0.09f}, {"shin", 0.07f}};
    for (const auto& [name, radius] : TRUNK)
        if (bone.starts_with(name)) return radius * bulk;
    for (const auto& [name, radius] : LIMBS)
        if (bone.starts_with(name)) return radius;
    return -1;
}

float liftOntoFloor(const EnemyRig& rig, const std::vector<Mat4>& world, float floor, float scale, float bulk) {
    float lift = -1e9f;
    for (size_t i = 0; i < world.size(); ++i) {
        const EnemyRig::Joint& joint = rig.joints[i];
        const bool foot = int(i) == rig.foot[0] || int(i) == rig.foot[1];
        const float radius = foot ? joint.bind.m[13] : joint.cloth == EnemyRig::Cloth::None ? restRadius(joint.name, bulk) : -1.0f;
        if (radius >= 0) lift = std::max(lift, floor + radius * scale - world[i].m[13]);
    }
    return lift;
}

void keepAboveFloor(const EnemyRig& rig, const CharacterState& state, std::vector<Mat4>& world) {
    for (size_t i = 0; i < world.size(); ++i) {
        const EnemyRig::Cloth cloth = rig.joints[i].cloth;
        const float radius = cloth == EnemyRig::Cloth::Tail ? TAIL_RADIUS : staysUpright(cloth) || cloth == EnemyRig::Cloth::Dangle ? LAMP_RADIUS : 0.0f;
        if (radius > 0) world[i].m[13] = std::max(world[i].m[13], state.pos.y + radius * state.scale);
    }
}

bool comesLoose(EnemyRig::Cloth cloth) { return cloth >= EnemyRig::Cloth::OrbitX; }

void dropLoosePieces(const EnemyRig& rig, const CharacterState& state, float apart, std::vector<Mat4>& world) {
    if (apart <= 0) return;
    const float share = std::min(apart, 1.0f), floor = state.pos.y + LOOSE_RADIUS * state.scale;
    for (size_t i = 0; i < world.size(); ++i) {
        if (!comesLoose(rig.joints[i].cloth)) continue;
        const float angle = state.yaw + float(i) * LOOSE_SPREAD, out = LOOSE_METRES * share * state.scale;
        const Vec3 from = position(world[i]);
        const float y = from.y + (floor - from.y) * share * share + LOOSE_HOP * state.scale * std::sin(PI * share);
        const Vec3 to{from.x + std::sin(angle) * out, std::max(floor, y), from.z + std::cos(angle) * out};
        world[i] = Mat4::translate(to) * Mat4::rotate(Quat::axisAngle({std::cos(angle), 0, -std::sin(angle)}, LOOSE_TIPPED * share)) * Mat4::translate(from * -1.0f) * world[i];
    }
}

void reshape(const EnemyRig& rig, const CharacterState& state, const PartShift& shape, std::vector<Mat4>& world) {
    dropLoosePieces(rig, state, shape[SHAPE_APART], world);
    const float width = std::max(THINNEST, 1.0f + shape[SHAPE_WIDTH]), height = std::max(THINNEST, 1.0f + shape[SHAPE_HEIGHT]);
    const Mat4 bent = Mat4::translate(state.pos - Vec3{0, shape[SHAPE_SUNK] * state.scale, 0}) * Mat4::scale({width, height, width}) * Mat4::translate(state.pos * -1.0f);
    for (Mat4& m : world) m = bent * m;
}

Mat4 thrownBody(const EnemyRig& rig, const PartShift& body) {
    const Vec3 pivot = position(rig.joints[size_t(rig.find("pelvis"))].bind);
    return Mat4::translate(pivot + Vec3{body[3], body[4], body[5]}) * Mat4::rotate(ry(body[1]) * rx(body[0]) * rz(body[2])) * Mat4::translate(pivot * -1.0f);
}

void bendKnees(const PartShift& knees, Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    for (size_t side = 0; side < 2; ++side) {
        Quat &thigh = pose.rotation[size_t(r.thigh[side])], &shin = pose.rotation[size_t(r.shin[side])];
        thigh = rz((side == 0 ? 1.0f : -1.0f) * knees[4]) * rx(-knees[side]) * thigh;
        shin = rx(knees[2 + side]) * shin;
    }
}

float lowestFoot(const std::vector<Mat4>& world, int left, int right) { return std::min(world[size_t(left)].m[13], world[size_t(right)].m[13]); }
}  // namespace

int EnemyRig::find(const std::string& name) const {
    for (size_t i = 0; i < joints.size(); ++i)
        if (joints[i].name == name) return int(i);
    return -1;
}

EnemyRig buildEnemyRig(const GlbSkin& skin) {
    EnemyRig rig;
    std::vector<Mat4> bind;
    for (size_t i = 0; i < skin.jointNames.size() && i < skin.inverseBindMatrices.size(); ++i) {
        EnemyRig::Joint joint;
        joint.name = skin.jointNames[i];
        joint.parent = parentIndex(rig, joint.name);
        joint.animated = humanoidRig().skel.find(joint.name);
        joint.inverseBind = skin.inverseBindMatrices[i];
        joint.bind = joint.inverseBind.inverse();
        joint.cloth = clothOf(joint.name);
        joint.link = joint.cloth == EnemyRig::Cloth::Tail ? std::stoi(joint.name.substr(5)) : joint.cloth >= EnemyRig::Cloth::OrbitX ? joint.name.back() - '0' : 0;
        bind.push_back(joint.bind);
        joint.offset = joint.parent < 0 ? position(bind[i]) : inParentFrame(bind[size_t(joint.parent)], position(bind[i]) - position(bind[size_t(joint.parent)]));
        rig.joints.push_back(std::move(joint));
    }
    rig.foot = {rig.find("foot_l"), rig.find("foot_r")};
    if (rig.foot[0] < 0 || rig.foot[1] < 0) return {};
    rig.knee = {rig.find("shin_l"), rig.find("shin_r")};
    rig.core = rig.find(FLOATING_CORE);
    for (const auto& [prefix, beat] : WALKING_LEGS) {
        const std::string name = prefix;
        const EnemyRig::Leg leg{rig.find(name + "1"), rig.find(name + "2"), rig.find(name + "3"), beat};
        if (leg.hip >= 0 && leg.knee >= 0 && leg.foot >= 0) rig.legs.push_back(leg);
    }
    return rig;
}

void poseEnemy(const EnemyRig& rig, const EnemyDef& def, const CharacterState& state, const Pose& source, const Mat4& root, std::vector<Mat4>& world) {
    const RestingShift moved = def.motions ? restingShift(*def.motions, state) : RestingShift{};
    if (!rig.legs.empty()) {
        poseWalker(rig, def, state, moved, root, world);
        reshape(rig, state, moved.parts[size_t(MotionPart::Shape)], world);
        return;
    }
    if (rig.core >= 0) {
        poseFloater(rig, deathOf(def.motions.get(), state), state, moved, source, root, world);
        reshape(rig, state, moved.parts[size_t(MotionPart::Shape)], world);
        return;
    }
    const HumanoidRig& human = humanoidRig();
    thread_local std::vector<Mat4> reference;
    thread_local Pose pose;
    computeWorld(human.skel, source, root, reference);
    pose = source;
    const Stride stride = strideOf(state, pose);
    const EnemyClip* death = deathOf(def.motions.get(), state);
    applyPosture(def.posture, state, death != nullptr, pose);
    if (def.motions) applyMotion(moved, pose);
    if (death) bendKnees(moved.parts[size_t(MotionPart::Knees)], pose);
    const Mat4 base = death ? root * thrownBody(rig, moved.parts[size_t(MotionPart::Body)]) : root;
    const float hover = state.action == Action::Death ? 1.0f - fallProgress(state) : 1.0f;
    if (def.posture.hover > 0 && state.action != Action::Death) hangLegs(pose);
    world.resize(rig.joints.size());
    for (size_t i = 0; i < rig.joints.size(); ++i) {
        const EnemyRig::Joint& joint = rig.joints[i];
        const Quat turn = joint.animated >= 0 ? pose.rotation[size_t(joint.animated)] : clothRotation(joint, stride);
        const Vec3 at = joint.parent < 0 ? joint.offset + pose.rootOffset : joint.offset + floating(joint, stride);
        const Mat4 local = Mat4::translate(at) * Mat4::rotate(turn);
        world[i] = joint.parent < 0 ? base * local : world[size_t(joint.parent)] * local;
        if (staysUpright(joint.cloth)) world[i] = hangUpright(root, world[i], turn * rx(state.action == Action::Death ? LAMP_TIPPED * fallProgress(state) : 0.0f));
    }
    if (death) {
        const float raised = std::max(0.0f, moved.of(MotionPart::Body, 4)), floating = def.posture.hover * (1.0f - eased(0.0f, HOVER_FALLS_BY, state.actionTime / death->seconds));
        const float up = liftOntoFloor(rig, world, state.pos.y, state.scale, death->bulk) + state.scale * (raised + floating);
        for (Mat4& m : world) m.m[13] += up;
        keepAboveFloor(rig, state, world);
        reshape(rig, state, moved.parts[size_t(MotionPart::Shape)], world);
        return;
    }
    const float ankle = lowestFoot(reference, human.foot[0], human.foot[1]);
    float lift = ankle - lowestFoot(world, rig.foot[0], rig.foot[1]);
    if (state.action == Action::Skill && rig.knee[0] >= 0 && rig.knee[1] >= 0) lift = std::max(lift, ankle - lowestFoot(world, rig.knee[0], rig.knee[1]));
    if (state.action == Action::Death) {
        const float fallen = fallProgress(state);
        const float body = position(reference[size_t(human.pelvis)]).y - position(world[0]).y + FALLEN_BODY_DEPTH * state.scale;
        lift += (body - lift) * fallen;
    }
    if (def.posture.hover > 0) lift += hover * state.scale * (def.posture.hover + HOVER_SWING * std::sin(state.time * HOVER_RATE));
    for (Mat4& m : world) m.m[13] += lift;
    if (state.action != Action::Death) return;
    keepAboveFloor(rig, state, world);
}

}  // namespace game

#include "game/content/enemy_rig.hpp"

#include <algorithm>
#include <cmath>

#include "game/sim/skill_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CARRY_FORWARD = 0.42f, CARRY_OUT = 0.40f, CARRY_ELBOW = 1.62f;
constexpr float FALLEN_BODY_DEPTH = 0.10f;
constexpr float TAIL_RADIUS = 0.05f;
constexpr float COAT_CLEARANCE = 0.10f;
constexpr float FULL_RUN = 5.0f;

Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }

int parentIndex(const EnemyRig& rig, const std::string& name) {
    const HumanoidRig& human = humanoidRig();
    if (const int h = human.skel.find(name); h >= 0) {
        const int parent = human.skel.bones()[size_t(h)].parent;
        return parent < 0 ? -1 : rig.find(human.skel.bones()[size_t(parent)].name);
    }
    if (name == "sack" || name.rfind("dangle_", 0) == 0) return rig.find("chest");
    if (name.rfind("tail_", 0) == 0 && name != "tail_1") return rig.find("tail_" + std::to_string(std::stoi(name.substr(5)) - 1));
    return rig.find("pelvis");
}

EnemyRig::Cloth clothOf(const std::string& name) {
    if (name == "coat_front") return EnemyRig::Cloth::CoatFront;
    if (name == "coat_back") return EnemyRig::Cloth::CoatBack;
    if (name == "coat_l") return EnemyRig::Cloth::CoatLeft;
    if (name == "coat_r") return EnemyRig::Cloth::CoatRight;
    if (name == "sack") return EnemyRig::Cloth::Sack;
    if (name.rfind("dangle_", 0) == 0) return EnemyRig::Cloth::Dangle;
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
};

Stride strideOf(const CharacterState& state, const Pose& pose) {
    const HumanoidRig& human = humanoidRig();
    Stride s;
    s.speed = std::clamp(length(state.velocity) / FULL_RUN, 0.0f, 1.0f);
    s.gait = state.walkPhase * 2 * PI;
    s.time = state.time;
    for (int side = 0; side < 2; ++side) s.forward[side] = std::asin(std::clamp(pose.rotation[size_t(human.thigh[size_t(side)])].rotate({0, -1, 0}).z, -1.0f, 1.0f));
    return s;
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
        case EnemyRig::Cloth::Dangle:
            return rz((0.05f + 0.12f * s.speed) * std::sin(s.time * 2.3f + joint.offset.x * 3.0f)) * rx((0.04f + 0.14f * s.speed) * std::sin(s.time * 1.9f + joint.offset.x));
        case EnemyRig::Cloth::Sack: return rz(0.05f * s.speed * std::sin(s.gait + 0.8f)) * rx(0.06f * s.speed * std::cos(s.gait * 2.0f));
        default: return {};
    }
}

float fallProgress(const CharacterState& state) { return std::clamp(state.actionTime / (DEATH_IMPACT * actionDuration(Action::Death)), 0.0f, 1.0f); }

float postureWeight(const CharacterState& state) {
    if (state.action == Action::Death) return 1.0f - std::min(1.0f, state.actionTime * 4.0f);
    if (state.action != Action::Skill) return 1.0f;
    const SkillPose p = skillPose(state.skillAnim, state.actionTime);
    return 1.0f - 0.75f * p.weight * std::max(p.rightWeight, p.leftWeight);
}

float leftArmFree(const CharacterState& state) {
    if (state.action == Action::Death) return 1.0f - std::min(1.0f, state.actionTime * 4.0f);
    if (state.action != Action::Skill) return 1.0f;
    const SkillPose p = skillPose(state.skillAnim, state.actionTime);
    return 1.0f - p.weight * p.leftWeight;
}

void applyPosture(const EnemyPosture& posture, const CharacterState& state, Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    const float w = postureWeight(state);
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
    if (state.action == Action::Death) {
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
        joint.cloth = clothOf(joint.name);
        joint.link = joint.cloth == EnemyRig::Cloth::Tail ? std::stoi(joint.name.substr(5)) : 0;
        bind.push_back(joint.inverseBind.inverse());
        joint.offset = joint.parent < 0 ? position(bind[i]) : inParentFrame(bind[size_t(joint.parent)], position(bind[i]) - position(bind[size_t(joint.parent)]));
        rig.joints.push_back(std::move(joint));
    }
    rig.foot = {rig.find("foot_l"), rig.find("foot_r")};
    if (rig.foot[0] < 0 || rig.foot[1] < 0) return {};
    return rig;
}

void poseEnemy(const EnemyRig& rig, const EnemyPosture& posture, const CharacterState& state, const Pose& source, const Mat4& root, std::vector<Mat4>& world) {
    const HumanoidRig& human = humanoidRig();
    thread_local std::vector<Mat4> reference;
    thread_local Pose pose;
    computeWorld(human.skel, source, root, reference);
    pose = source;
    const Stride stride = strideOf(state, pose);
    applyPosture(posture, state, pose);
    world.resize(rig.joints.size());
    for (size_t i = 0; i < rig.joints.size(); ++i) {
        const EnemyRig::Joint& joint = rig.joints[i];
        const Quat turn = joint.animated >= 0 ? pose.rotation[size_t(joint.animated)] : clothRotation(joint, stride);
        const Vec3 at = joint.parent < 0 ? joint.offset + pose.rootOffset : joint.offset;
        const Mat4 local = Mat4::translate(at) * Mat4::rotate(turn);
        world[i] = joint.parent < 0 ? root * local : world[size_t(joint.parent)] * local;
    }
    float lift = lowestFoot(reference, human.foot[0], human.foot[1]) - lowestFoot(world, rig.foot[0], rig.foot[1]);
    if (state.action == Action::Death) {
        const float fallen = fallProgress(state);
        const float body = position(reference[size_t(human.pelvis)]).y - position(world[0]).y + FALLEN_BODY_DEPTH * state.scale;
        lift += (body - lift) * fallen;
    }
    for (Mat4& m : world) m.m[13] += lift;
    if (state.action != Action::Death) return;
    const float floor = state.pos.y + TAIL_RADIUS * state.scale;
    for (size_t i = 0; i < world.size(); ++i)
        if (rig.joints[i].cloth == EnemyRig::Cloth::Tail) world[i].m[13] = std::max(world[i].m[13], floor);
}

}  // namespace game

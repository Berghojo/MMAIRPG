#include "engine/anim/skeleton.hpp"

#include <algorithm>
#include <cmath>

namespace mm {

int Skeleton::add(const std::string& name, int parent, Vec3 offset) {
    bones_.push_back({name, parent, offset});
    return int(bones_.size() - 1);
}

int Skeleton::find(const std::string& name) const {
    for (size_t i = 0; i < bones_.size(); ++i)
        if (bones_[i].name == name) return int(i);
    return -1;
}

void computeWorld(const Skeleton& s, const Pose& p, const Mat4& root, std::vector<Mat4>& out) {
    const auto& bones = s.bones();
    out.resize(bones.size());
    for (size_t i = 0; i < bones.size(); ++i) {
        const Bone& b = bones[i];
        const Vec3 t = b.parent < 0 ? b.offset + p.rootOffset : b.offset;
        const Quat rot = i < p.rotation.size() ? p.rotation[i] : Quat{};
        const Mat4 local = Mat4::translate(t) * Mat4::rotate(rot);
        out[i] = b.parent < 0 ? root * local : out[size_t(b.parent)] * local;
    }
}

Pose blend(const Pose& a, const Pose& b, float t) {
    Pose r(a.rotation.size());
    for (size_t i = 0; i < a.rotation.size(); ++i) r.rotation[i] = Quat::slerp(a.rotation[i], b.rotation[i], t);
    r.rootOffset = lerp3(a.rootOffset, b.rootOffset, t);
    return r;
}

void twoBoneIK(float l1, float l2, Vec2 target, float& rootAngle, float& bendAngle) {
    const float maxReach = (l1 + l2) * 0.9999f, minReach = std::abs(l1 - l2) + 1e-4f;
    float d = length(target);
    const Vec2 dir = d > 1e-6f ? target * (1.0f / d) : Vec2{0, 1};
    d = std::clamp(d, minReach, maxReach);
    const float cosKnee = std::clamp((l1 * l1 + l2 * l2 - d * d) / (2 * l1 * l2), -1.0f, 1.0f);
    bendAngle = PI - std::acos(cosKnee);
    const float cosHip = std::clamp((l1 * l1 + d * d - l2 * l2) / (2 * l1 * d), -1.0f, 1.0f);
    // angle of the target from straight down (x = forward, y = down) plus the hip's share of the bend
    rootAngle = std::atan2(dir.x, dir.y) + std::acos(cosHip);
}

}  // namespace mm

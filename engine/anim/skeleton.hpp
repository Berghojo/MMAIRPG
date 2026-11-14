#pragma once
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {

struct Bone {
    std::string name;
    int parent = -1;
    Vec3 offset;  // translation from the parent joint in the bind pose
};

/** Bone hierarchy (parents always precede children). */
class Skeleton {
public:
    int add(const std::string& name, int parent, Vec3 offset);
    int find(const std::string& name) const;
    const std::vector<Bone>& bones() const { return bones_; }
    size_t size() const { return bones_.size(); }

private:
    std::vector<Bone> bones_;
};

/** Local joint rotations + root translation. */
struct Pose {
    std::vector<Quat> rotation;
    Vec3 rootOffset;
    explicit Pose(size_t n = 0) : rotation(n) {}
};

/** Forward kinematics: world matrix of every joint. */
void computeWorld(const Skeleton& s, const Pose& p, const Mat4& root, std::vector<Mat4>& out);

/** Blends two poses (slerp per joint). */
Pose blend(const Pose& a, const Pose& b, float t);

/**
 * Analytic planar two-bone IK (law of cosines).
 * target = (forward, down) offset of the end effector from the root joint.
 * Returns the root swing angle (from straight down, positive = forward) and the bend of the
 * middle joint (0 = straight, positive = bent backwards like a knee). Unreachable targets are clamped.
 */
void twoBoneIK(float upper, float lower, Vec2 target, float& rootAngle, float& bendAngle);

}  // namespace mm

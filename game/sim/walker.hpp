#pragma once
#include <array>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"
#include "engine/terrain/heightfield.hpp"

namespace game {

struct CityPlan;

namespace walker {
constexpr int LEGS = 4;
constexpr float SPEED = 1.4f;
constexpr float STRIDE = 3.2f;
constexpr float SWING_FRACTION = 0.22f;
constexpr float CYCLE_TIME = STRIDE / SPEED;
constexpr float HIP_HEIGHT = 9.4f;
constexpr float HIP_ALONG = 2.4f;
constexpr float HIP_LATERAL = 1.9f;
constexpr float FOOT_LATERAL = 2.0f;
constexpr float FOOT_RADIUS = 0.95f;
constexpr float COLLIDER_RADIUS = 1.05f;
constexpr float ANKLE_HEIGHT = 0.6f;
constexpr float LIFT_HEIGHT = 1.1f;
constexpr float THIGH = 5.5f;
constexpr float SHIN = 6.0f;
constexpr float BOB = 0.12f;
constexpr float BODY_CLEARANCE = 2.4f;
}  // namespace walker

struct WalkerLegPose {
    mm::Vec3 hip, knee, ankle, foot;
    bool planted = true;
    float lift = 0;
};

struct WalkerPose {
    mm::Vec3 body;
    float yaw = 0;
    std::array<WalkerLegPose, walker::LEGS> legs;
};

struct WalkerFootstep {
    int leg = 0;
    mm::Vec3 pos;
};

struct WalkerLegSpec {
    float along, side, phase;
};
const WalkerLegSpec& walkerLegSpec(int leg);

mm::Vec3 walkerKnee(mm::Vec3 hip, mm::Vec3 ankle, mm::Vec3 pole);

class StreetWalker {
public:
    StreetWalker(const CityPlan& plan, const mm::Heightfield& ground);

    bool valid() const { return route_.size() > 8; }
    float routeLength() const { return length_; }
    const std::vector<mm::Vec2>& route() const { return route_; }
    mm::Vec2 routePoint(double arclength) const;
    mm::Vec2 routeTangent(double arclength) const;

    WalkerPose poseAt(double time) const;
    void setTime(double time);
    void update(float dt);
    double time() const { return time_; }
    const WalkerPose& pose() const { return pose_; }
    const std::vector<WalkerFootstep>& footsteps() const { return footsteps_; }
    void footColliders(std::vector<mm::Collider>& out) const;
    mm::Vec3 funnelTop() const;
    mm::Vec3 lampPosition() const;
    mm::Vec3 forward() const;

private:
    void buildRoute(const CityPlan& plan);
    void setRoute(const std::vector<mm::Vec2>& polygon, float fillet);
    mm::Vec3 footPosition(int leg, double time, bool& planted, float& lift) const;

    const mm::Heightfield& ground_;
    std::vector<mm::Vec2> route_;
    float length_ = 0, spacing_ = 1;
    double time_ = 0;
    WalkerPose pose_;
    std::vector<WalkerFootstep> footsteps_;
};

}  // namespace game

#include "game/sim/walker.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/city.hpp"

namespace game {

using mm::Collider;
using mm::PI;
using mm::Vec2;
using mm::Vec3;

namespace {

constexpr float SAMPLE_SPACING = 0.5f;
constexpr float HEADING_REACH = 2.5f;
constexpr float MIN_LOOP_LENGTH = 200.0f, MAX_LOOP_LENGTH = 720.0f, TARGET_LOOP_LENGTH = 420.0f;
constexpr float BRIDGE_CLEARANCE = 3.5f;
constexpr float PLAZA_CORNER_REACH = 12.0f;
constexpr float MIN_CUT_REACH = 4.0f, MAX_CUT_SHARE = 0.8f;
constexpr float KNEE_SIDE_BIAS = 0.35f;
constexpr float REACH_MARGIN = 0.05f;
constexpr int FILLET_STEPS = 10;
constexpr std::array<float, 3> FILLETS{10.0f, 8.0f, 6.0f};
constexpr std::array<float, 5> CHORD_DEPTHS{30.0f, 26.0f, 34.0f, 22.0f, 38.0f};

const std::array<WalkerLegSpec, walker::LEGS> LEG_SPECS{{
    {1.0f, 1.0f, 0.0f},
    {1.0f, -1.0f, 0.5f},
    {-1.0f, 1.0f, 0.75f},
    {-1.0f, -1.0f, 0.25f},
}};

Vec2 lateralOf(Vec2 heading) { return {heading.y, -heading.x}; }

float easeInOut(float t) { return t * t * (3.0f - 2.0f * t); }

float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float t = std::clamp(dot(p - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
    return length(p - (a + ab * t));
}

struct Candidate {
    std::vector<Vec2> polygon;
    float fillet = 10;
    float score = 0;
};

float polygonLength(const std::vector<Vec2>& polygon) {
    float total = 0;
    for (size_t i = 0; i < polygon.size(); ++i) total += length(polygon[(i + 1) % polygon.size()] - polygon[i]);
    return total;
}

void appendFillet(std::vector<Vec2>& out, Vec2 before, Vec2 corner, Vec2 after, float fillet) {
    const Vec2 in = normalize(corner - before), outward = normalize(after - corner);
    const float turn = std::abs(in.x * outward.y - in.y * outward.x);
    if (turn < 1e-3f) {
        out.push_back(corner);
        return;
    }
    const float reach = std::min({fillet, 0.45f * length(corner - before), 0.45f * length(after - corner)});
    const Vec2 a = corner - in * reach, b = corner + outward * reach;
    for (int k = 0; k <= FILLET_STEPS; ++k) {
        const float t = float(k) / float(FILLET_STEPS);
        out.push_back(a * ((1 - t) * (1 - t)) + corner * (2 * t * (1 - t)) + b * (t * t));
    }
}

std::vector<Vec2> resample(const std::vector<Vec2>& polygon, float fillet) {
    std::vector<Vec2> smooth;
    const size_t n = polygon.size();
    for (size_t i = 0; i < n; ++i) appendFillet(smooth, polygon[(i + n - 1) % n], polygon[i], polygon[(i + 1) % n], fillet);
    float total = 0;
    std::vector<float> cumulative{0};
    for (size_t i = 0; i < smooth.size(); ++i) {
        total += length(smooth[(i + 1) % smooth.size()] - smooth[i]);
        cumulative.push_back(total);
    }
    const int count = std::max(8, int(std::lround(total / SAMPLE_SPACING)));
    std::vector<Vec2> out;
    size_t segment = 0;
    for (int k = 0; k < count; ++k) {
        const float at = total * float(k) / float(count);
        while (segment + 2 < cumulative.size() && cumulative[segment + 1] < at) ++segment;
        const float span = std::max(cumulative[segment + 1] - cumulative[segment], 1e-6f);
        const float t = (at - cumulative[segment]) / span;
        const Vec2 a = smooth[segment], b = smooth[(segment + 1) % smooth.size()];
        out.push_back(a + (b - a) * t);
    }
    return out;
}

class Corridor {
public:
    explicit Corridor(const CityPlan& plan) : plan_(plan) {
        for (const CityBridge& bridge : plan.bridges) bridges_.push_back({{bridge.a.x, bridge.a.z}, {bridge.b.x, bridge.b.z}});
    }

    bool free(const std::vector<Vec2>& points) {
        const size_t n = points.size();
        for (size_t i = 0; i < n; ++i) {
            const Vec2 p = points[i];
            const Vec2 side = lateralOf(normalize(points[(i + 2) % n] - points[(i + n - 2) % n]));
            if (plan_.blocked(p.x, p.y, walker::BODY_CLEARANCE) || nearBridge(p)) return false;
            if (!footClear(p + side * walker::FOOT_LATERAL) || !footClear(p - side * walker::FOOT_LATERAL)) return false;
        }
        return true;
    }

private:
    bool nearBridge(Vec2 p) const {
        return std::any_of(bridges_.begin(), bridges_.end(),
                           [&](const std::pair<Vec2, Vec2>& b) { return distanceToSegment(p, b.first, b.second) < BRIDGE_CLEARANCE; });
    }
    bool footClear(Vec2 p) {
        if (plan_.blocked(p.x, p.y, walker::FOOT_RADIUS)) return false;
        scratch_.clear();
        plan_.colliders(p.x, p.y, walker::FOOT_RADIUS + 3.0f, scratch_);
        return std::none_of(scratch_.begin(), scratch_.end(), [&](const Collider& c) {
            return length(Vec2{c.x, c.z} - p) < c.radius + walker::FOOT_RADIUS;
        });
    }

    const CityPlan& plan_;
    std::vector<std::pair<Vec2, Vec2>> bridges_;
    std::vector<Collider> scratch_;
};

bool alongX(Vec2 from, Vec2 to) { return std::abs(from.y - to.y) < 1e-3f; }

bool cutAcrossPlaza(const CityPlan& plan, const std::array<Vec2, 4>& corners, size_t k, float depth, std::vector<Vec2>& polygon) {
    const Vec2 corner = corners[k], before = corners[(k + 3) % 4], after = corners[(k + 1) % 4], opposite = corners[(k + 2) % 4];
    const float dx = opposite.x > corner.x ? 1.0f : -1.0f, dz = opposite.y > corner.y ? 1.0f : -1.0f;
    const float plazaX = dx > 0 ? plan.plaza.x0 : plan.plaza.x1, plazaZ = dz > 0 ? plan.plaza.z0 : plan.plaza.z1;
    const float insetX = (plazaX - corner.x) * dx, insetZ = (plazaZ - corner.y) * dz;
    if (insetX < 0 || insetX > PLAZA_CORNER_REACH || insetZ < 0 || insetZ > PLAZA_CORNER_REACH) return false;
    const float reachX = insetX + plan.plaza.width() - depth, reachZ = insetZ + plan.plaza.depth() - depth;
    auto reachOn = [&](Vec2 neighbour) { return alongX(corner, neighbour) ? reachX : reachZ; };
    auto cutPoint = [&](Vec2 neighbour) { return corner + normalize(neighbour - corner) * reachOn(neighbour); };
    for (Vec2 neighbour : {before, after})
        if (reachOn(neighbour) < MIN_CUT_REACH || reachOn(neighbour) > MAX_CUT_SHARE * length(neighbour - corner)) return false;
    for (size_t i = 0; i < 4; ++i) {
        if (i != k) polygon.push_back(corners[i]);
        else polygon.push_back(cutPoint(before)), polygon.push_back(cutPoint(after));
    }
    return true;
}

std::vector<Candidate> loopCandidates(const CityPlan& plan) {
    std::vector<Candidate> out;
    auto add = [&](std::vector<Vec2> polygon, bool throughPlaza) {
        const float len = polygonLength(polygon);
        if (len < MIN_LOOP_LENGTH || len > MAX_LOOP_LENGTH) return;
        for (float fillet : FILLETS)
            out.push_back({polygon, fillet, (throughPlaza ? 1000.0f : 0.0f) + fillet * 5.0f - std::abs(len - TARGET_LOOP_LENGTH) * 0.5f});
    };
    for (size_t i0 = 0; i0 < plan.linesX.size(); ++i0)
        for (size_t i1 = i0 + 1; i1 < plan.linesX.size(); ++i1)
            for (size_t j0 = 0; j0 < plan.linesZ.size(); ++j0)
                for (size_t j1 = j0 + 1; j1 < plan.linesZ.size(); ++j1) {
                    const float x0 = plan.linesX[i0], x1 = plan.linesX[i1], z0 = plan.linesZ[j0], z1 = plan.linesZ[j1];
                    const std::array<Vec2, 4> corners{{{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}}};
                    for (size_t k = 0; k < 4; ++k)
                        for (float depth : CHORD_DEPTHS) {
                            std::vector<Vec2> polygon;
                            if (cutAcrossPlaza(plan, corners, k, depth, polygon)) add(std::move(polygon), true);
                        }
                    add({corners.begin(), corners.end()}, false);
                }
    std::stable_sort(out.begin(), out.end(), [](const Candidate& a, const Candidate& b) { return a.score > b.score; });
    return out;
}

}  // namespace

const WalkerLegSpec& walkerLegSpec(int leg) { return LEG_SPECS[size_t(leg)]; }

Vec3 walkerKnee(Vec3 hip, Vec3 ankle, Vec3 pole) {
    const float thigh = walker::THIGH, shin = walker::SHIN;
    const Vec3 span = ankle - hip;
    const float distance = std::clamp(length(span), std::abs(thigh - shin) + REACH_MARGIN, thigh + shin - REACH_MARGIN);
    const Vec3 axis = normalize(span);
    const float along = (distance * distance + thigh * thigh - shin * shin) / (2 * distance);
    const float height = std::sqrt(std::max(thigh * thigh - along * along, 0.0f));
    const Vec3 bend = normalize(pole - axis * dot(pole, axis));
    return hip + axis * along + bend * height;
}

StreetWalker::StreetWalker(const CityPlan& plan, const mm::Heightfield& ground) : ground_(ground) {
    buildRoute(plan);
    if (valid()) setTime(0);
}

void StreetWalker::buildRoute(const CityPlan& plan) {
    Corridor corridor(plan);
    for (const Candidate& c : loopCandidates(plan)) {
        std::vector<Vec2> points = resample(c.polygon, c.fillet);
        if (!corridor.free(points)) continue;
        route_ = std::move(points);
        length_ = polygonLength(route_);
        spacing_ = length_ / float(route_.size());
        return;
    }
}

Vec2 StreetWalker::routePoint(double arclength) const {
    const double loops = arclength / double(length_);
    const double wrapped = (loops - std::floor(loops)) * double(route_.size());
    const size_t i = std::min(size_t(wrapped), route_.size() - 1);
    const float t = float(wrapped - double(i));
    const Vec2 a = route_[i], b = route_[(i + 1) % route_.size()];
    return a + (b - a) * t;
}

Vec2 StreetWalker::routeTangent(double arclength) const {
    return normalize(routePoint(arclength + 1.0) - routePoint(arclength - 1.0));
}

Vec3 StreetWalker::footPosition(int leg, double time, bool& planted, float& lift) const {
    const WalkerLegSpec& spec = LEG_SPECS[size_t(leg)];
    const double stride = walker::STRIDE, swing = walker::SWING_FRACTION;
    const double cycles = time / double(walker::CYCLE_TIME);
    const double u = cycles - double(spec.phase);
    const double step = std::floor(u), within = u - step;
    const double landing = stride * (step + double(spec.phase) + swing) + double(spec.along * walker::HIP_ALONG) + (1.0 - swing) * stride * 0.5;
    planted = within >= swing;
    double arclength = landing;
    lift = 0;
    if (!planted) {
        const float progress = float(within / swing);
        arclength = landing - stride + stride * double(easeInOut(progress));
        lift = walker::LIFT_HEIGHT * std::sin(progress * PI);
    }
    const Vec2 p = routePoint(arclength) + lateralOf(routeTangent(arclength)) * (spec.side * walker::FOOT_LATERAL);
    return {p.x, ground_.height(p.x, p.y) + lift, p.y};
}

WalkerPose StreetWalker::poseAt(double time) const {
    WalkerPose pose;
    const double distance = time * double(walker::SPEED);
    const Vec2 centre = routePoint(distance);
    const Vec2 heading = normalize(routePoint(distance + HEADING_REACH) - routePoint(distance - HEADING_REACH));
    const Vec2 side = lateralOf(heading);
    pose.yaw = std::atan2(heading.x, heading.y);
    const float bob = walker::BOB * std::sin(float(std::fmod(time / double(walker::CYCLE_TIME), 1.0)) * 4 * PI);
    const float bodyY = ground_.height(centre.x, centre.y) + walker::HIP_HEIGHT + bob;
    pose.body = {centre.x, bodyY, centre.y};
    for (int i = 0; i < walker::LEGS; ++i) {
        const WalkerLegSpec& spec = LEG_SPECS[size_t(i)];
        WalkerLegPose& leg = pose.legs[size_t(i)];
        const Vec2 hip = centre + heading * (spec.along * walker::HIP_ALONG) + side * (spec.side * walker::HIP_LATERAL);
        leg.hip = {hip.x, bodyY, hip.y};
        leg.foot = footPosition(i, time, leg.planted, leg.lift);
        leg.ankle = leg.foot + Vec3{0, walker::ANKLE_HEIGHT, 0};
        const Vec3 pole = Vec3{heading.x, 0, heading.y} * spec.along + Vec3{side.x, 0, side.y} * (spec.side * KNEE_SIDE_BIAS);
        leg.knee = walkerKnee(leg.hip, leg.ankle, pole);
    }
    return pose;
}

void StreetWalker::setTime(double time) {
    time_ = time;
    pose_ = poseAt(time);
    footsteps_.clear();
}

void StreetWalker::update(float dt) {
    const WalkerPose before = pose_;
    time_ += double(dt);
    pose_ = poseAt(time_);
    footsteps_.clear();
    for (int i = 0; i < walker::LEGS; ++i)
        if (!before.legs[size_t(i)].planted && pose_.legs[size_t(i)].planted) footsteps_.push_back({i, pose_.legs[size_t(i)].foot});
}

void StreetWalker::footColliders(std::vector<Collider>& out) const {
    for (const WalkerLegPose& leg : pose_.legs) out.push_back({leg.foot.x, leg.foot.z, walker::COLLIDER_RADIUS});
}

Vec3 StreetWalker::forward() const { return {std::sin(pose_.yaw), 0, std::cos(pose_.yaw)}; }

Vec3 StreetWalker::funnelTop() const { return pose_.body + forward() * -1.0f + Vec3{0, 4.9f, 0}; }

Vec3 StreetWalker::lampPosition() const { return pose_.body + forward() * 4.6f + Vec3{0, 1.7f, 0}; }

}  // namespace game

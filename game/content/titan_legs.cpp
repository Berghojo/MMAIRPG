#include "game/content/titan_legs.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float SHORTEST_BEND = 0.12f;

Mat4 hangingFrom(Vec3 top, Vec3 bottom, Vec3 front, float restLength) {
    const Vec3 span = bottom - top;
    const float distance = std::max(1e-3f, length(span));
    const Vec3 up = span * (-1.0f / distance);
    const Vec3 side = normalize(cross(up, front)), ahead = cross(side, up);
    const float stretch = distance / restLength;
    Mat4 m;
    m.m[0] = side.x, m.m[1] = side.y, m.m[2] = side.z;
    m.m[4] = up.x * stretch, m.m[5] = up.y * stretch, m.m[6] = up.z * stretch;
    m.m[8] = ahead.x, m.m[9] = ahead.y, m.m[10] = ahead.z;
    m.m[12] = top.x, m.m[13] = top.y, m.m[14] = top.z;
    return m;
}
}

TitanLeg bendTitanLeg(const TitanLegStance& s) {
    TitanLeg leg;
    leg.hip = s.hip;
    leg.ankle = s.ground + Vec3{0, s.ankle, 0};
    const Vec3 span = leg.ankle - s.hip;
    const float distance = std::max(1e-3f, length(span)), reach = s.thigh + s.shin;
    const Vec3 down = span * (1.0f / distance);
    const float bent = std::clamp(distance, SHORTEST_BEND * reach, reach);
    const float along = std::clamp((s.thigh * s.thigh + bent * bent - s.shin * s.shin) / (2.0f * bent), -s.thigh, s.thigh);
    const float out = std::sqrt(std::max(0.0f, s.thigh * s.thigh - along * along));
    Vec3 pole = s.kneeTowards - down * dot(s.kneeTowards, down);
    pole = length(pole) > 1e-3f ? normalize(pole) : normalize(cross(down, Vec3{1, 0, 0}));
    leg.knee = s.hip + down * (along * distance / bent) + pole * out;
    leg.thigh = hangingFrom(leg.hip, leg.knee, pole, s.thigh);
    leg.shin = hangingFrom(leg.knee, leg.ankle, pole, s.shin);
    leg.foot = Mat4::translate(leg.ankle) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, s.yaw) * Quat::axisAngle({1, 0, 0}, s.toeDrop));
    return leg;
}

}

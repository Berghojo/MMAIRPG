#include "game/content/walker_model.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/hardsurface.hpp"

namespace game {

using mm::Mat4;
using mm::PI;
using mm::Quat;
using mm::Vec2;
using mm::Vec3;
namespace hs = mm::hs;

namespace {

constexpr float BOILER_Y = 1.6f, BOILER_RADIUS = 1.85f, BOILER_HALF_LENGTH = 3.0f;
constexpr float FUNNEL_Z = -1.0f, FUNNEL_TOP = 4.9f;
constexpr float COCKPIT_Z = 2.5f;
constexpr float HEADLAMP_Z = 3.95f;
constexpr float PISTON_HOUSING_LENGTH = 3.2f, PISTON_HOUSING_RADIUS = 0.26f, PISTON_ROD_RADIUS = 0.13f;
constexpr float PISTON_MOUNT_RISE = 1.7f, PISTON_SHIN_REACH = 1.9f;
constexpr int BOILER_SEGMENTS = 22;

Mat4 T(float x, float y, float z) { return Mat4::translate({x, y, z}); }
Mat4 rotX(float a) { return Mat4::rotate(Quat::axisAngle({1, 0, 0}, a)); }
Mat4 rotZ(float a) { return Mat4::rotate(Quat::axisAngle({0, 0, 1}, a)); }
Mat4 yToZ() { return rotX(PI / 2); }
Mat4 yToX() { return rotZ(-PI / 2); }

hs::Soup sphere(float r, int segments) {
    std::vector<Vec2> profile;
    constexpr int RINGS = 6;
    for (int k = 0; k <= RINGS; ++k) {
        const float a = PI * float(k) / float(RINGS);
        profile.push_back({std::sin(a) * r, -std::cos(a) * r});
    }
    return hs::lathe(profile, segments);
}

void rivetRow(hs::Soup& out, Vec3 from, Vec3 to, Vec3 normal, int count, float radius) {
    for (int k = 0; k < count; ++k) {
        const float t = count > 1 ? float(k) / float(count - 1) : 0.5f;
        out.append(hs::rivet(from + (to - from) * t + normal * 0.01f, normal, radius, 6));
    }
}

struct BodyParts {
    hs::Soup iron, copper, brass, lamp;
};

void buildBoiler(BodyParts& b) {
    const float h = BOILER_HALF_LENGTH, r = BOILER_RADIUS;
    const std::vector<Vec2> shell{{0, -h - 0.9f}, {r * 0.62f, -h - 0.75f}, {r * 0.93f, -h - 0.3f}, {r, -h}, {r, h}, {r * 0.93f, h + 0.3f}, {r * 0.62f, h + 0.75f}, {0, h + 0.9f}};
    b.copper.append(hs::lathe(shell, BOILER_SEGMENTS), T(0, BOILER_Y, 0) * yToZ());
    for (float z : {-2.3f, -0.9f, 0.5f, 1.9f}) {
        b.brass.append(hs::cylinder(r + 0.08f, z, z + 0.3f, BOILER_SEGMENTS, 0.05f), T(0, BOILER_Y, 0) * yToZ());
        rivetRow(b.brass, {0, BOILER_Y + r + 0.08f, z + 0.15f}, {0, BOILER_Y + r + 0.08f, z + 0.15f}, {0, 1, 0}, 1, 0.07f);
    }
    for (float side : {-1.0f, 1.0f}) {
        b.iron.append(hs::box({side * (r + 0.02f), BOILER_Y + 0.25f, 0.2f}, {0.12f, 0.9f, 2.6f}, 0.05f));
        rivetRow(b.iron, {side * (r + 0.14f), BOILER_Y + 0.9f, -2.3f}, {side * (r + 0.14f), BOILER_Y + 0.9f, 2.7f}, {side, 0, 0}, 12, 0.07f);
        rivetRow(b.iron, {side * (r + 0.14f), BOILER_Y - 0.4f, -2.3f}, {side * (r + 0.14f), BOILER_Y - 0.4f, 2.7f}, {side, 0, 0}, 12, 0.07f);
        b.brass.append(hs::cylinder(0.28f, -2.6f, 2.6f, 10, 0.05f), T(side * (r - 0.3f), BOILER_Y + r - 0.2f, 0) * yToZ());
    }
}

void buildChassis(BodyParts& b) {
    b.iron.append(hs::box({0, -0.1f, 0}, {walker::HIP_LATERAL, 0.55f, walker::HIP_ALONG + 0.9f}, 0.12f));
    for (int i = 0; i < walker::LEGS; ++i) {
        const WalkerLegSpec& spec = walkerLegSpec(i);
        const Mat4 at = T(spec.side * walker::HIP_LATERAL, 0, spec.along * walker::HIP_ALONG);
        b.brass.append(hs::cylinder(0.85f, -0.5f, 0.5f, 16, 0.08f), at * yToX());
        for (float side : {-1.0f, 1.0f}) b.iron.append(hs::cylinder(0.45f, 0.5f * side, 0.62f * side, 12, 0.04f), at * yToX());
        const float mountX = spec.side * (walker::HIP_LATERAL - 0.3f);
        b.brass.append(sphere(0.34f, 10), T(mountX, PISTON_MOUNT_RISE, spec.along * walker::HIP_ALONG));
        b.iron.append(hs::box({mountX, PISTON_MOUNT_RISE * 0.5f, spec.along * walker::HIP_ALONG}, {0.2f, PISTON_MOUNT_RISE * 0.5f, 0.25f}, 0.04f));
    }
}

void buildFunnel(BodyParts& b) {
    const float base = BOILER_Y + BOILER_RADIUS - 0.4f;
    const std::vector<Vec2> pipe{{0.62f, base}, {0.62f, base + 1.2f}, {0.5f, base + 1.9f}, {0.5f, FUNNEL_TOP - 0.55f}, {0.78f, FUNNEL_TOP - 0.1f}, {0.84f, FUNNEL_TOP}, {0.62f, FUNNEL_TOP}};
    b.iron.append(hs::lathe(pipe, 18), T(0, 0, FUNNEL_Z));
    b.brass.append(hs::cylinder(0.72f, base + 1.1f, base + 1.4f, 18, 0.05f), T(0, 0, FUNNEL_Z));
    b.brass.append(hs::cylinder(0.9f, FUNNEL_TOP - 0.2f, FUNNEL_TOP + 0.06f, 18, 0.04f), T(0, 0, FUNNEL_Z));
    b.iron.append(hs::cylinder(0.85f, base - 0.2f, base + 0.2f, 18, 0.05f), T(0, 0, FUNNEL_Z));
    for (float side : {-1.0f, 1.0f}) {
        b.copper.append(hs::cylinder(0.26f, 0, 1.4f, 10, 0.04f), T(side * 1.15f, BOILER_Y + BOILER_RADIUS - 0.25f, -2.4f));
        b.brass.append(hs::cylinder(0.32f, 1.4f, 1.56f, 10, 0.03f), T(side * 1.15f, BOILER_Y + BOILER_RADIUS - 0.25f, -2.4f));
    }
}

void buildCockpit(BodyParts& b) {
    const float base = BOILER_Y + BOILER_RADIUS - 0.5f;
    const std::vector<Vec2> dome{{1.25f, 0}, {1.3f, 0.3f}, {1.2f, 0.75f}, {0.85f, 1.15f}, {0.4f, 1.35f}, {0, 1.4f}};
    b.iron.append(hs::lathe(dome, 16), T(0, base, COCKPIT_Z));
    b.brass.append(hs::cylinder(1.36f, 0, 0.14f, 16, 0.04f), T(0, base, COCKPIT_Z));
    b.brass.append(hs::cylinder(1.0f, 1.3f, 1.42f, 14, 0.03f), T(0, base, COCKPIT_Z));
    for (int k = -2; k <= 2; ++k) {
        const float a = float(k) * 0.42f;
        const Vec3 at{std::sin(a) * 1.2f, base + 0.62f, COCKPIT_Z + std::cos(a) * 1.2f};
        b.lamp.append(hs::box({0, 0, 0}, {0.24f, 0.2f, 0.06f}, 0.02f), T(at.x, at.y, at.z) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)));
        b.brass.append(hs::box({0, 0, 0}, {0.34f, 0.3f, 0.04f}, 0.02f), T(at.x, at.y, at.z - 0.03f) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)));
    }
    b.brass.append(hs::cylinder(0.62f, HEADLAMP_Z - 0.1f, HEADLAMP_Z + 0.22f, 14, 0.05f), T(0, BOILER_Y + 0.1f, 0) * yToZ());
    b.lamp.append(hs::cylinder(0.5f, HEADLAMP_Z + 0.15f, HEADLAMP_Z + 0.3f, 14, 0.04f), T(0, BOILER_Y + 0.1f, 0) * yToZ());
}

struct LimbParts {
    hs::Soup iron, brass;
};

std::vector<Vec2> taperedOutline(float length, float baseHalf, float tipHalf) {
    return {{-baseHalf, 0.0f}, {baseHalf, 0.0f}, {tipHalf * 1.15f, length * 0.5f}, {tipHalf, length}, {-tipHalf, length}, {-tipHalf * 1.15f, length * 0.5f}};
}

LimbParts buildThigh() {
    LimbParts p;
    const float length = walker::THIGH;
    p.iron.append(hs::extrude(taperedOutline(length, 0.62f, 0.5f), 0.44f, 0.07f));
    for (float face : {-1.0f, 1.0f}) {
        rivetRow(p.iron, {-0.42f, 0.5f, face * 0.44f}, {-0.42f, length - 0.5f, face * 0.44f}, {0, 0, face}, 7, 0.065f);
        rivetRow(p.iron, {0.42f, 0.5f, face * 0.44f}, {0.42f, length - 0.5f, face * 0.44f}, {0, 0, face}, 7, 0.065f);
        p.brass.append(hs::box({0, length * 0.55f, face * 0.46f}, {0.3f, 0.5f, 0.04f}, 0.02f));
    }
    p.brass.append(hs::cylinder(0.6f, -0.62f, 0.62f, 14, 0.06f), yToX());
    p.brass.append(hs::cylinder(0.55f, -0.62f, 0.62f, 14, 0.06f), T(0, length, 0) * yToX());
    return p;
}

LimbParts buildShin() {
    LimbParts p;
    const float length = walker::SHIN;
    p.iron.append(hs::extrude(taperedOutline(length, 0.52f, 0.34f), 0.38f, 0.06f));
    for (float face : {-1.0f, 1.0f}) {
        rivetRow(p.iron, {-0.3f, 0.5f, face * 0.38f}, {-0.2f, length - 0.5f, face * 0.38f}, {0, 0, face}, 8, 0.055f);
        rivetRow(p.iron, {0.3f, 0.5f, face * 0.38f}, {0.2f, length - 0.5f, face * 0.38f}, {0, 0, face}, 8, 0.055f);
    }
    p.brass.append(hs::cylinder(0.5f, -0.5f, 0.5f, 14, 0.05f), yToX());
    p.brass.append(hs::cylinder(0.32f, -0.45f, 0.45f, 12, 0.04f), T(0, length, 0) * yToX());
    p.brass.append(hs::cylinder(0.46f, length * 0.2f, length * 0.2f + 0.3f, 12, 0.04f));
    p.brass.append(sphere(0.3f, 10), T(0, PISTON_SHIN_REACH, 0.5f));
    return p;
}

LimbParts buildFoot() {
    LimbParts p;
    const float r = walker::FOOT_RADIUS;
    p.iron.append(hs::lathe({{0, 0}, {r * 0.94f, 0}, {r, 0.08f}, {r, 0.3f}, {r * 0.72f, 0.5f}, {r * 0.42f, 0.56f}, {0, 0.58f}}, 16));
    for (int k = 0; k < 8; ++k) {
        const float a = float(k) * PI / 4.0f;
        p.brass.append(hs::rivet({std::sin(a) * r * 0.99f, 0.2f, std::cos(a) * r * 0.99f}, {std::sin(a), 0, std::cos(a)}, 0.06f, 6));
    }
    p.brass.append(hs::cylinder(r * 0.46f, 0.55f, 0.66f, 12, 0.03f));
    for (int k = 0; k < 3; ++k) {
        const float a = (float(k) - 1.0f) * 0.7f;
        p.iron.append(hs::box({std::sin(a) * (r + 0.1f), 0.12f, std::cos(a) * (r + 0.1f)}, {0.14f, 0.1f, 0.26f}, 0.03f), Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)));
    }
    return p;
}

hs::Soup buildPistonHousing() {
    hs::Soup s;
    s.append(hs::cylinder(PISTON_HOUSING_RADIUS, 0, PISTON_HOUSING_LENGTH, 12, 0.04f));
    for (float y : {0.25f, PISTON_HOUSING_LENGTH - 0.25f}) s.append(hs::cylinder(PISTON_HOUSING_RADIUS + 0.05f, y, y + 0.14f, 12, 0.02f));
    s.append(hs::cylinder(PISTON_HOUSING_RADIUS * 0.6f, PISTON_HOUSING_LENGTH, PISTON_HOUSING_LENGTH + 0.1f, 10, 0.01f));
    return s;
}

hs::Soup buildPistonRod() { return hs::cylinder(PISTON_ROD_RADIUS, 0, 1, 8, 0); }

Mat4 limbFrame(Vec3 origin, Vec3 direction, Vec3 outward) {
    const Vec3 y = normalize(direction);
    const Vec3 x = normalize(outward - y * dot(outward, y));
    const Vec3 z = cross(x, y);
    Mat4 m;
    const Vec3 columns[3] = {x, y, z};
    for (int c = 0; c < 3; ++c) {
        m(0, c) = columns[c].x;
        m(1, c) = columns[c].y;
        m(2, c) = columns[c].z;
    }
    m(0, 3) = origin.x, m(1, 3) = origin.y, m(2, 3) = origin.z;
    return m;
}

}  // namespace

std::vector<mm::MeshData> buildWalkerModel() {
    BodyParts body;
    buildBoiler(body);
    buildChassis(body);
    buildFunnel(body);
    buildCockpit(body);
    const LimbParts thigh = buildThigh(), shin = buildShin(), foot = buildFoot();
    std::vector<mm::MeshData> meshes;
    meshes.resize(size_t(WALKER_PARTS));
    auto set = [&](WalkerPart part, const hs::Soup& soup) { meshes[size_t(part)] = hs::toMesh(soup); };
    set(WalkerPart::BodyIron, body.iron);
    set(WalkerPart::BodyCopper, body.copper);
    set(WalkerPart::BodyBrass, body.brass);
    set(WalkerPart::Lamp, body.lamp);
    set(WalkerPart::ThighIron, thigh.iron);
    set(WalkerPart::ThighBrass, thigh.brass);
    set(WalkerPart::ShinIron, shin.iron);
    set(WalkerPart::ShinBrass, shin.brass);
    set(WalkerPart::Foot, foot.iron);
    set(WalkerPart::FootBrass, foot.brass);
    set(WalkerPart::PistonHousing, buildPistonHousing());
    set(WalkerPart::PistonRod, buildPistonRod());
    return meshes;
}

WalkerSurface walkerSurface(WalkerPart part) {
    switch (part) {
        case WalkerPart::BodyCopper: return {mm::srgb(0.42f, 0.24f, 0.15f), 0.42f, 1, 0, 2, 3};
        case WalkerPart::BodyBrass:
        case WalkerPart::ThighBrass:
        case WalkerPart::ShinBrass:
        case WalkerPart::FootBrass:
        case WalkerPart::PistonHousing: return {mm::srgb(0.62f, 0.45f, 0.2f), 0.34f, 1, 0, 2, 2};
        case WalkerPart::Lamp: return {mm::srgb(1.0f, 0.78f, 0.45f), 0.3f, 0, 5.0f, 7, 4};
        case WalkerPart::PistonRod: return {mm::srgb(0.7f, 0.7f, 0.72f), 0.2f, 1, 0, 2, 5};
        default: return {mm::srgb(0.17f, 0.16f, 0.155f), 0.55f, 1, 0, 2, 1};
    }
}

void walkerPlacements(const WalkerPose& pose, std::vector<WalkerPlacement>& out) {
    out.clear();
    const Mat4 bodyFrame = T(pose.body.x, pose.body.y, pose.body.z) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, pose.yaw));
    for (WalkerPart part : {WalkerPart::BodyIron, WalkerPart::BodyCopper, WalkerPart::BodyBrass, WalkerPart::Lamp}) out.push_back({part, bodyFrame});
    const Vec3 forward{std::sin(pose.yaw), 0, std::cos(pose.yaw)}, left{forward.z, 0, -forward.x};
    for (int i = 0; i < walker::LEGS; ++i) {
        const WalkerLegPose& leg = pose.legs[size_t(i)];
        const WalkerLegSpec& spec = walkerLegSpec(i);
        const Vec3 outward = left * spec.side;
        const Mat4 thighFrame = limbFrame(leg.hip, leg.knee - leg.hip, outward);
        const Mat4 shinFrame = limbFrame(leg.knee, leg.ankle - leg.knee, outward);
        out.push_back({WalkerPart::ThighIron, thighFrame});
        out.push_back({WalkerPart::ThighBrass, thighFrame});
        out.push_back({WalkerPart::ShinIron, shinFrame});
        out.push_back({WalkerPart::ShinBrass, shinFrame});
        const Mat4 footFrame = T(leg.foot.x, leg.foot.y, leg.foot.z) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, pose.yaw));
        out.push_back({WalkerPart::Foot, footFrame});
        out.push_back({WalkerPart::FootBrass, footFrame});
        const Vec3 mount = leg.hip + Vec3{0, PISTON_MOUNT_RISE, 0} - left * (spec.side * 0.3f);
        const Vec3 anchor = shinFrame.transformPoint({0, PISTON_SHIN_REACH, 0.5f});
        const Vec3 toAnchor = anchor - mount;
        const float distance = length(toAnchor);
        const Mat4 pistonFrame = limbFrame(mount, toAnchor, outward);
        out.push_back({WalkerPart::PistonHousing, pistonFrame});
        const float rod = std::max(distance - PISTON_HOUSING_LENGTH, 0.05f);
        out.push_back({WalkerPart::PistonRod, pistonFrame * T(0, PISTON_HOUSING_LENGTH, 0) * Mat4::scale({1, rod, 1})});
    }
}

}  // namespace game

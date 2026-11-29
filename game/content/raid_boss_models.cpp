#include "game/content/raid_boss_models.hpp"

#include <algorithm>
#include <cmath>

#include "engine/render/hardsurface.hpp"

namespace game {

using mm::Mat4;
using mm::MeshData;
using mm::PI;
using mm::Quat;
using mm::Vec2;
using mm::Vec3;
namespace hs = mm::hs;

namespace {

constexpr float CREASE_DEGREES = 38.0f;

Mat4 T(float x, float y, float z) { return Mat4::translate({x, y, z}); }
Mat4 rotX(float a) { return Mat4::rotate(Quat::axisAngle({1, 0, 0}, a)); }
Mat4 rotY(float a) { return Mat4::rotate(Quat::axisAngle({0, 1, 0}, a)); }
Mat4 rotZ(float a) { return Mat4::rotate(Quat::axisAngle({0, 0, 1}, a)); }
Mat4 yToZ() { return rotX(PI * 0.5f); }
Mat4 yToX() { return rotZ(-PI * 0.5f); }

hs::Soup sphere(float r, int segs, int rings = 6) {
    std::vector<Vec2> prof;
    prof.reserve(size_t(rings + 1));
    for (int k = 0; k <= rings; ++k) {
        const float a = PI * float(k) / float(rings);
        prof.push_back({std::sin(a) * r, -std::cos(a) * r});
    }
    return hs::lathe(prof, segs);
}

void buildKernwaechter(std::vector<MeshData>& out) {
    hs::Soup torsoIron, torsoBrass, coreGlow;
    torsoIron.append(hs::box({0, 0.25f, 0}, {1.25f, 1.35f, 0.95f}, 0.16f));
    torsoIron.append(hs::cylinder(1.15f, -1.1f, -0.35f, 14, 0.1f));
    torsoIron.append(hs::box({0, 1.25f, -0.15f}, {1.85f, 0.65f, 1.05f}, 0.18f));
    for (float sx : {-1.0f, 1.0f}) {
        torsoIron.append(hs::cylinder(0.95f, -0.55f, 0.55f, 14, 0.1f), T(sx * 1.95f, 1.45f, 0.0f) * yToX());
        torsoBrass.append(hs::cylinder(1.04f, -0.16f, 0.16f, 14, 0.04f), T(sx * 1.95f, 1.45f, 0.0f) * yToX());
        torsoIron.append(hs::cylinder(0.28f, 0.0f, 2.3f, 10, 0.05f), T(sx * 0.85f, 1.55f, -0.78f) * rotX(-0.22f));
        torsoBrass.append(hs::cylinder(0.36f, 2.15f, 2.42f, 10, 0.04f), T(sx * 0.85f, 1.55f, -0.78f) * rotX(-0.22f));
        std::vector<Vec3> cable;
        for (int k = 0; k < 8; ++k) {
            const float u = float(k) / 7.0f;
            cable.push_back({sx * (0.65f + 1.55f * u + 0.35f * std::sin(u * PI)), 0.9f - 1.5f * u + 0.45f * std::sin(u * PI), -0.95f - 1.35f * u});
        }
        torsoIron.append(hs::sweep(hs::circle(0.16f, 7), cable));
        torsoBrass.append(hs::sweep(hs::circle(0.19f, 7), {cable[2], cable[3]}));
        torsoBrass.append(hs::sweep(hs::circle(0.19f, 7), {cable[5], cable[6]}));
    }
    torsoBrass.append(hs::extrude(hs::gearOutline(16, 0.78f, 0.94f), {hs::circle(0.54f, 18)}, {0.16f}, 0.03f), T(0, 0.52f, 0.94f));
    torsoBrass.append(hs::cylinder(0.68f, 0.90f, 1.18f, 18, 0.04f), T(0, 0.52f, 0.0f) * yToZ());
    coreGlow.append(sphere(0.56f, 16, 8), T(0, 0.52f, 1.04f));
    torsoBrass.append(hs::box({0, -0.58f, 0.88f}, {0.95f, 0.24f, 0.22f}, 0.06f));
    for (int k = -2; k <= 2; ++k) torsoBrass.append(hs::rivet({float(k) * 0.42f, 1.42f, 0.96f}, {0, 0, 1}, 0.08f, 6));

    hs::Soup headIron, headGlow;
    const std::vector<Vec2> dome{{0, 0}, {0.62f, 0}, {0.68f, 0.25f}, {0.62f, 0.72f}, {0.36f, 1.02f}, {0.14f, 1.25f}, {0, 1.32f}};
    headIron.append(hs::lathe(dome, 12));
    headIron.append(hs::box({0, 0.45f, 0.56f}, {0.42f, 0.28f, 0.16f}, 0.04f));
    headGlow.append(hs::box({0, 0.50f, 0.70f}, {0.32f, 0.11f, 0.06f}, 0.02f));

    hs::Soup armIron, armBrass, armGlow;
    armIron.append(hs::cylinder(0.46f, -1.65f, 0.0f, 12, 0.06f));
    armBrass.append(hs::cylinder(0.54f, -0.25f, 0.15f, 12, 0.04f));
    armBrass.append(hs::cylinder(0.56f, -1.85f, -1.45f, 12, 0.06f));
    armIron.append(hs::cylinder(0.62f, -3.45f, -1.75f, 12, 0.08f));
    armBrass.append(hs::cylinder(0.70f, -2.15f, -1.92f, 12, 0.04f));
    armBrass.append(hs::cylinder(0.72f, -3.38f, -3.15f, 12, 0.04f));
    armIron.append(hs::box({0, -3.72f, 0.18f}, {0.58f, 0.36f, 0.62f}, 0.08f));
    for (float sx : {-0.38f, 0.0f, 0.38f}) armBrass.append(hs::box({sx, -4.08f, 0.32f}, {0.12f, 0.22f, 0.36f}, 0.03f));
    armGlow.append(hs::cylinder(0.44f, -2.92f, -2.35f, 12, 0.02f), T(0, 0, 0.26f));

    hs::Soup legIron, legBrass;
    legIron.append(hs::cylinder(0.56f, -1.55f, 0.0f, 12, 0.07f));
    legBrass.append(hs::cylinder(0.64f, -1.75f, -1.35f, 12, 0.06f));
    legIron.append(hs::cylinder(0.50f, -3.10f, -1.60f, 12, 0.07f));
    legBrass.append(hs::cylinder(0.58f, -2.85f, -2.62f, 12, 0.04f));
    legIron.append(hs::box({0, -3.28f, 0.28f}, {0.66f, 0.24f, 0.92f}, 0.06f));
    legBrass.append(hs::box({0, -3.18f, 0.98f}, {0.48f, 0.16f, 0.24f}, 0.04f));

    out[size_t(RaidBossPart::KernTorsoIron)] = hs::toMesh(torsoIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernTorsoBrass)] = hs::toMesh(torsoBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernCoreGlow)] = hs::toMesh(coreGlow, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernHeadIron)] = hs::toMesh(headIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernHeadGlow)] = hs::toMesh(headGlow, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernArmIron)] = hs::toMesh(armIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernArmBrass)] = hs::toMesh(armBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernArmGlow)] = hs::toMesh(armGlow, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernLegIron)] = hs::toMesh(legIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::KernLegBrass)] = hs::toMesh(legBrass, CREASE_DEGREES);
}

void buildDampfladung(std::vector<MeshData>& out) {
    hs::Soup baseIron, baseBrass, turretIron, turretBrass, barrelIron, barrelBrass, ventGlow;
    baseIron.append(hs::cylinder(2.25f, 0.0f, 0.75f, 8, 0.08f));
    baseBrass.append(hs::extrude(hs::gearOutline(20, 1.95f, 2.20f), {hs::circle(1.45f, 20)}, {0.22f}, 0.03f), T(0, 0.85f, 0) * rotX(PI * 0.5f));
    for (int k = 0; k < 4; ++k) {
        const float a = float(k) * PI * 0.5f + PI * 0.25f;
        const Mat4 leg = rotY(a);
        baseIron.append(hs::box({0, 0.48f, 2.45f}, {0.42f, 0.34f, 0.95f}, 0.06f), leg);
        baseIron.append(hs::box({0, 0.16f, 3.25f}, {0.58f, 0.18f, 0.52f}, 0.05f), leg);
        baseBrass.append(hs::cylinder(0.28f, 0.0f, 0.72f, 10, 0.04f), leg * T(0, 0.2f, 3.1f));
    }

    turretIron.append(hs::box({0, 1.15f, -0.35f}, {1.55f, 1.05f, 1.85f}, 0.16f));
    turretIron.append(hs::cylinder(1.55f, 0.0f, 0.55f, 12, 0.06f));
    for (float sx : {-1.0f, 1.0f}) {
        turretIron.append(hs::cylinder(0.72f, -1.35f, 1.15f, 14, 0.08f), T(sx * 1.65f, 1.25f, -0.25f) * yToZ());
        turretBrass.append(hs::cylinder(0.78f, -0.95f, -0.72f, 14, 0.04f), T(sx * 1.65f, 1.25f, -0.25f) * yToZ());
        turretBrass.append(hs::cylinder(0.78f, 0.42f, 0.65f, 14, 0.04f), T(sx * 1.65f, 1.25f, -0.25f) * yToZ());
        turretIron.append(hs::cylinder(0.26f, 1.95f, 3.55f, 10, 0.04f), T(sx * 1.05f, 0.0f, -1.45f));
        turretBrass.append(hs::cylinder(0.34f, 3.35f, 3.65f, 10, 0.04f), T(sx * 1.05f, 0.0f, -1.45f));
    }
    turretBrass.append(hs::cylinder(0.92f, 2.05f, 2.45f, 14, 0.06f), T(0, 0, -0.45f));

    const std::vector<Vec2> tube{{0.68f, 0.0f}, {0.68f, 1.6f}, {0.56f, 2.4f}, {0.52f, 4.4f}, {0.74f, 4.75f}, {0.74f, 5.15f}, {0.42f, 5.15f}, {0.42f, 4.7f}};
    barrelIron.append(hs::lathe(tube, 16), yToZ());
    for (float z : {0.5f, 1.8f, 3.2f, 4.8f}) barrelBrass.append(hs::cylinder(z > 4.0f ? 0.80f : 0.64f, z, z + 0.24f, 16, 0.04f), yToZ());
    barrelBrass.append(hs::box({0, -0.62f, 1.2f}, {0.52f, 0.28f, 1.45f}, 0.05f));

    ventGlow.append(hs::box({0, 0, 0}, {0.62f, 0.42f, 0.18f}, 0.04f));

    out[size_t(RaidBossPart::DampfBaseIron)] = hs::toMesh(baseIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfBaseBrass)] = hs::toMesh(baseBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfTurretIron)] = hs::toMesh(turretIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfTurretBrass)] = hs::toMesh(turretBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfBarrelIron)] = hs::toMesh(barrelIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfBarrelBrass)] = hs::toMesh(barrelBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::DampfVentGlow)] = hs::toMesh(ventGlow, CREASE_DEGREES);
}

void buildGeistermaschine(std::vector<MeshData>& out) {
    hs::Soup coreIron, coreBrass, coreGlow, ringOuter, ringInner, wispIron, wispGlow;
    const std::vector<Vec2> obelisk{{0, -1.95f}, {0.45f, -1.35f}, {1.05f, -0.35f}, {1.12f, 0.45f}, {0.65f, 1.45f}, {0.22f, 2.05f}, {0, 2.25f}};
    coreIron.append(hs::lathe(obelisk, 8));
    for (int k = 0; k < 4; ++k) {
        const Mat4 r = rotY(float(k) * PI * 0.5f);
        coreIron.append(hs::box({0, 0.15f, 1.18f}, {0.22f, 1.25f, 0.24f}, 0.04f), r);
        coreBrass.append(hs::box({0, 0.15f, 1.38f}, {0.14f, 0.95f, 0.08f}, 0.02f), r);
    }
    coreBrass.append(hs::cylinder(1.22f, -0.14f, 0.14f, 12, 0.04f));
    coreGlow.append(hs::cylinder(1.15f, 0.22f, 0.44f, 12));
    coreGlow.append(hs::cylinder(1.04f, -0.44f, -0.22f, 12));
    coreGlow.append(sphere(0.28f, 12, 8), T(0, 2.48f, 0));
    for (int k = 0; k < 4; ++k) {
        const Mat4 r = rotY(float(k) * PI * 0.5f + PI * 0.25f);
        coreGlow.append(hs::box({0, 0.12f, 1.06f}, {0.14f, 1.05f, 0.16f}, 0.02f), r);
    }

    ringOuter.append(hs::extrude(hs::gearOutline(24, 2.35f, 2.62f), {hs::circle(2.02f, 24)}, {0.18f}, 0.03f));
    ringInner.append(hs::extrude(hs::gearOutline(16, 1.62f, 1.84f), {hs::circle(1.36f, 20)}, {0.14f}, 0.02f));

    const std::vector<Vec2> shard{{0, -0.75f}, {0.28f, -0.25f}, {0.32f, 0.25f}, {0, 0.85f}};
    wispIron.append(hs::lathe(shard, 6));
    wispGlow.append(hs::cylinder(0.37f, -0.15f, 0.15f, 8));
    wispGlow.append(sphere(0.14f, 8, 6), T(0, 0.92f, 0));

    out[size_t(RaidBossPart::GeistCoreIron)] = hs::toMesh(coreIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistCoreBrass)] = hs::toMesh(coreBrass, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistCoreGlow)] = hs::toMesh(coreGlow, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistRingOuter)] = hs::toMesh(ringOuter, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistRingInner)] = hs::toMesh(ringInner, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistWispIron)] = hs::toMesh(wispIron, CREASE_DEGREES);
    out[size_t(RaidBossPart::GeistWispGlow)] = hs::toMesh(wispGlow, CREASE_DEGREES);
}

}

std::vector<MeshData> buildRaidBossModels() {
    std::vector<MeshData> out;
    out.resize(RAID_BOSS_PARTS);
    buildKernwaechter(out);
    buildDampfladung(out);
    buildGeistermaschine(out);
    return out;
}

RaidBossSurface raidBossSurface(RaidBossPart part) {
    const Vec3 darkIron = mm::srgb(0.24f, 0.26f, 0.28f);
    const Vec3 bronze = mm::srgb(0.32f, 0.27f, 0.22f);
    const Vec3 obsidian = mm::srgb(0.18f, 0.19f, 0.26f);
    const Vec3 brass = mm::srgb(0.84f, 0.65f, 0.30f);
    const Vec3 arcaneBrass = mm::srgb(0.68f, 0.58f, 0.42f);
    const Vec3 emerald = mm::srgb(0.22f, 1.0f, 0.48f);
    const Vec3 furnace = mm::srgb(1.0f, 0.58f, 0.16f);
    const Vec3 spectral = mm::srgb(0.42f, 0.48f, 1.0f);
    switch (part) {
        case RaidBossPart::KernTorsoIron:
        case RaidBossPart::KernHeadIron:
        case RaidBossPart::KernArmIron:
        case RaidBossPart::KernLegIron: return {darkIron, 0.42f, 1.0f, 0.0f, 2, 11.0f};
        case RaidBossPart::KernTorsoBrass:
        case RaidBossPart::KernArmBrass:
        case RaidBossPart::KernLegBrass: return {brass, 0.30f, 1.0f, 0.0f, 2, 12.0f};
        case RaidBossPart::KernCoreGlow:
        case RaidBossPart::KernHeadGlow: return {emerald, 0.20f, 0.0f, 6.5f, 0, 13.0f};
        case RaidBossPart::KernArmGlow: return {furnace, 0.25f, 0.0f, 4.2f, 0, 14.0f};
        case RaidBossPart::DampfBaseIron:
        case RaidBossPart::DampfTurretIron:
        case RaidBossPart::DampfBarrelIron: return {bronze, 0.44f, 1.0f, 0.0f, 2, 21.0f};
        case RaidBossPart::DampfBaseBrass:
        case RaidBossPart::DampfTurretBrass:
        case RaidBossPart::DampfBarrelBrass: return {brass, 0.28f, 1.0f, 0.0f, 2, 22.0f};
        case RaidBossPart::DampfVentGlow: return {furnace, 0.20f, 0.0f, 6.0f, 0, 23.0f};
        case RaidBossPart::GeistCoreIron:
        case RaidBossPart::GeistWispIron: return {obsidian, 0.36f, 1.0f, 0.0f, 2, 31.0f};
        case RaidBossPart::GeistCoreBrass:
        case RaidBossPart::GeistRingOuter:
        case RaidBossPart::GeistRingInner: return {arcaneBrass, 0.28f, 1.0f, 0.0f, 2, 32.0f};
        case RaidBossPart::GeistCoreGlow:
        case RaidBossPart::GeistWispGlow: return {spectral, 0.15f, 0.0f, 7.0f, 0, 33.0f};
        default: return {darkIron, 0.5f, 1.0f, 0.0f, 2, 1.0f};
    }
}

void raidBossPlacements(const RaidBossPose& pose, std::vector<RaidBossPlacement>& out) {
    out.clear();
    const float deathK = pose.alive ? 0.0f : std::clamp(pose.deadTime / 1.1f, 0.0f, 1.0f);
    const float collapse = deathK * deathK;
    const float stunK = pose.stunned > 0.0f ? 1.0f : 0.0f;
    const float castWave = pose.casting > 0.0f ? std::sin(pose.time * 7.0f) * 0.5f + 0.5f : 0.0f;
    const Mat4 root = T(pose.pos.x, pose.pos.y, pose.pos.z) * rotY(pose.yaw);

    if (pose.boss == RaidBoss::Kernwaechter) {
        const float walkK = std::clamp(pose.speed / 3.0f, 0.0f, 1.0f) * (1.0f - collapse);
        const float ph = pose.walkPhase * 2.0f * PI;
        const float bob = std::sin(pose.time * 2.2f) * 0.08f * (1.0f - collapse) + std::abs(std::sin(ph)) * 0.14f * walkK;
        const float drop = collapse * 2.45f + stunK * 0.45f;
        const float torsoPitch = collapse * 1.15f + stunK * 0.35f + (pose.attacking ? std::sin(pose.attackProgress * PI) * 0.28f : 0.0f);
        const float torsoYaw = pose.attacking ? std::sin(pose.attackProgress * PI * 2.0f) * 0.32f : std::sin(ph) * 0.10f * walkK;
        const Mat4 torso = root * T(0, 4.15f + bob - drop, collapse * 0.8f) * rotY(torsoYaw) * rotX(torsoPitch);
        const float coreGlow = pose.alive ? (pose.overload > 0.0f ? 2.4f + 0.6f * std::sin(pose.time * 12.0f) : pose.phase > 1 ? 1.5f : 1.0f) : 0.15f;
        out.push_back({RaidBossPart::KernTorsoIron, torso, 1.0f});
        out.push_back({RaidBossPart::KernTorsoBrass, torso, 1.0f});
        out.push_back({RaidBossPart::KernCoreGlow, torso, coreGlow});
        const Mat4 head = torso * T(0, 1.90f, 0.15f) * rotX(stunK * 0.35f - castWave * 0.18f);
        out.push_back({RaidBossPart::KernHeadIron, head, 1.0f});
        out.push_back({RaidBossPart::KernHeadGlow, head, coreGlow});
        for (int s = 0; s < 2; ++s) {
            const float sx = s == 0 ? 1.0f : -1.0f;
            float armPitch = -std::sin(ph + float(s) * PI) * 0.42f * walkK;
            if (pose.casting > 0.0f || pose.overload > 0.0f) armPitch = -0.95f - 0.25f * castWave;
            else if (pose.attacking) armPitch = s == 1 ? (-1.35f + 2.3f * pose.attackProgress) : (-0.35f + 0.5f * pose.attackProgress);
            armPitch = armPitch * (1.0f - collapse) + 0.45f * collapse;
            const float armOut = sx * (0.22f + 0.22f * castWave + 0.35f * collapse);
            const Mat4 arm = torso * T(sx * 2.25f, 1.32f, 0.05f) * rotZ(armOut) * rotX(armPitch);
            out.push_back({RaidBossPart::KernArmIron, arm, 1.0f});
            out.push_back({RaidBossPart::KernArmBrass, arm, 1.0f});
            out.push_back({RaidBossPart::KernArmGlow, arm, pose.alive ? 1.0f + 0.6f * castWave : 0.1f});
            const float legPitch = std::sin(ph + float(s) * PI) * 0.45f * walkK * (1.0f - collapse) + collapse * (s == 0 ? 0.55f : -0.45f);
            const Mat4 leg = root * T(sx * 1.15f, 3.35f - collapse * 1.75f, 0.0f) * rotX(legPitch);
            out.push_back({RaidBossPart::KernLegIron, leg, 1.0f});
            out.push_back({RaidBossPart::KernLegBrass, leg, 1.0f});
        }
        return;
    }

    if (pose.boss == RaidBoss::Dampfladung) {
        const float glow = pose.alive ? (pose.vented > 0.0f ? 2.2f + 0.5f * std::sin(pose.time * 10.0f) : 0.55f + 0.45f * castWave) : 0.08f;
        out.push_back({RaidBossPart::DampfBaseIron, root, 1.0f});
        out.push_back({RaidBossPart::DampfBaseBrass, root, 1.0f});
        const float turretDrop = collapse * 0.55f;
        const float turretTilt = collapse * 0.32f + (pose.vented > 0.0f ? std::sin(pose.time * 18.0f) * 0.03f : 0.0f);
        const Mat4 turret = root * T(0, 0.85f - turretDrop, 0) * rotZ(turretTilt);
        out.push_back({RaidBossPart::DampfTurretIron, turret, 1.0f});
        out.push_back({RaidBossPart::DampfTurretBrass, turret, 1.0f});
        const float barrelElev = collapse > 0.0f ? 0.48f * collapse : (-0.28f - 0.32f * castWave + (pose.vented > 0.0f ? 0.25f : 0.0f));
        const float recoil = pose.attacking ? std::sin(pose.attackProgress * PI) * 0.75f : 0.0f;
        const Mat4 barrel = turret * T(0, 1.65f, 0.65f - recoil) * rotX(barrelElev);
        out.push_back({RaidBossPart::DampfBarrelIron, barrel, 1.0f});
        out.push_back({RaidBossPart::DampfBarrelBrass, barrel, 1.0f});
        const float ventPush = pose.vented > 0.0f ? 0.35f : 0.0f;
        for (float sx : {-1.0f, 1.0f}) {
            const Mat4 vent = turret * T(sx * (1.65f + ventPush), 1.35f, 0.2f) * rotY(sx * PI * 0.5f);
            out.push_back({RaidBossPart::DampfVentGlow, vent, glow});
        }
        return;
    }

    const float hover = pose.alive ? (3.55f + std::sin(pose.time * 1.9f) * 0.35f) : (3.55f * (1.0f - collapse) + 0.95f * collapse);
    const float spinRate = pose.phase > 1 ? 1.85f : 1.0f;
    const float glow = pose.alive ? (1.25f + 0.45f * std::sin(pose.time * 4.5f) + 0.8f * castWave) : 0.12f;
    const Mat4 core = root * T(0, hover, 0) * rotY(pose.time * 0.35f * (1.0f - collapse)) * rotZ(collapse * 0.85f);
    out.push_back({RaidBossPart::GeistCoreIron, core, 1.0f});
    out.push_back({RaidBossPart::GeistCoreBrass, core, 1.0f});
    out.push_back({RaidBossPart::GeistCoreGlow, core, glow});
    const Mat4 outerRing = core * rotX(pose.time * 0.85f * spinRate * (1.0f - collapse) + 0.4f) * rotY(pose.time * 0.6f * spinRate * (1.0f - collapse));
    const Mat4 innerRing = core * rotZ(-pose.time * 1.25f * spinRate * (1.0f - collapse) + 0.9f) * rotX(1.1f);
    out.push_back({RaidBossPart::GeistRingOuter, outerRing, 1.0f});
    out.push_back({RaidBossPart::GeistRingInner, innerRing, 1.0f});
    for (int k = 0; k < 3; ++k) {
        const float a = float(k) * (2.0f * PI / 3.0f) + pose.time * 0.95f * spinRate * (1.0f - collapse);
        const float orbitR = 3.1f + 0.35f * castWave - 0.9f * collapse;
        const float wispY = hover + std::sin(pose.time * 2.4f + float(k) * 2.1f) * 0.45f * (1.0f - collapse) - 0.55f * collapse;
        const Mat4 wisp = root * T(std::sin(a) * orbitR, std::max(0.6f, wispY), std::cos(a) * orbitR) * rotY(a) * rotX(collapse * 1.1f);
        out.push_back({RaidBossPart::GeistWispIron, wisp, 1.0f});
        out.push_back({RaidBossPart::GeistWispGlow, wisp, glow});
    }
}

RaidBossLight raidBossLight(const RaidBossPose& pose) {
    if (!pose.alive) return {pose.pos + Vec3{0, 1.5f, 0}, {0, 0, 0}, 1.0f};
    if (pose.boss == RaidBoss::Kernwaechter) {
        const float boost = pose.overload > 0.0f ? 2.1f : pose.phase > 1 ? 1.4f : 1.0f;
        return {pose.pos + Vec3{0, 4.6f, 0}, Vec3{1.4f, 6.8f, 3.0f} * boost, 26.0f};
    }
    if (pose.boss == RaidBoss::Dampfladung) {
        const float boost = pose.vented > 0.0f ? 2.0f : 1.0f;
        return {pose.pos + Vec3{0, 2.8f, 0}, Vec3{7.2f, 3.6f, 1.1f} * boost, 22.0f};
    }
    return {pose.pos + Vec3{0, 3.6f, 0}, Vec3{2.8f, 3.2f, 8.2f}, 26.0f};
}

size_t raidBossTriangles(const std::vector<MeshData>& meshes, RaidBoss boss) {
    size_t total = 0;
    auto add = [&](RaidBossPart first, RaidBossPart last) {
        for (int i = int(first); i <= int(last); ++i)
            if (size_t(i) < meshes.size()) total += meshes[size_t(i)].indices.size() / 3;
    };
    if (boss == RaidBoss::Kernwaechter) add(RaidBossPart::KernTorsoIron, RaidBossPart::KernLegBrass);
    else if (boss == RaidBoss::Dampfladung) add(RaidBossPart::DampfBaseIron, RaidBossPart::DampfVentGlow);
    else add(RaidBossPart::GeistCoreIron, RaidBossPart::GeistWispGlow);
    return total;
}

}

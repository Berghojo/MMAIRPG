#pragma once
#include <array>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/mesh.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

enum class RaidBossPart : int {
    KernTorsoIron,
    KernTorsoBrass,
    KernCoreGlow,
    KernHeadIron,
    KernHeadGlow,
    KernArmIron,
    KernArmBrass,
    KernArmGlow,
    KernLegIron,
    KernLegBrass,
    DampfBaseIron,
    DampfBaseBrass,
    DampfTurretIron,
    DampfTurretBrass,
    DampfBarrelIron,
    DampfBarrelBrass,
    DampfVentGlow,
    GeistCoreIron,
    GeistCoreBrass,
    GeistCoreGlow,
    GeistRingOuter,
    GeistRingInner,
    GeistWispIron,
    GeistWispGlow,
    Count
};
constexpr int RAID_BOSS_PARTS = int(RaidBossPart::Count);

struct RaidBossSurface {
    mm::Vec3 albedo;
    float roughness = 0.45f;
    float metallic = 1.0f;
    float emissive = 0.0f;
    int material = 2;
    float seed = 1.0f;
};

struct RaidBossPose {
    RaidBoss boss = RaidBoss::Kernwaechter;
    mm::Vec3 pos;
    float yaw = 0.0f;
    float time = 0.0f;
    float walkPhase = 0.0f;
    float speed = 0.0f;
    float casting = 0.0f;
    float stunned = 0.0f;
    float overload = -1.0f;
    float vented = 0.0f;
    int phase = 1;
    bool alive = true;
    float deadTime = 0.0f;
    bool attacking = false;
    float attackProgress = 0.0f;
};

struct RaidBossPlacement {
    RaidBossPart part;
    mm::Mat4 model;
    float emissiveScale = 1.0f;
};

struct RaidBossLight {
    mm::Vec3 pos;
    mm::Vec3 colour;
    float radius = 16.0f;
};

std::vector<mm::MeshData> buildRaidBossModels();
RaidBossSurface raidBossSurface(RaidBossPart part);
void raidBossPlacements(const RaidBossPose& pose, std::vector<RaidBossPlacement>& out);
RaidBossLight raidBossLight(const RaidBossPose& pose);
size_t raidBossTriangles(const std::vector<mm::MeshData>& meshes, RaidBoss boss);

}

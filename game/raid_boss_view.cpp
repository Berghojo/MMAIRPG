#include <algorithm>
#include <cmath>

#include "game/game.hpp"

namespace game {
using namespace mm;

void Game::buildRaidBossMeshes() {
    raidBossMeshes_.clear();
    for (const MeshData& mesh : buildRaidBossModels()) raidBossMeshes_.push_back(meshes_->add(mesh));
}

bool Game::isRaidBossActor(const Actor& a) const {
    return a.instance && a.kind == EnemyKind::Boss && a.encounter >= 0 && a.encounter < int(dungeon_.bossSites.size()) && !raidBossMeshes_.empty();
}

void Game::addRaidBoss(const Actor& a) {
    const RaidBoss bossKind = dungeon_.bossSites[size_t(a.encounter)].boss;
    const std::string glbName = "models/characters/raid_boss_" + std::to_string(int(bossKind)) + ".glb";
    if (pbrBank_.find(glbName) != nullptr) {
        const Mat4 root = Mat4::translate(a.anim.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, a.anim.yaw));
        pbrBank_.appendPropPbr(glbName, root, true, renderer_->pbrItems);
        if (a.alive()) {
            const InstanceRun& run = sim_->run();
            RaidBossPose pose;
            pose.boss = bossKind;
            pose.pos = a.anim.pos;
            pose.yaw = a.anim.yaw;
            pose.time = a.anim.time;
            pose.overload = run.encounter == a.encounter ? run.overload : -1.0f;
            const RaidBossLight light = raidBossLight(pose);
            renderer_->dynamicLights.push_back({light.pos, light.radius, light.colour, 0.14f});
        }
        return;
    }
    const InstanceRun& run = sim_->run();
    RaidBossPose pose;
    pose.boss = bossKind;
    pose.pos = a.anim.pos;
    pose.yaw = a.anim.yaw;
    pose.time = a.anim.time;
    pose.walkPhase = a.anim.walkPhase;
    pose.speed = a.speed;
    pose.casting = a.casting;
    pose.stunned = a.stunned;
    pose.overload = run.encounter == a.encounter ? run.overload : -1.0f;
    pose.vented = run.encounter == a.encounter ? run.vented : 0.0f;
    pose.phase = a.phase;
    pose.alive = a.alive();
    pose.deadTime = a.deadTime;
    const bool swing = a.anim.action == Action::Attack1 || a.anim.action == Action::Attack2 || a.anim.action == Action::Attack3;
    pose.attacking = swing;
    if (swing) {
        const float dur = std::max(animActionLength(a.anim), 1e-3f);
        pose.attackProgress = std::clamp(a.anim.actionTime / dur, 0.0f, 1.0f);
    }
    raidBossPlacements(pose, raidBossDraws_);
    const float flash = a.anim.action == Action::Hit && a.anim.actionTime < 0.12f ? 0.35f : 0.0f;
    for (const RaidBossPlacement& p : raidBossDraws_) {
        const RaidBossSurface s = raidBossSurface(p.part);
        DynamicInstance d;
        d.mesh = raidBossMeshes_[size_t(p.part)];
        d.model = p.model;
        d.albedo = s.albedo;
        d.roughness = s.roughness;
        d.metallic = s.metallic;
        d.emissive = s.emissive * p.emissiveScale + flash;
        d.material = s.material;
        d.seed = s.seed;
        dynamic_.push_back(d);
    }
    const RaidBossLight light = raidBossLight(pose);
    if (a.alive()) renderer_->dynamicLights.push_back({light.pos, light.radius, light.colour, 0.14f});
}

}

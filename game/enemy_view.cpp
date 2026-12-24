#include "game/enemy_view.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/projectile_props.hpp"
#include "game/sim/skill_anim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float LOB_PEAK_PER_METRE = 0.2f, LOB_PEAK_MAX = 3.5f;

Vec3 lobPoint(Vec3 from, Vec3 to, float t) {
    const float peak = std::min(LOB_PEAK_MAX, length(Vec2{to.x - from.x, to.z - from.z}) * LOB_PEAK_PER_METRE);
    return from + (to - from) * t + Vec3{0, 4.0f * peak * t * (1.0f - t), 0};
}

constexpr float PROP_DRAW_METRES = 140.0f, PROP_NEAR = 18.0f, PROP_MID = 45.0f;
constexpr float PROP_RADIUS = 2.6f;
constexpr float LIGHT_METRES = 45.0f, LIGHT_REACH = 5.0f;
constexpr float HIDEOUT_SCALE = 0.62f;
constexpr float TRAP_ARM_SECONDS = 0.6f;
constexpr float MISSILE_SPIN = 9.0f, CRYSTAL_SPIN = 4.0f;
constexpr Vec3 CRYSTAL_LIGHT{0.9f, 2.6f, 5.2f};
constexpr float CRYSTAL_LIGHT_REACH = 5.0f;
constexpr const char* PROP_FOLDER = "models/enemies/rustjack/";
constexpr const char* PROP_FILES[] = {"junk_pile", "snap_trap", "scrap_lump", "signal_crystal"};

Vec3 position(const Mat4& m) { return {m.m[12], m.m[13], m.m[14]}; }
Mat4 placed(Vec3 at, float yaw, float scale) { return Mat4::translate(at) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::scale({scale, scale, scale}); }

EnemyView::Prop missileProp(EnemyMissile missile) { return missile == EnemyMissile::Crystal ? EnemyView::Prop::SignalCrystal : EnemyView::Prop::ScrapLump; }

float chargeGlow(const Actor& a, const EnemyDef& def) {
    if (a.enemy.ability < 0) return 1.0f;
    const EnemyAbility& ability = def.abilities[size_t(a.enemy.ability)];
    if (a.enemy.released) return 1.8f;
    return 1.0f + 1.6f * std::clamp(1.0f - a.casting / std::max(ability.windup, 0.05f), 0.0f, 1.0f);
}
}  // namespace

EnemyView::Model EnemyView::collect(const UploadedGlb* glb) {
    Model model;
    if (!glb) return model;
    for (const UploadedSubmesh& part : glb->parts)
        for (int lod = 0; lod < LODS; ++lod)
            if (part.nodeName == "LOD" + std::to_string(lod)) model.mesh[size_t(lod)] = part.mesh;
    if (model.mesh[0].indexCount == 0) return model;
    for (int lod = 1; lod < LODS; ++lod)
        if (model.mesh[size_t(lod)].indexCount == 0) model.mesh[size_t(lod)] = model.mesh[size_t(lod - 1)];
    model.source = glb;
    return model;
}

void EnemyView::load(const EnemyCatalog& catalog, PbrAssetBank& bank, MeshPool& pool) {
    std::vector<std::string> paths;
    for (const EnemyDef& def : catalog.enemies) paths.push_back(def.model);
    for (const std::string& path : paths) bank.preloadGlb(path, pool, GlbJoints::Own);
    for (const char* prop : PROP_FILES) bank.preloadGlb(std::string(PROP_FOLDER) + prop + ".glb", pool, GlbJoints::Own);
    for (const std::string& path : paths) {
        const UploadedGlb* glb = bank.find(path);
        Model model = collect(glb);
        if (model.source && !glb->skins.empty()) model.rig = buildEnemyRig(glb->skins.front());
        models_.push_back(std::move(model));
    }
    for (size_t p = 0; p < props_.size(); ++p) props_[p] = collect(bank.find(std::string(PROP_FOLDER) + PROP_FILES[p] + ".glb"));
}

bool EnemyView::hasModel(const Actor& a) const {
    return a.enemy.def >= 0 && size_t(a.enemy.def) < models_.size() && models_[size_t(a.enemy.def)].rig.valid();
}

bool EnemyView::visible(const Actor& a, const Camera& camera) {
    return camera.frustum.sphereVisible(a.anim.pos + Vec3{0, 1.0f * a.anim.scale, 0}, 1.9f * a.anim.scale + 1.0f);
}

int64_t EnemyView::draw(const Actor& a, const EnemyDef& def, const CharacterState& anim, const Pose& pose, const Mat4& root, int lod, Renderer& renderer) {
    const Model& model = models_[size_t(a.enemy.def)];
    poseEnemy(model.rig, def.posture, anim, pose, root, world_);
    PbrDrawItem item;
    item.boneBase = int(renderer.bones.size());
    for (size_t i = 0; i < world_.size(); ++i) renderer.bones.push_back(world_[i] * model.rig.joints[i].inverseBind);
    item.mesh = model.mesh[size_t(lod)];
    item.shadowMesh = model.mesh[size_t(std::min(lod + 1, LODS - 1))];
    item.materialId = model.source->parts.front().materialId;
    item.isCharacter = true;
    renderer.pbrItems.push_back(item);
    const int bone = model.rig.find(def.light.bone);
    if (def.light.strength > 0 && bone >= 0 && a.alive()) {
        const Vec3 at = position(world_[size_t(bone)]);
        const float flicker = 0.92f + 0.08f * std::sin(anim.time * 11.0f + float(a.id));
        renderer.dynamicLights.push_back({at, LIGHT_REACH * anim.scale, def.light.colour * (def.light.strength * flicker * chargeGlow(a, def)), 0.0f});
    }
    return int64_t(item.mesh.indexCount / 3);
}

void EnemyView::drawProp(Prop prop, const Mat4& model, Vec3 centre, const Camera& camera, Renderer& renderer) const {
    const Model& m = props_[size_t(prop)];
    const float distance = length(centre - camera.eye);
    if (!m.source || distance > PROP_DRAW_METRES || !camera.frustum.sphereVisible(centre, PROP_RADIUS)) return;
    const int lod = distance < PROP_NEAR ? 0 : distance < PROP_MID ? 1 : 2;
    PbrDrawItem item;
    item.mesh = m.mesh[size_t(lod)];
    item.shadowMesh = m.mesh[size_t(std::min(lod + 1, LODS - 1))];
    item.materialId = m.source->parts.front().materialId;
    item.model = model;
    renderer.pbrItems.push_back(item);
}

void EnemyView::placeCampProps(const WorldSim& sim, const std::string& map) {
    campProps_.clear();
    placedFor_ = map;
    if (!sim.enemies()) return;
    for (const EnemyCamp& camp : sim.enemies()->camps) {
        if (camp.map != map) continue;
        for (const auto& p : camp.props) {
            for (size_t k = 0; k < props_.size(); ++k) {
                if (p.prop != PROP_FILES[k]) continue;
                const Vec2 at = camp.at + p.at;
                const Vec3 base{at.x, sim.floorAt(at), at.y};
                campProps_.push_back({Prop(k), placed(base, p.yaw, 1.0f), base + Vec3{0, 0.8f, 0}});
            }
        }
    }
}

void EnemyView::drawCamps(const WorldSim& sim, const std::string& map, const Camera& camera, Renderer& renderer) {
    if (placedFor_ != map) placeCampProps(sim, map);
    for (const CampProp& p : campProps_) drawProp(p.prop, p.model, p.centre, camera, renderer);
    for (const Actor& a : sim.actors()) {
        const bool emerging = a.enemy.mode == EnemyMode::Emerging && a.enemy.camp >= 0;
        if (!a.enemy.active() || !(a.enemy.hidden() || emerging)) continue;
        const float burst = emerging ? std::clamp(1.0f - a.anim.actionTime / skillAnimTiming(SkillAnim::EnemySpawn).release, 0.0f, 1.0f) : 1.0f;
        if (burst > 0) drawProp(Prop::JunkPile, placed(a.anim.pos, a.enemy.homeYaw, HIDEOUT_SCALE * burst), a.anim.pos, camera, renderer);
    }
}

void EnemyView::drawHazards(const WorldSim& sim, const Camera& camera, Renderer& renderer) const {
    for (const EnemyTrap& trap : sim.traps()) {
        const float grown = std::clamp(1.0f - trap.arming / TRAP_ARM_SECONDS, 0.25f, 1.0f);
        drawProp(Prop::SnapTrap, placed(trap.pos, trap.yaw, grown), trap.pos, camera, renderer);
    }
    for (const Projectile& p : sim.projectiles()) {
        if (p.missile == EnemyMissile::None) continue;
        const float yaw = std::atan2(p.dir.x, p.dir.y), spin = p.left * MISSILE_SPIN;
        drawProp(missileProp(p.missile), placed(p.pos, yaw, 1.0f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, -spin)), p.pos, camera, renderer);
    }
    for (const Telegraph& t : sim.telegraphs()) {
        const float since = t.time - (t.windup - t.flight);
        if (t.missile == EnemyMissile::None || t.flight <= 0 || since < 0) continue;
        const Vec3 at = lobPoint(t.launch, {t.center.x, t.launch.y - 1.2f, t.center.y}, std::min(1.0f, since / t.flight));
        drawProp(missileProp(t.missile), placed(at, since * CRYSTAL_SPIN, 1.3f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, since * MISSILE_SPIN)), at, camera, renderer);
        if (t.missile == EnemyMissile::Crystal && length(at - camera.eye) < LIGHT_METRES) renderer.dynamicLights.push_back({at, CRYSTAL_LIGHT_REACH, CRYSTAL_LIGHT, 0.0f});
    }
}

}  // namespace game

#include "game/enemy_view.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/projectile_props.hpp"
#include "game/sim/enemy_motion.hpp"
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
constexpr float LOB_TURN = 4.0f;
constexpr float MISSILE_LIGHT_REACH = 5.0f;
constexpr float WIDEST_LIGHT_SCALE = 4.0f, LOOMING_SCALE = 6.0f;

Vec3 position(const Mat4& m) { return {m.m[12], m.m[13], m.m[14]}; }
Mat4 placed(Vec3 at, float yaw, float scale) { return Mat4::translate(at) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, yaw)) * Mat4::scale({scale, scale, scale}); }

constexpr float HEAT_GLOW = 1.2f, OVERHEAT_GLOW = 3.0f;

constexpr float GONE_BELOW = 0.02f, THINNEST_BODY = 0.04f, BLINK_STRETCH = 0.45f;
constexpr float BROKEN_GLOW = 0.15f;
constexpr int BARRIER_SHARDS = 6;
constexpr float BARRIER_REACH = 0.95f, BARRIER_TURN = 0.9f, BARRIER_METRES = 45.0f;

float chargeGlow(const Actor& a, const EnemyDef& def) {
    if (a.enemy.overheated > 0) return OVERHEAT_GLOW;
    if (a.enemy.staggered > 0) return BROKEN_GLOW;
    if (def.heat.active() && a.enemy.ability < 0) return 1.0f + HEAT_GLOW * a.enemy.heat;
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

void EnemyView::load(const EnemyCatalog& catalog, std::span<const EnemyDef> companions, PbrAssetBank& bank, MeshPool& pool) {
    std::vector<std::string> paths;
    for (const EnemyDef& def : catalog.enemies) paths.push_back(def.model);
    for (const EnemyDef& def : companions) paths.push_back(def.model);
    for (const std::string& path : paths) bank.preloadGlb(path, pool, GlbJoints::Own);
    for (const EnemyPropDef& prop : catalog.props) bank.preloadGlb(prop.model, pool, GlbJoints::Own);
    for (const std::string& path : paths) {
        const UploadedGlb* glb = bank.find(path);
        Model model = collect(glb);
        if (model.source && !glb->skins.empty()) model.rig = buildEnemyRig(glb->skins.front());
        models_.push_back(std::move(model));
    }
    for (const EnemyPropDef& prop : catalog.props) props_.push_back(collect(bank.find(prop.model)));
}

bool EnemyView::hasModel(const Actor& a) const {
    return a.enemy.def >= 0 && size_t(a.enemy.def) < models_.size() && models_[size_t(a.enemy.def)].rig.valid();
}

std::optional<Vec3> EnemyView::jointDrawnLast(const Actor& a, const std::string& bone) const {
    const int joint = hasModel(a) ? models_[size_t(a.enemy.def)].rig.find(bone) : -1;
    return joint >= 0 && size_t(joint) < world_.size() ? std::optional<Vec3>(position(world_[size_t(joint)])) : std::nullopt;
}

bool EnemyView::hovers(const Actor& a) const {
    return hasModel(a) && models_[size_t(a.enemy.def)].rig.core >= 0;
}

bool EnemyView::visible(const Actor& a, const Camera& camera) {
    return camera.frustum.sphereVisible(a.anim.pos + Vec3{0, 1.0f * a.anim.scale, 0}, 1.9f * a.anim.scale + 1.0f);
}

namespace {
constexpr float STRUCK_FLASH_SECONDS = 0.11f;
}

int64_t EnemyView::draw(const Actor& a, const EnemyDef& def, const CharacterState& anim, const Pose& pose, const Mat4& root, int lod, float struckSeconds, float heat, float ice, Renderer& renderer) {
    const Model& model = models_[size_t(a.enemy.def)];
    const PartShift dying = shapeInDeath(def.motions.get(), anim);
    const float presence = bodyPresence(anim);
    const float width = std::max(presence, THINNEST_BODY);
    poseEnemy(model.rig, def, anim, pose, root * Mat4::scale({width, 1.0f + BLINK_STRETCH * (1.0f - presence), width}), world_);
    if (1.0f + std::min(dying[SHAPE_WIDTH], dying[SHAPE_HEIGHT]) < GONE_BELOW) return 0;
    heat = std::max(heat, dying[SHAPE_GLOW]), ice = std::max(ice, -dying[SHAPE_GLOW]);
    PbrDrawItem item;
    item.boneBase = int(renderer.bones.size());
    for (size_t i = 0; i < world_.size(); ++i) renderer.bones.push_back(world_[i] * model.rig.joints[i].inverseBind);
    item.mesh = model.mesh[size_t(lod)];
    item.shadowMesh = model.mesh[size_t(std::min(lod + 1, LODS - 1))];
    item.materialId = model.source->parts.front().materialId;
    item.isCharacter = true;
    if (anim.scale > LOOMING_SCALE) item.flags |= PBR_LOOMING;
    if (a.alive() && a.faction == Faction::Hostile) item.flags |= PBR_FOE;
    item.flags |= uint32_t(255.0f * std::clamp(struckSeconds / STRUCK_FLASH_SECONDS, 0.0f, 1.0f)) << PBR_FLASH_SHIFT;
    item.flags |= uint32_t(127.0f * std::clamp(ice > 0 ? ice : heat, 0.0f, 1.0f)) << PBR_HEAT_SHIFT;
    if (ice > 0) item.flags |= PBR_ICE;
    renderer.pbrItems.push_back(item);
    const int bone = model.rig.find(def.light.bone);
    if (def.light.strength > 0 && bone >= 0 && a.alive()) {
        const Vec3 at = position(world_[size_t(bone)]);
        const float flicker = 0.92f + 0.08f * std::sin(anim.time * 11.0f + float(a.id));
        renderer.dynamicLights.push_back({at, LIGHT_REACH * std::min(anim.scale, WIDEST_LIGHT_SCALE), def.light.colour * (def.light.strength * flicker * chargeGlow(a, def)), 0.0f});
    }
    return int64_t(item.mesh.indexCount / 3);
}

void EnemyView::drawProp(int prop, const Mat4& model, Vec3 centre, const Camera& camera, Renderer& renderer) const {
    if (prop < 0 || prop >= int(props_.size())) return;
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

void EnemyView::drawHideouts(const WorldSim& sim, const Camera& camera, Renderer& renderer) const {
    if (!sim.enemies()) return;
    for (const Actor& a : sim.actors()) {
        const bool emerging = a.enemy.mode == EnemyMode::Emerging && a.enemy.ambusher;
        if (!a.enemy.active() || !(a.enemy.hidden() || emerging)) continue;
        const float burst = emerging ? std::clamp(1.0f - a.anim.actionTime / skillAnimTiming(SkillAnim::EnemySpawn).release, 0.0f, 1.0f) : 1.0f;
        const int hideout = sim.enemies()->factions[size_t(sim.enemyDef(a)->faction)].hideout;
        if (burst > 0) drawProp(hideout, placed(a.anim.pos, a.enemy.homeYaw, HIDEOUT_SCALE * burst), a.anim.pos, camera, renderer);
    }
}

void EnemyView::drawBarriers(const WorldSim& sim, const Camera& camera, float seconds, Renderer& renderer) const {
    if (!sim.enemies()) return;
    for (const Actor& a : sim.actors()) {
        if (a.enemy.barrier <= 0 || !a.alive() || a.enemy.hidden() || length(a.anim.pos - camera.eye) > BARRIER_METRES || !visible(a, camera)) continue;
        const int shard = sim.enemies()->factions[size_t(sim.enemyDef(a)->faction)].wardShard;
        const int shards = int(std::ceil(float(BARRIER_SHARDS) * std::min(1.0f, a.enemy.barrier / std::max(a.enemy.barrierFull, 1.0f))));
        const float scale = a.anim.scale, reach = BARRIER_REACH * scale;
        for (int k = 0; k < shards; ++k) {
            const float angle = 2 * PI * float(k) / float(BARRIER_SHARDS) + seconds * BARRIER_TURN;
            const Vec3 at = a.anim.pos + Vec3{std::sin(angle) * reach, scale * (1.05f + 0.16f * std::sin(seconds * 1.7f + float(k) * 2.1f)), std::cos(angle) * reach};
            drawProp(shard, placed(at, angle, 0.95f * std::sqrt(scale)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, -PI / 2)), at, camera, renderer);
        }
    }
}

void EnemyView::drawHazards(const WorldSim& sim, const Camera& camera, Renderer& renderer) const {
    for (const EnemyTrap& trap : sim.traps()) {
        const float grown = std::clamp(1.0f - trap.arming / TRAP_ARM_SECONDS, 0.25f, 1.0f);
        drawProp(trap.look, placed(trap.pos, trap.yaw, grown), trap.pos, camera, renderer);
    }
    if (!sim.enemies()) return;
    const std::vector<EnemyPropDef>& looks = sim.enemies()->props;
    for (const Projectile& p : sim.projectiles()) {
        if (p.missile < 0) continue;
        const float yaw = std::atan2(p.dir.x, p.dir.y), spin = p.left * looks[size_t(p.missile)].spin;
        drawProp(p.missile, placed(p.pos, yaw, 1.0f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, -spin)), p.pos, camera, renderer);
    }
    for (const Telegraph& t : sim.telegraphs()) {
        const float since = t.time - (t.windup - t.flight);
        if (t.missile < 0 || t.flight <= 0 || since < 0) continue;
        const Vec3 at = lobPoint(t.launch, {t.center.x, t.launch.y - t.drop, t.center.y}, std::min(1.0f, since / t.flight));
        const EnemyPropDef& look = looks[size_t(t.missile)];
        drawProp(t.missile, placed(at, since * LOB_TURN, 1.3f) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, since * look.spin)), at, camera, renderer);
        if (look.light > 0 && length(at - camera.eye) < LIGHT_METRES) renderer.dynamicLights.push_back({at, MISSILE_LIGHT_REACH, look.colour * look.light, 0.0f});
    }
}

}  // namespace game

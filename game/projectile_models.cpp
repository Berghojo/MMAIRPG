#include "game/projectile_models.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/model_asset.hpp"

namespace game {

namespace {

constexpr float NEAR_LOD_METRES = 22.0f, MID_LOD_METRES = 60.0f, DRAW_METRES = 140.0f;
constexpr float DRONE_HEIGHT = 1.7f, DRONE_RISE_SECONDS = 0.7f, DRONE_BOB = 0.06f, UNFOLD_SECONDS = 0.25f;
constexpr float CREASE_DEGREES = 40.0f;

float eased(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

void ProjectileModels::load(mm::MeshPool& pool) {
    for (int p = 1; p < int(ProjectileProp::Count); ++p) {
        const ProjectileProp prop = ProjectileProp(p);
        palettes_[size_t(p)] = propPalette(prop);
        const std::string assetPath = propAssetPath(prop);
        const auto& asset = cachedModelAsset(assetPath);
        if (!asset) continue;
        for (int lod = 0; lod < LODS && lod < asset->lodCount; ++lod) {
            std::array<mm::hs::Soup, SLOT_COUNT> soups;
            for (const ModelAssetPart& part : asset->parts) {
                if (part.slot < 0 || part.slot >= SLOT_COUNT) continue;
                const mm::hs::Soup& from = part.lods[size_t(lod)];
                mm::hs::Soup& into = soups[size_t(part.slot)];
                const uint32_t base = uint32_t(into.p.size());
                into.p.insert(into.p.end(), from.p.begin(), from.p.end());
                for (uint32_t i : from.idx) into.idx.push_back(base + i);
            }
            for (int s = 0; s < SLOT_COUNT; ++s) {
                if (soups[size_t(s)].idx.empty()) continue;
                meshes_[size_t(p)][size_t(lod)][size_t(s)] = pool.add(mm::hs::toMesh(soups[size_t(s)], CREASE_DEGREES));
                triangles_[size_t(p)][size_t(lod)] += soups[size_t(s)].triangles();
            }
        }
    }
}

void ProjectileModels::draw(ProjectileProp prop, const mm::Mat4& model, float distance, std::vector<mm::DynamicInstance>& out) const {
    const int lod = distance < NEAR_LOD_METRES ? 0 : distance < MID_LOD_METRES ? 1 : 2;
    for (int s = 0; s < SLOT_COUNT; ++s) {
        const mm::MeshHandle& mesh = meshes_[size_t(prop)][size_t(lod)][size_t(s)];
        if (mesh.indexCount == 0) continue;
        const SlotMaterial& m = palettes_[size_t(prop)][size_t(s)];
        mm::DynamicInstance d;
        d.mesh = mesh;
        d.castsShadow = false;
        d.model = model;
        d.albedo = m.albedo;
        d.roughness = m.rough;
        d.metallic = m.metal;
        d.emissive = m.emissive;
        d.material = m.type;
        out.push_back(d);
    }
}

void ProjectileModels::append(const WorldSim& sim, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    for (const Projectile& pr : sim.projectiles()) {
        if (pr.blade()) continue;
        const PropSpec spec = shotProp(pr.skill);
        const float distance = length(pr.pos - camera);
        if (spec.prop == ProjectileProp::None || distance > DRAW_METRES) continue;
        const float yaw = std::atan2(pr.dir.x, pr.dir.y);
        draw(spec.prop, propTransform(spec, pr.pos, yaw, 0.0f, -spec.spin * pr.left), distance, out);
    }
    for (const Actor& a : sim.actors()) {
        const float distance = length(a.anim.pos - camera);
        if (a.fx.frozenTime <= 0 || !a.alive() || distance > DRAW_METRES) continue;
        const float size = 0.75f * a.anim.scale, tall = 2.6f * a.anim.scale;
        draw(ProjectileProp::IceFloor, Mat4::translate(a.anim.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, float(a.id % 11))) * Mat4::scale({size, tall, size}), distance, out);
    }
}

void ProjectileModels::appendZone(const AbilityZone& zone, const mm::Vec3& camera, std::vector<mm::DynamicInstance>& out) const {
    using namespace mm;
    const float distance = length(zone.pos - camera);
    if (distance > DRAW_METRES) return;
    const float grown = 0.3f + 0.7f * eased(zone.time / UNFOLD_SECONDS);
    if (zone.kind == ZoneKind::Beacon) draw(ProjectileProp::HealingBeacon, propTransform({ProjectileProp::HealingBeacon, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    if (zone.kind == ZoneKind::Wall) {
        constexpr float SINKING = 0.45f, AUTHORED_HALF_WIDTH = 1.0f;
        const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
        const float up = eased(zone.time / UNFOLD_SECONDS) * eased((def.life - zone.time) / SINKING);
        const float height = std::max(up, 0.02f);
        const Vec3 size{def.radius / AUTHORED_HALF_WIDTH, height, 1.4f};
        const ProjectileProp wall = classOfAbility(zone.ability) == ClassId::Bollwerk ? ProjectileProp::BrassWall : ProjectileProp::IceWall;
        return draw(wall, Mat4::translate(zone.pos) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, zone.yaw)) * Mat4::scale(size), distance, out);
    }
    if (zone.kind == ZoneKind::Coil) return draw(ProjectileProp::TeslaCoil, propTransform({ProjectileProp::TeslaCoil, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    if (zone.kind == ZoneKind::Medic) {
        constexpr float MEDIC_SCALE = 1.35f, MEDIC_HEIGHT = 1.9f, MEDIC_BOB = 0.08f;
        const Vec3 hovers{0, MEDIC_HEIGHT * eased(zone.time / DRONE_RISE_SECONDS) + MEDIC_BOB * std::sin(zone.time * 3.1f), 0};
        return draw(ProjectileProp::MedicDrone, propTransform({ProjectileProp::MedicDrone, grown * MEDIC_SCALE}, zone.pos + hovers, zone.yaw, 0, 0), distance, out);
    }
    if (zone.kind != ZoneKind::Drone && zone.kind != ZoneKind::Scout) return;
    constexpr float SCOUT_SCALE = 0.6f;
    const float size = zone.kind == ZoneKind::Scout ? grown * SCOUT_SCALE : grown;
    if (zone.kind == ZoneKind::Drone) draw(ProjectileProp::DroneNest, propTransform({ProjectileProp::DroneNest, grown}, zone.pos, zone.yaw, 0, 0), distance, out);
    const float height = 0.25f + (DRONE_HEIGHT - 0.25f) * eased(zone.time / DRONE_RISE_SECONDS) + DRONE_BOB * std::sin(zone.time * 4.0f);
    draw(ProjectileProp::ClockworkDrone, propTransform({ProjectileProp::ClockworkDrone, size}, zone.pos + Vec3{0, height, 0}, zone.yaw + 0.25f * std::sin(zone.time * 1.3f), 0, 0), distance, out);
}

}  // namespace game

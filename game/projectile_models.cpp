#include "game/projectile_models.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/model_asset.hpp"

namespace game {

namespace {

constexpr float NEAR_LOD_METRES = 22.0f, MID_LOD_METRES = 60.0f, DRAW_METRES = 140.0f;
constexpr float LOB_RELEASE_HEIGHT = 1.35f, MIST_FLIGHT_SECONDS = 0.5f, RESTING_RADIUS = 0.07f;
constexpr float CREASE_DEGREES = 40.0f;

const Actor* findActor(const WorldSim& sim, int id) {
    for (const Actor& a : sim.actors())
        if (a.id == id) return &a;
    return nullptr;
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
        const Actor* owner = findActor(sim, pr.owner);
        const ClassId cls = owner && owner->faction == Faction::Player && owner->slot >= 0 ? owner->cls : ClassId::Klinge;
        const PropSpec spec = shotProp(cls, pr.skill);
        const float distance = length(pr.pos - camera);
        if (spec.prop == ProjectileProp::None || distance > DRAW_METRES) continue;
        const float yaw = std::atan2(pr.dir.x, pr.dir.y);
        draw(spec.prop, propTransform(spec, pr.pos, yaw, 0.0f, -spec.spin * pr.left), distance, out);
    }
    for (const Telegraph& t : sim.telegraphs()) {
        if (t.from != Faction::Player) continue;
        const Actor* owner = findActor(sim, t.owner);
        if (!owner || owner->slot < 0) continue;
        const bool ticking = t.tick > 0.0f;
        const PropSpec spec = lobProp(owner->cls, t.skill, ticking);
        if (spec.prop == ProjectileProp::None) continue;
        const Vec3 to{t.center.x, sim.ground().height(t.center.x, t.center.y) + RESTING_RADIUS * spec.scale, t.center.y};
        const Vec3 from = owner->anim.pos + Vec3{0, LOB_RELEASE_HEIGHT * owner->anim.scale, 0};
        const float flight = ticking ? std::min(1.0f, t.time / MIST_FLIGHT_SECONDS) : t.progress();
        const float yaw = std::atan2(to.x - from.x, to.z - from.z);
        Vec3 at = to;
        float pitch = 0.0f, angle = 0.0f;
        if (flight < 1.0f) {
            lobArc(from, to, flight, at, pitch);
            angle = spec.spin * t.time;
        }
        const float distance = length(at - camera);
        if (distance > DRAW_METRES) continue;
        draw(spec.prop, propTransform(spec, at, yaw, pitch, angle), distance, out);
    }
}

}  // namespace game

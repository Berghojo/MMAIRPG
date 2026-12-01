#include "game/content/projectile_props.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {

constexpr float LOB_PEAK_PER_METRE = 0.2f, LOB_PEAK_MAX = 3.5f;
constexpr float CLEAVER_TUMBLE = 0.9f, VIAL_TUMBLE = 0.4f, CANISTER_TUMBLE = 5.0f, GRENADE_TUMBLE = 6.0f;
constexpr float ANCHOR_ROLL = 0.0f, BOLT_ROLL = 0.3f;
constexpr float SLUG_SCALE = 1.0f, HEAVY_SLUG_SCALE = 1.25f, PELLET_SCALE = 0.45f;

mm::Vec3 colour(float r, float g, float b) { return mm::srgb(r, g, b); }

SlotMaterial slot(mm::Vec3 albedo, float rough, float metal, float emissive, int type) {
    SlotMaterial m;
    m.albedo = albedo, m.rough = rough, m.metal = metal, m.emissive = emissive, m.type = type;
    return m;
}

}  // namespace

const char* propAssetPath(ProjectileProp p) {
    switch (p) {
        case ProjectileProp::Anchor: return "props/harpoon_anchor.mmm";
        case ProjectileProp::SteamBolt: return "props/steam_bolt.mmm";
        case ProjectileProp::HealVial: return "props/heal_vial.mmm";
        case ProjectileProp::AcidVial: return "props/acid_vial.mmm";
        case ProjectileProp::MistCanister: return "props/mist_canister.mmm";
        case ProjectileProp::ValveCanister: return "props/valve_canister.mmm";
        case ProjectileProp::ThrownCleaver: return "props/thrown_cleaver.mmm";
        case ProjectileProp::Grenade: return "props/pressure_grenade.mmm";
        case ProjectileProp::Slug: return "props/rifle_slug.mmm";
        default: return nullptr;
    }
}

PropSpec shotProp(ClassId cls, int skill) {
    PropSpec s{ProjectileProp::Slug, SLUG_SCALE, 0.0f, {0, 0, 1}};
    switch (cls) {
        case ClassId::Bollwerk:
            if (skill == 1) s = {ProjectileProp::Anchor, 1.0f, ANCHOR_ROLL, {0, 0, 1}};
            else if (skill == 2) s = {ProjectileProp::SteamBolt, 1.0f, BOLT_ROLL, {0, 0, 1}};
            break;
        case ClassId::Feldscher:
            if (skill == 0) s = {ProjectileProp::HealVial, 1.0f, VIAL_TUMBLE, {1, 0, 0}};
            else if (skill == 2) s = {ProjectileProp::AcidVial, 1.0f, VIAL_TUMBLE, {1, 0, 0}};
            break;
        case ClassId::Klinge:
            if (skill == 2) s = {ProjectileProp::ThrownCleaver, 1.0f, CLEAVER_TUMBLE, {1, 0, 0}};
            break;
        case ClassId::Schuetze:
            if (skill == 1) s.scale = PELLET_SCALE;
            else if (skill == 0 || skill == 4) s.scale = HEAVY_SLUG_SCALE;
            break;
        default: break;
    }
    return s;
}

PropSpec lobProp(ClassId cls, int skill, bool ticking) {
    if (cls == ClassId::Feldscher && (ticking || skill == 1)) return {ProjectileProp::MistCanister, 1.0f, CANISTER_TUMBLE, {1, 0, 0}};
    if (cls == ClassId::Feldscher && skill == 4) return {ProjectileProp::ValveCanister, 1.0f, CANISTER_TUMBLE, {1, 0, 0}};
    if (cls == ClassId::Schuetze && skill == 2) return {ProjectileProp::Grenade, 1.0f, GRENADE_TUMBLE, {1, 0, 0}};
    return {};
}

std::array<SlotMaterial, SLOT_COUNT> propPalette(ProjectileProp p) {
    std::array<SlotMaterial, SLOT_COUNT> m{};
    m[METAL] = slot(colour(0.17f, 0.17f, 0.18f), 0.4f, 1, 0, 2);
    m[TRIM] = slot(colour(0.76f, 0.56f, 0.24f), 0.26f, 1, 0, 2);
    m[LEATHER] = slot(colour(0.26f, 0.12f, 0.06f), 0.6f, 0, 0, 0);
    m[GLOW] = slot(colour(1.0f, 0.55f, 0.15f), 0.3f, 0, 3.5f, 0);
    switch (p) {
        case ProjectileProp::SteamBolt: m[GLOW] = slot(colour(0.7f, 0.9f, 1.0f), 0.3f, 0, 3.0f, 0); break;
        case ProjectileProp::HealVial: m[GLOW] = slot(colour(0.2f, 0.95f, 0.4f), 0.15f, 0, 3.0f, 0); break;
        case ProjectileProp::AcidVial: m[GLOW] = slot(colour(0.72f, 0.95f, 0.12f), 0.15f, 0, 3.2f, 0); break;
        case ProjectileProp::MistCanister:
            m[GLOW] = slot(colour(0.5f, 0.95f, 0.85f), 0.2f, 0, 2.8f, 0);
            m[METAL] = slot(colour(0.1f, 0.22f, 0.2f), 0.4f, 1, 0, 2);
            break;
        case ProjectileProp::ValveCanister:
            m[GLOW] = slot(colour(1.0f, 0.82f, 0.25f), 0.3f, 0, 2.6f, 0);
            m[METAL] = slot(colour(0.42f, 0.09f, 0.07f), 0.4f, 1, 0, 2);
            break;
        case ProjectileProp::ThrownCleaver: m[METAL] = slot(colour(0.5f, 0.5f, 0.52f), 0.3f, 1, 0, 2); break;
        case ProjectileProp::Grenade: m[GLOW] = slot(colour(1.0f, 0.45f, 0.1f), 0.3f, 0, 3.0f, 0); break;
        case ProjectileProp::Slug: m[GLOW] = slot(colour(1.0f, 0.72f, 0.3f), 0.3f, 0, 4.0f, 0); break;
        default: break;
    }
    return m;
}

mm::Mat4 propTransform(const PropSpec& spec, mm::Vec3 pos, float yaw, float pitch, float angle) {
    using namespace mm;
    const Quat heading = Quat::axisAngle({0, 1, 0}, yaw) * Quat::axisAngle({1, 0, 0}, -pitch);
    const Quat roll = Quat::axisAngle(normalize(spec.spinAxis), angle);
    return Mat4::translate(pos) * Mat4::rotate(heading) * Mat4::rotate(roll) * Mat4::scale({spec.scale, spec.scale, spec.scale});
}

void lobArc(mm::Vec3 from, mm::Vec3 to, float t, mm::Vec3& pos, float& pitch) {
    using namespace mm;
    t = std::clamp(t, 0.0f, 1.0f);
    const Vec3 flat{to.x - from.x, 0.0f, to.z - from.z};
    const float peak = std::min(LOB_PEAK_MAX, length(flat) * LOB_PEAK_PER_METRE);
    pos = {from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t + 4.0f * peak * t * (1.0f - t), from.z + (to.z - from.z) * t};
    const float run = std::max(length(flat), 0.01f);
    pitch = std::atan2((to.y - from.y) + 4.0f * peak * (1.0f - 2.0f * t), run);
}

}  // namespace game

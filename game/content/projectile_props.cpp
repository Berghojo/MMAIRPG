#include "game/content/projectile_props.hpp"

#include <cmath>

namespace game {

namespace {

mm::Vec3 colour(float r, float g, float b) { return mm::srgb(r, g, b); }

SlotMaterial slot(mm::Vec3 albedo, float rough, float metal, float emissive, int type) {
    SlotMaterial m;
    m.albedo = albedo, m.rough = rough, m.metal = metal, m.emissive = emissive, m.type = type;
    return m;
}

}  // namespace

const char* propAssetPath(ProjectileProp p) {
    switch (p) {
        case ProjectileProp::Slug: return "props/rifle_slug.mmm";
        case ProjectileProp::ClockworkDrone: return "props/clockwork_drone.mmm";
        case ProjectileProp::DroneNest: return "props/drone_nest.mmm";
        case ProjectileProp::HealingBeacon: return "props/healing_beacon.mmm";
        case ProjectileProp::IceWall: return "props/ice_wall.mmm";
        case ProjectileProp::IceFloor: return "props/ice_floor.mmm";
        case ProjectileProp::Mine: return "props/pressure_grenade.mmm";
        case ProjectileProp::Bomb: return "props/steam_bolt.mmm";
        case ProjectileProp::Hook: return "props/harpoon_anchor.mmm";
        case ProjectileProp::Winch: return "props/rope_winch.mmm";
        case ProjectileProp::TeslaCoil: return "props/tesla_coil.mmm";
        case ProjectileProp::MedicDrone: return "props/medic_drone.mmm";
        case ProjectileProp::BrassWall: return "props/brass_wall.mmm";
        default: return nullptr;
    }
}

PropSpec shotProp(int skill) { return skill < 0 ? PropSpec{ProjectileProp::Slug} : PropSpec{}; }

std::array<SlotMaterial, SLOT_COUNT> propPalette(ProjectileProp p) {
    std::array<SlotMaterial, SLOT_COUNT> m{};
    m[METAL] = slot(colour(0.17f, 0.17f, 0.18f), 0.4f, 1, 0, 2);
    m[TRIM] = slot(colour(0.76f, 0.56f, 0.24f), 0.26f, 1, 0, 2);
    m[LEATHER] = slot(colour(0.26f, 0.12f, 0.06f), 0.6f, 0, 0, 0);
    m[GLOW] = slot(colour(1.0f, 0.55f, 0.15f), 0.3f, 0, 3.5f, 0);
    switch (p) {
        case ProjectileProp::Slug: m[GLOW] = slot(colour(1.0f, 0.72f, 0.3f), 0.3f, 0, 4.0f, 0); break;
        case ProjectileProp::ClockworkDrone:
        case ProjectileProp::Winch:
            m[METAL] = slot(colour(0.44f, 0.43f, 0.43f), 0.42f, 1, 0, 2);
            m[GLOW] = slot(colour(0.25f, 0.7f, 1.0f), 0.2f, 0, 4.5f, 0);
            break;
        case ProjectileProp::Bomb: m[GLOW] = slot(colour(0.4f, 0.06f, 0.035f), 0.42f, 0, 0, 0); break;
        case ProjectileProp::DroneNest: m[GLOW] = slot(colour(0.25f, 0.7f, 1.0f), 0.2f, 0, 4.5f, 0); break;
        case ProjectileProp::HealingBeacon: m[GLOW] = slot(colour(0.25f, 1.0f, 0.62f), 0.2f, 0, 4.5f, 0); break;
        case ProjectileProp::TeslaCoil:
            m[GLOW] = slot(colour(0.4f, 0.92f, 1.0f), 0.2f, 0, 6.0f, 0);
            m[LEATHER] = slot(colour(0.5f, 0.25f, 0.13f), 0.35f, 1, 0, 2);
            break;
        case ProjectileProp::MedicDrone:
            m[GLOW] = slot(colour(0.35f, 1.0f, 0.75f), 0.2f, 0, 4.5f, 0);
            m[TRIM] = slot(colour(0.86f, 0.82f, 0.72f), 0.35f, 0, 0, 0);
            break;
        case ProjectileProp::BrassWall: m[GLOW] = slot(colour(1.0f, 0.86f, 0.5f), 0.2f, 0, 5.0f, 0); break;
        case ProjectileProp::IceWall:
        case ProjectileProp::IceFloor:
            m[GLOW] = slot(colour(0.5f, 0.78f, 0.98f), 0.12f, 0, 0.32f, 0);
            m[TRIM] = slot(colour(0.78f, 0.9f, 1.0f), 0.2f, 0, 0.18f, 0);
            break;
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

}  // namespace game

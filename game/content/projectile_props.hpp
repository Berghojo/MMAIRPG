#pragma once
// Hand-made models of the skill projectiles and thrown props (tools/blender/props/*.py ->
// assets/models/props/*.mmm). Each flies along its local +Z with the centre of mass at the origin.
// Pure functions (no GPU): which prop a class skill fires, how it spins, where it sits.
#include <array>

#include "engine/core/vecmath.hpp"
#include "game/content/appearance.hpp"
#include "game/content/model_asset.hpp"
#include "game/sim/classes.hpp"

namespace game {

enum class ProjectileProp : uint8_t {
    None,
    Slug,
    ClockworkDrone,
    DroneNest,
    HealingBeacon,
    IceWall,
    IceFloor,
    Mine,
    Bomb,
    Hook,
    Winch,
    TeslaCoil,
    MedicDrone,
    BrassWall,
    Count
};

struct PropSpec {
    ProjectileProp prop = ProjectileProp::None;
    float scale = 1.0f;
    /** Radians turned per metre flown. */
    float spin = 0.0f;
    mm::Vec3 spinAxis{0, 0, 1};
};

/** Asset path below modelAssetDir(), e.g. "props/rifle_slug.mmm"; nullptr for None. */
const char* propAssetPath(ProjectileProp p);
/** The prop of a projectile: basic rifle shots fly as slugs (skill -1), abilities fire pure Aether. */
PropSpec shotProp(int skill);
/** Slot colours of a prop (only METAL, TRIM, LEATHER and GLOW are used). */
std::array<SlotMaterial, SLOT_COUNT> propPalette(ProjectileProp p);
/** Placement: local +Z along `yaw` (about +Y) and `pitch` (positive: up), spun by `angle` about `spec.spinAxis`. */
mm::Mat4 propTransform(const PropSpec& spec, mm::Vec3 pos, float yaw, float pitch, float angle);
}  // namespace game

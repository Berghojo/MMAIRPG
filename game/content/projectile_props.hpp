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
    Anchor,
    SteamBolt,
    HealVial,
    AcidVial,
    MistCanister,
    ValveCanister,
    ThrownCleaver,
    Grenade,
    Slug,
    Count
};

struct PropSpec {
    ProjectileProp prop = ProjectileProp::None;
    float scale = 1.0f;
    /** Radians turned per metre flown (shots) or per second (lobs). */
    float spin = 0.0f;
    mm::Vec3 spinAxis{0, 0, 1};
};

/** Asset path below modelAssetDir(), e.g. "props/harpoon_anchor.mmm"; nullptr for None. */
const char* propAssetPath(ProjectileProp p);
/** The prop of a projectile a party member's class skill `skill` fired (-1: a basic-attack shot). */
PropSpec shotProp(ClassId cls, int skill);
/** The prop thrown by a Lob skill; `ticking` is a lasting area (the heal mist), whose canister then rests on the ground. */
PropSpec lobProp(ClassId cls, int skill, bool ticking);
/** Slot colours of a prop (only METAL, TRIM, LEATHER and GLOW are used). */
std::array<SlotMaterial, SLOT_COUNT> propPalette(ProjectileProp p);
/** Placement: local +Z along `yaw` (about +Y) and `pitch` (positive: up), spun by `angle` about `spec.spinAxis`. */
mm::Mat4 propTransform(const PropSpec& spec, mm::Vec3 pos, float yaw, float pitch, float angle);
/** A lob arc from `from` to `to` at progress 0..1: position and pitch of its velocity. */
void lobArc(mm::Vec3 from, mm::Vec3 to, float t, mm::Vec3& pos, float& pitch);

}  // namespace game

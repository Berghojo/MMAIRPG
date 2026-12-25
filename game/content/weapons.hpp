#pragma once
// Weapons and shields: hand-made Blender assets (tools/blender/weapons/*.py -> assets/models/weapons/*.mmm), with the
// older code-built hard-surface models (engine/render/hardsurface.hpp) as placeholders for items without an asset.
//
// Each model is one mesh per material slot, in the frame it is held in:
//   weapons: the hand frame, grip along +Z through (0, -0.06, z), blade / head towards +Z, edge towards -Y;
//   shields: the left forearm frame, board facing +X (side sx = +1; -1 mirrors).
// Pure functions (no GPU), so tests can check them and the sculptor only attaches the result.
// The weapons are oversized on purpose (a blade or head far bigger than the grip in the hand: weighty steam
// machinery) and carry steam-driven moving parts and vents; the grip itself keeps the size of a hand.
#include <array>
#include <vector>

#include "engine/render/hardsurface.hpp"
#include "game/content/appearance.hpp"

namespace game {

/** How the wielder's steam drive (game/sim/character.hpp weaponSteam) moves a weapon part. */
enum class SteamMotion : uint8_t { None, Piston, Spin, Needle };
/** A separately drawn part of a weapon: rest geometry in the weapon frame, moved by the client every frame. */
struct MovingPart {
    int slot = 0;
    mm::hs::Soup soup;
    SteamMotion motion = SteamMotion::None;
    mm::Vec3 pivot, axis{0, 0, 1};  // weapon frame
    float amount = 0;               // piston: stroke (m); spin: whole turns per swing; needle: sweep (rad) at full pressure
    /** Hand-made assets: the authored LODs past LOD 0, nearest first (empty: simplified from LOD 0 to the budget). */
    std::vector<mm::hs::Soup> fartherLods;
};
/** Where the weapon blows off steam (weapon frame): wisps while the pressure builds, a burst at the impact. */
struct VentSpec {
    mm::Vec3 pos, dir{0, 1, 0};
    float size = 0.1f;  // puff size (m)
};

struct ModelParts {
    std::array<mm::hs::Soup, SLOT_COUNT> slot;
    std::array<std::vector<mm::hs::Soup>, SLOT_COUNT> fartherLods;
    std::vector<MovingPart> moving;
    std::vector<VentSpec> vents;
    mm::hs::Soup& operator[](int s) { return slot[size_t(s)]; }
    const mm::hs::Soup& operator[](int s) const { return slot[size_t(s)]; }
    size_t triangles() const;
};

/** Ornament of a relic in the frame of the chest (`relics/<name>.mmm`); empty if there is none. */
ModelParts modelRelicOrnament(const std::string& name);
/** The hand-modelled asset (assets/models/weapons/<name>.mmm) when it exists, else the code-built placeholder. */
ModelParts modelWeapon(Weapon w);
ModelParts modelOffhand(Offhand o, float sx = 1.0f);
/** The same weapons in the shape of a class set (assets/models/weapons/<set>_<name>.mmm); without one the plain model. */
ModelParts modelWeapon(Weapon w, const char* set);
ModelParts modelOffhand(Offhand o, const char* set);
/** Asset file name (without .mmm) of a weapon or off-hand item; nullptr for none. */
const char* weaponAssetName(Weapon w);
const char* offhandAssetName(Offhand o);
/** True when the item is drawn from a hand-modelled asset rather than the code-built placeholder. */
bool weaponFromAsset(Weapon w);
bool offhandFromAsset(Offhand o);

}  // namespace game

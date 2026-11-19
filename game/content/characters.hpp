#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace mm {
class JobSystem;
}

namespace game {

/** The fixed characters of the game world (party companions, enemies); the player designs their own. */
/** Undercity trash looks are appended (Rustbot, Ganger) so the showcase indices of the others stay stable.
 * Default is the naked default figure (showcase only; `--look` replaces it with another appearance). */
/** Party archetypes come first, in party-look order (game/sim/party.hpp classLook): Hero..Striker are the classes'
 * first looks, Gunslinger..Reaver the other sex of each class. */
enum class Archetype { Hero, Vanguard, Mender, Striker, Gunslinger, Shieldmaiden, Surgeon, Reaver, Scrapper, Brute, Boss, Rustbot, Ganger, Default, Count };
const char* archetypeName(Archetype a);
/** The look of an archetype (Hero: the default player character). */
Appearance archetypeAppearance(Archetype a);

/** Where a stowed weapon sits; the draw/stow animation reaches there (CharacterState::stowReach). */
enum class StowReach : uint8_t { None, Hip, Back, LowBack };

/** Weapon, whisker, tail segment etc. attached rigidly to one bone. */
struct RigidPart {
    int bone;
    mm::MeshData mesh;
    mm::Mat4 local;
    int slot;
    // weapons: transform while stowed (holster socket on stowBone); in the hand / on the arm otherwise
    int stowBone = -1;
    mm::Mat4 stowLocal;
    StowReach reach = StowReach::None;
    // steam-driven weapon part (weapons.hpp MovingPart): moved about pivot/axis (mesh frame) by the wielder's
    // SteamDrive; motion 0 = still (weapons.hpp SteamMotion)
    uint8_t motion = 0;
    uint8_t hand = 0;  // weapons: 1 main hand, 2 off hand (whose SteamDrive moves it); 0 not a weapon
    mm::Vec3 pivot, axis{0, 0, 1};
    float amount = 0;
};
/** Steam vent of a weapon, in the mesh frame of rigid part `part` (follows it in the hand and the holster). */
struct WeaponVent {
    int part = 0;
    mm::Vec3 pos, dir{0, 1, 0};
    float size = 0.1f;
};

/** Skinned slot meshes (bind-pose positions in metres, character root at the origin, +Z forward). */
struct CharacterLod {
    std::array<mm::MeshData, SLOT_COUNT> slots;
    size_t triangles() const;
};

struct CharacterModel {
    static constexpr int LODS = 3;
    std::array<CharacterLod, LODS> lods;
    std::vector<RigidPart> rigid;
    std::vector<WeaponVent> vents;
    int lodCount = LODS;  // previews build only LOD 0
    /** humanoidRig() hierarchy; MakeHuman bodies refit its offsets to their own proportions. */
    mm::Skeleton skel;
    std::vector<mm::Mat4> inverseBind;  // skinning matrix = animated world * inverseBind
};

struct BuildOptions {
    int lods = CharacterModel::LODS;
    /** Layers are meshed in parallel when given (the result is identical either way). */
    mm::JobSystem* jobs = nullptr;
};

/**
 * Sculpts a character from signed distance shapes (species anatomy shaped by the sliders, face, hair,
 * layered outfit, prosthetics), polygonises every layer with surface nets, bakes ambient occlusion
 * from the combined field and computes skin weights from the distance to the anatomy's bone-tagged
 * shapes (mechanical parts follow their bone rigidly). Deterministic in the Appearance.
 * Surfaces are simplified with quadric error metrics (LOD 0 ~0.5 mm, LOD 1 ~2.5 mm, LOD 2 ~8 mm) and
 * triangles buried inside outer layers are dropped.
 */
CharacterModel buildCharacter(const Appearance& a, const BuildOptions& opts = {});
inline CharacterModel buildCharacter(Archetype a, const BuildOptions& opts = {}) { return buildCharacter(archetypeAppearance(a), opts); }

/** Local rotations of the bind pose (A-pose: arms 24 degrees out, legs slightly apart). */
mm::Pose characterBindRotations();
/** World matrices of humanoidRig() in the bind pose the meshes were sculpted in (A-pose). */
const std::vector<mm::Mat4>& characterBindPose();
/** Inverses of characterBindPose(): skinning matrix = animated world * inverse bind. */
const std::vector<mm::Mat4>& characterInverseBind();

}  // namespace game

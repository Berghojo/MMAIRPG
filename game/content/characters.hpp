#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"
#include "game/content/face_rig.hpp"

namespace mm {
class JobSystem;
}

namespace game {

/** The fixed characters of the game world (party companions, enemies); the player designs their own. */
/** Undercity trash looks are appended (Rustbot, Ganger) so the showcase indices of the others stay stable.
 * Default is the naked default figure (showcase only; `--look` replaces it with another appearance). */
/** Party archetypes come first, in party-look order (game/sim/party.hpp classLook): Hero..Striker are the classes'
 * first looks, Gunslinger..Reaver the other sex of each class. */
enum class Archetype { Hero, Vanguard, Mender, Striker, Gunslinger, Shieldmaiden, Surgeon, Reaver, Wanderer, Duellist, Scrapper, Brute, Boss, Rustbot, Ganger, Default, Count };
const char* archetypeName(Archetype a);
/** The look of an archetype (Hero: the default player character). */
Appearance archetypeAppearance(Archetype a);

/** Where a stowed weapon sits; the draw/stow animation reaches there (CharacterState::stowReach). */
enum class StowReach : uint8_t { None, Hip, Back, LowBack };

/** Levels of detail of a character: LOD 0 up close, LOD 1 at mid range, LOD 2 the far proxy. */
constexpr int CHARACTER_LODS = 3;

/** Weapon, whisker, tail segment etc. attached rigidly to one bone. */
struct RigidPart {
    int bone;
    std::array<mm::MeshData, CHARACTER_LODS> lods;  // an empty LOD: the part is left out at that detail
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
    static constexpr int LODS = CHARACTER_LODS;
    std::array<CharacterLod, LODS> lods;
    std::vector<RigidPart> rigid;
    std::vector<WeaponVent> vents;
    int lodCount = LODS;  // previews build only LOD 0
    /** humanoidRig() hierarchy; MakeHuman bodies refit its offsets to their own proportions. */
    mm::Skeleton skel;
    std::vector<mm::Mat4> inverseBind;  // skinning matrix = animated world * inverseBind
    FaceRig face;
};

/**
 * How characters trade detail for screen size. Each LOD has a triangle budget (body, clothes, armour and the weapons it
 * holds together; weaponShare[lod] of it goes to the weapons). The LOD is chosen by the character's projected height in
 * pixels: below pixels[k] LOD k gives way to LOD k + 1, with a hysteresis band against flicker at the boundary.
 */
struct CharacterLodPolicy {
    std::array<uint32_t, CHARACTER_LODS> triangles{120000, 48000, 5400};
    std::array<float, CHARACTER_LODS> weaponShare{0.25f, 0.25f, 0.45f};
    std::array<float, CHARACTER_LODS - 1> pixels{130, 40};
    float hysteresis = 0.15f;
    uint32_t bodyTriangles(int lod) const { return uint32_t(float(triangles[size_t(lod)]) * (1.0f - weaponShare[size_t(lod)])); }
    uint32_t weaponTriangles(int lod) const { return triangles[size_t(lod)] - bodyTriangles(lod); }
};
/** LOD of a character `projectedPixels` tall on screen that showed `previous` last frame (-1: none yet). Leaving a LOD
 * takes a step `hysteresis` past its boundary, so a character at the boundary keeps its mesh. */
int characterLod(float projectedPixels, int previous, const CharacterLodPolicy& policy);
/** Height in pixels of an object `height` metres tall at `distance` from a camera with vertical field of view `fovY`
 * (radians) rendering `viewportHeight` pixels. */
float projectedPixels(float height, float distance, float fovY, float viewportHeight);
/** Parses "a,b" into policy.pixels and "a,b,c" into policy.triangles; false (policy unchanged) on bad input. */
bool parseLodPixels(const std::string& s, CharacterLodPolicy& policy);
bool parseLodTriangles(const std::string& s, CharacterLodPolicy& policy);

struct BuildOptions {
    int lods = CharacterModel::LODS;
    /** Layers are meshed in parallel when given (the result is identical either way). */
    mm::JobSystem* jobs = nullptr;
    CharacterLodPolicy policy;
    /** Class heroes wear the glTF outfit from assets/models/characters instead of their sculpted armour. Off by default: the
     * sculpted armour matches the concept sheets more closely (docs/concept/PIPELINE.md). */
    bool authoredOutfits = false;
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
/** The bind pose with the upper arms raised to upperArmAngle (radians from the body), as on turnaround sheets. */
constexpr float BIND_LEG_ANGLE = 0.05f;
struct TurnaroundDetail {
    float armForward = 0;
    float elbow = 0;
    float lean = 0;
    float shrug = 0;
};
mm::Pose characterTurnaroundPose(float upperArmAngle, float legAngle = BIND_LEG_ANGLE, const TurnaroundDetail& detail = {});
/** Inverses of characterBindPose(): skinning matrix = animated world * inverse bind. */
const std::vector<mm::Mat4>& characterInverseBind();

}  // namespace game

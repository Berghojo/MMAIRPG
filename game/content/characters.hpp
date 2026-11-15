#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "engine/render/mesh.hpp"

namespace game {

/** Material slots of a character; each slot is one skinned mesh with one material. */
enum CharSlot { SKIN = 0, CLOTH, LEATHER, METAL, EYES, TRIM, HAIR, SLOT_COUNT };

/** Every distinct character model in the game (body, outfit, weapon). */
enum class Archetype { Hero, Vanguard, Mender, Striker, Draugr, Brute, Boss, Count };
const char* archetypeName(Archetype a);

/** Weapon, shield etc. attached rigidly to one bone. */
struct RigidPart {
    int bone;
    mm::MeshData mesh;
    mm::Mat4 local;
    int slot;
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
};

/**
 * Sculpts a character from signed distance shapes (anatomy, face, hair, layered outfit), polygonises
 * every layer with surface nets, bakes ambient occlusion from the combined field and computes
 * skin weights from the distance to the anatomy's bone-tagged shapes. Deterministic.
 * Surfaces are simplified with quadric error metrics (LOD 0 ~0.5 mm, LOD 1 ~2.5 mm, LOD 2 ~8 mm) and
 * triangles buried inside outer layers are dropped.
 */
CharacterModel buildCharacter(Archetype a);

/** World matrices of humanoidRig() in the bind pose the meshes were sculpted in (A-pose). */
const std::vector<mm::Mat4>& characterBindPose();
/** Inverses of characterBindPose(): skinning matrix = animated world * inverse bind. */
const std::vector<mm::Mat4>& characterInverseBind();

}  // namespace game

#pragma once
#include "game/content/headgear_fit.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "game/content/characters.hpp"
#include "game/content/face_rig.hpp"

namespace game {

namespace sculpt {
class Sculptor;
}

enum class CarvedPurpose : uint32_t { Fixed, Face, Beard, Eye, Tail, UpperLid, LowerLid, Mouth, Count };

constexpr uint8_t BEARD_PIECE_TAG = 1;

struct CarvedVertex {
    mm::Vec3 pos;
    mm::Vec3 normal;
    mm::Vec2 uv;
    float edge = 0;
    /** Share of the jaw's turn this vertex follows; in a body part (carved_body.hpp) the bone's number / 255. */
    float jaw = 0;
};

struct CarvedMesh {
    std::vector<CarvedVertex> vertices;
    std::vector<uint32_t> indices;
};

struct CarvedPart {
    int slot = 0;
    CarvedPurpose purpose = CarvedPurpose::Fixed;
    std::array<CarvedMesh, CHARACTER_LODS> lods;
};

/** What the living face moves around, in millimetres from the nose tip (left side); angles as in EyeOpening. */
struct CarvedFace {
    bool present = false;
    mm::Vec3 eye;
    float eyeRadius = 0, acrossMiddle = 0, halfWidth = 0, top = 0, bottom = 0;
    mm::Vec3 jawHinge, mouth;
    float mouthHalfWidth = 0;
    mm::Vec3 brow;
    /** How far the chin's underside lies below the nose tip. */
    float chin = 0;
};

/** A head or hairstyle carved in tools/blender/heads, positions in millimetres from the nose tip. */
struct CarvedAsset {
    CarvedFace face;
    std::vector<CarvedPart> parts;
};

std::optional<CarvedAsset> parseCarvedAsset(std::vector<uint8_t> bytes);
/** assets/models/<folder>/<name>.mmh, loaded once per process; null when missing or broken. */
const CarvedAsset* cachedCarvedAsset(const std::string& name, const std::string& folder = "heads");

std::string carvedHeadName(const Appearance& look);
/** Asset names of the hairstyle and beard of `look`; empty for none. */
std::string carvedHairName(const Appearance& look);
std::string carvedBeardName(const Appearance& look);
/** True when the look's species and sex have a carved head: the sculpted head, face, hair and beard are left out then. */
bool hasCarvedHead(const Appearance& look);

/** Drops the triangles of the human body's own head above the seam; a sculpted body only gives up the texture space
 * that marks the painted head. */
void cutOwnHead(const sculpt::Sculptor& S, mm::MeshData& skin);
void appendCarvedHead(const sculpt::Sculptor& S, CharacterModel& model, int firstLod, int lastLod, const HeadCover& worn = {});
/** The bare skull of the carved head, seen from its middle. */
DirectionalDepth carvedSkull(const sculpt::Sculptor& S);
/** Hats, hoods and masks follow the depth of the carved head (as far as they hang on the head bone; without skin entirely). */
void deepenHeadgear(const sculpt::Sculptor& S, mm::MeshData& gear);
FaceRig carvedFaceRig(const sculpt::Sculptor& S);

enum class CarvedRole { Head, Hair, Beard };
void appendCarvedAsset(const sculpt::Sculptor& S, const std::string& name, CarvedRole role, CharacterModel& model, int lod);

}  // namespace game

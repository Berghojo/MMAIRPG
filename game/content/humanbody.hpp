#pragma once
// Realistic human bodies from the MakeHuman base mesh and morph targets (CC0 assets, converted by
// tools/import_makehuman.py into assets/human/makehuman.mhb). The sliders of an Appearance drive the
// morph targets; the morphed body is then fitted to humanoidRig(): legs get the rig's lengths (foot IK),
// everything else keeps the body's own joint positions in a per-character skeleton.
#include <array>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

/**
 * Signed distance grid of a body's skin (negative inside, 6 mm cells), every cell labelled with the
 * nearest skin triangle. Clothes and hair wrap it per bone (outfits pick body regions), and garment
 * vertices take their skin weights from the nearest point of the skin.
 */
struct BodyField {
    mm::Vec3 lo;
    float cell = 0.006f;
    int nx = 0, ny = 0, nz = 0;
    std::vector<float> dist;
    std::vector<uint16_t> tri;  // nearest triangle, NONE beyond the band outside
    static constexpr uint16_t NONE = 0xffff;
    float band = 0.07f;
    // the skin (copied: shapes keep a pointer to the field)
    std::vector<mm::Vec3> pos, nrm;
    std::vector<uint32_t> idx;
    std::vector<mm::SkinInfluence> skin;
    std::vector<uint8_t> triBone;                // dominant bone of every triangle
    std::array<mm::Vec3, 32> boneLo{}, boneHi{};  // skin bounds per bone

    /** Distance to the skin of the bones in `boneMask`; the skin of other bones counts as `open` away. */
    float sample(mm::Vec3 p, uint32_t boneMask, float open) const;
    /** Skin weights (per bone, summing to 1) of the skin point nearest to `p`. */
    void weights(mm::Vec3 p, float* boneWeights, size_t bones) const;
    /** Bounds of the skin of the bones in `boneMask`. */
    void bounds(uint32_t boneMask, mm::Vec3& lo, mm::Vec3& hi) const;
    mm::Vec3 nearestSkinPoint(mm::Vec3 p) const;
};

struct HumanBody {
    /** humanoidRig() hierarchy with offsets fitted to this body; bind pose = characterBindRotations(). */
    mm::Skeleton skel;
    std::vector<mm::Mat4> bind;  // bone world matrices in the bind pose
    /** Bind-pose meshes (metres, root at the origin, +Z forward) with skin weights for `skel`. */
    mm::MeshData body, eyes, lashes;
    std::array<mm::Vec3, 2> eyeCentre{};  // [0] left (+X)
    float eyeRadius = 0.012f;
    BodyField field;
    /** Maps the sculptor's head-local layout (eyes at (+-0.032, 0.1, 0.078), mouth line at y 0.028 with the
     * lips at z 0.0985, crown at 0.208, back of the skull at z -0.12) onto this head, piecewise linear
     * around the eyes (see headPoint). */
    mm::Vec3 eyeMid;  // head-local midpoint of the eyes
    float sx = 1, syUp = 1, syLow = 1, szFront = 1, szBack = 1;
    mm::Vec3 headPoint(mm::Vec3 l) const {
        return {l.x * sx, eyeMid.y + (l.y - 0.1f) * (l.y >= 0.1f ? syUp : syLow), eyeMid.z + (l.z - 0.078f) * (l.z >= 0.078f ? szFront : szBack)};
    }
    float headScale() const { return (sx + syUp + szBack) / 3.0f; }
};

/** Folder of the converted MakeHuman assets (makehuman.mhb, skin.dds): $MM_ASSETS/human or the source tree's. */
std::string humanAssetDir();
/** False when the converted asset is missing or unreadable (the SDF body is used then). */
bool humanBodyAvailable();
/** Vertex count of HumanBody::body (the render vertices of the skin mesh); 0 without the asset. */
size_t humanBodyVertexCount();
enum UnderwearMark : uint8_t { UW_FEMININE_BRIEFS = 1, UW_FEMININE_TOP = 2, UW_MASCULINE_BRIEFS = 4 };
const std::vector<uint8_t>& humanUnderwearMarks();
enum BodyPart : uint8_t { PART_TORSO, PART_ARM_LEFT, PART_ARM_RIGHT, PART_HEAD, PART_LEG_LEFT, PART_LEG_RIGHT, PART_HAND_LEFT, PART_HAND_RIGHT, PART_COUNT };
std::array<float, PART_COUNT> bodyPartShares(const mm::SkinInfluence& skin);
struct ConceptFit {
    mm::Vec3 head;
    float shoulderInset = 0;
    float armLength = 1;
    float headScale = 1;
    float torsoLength = 1;
    std::vector<mm::Vec3> offsets;
};
/** The body shape per gender: the hand-modelled assets/models/bodies/human.mhc (tools/blender/bodies/human.py), else
 * the fitted assets/human/concept_fit.mhc; MM_HUMAN_BODY_SHAPE names another file ("none": the raw MakeHuman body). */
std::string humanBodyShapePath();
const std::array<ConceptFit, 2>& humanConceptFit();
/** Morphs and fits the MakeHuman body for a human Appearance. Requires humanBodyAvailable(). */
HumanBody buildHumanBody(const Appearance& a);

}  // namespace game

#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "engine/render/mesh.hpp"

namespace game {

enum FaceBone : uint8_t {
    FACE_UPPER_LID_L, FACE_UPPER_LID_R, FACE_LOWER_LID_L, FACE_LOWER_LID_R, FACE_EYE_L, FACE_EYE_R,
    FACE_JAW, FACE_MOUTH_CORNER_L, FACE_MOUTH_CORNER_R, FACE_BROW_L, FACE_BROW_R, FACE_BONES
};

/** Opening of one eye as seen from the middle of the eyeball: angles in radians, `across` grows towards +X. */
struct EyeOpening {
    mm::Vec3 centre;
    float radius = 0;
    float acrossMiddle = 0, halfWidth = 0;
    float top = 0, bottom = 0;
    float closingLine(float across) const;
    float edge(float across, bool upper) const;
};

/** Places of the moving parts of a human face in the bind pose. Palettes carry FACE_BONES matrices behind the skeleton. */
struct FaceRig {
    int32_t headBone = -1;
    std::array<EyeOpening, 2> eyes;
    mm::Vec3 jawHinge, mouth;
    float mouthHalfWidth = 0;
    std::array<mm::Vec3, 2> brows;
    bool active() const { return headBone >= 0; }
    size_t bones() const { return active() ? size_t(FACE_BONES) : 0; }
};

struct HumanBody;
FaceRig faceRigOf(const HumanBody& body, int headBone);

enum class FacePart { Skin, Eyes, Lashes, Beard };
/** Occlusion of vertices inside the mouth: DYNAMIC_FS paints them dark. */
constexpr uint8_t MOUTH_INTERIOR_AO = 0;
/** Hands the head's share of the skin weights near eyes, brows and mouth to the face bones (numbered from `firstFaceBone`). */
void bindFace(const FaceRig& rig, FacePart part, int firstFaceBone, mm::MeshData& mesh);
/** The same for one vertex of a carved face, whose share of the jaw is authored. */
void bindCarvedFace(const FaceRig& rig, int firstFaceBone, mm::Vec3 p, float jawShare, bool brows, mm::SkinInfluence& skin);

enum class FaceMood : uint8_t { Calm, Friendly, Fighting, Pain, Dead };

/** 0 = rest; blink, squint, jaw, smile, frown 0..1; browRaise -1..1; gaze in radians (yaw towards +X, pitch up). */
struct FacePose {
    float blink = 0, squint = 0, jaw = 0, smile = 0, frown = 0, browRaise = 0;
    float gazeYaw = 0, gazePitch = 0;
};

/** The face at `time`: blinks, glances and, while `speaking`, mouth movement. A pure function of its arguments. */
FacePose livingFace(float time, uint32_t seed, FaceMood mood, bool speaking);

/** Appends the FACE_BONES skinning matrices of a head whose own skinning matrix is `head` (nothing for faces without a rig). */
void appendFaceBones(const FaceRig& rig, const FacePose& pose, const mm::Mat4& head, std::vector<mm::Mat4>& palette);

}  // namespace game

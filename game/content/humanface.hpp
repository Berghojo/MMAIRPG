#pragma once
#include <vector>

#include "engine/core/math.hpp"
#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct FaceAnchors {
    mm::Vec3 eyeMid;
    float eyeHalfDistance = 0;
    float mouthY = 0;
};

struct FaceCorrective {
    float jawTaper = 0, browLevel = 0, upperLipHeight = 0, jowlSlim = 0;
    bool active() const { return jawTaper != 0 || browLevel != 0 || upperLipHeight != 0 || jowlSlim != 0; }
};

struct FaceBlend {
    float browSoftness = 0, eyeShadow = 0;
    bool active() const { return browSoftness > 0 || eyeShadow > 0; }
};

struct HumanBody;

FaceCorrective faceCorrectiveOf(const Appearance& look);
FaceBlend faceBlendOf(const Appearance& look);
void paintFaceBlend(const HumanBody& body, const FaceBlend& blend, mm::MeshData& skin);

void refineFace(std::vector<mm::Vec3>& positions, const std::vector<mm::SkinInfluence>& skin, int headBone, const FaceAnchors& anchors,
                const FaceCorrective& corrective);

}  // namespace game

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
    float jawTaper = 0, browLevel = 0, upperLipHeight = 0;
    bool active() const { return jawTaper != 0 || browLevel != 0 || upperLipHeight != 0; }
};

FaceCorrective faceCorrectiveOf(const Appearance& look);

void refineFace(std::vector<mm::Vec3>& positions, const std::vector<mm::SkinInfluence>& skin, int headBone, const FaceAnchors& anchors,
                const FaceCorrective& corrective);

}  // namespace game

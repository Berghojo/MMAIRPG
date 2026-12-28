#pragma once
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/titan_motion.hpp"

namespace game {

struct FigurePose {
    float time = 0;
    float windup = -1;
    float gait = 0;
    float pace = 0;
    float raised = 0;
};

float strikeSwing(float windup);
std::vector<mm::Mat4> poseFigure(const std::vector<FigurePiece>& figure, const mm::Mat4& root, const FigurePose& pose,
                                 const std::vector<PieceShift>& shifts = {});

}

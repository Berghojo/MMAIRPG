#pragma once
#include <string>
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

/** Whether a piece is `root` itself or is carried by it. */
bool hangsOn(const std::vector<FigurePiece>& figure, size_t piece, const std::string& root);

/** How far the free cloth of a piece trails behind it, in metres per metre of hanging cloth. */
class HemTrail {
public:
    void follow(mm::Vec3 at, float dt);
    mm::Vec3 drift() const { return drift_; }

private:
    mm::Vec3 at_, drift_, speed_;
    bool known_ = false;
};

}

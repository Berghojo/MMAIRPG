#include "game/content/titan_figure.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float LIFT_UNTIL = 0.72f, HELD_UNTIL = 0.88f, FOLLOW_THROUGH = -0.45f;
constexpr float RESTLESS = 0.04f, DANGLE_STANDING = 0.35f;

float smooth(float x) { return x * x * (3.0f - 2.0f * x); }

float turnOf(const FigurePiece& piece, const FigurePose& pose) {
    const float wave = std::sin(pose.time * piece.rate + piece.phase);
    switch (piece.motion) {
        case FigureMotion::Sway: return piece.amount * wave;
        case FigureMotion::Swing: return piece.amount * (pose.gait + RESTLESS * wave);
        case FigureMotion::Strike: return piece.amount * (strikeSwing(pose.windup) + RESTLESS * wave);
        case FigureMotion::Raise: return piece.amount * (pose.raised + RESTLESS * wave);
        case FigureMotion::Spin: return pose.time * piece.rate + piece.phase;
        case FigureMotion::Dangle: return piece.amount * wave * (DANGLE_STANDING + (1.0f - DANGLE_STANDING) * pose.pace);
        default: return 0;
    }
}

Mat4 motionOf(const FigurePiece& piece, const FigurePose& pose) {
    const float wave = std::sin(pose.time * piece.rate + piece.phase);
    if (piece.motion == FigureMotion::Bob) return Mat4::translate(piece.axis * (piece.amount * wave));
    if (piece.motion == FigureMotion::Breathe) return Mat4::scale(Vec3{1, 1, 1} * (1.0f + piece.amount * wave));
    return Mat4::rotate(Quat::axisAngle(normalize(piece.axis), turnOf(piece, pose)));
}

Mat4 turned(Vec3 angles) {
    return Mat4::rotate(Quat::axisAngle({0, 1, 0}, angles.y)) * Mat4::rotate(Quat::axisAngle({1, 0, 0}, angles.x)) * Mat4::rotate(Quat::axisAngle({0, 0, 1}, angles.z));
}
}

float strikeSwing(float windup) {
    if (windup < 0) return 0;
    if (windup < LIFT_UNTIL) return smooth(windup / LIFT_UNTIL);
    if (windup < HELD_UNTIL) return 1;
    return 1.0f + (FOLLOW_THROUGH - 1.0f) * smooth(std::min(1.0f, (windup - HELD_UNTIL) / (1.0f - HELD_UNTIL)));
}

std::vector<Mat4> poseFigure(const std::vector<FigurePiece>& figure, const Mat4& root, const FigurePose& pose, const std::vector<PieceShift>& shifts) {
    std::vector<Mat4> placed;
    placed.reserve(figure.size());
    for (const FigurePiece& piece : figure) {
        // cppcheck-suppress containerOutOfBounds
        const Mat4& parent = piece.parent >= 0 ? placed[size_t(piece.parent)] : root;
        const Mat4 acting = placed.size() < shifts.size() ? shifted(shifts[placed.size()]) : Mat4{};
        placed.push_back(parent * Mat4::translate(piece.at) * acting * turned(piece.turn) * motionOf(piece, pose) * Mat4::scale(Vec3{piece.scale, piece.scale, piece.scale}));
    }
    return placed;
}

bool hangsOn(const std::vector<FigurePiece>& figure, size_t piece, const std::string& root) {
    for (int at = int(piece); at >= 0; at = figure[size_t(at)].parent)
        if (figure[size_t(at)].id == root) return true;
    return false;
}

void HemTrail::follow(mm::Vec3 at, float dt) {
    constexpr float TRAIL_PER_SPEED = 0.03f, FARTHEST_TRAIL = 0.3f, SWING_RATE = 2.2f, SWING_DAMPING = 0.32f, LONGEST_STEP = 1.0f / 60.0f, JUMP_METRES_PER_SECOND = 220.0f;
    if (dt <= 0) return;
    const mm::Vec3 pace = known_ ? (at - at_) / dt : mm::Vec3{};
    at_ = at, known_ = true;
    if (length(pace) > JUMP_METRES_PER_SECOND) return;
    mm::Vec3 wanted = pace * -TRAIL_PER_SPEED;
    const float far = length(wanted);
    if (far > FARTHEST_TRAIL) wanted = wanted * (FARTHEST_TRAIL / far);
    for (float left = std::min(dt, 0.25f); left > 0; left -= LONGEST_STEP) {
        const float step = std::min(left, LONGEST_STEP);
        speed_ = speed_ + ((wanted - drift_) * (SWING_RATE * SWING_RATE) - speed_ * (2.0f * SWING_DAMPING * SWING_RATE)) * step;
        drift_ = drift_ + speed_ * step;
    }
}

}

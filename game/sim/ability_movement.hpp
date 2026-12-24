#pragma once
#include "game/sim/ability.hpp"

namespace game {

/** Where an ability wants the body to go. Pure geometry: WorldSim::glide carries it out against walls, slopes and bodies. */
class AbilityMovementController {
public:
    struct Intent {
        mm::Vec2 aim{0, 1};
        mm::Vec2 wish;
        float side = 1;
        bool hasEnemy = false;
        mm::Vec2 toTarget, toOrigin;
    };
    struct Leg {
        mm::Vec2 direction{0, 1};
        float share = 1;  // of the stage's distance
    };

    static bool sidesteps(MotionMode mode) { return mode == MotionMode::Strafe || mode == MotionMode::Curve; }
    static bool facesTravel(const MotionDef& motion);
    static mm::Vec2 baseDirection(const SkillDef& def, const Intent& intent);
    static Leg stageLeg(const MotionDef& stage, const Intent& intent);
    static bool steerable(const MotionDef& motion) { return motion.turnRate > 0 || motion.mode == MotionMode::Channel; }
    static mm::Vec2 steered(const MotionDef& motion, mm::Vec2 direction, mm::Vec2 wish, float seconds);
    /** Offset between two shares of the path along `direction`. */
    static mm::Vec2 step(const MotionDef& motion, float from, float to, mm::Vec2 direction, float side);
};

mm::Vec2 rightOf(mm::Vec2 forward);
mm::Vec2 unitOr(mm::Vec2 v, mm::Vec2 fallback);
constexpr float MIN_MOVE_INPUT = 0.1f;

}  // namespace game

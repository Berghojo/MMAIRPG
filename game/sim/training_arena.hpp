#pragma once
#include <array>
#include <memory>
#include <vector>

#include "game/sim/world_sim.hpp"

namespace game {

/** What an ability did in the arena since the last start(). */
struct ArenaReport {
    std::array<int, MAX_TRIGGERS> triggered{};
    int casts = 0;
    size_t mostProjectiles = 0, mostZones = 0, mostEvents = 0;
    float damage = 0, healing = 0, shield = 0;
    float travelled = 0;  // metres along the way of the last use
    std::vector<mm::Vec3> path;
};

/** Where the performer stands, and whether nine targets measure the ability or a single dummy shows it. */
struct TrainingPlace {
    mm::Vec2 at;
    float yaw = 0;
    bool lone = false;
};

/** Level ground for measurements: no slope lifts a shot or shortens a leap. */
mm::Heightfield levelTrainingGround();

/** A private little world in which a test character performs one evolved ability over and over against training targets,
 *  beside a wounded ally and an attacker. The inspector and the tests measure it there. The evolution window shows it to
 *  a lone dummy: a foe, a wounded friend for what is cast on allies; it strikes only when the ability answers attacks. */
class TrainingArena {
public:
    TrainingArena(const mm::Heightfield& ground, WorldSim::ColliderQuery colliders, ClassId cls, Sex sex, const TrainingPlace& place);

    void start(int slot, const AbilityBuild& build);
    void update(float dt);
    /** Runs whole rounds until every effect of `rounds` uses has faded or `seconds` are over. */
    void rehearse(int rounds, float seconds, float dt = 1.0f / 60);

    WorldSim& sim() { return *sim_; }
    const WorldSim& sim() const { return *sim_; }
    Actor& performer() { return sim_->player(); }
    const SkillDef& ability() const { return skillOf(sim_->actors()[0], slot_); }
    const ArenaReport& report() const { return report_; }
    bool resting() const { return rest_ > 0; }
    float floor() const { return height_; }

private:
    struct Mark {
        float ahead, aside;
        float hp;
    };
    static constexpr int TARGETS = 9;
    static const std::array<Mark, TARGETS> MARKS;

    mm::Vec2 onGround(float ahead, float aside) const;
    void placeBody(int id, mm::Vec2 at, float hp, float maxHp);
    void resetBodies();
    void resetDummy();
    void carryHurled(float dt);
    void prepareConditions(SkillEffects& fx);
    static void fillUp(SkillEffects& own, Resource resource);
    bool sparesFullGusts();
    void bringStriker();
    void prepareMarksmanConditions(SkillEffects& fx);
    void stretchThreadBefore(SkillEffects& dummy);
    void ripen(SkillEffects& dummy);
    void actInArmor(PlayerInput& in);
    bool answers(TriggerEvent event) const;
    bool awaitsRescue();
    bool uses(TriggerEffect effect) const;
    void prepareRemedyElements(SkillEffects& target);
    void leadToMushrooms();
    bool spreading() const;
    void beginRound();
    void cast();
    void watch();

    std::unique_ptr<WorldSim> sim_;
    mm::Vec2 at_;
    float height_ = 0, yaw_ = 0;
    int slot_ = 0;
    std::array<int, TARGETS> targets_{};
    int ally_ = 0;
    size_t targetCount_ = TARGETS;
    bool lone_ = false;
    float rest_ = 0, roundTime_ = 0, untilCast_ = 0;
    bool waitForZones_ = false;
    ArenaReport report_;
};

}  // namespace game

#pragma once
#include <memory>
#include <string>

#include "game/content/maps.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** Who walks into the arena: the hero as they are outside. */
struct ProvingHero {
    std::string name = "Held";
    ClassId cls = ClassId::Klinge;
    Sex sex = Sex::Female;
    int level = 1;
    EvolutionProgress evolution;
};

/** The test arena: an empty, level field far from every district, with a world of its own. Hordes, rival heroes and the titan
 *  of one district come on call. Nothing that happens here reaches the city, the save game or the hero's purse. */
class ProvingGround {
public:
    static constexpr float HALF_SIZE = 90.0f, HEIGHT = 12.0f;
    /** So far out that nothing of a district is seen, heard or in the way there. */
    static constexpr mm::Vec2 CENTRE{3000.0f, 3000.0f};

    /** `home` = the district whose titan can be called. */
    ProvingGround(MapId home, const ProvingHero& hero, uint32_t seed);

    WorldSim& sim() { return *sim_; }
    DistrictWorld& districts() { return *districts_; }
    std::unique_ptr<WorldSim>& ownedSim() { return sim_; }
    std::unique_ptr<DistrictWorld>& ownedDistricts() { return districts_; }
    const MapPlan& plan() const { return plan_; }

private:
    MapPlan plan_;
    DistrictCatalog catalog_;
    std::unique_ptr<DistrictWorld> districts_;
    std::unique_ptr<WorldSim> sim_;
};

/** The titan of `def` at a single stop beside `middle`: no houses, no way, no doom. */
DistrictDef titanOnEmptyField(const DistrictDef& def, mm::Vec2 middle);

/** What a fight asks of the hero, gathered tick by tick. */
class FightMeter {
public:
    void watch(const WorldSim& sim, float dt);

    float seconds() const { return seconds_; }
    float attacksPerSecond() const { return over(float(attacks_)); }
    float meanAttackers() const { return over(attackers_); }
    int mostAttackers() const { return mostAttackers_; }
    /** Share of the time in which the hero stands in a warned area. */
    float inDanger() const { return over(danger_); }
    /** Share of the floor around the hero that is covered by warnings. */
    float coveredFloor() const { return over(covered_); }
    /** Share of the time in which nobody is winding up and nothing is marked: room to strike. */
    float calm() const { return over(calm_); }

private:
    float over(float sum) const { return seconds_ > 0 ? sum / seconds_ : 0.0f; }

    float seconds_ = 0, attackers_ = 0, danger_ = 0, covered_ = 0, calm_ = 0;
    int attacks_ = 0, mostAttackers_ = 0;
};

}  // namespace game

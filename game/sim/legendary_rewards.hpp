#pragma once
#include "engine/core/rng.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/equipment.hpp"

namespace game {

struct LegendaryLoot {
    int collection = -1;
    int materials = 0;
    int item = NO_ITEM;
};

/** What one world boss leaves to one hero. Every hero rolls for themselves: nobody takes anything away from somebody else. */
class BossLootTable {
public:
    explicit BossLootTable(int collection) : collection_(collection) {}
    /** All pieces of the boss, for all classes. */
    std::vector<int> items() const;
    LegendaryLoot roll(const EquipmentState& owned, ClassId cls, ContributionRank rank, int kindsOfHelp, bool fell, mm::Rng& rng) const;

    int pick(const EquipmentState& owned, ClassId cls, mm::Rng& rng) const;

private:
    int collection_;
};

/** Turns help into rewards: who only watched gets nothing, who helped in several ways gets more. */
class ContributionRewardManager {
public:
    static LegendaryLoot forEncounter(MapId map, const RewardSummary& help, const EquipmentState& owned, ClassId cls, mm::Rng& rng);
    /** What any fallen titan may leave on top: a little ash of the rare collection, now and then a piece of it. */
    static LegendaryLoot rareFind(const RewardSummary& help, const EquipmentState& owned, ClassId cls, mm::Rng& rng);
    /** Materials for one event of the boss's cycle; `share` is the hero's part in it. */
    static LegendaryLoot forEvent(MapId map, uint32_t phases, float share);
    static int kindsOfHelp(const Contribution& help);
};

}

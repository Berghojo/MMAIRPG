#include "game/sim/legendary_rewards.hpp"

#include <algorithm>
#include <cmath>

namespace game {
namespace {
constexpr float LEAST_HELP = 1.0f;
constexpr int SHARE_OF_A_DEFEAT = 2;

const LootTier& tierOf(ContributionRank rank) {
    const LegendaryBalance& b = legendaryCatalog().balance;
    return rank == ContributionRank::Gold ? b.gold : rank == ContributionRank::Silver ? b.silver : b.bronze;
}

int collectionAt(MapId map) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    const BossCollection* found = catalog.collectionOf(map);
    return found ? int(found - catalog.collections.data()) : -1;
}
}  // namespace

std::vector<int> BossLootTable::items() const {
    std::vector<int> all;
    for (const ItemDefinition& item : legendaryCatalog().items)
        if (item.collection == collection_) all.push_back(item.index);
    return all;
}

/** Mostly for the hero's own class, and nothing twice as long as something is missing. */
int BossLootTable::pick(const EquipmentState& owned, ClassId cls, mm::Rng& rng) const {
    const LegendaryCatalog& catalog = legendaryCatalog();
    const bool forOwnClass = rng.chance(double(catalog.balance.ownClassShare));
    std::vector<int> own, missingOwn, missing;
    for (const int item : items()) {
        const ItemDefinition& piece = catalog.items[size_t(item)];
        const bool fits = piece.cls == wardrobeOf(cls) && ownsLooksFor(cls, piece.slot), isMissing = !owned.looks.test(size_t(item));
        if (fits) own.push_back(item);
        if (fits && isMissing) missingOwn.push_back(item);
        if (isMissing) missing.push_back(item);
    }
    const std::vector<int>& pool = !missingOwn.empty() && (forOwnClass || missing.empty()) ? missingOwn : !missing.empty() ? missing : own;
    return pool[size_t(rng.intRange(0, int(pool.size()) - 1))];
}

LegendaryLoot BossLootTable::roll(const EquipmentState& owned, ClassId cls, ContributionRank rank, int kindsOfHelp, bool fell, mm::Rng& rng) const {
    LegendaryLoot loot{collection_, 0, NO_ITEM};
    if (rank == ContributionRank::None) return loot;
    const LegendaryBalance& balance = legendaryCatalog().balance;
    const LootTier& tier = tierOf(rank);
    loot.materials = tier.materials + (kindsOfHelp >= balance.varietyKinds ? balance.varietyMaterials : 0);
    if (!fell) loot.materials /= SHARE_OF_A_DEFEAT;
    else if (rng.chance(double(tier.chance))) loot.item = pick(owned, cls, rng);
    return loot;
}

int ContributionRewardManager::kindsOfHelp(const Contribution& help) {
    return int(std::count_if(help.points.begin(), help.points.end(), [](float points) { return points >= LEAST_HELP; }));
}

LegendaryLoot ContributionRewardManager::forEncounter(MapId map, const RewardSummary& help, const EquipmentState& owned, ClassId cls, mm::Rng& rng) {
    const int collection = collectionAt(map);
    if (collection < 0) return {};
    return BossLootTable(collection).roll(owned, cls, help.rank, kindsOfHelp(help.contribution), titanFell(help.outcome), rng);
}

LegendaryLoot ContributionRewardManager::rareFind(const RewardSummary& help, const EquipmentState& owned, ClassId cls, mm::Rng& rng) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    const auto rare = std::find_if(catalog.collections.begin(), catalog.collections.end(), [](const BossCollection& c) { return c.everywhere; });
    if (rare == catalog.collections.end() || !titanFell(help.outcome) || help.rank == ContributionRank::None) return {};
    LegendaryLoot loot{int(rare - catalog.collections.begin()), catalog.balance.rareMaterials, NO_ITEM};
    const float chance = help.rank == ContributionRank::Gold ? catalog.balance.rareGold : help.rank == ContributionRank::Silver ? catalog.balance.rareSilver : 0.0f;
    if (rng.chance(double(chance))) loot.item = BossLootTable(loot.collection).pick(owned, cls, rng);
    return loot;
}

LegendaryLoot ContributionRewardManager::forEvent(MapId map, uint32_t phases, float share) {
    LegendaryLoot loot{collectionAt(map), 0, NO_ITEM};
    if (loot.collection < 0 || share <= 0) return loot;
    int most = 0;
    for (int p = 0; p < DISTRICT_PHASES; ++p)
        if (phases & uint32_t(phaseBit(DistrictPhase(p)))) most = std::max(most, legendaryCatalog().balance.eventMaterials[size_t(p)]);
    if (most > 0) loot.materials = std::max(1, int(std::lround(float(most) * share)));
    return loot;
}

}

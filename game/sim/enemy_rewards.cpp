#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/save_game.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr int FIRST_LEVEL_XP = 100;
constexpr int XP_GROWTH = 70;
constexpr float POWER_PER_LEVEL = 0.04f;
constexpr float DUPLICATE_GEAR_COINS = 400.0f;
}  // namespace

int xpToNextLevel(int level) { return FIRST_LEVEL_XP + XP_GROWTH * (level - 1); }
float heroLevelPower(int level) { return 1.0f + POWER_PER_LEVEL * float(level - 1); }

void WorldSim::grantExperience(int amount) {
    if (amount <= 0 || progress_.level >= MAX_HERO_LEVEL) return;
    notices_.push_back({RewardNotice::Experience, "Erfahrung", amount});
    progress_.xp += amount;
    while (progress_.level < MAX_HERO_LEVEL && progress_.xp >= xpToNextLevel(progress_.level)) {
        progress_.xp -= xpToNextLevel(progress_.level);
        ++progress_.level;
        notices_.push_back({RewardNotice::LevelUp, "Stufe", progress_.level});
        Actor& hero = actors_[0];
        if (hero.alive()) hero.hp = hero.maxHp;
    }
}

void WorldSim::gainItem(int item, int count) {
    if (item < 0 || count <= 0) return;
    const ItemDef& def = enemies_->items[size_t(item)];
    int& owned = progress_.items[size_t(item)];
    if (def.kind == ItemKind::Gear && owned > 0) {
        const int coins = int(std::lround(def.power * DUPLICATE_GEAR_COINS));
        progress_.coins += coins;
        notices_.push_back({RewardNotice::Coins, def.name + " eingeschmolzen", coins});
        return;
    }
    owned += count;
    gear_ += def.kind == ItemKind::Gear ? def.power : 0.0f;
    notices_.push_back({RewardNotice::Item, def.name, count});
    for (size_t q = 0; q < enemies_->quests.size(); ++q)
        if (enemies_->quests[q].collectItem == item) advanceQuest(int(q), count);
}

void WorldSim::adoptEquipment() {
    if (!actors_.empty()) actors_[0].fullLook = equipment_.fullLook(actors_[0].cls);
}

EquipmentAnswer WorldSim::requestEquipment(const EquipmentRequest& request) {
    const EquipmentAnswer answer = equipment_.apply(request);
    if (answer == EquipmentAnswer::Granted) adoptEquipment();
    return answer;
}

void WorldSim::restoreEquipment(const EquipmentState& state) {
    equipment_.adopt(state);
    adoptEquipment();
}

void WorldSim::gainLegendary(const LegendaryLoot& loot) {
    if (loot.collection < 0) return;
    const LegendaryCatalog& catalog = legendaryCatalog();
    const int before = equipment_.materials(loot.collection);
    equipment_.addMaterials(loot.collection, loot.materials);
    if (loot.item != NO_ITEM && equipment_.acquire(loot.item)) notices_.push_back({RewardNotice::Legendary, catalog.items[size_t(loot.item)].name, 1});
    const int gained = equipment_.materials(loot.collection) - before;
    if (gained > 0) notices_.push_back({RewardNotice::Material, catalog.collections[size_t(loot.collection)].materialName, gained});
    districtLoot_ = loot;
}

void WorldSim::rollLoot(const LootTable& table) {
    if (const int coins = rng_.intRange(table.coinsMin, table.coinsMax); coins > 0) {
        progress_.coins += coins;
        notices_.push_back({RewardNotice::Coins, "Muenzen", coins});
    }
    for (const LootDrop& drop : table.drops) {
        const bool dropped = rng_.chance(double(drop.chance));
        const int count = rng_.intRange(drop.min, drop.max);
        if (dropped) gainItem(drop.item, count);
    }
}

void WorldSim::enemyDefeated(Actor& target) {
    liftCursesBy(target.id);
    if (target.enemy.trial) {
        ++trial_.slain;
        return;
    }
    bool byParty = false;
    for (int id : target.threat.id)
        if (const Actor* foe = id ? find(id) : nullptr; foe && foe->slot >= 0 && target.threat.of(id) > 1.0f) byParty = true;
    if (!byParty) return;
    creditRaider(target);
    creditDefeat(target.enemy.def, !target.enemy.lesser() || rng_.chance(double(target.enemy.mass)));
}

void WorldSim::creditDefeat(int enemy, bool pays) {
    const EnemyDef* def = enemies_ ? enemies_->enemy(enemy) : nullptr;
    if (!def) return;
    if (pays) grantExperience(def->xp);
    if (pays && def->loot >= 0) rollLoot(enemies_->loot[size_t(def->loot)]);
    for (size_t q = 0; q < enemies_->quests.size(); ++q)
        if (enemies_->quests[q].killEnemy == enemy) advanceQuest(int(q), 1);
}

void WorldSim::updateQuests() {
    if (!map_) return;
    const std::string here = map_->info().key;
    for (size_t q = 0; q < enemies_->quests.size(); ++q) {
        const QuestDef& def = enemies_->quests[q];
        QuestProgress& quest = progress_.quests[q];
        if (quest.state != QuestProgress::Locked || (!def.map.empty() && def.map != here)) continue;
        if (def.after >= 0 && progress_.quests[size_t(def.after)].state != QuestProgress::Done) continue;
        quest.state = QuestProgress::Active;
        notices_.push_back({RewardNotice::QuestStarted, def.name, def.count});
    }
}

void WorldSim::advanceQuest(int index, int amount) {
    const QuestDef& def = enemies_->quests[size_t(index)];
    QuestProgress& quest = progress_.quests[size_t(index)];
    if (quest.state != QuestProgress::Active) return;
    quest.count = std::min(def.count, quest.count + amount);
    notices_.push_back({RewardNotice::QuestProgress, def.name, quest.count});
    if (quest.count < def.count) return;
    quest.state = QuestProgress::Done;
    if (def.collectItem >= 0) {
        int& owned = progress_.items[size_t(def.collectItem)];
        owned = std::max(0, owned - def.count);
    }
    progress_.coins += def.coins;
    gear_ += def.power;
    notices_.push_back({RewardNotice::QuestDone, def.name, def.coins});
    grantExperience(def.xp);
}

void WorldSim::raiseLevel(int level) {
    level = std::min(level, MAX_HERO_LEVEL);
    if (level <= progress_.level) return;
    progress_.level = level;
    progress_.xp = 0;
}

void WorldSim::saveProgress(SaveGame& save) const {
    save.level = progress_.level;
    save.xp = progress_.xp;
    save.coins = progress_.coins;
    save.gear = gear_;
    save.keyLevel = run_.keyLevel;
    save.abilities.clear();
    for (const auto& [id, build] : progress_.evolution.builds) save.abilities[id] = build;
    save.paths.clear();
    for (size_t c = 0; c < progress_.evolution.paths.size(); ++c)
        if (progress_.evolution.paths[c] != NO_PATH) save.paths[ClassId(c)] = nameOfPath(ClassId(c), progress_.evolution.paths[c]);
    CharacterEquipmentPersistence::store(equipment_.state(), save);
    if (!enemies_) return;
    for (size_t i = 0; i < progress_.items.size(); ++i) {
        const std::string& id = enemies_->items[i].id;
        if (progress_.items[i] > 0) save.items[id] = progress_.items[i];
        else save.items.erase(id);
    }
    for (size_t q = 0; q < progress_.quests.size(); ++q)
        save.quests[enemies_->quests[q].id] = {progress_.quests[q].state, progress_.quests[q].count};
}

void WorldSim::restoreProgress(const SaveGame& save) {
    progress_.level = std::clamp(save.level, 1, MAX_HERO_LEVEL);
    progress_.xp = std::clamp(save.xp, 0, xpToNextLevel(progress_.level) - 1);
    progress_.coins = save.coins;
    gear_ = save.gear;
    run_.keyLevel = save.keyLevel;
    EvolutionProgress evolution;
    for (const auto& [id, build] : save.abilities) evolution.builds[id] = build;
    for (const auto& [cls, path] : save.paths) evolution.paths[size_t(cls)] = pathNamed(cls, path);
    skillPoints().repair(evolution, progress_.level);
    adoptEvolution(evolution);
    restoreEquipment(CharacterEquipmentPersistence::restore(save));
    if (!enemies_) return;
    for (size_t i = 0; i < progress_.items.size(); ++i) {
        const auto saved = save.items.find(enemies_->items[i].id);
        progress_.items[i] = saved == save.items.end() ? 0 : saved->second;
    }
    for (size_t q = 0; q < progress_.quests.size(); ++q) {
        const auto saved = save.quests.find(enemies_->quests[q].id);
        if (saved == save.quests.end()) continue;
        progress_.quests[q] = {saved->second.state, std::min(saved->second.count, enemies_->quests[q].count)};
    }
}

}  // namespace game

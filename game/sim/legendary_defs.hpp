#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/maps.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/sim/ability_library.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/district_world.hpp"

namespace game {

constexpr int CLASS_COUNT = int(ClassId::Count);
constexpr int LEGENDARY_SETS = BOSS_COLLECTIONS * CLASS_COUNT;

/** Where a legendary piece is worn. The backpack slot stays free; gloves belong to the top. */
enum class GearSlot : uint8_t { Head, Shoulders, Top, Legs, Feet, Weapon, Count };
constexpr int GEAR_SLOTS = int(GearSlot::Count);
constexpr int SET_PIECES = GEAR_SLOTS - 1;
constexpr int LEGENDARY_ITEMS = LEGENDARY_SETS * GEAR_SLOTS;
const char* gearSlotName(GearSlot slot);
EquipSlot equipSlotOf(GearSlot slot);

enum class GearStat : uint8_t { Damage, Healing, Health, Armour, Crit, Recovery, Speed, Energy, Count };
constexpr int GEAR_STATS = int(GearStat::Count);
using GearStats = std::array<float, size_t(GEAR_STATS)>;
const char* gearStatName(GearStat stat);
/** "+12 Gesundheit", "+4,4 % Schaden". */
std::string gearStatText(GearStat stat, float value);

enum class Rarity : uint8_t { Legendary };

/** What an item looks like, apart from what it does: any item may borrow the look of another. */
struct AppearanceDefinition {
    std::string id, name, model, icon;
    int collection = 0;
    ClassId cls = ClassId::Schuetze;
    GearSlot slot = GearSlot::Head;
};

/** What an item does. The look is a reference to an AppearanceDefinition of the same index. */
struct ItemDefinition {
    std::string id, name, description, lore, source;
    std::string offhand;  // the second half of a weapon kit
    Rarity rarity = Rarity::Legendary;
    int index = 0, set = 0, collection = 0, appearance = 0;
    ClassId cls = ClassId::Schuetze;
    GearSlot slot = GearSlot::Head;
    int requiredLevel = 1, itemLevel = 1;
    GearStat primary = GearStat::Damage, secondary = GearStat::Crit;
    std::string modifier;  // id of the legendary modifier it brings: the weapon's trait or the set's bonus
};

enum class ChargeSource : uint8_t { Hit, Kill, Cast, Heal, Hurt, Travel, Time, Count };
constexpr float FULL_CHARGE = 100;

/** An effect that has to be earned: moments fill a meter, a full one is spent at once (pulse) or on the next ability. */
struct ChargedEffect {
    std::string name, text;
    std::array<float, size_t(ChargeSource::Count)> gain{};
    float below = 1;  // gains only while the wearer has at most this share of their health
    bool pulse = false;
    AbilityId ability{};  // the effect dressed up as an ability
    AbilityModifier modifier;
};

struct SetBonus {
    std::string name, text;
    AbilityId ability{};
    int abilitySlot = 0;
    AbilityModifier modifier;
};

/** Two pieces: the collection's passive. Four: the bonus. Five: the visible full set. */
struct EquipmentSetDefinition {
    std::string id, name, lore, visual;
    int index = 0, collection = 0;
    ClassId cls = ClassId::Schuetze;
    SetBonus bonus;
    ChargedEffect trait;
    std::array<int, size_t(GEAR_SLOTS)> items{};
};

struct BossCollection {
    std::string id, name, boss, lore;
    std::string material, materialName, materialLore;
    MapId map = MapId::Innenstadt;
    mm::Vec3 colour{1, 1, 1}, metal{1, 1, 1}, cloth{1, 1, 1};
    std::array<GearStat, 2> focus{GearStat::Crit, GearStat::Energy};
    ChargedEffect passive;
};

struct UpgradeCost {
    int materials = 0, coins = 0;
};
struct LootTier {
    int materials = 0;
    float chance = 0;
};

struct LegendaryBalance {
    int requiredLevel = 1, itemLevel = 60, itemLevelPerUpgrade = 10;
    std::array<int, 3> setPieces{2, 4, 5};
    std::array<float, size_t(GEAR_SLOTS)> slotBudget{};
    float budgetPerUpgrade = 0, effectPerUpgrade = 0;
    float primaryShare = 0, secondaryShare = 0, armourShare = 0;
    GearStats perPoint{};
    std::array<GearStat, size_t(CLASS_COUNT)> classPrimary{};
    std::array<UpgradeCost, size_t(LEGENDARY_LEVELS - 1)> upgrades{};
    std::array<int, 2> embellishAt{3, 5};
    int exchangeArmour = 0, exchangeWeapon = 0, duplicateMaterials = 0;
    LootTier bronze, silver, gold;
    int varietyKinds = 0, varietyMaterials = 0;
    float ownClassShare = 1;
    std::array<int, size_t(DistrictPhase::Count)> eventMaterials{};
};

struct LegendaryCatalog {
    LegendaryBalance balance;
    std::vector<BossCollection> collections;
    std::vector<EquipmentSetDefinition> sets;
    std::vector<ItemDefinition> items;
    std::vector<AppearanceDefinition> appearances;
    uint64_t fingerprint = 0;

    const ItemDefinition* item(int index) const { return index >= 0 && index < int(items.size()) ? &items[size_t(index)] : nullptr; }
    const ItemDefinition* item(const std::string& id) const;
    const EquipmentSetDefinition& set(int collection, ClassId cls) const { return sets[size_t(collection * CLASS_COUNT + int(cls))]; }
    const BossCollection* collectionOf(MapId map) const;
    int collectionIndex(const std::string& material) const;
    GearStats stats(const ItemDefinition& item, int level) const;
    int itemLevel(const ItemDefinition& item, int level) const;
    /** How strong a legendary modifier is at an upgrade level: 1 at level 0. */
    float effectStrength(int level) const { return 1.0f + balance.effectPerUpgrade * float(level); }
    int exchangePrice(const ItemDefinition& item) const { return item.slot == GearSlot::Weapon ? balance.exchangeWeapon : balance.exchangeArmour; }
};

constexpr int GEAR_ABILITIES = BOSS_COLLECTIONS + LEGENDARY_SETS;
/** Gear effects that act on their own: first the collections' passives, then the weapon traits of all sets. */
AbilityId passiveAbility(int collection);
AbilityId traitAbility(int set);

LegendaryCatalog loadLegendaryCatalog(const std::string& directory, std::vector<std::string>& problems);
const LegendaryCatalog& legendaryCatalog();

/** What the marks in `build` do to one of the twenty abilities: the weapon's trait first, then the set's bonus. */
std::vector<GearModifier> legendaryModifiers(AbilityId ability, AbilityBuild build);
std::vector<GearModifier> gearAbilityModifiers(AbilityId id, AbilityBuild build);

/** The texts with their numbers filled in for an upgrade level. */
std::string passiveText(int collection, int level);
std::string traitText(const EquipmentSetDefinition& set, int level);
std::string bonusText(const EquipmentSetDefinition& set, int level, AbilityBuild ranks = {});

}

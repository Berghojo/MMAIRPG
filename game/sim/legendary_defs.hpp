#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/maps.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/district_world.hpp"

namespace game {

constexpr int BOSS_COLLECTIONS = 8;
/** Classes with legendary sets of their own, in the order of ClassId. The Ronin shares the Schuetze's wardrobe. */
constexpr int CLASS_COUNT = 4;
constexpr ClassId wardrobeOf(ClassId cls) { return cls == ClassId::Ronin ? ClassId::Schuetze : cls; }
constexpr int LEGENDARY_SETS = BOSS_COLLECTIONS * CLASS_COUNT;

/** Where a legendary piece is worn. The backpack slot stays free; gloves belong to the top. */
enum class GearSlot : uint8_t { Head, Shoulders, Top, Legs, Feet, Weapon, Count };
/** A shared wardrobe holds armour only: every class keeps its own weapon. */
constexpr bool ownsLooksFor(ClassId cls, GearSlot slot) { return wardrobeOf(cls) == cls || slot != GearSlot::Weapon; }
constexpr int GEAR_SLOTS = int(GearSlot::Count);
constexpr int SET_PIECES = GEAR_SLOTS - 1;
constexpr int LEGENDARY_ITEMS = LEGENDARY_SETS * GEAR_SLOTS;
const char* gearSlotName(GearSlot slot);
EquipSlot equipSlotOf(GearSlot slot);

struct AppearanceDefinition {
    std::string id, name, model, icon;
    int collection = 0;
    ClassId cls = ClassId::Schuetze;
    GearSlot slot = GearSlot::Head;
};

/** A look that world bosses leave behind. It changes the picture of the hero and nothing else. */
struct ItemDefinition {
    std::string id, name, description, lore, source;
    std::string offhand;  // the second half of a weapon kit
    int index = 0, set = 0, collection = 0, appearance = 0;
    ClassId cls = ClassId::Schuetze;
    GearSlot slot = GearSlot::Head;
};

/** Five armour pieces and a weapon kit. Whoever shows all five pieces gets the light effect described in `visual`. */
struct EquipmentSetDefinition {
    std::string id, name, lore, visual;
    int index = 0, collection = 0;
    ClassId cls = ClassId::Schuetze;
    std::array<int, size_t(GEAR_SLOTS)> items{};
};

struct BossCollection {
    std::string id, name, boss, lore;
    std::string material, materialName, materialLore;
    MapId map = MapId::Innenstadt;
    bool everywhere = false;  // belongs to no boss: any of them may leave it behind
    mm::Vec3 colour{1, 1, 1}, metal{1, 1, 1}, cloth{1, 1, 1};
};

struct LootTier {
    int materials = 0;
    float chance = 0;
};

struct LegendaryBalance {
    int exchangeArmour = 0, exchangeWeapon = 0, duplicateMaterials = 0;
    LootTier bronze, silver, gold;
    int rareMaterials = 0;
    float rareSilver = 0, rareGold = 0;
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
    const EquipmentSetDefinition& set(int collection, ClassId cls) const { return sets[size_t(collection * CLASS_COUNT + int(wardrobeOf(cls)))]; }
    const BossCollection* collectionOf(MapId map) const;
    int collectionIndex(const std::string& material) const;
    int exchangePrice(const ItemDefinition& item) const { return item.slot == GearSlot::Weapon ? balance.exchangeWeapon : balance.exchangeArmour; }
};

LegendaryCatalog loadLegendaryCatalog(const std::string& directory, std::vector<std::string>& problems);
const LegendaryCatalog& legendaryCatalog();

}

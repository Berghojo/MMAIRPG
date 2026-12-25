#pragma once
#include <array>
#include <bitset>
#include <cstdint>
#include <string>
#include <vector>

#include "game/sim/legendary_defs.hpp"

namespace game {

constexpr int NO_ITEM = -1;
/** A slot shows what is worn in it, or, when nothing legendary is worn, the wardrobe. */
constexpr int OWN_LOOK = -1;
/** A slot shows the wardrobe although something legendary is worn in it. */
constexpr int WARDROBE_LOOK = -2;

/** One owned item. There is never a second one: a duplicate becomes material. */
struct EquipmentInstance {
    int item = NO_ITEM;
    int level = 0;
    explicit operator bool() const { return item != NO_ITEM; }
};

using GearSlots = std::array<int, size_t(GEAR_SLOTS)>;

/** Everything of the legendary system a hero owns and wears, for all four classes. */
struct EquipmentState {
    std::array<int8_t, LEGENDARY_ITEMS> levels{};  // -1: not owned
    std::bitset<LEGENDARY_ITEMS> looks;            // unlocked appearances
    std::array<int, BOSS_COLLECTIONS> materials{};
    std::array<GearSlots, size_t(CLASS_COUNT)> worn{}, shown{};

    EquipmentState();
    bool operator==(const EquipmentState&) const = default;
};

/** The marks that travel with a figure: enough for every client to know which effects it has. */
struct ActiveSets {
    std::array<int, BOSS_COLLECTIONS> pieces{};
    std::array<GearMark, 2> passives{};  // two pieces each
    GearMark bonus;                      // four pieces
    GearMark spectacle;                  // five pieces
};

/** Two, four or five worn pieces of one collection switch its set effects on. Looks never count. */
class SetBonusController {
public:
    static ActiveSets of(const std::array<EquipmentInstance, size_t(GEAR_SLOTS)>& worn);
};

/** Sums the stats of what is worn. */
class EquipmentStatAggregator {
public:
    static GearStats of(const std::array<EquipmentInstance, size_t(GEAR_SLOTS)>& worn);
    static GearStats difference(const GearStats& a, const GearStats& b);
};

struct UpgradePreview {
    bool possible = false;
    int level = 0, nextLevel = 0;
    int itemLevel = 0, nextItemLevel = 0;
    UpgradeCost cost;
    GearStats stats{}, nextStats{};
    float strength = 1, nextStrength = 1;
    bool embellishes = false;
};

class EquipmentUpgradeSystem {
public:
    /** What the next level costs and brings: exactly what confirming it will do. */
    static UpgradePreview preview(const EquipmentState& state, int item);
};

struct EquipmentRequest {
    enum class Kind : uint8_t { Equip, Unequip, Upgrade, Exchange, Appearance } kind = Kind::Equip;
    ClassId cls = ClassId::Klinge;
    GearSlot slot = GearSlot::Head;
    int item = NO_ITEM;  // Appearance: the look, OWN_LOOK or WARDROBE_LOOK
};
enum class EquipmentAnswer : uint8_t { Granted, UnknownItem, NotOwned, WrongClass, WrongSlot, LevelTooLow, Busy, AlreadyDone, HighestLevel, NoMaterials, NoCoins };
const char* equipmentAnswerText(EquipmentAnswer answer);

/** Which look every slot has. It reads and writes looks only and never touches what is worn. */
class CosmeticAppearanceManager {
public:
    static EquipmentAnswer choose(EquipmentState& state, ClassId cls, GearSlot slot, int look);
    /** Index of the AppearanceDefinition shown in a slot, or WARDROBE_LOOK. */
    static int shown(const EquipmentState& state, ClassId cls, GearSlot slot);
    /** Upgrade level that decides the extra ornaments of a slot. */
    static int embellishment(const EquipmentState& state, ClassId cls, GearSlot slot);
};

/** The one place where a hero's legendary equipment changes. The server owns it; clients only send requests. */
class EquipmentManager {
public:
    const EquipmentState& state() const { return state_; }
    void adopt(const EquipmentState& state) { state_ = state; }

    bool owns(int item) const;
    int level(int item) const { return owns(item) ? state_.levels[size_t(item)] : 0; }
    int materials(int collection) const { return state_.materials[size_t(collection)]; }
    int ownedOf(int set) const;
    std::array<EquipmentInstance, size_t(GEAR_SLOTS)> worn(ClassId cls) const;

    void addMaterials(int collection, int amount);
    /** True if the item is new; a duplicate turns into materials. */
    bool acquire(int item);
    EquipmentAnswer check(const EquipmentRequest& request, int heroLevel, int coins) const;
    EquipmentAnswer apply(const EquipmentRequest& request, int heroLevel, int& coins);

private:
    EquipmentState state_;
};

struct SaveGame;
/** Items, materials and choices by id, so that a save outlives changes to the tables. */
class CharacterEquipmentPersistence {
public:
    static void store(const EquipmentState& state, SaveGame& save);
    static EquipmentState restore(const SaveGame& save);
};

}

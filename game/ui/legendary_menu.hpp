#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "game/sim/equipment.hpp"
#include "game/ui/hero_menu.hpp"

namespace game {

enum class LegendaryKey : uint8_t { Up, Down, Left, Right, Confirm, NextClass };
enum class LegendaryColumn : uint8_t { Collections, Pieces, Actions };

struct LegendaryWallet {
    int level = 1, coins = 0;
};

/** Something that can be asked for with the looked-at piece. `answer` is what the server will say to it now. */
struct LegendaryAction {
    std::string label, detail;
    EquipmentRequest request;
    EquipmentAnswer answer = EquipmentAnswer::Granted;
    bool costs = false;  // spends materials: has to be confirmed
    bool usable() const { return answer == EquipmentAnswer::Granted; }
};

/** One line of the set's effects and whether what is worn right now has switched it on. */
struct SetBonusLine {
    int pieces = 0;
    bool active = false;
    std::string name, text;
};

/** State of the window for the legendary equipment. It changes nothing itself: it hands out requests, the simulation decides. */
class LegendaryMenu {
public:
    bool isOpen() const { return open_; }
    void open(ClassId hero, const EquipmentManager& gear);
    void close() { open_ = false; }

    ClassId cls() const { return cls_; }
    int collection() const { return collection_; }
    GearSlot slot() const { return slot_; }
    LegendaryColumn column() const { return column_; }
    int actionCursor() const { return action_; }
    bool confirming() const { return confirming_; }
    const std::string& notice() const { return notice_; }
    void say(const std::string& notice) { notice_ = notice; }

    const EquipmentSetDefinition& set() const { return legendaryCatalog().set(collection_, cls_); }
    const ItemDefinition& item() const { return legendaryCatalog().items[size_t(set().items[size_t(slot_)])]; }
    std::vector<LegendaryAction> actions(const EquipmentManager& gear, LegendaryWallet wallet) const;

    void selectCollection(int collection);
    void selectSlot(GearSlot slot);
    void selectClass(ClassId cls);
    std::optional<EquipmentRequest> press(LegendaryKey key, const EquipmentManager& gear, LegendaryWallet wallet);
    /** The first press on something that costs materials only asks; the second one means it. */
    std::optional<EquipmentRequest> choose(int action, const EquipmentManager& gear, LegendaryWallet wallet);

private:
    void lookElsewhere();

    bool open_ = false, confirming_ = false;
    ClassId cls_ = ClassId::Schuetze;
    int collection_ = 0, action_ = 0;
    GearSlot slot_ = GearSlot::Weapon;
    LegendaryColumn column_ = LegendaryColumn::Pieces;
    std::string notice_;
};

int wornOf(const EquipmentManager& gear, int collection, ClassId cls);
/** The set effects of a collection in the order they switch on. */
std::vector<SetBonusLine> setBonusLines(const EquipmentManager& gear, int collection, ClassId cls);
/** How the stats of the hero change when `item` takes its slot. */
GearStats gainOfWearing(const EquipmentManager& gear, const ItemDefinition& item);

struct LegendaryLayout {
    HeroBox panel, sets, details, icon;
    std::array<HeroBox, BOSS_COLLECTIONS> collections{};
    std::array<HeroBox, size_t(GEAR_SLOTS)> pieces{};
    std::array<HeroBox, size_t(CLASS_COUNT)> classes{};
    std::array<HeroBox, 4> actions{};
};
LegendaryLayout legendaryLayout(int width, int height, float unit);

}  // namespace game

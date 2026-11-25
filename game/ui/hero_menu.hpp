#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/content/items.hpp"
#include "game/sim/party.hpp"

namespace game {

using ArmourSet = std::array<uint8_t, EQ_ARMOUR_SLOTS>;

ArmourSet armourOf(const Appearance& appearance);
Appearance wearArmour(const Appearance& base, const ArmourSet& armour);

class HeroLoadouts {
public:
    void setBase(int look, const Appearance& base);
    const ArmourSet& armour(int look) const { return armour_[size_t(look)]; }
    Species species(int look) const { return base_[size_t(look)].species; }
    bool wearsBaseArmour(int look) const { return armour_[size_t(look)] == armourOf(base_[size_t(look)]); }
    Appearance appearance(int look) const { return wearArmour(base_[size_t(look)], armour_[size_t(look)]); }
    bool put(int look, int slot, int item);

private:
    std::array<Appearance, CLASS_LOOKS> base_{};
    std::array<ArmourSet, CLASS_LOOKS> armour_{};
};

enum class HeroKey : uint8_t { Up, Down, Left, Right, Confirm, Clear };
enum class HeroColumn : uint8_t { Slots, Items };

struct ArmourChoice {
    EquipSlot slot = EQ_HEAD;
    int item = ITEM_NONE;
};

struct HeroEquip {
    bool apply = false;
    EquipSlot slot = EQ_HEAD;
    int item = ITEM_NONE;
};

class HeroMenu {
public:
    bool isOpen() const { return open_; }
    void open(const ArmourSet& worn, Species species);
    void close() { open_ = false; }

    HeroColumn column() const { return column_; }
    int slot() const { return slot_; }
    int itemCursor() const { return itemCursor_; }
    int scroll() const { return scroll_; }
    int hoveredSlot() const { return hoveredSlot_; }
    const std::vector<int>& items() const { return items_; }

    void setVisibleRows(int rows);
    HeroEquip press(HeroKey key, const ArmourSet& worn);
    void clickSlot(int slot, const ArmourSet& worn);
    HeroEquip clickItem(int index, const ArmourSet& worn);
    void hoverSlot(int slot);
    void hoverItem(int index);
    void wheel(int steps);

private:
    void selectSlot(int slot, const ArmourSet& worn);
    void keepCursorVisible();
    void clampScroll();
    HeroEquip applyItem(int index, const ArmourSet& worn) const;

    bool open_ = false;
    HeroColumn column_ = HeroColumn::Slots;
    int slot_ = EQ_HEAD;
    int itemCursor_ = 0;
    int scroll_ = 0;
    int visibleRows_ = 1;
    int hoveredSlot_ = -1;
    Species species_ = Species::Human;
    std::vector<int> items_;
};

struct HeroBox {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct HeroLayout {
    HeroBox panel, stats, list, footer;
    std::array<HeroBox, EQ_ARMOUR_SLOTS> slots{};
    float titleY = 0, ornamentY = 0, itemRowH = 0, scrollbarW = 0;
    int visibleRows = 1;
    HeroBox itemRow(int visibleRow) const { return {list.x, list.y + float(visibleRow) * itemRowH, list.w - scrollbarW, itemRowH}; }
};

HeroLayout heroMenuLayout(int width, int height, float unit);
bool parseArmourChoice(const std::string& text, ArmourChoice& choice);

}  // namespace game

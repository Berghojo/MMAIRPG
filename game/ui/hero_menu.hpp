#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "game/content/items.hpp"
#include "game/sim/party.hpp"

namespace game {

using ArmourSet = std::array<uint8_t, EQ_ARMOUR_SLOTS>;
using PieceColourSet = std::array<std::array<uint8_t, PIECE_COLOURS>, EQ_ARMOUR_SLOTS>;

inline const PieceColourSet NO_PIECE_COLOURS{};

ArmourSet armourOf(const Appearance& appearance);
Appearance wearArmour(const Appearance& base, const ArmourSet& armour, const PieceColourSet& colours);
ColourSlot pieceChannelColourSlot(int item, int channel);
int pieceSwatchCount(int item, int channel, Species species);

class HeroLoadouts {
public:
    void setBase(int look, const Appearance& base);
    void rebase(int look, const Appearance& base);
    const ArmourSet& armour(int look) const { return armour_[size_t(look)]; }
    Species species(int look) const { return base_[size_t(look)].species; }
    bool wearsBaseArmour(int look) const { return armour_[size_t(look)] == armourOf(base_[size_t(look)]); }
    Appearance appearance(int look) const { return wearArmour(base_[size_t(look)], armour_[size_t(look)], colours_[size_t(look)]); }
    const PieceColourSet& pieceColours(int look) const { return colours_[size_t(look)]; }
    bool recoloured(int look) const { return colours_[size_t(look)] != base_[size_t(look)].pieceColours; }
    bool altered(int look, int slot) const {
        return armour_[size_t(look)][size_t(slot)] != base_[size_t(look)].equipment[size_t(slot)] ||
               colours_[size_t(look)][size_t(slot)] != base_[size_t(look)].pieceColours[size_t(slot)];
    }
    bool put(int look, int slot, int item);
    bool putColour(int look, int slot, int channel, int value);

private:
    std::array<Appearance, CLASS_LOOKS> base_{};
    std::array<ArmourSet, CLASS_LOOKS> armour_{};
    std::array<PieceColourSet, CLASS_LOOKS> colours_{};
};

enum class HeroKey : uint8_t { Up, Down, Left, Right, Confirm, Clear };
enum class HeroColumn : uint8_t { Slots, Items, Colours };

struct ArmourChoice {
    EquipSlot slot = EQ_HEAD;
    int item = ITEM_NONE;
    int channel = -1;
    int value = 0;
};

struct HeroEquip {
    bool apply = false;
    EquipSlot slot = EQ_HEAD;
    int item = ITEM_NONE;
    bool setColour = false;
    int channel = 0;
    int value = 0;
};

class HeroMenu {
public:
    bool isOpen() const { return open_; }
    void open(const ArmourSet& worn, Species species, ClassId cls = ClassId::Count);
    void close() { open_ = false; }

    HeroColumn column() const { return column_; }
    int slot() const { return slot_; }
    int itemCursor() const { return itemCursor_; }
    int scroll() const { return scroll_; }
    int hoveredSlot() const { return hoveredSlot_; }
    int channel() const { return channel_; }
    int swatch() const { return swatch_; }
    int hoveredChannel() const { return hoveredChannel_; }
    int hoveredSwatch() const { return hoveredSwatch_; }
    Species species() const { return species_; }
    const std::vector<int>& items() const { return items_; }

    void setVisibleRows(int rows);
    HeroEquip press(HeroKey key, const ArmourSet& worn, const PieceColourSet& colours = NO_PIECE_COLOURS);
    void clickSlot(int slot, const ArmourSet& worn);
    HeroEquip clickItem(int index, const ArmourSet& worn);
    void hoverSlot(int slot);
    void hoverItem(int index);
    HeroEquip clickSwatch(int channel, int index, const ArmourSet& worn);
    void hoverSwatch(int channel, int index);
    void wheel(int steps);

private:
    void selectSlot(int slot, const ArmourSet& worn);
    void keepCursorVisible();
    void clampScroll();
    HeroEquip applyItem(int index, const ArmourSet& worn) const;
    HeroEquip pressInColours(HeroKey key, const ArmourSet& worn, const PieceColourSet& colours);
    void enterColours(const PieceColourSet& colours);
    void selectChannel(int channel, const PieceColourSet& colours);
    HeroEquip colourChange(int value) const;

    bool open_ = false;
    HeroColumn column_ = HeroColumn::Slots;
    int slot_ = EQ_HEAD;
    int itemCursor_ = 0;
    int scroll_ = 0;
    int visibleRows_ = 1;
    int hoveredSlot_ = -1;
    int channel_ = 0;
    int swatch_ = 0;
    int hoveredChannel_ = -1;
    int hoveredSwatch_ = -1;
    Species species_ = Species::Human;
    ClassId classId_ = ClassId::Count;
    std::vector<int> items_;
};

struct HeroBox {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

struct HeroLayout {
    HeroBox panel, stats, list, footer;
    std::array<HeroBox, EQ_ARMOUR_SLOTS> slots{};
    std::array<HeroBox, 2> tabs{};
    float titleY = 0, ornamentY = 0, itemRowH = 0, scrollbarW = 0;
    int visibleRows = 1;
    HeroBox itemRow(int visibleRow) const { return {list.x, list.y + float(visibleRow) * itemRowH, list.w - scrollbarW, itemRowH}; }
};

struct HeroColourLayout {
    HeroBox area;
    float blockH = 0, headerH = 0, swatchSize = 0, swatchGap = 0;
    int columns = 1;
    HeroBox block(int channel) const { return {area.x, area.y + float(channel) * blockH, area.w, blockH}; }
    HeroBox swatch(int channel, int index) const;
};

HeroLayout heroMenuLayout(int width, int height, float unit);
HeroColourLayout heroColourLayout(const HeroLayout& layout, float unit, int item, Species species);
bool findSwatch(const HeroColourLayout& layout, int item, Species species, float x, float y, int& channel, int& index);
bool parseArmourChoice(const std::string& text, ArmourChoice& choice);

}  // namespace game

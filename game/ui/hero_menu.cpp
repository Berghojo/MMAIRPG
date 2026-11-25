#include "game/ui/hero_menu.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>

namespace game {

namespace {
constexpr float PANEL_MARGIN = 20, PANEL_PADDING = 22, PANEL_WIDTH = 760, PANEL_HEIGHT = 800, MAX_WIDTH_SHARE = 0.62f;
constexpr float TITLE_HEIGHT = 66, FOOTER_HEIGHT = 46, COLUMN_GAP = 16, SLOT_COLUMN_SHARE = 0.44f;
constexpr float SLOT_GAP = 6, SLOT_MIN_HEIGHT = 36, SLOT_MAX_HEIGHT = 62, STATS_HEIGHT = 124;
constexpr float ITEM_ROW_HEIGHT = 32, SCROLLBAR_WIDTH = 8;

bool isArmourSlot(int slot) { return slot >= 0 && slot < EQ_ARMOUR_SLOTS; }

int rowOfItem(const std::vector<int>& items, int item) {
    const auto found = std::find(items.begin(), items.end(), item);
    return found == items.end() ? 0 : int(found - items.begin());
}

std::string upperCase(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return char(std::toupper(c)); });
    return text;
}

bool parseNumber(const std::string& text, int& value) {
    const char* const end = text.data() + text.size();
    const auto [parsedTo, error] = std::from_chars(text.data(), end, value);
    return !text.empty() && error == std::errc{} && parsedTo == end;
}

bool parseArmourSlot(const std::string& text, int& slot) {
    if (parseNumber(text, slot)) return isArmourSlot(slot);
    const std::string name = upperCase(text);
    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s)
        if (name == equipSlotName(EquipSlot(s))) {
            slot = s;
            return true;
        }
    return false;
}
}  // namespace

ArmourSet armourOf(const Appearance& appearance) {
    ArmourSet armour{};
    std::copy_n(appearance.equipment.begin(), EQ_ARMOUR_SLOTS, armour.begin());
    return armour;
}

Appearance wearArmour(const Appearance& base, const ArmourSet& armour) {
    Appearance worn = base;
    for (size_t slot = 0; slot < armour.size(); ++slot) {
        if (armour[slot] == base.equipment[slot]) continue;
        worn.equipment[slot] = ITEM_NONE;
        worn.pieceColours[slot].fill(0);
        if (armour[slot] != ITEM_NONE) equip(worn, armour[slot]);
    }
    return worn;
}

void HeroLoadouts::setBase(int look, const Appearance& base) {
    base_[size_t(look)] = base;
    armour_[size_t(look)] = armourOf(base);
}

bool HeroLoadouts::put(int look, int slot, int item) {
    if (look < 0 || look >= CLASS_LOOKS || !isArmourSlot(slot)) return false;
    if (!canEquip(base_[size_t(look)].species, item, EquipSlot(slot))) return false;
    armour_[size_t(look)][size_t(slot)] = uint8_t(item);
    return true;
}

void HeroMenu::open(const ArmourSet& worn, Species species) {
    open_ = true;
    species_ = species;
    column_ = HeroColumn::Slots;
    selectSlot(slot_, worn);
}

void HeroMenu::selectSlot(int slot, const ArmourSet& worn) {
    slot_ = slot;
    items_ = itemsForSlot(EquipSlot(slot), species_);
    itemCursor_ = rowOfItem(items_, worn[size_t(slot)]);
    scroll_ = 0;
    keepCursorVisible();
}

void HeroMenu::setVisibleRows(int rows) {
    visibleRows_ = std::max(1, rows);
    clampScroll();
}

void HeroMenu::clampScroll() { scroll_ = std::clamp(scroll_, 0, std::max(0, int(items_.size()) - visibleRows_)); }

void HeroMenu::keepCursorVisible() {
    if (itemCursor_ < scroll_) scroll_ = itemCursor_;
    if (itemCursor_ >= scroll_ + visibleRows_) scroll_ = itemCursor_ - visibleRows_ + 1;
    clampScroll();
}

HeroEquip HeroMenu::applyItem(int index, const ArmourSet& worn) const {
    if (index < 0 || index >= int(items_.size())) return {};
    const int item = items_[size_t(index)];
    const int current = worn[size_t(slot_)];
    const bool unequips = item == ITEM_NONE || item == current;
    if (unequips && current == ITEM_NONE) return {};
    return {true, EquipSlot(slot_), unequips ? int(ITEM_NONE) : item};
}

HeroEquip HeroMenu::press(HeroKey key, const ArmourSet& worn) {
    if (!open_) return {};
    switch (key) {
        case HeroKey::Up:
        case HeroKey::Down: {
            const int step = key == HeroKey::Up ? -1 : 1;
            if (column_ == HeroColumn::Slots) {
                selectSlot((slot_ + step + EQ_ARMOUR_SLOTS) % EQ_ARMOUR_SLOTS, worn);
            } else {
                const int count = int(items_.size());
                itemCursor_ = (itemCursor_ + step + count) % count;
                keepCursorVisible();
            }
            return {};
        }
        case HeroKey::Left: column_ = HeroColumn::Slots; return {};
        case HeroKey::Right: column_ = HeroColumn::Items; return {};
        case HeroKey::Confirm:
            if (column_ == HeroColumn::Slots) {
                column_ = HeroColumn::Items;
                return {};
            }
            return applyItem(itemCursor_, worn);
        case HeroKey::Clear:
            if (worn[size_t(slot_)] == ITEM_NONE) return {};
            return {true, EquipSlot(slot_), ITEM_NONE};
    }
    return {};
}

void HeroMenu::clickSlot(int slot, const ArmourSet& worn) {
    if (!open_ || !isArmourSlot(slot)) return;
    column_ = HeroColumn::Slots;
    if (slot != slot_) selectSlot(slot, worn);
}

HeroEquip HeroMenu::clickItem(int index, const ArmourSet& worn) {
    if (!open_ || index < 0 || index >= int(items_.size())) return {};
    column_ = HeroColumn::Items;
    itemCursor_ = index;
    keepCursorVisible();
    return applyItem(index, worn);
}

void HeroMenu::hoverSlot(int slot) { hoveredSlot_ = open_ && isArmourSlot(slot) ? slot : -1; }

void HeroMenu::hoverItem(int index) {
    if (!open_ || index < 0 || index >= int(items_.size())) return;
    column_ = HeroColumn::Items;
    itemCursor_ = index;
}

void HeroMenu::wheel(int steps) {
    if (!open_) return;
    scroll_ -= steps;
    clampScroll();
}

HeroLayout heroMenuLayout(int width, int height, float unit) {
    const float screenW = float(width), screenH = float(height);
    const float margin = PANEL_MARGIN * unit, padding = PANEL_PADDING * unit, gap = COLUMN_GAP * unit;
    const float panelW = std::min(PANEL_WIDTH * unit, screenW * MAX_WIDTH_SHARE);
    const float panelH = std::min(PANEL_HEIGHT * unit, screenH - 2 * margin);

    HeroLayout layout;
    layout.panel = {std::floor(screenW - panelW - margin), std::floor((screenH - panelH) / 2), panelW, panelH};
    const HeroBox& panel = layout.panel;
    layout.titleY = panel.y + padding + 20 * unit;
    layout.ornamentY = panel.y + padding + 48 * unit;

    const float bodyY = panel.y + padding + TITLE_HEIGHT * unit;
    const float bodyH = panelH - 2 * padding - (TITLE_HEIGHT + FOOTER_HEIGHT) * unit;
    const float innerW = panelW - 2 * padding;
    const float slotW = (innerW - gap) * SLOT_COLUMN_SHARE;
    const float statsH = STATS_HEIGHT * unit, slotGap = SLOT_GAP * unit;
    const float freeForSlots = bodyH - statsH - gap - float(EQ_ARMOUR_SLOTS - 1) * slotGap;
    const float slotH = std::clamp(freeForSlots / float(EQ_ARMOUR_SLOTS), SLOT_MIN_HEIGHT * unit, SLOT_MAX_HEIGHT * unit);

    for (int s = 0; s < EQ_ARMOUR_SLOTS; ++s)
        layout.slots[size_t(s)] = {panel.x + padding, bodyY + float(s) * (slotH + slotGap), slotW, slotH};
    const float slotsBottom = bodyY + float(EQ_ARMOUR_SLOTS) * slotH + float(EQ_ARMOUR_SLOTS - 1) * slotGap;
    layout.stats = {panel.x + padding, slotsBottom + gap, slotW, std::max(0.0f, bodyY + bodyH - slotsBottom - gap)};
    layout.list = {panel.x + padding + slotW + gap, bodyY, innerW - slotW - gap, bodyH};
    layout.footer = {panel.x + padding, bodyY + bodyH, innerW, FOOTER_HEIGHT * unit};
    layout.itemRowH = ITEM_ROW_HEIGHT * unit;
    layout.scrollbarW = SCROLLBAR_WIDTH * unit;
    layout.visibleRows = std::max(1, int(bodyH / layout.itemRowH));
    return layout;
}

bool parseArmourChoice(const std::string& text, ArmourChoice& choice) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos) return false;
    int parsedSlot = 0, parsedItem = 0;
    if (!parseArmourSlot(text.substr(0, colon), parsedSlot) || !parseNumber(text.substr(colon + 1), parsedItem)) return false;
    if (parsedItem < 0 || parsedItem >= itemCount()) return false;
    choice = {EquipSlot(parsedSlot), parsedItem};
    return true;
}

}  // namespace game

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
constexpr float TAB_WIDTH = 170, TAB_HEIGHT = 30;
constexpr float COLOUR_HEADER_HEIGHT = 24, COLOUR_SWATCH_SIZE = 28, COLOUR_SWATCH_GAP = 6, COLOUR_BLOCK_GAP = 10;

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

ColourSlot pieceChannelColourSlot(int item, int channel) { return colourOf(pieceChannels(item)[size_t(std::clamp(channel, 0, PIECE_COLOURS - 1))]); }

int pieceSwatchCount(int item, int channel, Species species) { return 1 + paletteSize(pieceChannelColourSlot(item, channel), species); }

Appearance wearArmour(const Appearance& base, const ArmourSet& armour, const PieceColourSet& colours) {
    Appearance worn = base;
    for (size_t slot = 0; slot < armour.size(); ++slot) {
        if (armour[slot] == base.equipment[slot]) continue;
        worn.equipment[slot] = ITEM_NONE;
        worn.pieceColours[slot].fill(0);
        if (armour[slot] != ITEM_NONE) equip(worn, armour[slot]);
    }
    for (size_t slot = 0; slot < armour.size(); ++slot)
        if (armour[slot] != ITEM_NONE) worn.pieceColours[slot] = colours[slot];
    return worn;
}

void HeroLoadouts::setBase(int look, const Appearance& base) {
    base_[size_t(look)] = base;
    armour_[size_t(look)] = armourOf(base);
    colours_[size_t(look)] = base.pieceColours;
}

void HeroLoadouts::rebase(int look, const Appearance& base) {
    const Appearance previous = base_[size_t(look)];
    const ArmourSet worn = armour_[size_t(look)];
    const PieceColourSet colours = colours_[size_t(look)];
    setBase(look, base);
    for (int slot = 0; slot < EQ_ARMOUR_SLOTS; ++slot) {
        const size_t s = size_t(slot);
        const bool altered = worn[s] != previous.equipment[s] || colours[s] != previous.pieceColours[s];
        if (!altered || !canEquip(base.species, worn[s], EquipSlot(slot))) continue;
        armour_[size_t(look)][s] = worn[s];
        colours_[size_t(look)][s] = colours[s];
    }
}

bool HeroLoadouts::put(int look, int slot, int item) {
    if (look < 0 || look >= CLASS_LOOKS || !isArmourSlot(slot)) return false;
    if (!canEquip(base_[size_t(look)].species, item, EquipSlot(slot))) return false;
    if (armour_[size_t(look)][size_t(slot)] == item) return true;
    armour_[size_t(look)][size_t(slot)] = uint8_t(item);
    if (item == base_[size_t(look)].equipment[size_t(slot)]) colours_[size_t(look)][size_t(slot)] = base_[size_t(look)].pieceColours[size_t(slot)];
    else colours_[size_t(look)][size_t(slot)].fill(0);
    return true;
}

bool HeroLoadouts::putColour(int look, int slot, int channel, int value) {
    if (look < 0 || look >= CLASS_LOOKS || !isArmourSlot(slot) || channel < 0 || channel >= PIECE_COLOURS) return false;
    const int item = armour_[size_t(look)][size_t(slot)];
    if (item == ITEM_NONE || value < 0 || value >= pieceSwatchCount(item, channel, base_[size_t(look)].species)) return false;
    colours_[size_t(look)][size_t(slot)][size_t(channel)] = uint8_t(value);
    return true;
}

void HeroMenu::open(const ArmourSet& worn, Species species, ClassId cls) {
    open_ = true;
    species_ = species;
    classId_ = cls;
    column_ = HeroColumn::Slots;
    channel_ = swatch_ = 0;
    selectSlot(slot_, worn);
}

void HeroMenu::selectSlot(int slot, const ArmourSet& worn) {
    slot_ = slot;
    items_ = classId_ < ClassId::Count ? itemsForSlot(EquipSlot(slot), species_, classId_) : itemsForSlot(EquipSlot(slot), species_);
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

void HeroMenu::selectChannel(int channel, const PieceColourSet& colours) {
    channel_ = (channel + PIECE_COLOURS) % PIECE_COLOURS;
    swatch_ = colours[size_t(slot_)][size_t(channel_)];
}

void HeroMenu::enterColours(const PieceColourSet& colours) {
    column_ = HeroColumn::Colours;
    selectChannel(0, colours);
}

HeroEquip HeroMenu::colourChange(int value) const {
    HeroEquip change;
    change.setColour = true;
    change.slot = EquipSlot(slot_);
    change.channel = channel_;
    change.value = value;
    return change;
}

HeroEquip HeroMenu::pressInColours(HeroKey key, const ArmourSet& worn, const PieceColourSet& colours) {
    const bool bare = worn[size_t(slot_)] == ITEM_NONE;
    if (bare && key != HeroKey::Left) return {};
    const int count = pieceSwatchCount(worn[size_t(slot_)], channel_, species_);
    switch (key) {
        case HeroKey::Up: selectChannel(channel_ - 1, colours); return {};
        case HeroKey::Down: selectChannel(channel_ + 1, colours); return {};
        case HeroKey::Left:
            if (swatch_ == 0) column_ = HeroColumn::Items;
            else --swatch_;
            return {};
        case HeroKey::Right: swatch_ = (swatch_ + 1) % count; return {};
        case HeroKey::Confirm: return colourChange(swatch_);
        case HeroKey::Clear:
            swatch_ = 0;
            return colourChange(0);
    }
    return {};
}

HeroEquip HeroMenu::press(HeroKey key, const ArmourSet& worn, const PieceColourSet& colours) {
    if (!open_) return {};
    if (column_ == HeroColumn::Colours) return pressInColours(key, worn, colours);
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
        case HeroKey::Right:
            if (column_ == HeroColumn::Items) enterColours(colours);
            else column_ = HeroColumn::Items;
            return {};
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

HeroEquip HeroMenu::clickSwatch(int channel, int index, const ArmourSet& worn) {
    if (!open_ || worn[size_t(slot_)] == ITEM_NONE) return {};
    if (channel < 0 || channel >= PIECE_COLOURS || index < 0 || index >= pieceSwatchCount(worn[size_t(slot_)], channel, species_)) return {};
    column_ = HeroColumn::Colours;
    channel_ = channel;
    swatch_ = index;
    return colourChange(index);
}

void HeroMenu::hoverSwatch(int channel, int index) {
    hoveredChannel_ = channel;
    hoveredSwatch_ = index;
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
    const float tabW = TAB_WIDTH * unit, tabH = TAB_HEIGHT * unit, tabY = layout.titleY - tabH / 2;
    layout.tabs = {HeroBox{panel.x + padding, tabY, tabW, tabH}, HeroBox{panel.x + panelW - padding - tabW, tabY, tabW, tabH}};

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

HeroBox HeroColourLayout::swatch(int channel, int index) const {
    const HeroBox row = block(channel);
    const float step = swatchSize + swatchGap;
    return {row.x + float(index % columns) * step, row.y + headerH + float(index / columns) * step, swatchSize, swatchSize};
}

HeroColourLayout heroColourLayout(const HeroLayout& layout, float unit, int item, Species species) {
    int swatches = 1;
    for (int channel = 0; channel < PIECE_COLOURS; ++channel) swatches = std::max(swatches, pieceSwatchCount(item, channel, species));
    HeroColourLayout colours;
    colours.area = layout.list;
    colours.headerH = COLOUR_HEADER_HEIGHT * unit;
    colours.swatchSize = COLOUR_SWATCH_SIZE * unit;
    colours.swatchGap = COLOUR_SWATCH_GAP * unit;
    const float step = colours.swatchSize + colours.swatchGap;
    colours.columns = std::max(1, int((layout.list.w + colours.swatchGap) / step));
    const int rows = (swatches + colours.columns - 1) / colours.columns;
    colours.blockH = colours.headerH + float(rows) * step + COLOUR_BLOCK_GAP * unit;
    return colours;
}

bool findSwatch(const HeroColourLayout& layout, int item, Species species, float x, float y, int& channel, int& index) {
    for (int c = 0; c < PIECE_COLOURS; ++c)
        for (int i = 0; i < pieceSwatchCount(item, c, species); ++i)
            if (layout.swatch(c, i).contains(x, y)) {
                channel = c;
                index = i;
                return true;
            }
    return false;
}

bool parseArmourChoice(const std::string& text, ArmourChoice& choice) {
    const size_t colon = text.find(':');
    if (colon == std::string::npos) return false;
    const size_t itemEnd = text.find(':', colon + 1);
    int parsedSlot = 0, parsedItem = 0;
    if (!parseArmourSlot(text.substr(0, colon), parsedSlot) || !parseNumber(text.substr(colon + 1, itemEnd == std::string::npos ? itemEnd : itemEnd - colon - 1), parsedItem)) return false;
    if (parsedItem < 0 || parsedItem >= itemCount()) return false;
    ArmourChoice parsed{EquipSlot(parsedSlot), parsedItem};
    if (itemEnd != std::string::npos) {
        const size_t valueStart = text.find(':', itemEnd + 1);
        if (valueStart == std::string::npos) return false;
        if (!parseNumber(text.substr(itemEnd + 1, valueStart - itemEnd - 1), parsed.channel) || !parseNumber(text.substr(valueStart + 1), parsed.value)) return false;
        if (parsed.channel < 0 || parsed.channel >= PIECE_COLOURS || parsed.value < 0) return false;
    }
    choice = parsed;
    return true;
}

}  // namespace game

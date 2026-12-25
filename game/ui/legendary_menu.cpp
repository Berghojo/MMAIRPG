#include "game/ui/legendary_menu.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {
constexpr float PANEL_WIDTH = 1130, PANEL_HEIGHT = 940, PANEL_MARGIN = 28, PADDING = 26, TITLE_HEIGHT = 62, GAP = 16;
constexpr float COLLECTION_WIDTH = 252, PIECE_WIDTH = 330, CLASS_WIDTH = 104, CLASS_HEIGHT = 28;
constexpr float PIECE_HEIGHT = 62, PIECE_GAP = 6, COLLECTION_GAP = 8, ACTION_HEIGHT = 42, ACTION_GAP = 7, ICON_SIZE = 104;

int cycled(int value, int step, int count) { return (value + step + count) % count; }

}  // namespace

void LegendaryMenu::open(ClassId hero, const EquipmentManager& gear) {
    open_ = true;
    cls_ = wardrobeOf(hero);
    notice_.clear();
    int most = -1;
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) {
        const int interest = gear.shownOf(c, hero) * GEAR_SLOTS + gear.ownedOf(legendaryCatalog().set(c, hero).index);
        if (interest > most) most = interest, collection_ = c;
    }
    column_ = LegendaryColumn::Pieces;
    lookElsewhere();
}

void LegendaryMenu::lookElsewhere() {
    action_ = 0;
    confirming_ = false;
}

void LegendaryMenu::selectCollection(int collection) {
    collection_ = std::clamp(collection, 0, BOSS_COLLECTIONS - 1);
    notice_.clear();
    lookElsewhere();
}

void LegendaryMenu::selectSlot(GearSlot slot) {
    slot_ = slot;
    notice_.clear();
    lookElsewhere();
}

void LegendaryMenu::selectClass(ClassId cls) {
    cls_ = cls;
    notice_.clear();
    lookElsewhere();
}

std::vector<LegendaryAction> LegendaryMenu::actions(const EquipmentManager& gear) const {
    using Kind = EquipmentRequest::Kind;
    const ItemDefinition& piece = item();
    std::vector<LegendaryAction> out;
    const auto offer = [&](Kind kind, std::string label, std::string detail, bool costs = false) {
        LegendaryAction action{std::move(label), std::move(detail), {kind, cls_, slot_, piece.index}, EquipmentAnswer::Granted, costs};
        action.answer = gear.check(action.request);
        if (!action.usable()) action.detail += std::string(" - ") + equipmentAnswerText(action.answer);
        out.push_back(std::move(action));
    };
    const int shown = gear.shown(cls_, slot_);
    if (!gear.owns(piece.index)) offer(Kind::Exchange, "Eintauschen", std::to_string(legendaryCatalog().exchangePrice(piece)) + " " + legendaryCatalog().collections[size_t(collection_)].materialName, true);
    else if (shown != piece.index) offer(Kind::Show, "Anziehen", "Nur das Aussehen aendert sich");
    if (shown != NO_ITEM) offer(Kind::TakeOff, "Eigene Kleidung zeigen", "");
    return out;
}

std::optional<EquipmentRequest> LegendaryMenu::choose(int index, const EquipmentManager& gear) {
    const std::vector<LegendaryAction> offered = actions(gear);
    if (index < 0 || index >= int(offered.size())) return std::nullopt;
    const LegendaryAction& action = offered[size_t(index)];
    const bool confirmed = confirming_ && action_ == index;
    action_ = index;
    column_ = LegendaryColumn::Actions;
    confirming_ = false;
    if (!action.usable()) {
        notice_ = equipmentAnswerText(action.answer);
        return std::nullopt;
    }
    if (action.costs && !confirmed) {
        confirming_ = true;
        notice_ = "Kostet " + action.detail + ". Nochmal bestaetigen.";
        return std::nullopt;
    }
    return action.request;
}

std::optional<EquipmentRequest> LegendaryMenu::press(LegendaryKey key, const EquipmentManager& gear) {
    if (key == LegendaryKey::Confirm) {
        if (column_ == LegendaryColumn::Actions) return choose(action_, gear);
        column_ = LegendaryColumn(int(column_) + 1);
        return std::nullopt;
    }
    if (key == LegendaryKey::NextClass) {
        selectClass(ClassId(cycled(int(cls_), 1, CLASS_COUNT)));
        return std::nullopt;
    }
    if (key == LegendaryKey::Left || key == LegendaryKey::Right) {
        const int step = key == LegendaryKey::Right ? 1 : -1;
        column_ = LegendaryColumn(std::clamp(int(column_) + step, 0, int(LegendaryColumn::Actions)));
        confirming_ = false;
        return std::nullopt;
    }
    const int step = key == LegendaryKey::Down ? 1 : -1;
    switch (column_) {
        case LegendaryColumn::Collections: selectCollection(cycled(collection_, step, BOSS_COLLECTIONS)); break;
        case LegendaryColumn::Pieces: selectSlot(GearSlot(cycled(int(slot_), step, GEAR_SLOTS))); break;
        case LegendaryColumn::Actions:
            if (const int count = int(actions(gear).size()); count > 0) action_ = cycled(std::min(action_, count - 1), step, count);
            confirming_ = false;
            break;
    }
    return std::nullopt;
}

LegendaryLayout legendaryLayout(int width, int height, float unit) {
    const float u = unit, margin = PANEL_MARGIN * u;
    LegendaryLayout L;
    const float h = std::min(PANEL_HEIGHT * u, float(height) - 2 * margin);
    L.panel = {margin, std::floor((float(height) - h) / 2), std::min(PANEL_WIDTH * u, float(width) - 2 * margin), h};
    const float left = L.panel.x + PADDING * u, right = L.panel.x + L.panel.w - PADDING * u;
    const float top = L.panel.y + PADDING * u + TITLE_HEIGHT * u, bottom = L.panel.y + h - PADDING * u;

    for (size_t c = 0; c < L.classes.size(); ++c)
        L.classes[c] = {right - (float(L.classes.size() - c) * (CLASS_WIDTH + 6) - 6) * u, L.panel.y + PADDING * u, CLASS_WIDTH * u, CLASS_HEIGHT * u};

    const float collectionH = (bottom - top - float(BOSS_COLLECTIONS - 1) * COLLECTION_GAP * u) / float(BOSS_COLLECTIONS);
    for (size_t c = 0; c < L.collections.size(); ++c) L.collections[c] = {left, top + float(c) * (collectionH + COLLECTION_GAP * u), COLLECTION_WIDTH * u, collectionH};

    const float pieceX = left + (COLLECTION_WIDTH + GAP) * u;
    const float pieceH = std::min(PIECE_HEIGHT * u, (bottom - top) * 0.075f);
    for (size_t s = 0; s < L.pieces.size(); ++s) L.pieces[s] = {pieceX, top + float(s) * (pieceH + PIECE_GAP * u), PIECE_WIDTH * u, pieceH};
    const float setsTop = L.pieces.back().y + pieceH + GAP * u;
    L.sets = {pieceX, setsTop, PIECE_WIDTH * u, bottom - setsTop};

    const float detailX = pieceX + (PIECE_WIDTH + GAP) * u;
    L.details = {detailX, top, right - detailX, bottom - top};
    L.icon = {detailX + 14 * u, top + 14 * u, ICON_SIZE * u, ICON_SIZE * u};
    const float step = (ACTION_HEIGHT + ACTION_GAP) * u;
    for (size_t a = 0; a < L.actions.size(); ++a) L.actions[a] = {detailX + 12 * u, bottom - 12 * u - float(L.actions.size() - a) * step + ACTION_GAP * u, L.details.w - 24 * u, ACTION_HEIGHT * u};
    return L;
}

}  // namespace game

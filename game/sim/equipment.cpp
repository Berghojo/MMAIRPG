#include "game/sim/equipment.hpp"

#include <algorithm>

#include "game/content/json_reader.hpp"
#include "game/sim/save_game.hpp"

namespace game {
namespace {
constexpr int MOST_MATERIALS = 1000000;

bool knownItem(int item) { return item >= 0 && item < LEGENDARY_ITEMS; }
const ItemDefinition& definition(int item) { return legendaryCatalog().items[size_t(item)]; }
}  // namespace

EquipmentState::EquipmentState() {
    for (GearSlots& slots : shown) slots.fill(NO_ITEM);
}

const char* equipmentAnswerText(EquipmentAnswer answer) {
    switch (answer) {
        case EquipmentAnswer::Granted: return "Erledigt";
        case EquipmentAnswer::UnknownItem: return "Diesen Gegenstand gibt es nicht";
        case EquipmentAnswer::NotOwned: return "Noch nicht erbeutet";
        case EquipmentAnswer::WrongClass: return "Das traegt nur eine andere Klasse";
        case EquipmentAnswer::WrongSlot: return "Passt nicht an diese Stelle";
        case EquipmentAnswer::AlreadyDone: return "Das ist schon erledigt";
        case EquipmentAnswer::NoMaterials: return "Zu wenig Bossmaterial";
    }
    return "";
}

bool EquipmentManager::owns(int item) const { return knownItem(item) && state_.looks.test(size_t(item)); }

int EquipmentManager::ownedOf(int set) const {
    const auto& items = legendaryCatalog().sets[size_t(set)].items;
    return int(std::count_if(items.begin(), items.end(), [&](int item) { return owns(item); }));
}

int EquipmentManager::shownOf(int collection, ClassId cls) const {
    int pieces = 0;
    for (int s = 0; s < SET_PIECES; ++s)
        if (const int item = shown(cls, GearSlot(s)); item != NO_ITEM && definition(item).collection == collection) ++pieces;
    return pieces;
}

int EquipmentManager::fullLook(ClassId cls) const {
    const int head = shown(cls, GearSlot::Head);
    if (head == NO_ITEM) return -1;
    const int collection = definition(head).collection;
    return shownOf(collection, cls) == SET_PIECES ? collection : -1;
}

void EquipmentManager::addMaterials(int collection, int amount) {
    int& owned = state_.materials[size_t(collection)];
    owned = std::clamp(owned + amount, 0, MOST_MATERIALS);
}

bool EquipmentManager::acquire(int item) {
    if (!knownItem(item)) return false;
    if (owns(item)) {
        addMaterials(definition(item).collection, legendaryCatalog().balance.duplicateMaterials);
        return false;
    }
    state_.looks.set(size_t(item));
    return true;
}

EquipmentAnswer EquipmentManager::check(const EquipmentRequest& q) const {
    if (q.cls >= ClassId::Count || size_t(q.slot) >= size_t(GEAR_SLOTS)) return EquipmentAnswer::WrongSlot;
    const int now = shown(q.cls, q.slot);
    if (q.kind == EquipmentRequest::Kind::TakeOff) return now == NO_ITEM ? EquipmentAnswer::AlreadyDone : EquipmentAnswer::Granted;
    if (!knownItem(q.item)) return EquipmentAnswer::UnknownItem;
    const ItemDefinition& item = definition(q.item);
    if (q.kind == EquipmentRequest::Kind::Exchange) {
        if (owns(q.item)) return EquipmentAnswer::AlreadyDone;
        return materials(item.collection) >= legendaryCatalog().exchangePrice(item) ? EquipmentAnswer::Granted : EquipmentAnswer::NoMaterials;
    }
    if (item.cls != wardrobeOf(q.cls) || !ownsLooksFor(q.cls, item.slot)) return EquipmentAnswer::WrongClass;
    if (item.slot != q.slot) return EquipmentAnswer::WrongSlot;
    if (!owns(q.item)) return EquipmentAnswer::NotOwned;
    return now == q.item ? EquipmentAnswer::AlreadyDone : EquipmentAnswer::Granted;
}

EquipmentAnswer EquipmentManager::apply(const EquipmentRequest& q) {
    const EquipmentAnswer answer = check(q);
    if (answer != EquipmentAnswer::Granted) return answer;
    switch (q.kind) {
        case EquipmentRequest::Kind::Show: state_.shown[size_t(wardrobeOf(q.cls))][size_t(q.slot)] = q.item; break;
        case EquipmentRequest::Kind::TakeOff: state_.shown[size_t(wardrobeOf(q.cls))][size_t(q.slot)] = NO_ITEM; break;
        case EquipmentRequest::Kind::Exchange:
            addMaterials(definition(q.item).collection, -legendaryCatalog().exchangePrice(definition(q.item)));
            acquire(q.item);
            break;
    }
    return answer;
}

void CharacterEquipmentPersistence::store(const EquipmentState& state, SaveGame& save) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    for (const AppearanceDefinition& look : catalog.appearances) {
        if (state.looks.test(size_t(&look - catalog.appearances.data()))) save.looks.insert(look.id);
        else save.looks.erase(look.id);
    }
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) save.materials[catalog.collections[size_t(c)].material] = state.materials[size_t(c)];
    save.worn.clear();
    for (int cls = 0; cls < CLASS_COUNT; ++cls)
        for (int s = 0; s < GEAR_SLOTS; ++s)
            if (const int shown = state.shown[size_t(cls)][size_t(s)]; shown != NO_ITEM) save.worn.push_back({cls, s, catalog.appearances[size_t(shown)].id});
}

EquipmentState CharacterEquipmentPersistence::restore(const SaveGame& save) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    EquipmentManager gear;
    EquipmentState owned;
    for (size_t i = 0; i < catalog.appearances.size(); ++i) owned.looks.set(i, save.looks.contains(catalog.appearances[i].id));
    for (int c = 0; c < BOSS_COLLECTIONS; ++c)
        if (const auto stock = save.materials.find(catalog.collections[size_t(c)].material); stock != save.materials.end())
            owned.materials[size_t(c)] = std::clamp(stock->second, 0, MOST_MATERIALS);
    gear.adopt(owned);
    for (const SavedGear& worn : save.worn) gear.apply({EquipmentRequest::Kind::Show, ClassId(worn.cls), GearSlot(worn.slot), indexOfId(catalog.appearances, worn.look)});
    return gear.state();
}

}

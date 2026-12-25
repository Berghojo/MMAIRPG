#include "game/sim/equipment.hpp"

#include <algorithm>

#include "game/content/json_reader.hpp"
#include "game/sim/save_game.hpp"

namespace game {
namespace {
constexpr int8_t NOT_OWNED = -1;
constexpr const char* WARDROBE_NAME = "garderobe";
constexpr int MOST_MATERIALS = 1000000;

bool knownItem(int item) { return item >= 0 && item < LEGENDARY_ITEMS; }
const ItemDefinition& definition(int item) { return legendaryCatalog().items[size_t(item)]; }

int averageLevel(const std::array<EquipmentInstance, size_t(GEAR_SLOTS)>& worn, int collection) {
    int sum = 0, pieces = 0;
    for (int s = 0; s < SET_PIECES; ++s)
        if (worn[size_t(s)] && definition(worn[size_t(s)].item).collection == collection) sum += worn[size_t(s)].level, ++pieces;
    return pieces > 0 ? sum / pieces : 0;
}
}  // namespace

EquipmentState::EquipmentState() {
    levels.fill(NOT_OWNED);
    for (GearSlots& slots : worn) slots.fill(NO_ITEM);
    for (GearSlots& slots : shown) slots.fill(OWN_LOOK);
}

ActiveSets SetBonusController::of(const std::array<EquipmentInstance, size_t(GEAR_SLOTS)>& worn) {
    const auto& [forPassive, forBonus, forSpectacle] = legendaryCatalog().balance.setPieces;
    ActiveSets sets;
    for (int s = 0; s < SET_PIECES; ++s)
        if (worn[size_t(s)]) ++sets.pieces[size_t(definition(worn[size_t(s)].item).collection)];
    size_t passives = 0;
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) {
        const int pieces = sets.pieces[size_t(c)];
        const GearMark mark = GearMark::of(c, averageLevel(worn, c));
        if (pieces >= forPassive && passives < sets.passives.size()) sets.passives[passives++] = mark;
        if (pieces >= forBonus) sets.bonus = mark;
        if (pieces >= forSpectacle) sets.spectacle = mark;
    }
    return sets;
}

GearStats EquipmentStatAggregator::of(const std::array<EquipmentInstance, size_t(GEAR_SLOTS)>& worn) {
    GearStats sum{};
    for (const EquipmentInstance& piece : worn) {
        if (!piece) continue;
        const GearStats own = legendaryCatalog().stats(definition(piece.item), piece.level);
        for (size_t k = 0; k < sum.size(); ++k) sum[k] += own[k];
    }
    return sum;
}

GearStats EquipmentStatAggregator::difference(const GearStats& a, const GearStats& b) {
    GearStats out{};
    for (size_t k = 0; k < out.size(); ++k) out[k] = a[k] - b[k];
    return out;
}

UpgradePreview EquipmentUpgradeSystem::preview(const EquipmentState& state, int item) {
    UpgradePreview p;
    if (!knownItem(item) || state.levels[size_t(item)] < 0) return p;
    const LegendaryCatalog& catalog = legendaryCatalog();
    const ItemDefinition& def = definition(item);
    p.level = state.levels[size_t(item)];
    p.possible = p.level < LEGENDARY_LEVELS - 1;
    p.nextLevel = std::min(p.level + 1, LEGENDARY_LEVELS - 1);
    p.itemLevel = catalog.itemLevel(def, p.level), p.nextItemLevel = catalog.itemLevel(def, p.nextLevel);
    p.stats = catalog.stats(def, p.level), p.nextStats = catalog.stats(def, p.nextLevel);
    p.strength = catalog.effectStrength(p.level), p.nextStrength = catalog.effectStrength(p.nextLevel);
    if (p.possible) p.cost = catalog.balance.upgrades[size_t(p.level)];
    p.embellishes = p.possible && std::count(catalog.balance.embellishAt.begin(), catalog.balance.embellishAt.end(), p.nextLevel) > 0;
    return p;
}

const char* equipmentAnswerText(EquipmentAnswer answer) {
    switch (answer) {
        case EquipmentAnswer::Granted: return "Erledigt";
        case EquipmentAnswer::UnknownItem: return "Diesen Gegenstand gibt es nicht";
        case EquipmentAnswer::NotOwned: return "Noch nicht erbeutet";
        case EquipmentAnswer::WrongClass: return "Gehoert einer anderen Klasse";
        case EquipmentAnswer::WrongSlot: return "Passt nicht an diese Stelle";
        case EquipmentAnswer::LevelTooLow: return "Deine Stufe reicht noch nicht";
        case EquipmentAnswer::Busy: return "Nicht waehrend einer Faehigkeit";
        case EquipmentAnswer::AlreadyDone: return "Schon geschehen";
        case EquipmentAnswer::HighestLevel: return "Hoechste Stufe erreicht";
        case EquipmentAnswer::NoMaterials: return "Zu wenig Bossmaterial";
        case EquipmentAnswer::NoCoins: return "Zu wenig Muenzen";
    }
    return "";
}

EquipmentAnswer CosmeticAppearanceManager::choose(EquipmentState& state, ClassId cls, GearSlot slot, int look) {
    int& chosen = state.shown[size_t(cls)][size_t(slot)];
    if (look != OWN_LOOK && look != WARDROBE_LOOK) {
        if (!knownItem(look)) return EquipmentAnswer::UnknownItem;
        const AppearanceDefinition& def = legendaryCatalog().appearances[size_t(look)];
        if (def.cls != cls) return EquipmentAnswer::WrongClass;
        if (def.slot != slot) return EquipmentAnswer::WrongSlot;
        if (!state.looks.test(size_t(look))) return EquipmentAnswer::NotOwned;
    }
    if (chosen == look) return EquipmentAnswer::AlreadyDone;
    chosen = look;
    return EquipmentAnswer::Granted;
}

int CosmeticAppearanceManager::shown(const EquipmentState& state, ClassId cls, GearSlot slot) {
    const int chosen = state.shown[size_t(cls)][size_t(slot)];
    if (chosen != OWN_LOOK) return chosen;
    const int worn = state.worn[size_t(cls)][size_t(slot)];
    return worn == NO_ITEM ? WARDROBE_LOOK : definition(worn).appearance;
}

int CosmeticAppearanceManager::embellishment(const EquipmentState& state, ClassId cls, GearSlot slot) {
    const int look = shown(state, cls, slot);
    if (look == WARDROBE_LOOK) return 0;
    const int level = std::max<int>(0, state.levels[size_t(look)]);
    const auto& steps = legendaryCatalog().balance.embellishAt;
    return int(std::count_if(steps.begin(), steps.end(), [&](int from) { return level >= from; }));
}

bool EquipmentManager::owns(int item) const { return knownItem(item) && state_.levels[size_t(item)] >= 0; }

int EquipmentManager::ownedOf(int set) const {
    const auto& items = legendaryCatalog().sets[size_t(set)].items;
    return int(std::count_if(items.begin(), items.end(), [&](int item) { return owns(item); }));
}

std::array<EquipmentInstance, size_t(GEAR_SLOTS)> EquipmentManager::worn(ClassId cls) const {
    std::array<EquipmentInstance, size_t(GEAR_SLOTS)> out;
    for (size_t s = 0; s < out.size(); ++s)
        if (const int item = state_.worn[size_t(cls)][s]; owns(item)) out[s] = {item, level(item)};
    return out;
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
    state_.levels[size_t(item)] = 0;
    state_.looks.set(size_t(definition(item).appearance));
    return true;
}

EquipmentAnswer EquipmentManager::check(const EquipmentRequest& q, int heroLevel, int coins) const {
    if (size_t(q.cls) >= size_t(CLASS_COUNT) || size_t(q.slot) >= size_t(GEAR_SLOTS)) return EquipmentAnswer::WrongSlot;
    if (q.kind == EquipmentRequest::Kind::Appearance) {
        EquipmentState trial = state_;
        return CosmeticAppearanceManager::choose(trial, q.cls, q.slot, q.item);
    }
    const int worn = state_.worn[size_t(q.cls)][size_t(q.slot)];
    if (q.kind == EquipmentRequest::Kind::Unequip) return worn == NO_ITEM ? EquipmentAnswer::AlreadyDone : EquipmentAnswer::Granted;
    if (!knownItem(q.item)) return EquipmentAnswer::UnknownItem;
    const ItemDefinition& item = definition(q.item);
    switch (q.kind) {
        case EquipmentRequest::Kind::Exchange:
            if (owns(q.item)) return EquipmentAnswer::AlreadyDone;
            return materials(item.collection) >= legendaryCatalog().exchangePrice(item) ? EquipmentAnswer::Granted : EquipmentAnswer::NoMaterials;
        case EquipmentRequest::Kind::Upgrade: {
            if (!owns(q.item)) return EquipmentAnswer::NotOwned;
            const UpgradePreview next = EquipmentUpgradeSystem::preview(state_, q.item);
            if (!next.possible) return EquipmentAnswer::HighestLevel;
            if (materials(item.collection) < next.cost.materials) return EquipmentAnswer::NoMaterials;
            return coins >= next.cost.coins ? EquipmentAnswer::Granted : EquipmentAnswer::NoCoins;
        }
        default: break;
    }
    if (!owns(q.item)) return EquipmentAnswer::NotOwned;
    if (item.cls != q.cls) return EquipmentAnswer::WrongClass;
    if (item.slot != q.slot) return EquipmentAnswer::WrongSlot;
    if (heroLevel < item.requiredLevel) return EquipmentAnswer::LevelTooLow;
    return worn == q.item ? EquipmentAnswer::AlreadyDone : EquipmentAnswer::Granted;
}

EquipmentAnswer EquipmentManager::apply(const EquipmentRequest& q, int heroLevel, int& coins) {
    const EquipmentAnswer answer = check(q, heroLevel, coins);
    if (answer != EquipmentAnswer::Granted) return answer;
    switch (q.kind) {
        case EquipmentRequest::Kind::Equip: state_.worn[size_t(q.cls)][size_t(q.slot)] = q.item; break;
        case EquipmentRequest::Kind::Unequip: state_.worn[size_t(q.cls)][size_t(q.slot)] = NO_ITEM; break;
        case EquipmentRequest::Kind::Appearance: return CosmeticAppearanceManager::choose(state_, q.cls, q.slot, q.item);
        case EquipmentRequest::Kind::Exchange:
            addMaterials(definition(q.item).collection, -legendaryCatalog().exchangePrice(definition(q.item)));
            acquire(q.item);
            break;
        case EquipmentRequest::Kind::Upgrade: {
            const UpgradeCost cost = EquipmentUpgradeSystem::preview(state_, q.item).cost;
            addMaterials(definition(q.item).collection, -cost.materials);
            coins -= cost.coins;
            ++state_.levels[size_t(q.item)];
            break;
        }
    }
    return answer;
}

void CharacterEquipmentPersistence::store(const EquipmentState& state, SaveGame& save) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    for (const ItemDefinition& item : catalog.items) {
        const size_t i = size_t(item.index);
        if (state.levels[i] >= 0) save.legendary[item.id] = state.levels[i];
        else save.legendary.erase(item.id);
        const std::string& look = catalog.appearances[i].id;
        if (state.looks.test(i)) save.looks.insert(look);
        else save.looks.erase(look);
    }
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) save.materials[catalog.collections[size_t(c)].material] = state.materials[size_t(c)];
    save.worn.clear();
    for (int cls = 0; cls < CLASS_COUNT; ++cls)
        for (int s = 0; s < GEAR_SLOTS; ++s) {
            const int worn = state.worn[size_t(cls)][size_t(s)], shown = state.shown[size_t(cls)][size_t(s)];
            if (worn == NO_ITEM && shown == OWN_LOOK) continue;
            SavedGear gear{cls, s, {}, {}};
            if (worn != NO_ITEM) gear.item = catalog.items[size_t(worn)].id;
            if (shown == WARDROBE_LOOK) gear.look = WARDROBE_NAME;
            else if (shown != OWN_LOOK) gear.look = catalog.appearances[size_t(shown)].id;
            save.worn.push_back(gear);
        }
}

EquipmentState CharacterEquipmentPersistence::restore(const SaveGame& save) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    EquipmentState state;
    for (const ItemDefinition& item : catalog.items) {
        const size_t i = size_t(item.index);
        if (const auto owned = save.legendary.find(item.id); owned != save.legendary.end()) state.levels[i] = int8_t(std::clamp(owned->second, 0, LEGENDARY_LEVELS - 1));
        if (state.levels[i] >= 0 || save.looks.contains(catalog.appearances[i].id)) state.looks.set(i);
    }
    for (int c = 0; c < BOSS_COLLECTIONS; ++c)
        if (const auto owned = save.materials.find(catalog.collections[size_t(c)].material); owned != save.materials.end())
            state.materials[size_t(c)] = std::clamp(owned->second, 0, MOST_MATERIALS);
    for (const SavedGear& gear : save.worn) {
        const ClassId cls = ClassId(gear.cls);
        const GearSlot slot = GearSlot(gear.slot);
        const ItemDefinition* item = catalog.item(gear.item);
        if (item && item->cls == cls && item->slot == slot && state.levels[size_t(item->index)] >= 0) state.worn[size_t(cls)][size_t(slot)] = item->index;
        if (gear.look == WARDROBE_NAME) CosmeticAppearanceManager::choose(state, cls, slot, WARDROBE_LOOK);
        else if (!gear.look.empty()) CosmeticAppearanceManager::choose(state, cls, slot, indexOfId(catalog.appearances, gear.look));
    }
    return state;
}

}

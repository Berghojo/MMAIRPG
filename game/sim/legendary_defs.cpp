#include "game/sim/legendary_defs.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <stdexcept>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"

namespace game {
using mm::JsonVal;

namespace {
constexpr const char* COLLECTION_FILES[BOSS_COLLECTIONS] = {"erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss"};
constexpr int FIRST_GEAR_ABILITY = 128;
constexpr float LARGEST_GAIN = 100;
constexpr float SHARE_TOLERANCE = 0.001f;
constexpr uint64_t FNV_OFFSET = 14695981039346656037ull;
constexpr uint64_t FNV_PRIME = 1099511628211ull;

const NameTable<ClassId> CLASSES{{"bollwerk", ClassId::Bollwerk}, {"feldscher", ClassId::Feldscher}, {"klinge", ClassId::Klinge}, {"schuetze", ClassId::Schuetze}};
const NameTable<GearSlot> SLOTS{{"head", GearSlot::Head}, {"shoulders", GearSlot::Shoulders}, {"top", GearSlot::Top},
                                {"legs", GearSlot::Legs}, {"feet", GearSlot::Feet},           {"weapon", GearSlot::Weapon}};
const NameTable<GearStat> STATS{{"damage", GearStat::Damage}, {"healing", GearStat::Healing},   {"health", GearStat::Health}, {"armour", GearStat::Armour},
                                {"crit", GearStat::Crit},     {"recovery", GearStat::Recovery}, {"speed", GearStat::Speed},   {"energy", GearStat::Energy}};
const NameTable<ChargeSource> SOURCES{{"hit", ChargeSource::Hit}, {"kill", ChargeSource::Kill}, {"cast", ChargeSource::Cast}, {"heal", ChargeSource::Heal},
                                      {"hurt", ChargeSource::Hurt}, {"travel", ChargeSource::Travel}, {"time", ChargeSource::Time}};
const NameTable<bool> RELEASES{{"cast", false}, {"pulse", true}};

void refuseOtherKeys(const JsonReader& in, const std::set<std::string>& known) {
    for (const auto& [key, value] : in.json().obj)
        if (!known.contains(key)) in.complain("unbekanntes Feld '" + key + "'");
}

/** Gear adds to an ability and never takes anything from it: what a rank set, moved or replaced stays as it is. */
void readModifier(const JsonReader& in, const std::string& id, int source, AbilityModifier& m) {
    m.id = id;
    m.direction = source;
    for (const JsonReader& o : in.list("operations")) {
        ModifierOperation operation = readAbilityOperation(o);
        if (operation.op != ModifierOp::Trigger) o.complain("legendaere Wirkungen duerfen nur Ausloeser hinzufuegen");
        operation.trigger.source = source;
        m.operations.push_back(operation);
    }
    if (m.operations.empty()) in.complain("braucht mindestens eine Wirkung");
    if (in.has("visual")) readAbilityLook(in.child("visual"), m);
}

ChargedEffect readCharged(const JsonReader& in, const std::string& id, AbilityId ability) {
    refuseOtherKeys(in, {"name", "text", "gain", "release", "below", "operations", "visual"});
    ChargedEffect e;
    e.name = in.text("name", true);
    e.text = in.text("text", true);
    e.ability = ability;
    in.choice("release", e.pulse, RELEASES, true);
    in.number("below", e.below, 0.05f, 1);
    for (const JsonReader& g : in.list("gain")) {
        ChargeSource source = ChargeSource::Hit;
        g.choice("on", source, SOURCES, true);
        g.number("amount", e.gain[size_t(source)], 0.1f, LARGEST_GAIN, true);
    }
    if (std::all_of(e.gain.begin(), e.gain.end(), [](float g) { return g <= 0; })) in.complain("braucht mindestens eine Ladequelle");
    readModifier(in, id, WEAPON_SOURCE, e.modifier);
    if (e.pulse)
        for (const ModifierOperation& o : e.modifier.operations)
            if (o.trigger.on != TriggerEvent::Start) in.complain("eine Entladung kennt nur den Ausloeser 'start'");
    return e;
}

SetBonus readBonus(const JsonReader& in, const std::string& set, ClassId cls) {
    refuseOtherKeys(in, {"ability", "name", "text", "operations", "visual"});
    SetBonus b;
    b.name = in.text("name", true);
    b.text = in.text("text", true);
    const std::string wanted = in.text("ability", true);
    const AbilityDefinition* ability = abilityLibrary().find(wanted);
    if (!ability || ability->classIndex != int(cls)) in.complain("'" + wanted + "' ist keine Faehigkeit dieser Klasse");
    else b.ability = ability->base.id, b.abilitySlot = ability->slot;
    readModifier(in, set + ".bonus", SET_SOURCE, b.modifier);
    return b;
}

void addItem(LegendaryCatalog& catalog, EquipmentSetDefinition& set, const JsonReader& in, GearSlot slot, const std::string& id) {
    const BossCollection& collection = catalog.collections[size_t(set.collection)];
    ItemDefinition item;
    item.index = item.appearance = int(catalog.items.size());
    item.id = id;
    item.name = in.text("name", true);
    item.lore = in.text("lore");
    if (item.lore.empty()) item.lore = set.lore;
    item.offhand = in.text("offhand");
    item.description = std::string(gearSlotName(slot)) + " aus dem Satz " + set.name;
    item.source = "Weltboss: " + collection.boss;
    item.set = set.index;
    item.collection = set.collection;
    item.cls = set.cls;
    item.slot = slot;
    item.requiredLevel = catalog.balance.requiredLevel;
    item.itemLevel = catalog.balance.itemLevel;
    item.primary = catalog.balance.classPrimary[size_t(set.cls)];
    item.secondary = collection.focus[size_t(slot) % collection.focus.size()];
    item.modifier = slot == GearSlot::Weapon ? set.trait.modifier.id : set.bonus.modifier.id;
    set.items[size_t(slot)] = item.index;
    AppearanceDefinition look;
    look.id = id + ".look";
    look.name = item.name;
    look.model = collection.id + "_" + std::string(CLASSES[size_t(set.cls)].first) + "_" + SLOTS[size_t(slot)].first;
    look.icon = id;
    look.collection = set.collection;
    look.cls = set.cls;
    look.slot = slot;
    catalog.appearances.push_back(look);
    catalog.items.push_back(item);
}

void readSet(const JsonReader& in, LegendaryCatalog& catalog, int collection) {
    refuseOtherKeys(in, {"class", "id", "name", "lore", "visual", "pieces", "bonus", "weapon"});
    EquipmentSetDefinition set;
    set.index = int(catalog.sets.size());
    set.collection = collection;
    in.choice("class", set.cls, CLASSES, true);
    set.id = in.text("id", true);
    set.name = in.text("name", true);
    set.lore = in.text("lore", true);
    set.visual = in.text("visual", true);
    set.bonus = readBonus(in.child("bonus"), set.id, set.cls);
    const JsonReader weapon = in.child("weapon"), pieces = in.child("pieces");
    refuseOtherKeys(weapon, {"id", "name", "offhand", "lore", "trait"});
    const std::string weaponId = weapon.text("id", true);
    set.trait = readCharged(weapon.child("trait"), weaponId + ".trait", traitAbility(set.index));
    for (int s = 0; s < SET_PIECES; ++s) {
        const JsonReader piece = pieces.child(SLOTS[size_t(s)].first);
        refuseOtherKeys(piece, {"name", "lore"});
        addItem(catalog, set, piece, GearSlot(s), set.id + "." + SLOTS[size_t(s)].first);
    }
    addItem(catalog, set, weapon, GearSlot::Weapon, weaponId);
    catalog.sets.push_back(set);
}

MapId mapOf(const JsonReader& in) {
    const std::string key = in.text("map", true);
    for (int m = 0; m < int(MapId::Count); ++m)
        if (key == mapInfo(MapId(m)).key) return MapId(m);
    in.complain("'map': unbekannte Karte '" + key + "'");
    return MapId::Innenstadt;
}

void readCollection(const JsonReader& in, LegendaryCatalog& catalog, int index) {
    refuseOtherKeys(in, {"id", "name", "boss", "map", "colour", "metal", "cloth", "focus", "lore", "material", "passive", "sets"});
    BossCollection c;
    c.id = in.text("id", true);
    c.name = in.text("name", true);
    c.boss = in.text("boss", true);
    c.lore = in.text("lore", true);
    c.map = mapOf(in);
    in.colour("colour", c.colour);
    in.colour("metal", c.metal);
    in.colour("cloth", c.cloth);
    const JsonReader material = in.child("material");
    c.material = material.text("id", true);
    c.materialName = material.text("name", true);
    c.materialLore = material.text("lore", true);
    const JsonVal* focus = in.json().get("focus");
    if (!focus || focus->arr.size() != c.focus.size()) in.complain("'focus' braucht zwei Werte");
    else
        for (size_t k = 0; k < c.focus.size(); ++k) {
            const auto known = std::find_if(STATS.begin(), STATS.end(), [&](const auto& s) { return focus->arr[k].asStr() == s.first; });
            if (known == STATS.end()) in.complain("'focus': unbekannter Wert '" + focus->arr[k].asStr() + "'");
            else c.focus[k] = known->second;
        }
    c.passive = readCharged(in.child("passive"), c.id + ".passive", passiveAbility(index));
    catalog.collections.push_back(c);
    const std::vector<JsonReader> sets = in.list("sets");
    if (sets.size() != size_t(CLASS_COUNT)) return in.complain("braucht genau einen Satz je Klasse");
    for (int cls = 0; cls < CLASS_COUNT; ++cls) {
        const auto own = std::find_if(sets.begin(), sets.end(), [&](const JsonReader& s) { return s.text("class") == CLASSES[size_t(cls)].first; });
        if (own == sets.end()) in.complain(std::string("kein Satz fuer ") + CLASSES[size_t(cls)].first);
        else readSet(*own, catalog, index);
    }
}

LootTier readTier(const JsonReader& in) {
    refuseOtherKeys(in, {"materials", "chance"});
    LootTier t;
    in.whole("materials", t.materials, 0, 1000, true);
    in.number("chance", t.chance, 0, 1, true);
    return t;
}

void readUpgrades(const JsonReader& in, LegendaryBalance& b) {
    const std::vector<JsonReader> steps = in.list("upgrades");
    if (steps.size() != b.upgrades.size()) return in.complain("'upgrades' braucht fuenf Stufen");
    for (size_t k = 0; k < steps.size(); ++k) {
        steps[k].whole("materials", b.upgrades[k].materials, 0, 10000, true);
        steps[k].whole("coins", b.upgrades[k].coins, 0, 1000000, true);
        if (k > 0 && b.upgrades[k].materials < b.upgrades[k - 1].materials) steps[k].complain("eine hoehere Stufe darf nicht billiger sein");
    }
}

template <size_t N>
void readWholes(const JsonReader& in, const char* key, std::array<int, N>& out, int low, int high) {
    const JsonVal* list = in.json().get(key);
    if (!list || list->arr.size() != N) return in.complain(std::string("'") + key + "' hat die falsche Laenge");
    for (size_t k = 0; k < N; ++k) {
        out[k] = list->arr[k].asInt(-1);
        if (out[k] < low || out[k] > high || (k > 0 && out[k] <= out[k - 1])) in.complain(std::string("'") + key + "' muss aufsteigend zwischen " + std::to_string(low) + " und " + std::to_string(high) + " liegen");
    }
}

void readLegendaryBalance(const JsonReader& in, LegendaryBalance& b) {
    refuseOtherKeys(in, {"requiredLevel", "itemLevel", "itemLevelPerUpgrade", "setPieces", "slotBudget", "budgetPerUpgrade", "effectPerUpgrade", "shares", "perPoint",
                         "classPrimary", "upgrades", "embellishAt", "exchange", "duplicateMaterials", "loot", "variety", "ownClassShare", "event"});
    in.whole("requiredLevel", b.requiredLevel, 1, 1000, true);
    in.whole("itemLevel", b.itemLevel, 1, 10000, true);
    in.whole("itemLevelPerUpgrade", b.itemLevelPerUpgrade, 1, 1000, true);
    in.number("budgetPerUpgrade", b.budgetPerUpgrade, 0, 1, true);
    in.number("effectPerUpgrade", b.effectPerUpgrade, 0, 0.2f, true);
    readWholes(in, "setPieces", b.setPieces, 1, SET_PIECES);
    readWholes(in, "embellishAt", b.embellishAt, 1, LEGENDARY_LEVELS - 1);
    const JsonReader slots = in.child("slotBudget"), points = in.child("perPoint"), primary = in.child("classPrimary"), shares = in.child("shares");
    for (const auto& [name, slot] : SLOTS) slots.number(name, b.slotBudget[size_t(slot)], 0, 100, true);
    for (const auto& [name, stat] : STATS) points.number(name, b.perPoint[size_t(stat)], 0, 1000, true);
    for (const auto& [name, cls] : CLASSES) primary.choice(name, b.classPrimary[size_t(cls)], STATS, true);
    shares.number("primary", b.primaryShare, 0, 1, true);
    shares.number("secondary", b.secondaryShare, 0, 1, true);
    shares.number("armour", b.armourShare, 0, 1, true);
    if (std::abs(b.primaryShare + b.secondaryShare + b.armourShare - 1.0f) > SHARE_TOLERANCE) shares.complain("die Anteile muessen zusammen 1 ergeben");
    readUpgrades(in, b);
    const JsonReader exchange = in.child("exchange"), loot = in.child("loot"), variety = in.child("variety"), event = in.child("event");
    exchange.whole("armour", b.exchangeArmour, 1, 10000, true);
    exchange.whole("weapon", b.exchangeWeapon, 1, 10000, true);
    in.whole("duplicateMaterials", b.duplicateMaterials, 0, 10000, true);
    if (b.duplicateMaterials >= std::min(b.exchangeArmour, b.exchangeWeapon)) in.complain("doppelte Stuecke duerfen nicht mehr bringen, als der Tausch kostet");
    b.bronze = readTier(loot.child("bronze"));
    b.silver = readTier(loot.child("silver"));
    b.gold = readTier(loot.child("gold"));
    variety.whole("kinds", b.varietyKinds, 1, CONTRIBUTION_KINDS, true);
    variety.whole("materials", b.varietyMaterials, 0, 1000, true);
    in.number("ownClassShare", b.ownClassShare, 0, 1, true);
    event.whole("preparation", b.eventMaterials[size_t(DistrictPhase::Escalation)], 0, 100, true);
    event.whole("route", b.eventMaterials[size_t(DistrictPhase::Encounter)], 0, 100, true);
    event.whole("aftermath", b.eventMaterials[size_t(DistrictPhase::Aftermath)], 0, 100, true);
    event.whole("reconstruction", b.eventMaterials[size_t(DistrictPhase::Reconstruction)], 0, 100, true);
}

bool parseInto(const std::string& path, LegendaryCatalog& catalog, JsonVal& out, std::vector<std::string>& problems) {
    std::ifstream file(path, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    for (const char c : text) catalog.fingerprint = (catalog.fingerprint ^ uint8_t(c)) * FNV_PRIME;
    if (!text.empty() && mm::parseJson(text, out) && out.kind == JsonVal::Obj) return true;
    problems.push_back(path + ": fehlt oder ist kein gueltiges JSON");
    return false;
}

void refuseDuplicateIds(const LegendaryCatalog& catalog, std::vector<std::string>& problems) {
    std::set<std::string> ids;
    const auto claim = [&](const std::string& id) {
        if (!ids.insert(id).second) problems.push_back(id + ": doppelt vergeben");
    };
    for (const BossCollection& c : catalog.collections) claim(c.id), claim(c.material);
    for (const EquipmentSetDefinition& s : catalog.sets) claim(s.id);
    for (const ItemDefinition& i : catalog.items) claim(i.id);
}

GearModifier strengthened(const AbilityModifier& modifier, GearMark mark) {
    const LegendaryCatalog& catalog = legendaryCatalog();
    return {&modifier, catalog.collections[size_t(mark.collection())].colour, catalog.effectStrength(mark.level())};
}

std::string plainNumber(float value, const char* format) {
    char text[32];
    std::snprintf(text, sizeof text, format, double(value));
    std::string out = text;
    std::replace(out.begin(), out.end(), '.', ',');
    return out;
}

std::string chargedText(const ChargedEffect& effect, int collection, int level) {
    AbilityBuild build;
    build.weapon = GearMark::of(collection, level);
    return modifierTooltip(composedAbility(effect.ability, build), effect.modifier, effect.text);
}
}  // namespace

const char* gearSlotName(GearSlot slot) {
    constexpr const char* NAMES[GEAR_SLOTS] = {"Kopfbedeckung", "Schultern", "Oberteil mit Handschuhen", "Beinkleid", "Stiefel", "Waffe"};
    return NAMES[size_t(slot)];
}

EquipSlot equipSlotOf(GearSlot slot) {
    constexpr EquipSlot WORN[GEAR_SLOTS] = {EQ_HEAD, EQ_SHOULDERS, EQ_TOP, EQ_TROUSERS, EQ_SHOES, EQ_WEAPON};
    return WORN[size_t(slot)];
}

const char* gearStatName(GearStat stat) {
    constexpr const char* NAMES[GEAR_STATS] = {"Schaden", "Heilung", "Gesundheit", "Ruestung", "Kritische Treffer", "Abklingtempo", "Lauftempo", "Energie"};
    return NAMES[size_t(stat)];
}

std::string gearStatText(GearStat stat, float value) {
    const bool absolute = stat == GearStat::Health || stat == GearStat::Armour || stat == GearStat::Energy;
    return (value < 0 ? "-" : "+") + plainNumber(std::abs(absolute ? value : value * 100.0f), absolute ? "%.0f" : "%.1f") + (absolute ? " " : " % ") + gearStatName(stat);
}

AbilityId passiveAbility(int collection) { return AbilityId(FIRST_GEAR_ABILITY + collection); }
AbilityId traitAbility(int set) { return AbilityId(FIRST_GEAR_ABILITY + BOSS_COLLECTIONS + set); }
bool isGearAbility(AbilityId id) { return int(id) >= FIRST_GEAR_ABILITY && int(id) < FIRST_GEAR_ABILITY + GEAR_ABILITIES; }

const ItemDefinition* LegendaryCatalog::item(const std::string& id) const { return item(indexOfId(items, id)); }

const BossCollection* LegendaryCatalog::collectionOf(MapId map) const {
    const auto found = std::find_if(collections.begin(), collections.end(), [&](const BossCollection& c) { return c.map == map; });
    return found == collections.end() ? nullptr : &*found;
}

int LegendaryCatalog::collectionIndex(const std::string& material) const {
    const auto found = std::find_if(collections.begin(), collections.end(), [&](const BossCollection& c) { return c.material == material; });
    return found == collections.end() ? -1 : int(found - collections.begin());
}

GearStats LegendaryCatalog::stats(const ItemDefinition& item, int level) const {
    const float budget = balance.slotBudget[size_t(item.slot)] * (1.0f + balance.budgetPerUpgrade * float(level));
    GearStats out{};
    const auto spend = [&](GearStat stat, float share) { out[size_t(stat)] += budget * share * balance.perPoint[size_t(stat)]; };
    spend(item.primary, balance.primaryShare);
    spend(item.secondary, balance.secondaryShare);
    spend(item.slot == GearSlot::Weapon ? item.primary : GearStat::Armour, balance.armourShare);
    return out;
}

int LegendaryCatalog::itemLevel(const ItemDefinition& item, int level) const { return item.itemLevel + balance.itemLevelPerUpgrade * level; }

LegendaryCatalog loadLegendaryCatalog(const std::string& directory, std::vector<std::string>& problems) {
    LegendaryCatalog catalog;
    catalog.fingerprint = FNV_OFFSET;
    const std::string balancePath = directory + "/balance.json";
    if (JsonVal balance; parseInto(balancePath, catalog, balance, problems)) readLegendaryBalance(JsonReader(balance, balancePath, problems), catalog.balance);
    for (int c = 0; c < BOSS_COLLECTIONS; ++c) {
        const std::string path = directory + "/" + COLLECTION_FILES[c] + ".json";
        if (JsonVal json; parseInto(path, catalog, json, problems)) readCollection(JsonReader(json, path, problems), catalog, c);
    }
    if (catalog.sets.size() != size_t(LEGENDARY_SETS) && problems.empty()) problems.push_back(directory + ": es fehlen Saetze");
    refuseDuplicateIds(catalog, problems);
    return catalog;
}

const LegendaryCatalog& legendaryCatalog() {
    static const LegendaryCatalog catalog = [] {
        std::vector<std::string> problems;
        LegendaryCatalog loaded = loadLegendaryCatalog(resolveAssetDir("legendary"), problems);
        if (problems.empty()) return loaded;
        std::string message = "Die legendaere Ausruestung laesst sich nicht laden:";
        for (const std::string& p : problems) message += "\n  " + p;
        throw std::runtime_error(message);
    }();
    return catalog;
}

std::vector<GearModifier> legendaryModifiers(AbilityId ability, AbilityBuild build) {
    std::vector<GearModifier> gear;
    const AbilityDefinition* definition = build.geared() && build.valid() ? abilityLibrary().find(ability) : nullptr;
    if (!definition) return gear;
    const ClassId cls = ClassId(definition->classIndex);
    if (build.weapon) gear.push_back(strengthened(legendaryCatalog().set(build.weapon.collection(), cls).trait.modifier, build.weapon));
    if (!build.set) return gear;
    if (const SetBonus& bonus = legendaryCatalog().set(build.set.collection(), cls).bonus; bonus.ability == ability) gear.push_back(strengthened(bonus.modifier, build.set));
    return gear;
}

std::vector<GearModifier> gearAbilityModifiers(AbilityId id, AbilityBuild build) {
    if (!isGearAbility(id) || !build.weapon || !build.valid()) return {};
    const int index = int(id) - FIRST_GEAR_ABILITY;
    const LegendaryCatalog& catalog = legendaryCatalog();
    const ChargedEffect& effect = index < BOSS_COLLECTIONS ? catalog.collections[size_t(index)].passive : catalog.sets[size_t(index - BOSS_COLLECTIONS)].trait;
    return {strengthened(effect.modifier, build.weapon)};
}

std::string passiveText(int collection, int level) { return chargedText(legendaryCatalog().collections[size_t(collection)].passive, collection, level); }

std::string traitText(const EquipmentSetDefinition& set, int level) { return chargedText(set.trait, set.collection, level); }

std::string bonusText(const EquipmentSetDefinition& set, int level, AbilityBuild ranks) {
    AbilityBuild build = ranks.ranksOnly();
    build.set = GearMark::of(set.collection, level);
    return modifierTooltip(composedAbility(set.bonus.ability, build), set.bonus.modifier, set.bonus.text);
}

}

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
constexpr const char* COLLECTION_FILES[BOSS_COLLECTIONS] = {"erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss", "finsternis"};
constexpr const char* EVERY_MAP = "ueberall";
constexpr uint64_t FNV_OFFSET = 14695981039346656037ull;
constexpr uint64_t FNV_PRIME = 1099511628211ull;

const NameTable<ClassId> CLASSES{{"bollwerk", ClassId::Bollwerk}, {"feldscher", ClassId::Feldscher}, {"klinge", ClassId::Klinge}, {"schuetze", ClassId::Schuetze}};
const NameTable<GearSlot> SLOTS{{"head", GearSlot::Head}, {"shoulders", GearSlot::Shoulders}, {"top", GearSlot::Top},
                                {"legs", GearSlot::Legs}, {"feet", GearSlot::Feet},           {"weapon", GearSlot::Weapon}};

void refuseOtherKeys(const JsonReader& in, const std::set<std::string>& known) {
    for (const auto& [key, value] : in.json().obj)
        if (!known.contains(key)) in.complain("unbekanntes Feld '" + key + "'");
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
    item.source = collection.everywhere ? collection.boss : "Weltboss: " + collection.boss;
    item.set = set.index;
    item.collection = set.collection;
    item.cls = set.cls;
    item.slot = slot;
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
    refuseOtherKeys(in, {"class", "id", "name", "lore", "visual", "pieces", "weapon"});
    EquipmentSetDefinition set;
    set.index = int(catalog.sets.size());
    set.collection = collection;
    in.choice("class", set.cls, CLASSES, true);
    set.id = in.text("id", true);
    set.name = in.text("name", true);
    set.lore = in.text("lore", true);
    set.visual = in.text("visual", true);
    const JsonReader weapon = in.child("weapon"), pieces = in.child("pieces");
    refuseOtherKeys(weapon, {"id", "name", "offhand", "lore"});
    const std::string weaponId = weapon.text("id", true);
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
    refuseOtherKeys(in, {"id", "name", "boss", "map", "colour", "metal", "cloth", "lore", "material", "sets"});
    BossCollection c;
    c.id = in.text("id", true);
    c.name = in.text("name", true);
    c.boss = in.text("boss", true);
    c.lore = in.text("lore", true);
    c.everywhere = in.text("map") == EVERY_MAP;
    if (!c.everywhere) c.map = mapOf(in);
    in.colour("colour", c.colour);
    in.colour("metal", c.metal);
    in.colour("cloth", c.cloth);
    const JsonReader material = in.child("material");
    c.material = material.text("id", true);
    c.materialName = material.text("name", true);
    c.materialLore = material.text("lore", true);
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

void readLegendaryBalance(const JsonReader& in, LegendaryBalance& b) {
    refuseOtherKeys(in, {"exchange", "duplicateMaterials", "loot", "variety", "rare", "ownClassShare", "event"});
    const JsonReader exchange = in.child("exchange"), loot = in.child("loot"), variety = in.child("variety"), rare = in.child("rare"), event = in.child("event");
    exchange.whole("armour", b.exchangeArmour, 1, 10000, true);
    exchange.whole("weapon", b.exchangeWeapon, 1, 10000, true);
    in.whole("duplicateMaterials", b.duplicateMaterials, 0, 10000, true);
    if (b.duplicateMaterials >= std::min(b.exchangeArmour, b.exchangeWeapon)) in.complain("doppelte Stuecke duerfen nicht mehr bringen, als der Tausch kostet");
    b.bronze = readTier(loot.child("bronze"));
    b.silver = readTier(loot.child("silver"));
    b.gold = readTier(loot.child("gold"));
    variety.whole("kinds", b.varietyKinds, 1, CONTRIBUTION_KINDS, true);
    variety.whole("materials", b.varietyMaterials, 0, 1000, true);
    refuseOtherKeys(rare, {"materials", "silver", "gold"});
    rare.whole("materials", b.rareMaterials, 0, 1000, true);
    rare.number("silver", b.rareSilver, 0, 1, true);
    rare.number("gold", b.rareGold, 0, 1, true);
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
}  // namespace

const char* gearSlotName(GearSlot slot) {
    constexpr const char* NAMES[GEAR_SLOTS] = {"Kopfbedeckung", "Schultern", "Oberteil mit Handschuhen", "Beinkleid", "Stiefel", "Waffe"};
    return NAMES[size_t(slot)];
}

EquipSlot equipSlotOf(GearSlot slot) {
    constexpr EquipSlot WORN[GEAR_SLOTS] = {EQ_HEAD, EQ_SHOULDERS, EQ_TOP, EQ_TROUSERS, EQ_SHOES, EQ_WEAPON};
    return WORN[size_t(slot)];
}

const ItemDefinition* LegendaryCatalog::item(const std::string& id) const { return item(indexOfId(items, id)); }

const BossCollection* LegendaryCatalog::collectionOf(MapId map) const {
    const auto found = std::find_if(collections.begin(), collections.end(), [&](const BossCollection& c) { return !c.everywhere && c.map == map; });
    return found == collections.end() ? nullptr : &*found;
}

int LegendaryCatalog::collectionIndex(const std::string& material) const {
    const auto found = std::find_if(collections.begin(), collections.end(), [&](const BossCollection& c) { return c.material == material; });
    return found == collections.end() ? -1 : int(found - collections.begin());
}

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

}

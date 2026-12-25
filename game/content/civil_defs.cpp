#include "game/content/civil_defs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"

namespace game {
namespace {

using mm::JsonVal;
using Colours = std::vector<std::pair<std::string, mm::Vec3>>;

constexpr const char* NONE_ID = "none";
constexpr float MAX_WEIGHT = 1000.0f;

const NameTable<CivilLayer> LAYERS{{"legs", CivilLayer::Legs},           {"shirt", CivilLayer::Shirt},
                                   {"footwear", CivilLayer::Footwear},   {"waistcoat", CivilLayer::Waistcoat},
                                   {"jacket", CivilLayer::Jacket},       {"apron", CivilLayer::Apron},
                                   {"belt", CivilLayer::Belt},           {"gloves", CivilLayer::Gloves},
                                   {"neck", CivilLayer::Neck},           {"bag", CivilLayer::Bag},
                                   {"head", CivilLayer::Head}};
const NameTable<BodyRegion> REGIONS{{"torso", REGION_TORSO}, {"upper_arms", REGION_UPPER_ARMS}, {"forearms", REGION_FOREARMS},
                                    {"hands", REGION_HANDS}, {"hips", REGION_HIPS},             {"thighs", REGION_THIGHS},
                                    {"shins", REGION_SHINS}, {"feet", REGION_FEET}};
const NameTable<Species> SPECIES_IDS{{"human", Species::Human},     {"elf", Species::Elf},
                                     {"dwarf", Species::Dwarf},     {"ratfolk", Species::Ratfolk},
                                     {"automaton", Species::Automaton}};
const NameTable<Sex> SEX_IDS{{"m", Sex::Male}, {"w", Sex::Female}};
const NameTable<WorldPhase> PHASE_IDS{{"normal", WorldPhase::Normal},       {"awakening", WorldPhase::Awakening},
                                      {"encounter", WorldPhase::Encounter}, {"aftermath", WorldPhase::Aftermath},
                                      {"reconstruction", WorldPhase::Reconstruction}, {"restored", WorldPhase::Restored}};
const NameTable<int> ROLE_IDS{{"worker", 0}, {"vendor", 1},   {"lamplighter", 2}, {"guard", 3},
                              {"beggar", 4}, {"loiterer", 5}, {"urchin", 6},      {"porter", 7}};
const NameTable<Hair> HAIR_FALLBACKS{
    {"bald", Hair::Bald},         {"cropped", Hair::Cropped},   {"swept_back", Hair::SweptBack}, {"mohawk", Hair::Mohawk},
    {"long", Hair::Long},         {"braid", Hair::Braid},       {"topknot", Hair::Topknot},      {"bun", Hair::Bun},
    {"ponytail", Hair::Ponytail}, {"undercut", Hair::Undercut}, {"side_part", Hair::SidePart},   {"curls", Hair::Curls},
    {"choppy", Hair::Choppy},     {"bob", Hair::Bob},           {"tied", Hair::Tied}};
const NameTable<FacialHair> BEARD_FALLBACKS{{"none", FacialHair::None},           {"chops", FacialHair::MuttonChops},
                                            {"full", FacialHair::FullBeard},      {"goatee", FacialHair::Goatee},
                                            {"moustache", FacialHair::Moustache}, {"stubble", FacialHair::Stubble},
                                            {"short", FacialHair::ShortBeard},    {"groomed", FacialHair::GroomedBeard},
                                            {"braided", FacialHair::BraidedBeard}};

template <typename Enum>
const char* idIn(Enum value, const NameTable<Enum>& table) {
    for (const auto& [name, known] : table)
        if (known == value) return name;
    return table.front().first;
}

template <typename Enum>
bool valueOf(const std::string& name, const NameTable<Enum>& table, Enum& out) {
    for (const auto& [known, value] : table)
        if (name == known) {
            out = value;
            return true;
        }
    return false;
}

std::vector<std::string> strings(const JsonReader& r, const char* key) {
    std::vector<std::string> out;
    const JsonVal* v = r.json().get(key);
    if (!v) return out;
    if (v->kind != JsonVal::Arr) {
        r.complain(std::string("'") + key + "' muss eine Liste sein");
        return out;
    }
    for (const JsonVal& entry : v->arr) {
        if (entry.kind != JsonVal::Str) r.complain(std::string("'") + key + "' darf nur Texte enthalten");
        out.push_back(entry.asStr());
    }
    return out;
}

template <typename Enum>
int bitsOf(const JsonReader& r, const char* key, const NameTable<Enum>& table, bool valuesAreBitNumbers) {
    int bits = 0;
    for (const std::string& name : strings(r, key)) {
        Enum value{};
        if (!valueOf(name, table, value)) r.complain(std::string("'") + key + "': unbekannter Wert '" + name + "'");
        else bits |= valuesAreBitNumbers ? 1 << int(value) : int(value);
    }
    return bits;
}

constexpr uint8_t ALL_SPECIES = (1 << CIVIL_SPECIES) - 1;
constexpr uint8_t BOTH_SEXES = 1 << int(Sex::Female) | 1 << int(Sex::Male);

uint8_t speciesMask(const JsonReader& r) { return r.has("species") ? uint8_t(bitsOf(r, "species", SPECIES_IDS, true)) : ALL_SPECIES; }

mm::Vec3 namedColour(const JsonReader& r, const char* key, const Colours& colours) {
    const std::string name = r.text(key, true);
    for (const auto& [known, rgb] : colours)
        if (known == name) return rgb;
    if (!name.empty()) r.complain("Farbe '" + name + "' ist nicht definiert");
    return {};
}

Colours readColours(const JsonReader& root) {
    Colours colours;
    const JsonReader palette = root.child("colours");
    for (const auto& [name, value] : palette.json().obj) {
        mm::Vec3 rgb{};
        if (value.arr.size() != 3) palette.complain("Farbe '" + name + "' muss [r, g, b] sein");
        else palette.colour(name.c_str(), rgb);
        colours.emplace_back(name, rgb);
    }
    return colours;
}

ClothingDefinition readGarment(const JsonReader& r, const Colours& colours) {
    ClothingDefinition g;
    g.id = r.text("id", true);
    g.name = r.text("name", true);
    r.choice("layer", g.layer, LAYERS, true);
    const JsonReader materials = r.child("materials");
    g.primaryMaterial = materials.text("PRIMARY", true);
    g.accentMaterial = materials.text("ACCENT", true);
    g.strapMaterial = materials.text("STRAP", true);
    for (const JsonReader& v : r.list("variants"))
        g.variants.push_back({v.text("id", true), namedColour(v, "primary", colours), namedColour(v, "accent", colours),
                              namedColour(v, "strap", colours)});
    if (g.variants.empty() || g.variants.size() > 255) r.complain("'variants' braucht 1 bis 255 Eintraege");
    g.hides = uint8_t(bitsOf(r, "hides", REGIONS, false));
    g.species = speciesMask(r);
    g.sexes = r.has("sexes") ? uint8_t(bitsOf(r, "sexes", SEX_IDS, true)) : BOTH_SEXES;
    for (const std::string& excluded : strings(r, "excludes")) {
        CivilLayer layer{};
        if (valueOf(excluded, LAYERS, layer)) g.excludedLayers = uint16_t(g.excludedLayers | 1 << int(layer));
        else g.excludedIds.push_back(excluded);
    }
    r.flag("beardClash", g.beardClash);
    r.flag("flattensHair", g.flattensHair);
    return g;
}

template <typename Definition>
void readNaming(const JsonReader& r, Definition& d) {
    d.id = r.text("id", true);
    d.name = r.text("name", true);
    d.asset = r.text("asset", true);
}

template <typename Definition, typename Read>
void readInto(const JsonReader& root, const char* key, std::vector<Definition>& all, Read read) {
    for (const JsonReader& r : root.list(key)) {
        Definition d = read(r);
        if (indexOfId(all, d.id) >= 0) r.complain("'" + d.id + "' ist doppelt");
        all.push_back(std::move(d));
    }
    if (all.empty()) root.complain(std::string("'") + key + "' fehlt");
}

std::vector<GarmentOption> readOptions(const JsonReader& r, const CivilCatalog& catalog, CivilLayer layer) {
    std::vector<GarmentOption> options;
    for (const auto& [id, weight] : r.json().obj) {
        GarmentOption option;
        if (weight.kind != JsonVal::Num || weight.num <= 0 || weight.num > double(MAX_WEIGHT)) r.complain("Gewicht von '" + id + "' muss positiv sein");
        option.weight = weight.asFloat();
        if (id != NONE_ID) {
            option.garment = catalog.clothingIndex(id);
            if (option.garment < 0) r.complain("Kleidungsstueck '" + id + "' ist nicht definiert");
            else if (catalog.clothing[size_t(option.garment)].layer != layer) r.complain("'" + id + "' gehoert nicht zur Ebene " + civilLayerId(layer));
        }
        options.push_back(option);
    }
    if (options.empty()) r.complain("leere Auswahl");
    return options;
}

template <typename Visit>
void forEachLayer(const JsonReader& layers, Visit visit) {
    for (const auto& entry : layers.json().obj) {
        CivilLayer layer{};
        if (!valueOf(entry.first, LAYERS, layer)) layers.complain("unbekannte Ebene '" + entry.first + "'");
        else visit(layer, layers.child(entry.first.c_str()));
    }
}

void readDistrictId(const JsonReader& r, const char* key, MapId& out) {
    const std::string name = r.text(key, true);
    if (!name.empty() && !parseMapId(name, out)) r.complain("unbekannter Bezirk '" + name + "'");
}

OutfitPreset readPreset(const JsonReader& r, const CivilCatalog& catalog) {
    OutfitPreset p;
    p.id = r.text("id", true);
    p.name = r.text("name", true);
    p.profession = r.text("profession", true);
    readDistrictId(r, "district", p.district);
    r.range("dirt", p.dirt, 1.0f);
    p.colours = strings(r, "colours");
    forEachLayer(r.child("layers"), [&](CivilLayer layer, const JsonReader& options) {
        p.layers[size_t(layer)] = readOptions(options, catalog, layer);
    });
    for (const CivilLayer required : {CivilLayer::Legs, CivilLayer::Footwear})
        if (p.layers[size_t(required)].empty()) r.complain(std::string("Ebene ") + civilLayerId(required) + " fehlt");
    return p;
}

void readDistrict(const JsonReader& r, CivilCatalog& catalog) {
    MapId id = MapId::Innenstadt;
    readDistrictId(r, "id", id);
    DistrictDefinition& district = catalog.districts[size_t(id)];
    const JsonReader species = r.child("species");
    for (const auto& entry : species.json().obj) {
        Species s{};
        if (!valueOf(entry.first, SPECIES_IDS, s)) species.complain("unbekannte Rasse '" + entry.first + "'");
        else species.number(entry.first.c_str(), district.species[size_t(s)], 0.0f, MAX_WEIGHT);
    }
    if (std::all_of(district.species.begin(), district.species.end(), [](float w) { return w <= 0; })) r.complain("'species' fehlt");
    const JsonReader roles = r.child("roles");
    for (const auto& entry : roles.json().obj) {
        int role = 0;
        if (!valueOf(entry.first, ROLE_IDS, role)) {
            roles.complain("unbekannte Rolle '" + entry.first + "'");
            continue;
        }
        for (const std::string& profession : strings(roles, entry.first.c_str())) {
            const std::string preset = std::string(mapInfo(id).key) + "_" + profession;
            const int index = catalog.presetIndex(preset);
            if (index < 0) roles.complain("Preset '" + preset + "' ist nicht definiert");
            else district.roles[size_t(role)].push_back(index);
        }
    }
}

OutfitRule readRule(const JsonReader& r, const CivilCatalog& catalog, CivilLayer layer) {
    OutfitRule rule;
    rule.layer = layer;
    r.number("chance", rule.chance, 0.0f, 1.0f, true);
    r.flag("onlyIfEmpty", rule.onlyIfEmpty);
    rule.options = readOptions(r.child("items"), catalog, layer);
    return rule;
}

std::vector<OutfitRule> readRules(const JsonReader& layers, const CivilCatalog& catalog) {
    std::vector<OutfitRule> rules;
    forEachLayer(layers, [&](CivilLayer layer, const JsonReader& r) { rules.push_back(readRule(r, catalog, layer)); });
    std::sort(rules.begin(), rules.end(), [](const OutfitRule& a, const OutfitRule& b) { return a.layer < b.layer; });
    return rules;
}

void readPhase(const JsonReader& r, CivilCatalog& catalog) {
    WorldPhase id = WorldPhase::Normal;
    r.choice("id", id, PHASE_IDS, true);
    PhaseDefinition& phase = catalog.phases[size_t(id)];
    r.number("seconds", phase.seconds, 1.0f, 3600.0f);
    r.range("dirt", phase.dirt, 1.0f);
    for (const JsonReader& k : r.list("kits")) {
        OutfitKit kit;
        kit.id = k.text("id", true);
        k.number("weight", kit.weight, 0.001f, MAX_WEIGHT, true);
        kit.rules = readRules(k.child("layers"), catalog);
        phase.kits.push_back(std::move(kit));
    }
}

void readColourIndex(const JsonReader& r, const char* key, std::optional<int>& out, ColourSlot slot, Species species) {
    if (!r.has(key)) return;
    int value = 0;
    r.whole(key, value, 0, paletteSize(slot, species) - 1);
    out = value;
}

template <typename Container, typename Fits>
void readStyleChoice(const JsonReader& r, const char* key, const Container& all, Fits fits, std::optional<int>& out) {
    const std::string id = r.text(key);
    if (id.empty()) return;
    const int index = id == NONE_ID ? -1 : indexOfId(all, id);
    if (id != NONE_ID && index < 0) r.complain(std::string("'") + key + "': '" + id + "' ist nicht definiert");
    else if (index >= 0 && !fits(all[size_t(index)])) r.complain("'" + id + "' passt nicht zu Rasse oder Geschlecht");
    out = index;
}

std::optional<CivilGarment> readNamedGarment(const JsonReader& r, const CivilCatalog& catalog, CivilLayer layer) {
    const std::string id = r.text("id", true);
    if (id == NONE_ID) return CivilGarment{};
    const int index = catalog.clothingIndex(id);
    const ClothingDefinition* garment = catalog.garment(index);
    if (!garment || garment->layer != layer) {
        r.complain("'" + id + "' ist kein Teil der Ebene " + civilLayerId(layer));
        return std::nullopt;
    }
    const std::string variant = r.text("variant", true);
    const int chosen = indexOfId(garment->variants, variant);
    if (chosen < 0) r.complain("'" + id + "' hat keine Farbe '" + variant + "'");
    return CivilGarment{int16_t(index), uint8_t(std::max(chosen, 0))};
}

CharacterAppearanceDefinition readNamed(const JsonReader& r, const CivilCatalog& catalog) {
    CharacterAppearanceDefinition n;
    n.id = r.text("id", true);
    n.name = r.text("name", true);
    readDistrictId(r, "district", n.district);
    r.choice("species", n.species, SPECIES_IDS, true);
    r.choice("sex", n.sex, SEX_IDS, true);
    const std::string preset = std::string(mapInfo(n.district).key) + "_" + r.text("profession", true);
    n.preset = catalog.presetIndex(preset);
    if (n.preset < 0) r.complain("Preset '" + preset + "' ist nicht definiert");
    readColourIndex(r, "skin", n.skin, C_SKIN, n.species);
    readColourIndex(r, "eyes", n.eyes, C_EYES, n.species);
    readColourIndex(r, "glow", n.glow, C_GLOW, n.species);
    readColourIndex(r, "hairColour", n.hairColour, C_HAIR, n.species);
    readColourIndex(r, "beardColour", n.beardColour, C_HAIR, n.species);
    const auto ofSpecies = [&](const auto& d) { return (d.species & 1 << int(n.species)) != 0; };
    readStyleChoice(r, "face", catalog.faces, [&](const FaceDefinition& f) { return f.species == n.species && f.sex == n.sex; }, n.face);
    readStyleChoice(r, "hair", catalog.hair, ofSpecies, n.hair);
    readStyleChoice(r, "beard", catalog.beards, ofSpecies, n.beard);
    readStyleChoice(r, "head", catalog.heads, ofSpecies, n.head);
    forEachLayer(r.child("garments"), [&](CivilLayer layer, const JsonReader& g) {
        n.garments[size_t(layer)] = readNamedGarment(g, catalog, layer);
    });
    return n;
}

template <typename Read>
bool addFile(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems, Read read) {
    const size_t before = problems.size();
    JsonVal value;
    if (!mm::parseJson(json, value) || value.kind != JsonVal::Obj) {
        problems.push_back(": kein gueltiges JSON");
        return false;
    }
    CivilCatalog merged = catalog;
    read(JsonReader(value, "", problems), merged);
    if (problems.size() != before) return false;
    catalog = std::move(merged);
    return true;
}

template <typename Definition>
bool addStyles(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems, const char* key,
               std::vector<Definition> CivilCatalog::*list) {
    return addFile(json, catalog, problems, [&](const JsonReader& root, CivilCatalog& out) {
        readInto(root, key, out.*list, [](const JsonReader& r) {
            Definition d;
            readNaming(r, d);
            d.species = speciesMask(r);
            return d;
        });
    });
}

}

const char* worldPhaseId(WorldPhase phase) { return idIn(phase, PHASE_IDS); }
bool parseWorldPhase(const std::string& id, WorldPhase& out) { return valueOf(id, PHASE_IDS, out); }
const char* civilLayerId(CivilLayer layer) { return idIn(layer, LAYERS); }
const char* speciesId(Species species) { return idIn(species, SPECIES_IDS); }
bool parseSpeciesId(const std::string& id, Species& out) { return valueOf(id, SPECIES_IDS, out); }

std::string civilGarmentAsset(const ClothingDefinition& garment, Sex sex) {
    return "civil_" + garment.id + (sex == Sex::Female ? "_f" : "_m");
}

std::string hairUnderHatAsset(const HairstyleDefinition& hair) { return hair.asset + "_hat"; }

int CivilCatalog::clothingIndex(const std::string& id) const { return indexOfId(clothing, id); }
int CivilCatalog::hairIndex(const std::string& id) const { return indexOfId(hair, id); }
int CivilCatalog::beardIndex(const std::string& id) const { return indexOfId(beards, id); }
int CivilCatalog::headIndex(const std::string& id) const { return indexOfId(heads, id); }
int CivilCatalog::faceIndex(const std::string& id) const { return indexOfId(faces, id); }
int CivilCatalog::presetIndex(const std::string& id) const { return indexOfId(presets, id); }
int CivilCatalog::namedIndex(const std::string& id) const { return indexOfId(named, id); }

const FaceDefinition* CivilCatalog::faceOf(const Appearance& look) const {
    const FaceDefinition* chosen = face(look.face - 1);
    const Sex sex = feminineSkin(look) ? Sex::Female : Sex::Male;
    return chosen && chosen->species == look.species && chosen->sex == sex ? chosen : nullptr;
}

bool addClothingDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        const Colours colours = readColours(root);
        readInto(root, "garments", out.clothing, [&](const JsonReader& r) { return readGarment(r, colours); });
        for (const ClothingDefinition& g : out.clothing)
            for (const std::string& excluded : g.excludedIds)
                if (out.clothingIndex(excluded) < 0) root.complain("'" + g.id + "' schliesst unbekanntes '" + excluded + "' aus");
    });
}

bool addHairDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        readInto(root, "hair", out.hair, [](const JsonReader& r) {
            HairstyleDefinition d;
            readNaming(r, d);
            d.species = speciesMask(r);
            r.choice("fallback", d.fallback, HAIR_FALLBACKS, true);
            return d;
        });
    });
}

bool addBeardDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        readInto(root, "beards", out.beards, [](const JsonReader& r) {
            FacialHairDefinition d;
            readNaming(r, d);
            d.species = speciesMask(r);
            r.choice("fallback", d.fallback, BEARD_FALLBACKS, true);
            r.flag("long", d.longBeard);
            return d;
        });
        const JsonReader chance = root.child("chance");
        for (const auto& entry : chance.json().obj) {
            Species s{};
            if (!valueOf(entry.first, SPECIES_IDS, s)) chance.complain("unbekannte Rasse '" + entry.first + "'");
            else chance.number(entry.first.c_str(), out.beardChance[size_t(s)], 0.0f, 1.0f);
        }
    });
}

bool addHeadDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addStyles(json, catalog, problems, "heads", &CivilCatalog::heads);
}

bool addFaceDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        readInto(root, "faces", out.faces, [](const JsonReader& r) {
            FaceDefinition d;
            readNaming(r, d);
            r.choice("species", d.species, SPECIES_IDS, true);
            r.choice("sex", d.sex, SEX_IDS, true);
            return d;
        });
    });
}

bool addOutfitDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        readInto(root, "presets", out.presets, [&](const JsonReader& r) { return readPreset(r, out); });
        for (const JsonReader& r : root.list("districts")) readDistrict(r, out);
    });
}

bool addPhaseDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        for (const JsonReader& r : root.list("phases")) readPhase(r, out);
        for (const JsonReader& r : root.list("environment")) {
            const std::string id = r.text("id", true);
            if (id == "rain") out.rain = readRules(r.child("layers"), out);
            else if (id == "night") out.night = readRules(r.child("layers"), out);
            else r.complain("unbekannte Umgebung '" + id + "'");
        }
    });
}

bool addNamedDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems) {
    return addFile(json, catalog, problems, [](const JsonReader& root, CivilCatalog& out) {
        readInto(root, "named", out.named, [&](const JsonReader& r) { return readNamed(r, out); });
    });
}

CivilCatalog loadCivilCatalog(const std::string& directory, std::vector<std::string>& problems) {
    using Add = bool (*)(const std::string&, CivilCatalog&, std::vector<std::string>&);
    const std::pair<const char*, Add> files[] = {
        {"clothing.json", addClothingDefinitions}, {"hair.json", addHairDefinitions},   {"beards.json", addBeardDefinitions},
        {"heads.json", addHeadDefinitions},        {"faces.json", addFaceDefinitions},  {"outfits.json", addOutfitDefinitions},
        {"phases.json", addPhaseDefinitions},      {"named.json", addNamedDefinitions}};
    CivilCatalog catalog;
    for (const auto& [name, add] : files) {
        std::ifstream in(std::filesystem::path(directory) / name, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const size_t first = problems.size();
        add(text, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = name + problems[i];
    }
    return catalog;
}

const CivilCatalog& civilCatalog() {
    static const CivilCatalog catalog = [] {
        std::vector<std::string> problems;
        CivilCatalog loaded = loadCivilCatalog(resolveAssetDir("appearance"), problems);
        for (const std::string& p : problems) std::cerr << "[Aussehen] " << p << "\n";
        return loaded;
    }();
    return catalog;
}

}

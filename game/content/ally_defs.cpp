#include "game/content/ally_defs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {

const NameTable<AllyRole> ROLES{{"line", AllyRole::Line}, {"specialist", AllyRole::Specialist}, {"support", AllyRole::Support}, {"champion", AllyRole::Champion}};
const NameTable<AllyBody> BODIES{{"humanoid", AllyBody::Humanoid}, {"floater", AllyBody::Floater}, {"crawler", AllyBody::Crawler}};
const NameTable<AllyAim> AIMS{{"enemy", AllyAim::Enemy}, {"self", AllyAim::Self}, {"friend", AllyAim::Friend},
                              {"heroes", AllyAim::Heroes}, {"pool", AllyAim::Pool}, {"trap", AllyAim::Trap}};
const NameTable<Opening> OPENINGS{{"any", Opening::Any},         {"threat", Opening::Threat},   {"barrier", Opening::Barrier}, {"caster", Opening::Caster},
                                  {"heat", Opening::Heat},       {"armour", Opening::Armour},   {"glider", Opening::Glider},   {"pod", Opening::Pod},
                                  {"grapple", Opening::Grapple}, {"hidden", Opening::Hidden},   {"arrival", Opening::Arrival}, {"forecast", Opening::Forecast},
                                  {"rewound", Opening::Rewound}, {"regrowth", Opening::Regrowth}, {"source", Opening::Source}};
const NameTable<AllyIcon> ICONS{{"chevron", AllyIcon::Chevron}, {"seal", AllyIcon::Seal},   {"docket", AllyIcon::Docket}, {"shield", AllyIcon::Shield},
                                {"drop", AllyIcon::Drop},       {"gauge", AllyIcon::Gauge}, {"hook", AllyIcon::Hook},     {"lamp", AllyIcon::Lamp},
                                {"latch", AllyIcon::Latch},     {"clock", AllyIcon::Clock}, {"furrow", AllyIcon::Furrow}, {"valve", AllyIcon::Valve},
                                {"stitch", AllyIcon::Stitch},   {"arrow", AllyIcon::Arrow}};
const NameTable<PartRole> PARTS{{"shield", PartRole::Shield}, {"mender", PartRole::Mender}, {"weapon", PartRole::Weapon}};
const NameTable<Sex> SEXES{{"m", Sex::Male}, {"w", Sex::Female}};
constexpr std::array<const char*, RELIEFS> RELIEF_KEYS{"curse", "ranged", "hazard", "slow", "stall"};
constexpr float STRONGEST_MARK = 0.351f, STRONGEST_TITAN_MARK = 0.181f, STRONGEST_RELIEF = 0.5f;

Vec3 paletteColour(const JsonReader& r, const JsonVal& v, const AllyPalette& palette) {
    if (v.arr.size() == 3) return {v.arr[0].asFloat(), v.arr[1].asFloat(), v.arr[2].asFloat()};
    if (v.str == "cloth") return palette.cloth;
    if (v.str == "enamel") return palette.enamel;
    if (v.str == "dark") return palette.dark;
    if (v.str == "strap") return palette.strap;
    r.complain("unbekannte Farbe '" + v.str + "'");
    return {};
}

AllyMarkDef readMark(const JsonReader& r) {
    AllyMarkDef m;
    r.choice("opening", m.opening, OPENINGS, true);
    r.number("bonus", m.bonus, 0.0f, STRONGEST_MARK);
    r.number("titan", m.titan, 0.0f, STRONGEST_TITAN_MARK);
    r.whole("hits", m.hits, 1, 3);
    r.number("seconds", m.seconds, 0.5f, 10.0f, true);
    if (r.has("part")) {
        PartRole part = PartRole::Shield;
        r.choice("part", part, PARTS, true);
        m.part = part;
    }
    r.number("prolongs", m.prolongs, 0.0f, 2.0f);
    r.number("dries", m.dries, 0.0f, 0.9f);
    r.number("driesElite", m.driesElite, 0.0f, 0.9f);
    r.number("driesTitan", m.driesTitan, 0.0f, 0.5f);
    r.number("drySeconds", m.drySeconds, 0.0f, 10.0f);
    r.number("delaysCurse", m.delaysCurse, 0.0f, 2.0f);
    r.number("grounds", m.grounds, 0.0f, 3.0f);
    if (!m.active()) r.complain("Zeichen ohne Wirkung");
    return m;
}

AllyAbility readAbility(const JsonReader& r) {
    AllyAbility a;
    a.id = r.text("id", true);
    a.name = r.text("name", true);
    r.choice("aim", a.aim, AIMS, true);
    r.choice("icon", a.icon, ICONS);
    if (const std::string anim = r.text("anim", true); !anim.empty() && !parseEnemyAnim(anim, a.anim)) r.complain("unbekannte Bewegung '" + anim + "'");
    r.number("windup", a.windup, 0.3f, 3.0f, true);
    r.number("cooldown", a.cooldown, 1.0f, 60.0f, true);
    r.number("reach", a.reach, 0.0f, 30.0f, a.aim != AllyAim::Self);
    r.whole("most", a.most, 1, 3);
    r.number("damage", a.damage, 0.0f, 1.0f);
    r.number("armoured", a.armoured, 0.0f, 1.0f);
    r.flag("turns", a.turns);
    r.flag("jolts", a.jolts);
    r.number("slow", a.slow, 0.0f, 0.3f);
    r.number("slowSeconds", a.slowSeconds, 0.0f, 5.0f);
    r.number("guard", a.guard, 0.0f, 0.41f);
    r.number("seconds", a.seconds, 0.0f, 10.0f);
    r.flag("holds", a.holds);
    r.flag("shifts", a.shifts);
    r.number("heal", a.heal, 0.0f, 0.101f);
    r.number("healCap", a.healCap, 0.0f, 0.3f, a.heal > 0);
    r.number("shield", a.shield, 0.0f, 0.3f);
    r.number("shieldCap", a.shieldCap, 0.0f, 0.151f, a.shield > 0);
    r.whole("liftsCurse", a.liftsCurse, 0, 1);
    r.number("eases", a.eases, 0.0f, 0.5f);
    r.number("latch", a.latch, 0.0f, 8.0f);
    if (r.has("relief")) {
        const JsonReader relief = r.child("relief");
        for (size_t i = 0; i < RELIEF_KEYS.size(); ++i) relief.number(RELIEF_KEYS[i], a.relief[i], 0.0f, STRONGEST_RELIEF);
    }
    if (r.has("pool")) {
        const JsonReader pool = r.child("pool");
        pool.number("seconds", a.pool.seconds, 0.5f, 10.0f, true);
        pool.number("mend", a.pool.mend, 0.0f, 1.0f);
        pool.number("slow", a.pool.slow, 0.0f, 0.5f);
        pool.number("damage", a.pool.damage, 0.0f, 1.0f);
        pool.number("stall", a.pool.stall, 0.0f, 0.5f);
    }
    if (r.has("mark")) a.mark = readMark(r.child("mark"));
    const bool lasts = a.guard > 0 || a.relieves() || a.shield > 0;
    if (lasts && a.seconds <= 0) r.complain("'seconds' fehlt");
    if (a.aim == AllyAim::Pool && a.pool.seconds <= 0) r.complain("'pool' fehlt");
    if (a.aim == AllyAim::Trap && a.latch <= 0) r.complain("'latch' fehlt");
    return a;
}

template <typename Container>
std::optional<int> chosen(const JsonReader& r, const char* key, const Container& all) {
    if (!r.has(key)) return std::nullopt;
    if (r.text(key) == "none") return -1;
    return r.reference(key, all, true);
}

AllyAppearance readLook(const JsonReader& r, const AllyPalette& palette) {
    const CivilCatalog& civil = civilCatalog();
    AllyAppearance look;
    const std::string species = r.text("species", true);
    if (!species.empty() && !parseSpeciesId(species, look.species)) r.complain("unbekanntes Volk '" + species + "'");
    r.choice("sex", look.sex, SEXES, true);
    r.flag("fixed", look.fixed);
    look.face = chosen(r, "face", civil.faces);
    look.hair = chosen(r, "hair", civil.hair);
    look.beard = chosen(r, "beard", civil.beards);
    look.head = chosen(r, "head", civil.heads);
    for (const auto& [key, slot] : {std::pair{"hairColour", &look.hairColour}, std::pair{"skin", &look.skin}}) {
        if (!r.has(key)) continue;
        int value = 0;
        r.whole(key, value, 0, 40);
        *slot = value;
    }
    int girth = look.girth, height = look.height;
    r.whole("girth", girth, 0, 255);
    r.whole("height", height, 0, 255);
    look.girth = uint8_t(girth), look.height = uint8_t(height);
    for (const JsonReader& w : r.list("wear")) {
        AllyWear wear;
        wear.garment = w.reference("id", civil.clothing, true);
        const JsonVal* colours = w.json().get("colours");
        if (!colours || colours->arr.size() != 3) {
            w.complain("'colours' braucht drei Farben");
            continue;
        }
        wear.primary = paletteColour(w, colours->arr[0], palette);
        wear.accent = paletteColour(w, colours->arr[1], palette);
        wear.strap = paletteColour(w, colours->arr[2], palette);
        look.wear.push_back(wear);
    }
    if (look.wear.empty()) r.complain("'wear' ist leer");
    return look;
}

AllyUnit readUnit(const JsonReader& r, const AllyPalette& palette) {
    AllyUnit u;
    u.id = r.text("id", true);
    u.name = r.text("name", true);
    r.choice("role", u.role, ROLES, true);
    r.choice("body", u.body, BODIES);
    r.number("health", u.health, 0.79f, 2.21f, true);
    r.range("preferred", u.preferred, 26.0f);
    r.number("walk", u.walk, 0.5f, 3.0f);
    r.number("run", u.run, 1.5f, 6.0f);
    r.number("scale", u.scale, 0.5f, 2.0f);
    const std::vector<JsonReader> abilities = r.list("abilities");
    if (abilities.size() != size_t(ALLY_ABILITIES)) r.complain("braucht genau drei Faehigkeiten");
    for (size_t i = 0; i < abilities.size() && i < size_t(ALLY_ABILITIES); ++i) u.abilities[i] = readAbility(abilities[i]);
    const JsonVal* barks = r.json().get("barks");
    if (!barks || barks->arr.size() != size_t(ALLY_BARKS)) r.complain("braucht genau drei Rufe");
    for (size_t i = 0; barks && i < barks->arr.size() && i < size_t(ALLY_BARKS); ++i) u.barks[i] = barks->arr[i].asStr();
    if (u.body == AllyBody::Humanoid) u.look = readLook(r.child("look"), palette);
    for (const JsonReader& g : r.list("gear")) {
        AllyGear gear{g.text("model", true), g.text("bone", true)};
        if (const std::string held = g.text("held", false); held == "grip") gear.hold = AllyHold::Grip;
        else if (held == "plumb") gear.hold = AllyHold::Plumb;
        else if (held == "fitted") gear.hold = AllyHold::Fitted;
        else if (!held.empty()) g.complain("'held' muss fitted, grip oder plumb sein");
        u.gear.push_back(gear);
    }
    if (u.gear.empty()) r.complain("'gear' ist leer");
    return u;
}

}  // namespace

bool AllyAbility::relieves() const {
    return std::any_of(relief.begin(), relief.end(), [](float share) { return share > 0; });
}

const AllyForce* AllyCatalog::of(MapId map) const {
    const auto found = std::find_if(forces.begin(), forces.end(), [&](const AllyForce& f) { return f.map == map; });
    return found == forces.end() ? nullptr : &*found;
}

int AllyCatalog::unitIndex(const std::string& id) const { return indexOfId(units, id); }

bool addAllyForce(const std::string& json, AllyCatalog& catalog, std::vector<std::string>& problems) {
    const size_t before = problems.size();
    JsonVal root;
    if (!parseJson(json, root)) {
        problems.push_back(": kein gueltiges JSON");
        return false;
    }
    const JsonReader r(root, "", problems);
    AllyForce force;
    force.id = r.text("id", true);
    force.name = r.text("name", true);
    force.motto = r.text("motto", true);
    if (const std::string map = r.text("map", true); !map.empty() && !parseMapId(map, force.map)) r.complain("unbekannte Karte '" + map + "'");
    if (catalog.of(force.map)) r.complain("die Karte hat schon Verbuendete");
    const JsonReader palette = r.child("palette");
    palette.colour("cloth", force.palette.cloth);
    palette.colour("enamel", force.palette.enamel);
    palette.colour("dark", force.palette.dark);
    palette.colour("strap", force.palette.strap);
    std::vector<AllyUnit> units;
    for (const JsonReader& u : r.list("units")) {
        AllyUnit unit = readUnit(u, force.palette);
        if (catalog.unitIndex(unit.id) >= 0) u.complain("doppelte Kennung");
        int& seat = force.units[size_t(unit.role)];
        if (seat >= 0) u.complain("die Rolle ist schon besetzt");
        seat = int(catalog.units.size() + units.size());
        unit.force = int(catalog.forces.size());
        units.push_back(std::move(unit));
    }
    for (const int seat : force.units)
        if (seat < 0) r.complain("eine Rolle fehlt");
    if (problems.size() > before) return false;
    catalog.forces.push_back(std::move(force));
    catalog.units.insert(catalog.units.end(), std::make_move_iterator(units.begin()), std::make_move_iterator(units.end()));
    return true;
}

AllyCatalog loadAllyCatalog(const std::string& directory, std::vector<std::string>& problems) {
    namespace fs = std::filesystem;
    AllyCatalog catalog;
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory, ec))
        if (entry.path().extension() == ".json") files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const fs::path& file : files) {
        std::ifstream in(file, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const size_t first = problems.size();
        addAllyForce(text, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = file.filename().string() + problems[i];
    }
    return catalog;
}

const AllyCatalog& allyCatalog() {
    static const AllyCatalog catalog = [] {
        std::vector<std::string> problems;
        AllyCatalog loaded = loadAllyCatalog(resolveAssetDir("allies"), problems);
        for (const std::string& p : problems) std::cerr << "[Verbuendete] " << p << "\n";
        return loaded;
    }();
    return catalog;
}

const char* allyRoleName(AllyRole role) {
    switch (role) {
        case AllyRole::Line: return "Linie";
        case AllyRole::Specialist: return "Fachkraft";
        case AllyRole::Support: return "Helfer";
        case AllyRole::Champion: return "Anfuehrer";
        case AllyRole::Count: break;
    }
    return "";
}

}  // namespace game

#include "game/content/district_defs.hpp"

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

const NameTable<DistrictPhase> PHASES{{"normal", DistrictPhase::Normal},       {"escalation", DistrictPhase::Escalation},
                                      {"encounter", DistrictPhase::Encounter}, {"aftermath", DistrictPhase::Aftermath},
                                      {"reconstruction", DistrictPhase::Reconstruction}, {"restored", DistrictPhase::Restored}};
const NameTable<StructureState> STATES{{"intact", StructureState::Intact},       {"damaged", StructureState::Damaged},
                                       {"heavy", StructureState::Heavy},         {"destroyed", StructureState::Destroyed},
                                       {"rebuilding", StructureState::Rebuilding}, {"restored", StructureState::Restored}};
const NameTable<PartRole> ROLES{{"shield", PartRole::Shield}, {"mender", PartRole::Mender}, {"weapon", PartRole::Weapon}, {"device", PartRole::Device}};
const NameTable<ColossalPattern> PATTERNS{{"slam", ColossalPattern::Slam},   {"rings", ColossalPattern::Rings}, {"zones", ColossalPattern::Zones},
                                          {"beams", ColossalPattern::Beams}, {"rain", ColossalPattern::Rain},   {"summon", ColossalPattern::Summon},
                                          {"raze", ColossalPattern::Raze}};
const NameTable<InfluenceOn> INFLUENCES{{"health", InfluenceOn::Health},     {"parts", InfluenceOn::Parts},     {"damage", InfluenceOn::Damage},
                                        {"pressure", InfluenceOn::Pressure}, {"summons", InfluenceOn::Summons}, {"destruction", InfluenceOn::Destruction}};
constexpr const char* STATE_NAMES[STRUCTURE_STATES] = {"unversehrt", "beschaedigt", "schwer beschaedigt", "zerstoert", "im Wiederaufbau", "wiederhergestellt"};
constexpr float LONGEST_PHASE_MINUTES = 24.0f * 60.0f;
constexpr float GIRTH_OF_SCALE = 0.32f;
constexpr float WIDEST_ARENA = 90.0f;

template <typename Enum>
const char* keyOf(Enum value, const NameTable<Enum>& table) {
    for (const auto& [name, known] : table)
        if (known == value) return name;
    return "";
}

template <typename Number>
std::vector<std::pair<std::string, Number>> readAmounts(const JsonReader& r, const char* key) {
    std::vector<std::pair<std::string, Number>> out;
    const JsonVal* v = r.json().get(key);
    if (!v) return out;
    for (const auto& [name, amount] : v->obj) {
        if (amount.kind != JsonVal::Num) r.complain(std::string("'") + key + "/" + name + "' muss eine Zahl sein");
        else out.emplace_back(name, Number(amount.num));
    }
    return out;
}

DistrictMood readMood(const JsonReader& r) {
    DistrictMood mood;
    r.colour("fogTint", mood.fogTint);
    r.colour("light", mood.light);
    r.number("fogDensity", mood.fogDensity, 0.1f, 8.0f);
    r.number("haze", mood.haze, 0.1f, 8.0f);
    r.number("lamps", mood.lamps, 0.0f, 4.0f);
    r.number("clouds", mood.clouds, 0.0f, 3.0f);
    return mood;
}

std::vector<Vec2> readPoints(const JsonReader& r, const char* key) {
    std::vector<Vec2> out;
    const JsonVal* v = r.json().get(key);
    if (!v) return out;
    for (const JsonVal& entry : v->arr) {
        Vec2 point;
        if (JsonReader::readPoint(entry, point)) out.push_back(point);
        else r.complain(std::string("'") + key + "' muss eine Liste von [x, z] sein");
    }
    return out;
}

PhaseDressing readDressing(const JsonReader& r) {
    PhaseDressing d;
    d.model = r.text("model", true);
    d.at = readPoints(r, "at");
    if (d.at.empty()) r.complain("'at' ist leer");
    r.number("yaw", d.yaw, -PI * 2, PI * 2);
    r.number("scale", d.scale, 0.1f, 20.0f);
    r.number("lift", d.lift, -10.0f, 60.0f);
    r.number("spin", d.spin, -4.0f, 4.0f);
    r.number("sway", d.sway, 0.0f, 4.0f);
    return d;
}

DistrictPhaseDef readPhase(const JsonReader& r) {
    DistrictPhaseDef phase;
    phase.title = r.text("title", true);
    phase.announce = r.text("announce", true);
    phase.hint = r.text("hint");
    if (!r.has("minutes")) r.complain("'minutes' fehlt");
    r.range("minutes", phase.minutes, LONGEST_PHASE_MINUTES);
    r.range("eventGap", phase.eventGap, 3600.0f);
    r.whole("events", phase.events, 0, 12);
    r.number("hostility", phase.hostility, 0.0f, 4.0f);
    r.number("townsfolk", phase.townsfolk, 0.0f, 2.0f);
    r.number("gathering", phase.gathering, 0.0f, 1.0f);
    if (r.has("mood")) phase.mood = readMood(r.child("mood"));
    for (const JsonReader& d : r.list("dressing")) phase.dressing.push_back(readDressing(d));
    if (phase.minutes.min <= 0) r.complain("'minutes' muss groesser als 0 sein");
    return phase;
}

std::vector<SolidBox> readBoxes(const JsonReader& r, const char* key) {
    std::vector<SolidBox> out;
    for (const JsonReader& b : r.list(key)) {
        SolidBox box;
        b.point("at", box.at);
        b.point("half", box.half, true);
        b.number("height", box.height, 0.1f, 40.0f, true);
        if (box.half.x <= 0 || box.half.y <= 0) b.complain("'half' muss groesser als 0 sein");
        out.push_back(box);
    }
    return out;
}

std::vector<StructurePiece> readPieces(const JsonReader& r, const char* key) {
    std::vector<StructurePiece> out;
    for (const JsonReader& p : r.list(key)) {
        StructurePiece piece;
        piece.model = p.text("model", true);
        p.point("at", piece.at, true);
        p.number("yaw", piece.yaw, -PI * 2, PI * 2);
        p.number("scale", piece.scale, 0.1f, 6.0f);
        out.push_back(piece);
    }
    return out;
}

void readHouse(const JsonReader& r, StructureDef& s) {
    r.point("half", s.half, true);
    r.number("base", s.base, -500.0f, 500.0f, true);
    r.number("roof", s.roof, -500.0f, 500.0f, true);
    s.rubble = readPieces(r, "rubble");
    s.scaffold = readPieces(r, "scaffold");
    if (s.half.x <= 0 || s.half.y <= 0) r.complain("'half' muss groesser als 0 sein");
    if (s.roof <= s.base) r.complain("'roof' muss ueber 'base' liegen");
}

StructureDef readStructure(const JsonReader& r) {
    StructureDef s;
    s.id = r.text("id", true);
    s.name = r.text("name", true);
    s.model = r.text("model");
    s.building = r.text("building");
    if (s.model.empty() == s.building.empty()) r.complain("genau eines von 'model' und 'building' wird gebraucht");
    if (s.house()) readHouse(r, s);
    r.point("at", s.at, true);
    r.number("yaw", s.yaw, -PI * 2, PI * 2);
    r.number("integrity", s.integrity, 1.0f, 100000.0f);
    r.number("reach", s.reach, 0.5f, 60.0f);
    const std::vector<SolidBox> whole = readBoxes(r, "solid"), ruin = readBoxes(r, "ruin");
    for (int state = 0; state < STRUCTURE_STATES; ++state) s.solid[size_t(state)] = StructureState(state) == StructureState::Destroyed ? ruin : whole;
    return s;
}

ColossalPartDef readPart(const JsonReader& r) {
    ColossalPartDef p;
    p.id = r.text("id", true);
    p.name = r.text("name", true);
    p.model = r.text("model", true);
    p.action = r.text("action");
    r.choice("role", p.role, ROLES, true);
    r.point("at", p.at, true);
    r.number("health", p.health, 1.0f, 1000000.0f, p.role != PartRole::Device);
    r.number("height", p.height, 0.2f, 20.0f);
    r.number("reform", p.reform, 0.0f, 600.0f);
    r.number("mend", p.mend, 0.0f, 0.05f);
    r.whole("shards", p.shards, 0, 8);
    if (p.role == PartRole::Device && p.action.empty()) r.complain("ein Geraet braucht 'action'");
    return p;
}

ColossalAttackDef readAttack(const JsonReader& r, const EnemyCatalog& enemies, const std::vector<ColossalPartDef>& parts) {
    ColossalAttackDef a;
    a.id = r.text("id", true);
    a.name = r.text("name", true);
    r.choice("pattern", a.pattern, PATTERNS, true);
    if (const std::string anim = r.text("anim"); !anim.empty() && !parseEnemyAnim(anim, a.anim)) r.complain("'anim': unbekannte Bewegung '" + anim + "'");
    r.number("windup", a.windup, 0.4f, 12.0f);
    r.number("cooldown", a.cooldown, 1.0f, 300.0f);
    r.number("radius", a.radius, 0.5f, WIDEST_ARENA);
    r.number("reach", a.reach, 1.0f, WIDEST_ARENA);
    r.number("spacing", a.spacing, 0.0f, 20.0f);
    r.whole("count", a.count, 1, 16);
    r.number("speed", a.speed, -12.0f, 12.0f);
    r.number("seconds", a.seconds, 0.0f, 40.0f);
    r.number("damage", a.damage, 0.0f, 500.0f);
    r.number("slow", a.slow, 0.0f, 0.9f);
    r.number("slowTime", a.slowTime, 0.0f, 20.0f);
    r.number("knockback", a.knockback, 0.0f, 20.0f);
    r.whole("echoes", a.echoes, 0, 3);
    r.number("destruction", a.destruction, 0.0f, 1000.0f);
    a.part = r.reference("part", parts);
    for (const JsonReader& s : r.list("summons")) {
        ColossalSummon summon;
        summon.enemy = s.reference("enemy", enemies.enemies, true);
        s.whole("count", summon.count, 1, 12);
        a.summons.push_back(summon);
    }
    const bool lasting = a.pattern == ColossalPattern::Zones || a.pattern == ColossalPattern::Beams;
    if (lasting && a.seconds <= 0) r.complain("dieses Muster braucht 'seconds'");
    if (a.pattern == ColossalPattern::Summon && a.summons.empty()) r.complain("'summons' fehlt");
    return a;
}

ColossalStageDef readStage(const JsonReader& r, const ColossalDef& c) {
    ColossalStageDef s;
    r.number("below", s.below, 0.01f, 1.0f, true);
    r.number("tempo", s.tempo, 0.2f, 4.0f);
    s.announce = r.text("announce");
    r.flag("reform", s.reform);
    r.whole("anchor", s.anchor, 0, std::max(0, int(c.anchors.size()) - 1));
    const JsonVal* attacks = r.json().get("attacks");
    if (!attacks || attacks->arr.empty()) r.complain("'attacks' fehlt");
    else
        for (const JsonVal& name : attacks->arr) {
            const int index = indexOfId(c.attacks, name.str);
            if (index < 0) r.complain("Angriff '" + name.str + "' ist nicht definiert");
            else s.attacks.push_back(index);
        }
    return s;
}

void checkColossus(const JsonReader& r, const ColossalDef& c) {
    if (c.anchors.empty()) r.complain("'anchors' fehlt");
    if (c.stages.empty() || c.stages.front().below < 1.0f) r.complain("die erste Stufe muss bei 'below': 1 beginnen");
    for (size_t i = 1; i < c.stages.size(); ++i)
        if (c.stages[i].below >= c.stages[i - 1].below) r.complain("Stufen muessen nach 'below' absteigen");
    if (c.enemy < 0 && c.model.empty()) r.complain("'enemy' oder 'model' fehlt");
}

ColossalDef readColossus(const JsonReader& r, const EnemyCatalog& enemies) {
    ColossalDef c;
    c.id = r.text("id", true);
    c.name = r.text("name", true);
    c.title = r.text("title", true);
    c.announce = r.text("announce", true);
    c.victory = r.text("victory", true);
    c.defeat = r.text("defeat", true);
    c.meter = r.text("meter", true);
    c.shardName = r.text("shardName");
    c.shardModel = r.text("shardModel");
    c.enemy = r.reference("enemy", enemies.enemies);
    c.model = r.text("model");
    r.number("scale", c.scale, 0.5f, 48.0f);
    r.number("sink", c.sink, 0.0f, 60.0f);
    c.girth = GIRTH_OF_SCALE * c.scale;
    r.number("girth", c.girth, 0.5f, 40.0f);
    r.number("yaw", c.yaw, -PI * 2, PI * 2);
    c.anchors = readPoints(r, "anchors");
    r.number("arena", c.arena, 10.0f, WIDEST_ARENA);
    r.number("health", c.health, 1.0f, 10000000.0f, true);
    r.number("partyHealth", c.partyHealth, 0.0f, 3.0f);
    r.number("guarded", c.guarded, 0.0f, 1.0f);
    r.number("exposed", c.exposed, 1.0f, 5.0f);
    r.number("pressurePerMinute", c.pressurePerMinute, 0.0f, 1.0f);
    r.number("shardRelief", c.shardRelief, 0.0f, 1.0f);
    r.number("deviceRelief", c.deviceRelief, 0.0f, 1.0f);
    r.whole("maxSummons", c.maxSummons, 0, 40);
    r.number("defeatDamage", c.defeatDamage, 0.0f, 100.0f);
    r.number("abandonedDamage", c.abandonedDamage, 0.0f, 100.0f);
    for (const JsonReader& p : r.list("parts")) c.parts.push_back(readPart(p));
    for (const JsonReader& a : r.list("attacks")) c.attacks.push_back(readAttack(a, enemies, c.parts));
    for (const JsonReader& s : r.list("stages")) c.stages.push_back(readStage(s, c));
    const JsonReader ritual = r.child("ritual");
    c.ritual.name = ritual.text("name", true);
    ritual.number("gap", c.ritual.gap, 5.0f, 600.0f);
    ritual.number("seconds", c.ritual.seconds, 1.0f, 60.0f);
    ritual.number("pressure", c.ritual.pressure, 0.0f, 1.0f);
    ritual.number("mend", c.ritual.mend, 0.0f, 0.5f);
    ritual.number("stagger", c.ritual.stagger, 0.0f, 60.0f);
    ritual.number("breakShare", c.ritual.breakShare, 0.001f, 1.0f);
    ritual.number("destruction", c.ritual.destruction, 0.0f, 1000.0f);
    for (const JsonReader& i : r.list("influences")) {
        InfluenceDef influence;
        influence.flag = i.text("flag", true);
        influence.text = i.text("text", true);
        i.choice("on", influence.on, INFLUENCES, true);
        i.number("per", influence.per, -1.0f, 1.0f, true);
        c.influences.push_back(influence);
    }
    checkColossus(r, c);
    return c;
}

DistrictReward readReward(const JsonReader& r) {
    DistrictReward reward;
    r.whole("xp", reward.xp, 0, 1000000, true);
    r.whole("coins", reward.coins, 0, 1000000, true);
    return reward;
}

DistrictDef readDistrict(const JsonReader& r, const EnemyCatalog& enemies) {
    DistrictDef d;
    if (!parseMapId(r.text("map", true), d.map)) r.complain("'map' ist keine Karte");
    r.point("heart", d.heart, true);
    const JsonReader phases = r.child("phases");
    for (int p = 0; p < DISTRICT_PHASES; ++p) d.phases[size_t(p)] = readPhase(phases.child(phaseKey(DistrictPhase(p))));
    for (const JsonReader& s : r.list("structures")) {
        const StructureDef structure = readStructure(s);
        if (d.structure(structure.id) >= 0) s.complain("Bauwerk ist doppelt");
        d.structures.push_back(structure);
    }
    d.colossus = readColossus(r.child("colossus"), enemies);
    d.victory = readReward(r.child("victory"));
    d.defeat = readReward(r.child("defeat"));
    return d;
}

}

const char* phaseKey(DistrictPhase phase) { return keyOf(phase, PHASES); }

bool parseDistrictPhase(const std::string& key, DistrictPhase& out) {
    for (const auto& [name, phase] : PHASES)
        if (key == name) {
            out = phase;
            return true;
        }
    return false;
}

const char* structureStateKey(StructureState state) { return keyOf(state, STATES); }
const char* structureStateName(StructureState state) { return STATE_NAMES[size_t(state)]; }

int DistrictDef::structure(const std::string& id) const { return indexOfId(structures, id); }

const DistrictDef* DistrictCatalog::of(MapId map) const {
    for (const DistrictDef& d : districts)
        if (d.map == map) return &d;
    return nullptr;
}

Consequence readConsequence(const JsonReader& r) {
    Consequence c;
    c.flags = readAmounts<int>(r, "flags");
    c.repair = readAmounts<float>(r, "repair");
    c.damage = readAmounts<float>(r, "damage");
    r.number("progress", c.progress, -1.0f, 1.0f);
    c.text = r.text("text");
    return c;
}

std::vector<DistrictNeed> readNeeds(const JsonReader& r, const char* key) {
    std::vector<DistrictNeed> out;
    for (const JsonReader& n : r.list(key)) {
        DistrictNeed need;
        need.flag = n.text("flag");
        need.structure = n.text("structure");
        n.whole("min", need.min, -1000, 1000);
        n.whole("max", need.max, -1000, 1000000);
        if (const JsonVal* states = n.json().get("states"))
            for (const JsonVal& name : states->arr) {
                const auto known = std::find_if(STATES.begin(), STATES.end(), [&](const auto& s) { return name.str == s.first; });
                if (known == STATES.end()) n.complain("unbekannter Zustand '" + name.str + "'");
                else need.states |= uint8_t(1u << unsigned(known->second));
            }
        if (need.flag.empty() == need.structure.empty()) n.complain("genau eines von 'flag' und 'structure' gehoert hierher");
        if (!need.structure.empty() && need.states == 0) n.complain("'states' fehlt");
        out.push_back(need);
    }
    return out;
}

uint8_t readPhases(const JsonReader& r, const char* key, uint8_t usual) {
    const JsonVal* v = r.json().get(key);
    if (!v) return usual;
    uint8_t mask = 0;
    for (const JsonVal& name : v->arr) {
        DistrictPhase phase;
        if (parseDistrictPhase(name.str, phase)) mask |= phaseBit(phase);
        else r.complain(std::string("'") + key + "': unbekannte Phase '" + name.str + "'");
    }
    if (mask == 0) r.complain(std::string("'") + key + "' ist leer");
    return mask;
}

bool addDistrictDefinition(const std::string& json, const EnemyCatalog& enemies, DistrictCatalog& catalog, std::vector<std::string>& problems) {
    const size_t before = problems.size();
    JsonVal value;
    if (!parseJson(json, value) || value.kind != JsonVal::Obj) {
        problems.push_back(": kein gueltiges JSON");
        return false;
    }
    const JsonReader root(value, "", problems);
    const DistrictDef district = readDistrict(root, enemies);
    if (problems.size() == before && catalog.of(district.map)) root.complain("Bezirk ist doppelt");
    if (problems.size() != before) return false;
    catalog.districts.push_back(district);
    return true;
}

DistrictCatalog loadDistrictCatalog(const std::string& directory, const EnemyCatalog& enemies, std::vector<std::string>& problems) {
    namespace fs = std::filesystem;
    DistrictCatalog catalog;
    std::vector<fs::path> files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory, ec))
        if (entry.path().extension() == ".json") files.push_back(entry.path());
    std::sort(files.begin(), files.end());
    for (const fs::path& file : files) {
        std::ifstream in(file, std::ios::binary);
        const std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
        const size_t first = problems.size();
        addDistrictDefinition(text, enemies, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = file.filename().string() + problems[i];
    }
    return catalog;
}

const DistrictCatalog& districtCatalog() {
    static const DistrictCatalog catalog = [] {
        std::vector<std::string> problems;
        DistrictCatalog loaded = loadDistrictCatalog(resolveAssetDir("districts"), enemyCatalog(), problems);
        for (const std::string& p : problems) std::cerr << "[Bezirke] " << p << "\n";
        return loaded;
    }();
    return catalog;
}

}

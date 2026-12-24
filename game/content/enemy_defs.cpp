#include "game/content/enemy_defs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <tuple>
#include <utility>

#include "engine/core/json.hpp"
#include "game/content/asset_paths.hpp"

namespace game {
using namespace mm;

namespace {

template <typename Enum>
using NameTable = std::vector<std::pair<const char*, Enum>>;

const NameTable<EnemyRank> RANKS{{"common", EnemyRank::Common}, {"specialist", EnemyRank::Specialist}, {"elite", EnemyRank::Elite}, {"boss", EnemyRank::Boss}};
const NameTable<EnemyArchetype> ARCHETYPES{{"melee", EnemyArchetype::Melee}, {"ranged", EnemyArchetype::Ranged}, {"magic", EnemyArchetype::Magic}};
const NameTable<Species> SPECIES{{"human", Species::Human}, {"ratfolk", Species::Ratfolk}, {"automaton", Species::Automaton}};
const NameTable<PatrolKind> PATROLS{{"guard", PatrolKind::Guard}, {"wander", PatrolKind::Wander}, {"route", PatrolKind::Route}};
const NameTable<EnemyAbilityKind> ABILITY_KINDS{
    {"strike", EnemyAbilityKind::Strike}, {"area", EnemyAbilityKind::Area},     {"barrage", EnemyAbilityKind::Barrage}, {"throw", EnemyAbilityKind::Throw},
    {"lob", EnemyAbilityKind::Lob},       {"trap", EnemyAbilityKind::Trap},     {"leap", EnemyAbilityKind::Leap},       {"charge", EnemyAbilityKind::Charge},
    {"summon", EnemyAbilityKind::Summon}, {"rally", EnemyAbilityKind::Rally}, {"mend", EnemyAbilityKind::Mend},
    {"vault", EnemyAbilityKind::Vault},   {"airdrop", EnemyAbilityKind::Airdrop},
    {"blink", EnemyAbilityKind::Blink},   {"rewind", EnemyAbilityKind::Rewind}};
const NameTable<EnemyStance> STANCES{{"any", EnemyStance::Any}, {"ground", EnemyStance::Ground}, {"air", EnemyStance::Air}};
const NameTable<EnemyAreaShape> SHAPES{{"circle", EnemyAreaShape::Circle}, {"ring", EnemyAreaShape::Ring}, {"cone", EnemyAreaShape::Cone}};
const NameTable<ItemKind> ITEM_KINDS{{"material", ItemKind::Material}, {"quest", ItemKind::Quest}, {"gear", ItemKind::Gear}};
const NameTable<SkillAnim> ANIMS{{"enemy_alert", SkillAnim::EnemyAlert},     {"enemy_spawn", SkillAnim::EnemySpawn},   {"claw_swipe", SkillAnim::ClawSwipe},
                                 {"pounce", SkillAnim::Pounce},              {"scrap_toss", SkillAnim::ScrapToss},     {"signal_lob", SkillAnim::SignalLob},
                                 {"trap_plant", SkillAnim::TrapPlant},       {"heavy_swing", SkillAnim::HeavySwing},   {"boiler_slam", SkillAnim::BoilerSlam},
                                 {"steam_charge", SkillAnim::SteamCharge},   {"steam_vent", SkillAnim::SteamVent},     {"piston_roar", SkillAnim::PistonRoar},
                                 {"cannon_volley", SkillAnim::CannonVolley}, {"scrap_magnet", SkillAnim::ScrapMagnet}, {"overpressure", SkillAnim::Overpressure},
                                 {"spore_puff", SkillAnim::SporePuff},       {"reed_lash", SkillAnim::ReedLash},       {"eye_bolt", SkillAnim::EyeBolt},
                                 {"root_drink", SkillAnim::RootDrink},       {"gauntlet_sweep", SkillAnim::GauntletSweep}, {"lantern_rain", SkillAnim::LanternRain},
                                 {"root_grasp", SkillAnim::RootGrasp},
                                 {"furnace_breath", SkillAnim::FurnaceBreath}, {"forge_rain", SkillAnim::ForgeRain},     {"overheat", SkillAnim::Overheat},
                                 {"sword_cleave", SkillAnim::SwordCleave},   {"hex_cast", SkillAnim::HexCast},         {"shield_bash", SkillAnim::ShieldBash},
                                 {"ward_raise", SkillAnim::WardRaise},       {"staff_verdict", SkillAnim::StaffVerdict}, {"barrier_break", SkillAnim::BarrierBreak},
                                 {"rope_lash", SkillAnim::RopeLash},         {"hook_throw", SkillAnim::HookThrow},     {"vault", SkillAnim::Vault},
                                 {"wing_dive", SkillAnim::WingDive},         {"glider_crash", SkillAnim::GliderCrash}, {"piston_punch", SkillAnim::PistonPunch},
                                 {"signal_call", SkillAnim::SignalCall},     {"staff_sweep", SkillAnim::StaffSweep},   {"broadside", SkillAnim::Broadside},
                                 {"blink", SkillAnim::Blink},                {"rewind", SkillAnim::Rewind},            {"hour_strike", SkillAnim::HourStrike},
                                 {"void_lance", SkillAnim::VoidLance}};

template <typename Container>
int indexOfId(const Container& all, const std::string& id) {
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].id == id) return int(i);
    return -1;
}

class Reader {
public:
    Reader(const JsonVal& value, std::string where, std::vector<std::string>& problems)
        : value_(value), where_(std::move(where)), problems_(problems) {}

    const JsonVal& json() const { return value_; }
    bool has(const char* key) const { return value_.get(key) != nullptr; }
    void complain(const std::string& what) const { problems_.push_back(where_ + ": " + what); }

    std::string text(const char* key, bool required = false) const {
        const JsonVal* v = value_.get(key);
        if (v && v->kind == JsonVal::Str && !v->str.empty()) return v->str;
        if (required || (v && v->kind != JsonVal::Str)) complain(std::string("'") + key + "' muss ein Text sein");
        return {};
    }
    void number(const char* key, float& out, float low, float high, bool required = false) const {
        const JsonVal* v = value_.get(key);
        if (!v) {
            if (required) complain(std::string("'") + key + "' fehlt");
            return;
        }
        if (v->kind != JsonVal::Num || v->num < double(low) || v->num > double(high)) {
            std::ostringstream message;
            message << "'" << key << "' muss eine Zahl von " << low << " bis " << high << " sein";
            complain(message.str());
            return;
        }
        out = v->asFloat();
    }
    void whole(const char* key, int& out, int low, int high, bool required = false) const {
        float value = float(out);
        number(key, value, float(low), float(high), required);
        out = int(std::lround(value));
    }
    void flag(const char* key, bool& out) const {
        if (const JsonVal* v = value_.get(key)) out = v->asBool(out);
    }
    void range(const char* key, ValueRange& out, float high) const {
        const JsonVal* v = value_.get(key);
        if (!v) return;
        const JsonVal *a = v->at(0), *b = v->at(1);
        if (!a || !b || a->kind != JsonVal::Num || b->kind != JsonVal::Num || a->num < 0 || b->num < a->num || b->num > double(high)) {
            complain(std::string("'") + key + "' muss [min, max] sein");
            return;
        }
        out = {a->asFloat(), b->asFloat()};
    }
    void point(const char* key, Vec2& out, bool required = false) const {
        const JsonVal* v = value_.get(key);
        if (v && readPoint(*v, out)) return;
        if (v || required) complain(std::string("'") + key + "' muss [x, z] sein");
    }
    void colour(const char* key, Vec3& out) const {
        const JsonVal* v = value_.get(key);
        if (v && v->arr.size() == 3) out = {v->arr[0].asFloat(), v->arr[1].asFloat(), v->arr[2].asFloat()};
    }
    template <typename Enum>
    void choice(const char* key, Enum& out, const NameTable<Enum>& table, bool required = false) const {
        const std::string name = text(key, required);
        if (name.empty()) return;
        for (const auto& [known, value] : table)
            if (name == known) {
                out = value;
                return;
            }
        complain(std::string("'") + key + "': unbekannter Wert '" + name + "'");
    }
    std::vector<Reader> list(const char* key) const {
        std::vector<Reader> out;
        const JsonVal* v = value_.get(key);
        if (!v) return out;
        for (size_t i = 0; i < v->arr.size(); ++i) {
            const JsonVal* id = v->arr[i].get("id");
            const std::string name = id && !id->str.empty() ? id->str : std::to_string(i);
            out.emplace_back(v->arr[i], where_ + "/" + key + "/" + name, problems_);
        }
        return out;
    }
    Reader child(const char* key) const {
        static const JsonVal NOTHING;
        const JsonVal* v = value_.get(key);
        return Reader(v ? *v : NOTHING, where_ + "/" + key, problems_);
    }
    template <typename Container>
    int reference(const char* key, const Container& all, bool required = false) const {
        const std::string id = text(key, required);
        if (id.empty()) return -1;
        const int index = indexOfId(all, id);
        if (index < 0) complain(std::string("'") + key + "': '" + id + "' ist nicht definiert");
        return index;
    }

    static bool readPoint(const JsonVal& v, Vec2& out) {
        const JsonVal *a = v.at(0), *b = v.at(1);
        if (!a || !b || a->kind != JsonVal::Num || b->kind != JsonVal::Num) return false;
        out = {a->asFloat(), b->asFloat()};
        return true;
    }

private:
    const JsonVal& value_;
    std::string where_;
    std::vector<std::string>& problems_;
};

bool needsMissile(EnemyAbilityKind kind) {
    return kind == EnemyAbilityKind::Throw || kind == EnemyAbilityKind::Lob || kind == EnemyAbilityKind::Barrage || kind == EnemyAbilityKind::Trap ||
           kind == EnemyAbilityKind::Airdrop;
}

bool needsSummon(EnemyAbilityKind kind) { return kind == EnemyAbilityKind::Summon || kind == EnemyAbilityKind::Airdrop; }

EnemyPoolSpec readPool(const Reader& r) {
    EnemyPoolSpec pool;
    r.number("seconds", pool.seconds, 0.5f, 60.0f, true);
    r.number("radius", pool.radius, 0.3f, 20.0f, true);
    r.number("damage", pool.damage, 0.0f, 10.0f);
    r.number("slow", pool.slow, 0.0f, 0.9f);
    r.number("mend", pool.mend, 0.0f, 0.5f);
    r.number("stall", pool.stall, 0.0f, 0.95f);
    r.number("haste", pool.haste, 0.0f, 2.0f);
    return pool;
}

EnemyCurse readCurse(const Reader& r) {
    EnemyCurse curse;
    r.whole("marks", curse.marks, 1, MAX_CURSE_MARKS, true);
    r.number("seconds", curse.seconds, 1.0f, 60.0f);
    r.number("drain", curse.drain, 0.0f, 2.0f);
    r.number("weaken", curse.weaken, 0.0f, 0.5f);
    r.number("burst", curse.burst, 0.0f, 20.0f);
    return curse;
}

bool placesItself(EnemyAbilityKind kind) { return kind == EnemyAbilityKind::Vault || kind == EnemyAbilityKind::Blink; }
bool heals(EnemyAbilityKind kind) { return kind == EnemyAbilityKind::Mend || kind == EnemyAbilityKind::Rewind; }

EnemyAbility readAbility(const Reader& r, const EnemyCatalog& catalog) {
    EnemyAbility a;
    a.id = r.text("id", true);
    a.name = r.text("name", true);
    r.choice("kind", a.kind, ABILITY_KINDS, true);
    r.choice("shape", a.shape, SHAPES);
    a.missile = r.reference("missile", catalog.props, needsMissile(a.kind));
    r.choice("anim", a.anim, ANIMS, true);
    r.number("windup", a.windup, 0.1f, 8.0f, true);
    r.number("travel", a.travel, 0.0f, 5.0f);
    r.number("cooldown", a.cooldown, 0.2f, 600.0f, true);
    r.range("range", a.range, 80.0f);
    r.number("radius", a.radius, 0.1f, 60.0f);
    r.number("inner", a.inner, 0.0f, 60.0f);
    r.number("angle", a.halfAngle, 0.05f, PI);
    r.number("damage", a.damage, 0.0f, 50.0f);
    r.number("speed", a.speed, 1.0f, 120.0f);
    r.number("distance", a.distance, placesItself(a.kind) ? -60.0f : 0.0f, 60.0f, placesItself(a.kind));
    r.number("sky", a.sky, 0.0f, 80.0f);
    r.choice("stance", a.stance, STANCES);
    r.number("duration", a.duration, 0.0f, 120.0f);
    r.number("slow", a.slow, 0.0f, 0.9f);
    r.number("slowTime", a.slowTime, 0.0f, 20.0f);
    r.number("knockback", a.knockback, -20.0f, 20.0f);
    r.number("guard", a.guard, 0.0f, 0.9f);
    r.number("shield", a.shield, 0.0f, 100000.0f);
    r.number("spread", a.spread, 0.0f, 30.0f);
    r.number("heat", a.heat, 0.0f, 1.0f);
    r.number("mend", a.mend, 0.0f, 1.0f, heals(a.kind));
    r.number("ward", a.ward, 0.0f, 2.0f);
    if (r.has("pool")) a.pool = readPool(r.child("pool"));
    if (r.has("curse")) a.curse = readCurse(r.child("curse"));
    r.whole("count", a.count, 1, 12);
    r.whole("echoes", a.echoes, 0, 4);
    r.number("echoGap", a.echoGap, 0.2f, 5.0f);
    r.whole("minPhase", a.minPhase, 0, 9);
    r.flag("signature", a.signature);
    r.flag("opener", a.opener);
    return a;
}

void readAbilities(const Reader& r, EnemyDef& e, const EnemyCatalog& catalog) {
    if (!r.has("attack")) r.complain("'attack' fehlt");
    e.abilities.push_back(readAbility(r.child("attack"), catalog));
    for (const Reader& a : r.list("abilities")) e.abilities.push_back(readAbility(a, catalog));
    if (e.abilities.size() > size_t(MAX_ENEMY_ABILITIES)) {
        r.complain("zu viele Faehigkeiten (hoechstens " + std::to_string(MAX_ENEMY_ABILITIES) + " mit dem Grundangriff)");
        e.abilities.resize(size_t(MAX_ENEMY_ABILITIES));
    }
    size_t k = 1;
    for (const Reader& a : r.list("abilities")) {
        if (k >= e.abilities.size()) break;
        e.abilities[k++].then = a.reference("then", e.abilities);
    }
}

void readPhases(const Reader& r, EnemyDef& e) {
    float above = 1.0f;
    for (const Reader& p : r.list("phases")) {
        EnemyPhase phase;
        p.number("below", phase.below, 0.01f, 0.99f, true);
        p.number("speed", phase.speed, 0.1f, 5.0f);
        p.number("damage", phase.damage, 0.1f, 10.0f);
        p.number("haste", phase.haste, 0.1f, 10.0f);
        phase.banner = p.text("banner");
        phase.cast = p.reference("cast", e.abilities);
        if (phase.below >= above) p.complain("Phasen muessen nach fallendem 'below' sortiert sein");
        above = phase.below;
        e.phases.push_back(phase);
    }
}

void readHeat(const Reader& r, EnemyDef& e) {
    r.number("gain", e.heat.gain, 0.001f, 1.0f, true);
    r.number("cool", e.heat.cool, 0.0f, 1.0f);
    r.number("seconds", e.heat.seconds, 0.5f, 20.0f);
    r.number("exposed", e.heat.exposed, 1.0f, 5.0f);
    if (r.has("pool")) e.heat.pool = readPool(r.child("pool"));
    e.heat.cast = r.reference("cast", e.abilities);
}

EnemyDef readEnemy(const Reader& r, int faction, const EnemyCatalog& catalog) {
    EnemyDef e;
    e.faction = faction;
    e.id = r.text("id", true);
    e.name = r.text("name", true);
    e.model = r.text("model", true);
    r.whole("level", e.level, 1, 60, true);
    r.choice("rank", e.rank, RANKS, true);
    r.choice("archetype", e.archetype, ARCHETYPES, true);
    r.choice("species", e.species, SPECIES);
    r.number("scale", e.scale, 0.2f, 6.0f);
    r.number("health", e.health, 1.0f, 1.0e7f, true);
    r.number("damage", e.damage, 0.0f, 1.0e5f, true);
    r.number("defense", e.defense, 0.0f, 1.0e4f);
    r.number("poise", e.poise, 0.0f, 1.0f);
    r.number("walk", e.walk, 0.1f, 20.0f);
    r.number("run", e.run, 0.1f, 20.0f);
    r.number("aggro", e.aggro, 1.0f, 100.0f);
    r.number("leash", e.leash, 5.0f, 200.0f);
    r.number("ambush", e.ambush, 1.0f, 50.0f);
    r.number("assist", e.assist, 0.0f, 80.0f);
    r.range("preferred", e.preferred, 60.0f);
    r.number("partyHealth", e.partyHealth, 0.0f, 5.0f);
    r.number("stride", e.stride, 0.2f, 2.0f);
    if (r.has("regeneration")) {
        const Reader g = r.child("regeneration");
        g.number("rate", e.regeneration.rate, 0.0f, 0.5f, true);
        g.number("delay", e.regeneration.delay, 0.0f, 60.0f);
    }
    if (r.has("armour")) {
        const Reader g = r.child("armour");
        g.number("front", e.armour.front, 0.0f, 0.9f, true);
        g.number("back", e.armour.back, 0.0f, 0.9f);
        g.number("angle", e.armour.halfAngle, 0.1f, PI);
    }
    if (r.has("barrier")) {
        const Reader g = r.child("barrier");
        g.number("strength", e.barrier.strength, 0.01f, 2.0f, true);
        g.number("delay", e.barrier.delay, 0.5f, 60.0f);
        g.number("recharge", e.barrier.recharge, 0.1f, 30.0f);
        g.number("stagger", e.barrier.stagger, 0.3f, 20.0f);
        g.number("exposed", e.barrier.exposed, 1.0f, 5.0f);
    }
    if (r.has("flight")) {
        const Reader g = r.child("flight");
        g.number("seconds", e.flight.seconds, 1.0f, 60.0f, true);
        g.number("rest", e.flight.rest, 0.5f, 120.0f);
        g.number("height", e.flight.height, 0.5f, 6.0f);
        g.number("breakAt", e.flight.breakAt, 0.01f, 1.0f);
        g.number("stagger", e.flight.stagger, 0.3f, 20.0f);
        g.number("exposed", e.flight.exposed, 1.0f, 5.0f);
    }
    r.whole("xp", e.xp, 0, 10000000);
    e.loot = r.reference("loot", catalog.loot);
    if (r.has("patrol")) {
        const Reader p = r.child("patrol");
        p.choice("kind", e.patrol.kind, PATROLS, true);
        p.number("radius", e.patrol.radius, 0.0f, 60.0f);
        p.range("pause", e.patrol.pause, 120.0f);
        if (const JsonVal* route = p.json().get("route"))
            for (const JsonVal& stop : route->arr) {
                Vec2 at;
                if (Reader::readPoint(stop, at)) e.patrol.route.push_back(at);
                else p.complain("'route' muss aus [x, z] bestehen");
            }
        if (e.patrol.kind == PatrolKind::Route && e.patrol.route.size() < 2) p.complain("'route' braucht mindestens zwei Punkte");
    }
    if (r.has("posture")) {
        const Reader p = r.child("posture");
        p.number("spine", e.posture.spine, -1.0f, 1.2f);
        p.number("neck", e.posture.neck, -1.2f, 1.0f);
        p.number("crouch", e.posture.crouch, 0.0f, 0.4f);
        p.number("arms", e.posture.arms, -1.0f, 2.0f);
        p.number("spread", e.posture.spread, -0.5f, 1.0f);
        p.number("elbows", e.posture.elbows, 0.0f, 2.0f);
        p.number("carryLeft", e.posture.carryLeft, 0.0f, 1.0f);
        p.number("hover", e.posture.hover, 0.0f, 2.0f);
    }
    if (r.has("light")) {
        const Reader l = r.child("light");
        l.colour("colour", e.light.colour);
        l.number("strength", e.light.strength, 0.0f, 50.0f);
        if (l.has("bone")) e.light.bone = l.text("bone", true);
    }
    readAbilities(r, e, catalog);
    readPhases(r, e);
    if (r.has("heat")) readHeat(r.child("heat"), e);
    return e;
}

LootTable readLoot(const Reader& r, const EnemyCatalog& catalog) {
    LootTable t;
    t.id = r.text("id", true);
    ValueRange coins;
    r.range("coins", coins, 1.0e6f);
    t.coinsMin = int(coins.min), t.coinsMax = int(coins.max);
    for (const Reader& d : r.list("drops")) {
        LootDrop drop;
        drop.item = d.reference("item", catalog.items, true);
        d.number("chance", drop.chance, 0.0f, 1.0f);
        ValueRange count{1, 1};
        d.range("count", count, 1000.0f);
        drop.min = int(count.min), drop.max = int(count.max);
        if (drop.item >= 0) t.drops.push_back(drop);
    }
    return t;
}

RoamingGroup readGroup(const Reader& r, int faction, const EnemyCatalog& catalog) {
    RoamingGroup g;
    g.id = r.text("id", true);
    g.name = r.text("name", true);
    g.faction = faction;
    for (const Reader& m : r.list("maps")) {
        GroupPresence presence;
        presence.map = m.text("map", true);
        m.number("weight", presence.weight, 0.0f, 100.0f);
        g.presence.push_back(presence);
    }
    for (const Reader& m : r.list("members")) {
        GroupMember member;
        member.enemy = m.reference("enemy", catalog.enemies, true);
        ValueRange count{1, 1};
        m.range("count", count, float(MAX_GROUP_MEMBERS));
        member.min = int(count.min), member.max = int(count.max);
        if (member.enemy >= 0) g.members.push_back(member);
    }
    r.range("distance", g.distance, 5000.0f);
    r.number("ambush", g.ambush, 0.0f, 1.0f);
    r.whole("limit", g.limit, 1, 20);
    r.number("respawn", g.respawn, 0.0f, 86400.0f);
    if (g.presence.empty()) r.complain("'maps' fehlt");
    if (g.members.empty()) r.complain("'members' fehlt");
    int least = 0, most = 0;
    for (const GroupMember& m : g.members) least += m.min, most += m.max;
    if (least < 1 || most > MAX_GROUP_MEMBERS) r.complain("eine Gruppe braucht 1 bis " + std::to_string(MAX_GROUP_MEMBERS) + " Mitglieder");
    return g;
}

QuestDef readQuest(const Reader& r, const EnemyCatalog& catalog) {
    QuestDef q;
    q.id = r.text("id", true);
    q.name = r.text("name", true);
    q.text = r.text("text");
    q.map = r.text("map");
    q.killEnemy = r.reference("kill", catalog.enemies);
    q.collectItem = r.reference("collect", catalog.items);
    if ((q.killEnemy >= 0) == (q.collectItem >= 0)) r.complain("genau eines von 'kill' und 'collect' angeben");
    r.whole("count", q.count, 1, 10000);
    q.after = r.reference("after", catalog.quests);
    r.whole("xp", q.xp, 0, 10000000);
    r.whole("coins", q.coins, 0, 10000000);
    r.number("power", q.power, 0.0f, 1.0f);
    return q;
}

template <typename T, typename Read>
void collect(const Reader& root, const char* key, std::vector<T>& into, Read read) {
    for (const Reader& r : root.list(key)) {
        T made = read(r);
        if (indexOfId(into, made.id) >= 0) {
            r.complain("doppelte id '" + made.id + "'");
            continue;
        }
        into.push_back(std::move(made));
    }
}

void resolveSummons(const Reader& root, EnemyCatalog& catalog) {
    for (const Reader& r : root.list("enemies")) {
        const int index = indexOfId(catalog.enemies, r.text("id"));
        if (index < 0) continue;
        EnemyDef& e = catalog.enemies[size_t(index)];
        size_t k = 1;
        for (const Reader& a : r.list("abilities")) {
            if (k >= e.abilities.size()) break;
            EnemyAbility& ability = e.abilities[k++];
            ability.summon = a.reference("summon", catalog.enemies, needsSummon(ability.kind));
        }
    }
}

struct DefinitionFile {
    std::string name, text;
    double level = 0;
};

DefinitionFile readDefinitionFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    DefinitionFile file;
    file.name = path.filename().string();
    file.text = {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    JsonVal document;
    if (!parseJson(file.text, document)) return file;
    const JsonVal* faction = document.get("faction");
    const JsonVal* levels = faction ? faction->get("levels") : nullptr;
    if (const JsonVal* first = levels ? levels->at(0) : nullptr) file.level = first->num;
    return file;
}

}  // namespace

float RoamingGroup::weightOn(const std::string& map) const {
    for (const GroupPresence& p : presence)
        if (p.map == map) return p.weight;
    return 0;
}

bool RoamingGroup::has(int enemy) const {
    return std::any_of(members.begin(), members.end(), [enemy](const GroupMember& m) { return m.enemy == enemy; });
}

bool EnemyDef::rewinds() const {
    return std::any_of(abilities.begin(), abilities.end(), [](const EnemyAbility& a) { return a.kind == EnemyAbilityKind::Rewind; });
}

int EnemyFaction::groupsOn(const std::string& map) const {
    for (const FactionPresence& p : presence)
        if (p.map == map) return p.groups;
    return 0;
}

int EnemyCatalog::enemyIndex(const std::string& id) const { return indexOfId(enemies, id); }
int EnemyCatalog::propIndex(const std::string& id) const { return indexOfId(props, id); }
int EnemyCatalog::itemIndex(const std::string& id) const { return indexOfId(items, id); }
int EnemyCatalog::lootIndex(const std::string& id) const { return indexOfId(loot, id); }
int EnemyCatalog::groupIndex(const std::string& id) const { return indexOfId(groups, id); }
int EnemyCatalog::questIndex(const std::string& id) const { return indexOfId(quests, id); }

bool addEnemyDefinitions(const std::string& json, EnemyCatalog& catalog, std::vector<std::string>& problems) {
    const size_t before = problems.size();
    JsonVal document;
    if (!parseJson(json, document) || document.kind != JsonVal::Obj) {
        problems.push_back("kein gueltiges JSON");
        return false;
    }
    EnemyCatalog merged = catalog;
    const Reader root(document, "", problems);
    const Reader f = root.child("faction");
    EnemyFaction faction;
    faction.id = f.text("id", true);
    faction.name = f.text("name", true);
    faction.motto = f.text("motto");
    ValueRange levels{1, 60};
    f.range("levels", levels, 60.0f);
    faction.minLevel = int(levels.min), faction.maxLevel = int(levels.max);
    f.colour("colour", faction.colour);
    f.colour("fumes", faction.fumes);
    f.colour("sparks", faction.sparks);
    f.colour("pools", faction.pools);
    for (const Reader& p : f.list("presence")) {
        FactionPresence presence;
        presence.map = p.text("map", true);
        p.whole("groups", presence.groups, 0, 12, true);
        faction.presence.push_back(presence);
    }
    if (indexOfId(merged.factions, faction.id) >= 0) f.complain("Fraktion '" + faction.id + "' ist doppelt");
    const int factionIndex = int(merged.factions.size());
    collect(root, "props", merged.props, [](const Reader& r) {
        EnemyPropDef prop;
        prop.id = r.text("id", true);
        prop.model = r.text("model", true);
        r.number("spin", prop.spin, 0.0f, 60.0f);
        r.number("light", prop.light, 0.0f, 50.0f);
        r.colour("colour", prop.colour);
        return prop;
    });
    faction.hideout = f.reference("hideout", merged.props);
    faction.wardShard = f.reference("wardShard", merged.props);
    merged.factions.push_back(faction);

    collect(root, "items", merged.items, [](const Reader& r) {
        ItemDef item;
        item.id = r.text("id", true);
        item.name = r.text("name", true);
        r.choice("kind", item.kind, ITEM_KINDS);
        r.number("power", item.power, 0.0f, 1.0f);
        return item;
    });
    collect(root, "loot", merged.loot, [&](const Reader& r) { return readLoot(r, merged); });
    collect(root, "enemies", merged.enemies, [&](const Reader& r) { return readEnemy(r, factionIndex, merged); });
    resolveSummons(root, merged);
    collect(root, "groups", merged.groups, [&](const Reader& r) { return readGroup(r, factionIndex, merged); });
    collect(root, "quests", merged.quests, [&](const Reader& r) { return readQuest(r, merged); });
    if (problems.size() != before) return false;
    catalog = std::move(merged);
    return true;
}

EnemyCatalog loadEnemyCatalog(const std::string& directory, std::vector<std::string>& problems) {
    namespace fs = std::filesystem;
    EnemyCatalog catalog;
    std::vector<DefinitionFile> files;
    std::error_code ec;
    for (const auto& entry : fs::directory_iterator(directory, ec))
        if (entry.path().extension() == ".json") files.push_back(readDefinitionFile(entry.path()));
    std::sort(files.begin(), files.end(), [](const DefinitionFile& a, const DefinitionFile& b) { return std::tie(a.level, a.name) < std::tie(b.level, b.name); });
    for (const DefinitionFile& file : files) {
        const size_t first = problems.size();
        addEnemyDefinitions(file.text, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = file.name + problems[i];
    }
    return catalog;
}

const EnemyCatalog& enemyCatalog() {
    static const EnemyCatalog catalog = [] {
        std::vector<std::string> problems;
        EnemyCatalog loaded = loadEnemyCatalog(resolveAssetDir("enemies"), problems);
        for (const std::string& p : problems) std::cerr << "[Gegner] " << p << "\n";
        return loaded;
    }();
    return catalog;
}

bool parseEnemyAnim(const std::string& name, SkillAnim& out) {
    for (const auto& [known, value] : ANIMS)
        if (name == known) {
            out = value;
            return true;
        }
    return false;
}

const char* rankName(EnemyRank rank) {
    switch (rank) {
        case EnemyRank::Specialist: return "Spezialist";
        case EnemyRank::Elite: return "Elite";
        case EnemyRank::Boss: return "Boss";
        case EnemyRank::Common: break;
    }
    return "";
}

float defenseReduction(float defense) {
    constexpr float HALF_REDUCTION_DEFENSE = 60.0f;
    return defense / (defense + HALF_REDUCTION_DEFENSE);
}

}  // namespace game

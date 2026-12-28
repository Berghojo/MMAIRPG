#include "game/content/enemy_defs.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>

#include "engine/core/json.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/json_reader.hpp"

namespace game {
using namespace mm;

namespace {

const NameTable<EnemyRank> RANKS{{"common", EnemyRank::Common}, {"specialist", EnemyRank::Specialist}, {"elite", EnemyRank::Elite}, {"boss", EnemyRank::Boss}};
const NameTable<EnemyArchetype> ARCHETYPES{{"melee", EnemyArchetype::Melee}, {"ranged", EnemyArchetype::Ranged}, {"magic", EnemyArchetype::Magic}};
const NameTable<Species> SPECIES{{"human", Species::Human}, {"ratfolk", Species::Ratfolk}, {"automaton", Species::Automaton}};
const NameTable<BodyMaterial> BODIES{{"flesh", BodyMaterial::Flesh}, {"plate", BodyMaterial::Plate}, {"machine", BodyMaterial::Machine}, {"wood", BodyMaterial::Wood},
                                     {"plant", BodyMaterial::Plant}, {"stone", BodyMaterial::Stone}, {"spirit", BodyMaterial::Spirit},   {"hull", BodyMaterial::Hull}};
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

using Reader = JsonReader;

constexpr const char* THEME_FILE = "themes.json";
constexpr int MOST_OVERLAYS_PER_ENEMY = 2;
constexpr float ECHO_SHARE = 0.6f, EXTRA_SHOT_SHARE = 0.25f, POOL_STAY_SHARE = 0.35f;
constexpr float SHORTEST_WARNING = 0.3f;
constexpr float SMALLEST_SHARE = 0.3f, LARGEST_SHARE = 3.0f;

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

EnemyAbility readAbility(const Reader& r, const EnemyCatalog& catalog, bool overlay = false) {
    EnemyAbility a;
    a.id = r.text("id", true);
    a.name = r.text("name", true);
    r.choice("kind", a.kind, ABILITY_KINDS, true);
    r.choice("shape", a.shape, SHAPES);
    a.missile = r.reference("missile", catalog.props, needsMissile(a.kind));
    r.choice("anim", a.anim, ANIMS, true);
    r.number("windup", a.windup, 0.1f, 8.0f, true);
    r.number("travel", a.travel, 0.0f, 5.0f);
    r.number("cooldown", a.cooldown, 0.2f, 600.0f, !overlay);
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
    r.flag("fleeing", a.whileFleeing);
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
    r.choice("rank", e.rank, RANKS, true);
    r.choice("archetype", e.archetype, ARCHETYPES, true);
    r.choice("species", e.species, SPECIES);
    if (e.species == Species::Automaton) e.body = BodyMaterial::Machine;
    r.choice("body", e.body, BODIES);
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

bool scattersShots(EnemyAbilityKind kind) {
    return kind == EnemyAbilityKind::Throw || kind == EnemyAbilityKind::Barrage || kind == EnemyAbilityKind::Trap;
}

float hitsPerUse(const EnemyAbility& a) {
    const float shots = scattersShots(a.kind) ? 1.0f + EXTRA_SHOT_SHARE * float(a.count - 1) : 1.0f;
    return shots * (1.0f + ECHO_SHARE * float(a.echoes));
}

float poolValue(const EnemyAbility& a) { return a.pool.damage * a.pool.seconds * POOL_STAY_SHARE; }

bool harms(EnemyAbilityKind kind) {
    switch (kind) {
        case EnemyAbilityKind::Strike:
        case EnemyAbilityKind::Area:
        case EnemyAbilityKind::Barrage:
        case EnemyAbilityKind::Throw:
        case EnemyAbilityKind::Lob:
        case EnemyAbilityKind::Trap:
        case EnemyAbilityKind::Leap:
        case EnemyAbilityKind::Charge:
        case EnemyAbilityKind::Blink: return true;
        default: return false;
    }
}

void inheritBudget(const Reader& r, const EnemyAbility& replaced, EnemyAbility& made) {
    for (const char* key : {"damage", "cooldown", "heat", "minPhase", "signature", "opener"})
        if (r.has(key)) r.complain(std::string("'") + key + "' erbt die Faehigkeit von der ersetzten");
    made.cooldown = replaced.cooldown;
    made.heat = replaced.heat;
    made.minPhase = replaced.minPhase;
    made.signature = replaced.signature;
    made.opener = replaced.opener;
    made.stance = replaced.stance;
    if (!r.has("range")) made.range = replaced.range;
    if (!r.has("curse")) made.curse = replaced.curse;
    if (!r.has("ward")) made.ward = replaced.ward;
}

void balanceDamage(const Reader& r, const EnemyAbility& replaced, EnemyAbility& made) {
    const float budget = abilityUseValue(replaced);
    if (budget <= 0 || !harms(replaced.kind)) {
        r.complain("ersetzt werden nur angreifende Faehigkeiten, '" + replaced.id + "' macht keinen Schaden");
        return;
    }
    if (!harms(made.kind)) r.complain("'" + made.id + "' muss angreifen");
    if (made.windup < SHORTEST_WARNING) r.complain("'" + made.id + "' braucht ein sichtbares Ausholen");
    made.damage = std::max(0.0f, budget - poolValue(made)) / hitsPerUse(made);
    if (std::abs(abilityUseValue(made) - budget) > THEME_STRENGTH_TOLERANCE * budget)
        r.complain("der Pfuhl von '" + made.id + "' ist staerker als die ersetzte Faehigkeit");
}

int abilityNamed(const EnemyDef& def, const std::string& id) { return indexOfId(def.abilities, id); }

void readOverlay(const Reader& r, const EnemyCatalog& catalog, EnemyTheme& theme, float waveShare, std::vector<EnemyDef>& variants) {
    const int enemy = r.reference("enemy", catalog.enemies, true);
    const std::string replaces = r.text("replaces", true);
    if (enemy < 0) return;
    const EnemyDef& base = catalog.enemies[size_t(enemy)];
    const int slot = abilityNamed(base, replaces);
    if (slot <= 0) {
        r.complain("'" + base.id + "' hat keine ersetzbare Faehigkeit '" + replaces + "' (der Grundangriff bleibt)");
        return;
    }
    if (theme.variantOf[size_t(enemy)] < 0) {
        theme.variantOf[size_t(enemy)] = int(variants.size());
        variants.push_back(base);
    }
    EnemyDef& variant = variants[size_t(theme.variantOf[size_t(enemy)])];
    if (variant.abilities[size_t(slot)].id != replaces) {
        r.complain("'" + replaces + "' wird zweimal ersetzt");
        return;
    }
    const Reader a = r.child("ability");
    EnemyAbility made = readAbility(a, catalog, true);
    inheritBudget(a, base.abilities[size_t(slot)], made);
    balanceDamage(a, base.abilities[size_t(slot)], made);
    float measured = 1.0f;
    r.number("share", measured, SMALLEST_SHARE, LARGEST_SHARE);
    made.damage *= measured * waveShare;
    made.pool.damage *= measured * waveShare;
    made.then = a.reference("then", base.abilities);
    if (abilityNamed(variant, made.id) >= 0) a.complain("doppelte id '" + made.id + "'");
    variant.abilities[size_t(slot)] = made;
    int swapped = 0;
    for (size_t k = 0; k < variant.abilities.size(); ++k) swapped += variant.abilities[k].id != base.abilities[k].id ? 1 : 0;
    if (swapped > MOST_OVERLAYS_PER_ENEMY) r.complain("hoechstens " + std::to_string(MOST_OVERLAYS_PER_ENEMY) + " Faehigkeiten je Gegner");
}

EnemyTheme readTheme(const Reader& r, const EnemyCatalog& catalog, std::vector<EnemyDef>& variants) {
    EnemyTheme theme;
    theme.id = r.text("id", true);
    theme.name = r.text("name", true);
    r.colour("colour", theme.colour);
    if (r.has("motes")) {
        const Reader m = r.child("motes");
        m.number("rise", theme.motes.rise, -2.0f, 4.0f);
        m.number("size", theme.motes.size, 0.02f, 0.3f);
        m.number("rate", theme.motes.rate, 0.0f, 1.0f);
        m.flag("glow", theme.motes.glow);
    }
    theme.variantOf.assign(catalog.enemies.size(), -1);
    float waveShare = 1.0f;
    r.number("share", waveShare, SMALLEST_SHARE, LARGEST_SHARE);
    for (const Reader& o : r.list("overlays")) readOverlay(o, catalog, theme, waveShare, variants);
    if (r.list("overlays").empty()) r.complain("'overlays' fehlt");
    return theme;
}

struct DefinitionFile {
    std::string name, text;
};

DefinitionFile readDefinitionFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    DefinitionFile file;
    file.name = path.filename().string();
    file.text = {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    return file;
}

void inheritMotions(const EnemyDef& origin, EnemyDef& variant) {
    variant.motions = origin.motions;
    for (size_t i = 0; i < variant.abilities.size() && i < origin.abilities.size(); ++i)
        variant.abilities[i].clip = variant.abilities[i].anim == origin.abilities[i].anim ? origin.abilities[i].clip : nullptr;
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
int EnemyCatalog::themeIndex(const std::string& id) const { return indexOfId(themes, id); }

bool EnemyCatalog::overlaid(int enemyId, int themeId) const {
    const EnemyTheme* found = theme(themeId);
    return found && enemyId >= 0 && enemyId < int(found->variantOf.size()) && found->variantOf[size_t(enemyId)] >= 0;
}

float abilityUseValue(const EnemyAbility& ability) { return ability.damage * hitsPerUse(ability) + poolValue(ability); }

bool addEnemyThemes(const std::string& json, EnemyCatalog& catalog, std::vector<std::string>& problems) {
    const size_t before = problems.size();
    JsonVal document;
    if (!parseJson(json, document) || document.kind != JsonVal::Obj) {
        problems.push_back(": kein gueltiges JSON");
        return false;
    }
    const Reader root(document, "", problems);
    std::vector<EnemyTheme> themes = catalog.themes;
    std::vector<EnemyDef> variants = catalog.variants;
    for (const Reader& r : root.list("themes")) {
        EnemyTheme theme = readTheme(r, catalog, variants);
        if (indexOfId(themes, theme.id) >= 0) r.complain("Thema '" + theme.id + "' ist doppelt");
        themes.push_back(std::move(theme));
    }
    if (problems.size() != before) return false;
    catalog.themes = std::move(themes);
    catalog.variants = std::move(variants);
    return true;
}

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
    std::sort(files.begin(), files.end(), [](const DefinitionFile& a, const DefinitionFile& b) { return a.name < b.name; });
    const auto themed = std::stable_partition(files.begin(), files.end(), [](const DefinitionFile& file) { return file.name != THEME_FILE; });
    for (auto file = files.begin(); file != files.end(); ++file) {
        const size_t first = problems.size();
        if (file < themed) addEnemyDefinitions(file->text, catalog, problems);
        else addEnemyThemes(file->text, catalog, problems);
        for (size_t i = first; i < problems.size(); ++i) problems[i] = file->name + problems[i];
    }
    return catalog;
}

void attachEnemyMotions(const std::string& directory, EnemyCatalog& catalog, std::vector<std::string>& problems) {
    for (EnemyDef& def : catalog.enemies) {
        auto motions = std::make_shared<EnemyMotions>(loadEnemyMotions(directory, def.id, problems));
        for (EnemyClip& clip : motions->abilities) {
            const int ability = indexOfId(def.abilities, clip.name);
            if (ability >= 0) clip.anim = def.abilities[size_t(ability)].anim;
            else problems.push_back(def.id + "." + clip.name + ": diese Faehigkeit gibt es nicht");
        }
        for (EnemyAbility& ability : def.abilities) {
            ability.clip = motions->find(ability.id);
            if (!ability.clip) problems.push_back(def.id + "." + ability.id + ": Bewegung fehlt");
        }
        def.motions = std::move(motions);
    }
    for (const EnemyTheme& theme : catalog.themes)
        for (size_t i = 0; i < theme.variantOf.size(); ++i)
            if (theme.variantOf[i] >= 0) inheritMotions(catalog.enemies[i], catalog.variants[size_t(theme.variantOf[i])]);
}

const EnemyCatalog& enemyCatalog() {
    static const EnemyCatalog catalog = [] {
        std::vector<std::string> problems;
        EnemyCatalog loaded = loadEnemyCatalog(resolveAssetDir("enemies"), problems);
        attachEnemyMotions(resolveAssetDir("anims/enemies"), loaded, problems);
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

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <set>

#include "engine/terrain/heightfield.hpp"
#include "game/content/asset_paths.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/sim/ability_library.hpp"
#include "game/sim/skill_points.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {

constexpr float TICK = 1.0f / 60.0f;

const EnemyCatalog& foes() {
    static const EnemyCatalog catalog = [] {
        std::vector<std::string> problems;
        return loadEnemyCatalog(resolveAssetDir("enemies"), problems);
    }();
    return catalog;
}

Heightfield flatGround() {
    Heightfield hf;
    hf.plateau.x0 = hf.plateau.z0 = -400.0f;
    hf.plateau.x1 = hf.plateau.z1 = 400.0f;
    hf.plateau.height = 10.0f;
    hf.plateau.blend = 20.0f;
    return hf;
}

int favouredWay = 1;

/** The points of `level` spent the way a player would: one path of all five abilities first, then whatever opens next. */
EvolutionProgress spentPoints(ClassId cls, int direction, int level, int nodes = EVOLUTION_NODES) {
    EvolutionProgress progress;
    int coins = 0;
    const auto take = [&](int slot, int node) {
        const AbilityDefinition* ability = abilityLibrary().find(classDef(cls).skills[size_t(slot)].id);
        const AbilityBuild route = ability ? skillPoints().route(*ability, progress.of(cls, slot), node) : AbilityBuild{};
        for (int round = 0; round < EVOLUTION_NODES; ++round) {
            bool any = false;
            for (int n = 0; n < EVOLUTION_NODES; ++n)
                if (route.nodes[size_t(n)] && !progress.of(cls, slot).nodes[size_t(n)])
                    any |= skillPoints().apply(progress, {EvolutionRequest::Kind::Invest, cls, uint8_t(slot), uint8_t(n)}, level, coins) == EvolutionAnswer::Granted;
            if (!any) return;
        }
    };
    if (abilityLibrary().find(classDef(cls).skills[0].id)->tiered(entryNode(direction))) {
        for (int ring = 0; ring < EVOLUTION_RINGS; ++ring)
            for (int slot = 0; slot < SKILL_SLOTS; ++slot) take(slot, webNode(direction * SPOKES_PER_DIRECTION + favouredWay, ring));
        return progress;
    }
    for (int rank = 1; rank <= EVOLUTION_RANKS; ++rank)
        for (int slot = 0; slot < SKILL_SLOTS; ++slot) take(slot, rankNode(direction, rank));
    for (int k = 0; k < nodes; ++k)
        for (int slot = 0; slot < SKILL_SLOTS; ++slot)
            skillPoints().apply(progress, {EvolutionRequest::Kind::Invest, cls, uint8_t(slot), uint8_t((direction * NODES_PER_DIRECTION + k) % EVOLUTION_NODES)}, level, coins);
    return progress;
}

struct Pit {
    Heightfield hf = flatGround();
    WorldSim sim;
    int notices = 0;
    explicit Pit(ClassId cls = ClassId::Ronin, uint32_t seed = 5) : sim(hf, seed, [](float, float, float, std::vector<Collider>&) {}) {
        sim.enemyGroupsTarget = 0;
        sim.setEnemies(&foes());
        sim.spawnPlayer("Held", {0, 0}, cls);
        sim.keepHeroUnharmed(true);
    }
    void fight(float seconds) {
        for (float t = 0; t < seconds; t += TICK) step();
    }
    void step() {
        sim.update(TICK, sim.player().alive() ? sim.botIntent(sim.player(), TICK) : Intent{});
        notices += int(sim.notices().size());
    }
    int standing() const {
        int count = 0;
        for (const Actor& a : sim.actors()) count += a.enemy.trial && a.alive() ? 1 : 0;
        return count;
    }
};

struct Bout {
    float seconds = 0, health = 0, might = 1, stats = 1;
};

Bout clearHorde(ClassId cls, int level, int direction) {
    Bout sum;
    for (const uint32_t seed : {3u, 11u}) {
        Pit pit(cls, seed);
        pit.sim.followServer(direction < 0 ? EvolutionProgress{} : spentPoints(cls, direction, level), level, 0);
        pit.step();
        sum.might = heroMight(pit.sim.player());
        sum.stats = pit.sim.player().boosts.factor(HeroStat::Attack);
        pit.sim.enterTrial();
        pit.sim.callHorde();
        for (float t = 0; pit.sim.trial().left() > 0 && t < 240; t += TICK) pit.step();
        sum.seconds += pit.sim.trial().time / 2;
        sum.health += pit.sim.trial().damage / 2;
    }
    return sum;
}

constexpr int WHOLE_KIT = -1;
constexpr uint32_t SHOWING_SEEDS = 8;

struct Showing {
    float seconds = 0, suffered = 0, lowest = 0;
    int bouts = 0, falls = 0, unfinished = 0;
    std::array<int, SKILL_SLOTS> casts{};
};

void lockSkill(Actor& hero, int slot) {
    constexpr float FOR_THE_WHOLE_BOUT = 999;
    if (slot == WHOLE_KIT) return;
    hero.cooldown[size_t(slot)] = FOR_THE_WHOLE_BOUT;
    hero.drained[size_t(slot)] = 99;
}

void watchBout(Pit& pit, int locked, bool alone, float limit, Showing& sum, const std::function<bool()>& over) {
    std::set<int> fallen;
    float t = 0, lowest = 1;
    for (; t < limit && !over(); t += TICK) {
        lockSkill(pit.sim.player(), locked);
        const float before = pit.sim.player().hp;
        pit.step();
        Actor& hero = pit.sim.player();
        sum.suffered += std::max(0.0f, before - hero.hp) / hero.maxHp;
        if (alone) hero.hp = hero.maxHp;
        for (const Actor& a : pit.sim.actors()) {
            if (a.slot < 0 || a.faction != Faction::Player) continue;
            lowest = std::min(lowest, a.hp / a.maxHp);
            if (!a.alive()) fallen.insert(a.id);
        }
        for (const CombatEvent& e : pit.sim.events())
            if (e.type == CombatEvent::Skill && e.attacker == hero.id && e.skill >= 0 && e.skill < SKILL_SLOTS) ++sum.casts[size_t(e.skill)];
    }
    sum.seconds += t, sum.lowest += lowest, sum.falls += int(fallen.size()), ++sum.bouts;
    sum.unfinished += over() ? 0 : 1;
}

std::unique_ptr<Pit> pitFor(ClassId cls, int direction, uint32_t seed, int party) {
    constexpr int LEVEL = 60;
    auto pit = std::make_unique<Pit>(cls, seed);
    pit->sim.keepHeroUnharmed(false);
    pit->sim.followServer(direction < 0 ? EvolutionProgress{} : spentPoints(cls, direction, LEVEL, NODES_PER_DIRECTION), LEVEL, 0);
    if (party > 1) pit->sim.fillParty(party);
    pit->step();
    return pit;
}

Showing againstHorde(ClassId cls, int direction, int locked, int party) {
    Showing sum;
    for (uint32_t seed = 3; seed < 3 + SHOWING_SEEDS; ++seed) {
        const auto pit = pitFor(cls, direction, seed, party);
        pit->sim.setTrialRules({.faction = -1, .size = party > 1 ? 2 : 1, .waves = false});
        pit->sim.enterTrial();
        pit->sim.callHorde();
        watchBout(*pit, locked, party == 1, 150, sum, [&] { return pit->sim.trial().left() <= 0; });
    }
    return sum;
}

Showing againstBoss(ClassId cls, int direction, int locked) {
    Showing sum;
    for (uint32_t seed = 3; seed < 3 + SHOWING_SEEDS; ++seed) {
        const int def = foes().enemyIndex(seed % 2 ? "scrap_baron" : "mire_warden");
        const auto pit = pitFor(cls, direction, seed, 1);
        const int id = pit->sim.spawnEnemy(def, {8, 0});
        watchBout(*pit, locked, true, 150, sum, [&] { const Actor* foe = pit->sim.find(id); return !foe || !foe->alive(); });
    }
    return sum;
}

void reportShowing(const char* scene, ClassId cls, int direction, int locked, const Showing& s) {
    const float bouts = float(std::max(1, s.bouts)), minutes = std::max(s.seconds, 0.1f) / 60;
    std::printf("PROBE %s %s Pfad %d ohne %d: %.1f s, offen %d, verloren %.2f Leben/min, tiefster Stand %.2f, gefallen %d, Einsaetze/min", scene, classDef(cls).name, direction, locked, double(s.seconds / bouts), s.unfinished,
                double(s.suffered / minutes), double(s.lowest / bouts), s.falls);
    for (const int casts : s.casts) std::printf(" %.1f", double(float(casts) / minutes));
    std::printf("\n");
    std::fflush(stdout);
}

}  // namespace

TEST("Testarena: eine Horde kommt auf Zuruf, faellt und bringt weder Beute noch Erfahrung") {
    Pit pit;
    CHECK_EQ(pit.sim.callHorde(), 0);
    CHECK(pit.sim.enterTrial());
    CHECK(!pit.sim.enterTrial());
    pit.fight(3);
    CHECK_EQ(pit.standing(), 0);
    CHECK_EQ(pit.sim.callHorde(), HORDE_SIZES[1]);
    pit.fight(2);
    CHECK_EQ(pit.standing() + pit.sim.trial().slain + int(pit.sim.trial().reserves.size()), HORDE_SIZES[1]);
    for (float t = 0; pit.sim.trial().left() > 0 && t < 240; t += TICK) pit.step();
    CHECK_EQ(pit.sim.trial().left(), 0);
    CHECK(pit.sim.trial().slain >= HORDE_SIZES[1]);
    CHECK_EQ(pit.sim.progress().xp, 0);
    CHECK_EQ(pit.sim.progress().coins, 0);
    CHECK_EQ(pit.notices, 0);
    pit.fight(8);
    CHECK_EQ(pit.sim.trial().wave, 1);
}

TEST("Testarena: Wellen folgen von selbst, zwei Rufe legen sich uebereinander, das Verlassen raeumt auf") {
    Pit pit;
    pit.sim.setTrialRules({.faction = 2, .size = 3, .waves = false});
    CHECK(pit.sim.enterTrial());
    pit.sim.callHorde(), pit.sim.callHorde();
    CHECK_EQ(pit.sim.trial().left(), 2 * HORDE_SIZES[3]);
    for (int i = 0; i < 120; ++i) {
        pit.sim.update(TICK, PlayerInput{});
        CHECK(pit.standing() <= MOST_IN_TRIAL + 8);
    }
    CHECK(pit.standing() > 30);
    for (const Actor& a : pit.sim.actors())
        if (a.enemy.trial) CHECK_EQ(foes().enemies[size_t(a.enemy.def)].faction, 2);
    pit.sim.leaveTrial();
    CHECK_EQ(pit.standing(), 0);
    CHECK(!pit.sim.trial().active);
    CHECK_EQ(pit.sim.trial().rules.faction, 2);

    pit.sim.setTrialRules({.faction = -1, .size = 0, .waves = true});
    CHECK(pit.sim.enterTrial());
    pit.sim.callHorde();
    for (float t = 0; pit.sim.trial().wave < 3 && t < 240; t += TICK) pit.step();
    CHECK(pit.sim.trial().wave >= 3);
}

TEST("Testarena: ein gefallener Held steht in der Arena wieder auf, und die Horde ist noch da") {
    Pit pit;
    pit.sim.keepHeroUnharmed(false);
    pit.sim.setTrialRules({.faction = -1, .size = 3, .waves = false});
    pit.sim.enterTrial();
    pit.sim.callHorde();
    for (float t = 0; pit.sim.trial().falls == 0 && t < 240; t += TICK) pit.sim.update(TICK, PlayerInput{});
    CHECK_EQ(pit.sim.trial().falls, 1);
    CHECK(pit.sim.player().alive());
    CHECK(length(Vec2{pit.sim.player().anim.pos.x, pit.sim.player().anim.pos.z} - pit.sim.trial().at) < 8);
    CHECK(pit.sim.trial().left() > 0);
}

TEST("Gegner: Leben waechst mit Stufe und Faehigkeitsnetz, aber langsamer als der Schaden") {
    const auto enemyHealth = [](int level, int direction, float& might) {
        Pit pit(ClassId::Ronin);
        pit.sim.followServer(direction < 0 ? EvolutionProgress{} : spentPoints(ClassId::Ronin, direction, level), level, 0);
        pit.step();
        might = heroMight(pit.sim.player());
        const int id = pit.sim.spawnEnemy(foes().enemyIndex("scrap_baron"), {8, 0});
        pit.fight(0.3f);
        return pit.sim.find(id)->maxHp / foes().enemy(foes().enemyIndex("scrap_baron"))->health;
    };
    float fresh = 0, seasoned = 0, evolved = 0;
    CHECK_NEAR(enemyHealth(1, -1, fresh), 1.0f, 0.01f);
    CHECK_NEAR(fresh, 1.0f, 0.001f);
    const float byLevel = enemyHealth(60, -1, seasoned), byWeb = enemyHealth(60, 1, evolved);
    CHECK(byLevel > 1.5f && byLevel < seasoned);
    CHECK(evolved > 2 * seasoned);
    CHECK(byWeb > 1.5f * byLevel && byWeb < 0.6f * evolved);
}

TEST("Testarena: auch wer beim Auftauchen getroffen wird, hat schon sein volles Leben") {
    Pit pit;
    pit.sim.followServer({}, 60, 0);
    pit.step();
    pit.sim.enterTrial();
    pit.sim.callHorde();
    pit.sim.update(TICK, PlayerInput{});
    pit.sim.update(TICK, PlayerInput{});
    int seen = 0;
    for (const Actor& a : pit.sim.actors()) {
        if (!a.enemy.trial) continue;
        CHECK(a.maxHp > 1.5f * foes().enemies[size_t(a.enemy.def)].health * a.enemy.health());
        CHECK_NEAR(a.hp, a.maxHp, 0.01f);
        ++seen;
    }
    CHECK(seen > 0);
}

TEST("Testarena: Messprotokoll Zeit je Horde (nur mit MM_HORDE_PROBE=<Klasse 0..4>[,<Pfad>[,<Richtung 0..2>]])") {
    const char* wanted = std::getenv("MM_HORDE_PROBE");
    if (!wanted) return;
    int classIndex = 0, only = -2;
    std::sscanf(wanted, "%d,%d,%d", &classIndex, &only, &favouredWay);
    const ClassId cls = ClassId(classIndex);
    for (const int level : {1, 60})
        for (int direction = -1; direction < abilityLibrary().find(classDef(cls).skills[0].id)->paths; ++direction) {
            if (only > -2 && (direction != only || level == 1)) continue;
            const Bout b = clearHorde(cls, level, direction);
            std::printf("MESSUNG %s Stufe %d Pfad %d: %.1f s, %.0f Schaden, %.0f je s, Macht %.2f, Angriff %.2f\n", classDef(cls).name, level, direction, b.seconds, b.health, b.health / b.seconds, b.might, b.stats);
        }
}

TEST("Testarena: Messprotokoll was jede Faehigkeit beitraegt (nur mit MM_SKILL_PROBE=<Klasse 0..4>,<Pfad -1..2>)") {
    const char* wanted = std::getenv("MM_SKILL_PROBE");
    int classIndex = 0, direction = -1;
    if (!wanted || std::sscanf(wanted, "%d,%d", &classIndex, &direction) != 2) return;
    const ClassId cls = ClassId(classIndex);
    for (int locked = WHOLE_KIT; locked < SKILL_SLOTS; ++locked) {
        reportShowing("Horde", cls, direction, locked, againstHorde(cls, direction, locked, 1));
        reportShowing("Boss", cls, direction, locked, againstBoss(cls, direction, locked));
        reportShowing("Gruppe", cls, direction, locked, againstHorde(cls, direction, locked, PARTY_SIZE));
    }
}

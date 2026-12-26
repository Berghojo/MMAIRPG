#include <cmath>
#include <cstdio>
#include <cstdlib>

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

/** The points of `level` spent the way a player would: one path of all five abilities first, then whatever opens next. */
EvolutionProgress spentPoints(ClassId cls, int direction, int level) {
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
    for (int rank = 1; rank <= EVOLUTION_RANKS; ++rank)
        for (int slot = 0; slot < SKILL_SLOTS; ++slot) take(slot, rankNode(direction, rank));
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        for (int slot = 0; slot < SKILL_SLOTS; ++slot)
            skillPoints().apply(progress, {EvolutionRequest::Kind::Invest, cls, uint8_t(slot), uint8_t(n)}, level, coins);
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

TEST("Testarena: Messprotokoll Zeit je Horde (nur mit MM_HORDE_PROBE=<Klasse 0..4>)") {
    const char* wanted = std::getenv("MM_HORDE_PROBE");
    if (!wanted) return;
    const ClassId cls = ClassId(std::atoi(wanted));
    for (const int level : {1, 60})
        for (int direction = -1; direction < EVOLUTION_DIRECTIONS; ++direction) {
            const Bout b = clearHorde(cls, level, direction);
            std::printf("MESSUNG %s Stufe %d Pfad %d: %.1f s, %.0f Schaden, %.0f je s, Macht %.2f, Angriff %.2f\n", classDef(cls).name, level, direction, b.seconds, b.health, b.health / b.seconds, b.might, b.stats);
        }
}

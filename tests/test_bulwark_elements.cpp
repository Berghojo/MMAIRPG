#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "game/content/ability_effects.hpp"
#include "game/sim/ability_library.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float TICK = 1.0f / 60;
constexpr Vec2 AHEAD{0, -1};
constexpr Vec2 RIGHT{1, 0};
constexpr float STURDY = 100000.0f;
constexpr int PISTON = 0, BASTION = 1, QUAKE = 3;
constexpr int LIGHTNING = 3, WATER = 4, THORNS = 5;

struct Field {
    Heightfield hf;
    std::unique_ptr<WorldSim> sim;
    Vec3 start;
    std::vector<int> foes;

    Field() {
        hf.seed = 1337;
        sim = std::make_unique<WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->enemyGroupsTarget = 0;
        sim->setCriticalHits(false);
        sim->spawnPlayer("P", sim->findSpawn(0, 0), ClassId::Bollwerk);
        sim->update(TICK, {});
        start = hero().anim.pos;
        hero().anim.yaw = PI;
    }
    Actor& hero() { return sim->player(); }
    Actor& foe(int k) { return *sim->find(foes[size_t(k)]); }
    void learn(int slot, int direction, int rank) {
        EvolutionProgress evolution = sim->progress().evolution;
        evolution.builds[abilityLibrary().find(classDef(ClassId::Bollwerk).skills[size_t(slot)].id)->id] = AbilityBuild{}.with(direction, rank);
        sim->adoptEvolution(evolution);
    }
    Vec3 place(float ahead, float aside) const {
        const Vec2 at = Vec2{start.x, start.z} + AHEAD * ahead + RIGHT * aside;
        return {at.x, hf.height(at.x, at.y), at.y};
    }
    int bring(float ahead, float aside) {
        const Vec3 at = place(ahead, aside);
        const int id = sim->addExternal("Ziel", {at.x, at.z}, STURDY, 0.02f);
        Actor& a = *sim->find(id);
        a.faction = Faction::Hostile;
        a.hp = a.maxHp = STURDY;
        foes.push_back(id);
        return int(foes.size()) - 1;
    }
    void move(int k, float ahead, float aside) { foe(k).anim.pos = place(ahead, aside); }
    float lost(int k) { return STURDY - foe(k).hp; }
    int flourishes(BodyFlourish kind) {
        return int(std::count_if(sim->events().begin(), sim->events().end(), [&](const CombatEvent& e) { return e.type == CombatEvent::Flourish && BodyFlourish(e.step) == kind; }));
    }
    int run(float seconds, BodyFlourish counted = BodyFlourish::Clash, const PlayerInput& in = {}) {
        int seen = 0;
        for (int i = 0; i < int(std::lround(seconds / TICK)); ++i) {
            hero().regenDelay = 100;
            for (const int id : foes) sim->find(id)->attackCooldown = 100;
            sim->update(TICK, in);
            seen += flourishes(counted);
        }
        return seen;
    }
    int cast(int slot, float seconds = 1.0f, int target = 0) {
        hero().anim.pos = start;
        hero().anim.yaw = PI;
        hero().ability = {};
        hero().cooldown = {};
        CHECK(sim->useSkill(hero(), slot, foes.empty() ? 0 : foes[size_t(target)]));
        return run(seconds);
    }
    void shootAtHero(int by, float damage, const PlayerInput& in = {}) {
        constexpr float FROM = 1.5f;
        Projectile shot;
        shot.owner = foes[size_t(by)], shot.from = Faction::Hostile;
        shot.pos = hero().anim.pos + Vec3{0, 1.2f, -FROM};
        shot.dir = {0, 1}, shot.speed = 30, shot.damage = damage;
        sim->launch(shot);
        run(0.15f, BodyFlourish::ThornStrike, in);
    }
    float distance(int a, int b) { return length(Vec2{foe(a).anim.pos.x - foe(b).anim.pos.x, foe(a).anim.pos.z - foe(b).anim.pos.z}); }
};
}  // namespace

TEST("Entwicklung Bollwerk: zwei geladene Gegner krachen einmal zusammen und verlieren die Ladung") {
    Field f;
    f.learn(PISTON, LIGHTNING, 1);
    const int first = f.bring(2.4f, 0), second = f.bring(2.4f, 20.0f);
    CHECK_EQ(f.cast(PISTON), 0);
    CHECK(f.foe(first).fx.polarTime > 0);
    CHECK(f.foe(second).fx.polarTime <= 0);
    f.move(first, 2.4f, 5.0f);
    f.move(second, 2.4f, 0);
    const float firstBefore = f.lost(first), secondBefore = f.lost(second);
    const float apart = f.distance(first, second);
    CHECK_EQ(f.cast(PISTON, 1.0f, second), 2);
    CHECK(f.lost(first) > firstBefore + 20);
    CHECK(f.lost(second) > secondBefore + 20);
    CHECK(f.distance(first, second) <= apart);
    CHECK(f.foe(first).fx.polarTime <= 0 && f.foe(second).fx.polarTime <= 0);
}

TEST("Entwicklung Bollwerk: eine einzelne Ladung verpufft bei gewoehnlichen Gegnern") {
    Field f;
    f.learn(PISTON, LIGHTNING, 1);
    const int only = f.bring(2.4f, 0);
    f.cast(PISTON);
    const float after = f.lost(only);
    CHECK_EQ(f.run(8.0f), 0);
    CHECK(f.lost(only) <= after + 0.01f);
    CHECK(f.foe(only).fx.polarTime <= 0);
}

TEST("Entwicklung Bollwerk: ein allein geladener Boss entlaedt sich mit vollem Schaden und bleibt stehen") {
    Field f;
    f.learn(PISTON, LIGHTNING, 1);
    const int boss = f.bring(2.4f, 0);
    f.foe(boss).kind = EnemyKind::Boss;
    f.cast(PISTON);
    const float after = f.lost(boss);
    const Vec3 stood = f.foe(boss).anim.pos;
    CHECK_EQ(f.run(8.0f), 1);
    CHECK(f.lost(boss) > after + 15);
    CHECK(length(f.foe(boss).anim.pos - stood) < 0.3f);
}

TEST("Entwicklung Bollwerk: die Gewitterfront laedt mehrere und laesst sie paarweise zusammenkrachen") {
    Field f;
    f.learn(BASTION, LIGHTNING, 3);
    for (const float aside : {-3.0f, -1.0f, 1.0f, 3.0f}) f.bring(3.0f, aside);
    CHECK(f.cast(BASTION, 2.0f) >= 4);
}

TEST("Entwicklung Bollwerk: der Strom reicht einen Anteil jedes direkten Treffers weiter") {
    Field f;
    f.learn(PISTON, WATER, 1);
    const int struck = f.bring(2.4f, 0), far = f.bring(2.4f, 4.0f);
    f.cast(PISTON);
    CHECK(f.lost(struck) > 10);
    CHECK_NEAR(f.lost(far), 0.3f * f.lost(struck), 0.5f);
    CHECK(f.foe(struck).fx.currentTime > 0 && f.foe(far).fx.currentTime > 0);
}

TEST("Entwicklung Bollwerk: trifft ein Schlag viele im Strom, wandert nur der haerteste Treffer weiter") {
    Field alone;
    alone.learn(PISTON, WATER, 1);
    alone.bring(2.4f, 0);
    alone.cast(PISTON);
    const float blow = alone.lost(0);
    Field f;
    f.learn(PISTON, WATER, 1);
    for (const float aside : {0.0f, -0.6f, 0.6f}) f.bring(2.4f, aside);
    f.cast(PISTON);
    for (int k = 0; k < 3; ++k) CHECK(f.lost(k) <= blow * 1.3f + 0.5f);
    CHECK_NEAR(f.lost(0) + f.lost(1) + f.lost(2), blow * 3.0f + 2 * 0.3f * blow, 1.0f);
}

TEST("Entwicklung Bollwerk: am Ende des Stroms bricht der Sog, staerker je mehr er getragen hat") {
    const auto undertow = [](bool strikes) {
        Field f;
        f.learn(PISTON, WATER, 2);
        const int near = f.bring(2.4f, 0);
        f.bring(2.4f, 3.0f);
        f.cast(PISTON);
        if (!strikes) f.hero().fx.undertowCarried = 0;
        else f.hero().fx.undertowCarried = 1000;
        const float before = f.lost(near);
        CHECK_EQ(f.run(6.0f, BodyFlourish::Undertow), 1);
        CHECK(f.foe(near).fx.currentTime <= 0);
        CHECK_EQ(f.hero().fx.undertowSlots, 0);
        return f.lost(near) - before;
    };
    const float weak = undertow(false), strong = undertow(true);
    CHECK(weak > 5);
    CHECK_NEAR(strong, weak / 0.4f, 1.0f);
}

TEST("Entwicklung Bollwerk: jede Dorne verletzt einmal den Angreifer") {
    Field f;
    f.learn(PISTON, THORNS, 1);
    const int foe = f.bring(2.4f, 0);
    f.cast(PISTON);
    CHECK_EQ(f.hero().fx.thorns, 1);
    const float before = f.lost(foe);
    f.hero().hp = f.hero().maxHp = STURDY;
    f.shootAtHero(foe, 5);
    CHECK_EQ(f.hero().fx.thorns, 0);
    CHECK_NEAR(f.lost(foe) - before, 10.0f * f.hero().boosts.factor(HeroStat::Attack), 2.0f);
    const float after = f.lost(foe);
    f.shootAtHero(foe, 5);
    CHECK_NEAR(f.lost(foe), after, 0.01f);
}

TEST("Entwicklung Bollwerk: mit erhobenem Schild wachsen Dornen bis hoechstens zehn") {
    Field f;
    f.learn(BASTION, THORNS, 1);
    f.hero().ability = {};
    f.hero().cooldown = {};
    PlayerInput hold;
    hold.aim = AHEAD;
    hold.skill = hold.heldSkill = BASTION;
    f.run(TICK, BodyFlourish::Clash, hold);
    hold.skill = -1;
    f.run(0.5f, BodyFlourish::Clash, hold);
    const int early = f.hero().fx.thorns;
    CHECK(early >= 2);
    f.run(1.6f, BodyFlourish::Clash, hold);
    CHECK(f.hero().fx.thorns > early);
    CHECK(f.hero().fx.thorns <= MAX_THORNS);
}

TEST("Entwicklung Bollwerk: der Igelschlag schiesst alle Dornen auf einmal ab, je Dorne staerker") {
    const auto burst = [](int thorns) {
        Field f;
        f.learn(BASTION, THORNS, 3);
        const int foe = f.bring(5.0f, 0);
        f.hero().fx.thorns = thorns;
        f.hero().fx.thornTime = 20;
        f.cast(BASTION, 2.0f);
        CHECK_EQ(f.hero().fx.thorns, 0);
        return f.lost(foe);
    };
    CHECK(burst(8) > burst(2) + 50);
}

TEST("Entwicklung Bollwerk: die neuen Pfade zeichnen gueltige Bilder an Koerper und Treffern") {
    std::vector<EffectShape> shapes;
    BodyCondition condition;
    condition.thorns = MAX_THORNS, condition.polarised = condition.eddied = true;
    CHECK(condition.any());
    appendCondition(condition, 1.3f, {}, shapes);
    for (const BodyFlourish kind : {BodyFlourish::Clash, BodyFlourish::Ripple, BodyFlourish::Undertow, BodyFlourish::ThornStrike}) {
        CHECK(flourishLife(kind) > 0);
        appendFlourish(kind, {}, {2, 0, 1}, 0.4f * flourishLife(kind), shapes);
    }
    CHECK(!shapes.empty());
    for (const EffectShape& s : shapes) CHECK(std::isfinite(s.pos.x + s.pos.y + s.pos.z + s.size + s.alpha) && s.size >= 0);
}

TEST("Entwicklung Bollwerk: jede Faehigkeit hat die Pfade Blitz, Wasser und Natur, die sich mit allen anderen mischen") {
    for (const SkillDef& skill : classDef(ClassId::Bollwerk).skills) {
        const AbilityDefinition& a = *abilityLibrary().find(skill.id);
        CHECK_EQ(a.paths, EVOLUTION_DIRECTIONS);
        const SkillDef& full = abilityDef(skill.id, a.everyNode());
        CHECK(full.triggerCount <= MAX_TRIGGERS);
        CHECK(full.thorn >= 10);
    }
}

#include <algorithm>
#include <cmath>
#include <memory>

#include "game/sim/training_arena.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60;
constexpr float DUMMY_HEALTH = 1000.0f, NEVER = 1000.0f;
constexpr int TWIN_ARC = 0, SHADOWSTEP = 1, WHIRLWIND = 2;
constexpr int SHADOW = 3, ICE = 4, FIRE = 5;

struct BladeYard {
    Heightfield ground = levelTrainingGround();
    std::unique_ptr<WorldSim> sim;

    explicit BladeYard(int slot = TWIN_ARC, int direction = SHADOW, int rank = 0) {
        sim = std::make_unique<WorldSim>(ground, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, ClassId::Klinge);
        if (rank > 0) {
            EvolutionProgress evolution;
            evolution.builds[abilityLibrary().find(classDef(ClassId::Klinge).skills[size_t(slot)].id)->id] = AbilityBuild{}.with(direction, rank);
            sim->adoptEvolution(evolution);
        }
        hero().anim.yaw = 0;
    }
    Actor& hero() { return sim->player(); }
    Actor& body(int id) { return *sim->find(id); }
    Vec3 spot(float ahead, float aside) {
        const float x = aside, z = ahead;
        return {x, ground.height(x, z), z};
    }
    int dummy(float ahead, float aside, float health = DUMMY_HEALTH) {
        const int id = sim->addExternal("Ziel", {aside, ahead}, health, 0.01f);
        Actor& a = body(id);
        a.faction = Faction::Hostile;
        a.anim.pos = spot(ahead, aside);
        return id;
    }
    void move(int id, float ahead, float aside) { body(id).anim.pos = spot(ahead, aside); }
    void walk(int id, float toAhead) {
        constexpr float STEP = 0.05f;
        while (std::abs(body(id).anim.pos.z - toAhead) > 1e-3f) {
            const float z = body(id).anim.pos.z;
            move(id, z + std::clamp(toAhead - z, -STEP, STEP), body(id).anim.pos.x);
            run(FRAME);
        }
    }
    float lost(int id) { return body(id).maxHp - body(id).hp; }
    void run(float seconds, const PlayerInput& in = {}) {
        for (int i = 0; i < int(std::lround(seconds / FRAME)); ++i) {
            for (Actor& a : sim->actors()) a.regenDelay = NEVER;
            sim->update(FRAME, in);
        }
    }
    void cast(int slot, int target) {
        hero().cooldown[size_t(slot)] = 0;
        CHECK(sim->useSkill(hero(), slot, target));
    }
    void standShade(int slot, float ahead, float aside, float share) {
        SkillEffects& fx = hero().fx;
        const SkillDef& sk = skillOf(hero(), slot);
        fx.shadeTime = 60, fx.shadeShare = share, fx.shadeReach = 3;
        fx.shadePos = spot(ahead, aside);
        fx.shadeSlot = slot, fx.shadeFrom = sk.id, fx.shadeBuild = sk.build;
    }
    void stretch(Vec2 from, Vec2 to, float damage, int slot = TWIN_ARC) {
        SkillEffects& fx = hero().fx;
        const SkillDef& sk = skillOf(hero(), slot);
        fx.threadCount = 2;
        fx.threads[0] = {spot(from.y, from.x), 60, damage, ++fx.threadSerial, false, slot, sk.id, sk.build};
        fx.threads[1] = {spot(to.y, to.x), 60, damage, ++fx.threadSerial, true, slot, sk.id, sk.build};
    }
    int fired(int slot) {
        int sum = 0;
        for (int k = 0; k < skillOf(hero(), slot).triggerCount; ++k) sum += hero().triggered[size_t(slot)][size_t(k)];
        return sum;
    }
};
}  // namespace

TEST("Entwicklung Klinge: der Schatten schlaegt kurz darauf vom eigenen Platz aus nach") {
    BladeYard yard;
    const int near = yard.dummy(2, 0), far = yard.dummy(2, 12);
    yard.standShade(TWIN_ARC, 2, 11, 0.5f);
    yard.cast(TWIN_ARC, near);
    yard.run(0.35f);
    CHECK(yard.lost(near) > 0);
    CHECK_NEAR(yard.lost(far), 0, 1e-4f);
    yard.run(1.0f);
    const float cue = classDef(ClassId::Klinge).skills[TWIN_ARC].damage;
    CHECK(yard.lost(far) > 0.9f * cue);
    CHECK(yard.lost(far) < yard.lost(near));
}

TEST("Entwicklung Klinge: der Schatten legt keine Kerben, kein Gift und keinen neuen Schatten") {
    BladeYard yard;
    const int near = yard.dummy(2, 0), far = yard.dummy(2, 12);
    yard.standShade(TWIN_ARC, 2, 11, 0.5f);
    const Vec3 stands = yard.hero().fx.shadePos;
    yard.cast(TWIN_ARC, near);
    yard.run(2.0f);
    CHECK(yard.lost(far) > 0);
    CHECK_EQ(yard.body(far).fx.notches, 0);
    CHECK_EQ(yard.body(far).fx.venom, 0);
    CHECK_NEAR(length(yard.hero().fx.shadePos - stands), 0, 1e-4f);
    const float after = yard.lost(far);
    yard.run(2.0f);
    CHECK_NEAR(yard.lost(far), after, 1e-4f);
}

TEST("Entwicklung Klinge: Schattenwurf stellt den Schatten auf, er wiederholt auch den Grundangriff und vergeht") {
    BladeYard yard(TWIN_ARC, SHADOW, 1);
    const int near = yard.dummy(2, 0);
    yard.cast(TWIN_ARC, near);
    yard.run(3.5f);
    CHECK(yard.hero().fx.shadeTime > 0);
    const float before = yard.lost(near);
    PlayerInput attack;
    attack.attack = true, attack.target = near, attack.aim = {0, 1};
    yard.run(FRAME, attack);
    yard.run(1.2f);
    const float basic = basicAttack(classDef(ClassId::Klinge).attackStyle).step[0].damage;
    CHECK(yard.lost(near) - before > 1.2f * basic);
    yard.run(8.0f);
    CHECK_NEAR(yard.hero().fx.shadeTime, 0, 1e-4f);
}

TEST("Entwicklung Klinge: ein Schattentreffer loest die Antwort des Rangs aus") {
    BladeYard yard(TWIN_ARC, SHADOW, 2);
    const int near = yard.dummy(2, 0);
    yard.cast(TWIN_ARC, near);
    yard.run(2.0f);
    CHECK(yard.fired(TWIN_ARC) >= 2);
}

TEST("Entwicklung Klinge: ein Faden schneidet, wer ihn kreuzt, gibt Frost und ruht eine Sekunde") {
    BladeYard yard;
    const int walker = yard.dummy(6, 0);
    yard.stretch({-3, 4}, {3, 4}, 20);
    yard.run(0.1f);
    CHECK_NEAR(yard.lost(walker), 0, 1e-4f);
    yard.walk(walker, 3.9f);
    const float once = yard.lost(walker);
    CHECK(once > 0);
    CHECK_EQ(yard.body(walker).fx.frost, 1);
    yard.walk(walker, 4.3f);
    CHECK_NEAR(yard.lost(walker), once, 1e-4f);
    yard.run(1.0f);
    yard.walk(walker, 3.6f);
    CHECK_NEAR(yard.lost(walker), 2 * once, 1e-3f);
}

TEST("Entwicklung Klinge: wer durch einen Faden geschleudert wird, wird doppelt so hart geschnitten") {
    BladeYard yard;
    const int walker = yard.dummy(6, 0), thrown = yard.dummy(6, 2);
    yard.stretch({-3, 4}, {3, 4}, 20);
    yard.run(0.1f);
    yard.move(walker, 4.5f, 0);
    yard.move(thrown, 4.5f, 2);
    yard.run(FRAME);
    yard.walk(walker, 3.8f);
    yard.body(thrown).dashTime = 0.5f;
    yard.move(thrown, 3.0f, 2);
    yard.run(FRAME);
    CHECK_NEAR(yard.lost(thrown), 2 * yard.lost(walker), 1e-3f);
}

TEST("Entwicklung Klinge: Anker verbinden sich nur bis 14 m, und mehr als fuenf gibt es nicht") {
    BladeYard yard(SHADOWSTEP, ICE, 1);
    yard.cast(SHADOWSTEP, 0);
    yard.run(1.0f);
    SkillEffects& fx = yard.hero().fx;
    CHECK_EQ(fx.threadCount, 2);
    CHECK(fx.threads[1].tied);
    yard.hero().anim.pos = yard.spot(40, 0);
    yard.cast(SHADOWSTEP, 0);
    yard.run(1.0f);
    CHECK_EQ(fx.threadCount, 4);
    CHECK(!fx.threads[2].tied);
    CHECK(fx.threads[3].tied);
    for (int k = 0; k < 3; ++k) {
        yard.cast(SHADOWSTEP, 0);
        yard.run(1.0f);
    }
    CHECK_EQ(fx.threadCount, MAX_THREAD_ANCHORS);
    yard.run(10.0f);
    CHECK_EQ(fx.threadCount, 0);
}

TEST("Entwicklung Klinge: straff gezogene Faeden schneiden alle nah daran und reissen") {
    BladeYard yard(WHIRLWIND, ICE, 3);
    const int beside = yard.dummy(6, 1), away = yard.dummy(12, 0);
    yard.stretch({-3, 5}, {3, 5}, 5, WHIRLWIND);
    yard.run(0.1f);
    CHECK_NEAR(yard.lost(beside), 0, 1e-4f);
    yard.cast(WHIRLWIND, 0);
    yard.run(2.0f);
    CHECK(yard.lost(beside) > 20);
    CHECK_NEAR(yard.lost(away), 0, 1e-4f);
    CHECK_EQ(yard.hero().fx.threadCount, 0);
}

TEST("Entwicklung Klinge: auch ein Boss, der auf dem Faden steht, wird jede Sekunde geschnitten") {
    BladeYard yard;
    const int boss = yard.dummy(4, 0);
    yard.body(boss).kind = EnemyKind::Boss;
    yard.stretch({-3, 4}, {3, 4}, 20);
    yard.run(0.1f);
    const float once = yard.lost(boss);
    CHECK(once > 0);
    yard.run(2.05f);
    CHECK(yard.lost(boss) >= 3 * once - 1e-2f);
}

TEST("Entwicklung Klinge: entzuendetes Feuer brennt heisser, je weniger Leben bleibt") {
    BladeYard yard;
    const int whole = yard.dummy(20, 0), hurt = yard.dummy(20, 6);
    for (const int id : {whole, hurt}) {
        SkillEffects& fx = yard.body(id).fx;
        fx.bleed = 10, fx.bleedTime = 5, fx.bleedTick = 0.5f, fx.bleedBy = yard.hero().id, fx.kindle = 1;
    }
    yard.body(hurt).hp = 0.5f * DUMMY_HEALTH;
    const float before = yard.body(hurt).hp;
    yard.run(0.6f);
    const float full = yard.lost(whole), half = before - yard.body(hurt).hp;
    CHECK(full > 0);
    CHECK_NEAR(half / full, 1.5f, 0.02f);
}

TEST("Entwicklung Klinge: ein Hieb gegen den Reifen loest die Antwort aus, das Feuer allein nicht") {
    BladeYard yard(SHADOWSTEP, FIRE, 2);
    const int burning = yard.dummy(20, 0, 100);
    const auto kindled = [&](int id) {
        const SkillDef& sk = skillOf(yard.hero(), SHADOWSTEP);
        SkillEffects& fx = yard.body(id).fx;
        fx.bleed = 50, fx.bleedTime = 5, fx.bleedTick = 0.3f, fx.bleedBy = yard.hero().id, fx.kindle = 1;
        fx.kindleBy = yard.hero().id, fx.kindleSlot = SHADOWSTEP, fx.kindleFrom = sk.id, fx.kindleBuild = sk.build;
        yard.body(id).hp = 0.2f * yard.body(id).maxHp;
    };
    kindled(burning);
    yard.hero().cooldown[SHADOWSTEP] = 6;
    yard.run(1.0f);
    CHECK(!yard.body(burning).alive());
    CHECK(yard.hero().cooldown[SHADOWSTEP] > 4);
    const int ripe = yard.dummy(2, 0, 100);
    yard.cast(SHADOWSTEP, ripe);
    kindled(ripe);
    yard.body(ripe).fx.bleedTick = 4;
    yard.body(ripe).hp = 1;
    yard.run(1.0f);
    CHECK(!yard.body(ripe).alive());
    CHECK_NEAR(yard.hero().cooldown[SHADOWSTEP], 0, 1e-4f);
}

TEST("Entwicklung Klinge: das Feuer eines Reifen springt auf die Naechsten ueber") {
    BladeYard yard(TWIN_ARC, FIRE, 3);
    const int ripe = yard.dummy(2, 0), beside = yard.dummy(2, 4.5f);
    yard.body(ripe).hp = 25;
    yard.body(ripe).maxHp = DUMMY_HEALTH;
    yard.cast(TWIN_ARC, ripe);
    yard.run(2.0f);
    CHECK(!yard.body(ripe).alive());
    CHECK(yard.body(beside).fx.kindle > 0);
    CHECK(yard.lost(beside) > 0);
}

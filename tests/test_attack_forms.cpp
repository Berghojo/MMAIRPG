#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/training_arena.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60, STURDY = 100000.0f, NEVER = 1000.0f;

const Heightfield& level() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

struct Bout {
    float dealt = 0;
    int evolved = 0;
    float walked = 0;
};

struct Ring {
    std::unique_ptr<WorldSim> sim = std::make_unique<WorldSim>(level(), 1, [](float, float, float, std::vector<Collider>&) {});
    std::vector<int> foes;

    explicit Ring(ClassId cls) {
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, cls);
        hero().anim.yaw = 0;
    }
    Actor& hero() { return sim->player(); }
    void foe(Vec2 at) {
        const int id = sim->addExternal("Ziel", at, STURDY, 0.01f);
        Actor& a = *sim->find(id);
        a.faction = Faction::Hostile, a.hp = a.maxHp = STURDY;
        a.anim.pos = {at.x, level().height(at.x, at.y), at.y};
        foes.push_back(id);
    }
    Bout fight(int form, float seconds) {
        Bout bout;
        std::vector<Vec3> homes;
        for (const int id : foes) homes.push_back(sim->find(id)->anim.pos);
        const Vec3 start = hero().anim.pos;
        const int frames = int(seconds / FRAME);
        for (int i = 0; i < frames; ++i) {
            hero().anim.attackForm = uint8_t(form);
            hero().anim.pos = foes.empty() ? hero().anim.pos : start;
            for (Actor& a : sim->actors()) a.regenDelay = NEVER, a.attackCooldown = NEVER;
            for (size_t k = 0; k < foes.size(); ++k) sim->find(foes[k])->anim.pos = homes[k];
            PlayerInput in;
            in.attack = i % 4 == 0;
            sim->update(FRAME, in);
            for (const CombatEvent& e : sim->events()) bout.evolved += e.type == CombatEvent::Evolved && e.skill == BASIC_SLOT && e.attacker == hero().id ? 1 : 0;
        }
        for (const int id : foes) bout.dealt += STURDY - sim->find(id)->hp;
        bout.walked = length(hero().anim.pos - start);
        return bout;
    }
};

Bout boutOf(ClassId cls, int form, bool crowd) {
    Ring ring(cls);
    ring.foe({0, 1.7f});
    if (crowd) ring.foe({1.1f, 1.5f}), ring.foe({-1.1f, 1.5f});
    return ring.fight(form, 20);
}

constexpr ClassId CLASSES[] = {ClassId::Bollwerk, ClassId::Feldscher, ClassId::Klinge, ClassId::Schuetze, ClassId::Ronin};
}  // namespace

TEST("Grundangriff der Pfade: jede Form loest ihre eigene Wirkung aus, die schlichte keine") {
    for (const ClassId cls : CLASSES)
        for (int form = 0; form < ATTACK_FORMS; ++form) {
            const Bout bout = boutOf(cls, form, false);
            const auto& steps = basicAttack(classDef(cls).attackStyle, form).step;
            const auto changes = [&](const AttackStep& step) { return step.carrier != AbilityId::None; };
            const auto seeksItsWay = [&](const AttackStep& step) { return step.homing > 0; };
            CHECK_EQ(bout.evolved > 0, std::any_of(steps.begin(), steps.end(), changes));
            CHECK(form == PLAIN_FORM || bout.evolved > 0 || std::any_of(steps.begin(), steps.end(), seeksItsWay));
        }
}

TEST("Grundangriff der Pfade: keine Form schlaegt viel haerter oder schwaecher zu als die schlichte") {
    constexpr float WEAKEST = 0.75f, STRONGEST = 1.45f, STRONGEST_IN_CROWD = 1.9f;
    bool balanced = true;
    for (const ClassId cls : CLASSES) {
        const float alone = boutOf(cls, PLAIN_FORM, false).dealt, among = boutOf(cls, PLAIN_FORM, true).dealt;
        CHECK(alone > 0);
        for (int form = 1; form < ATTACK_FORMS; ++form) {
            const float one = boutOf(cls, form, false).dealt / alone, three = boutOf(cls, form, true).dealt / among;
            std::printf("    %-10s %-18s %.2f einer, %.2f drei\n", classDef(cls).name, basicAttack(classDef(cls).attackStyle, form).name.c_str(), double(one), double(three));
            balanced = balanced && one > WEAKEST && one < STRONGEST && three > WEAKEST && three < STRONGEST_IN_CROWD;
        }
    }
    CHECK(balanced);
}

TEST("Grundangriff der Pfade: der Pfad mit den meisten Knoten bestimmt die Form") {
    for (const ClassId cls : CLASSES) {
        Ring ring(cls);
        CHECK_EQ(int(ring.hero().anim.attackForm), PLAIN_FORM);
        const std::string& id = abilityLibrary().find(classDef(cls).skills[0].id)->id;
        for (int path = 0; path < EVOLUTION_DIRECTIONS; ++path) {
            EvolutionProgress evolution = ring.sim->progress().evolution;
            evolution.builds[id] = AbilityBuild{}.with((path + 1) % EVOLUTION_DIRECTIONS, 1).with(path, 2);
            ring.sim->adoptEvolution(evolution);
            CHECK_EQ(int(ring.hero().anim.attackForm), path + 1);
        }
    }
}

TEST("Grundangriff der Pfade: ein Hieb traegt den Nahkaempfer nach vorn, aber nicht durch den Gegner") {
    for (const ClassId cls : {ClassId::Bollwerk, ClassId::Klinge, ClassId::Feldscher}) {
        Ring open(cls);
        CHECK(open.fight(PLAIN_FORM, 3).walked > 0.8f);
        Ring met(cls);
        met.foe({0, 3.0f});
        for (int i = 0; i < 240; ++i) {
            PlayerInput in;
            in.attack = i % 4 == 0;
            Actor& foe = *met.sim->find(met.foes[0]);
            foe.anim.pos = {0, level().height(0, 3), 3}, foe.attackCooldown = NEVER;
            met.sim->update(FRAME, in);
        }
        CHECK(met.hero().anim.pos.z < 2.5f);
    }
}

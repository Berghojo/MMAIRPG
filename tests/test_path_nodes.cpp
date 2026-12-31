#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "game/sim/ability_composer.hpp"
#include "game/sim/training_arena.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60, STURDY = 100000.0f, NEVER = 1000.0f;
constexpr int VALUE_NODES = 18, EFFECT_NODES = 6;
constexpr int STEAM = 2, FOURTH = 3, FIFTH = 4, SIXTH = 5;
constexpr int SHADOWSTEP = 1, WHIRLWIND = 2, CLOUD_PATH = 3;

AbilityBuild wholePath(int direction) {
    AbilityBuild build;
    for (int k = 0; k < NODES_PER_DIRECTION; ++k) build = build.withNode(direction * NODES_PER_DIRECTION + k);
    return build;
}

const Heightfield& meadow() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

struct Meadow {
    std::unique_ptr<WorldSim> sim;
    ClassId cls;

    explicit Meadow(ClassId c) : sim(std::make_unique<WorldSim>(meadow(), 1, [](float, float, float, std::vector<Collider>&) {})), cls(c) {
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, cls);
        hero().anim.yaw = 0;
    }
    Actor& hero() { return sim->player(); }
    Actor& body(int id) { return *sim->find(id); }
    float lost(int id) { return STURDY - body(id).hp; }
    void learn(int slot, const AbilityBuild& build) {
        EvolutionProgress evolution = sim->progress().evolution;
        evolution.builds[abilityLibrary().find(classDef(cls).skills[size_t(slot)].id)->id] = build;
        sim->adoptEvolution(evolution);
    }
    int foe(float ahead, float aside) {
        const int id = sim->addExternal("Ziel", {aside, ahead}, STURDY, 0.01f);
        Actor& a = body(id);
        a.faction = Faction::Hostile;
        a.hp = a.maxHp = STURDY;
        a.anim.pos = {aside, meadow().height(aside, ahead), ahead};
        return id;
    }
    void run(float seconds) {
        for (int i = 0; i < int(std::lround(seconds / FRAME)); ++i) {
            for (Actor& a : sim->actors()) a.regenDelay = NEVER, a.attackCooldown = NEVER;
            sim->update(FRAME, {});
        }
    }
    void cast(int slot, int target, float seconds) {
        hero().cooldown[size_t(slot)] = 0;
        CHECK(sim->useSkill(hero(), slot, target));
        run(seconds);
    }
};

float whirledDamage(int pressure) {
    Meadow m(ClassId::Klinge);
    m.learn(WHIRLWIND, AbilityBuild{}.with(STEAM, 3));
    const int foe = m.foe(1.5f, 0);
    m.hero().fx.pressure = pressure;
    m.cast(WHIRLWIND, foe, 4.0f);
    return m.lost(foe);
}

float cooldownAfterJump(int pressure) {
    Meadow m(ClassId::Klinge);
    m.learn(SHADOWSTEP, AbilityBuild{}.with(STEAM, 3));
    const int foe = m.foe(4, 0);
    m.hero().fx.pressure = pressure;
    m.cast(SHADOWSTEP, foe, 1.5f);
    CHECK(m.hero().fx.pressure <= 1);
    return m.hero().cooldown[size_t(SHADOWSTEP)];
}

float triggerValue(bool withStrongerNodes, int direction, TriggerEffect effect, float AbilityTrigger::*field, const AbilityDefinition& ability) {
    AbilityBuild build = AbilityBuild{}.with(direction, 1);
    if (withStrongerNodes)
        for (int k = 0; k < NODES_PER_DIRECTION; ++k)
            if (const int node = direction * NODES_PER_DIRECTION + k; !isRankNode(node) && !isEffectNode(node)) build = build.withNode(node);
    const SkillDef& def = abilityDef(ability.base.id, build);
    for (int k = 0; k < def.triggerCount; ++k)
        if (def.triggers[size_t(k)].effect == effect) return def.triggers[size_t(k)].*field;
    return 0;
}

bool anyNodeGives(const AbilityDefinition& a, const float SkillDef::*trait) {
    for (int node = 0; node < a.nodeCount(); ++node)
        if (abilityDef(a.base.id, AbilityBuild{}.withNode(node)).*trait > 0) return true;
    return false;
}
}  // namespace

TEST("Pfadknoten: jeder Pfad als Netz hat achtzehn Verstaerker und sechs Knoten mit eigener Wirkung") {
    for (const auto& a : abilityLibrary().abilities)
        for (int d = 0; d < a->paths; ++d) {
            if (a->directions[size_t(d)].tiered) continue;
            int values = 0, effects = 0;
            for (int k = 0; k < NODES_PER_DIRECTION; ++k) {
                const int node = d * NODES_PER_DIRECTION + k;
                if (isRankNode(node)) continue;
                const auto& operations = a->node(node).modifier.operations;
                const bool triggers = std::any_of(operations.begin(), operations.end(), [](const ModifierOperation& o) { return o.op == ModifierOp::Trigger; });
                ++(isEffectNode(node) ? effects : values);
                CHECK(isEffectNode(node) || !triggers);
            }
            CHECK_EQ(values, VALUE_NODES);
            CHECK_EQ(effects, EFFECT_NODES);
        }
}

TEST("Pfadknoten: die Verstaerker eines Pfads machen seine eigene Spielweise spuerbar staerker") {
    const AbilityDefinition& arc = *abilityLibrary().find(classDef(ClassId::Klinge).skills[0].id);
    const float plain = triggerValue(false, FIFTH, TriggerEffect::Thread, &AbilityTrigger::damage, arc);
    const float strong = triggerValue(true, FIFTH, TriggerEffect::Thread, &AbilityTrigger::damage, arc);
    CHECK(plain > 0);
    CHECK_NEAR(strong, plain * 1.42f / 1.07f, plain * 0.01f);
}

TEST("Pfadknoten: ein Verstaerker aendert nur Ausloeser seines eigenen Pfads") {
    const AbilityDefinition& arc = *abilityLibrary().find(classDef(ClassId::Klinge).skills[0].id);
    const AbilityBuild threads = AbilityBuild{}.with(FIFTH, 1), both = [&] {
        AbilityBuild build = threads;
        for (int k = 0; k < NODES_PER_DIRECTION; ++k) build = build.withNode(FOURTH * NODES_PER_DIRECTION + k);
        return build;
    }();
    const auto threadDamage = [&](const AbilityBuild& build) {
        const SkillDef& def = abilityDef(arc.base.id, build);
        for (int k = 0; k < def.triggerCount; ++k)
            if (def.triggers[size_t(k)].effect == TriggerEffect::Thread) return def.triggers[size_t(k)].damage;
        return 0.0f;
    };
    CHECK_NEAR(threadDamage(both), threadDamage(threads), 1e-4f);
}

TEST("Pfadknoten: der Schattenschritt verbraucht den ganzen Druck und ist dafuer frueher bereit") {
    CHECK(cooldownAfterJump(MAX_PRESSURE) < cooldownAfterJump(0) - 2.5f);
}

TEST("Pfadknoten: der Wolkenpfad laesst alte Blueten fallen und traegt am Ziel neue") {
    const auto cooldownWith = [](int petals) {
        Meadow m(ClassId::Ronin);
        m.learn(CLOUD_PATH, AbilityBuild{}.with(SIXTH, 2));
        const SkillDef& sk = skillOf(m.hero(), CLOUD_PATH);
        SkillEffects& fx = m.hero().fx;
        fx.petals = petals, fx.petalTime = 60, fx.petalSlot = CLOUD_PATH, fx.petalFrom = sk.id, fx.petalBuild = sk.build;
        m.cast(CLOUD_PATH, 0, 1.0f);
        CHECK(fx.petals > 0);
        return m.hero().cooldown[size_t(CLOUD_PATH)];
    };
    CHECK(cooldownWith(5) < cooldownWith(0) - 2.5f);
}

TEST("Pfadknoten: mitgebrachter Druck verlaengert den Wirbel um weitere Hiebe") { CHECK(whirledDamage(MAX_PRESSURE) > whirledDamage(0) * 1.15f); }

TEST("Pfadknoten: wer zwischen Klinge und Schatten steht, nimmt mehr Schaden") {
    const auto struck = [](float shadeAhead) {
        Meadow m(ClassId::Klinge);
        m.learn(0, wholePath(FOURTH));
        const int foe = m.foe(2, 0);
        const SkillDef& sk = skillOf(m.hero(), 0);
        SkillEffects& fx = m.hero().fx;
        fx.shadeTime = 60, fx.shadeShare = 0, fx.shadeReach = 0.1f, fx.shadeSlot = 0, fx.shadeFrom = sk.id, fx.shadeBuild = sk.build;
        fx.shadePos = {0, meadow().height(0, shadeAhead), shadeAhead};
        PlayerInput attack;
        attack.attack = true, attack.target = foe, attack.aim = {0, 1};
        m.sim->update(FRAME, attack);
        m.run(0.6f);
        return m.lost(foe);
    };
    CHECK(struck(4) > 0);
    CHECK(struck(4) > struck(-6) * 1.1f);
}

TEST("Pfadknoten: am eigenen Faden laeuft die Klinge schneller und Gegner langsamer") {
    Meadow m(ClassId::Klinge);
    m.learn(0, wholePath(FIFTH));
    const int near = m.foe(1.5f, 0), far = m.foe(12, 0);
    const SkillDef& sk = skillOf(m.hero(), 0);
    CHECK(sk.threadSlow > 0 && sk.threadHaste > 0);
    SkillEffects& fx = m.hero().fx;
    fx.threadCount = 2;
    fx.threads[0] = {{-3, meadow().height(-3, 0.8f), 0.8f}, 60, 1, ++fx.threadSerial, false, 0, sk.id, sk.build};
    fx.threads[1] = {{3, meadow().height(3, 0.8f), 0.8f}, 60, 1, ++fx.threadSerial, true, 0, sk.id, sk.build};
    m.run(0.2f);
    CHECK(m.hero().fx.haste > 0.2f && m.hero().fx.hasteTime > 0);
    CHECK(m.body(near).fx.slow > 0.2f && m.body(near).fx.slowTime > 0);
    CHECK(m.body(far).fx.slowTime <= 0);
}

TEST("Pfadknoten: volle Boeen weichen genau einem Treffer aus, ohne den Knoten nicht") {
    const AbilityBuild airy = AbilityBuild{}.withNode(webNode(FOURTH * SPOKES_PER_DIRECTION, 6));
    for (const bool learned : {false, true}) {
        TrainingArena arena(meadow(), [](float, float, float, std::vector<Collider>&) {}, ClassId::Ronin, Sex::Male, {{0, 0}, 0});
        arena.start(0, learned ? airy : AbilityBuild{});
        CHECK_EQ(skillOf(arena.performer(), 0).gustDodge > 0, learned);
        WorldSim sim(meadow(), 7, [](float, float, float, std::vector<Collider>&) {});
        sim.enemyGroupsTarget = 1;
        sim.spawnPlayer("P", {0, 0}, ClassId::Ronin);
        if (learned) {
            EvolutionProgress evolution;
            evolution.builds[abilityLibrary().find(classDef(ClassId::Ronin).skills[0].id)->id] = airy;
            sim.adoptEvolution(evolution);
        }
        sim.player().fx.gusts = MAX_GUSTS;
        bool dodged = false, hit = false;
        for (int i = 0; i < 60 * 60 && !dodged && !hit; ++i) {
            for (const Actor& a : sim.actors())
                if (a.faction == Faction::Hostile && a.alive()) {
                    sim.player().anim.pos = a.anim.pos + Vec3{0, 0, 1.5f};
                    break;
                }
            sim.update(FRAME, {});
            for (const CombatEvent& e : sim.events()) {
                hit |= !dodged && e.type == CombatEvent::Hit && e.target == sim.player().id;
                dodged |= e.type == CombatEvent::PerfectDodge && e.target == sim.player().id;
            }
        }
        CHECK_EQ(dodged, learned);
        CHECK_EQ(hit, !learned);
        CHECK_EQ(sim.player().fx.gusts, learned ? 0 : MAX_GUSTS);
    }
}

TEST("Pfadknoten: jede eigene Regel eines Pfads ist auch auf einem Knoten zu haben") {
    const float SkillDef::*traits[] = {&SkillDef::threadSlow, &SkillDef::threadHaste, &SkillDef::flanking, &SkillDef::toxinPush, &SkillDef::toxinScare, &SkillDef::quakeSlow, &SkillDef::preyHaste, &SkillDef::polarRest,
                                       &SkillDef::polarStunned, &SkillDef::currentSlow, &SkillDef::thornGuard, &SkillDef::mushroomGrowth, &SkillDef::sporeSlow, &SkillDef::gustDodge, &SkillDef::gustOnDodge};
    for (const auto trait : traits) {
        const auto& all = abilityLibrary().abilities;
        CHECK(std::any_of(all.begin(), all.end(), [&](const auto& a) { return abilityDef(a->base.id, a->everyNode()).*trait > 0; }) ||
              std::any_of(all.begin(), all.end(), [&](const auto& a) { return anyNodeGives(*a, trait); }));
    }
}

TEST("Pfadknoten: die Restladung zieht einen Geladenen nach dem Zusammenprall zum naechsten") {
    const auto clashes = [](const AbilityBuild& build) {
        Meadow m(ClassId::Bollwerk);
        m.learn(0, build);
        int seen = 0;
        const int first = m.foe(2.2f, 0);
        m.foe(2.6f, 1.2f), m.foe(4.5f, -0.6f), m.foe(4.0f, 2.0f);
        for (int use = 0; use < 2; ++use) {
            m.hero().cooldown = {};
            m.hero().anim.pos = {0, meadow().height(0, 0), 0};
            CHECK(m.sim->useSkill(m.hero(), 0, first));
            for (int i = 0; i < 150; ++i) {
                m.run(FRAME);
                seen += int(std::count_if(m.sim->events().begin(), m.sim->events().end(), [](const CombatEvent& e) { return e.type == CombatEvent::Flourish && BodyFlourish(e.step) == BodyFlourish::Clash; }));
            }
        }
        return seen;
    };
    const AbilityBuild charged = AbilityBuild{}.with(FOURTH, 1);
    AbilityBuild rested = charged;
    for (int k = 0; k < NODES_PER_DIRECTION; ++k)
        if (isEffectNode(FOURTH * NODES_PER_DIRECTION + k)) rested = rested.withNode(FOURTH * NODES_PER_DIRECTION + k);
    CHECK(clashes(charged) >= 1);
    CHECK(clashes(rested) >= clashes(charged));
}

TEST("Pfadknoten: Dornen halten Schaden ab, aber nie mehr als ihre Grenze") {
    const SkillDef& def = abilityDef(classDef(ClassId::Bollwerk).skills[0].id, wholePath(SIXTH));
    CHECK(def.thornGuard > 0);
    CHECK(def.thornGuard * float(SKILL_SLOTS * MAX_THORNS) < 1.0f);
}

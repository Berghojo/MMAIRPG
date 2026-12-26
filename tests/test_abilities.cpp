#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "game/content/appearance.hpp"
#include "game/sim/character.hpp"
#include "game/sim/combat_net.hpp"
#include "game/sim/impact_show.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::AbilityId;
using game::ClassId;
using game::MotionMode;
using game::SkillDef;

namespace {
constexpr float TICK = 1.0f / 60;
constexpr Vec2 AHEAD{0, -1};
constexpr Vec2 RIGHT{1, 0};
constexpr game::Species RACES[] = {game::Species::Human, game::Species::Elf, game::Species::Dwarf, game::Species::Ratfolk, game::Species::Automaton};

Vec2 ground2(Vec3 p) { return {p.x, p.z}; }

struct AbilityWorld {
    Heightfield hf;
    std::vector<Collider> colliders;
    std::unique_ptr<game::WorldSim> sim;
    Vec3 start;
    int enemy = 0;

    explicit AbilityWorld(ClassId c) {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [this](float, float, float, std::vector<Collider>& out) { out.insert(out.end(), colliders.begin(), colliders.end()); });
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", sim->findSpawn(0, 0), c);
        sim->update(TICK, {});
        start = player().anim.pos;
        player().anim.yaw = PI;
    }
    game::Actor& player() { return sim->player(); }
    game::Actor& foe() { return *sim->find(enemy); }
    Vec2 moved() { return ground2(player().anim.pos) - ground2(start); }

    void bringFoe(float ahead, float aside = 0) {
        if (!enemy) {
            sim->enemyGroupsTarget = 1;
            sim->update(TICK, {});
            sim->enemyGroupsTarget = 0;
            std::vector<game::Actor>& all = sim->actors();
            const auto trash = std::find_if(all.begin(), all.end(), [](const game::Actor& a) { return a.faction == game::Faction::Hostile && a.kind != game::EnemyKind::Brute; });
            CHECK(trash != all.end());
            enemy = trash->id;
            std::erase_if(all, [&](const game::Actor& a) { return a.faction == game::Faction::Hostile && a.id != enemy; });
            player().anim.pos = start;
            player().anim.yaw = PI;
            player().anim.velocity = {};
        }
        const Vec2 at = ground2(player().anim.pos) + AHEAD * ahead + RIGHT * aside;
        foe().anim.pos = {at.x, hf.height(at.x, at.y), at.y};
        foe().attackCooldown = 100;
        foe().hp = foe().maxHp = 5000;
    }
    void holdFoe() {
        foe().attackCooldown = 100;
        foe().fx.stunTime = std::max(foe().fx.stunTime, 0.1f);
    }
    void run(float seconds, const game::PlayerInput& in = {}, float dt = TICK, const std::function<void()>& each = {}) {
        for (int i = 0; i < int(std::lround(seconds / dt)); ++i) {
            player().regenDelay = 100;
            sim->update(dt, in);
            if (each) each();
        }
    }
    int count(game::CombatEvent::Type type) {
        return int(std::count_if(sim->events().begin(), sim->events().end(), [&](const game::CombatEvent& e) { return e.type == type; }));
    }
};

game::PlayerInput moving(Vec2 direction) {
    game::PlayerInput in;
    in.move = direction;
    in.aim = AHEAD;
    return in;
}

template <class Fn>
void forEachAbility(Fn&& fn) {
    for (int c = 0; c < int(ClassId::Count); ++c)
        for (int slot = 0; slot < game::SKILL_SLOTS; ++slot) fn(ClassId(c), slot, game::classDef(ClassId(c)).skills[size_t(slot)]);
}

float chord(const game::MotionDef& motion) { return length(game::pathOffset(motion, 1, {0, 1}, 1)); }

struct Planned {
    AbilityId id;
    ClassId cls;
    MotionMode mode;
    float distance, cooldown;
};
constexpr Planned PLAN[] = {
    {AbilityId::PistonStrike, ClassId::Bollwerk, MotionMode::Lunge, 1.5f, 1.5f},
    {AbilityId::IronBastion, ClassId::Bollwerk, MotionMode::ShieldedAdvance, 2, 12},
    {AbilityId::SteamCharge, ClassId::Bollwerk, MotionMode::Dash, 6, 9},
    {AbilityId::SeismicHammer, ClassId::Bollwerk, MotionMode::Leap, 2.5f, 15},
    {AbilityId::FortressProtocol, ClassId::Bollwerk, MotionMode::ShieldedAdvance, 2, 75},
    {AbilityId::LanternPulse, ClassId::Feldscher, MotionMode::Lunge, 1, 2},
    {AbilityId::AetherInfusion, ClassId::Feldscher, MotionMode::Strafe, 1.5f, 8},
    {AbilityId::RestorationBeacon, ClassId::Feldscher, MotionMode::Lunge, 2, 20},
    {AbilityId::EmergencyWard, ClassId::Feldscher, MotionMode::Backstep, 2.5f, 15},
    {AbilityId::LifelineProtocol, ClassId::Feldscher, MotionMode::Channel, 4, 90},
    {AbilityId::TwinArc, ClassId::Klinge, MotionMode::Lunge, 2, 1},
    {AbilityId::Shadowstep, ClassId::Klinge, MotionMode::Teleport, 5, 7},
    {AbilityId::Whirlwind, ClassId::Klinge, MotionMode::Dash, 3, 10},
    {AbilityId::PhantomGuard, ClassId::Klinge, MotionMode::Strafe, 1.5f, 8},
    {AbilityId::EclipseDance, ClassId::Klinge, MotionMode::Curve, 4, 60},
    {AbilityId::AetherPulse, ClassId::Schuetze, MotionMode::Strafe, 1.2f, 1},
    {AbilityId::ClockworkDrone, ClassId::Schuetze, MotionMode::Lunge, 1.5f, 18},
    {AbilityId::SlipstreamStep, ClassId::Schuetze, MotionMode::Dash, 5, 7},
    {AbilityId::ConcussiveField, ClassId::Schuetze, MotionMode::Backstep, 2, 12},
    {AbilityId::OverclockBarrage, ClassId::Schuetze, MotionMode::Strafe, 3, 60},
    {AbilityId::GreatArc, ClassId::Ronin, MotionMode::Lunge, 3, 8},
    {AbilityId::SteamMoon, ClassId::Ronin, MotionMode::Lunge, 2, 10},
    {AbilityId::IronStance, ClassId::Ronin, MotionMode::Lunge, 0, 12},
    {AbilityId::CloudPath, ClassId::Ronin, MotionMode::Dash, 5, 8},
    {AbilityId::SkySeal, ClassId::Ronin, MotionMode::Channel, 0, 24},
};
}  // namespace

TEST("Kampfsystem: fuenfundzwanzig Faehigkeiten mit geplantem Weg, Abklingzeit und Zeitplan") {
    size_t k = 0;
    std::set<std::string> keys, names;
    forEachAbility([&](ClassId cls, int, const SkillDef& sk) {
        const Planned& plan = PLAN[k++];
        CHECK(sk.id == plan.id && cls == plan.cls && sk.motion.mode == plan.mode);
        CHECK_NEAR(sk.motion.distance, plan.distance, 1e-6);
        CHECK_NEAR(sk.cooldown, plan.cooldown, 1e-6);
        CHECK(&game::abilityDef(sk.id) == &sk);
        CHECK(keys.insert(sk.key).second && names.insert(sk.name).second);
        CHECK(std::string(sk.hint).size() > 10 && std::string(sk.hint).size() <= 60);
        CHECK(sk.motion.start > 0 && sk.motion.start < sk.motion.end && sk.motion.end < sk.length);
        CHECK(sk.impact > 0 && sk.impact < sk.recovery && sk.recovery < sk.length && sk.length <= (sk.motion.distance > 0 ? 1.5f : 4.7f));
        CHECK(sk.cancel.moveFrom < sk.length && sk.cancel.chainFrom < sk.length);
        CHECK(sk.cooldown > 0);
        CHECK(sk.markerCount > 0 && sk.markerCount <= int(game::MAX_ABILITY_MARKERS));
        for (int m = 0; m < sk.markerCount; ++m) {
            CHECK(sk.markers[size_t(m)].time > 0 && sk.markers[size_t(m)].time < std::min(sk.cancel.moveFrom, sk.cancel.chainFrom) + 1e-4f);
            if (m > 0) CHECK(sk.markers[size_t(m)].time >= sk.markers[size_t(m - 1)].time);
        }
    });
    CHECK_EQ(k, std::size(PLAN));
}

TEST("Kampfsystem: Wegkurve laeuft von 0 nach 1, nie rueckwaerts, der Bogen haelt seine Laenge") {
    forEachAbility([&](ClassId, int, const SkillDef& sk) {
        const game::MotionDef& m = sk.motion;
        CHECK_NEAR(game::travelFraction(m, m.start), 0, 1e-6);
        CHECK_NEAR(game::travelFraction(m, m.end), 1, 1e-6);
        float previous = 0, walked = 0;
        Vec2 at{0, 0};
        for (int i = 1; i <= 400; ++i) {
            const float f = game::travelFraction(m, m.start + (m.end - m.start) * float(i) / 400);
            CHECK(f >= previous - 1e-6f && f - previous < 0.02f);
            const Vec2 next = game::pathOffset(m, f, {0, 1}, 1);
            walked += length(next - at);
            at = next, previous = f;
        }
        CHECK_NEAR(walked, m.distance, 0.02);
        CHECK_EQ(game::abilityPhaseName(game::abilityPhase(sk, 0)), std::string("Ausholen"));
        CHECK_EQ(game::abilityPhaseName(game::abilityPhase(sk, sk.length)), std::string("Erholung"));
    });
}

TEST("Kampfsystem: jede Faehigkeit bewegt den Koerper jeder Rasse um ihre Strecke") {
    const game::HumanoidAnimator animator;
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        for (const game::Species race : RACES) {
            AbilityWorld w(c);
            const auto p = [&]() -> game::Actor& { return w.player(); };
            p().anim.species = race;
            p().anim.scale = game::speciesFigure(race).stature;
            CHECK(w.sim->useSkill(p(), slot, 0));
            float strayed = 0;
            w.run(sk.length + 0.1f, {}, TICK, [&] {
                Pose pose;
                Mat4 root;
                animator.evaluate(p().anim, w.sim->ground(), pose, root);
                for (const Quat& q : pose.rotation) CHECK(std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(q.z) && std::isfinite(q.w));
                strayed = std::max(strayed, length(Vec2{root.m[12], root.m[14]} - ground2(p().anim.pos)));
            });
            CHECK_NEAR(length(w.moved()), chord(sk.motion), 0.06);
            CHECK(strayed < 1e-3f);
            CHECK(p().anim.action == game::Action::None);
            CHECK(!p().ability.active());
            CHECK_NEAR(p().anim.pos.y, w.hf.height(p().anim.pos.x, p().anim.pos.z), 1e-2);
        }
    });
}

TEST("Kampfsystem: gleiche Strecke und gleiche Wirkzeit bei jeder Bildrate") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        for (const float fps : {20.0f, 30.0f, 60.0f, 144.0f, 240.0f}) {
            AbilityWorld w(c);
            CHECK(w.sim->useSkill(w.player(), slot, 0));
            std::vector<float> fired;
            float t = 0;
            for (int i = 0; i < int(std::max(1.7f, sk.length + 0.2f) * fps); ++i) {
                w.sim->update(1 / fps, {});
                t += 1 / fps;
                for (int n = w.count(game::CombatEvent::AbilityMark); n > 0; --n) fired.push_back(t);
            }
            CHECK_NEAR(length(w.moved()), chord(sk.motion), 0.06);
            CHECK_EQ(int(fired.size()), sk.markerCount);
            for (int m = 0; m < sk.markerCount; ++m) CHECK(fired[size_t(m)] >= sk.markers[size_t(m)].time - 1e-3f && fired[size_t(m)] <= sk.markers[size_t(m)].time + 1 / fps + 1e-3f);
        }
    });
}

TEST("Kampfsystem: Richtung folgt Eingabe, Ziel und Blick") {
    struct Case {
        ClassId cls;
        int slot;
        Vec2 input, expected;
    };
    const Case cases[] = {
        {ClassId::Schuetze, 0, RIGHT, RIGHT},                  {ClassId::Schuetze, 0, RIGHT * -1.0f, RIGHT * -1.0f},
        {ClassId::Schuetze, 2, RIGHT, RIGHT},                  {ClassId::Schuetze, 2, AHEAD * -1.0f, AHEAD * -1.0f},
        {ClassId::Schuetze, 2, {}, AHEAD},                     {ClassId::Schuetze, 3, {}, AHEAD * -1.0f},
        {ClassId::Schuetze, 3, AHEAD, AHEAD * -1.0f},          {ClassId::Feldscher, 3, {}, AHEAD * -1.0f},
        {ClassId::Klinge, 1, RIGHT * -1.0f, RIGHT * -1.0f},    {ClassId::Klinge, 3, RIGHT, RIGHT},
        {ClassId::Bollwerk, 2, {}, AHEAD},                     {ClassId::Bollwerk, 0, {}, AHEAD},
    };
    for (const Case& k : cases) {
        AbilityWorld w(k.cls);
        game::PlayerInput in = moving(k.input);
        in.skill = k.slot;
        w.sim->update(TICK, in);
        CHECK(w.player().ability.active());
        in.skill = -1;
        const SkillDef& sk = game::classDef(k.cls).skills[size_t(k.slot)];
        w.run(sk.motion.end, moving({}));
        CHECK(dot(normalize(w.moved()), k.expected) > 0.95f);
    }
    AbilityWorld w(ClassId::Schuetze);
    std::array<float, 2> sides{};
    for (float& side : sides) {
        const float before = w.player().anim.pos.x;
        w.player().cooldown = {};
        CHECK(w.sim->useSkill(w.player(), 0, 0));
        w.run(0.6f);
        side = w.player().anim.pos.x - before;
    }
    CHECK(sides[0] * sides[1] < 0);
}

TEST("Kampfsystem: der heilende Gang laesst sich waehrend des Kanalisierens lenken") {
    AbilityWorld w(ClassId::Feldscher);
    CHECK(w.sim->useSkill(w.player(), 4, 0));
    const SkillDef& sk = game::classDef(ClassId::Feldscher).skills[4];
    w.run(0.5f * (sk.motion.start + sk.motion.end), moving(AHEAD));
    const Vec2 first = w.moved();
    w.run(0.5f * (sk.motion.end - sk.motion.start), moving(RIGHT));
    const Vec2 second = w.moved() - first;
    CHECK(dot(normalize(first), AHEAD) > 0.95f);
    CHECK(dot(normalize(second), RIGHT) > 0.7f);
}

TEST("Kampfsystem: kein Weg fuehrt durch ein Hindernis, die Wirkung kommt trotzdem") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        for (const float distance : {0.7f, 1.6f}) {
            AbilityWorld w(c);
            const float inside = 0.35f;
            for (int k = 0; k < 48; ++k) {
                const float angle = float(k) / 48 * 2 * PI;
                w.colliders.push_back(Collider{w.start.x + std::sin(angle) * (distance + inside), w.start.z + std::cos(angle) * (distance + inside), inside});
            }
            CHECK(w.sim->useSkill(w.player(), slot, 0));
            int marks = 0;
            float farthest = 0;
            w.run(sk.length + 0.1f, {}, TICK, [&] {
                marks += w.count(game::CombatEvent::AbilityMark);
                farthest = std::max(farthest, length(w.moved()));
            });
            CHECK(farthest <= distance);
            CHECK_EQ(marks, sk.markerCount);
        }
    });
}

TEST("Kampfsystem: Wasser und Steilhang begrenzen den Weg wie das Laufen") {
    Heightfield probe;
    probe.seed = 1337;
    int shores = 0;
    for (int k = 0; k < 4000 && shores < 6; ++k) {
        const Vec2 at{float(k % 64) * 23.0f - 700, float(k / 64) * 23.0f - 700};
        const float y = probe.height(at.x, at.y);
        if (y < 0.3f || y > 1.5f || probe.height(at.x, at.y - 5) > -1.5f) continue;
        AbilityWorld w(ClassId::Schuetze);
        const auto p = [&]() -> game::Actor& { return w.player(); };
        p().anim.pos = {at.x, y, at.y};
        game::PlayerInput in = moving(AHEAD);
        in.skill = 2;
        w.sim->update(TICK, in);
        w.run(0.5f, moving({}));
        ++shores;
        CHECK_NEAR(p().anim.pos.y, probe.height(p().anim.pos.x, p().anim.pos.z), 0.05);
        CHECK(p().anim.pos.y > -1.4f);
    }
    CHECK(shores > 0);
}

TEST("Kampfsystem: Ausfaelle halten vor dem Gegner, Anstuerme laufen durch ihn hindurch") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        if (sk.motion.mode == MotionMode::Backstep || sk.motion.mode == MotionMode::Strafe) return;
        AbilityWorld w(c);
        w.bringFoe(1.5f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), slot, 0));
        const Vec3 spot = w.foe().anim.pos;
        w.run(sk.motion.end, {}, TICK, [&] {
            w.holdFoe();
            w.foe().anim.pos = spot, w.foe().dashTime = 0;
        });
        const float beyond = dot(w.moved(), AHEAD);
        if (sk.motion.throughBodies && sk.motion.mode != MotionMode::Curve) CHECK(beyond > 2.5f);
        if (!sk.motion.throughBodies) CHECK(beyond < 1.2f);
    });
}

TEST("Kampfsystem: ein Ansturm trifft den Gegner im Weg einmal und stockt am Ende nicht noch einmal") {
    constexpr int CHARGE = 2;
    AbilityWorld w(ClassId::Bollwerk);
    CHECK(game::classDef(ClassId::Bollwerk).skills[size_t(CHARGE)].id == AbilityId::SteamCharge);
    w.bringFoe(4.5f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), CHARGE, 0));
    int hits = 0;
    float held = 0;
    w.run(1.5f, {}, TICK, [&] {
        w.holdFoe();
        hits += w.count(game::CombatEvent::Hit);
        held = std::max(held, w.player().hitStop);
    });
    CHECK_EQ(hits, 1);
    CHECK_EQ(held, 0.0f);
}

TEST("Kampfsystem: Eingabe waehrend der Bewegung verdoppelt den Weg nicht") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        if (sk.motion.mode == MotionMode::Strafe || sk.motion.mode == MotionMode::Backstep || sk.motion.mode == MotionMode::Channel) return;
        AbilityWorld w(c);
        CHECK(w.sim->useSkill(w.player(), slot, 0));
        w.run(sk.motion.start, moving(AHEAD));
        const Vec2 from = ground2(w.player().anim.pos);
        w.run(sk.motion.end - sk.motion.start, moving(AHEAD));
        CHECK(length(ground2(w.player().anim.pos) - from) < sk.motion.distance + 0.25f);
    });
}

TEST("Kampfsystem: nach dem Freigabezeitpunkt laeuft die Figur sofort weiter") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        AbilityWorld w(c);
        CHECK(w.sim->useSkill(w.player(), slot, 0));
        w.run(sk.cancel.moveFrom + 0.15f, moving(AHEAD));
        CHECK(dot(w.player().anim.velocity, AHEAD) > 0.6f * game::PLAYER_RUN);
    });
}

TEST("Kampfsystem: Verketten erst ab dem Kettenzeitpunkt, die Eingabe wird gepuffert") {
    AbilityWorld w(ClassId::Klinge);
    const SkillDef& twin = game::classDef(ClassId::Klinge).skills[0];
    CHECK(w.sim->useSkill(w.player(), 0, 0));
    w.run(twin.cancel.chainFrom - 0.1f);
    CHECK(!w.sim->useSkill(w.player(), 2, 0));
    game::PlayerInput in = moving({});
    in.skill = 2;
    w.sim->update(TICK, in);
    CHECK_EQ(w.player().ability.slot, 0);
    w.run(0.12f, moving({}));
    CHECK_EQ(w.player().ability.slot, 2);
    CHECK(!w.sim->useSkill(w.player(), 2, 0));
}

TEST("Kampfsystem: Faehigkeiten sind nur durch ihre Abklingzeit begrenzt") {
    AbilityWorld w(ClassId::Klinge);
    w.bringFoe(1.6f);
    const auto p = [&]() -> game::Actor& { return w.player(); };
    const SkillDef& whirl = game::classDef(p().cls).skills[2];
    CHECK(w.sim->useSkill(p(), 2, 0));
    CHECK_NEAR(p().cooldown[2], whirl.cooldown, 1e-4);
    w.run(whirl.length + 0.1f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(!w.sim->useSkill(p(), 2, 0));
    w.run(whirl.cooldown, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->useSkill(p(), 2, 0));
}

TEST("Kampfsystem: Ausweichen vor der Wirkung bricht ab und erstattet, danach nicht mehr") {
    for (const bool early : {true, false}) {
        AbilityWorld w(ClassId::Bollwerk);
        const SkillDef& hammer = game::classDef(ClassId::Bollwerk).skills[3];
        CHECK(w.sim->useSkill(w.player(), 3, 0));
        w.run(early ? 0.1f : hammer.impact + 0.05f);
        game::PlayerInput dodge = moving(RIGHT);
        dodge.dodge = true;
        w.sim->update(TICK, dodge);
        CHECK(w.player().anim.action == game::Action::Dodge);
        CHECK(!w.player().ability.active());
        if (early) CHECK(w.player().cooldown[3] <= 0);
        else CHECK(w.player().cooldown[3] > 10);
        int marks = 0;
        w.run(1.2f, {}, TICK, [&] { marks += w.count(game::CombatEvent::AbilityMark); });
        CHECK_EQ(marks, 0);
        CHECK_NEAR(w.player().anim.pos.y, w.hf.height(w.player().anim.pos.x, w.player().anim.pos.z), 1e-2);
    }
}

TEST("Kampfsystem: nur schwere Treffer beim Ausholen brechen unterbrechbare Faehigkeiten") {
    for (const float strength : {1.0f, 12.0f}) {
        AbilityWorld w(ClassId::Feldscher);
        w.bringFoe(1.4f);
        w.foe().attackCooldown = 0;
        w.foe().damageMul = strength;
        const auto p = [&]() -> game::Actor& { return w.player(); };
        int broken = 0, blows = 0;
        w.run(20.0f, {}, TICK, [&] {
            broken += w.count(game::CombatEvent::AbilityBroken);
            blows += p().hp < p().maxHp ? 1 : 0;
            p().hp = p().maxHp, p().cooldown = {};
            if (!p().ability.active()) w.sim->useSkill(p(), 1, 0);
        });
        CHECK(blows > 0);
        CHECK_EQ(broken > 0, strength > 1.0f);
    }
}

TEST("Kampfsystem: Betaeubung bricht die eigene Faehigkeit ab") {
    AbilityWorld w(ClassId::Feldscher);
    w.bringFoe(2.0f);
    const auto p = [&]() -> game::Actor& { return w.player(); };
    p().hp = p().maxHp * 0.5f;
    const float hurt = p().hp;
    CHECK(w.sim->useSkill(p(), 1, 0));
    w.run(0.1f, {}, TICK, [&] { w.holdFoe(); });
    p().fx.stunTime = 0.4f;
    w.sim->update(TICK, {});
    CHECK(!p().ability.active());
    w.run(1.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_NEAR(p().hp, hurt, 1e-3);
    CHECK(p().cooldown[1] < game::classDef(p().cls).skills[1].cooldown * 0.5f);
}

TEST("Kampfsystem: wer beim Ausholen stirbt, loest nach dem Aufstehen nichts mehr aus") {
    AbilityWorld w(ClassId::Bollwerk);
    const auto p = [&]() -> game::Actor& { return w.player(); };
    CHECK(w.sim->useSkill(p(), 3, 0));
    w.run(0.1f);
    p().hp = 0, p().anim.action = game::Action::Death, p().anim.actionTime = 0;
    w.sim->update(TICK, {});
    CHECK(!p().ability.active());
    p().hp = p().maxHp, p().anim.action = game::Action::None;
    int marks = 0;
    w.run(1.5f, {}, TICK, [&] { marks += w.count(game::CombatEvent::AbilityMark); });
    CHECK_EQ(marks, 0);
}

TEST("Kampfsystem: jede Angriffsfaehigkeit trifft den Gegner vor der Figur") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        const bool answersOnly = sk.triggerCount > 0 && sk.triggers[0].on == game::TriggerEvent::Warded;
        if (answersOnly || (sk.damage <= 0 && sk.zone.damage <= 0)) return;
        AbilityWorld w(c);
        w.bringFoe(2.0f);
        const float before = w.foe().hp;
        CHECK(w.sim->useSkill(w.player(), slot, sk.targeting == game::Targeting::SoftEnemy ? w.enemy : 0));
        w.run(sk.length + 1.2f, {}, TICK, [&] { w.holdFoe(); });
        CHECK(w.foe().hp < before);
    });
}

TEST("Kampfsystem: Betaeubung, Spott und Rueckstoss kommen beim Gegner an") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        if (sk.stun <= 0 && sk.taunt <= 0) return;
        AbilityWorld w(c);
        w.bringFoe(1.5f);
        CHECK(w.sim->useSkill(w.player(), slot, w.enemy));
        float stun = 0, taunt = 0, shove = 0;
        w.run(sk.length, {}, TICK, [&] {
            w.foe().attackCooldown = 100;
            stun = std::max(stun, w.foe().fx.stunTime);
            taunt = std::max(taunt, w.foe().fx.tauntTime);
            shove = std::max(shove, w.foe().dashTime);
        });
        if (sk.stun > 0) CHECK(stun > sk.stun * 0.8f);
        if (sk.taunt > 0) CHECK(taunt > sk.taunt * 0.8f && w.foe().fx.tauntBy == w.player().id);
        if (sk.knockback > 0) CHECK(shove > 0);
    });
}

TEST("Kampfsystem: Ausweichfenster schuetzen vor Schaden, davor und danach nicht") {
    for (const auto& [cls, slot] : {std::pair{ClassId::Schuetze, 2}, std::pair{ClassId::Klinge, 1}, std::pair{ClassId::Klinge, 3}, std::pair{ClassId::Klinge, 4}, std::pair{ClassId::Feldscher, 3}}) {
        const SkillDef& sk = game::classDef(cls).skills[size_t(slot)];
        CHECK(sk.evadeTo > sk.evadeFrom);
        AbilityWorld w(cls);
        CHECK(!game::evading(w.player()));
        CHECK(w.sim->useSkill(w.player(), slot, 0));
        float t = 0;
        while (t < sk.length - 0.02f) {
            w.sim->update(TICK, {});
            t += TICK;
            if (t > sk.evadeFrom + 0.01f && t < sk.evadeTo - 0.01f) CHECK(game::evading(w.player()));
            if (t > sk.evadeTo + 0.02f) CHECK(!game::evading(w.player()));
        }
    }
}

TEST("Kampfsystem: Feldscher heilt sich und die Gruppe, die Lebenslinie holt Gefallene zurueck") {
    for (int slot = 0; slot < game::SKILL_SLOTS; ++slot) {
        AbilityWorld w(ClassId::Feldscher);
        w.sim->fillParty(3);
        w.run(0.1f);
        const SkillDef& sk = game::classDef(ClassId::Feldscher).skills[size_t(slot)];
        std::vector<int> ids;
        for (game::Actor& a : w.sim->actors())
            if (a.bot) ids.push_back(a.id);
        CHECK_EQ(int(ids.size()), 2);
        for (const int id : ids) {
            game::Actor& a = *w.sim->find(id);
            a.anim.pos = w.player().anim.pos + Vec3{id == ids[0] ? 1.5f : -1.5f, 0, -1.5f};
            a.hp = a.maxHp * 0.4f;
            a.cooldown.fill(100);
        }
        if (sk.revive > 0) w.sim->find(ids[1])->hp = 0, w.sim->find(ids[1])->anim.action = game::Action::Death;
        CHECK(w.sim->useSkill(w.player(), slot, ids[0]));
        w.run(sk.length + 1.0f, {}, TICK, [&] {
            for (const int id : ids) w.sim->find(id)->regenDelay = 100;
        });
        const game::Actor& patient = *w.sim->find(ids[0]);
        if (sk.heal > 0) CHECK(patient.hp >= patient.maxHp * 0.4f + sk.heal * 0.9f);
        if (sk.shield > 0) CHECK(patient.fx.shield > sk.shield * 0.9f);
        if (sk.revive > 0) CHECK(w.sim->find(ids[1])->alive());
    }
}

TEST("Kampfsystem: Drohne schiesst, Druckfeld bremst, Bake heilt, Barriere folgt, alle vergehen") {
    {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(8.0f);
        CHECK(w.sim->useSkill(w.player(), 1, w.enemy));
        w.run(0.6f, {}, TICK, [&] { w.holdFoe(); });
        CHECK_EQ(int(w.sim->zones().size()), 1);
        const Vec3 nest = w.sim->zones()[0].pos;
        const float before = w.foe().hp;
        w.run(3.0f, moving(RIGHT), TICK, [&] { w.holdFoe(); });
        CHECK(before - w.foe().hp > 2.5f * game::abilityDef(AbilityId::ClockworkDrone).zone.damage);
        CHECK(length(w.sim->zones()[0].pos - nest) < 1e-4f);
        w.run(10.0f);
        CHECK(w.sim->zones().empty());
    }
    {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(1.5f);
        CHECK(w.sim->useSkill(w.player(), 3, w.enemy));
        w.run(0.9f);
        CHECK_EQ(int(w.sim->zones().size()), 1);
        CHECK(length(ground2(w.sim->zones()[0].pos) - ground2(w.start)) < 0.1f);
        w.foe().anim.pos = w.start;
        w.run(0.55f, {}, TICK, [&] { w.foe().attackCooldown = 100, w.foe().anim.pos = w.start; });
        CHECK(w.foe().fx.slowTime > 0 && w.foe().fx.slow > 0.45f);
    }
    {
        AbilityWorld w(ClassId::Feldscher);
        const auto p = [&]() -> game::Actor& { return w.player(); };
        p().hp = p().maxHp * 0.3f;
        CHECK(w.sim->useSkill(p(), 2, 0));
        w.run(0.9f);
        const float planted = p().hp;
        w.run(3.0f);
        CHECK(p().hp >= planted + 2 * game::abilityDef(AbilityId::RestorationBeacon).zone.heal);
        p().cooldown = {};
        CHECK(w.sim->useSkill(p(), 3, 0));
        w.run(1.0f);
        w.run(1.0f, moving(RIGHT));
        CHECK(length(ground2(w.sim->zones().back().pos) - ground2(p().anim.pos)) < 0.2f);
        CHECK(p().fx.guard > 0.3f && p().fx.guardTime > 0);
    }
}

TEST("Kampfsystem: gleiche Eingaben ergeben Bit fuer Bit denselben Kampf") {
    auto fight = [](ClassId c) {
        AbilityWorld w(c);
        w.bringFoe(3.0f);
        std::vector<float> trace;
        for (int i = 0; i < 600; ++i) {
            const float angle = float(i) * 0.013f;
            game::PlayerInput in = moving({std::sin(angle), std::cos(angle)});
            in.skill = i % 20 == 0 ? (i / 20) % game::SKILL_SLOTS : -1;
            in.dodge = i % 170 == 169;
            w.sim->update(TICK, in);
            const game::Actor& p = w.player();
            trace.insert(trace.end(), {p.anim.pos.x, p.anim.pos.y, p.anim.pos.z, p.anim.yaw, p.hp, float(w.sim->projectiles().size()), float(w.sim->zones().size())});
        }
        return trace;
    };
    for (int c = 0; c < int(ClassId::Count); ++c) CHECK(fight(ClassId(c)) == fight(ClassId(c)));
}

TEST("Kampfsystem: Vorhersage bewegt nur die eigene Figur und richtet nichts an") {
    AbilityWorld server(ClassId::Bollwerk), client(ClassId::Bollwerk);
    server.bringFoe(2.5f), client.bringFoe(2.5f);
    const Vec3 spot = client.foe().anim.pos;
    for (int i = 0; i < 60; ++i) {
        game::PlayerInput in = moving({});
        in.skill = i == 0 ? 2 : -1;
        client.sim->predictPlayer(TICK, in);
    }
    CHECK(length(client.moved()) > 5.0f);
    CHECK_EQ(client.foe().hp, client.foe().maxHp);
    CHECK(length(client.foe().anim.pos - spot) < 1e-6f);
}

TEST("Faehigkeitsposen: Huelle 0 an Anfang und Ende, endlich, ohne Spruenge, beide Seiten") {
    constexpr float STEP = 1.0f / 240;
    constexpr float MAX_LEG_STEP = 0.2f;
    forEachAbility([&](ClassId, int, const SkillDef& sk) {
        for (const float side : {-1.0f, 1.0f}) {
            CHECK_NEAR(game::skillPose(sk.id, 0, side).weight, 0, 1e-6);
            CHECK_NEAR(game::skillPose(sk.id, sk.length, side).weight, 0, 1e-6);
            CHECK_NEAR(game::skillPose(sk.id, sk.impact, side).weight, 1, 1e-6);
            CHECK_NEAR(std::cos(game::skillPose(sk.id, sk.length, side).spin), 1, 1e-4);
            game::SkillPose before = game::skillPose(sk.id, 0, side);
            for (float t = STEP; t <= sk.length; t += STEP) {
                const game::SkillPose now = game::skillPose(sk.id, t, side);
                CHECK(std::isfinite(now.drop) && std::isfinite(now.spin) && std::isfinite(now.spinePitch));
                CHECK(now.legOverride >= 0 && now.legOverride <= 1 && now.hop >= 0);
                const float legs = now.weight * now.legOverride;
                for (size_t foot = 0; foot < 2; ++foot) {
                    CHECK(std::abs(now.footFwd[foot] - before.footFwd[foot]) * legs < MAX_LEG_STEP);
                    CHECK(std::abs(now.footSide[foot] - before.footSide[foot]) * legs < MAX_LEG_STEP);
                    CHECK(now.footLift[foot] >= -1e-4f && std::abs(now.footLift[foot] - before.footLift[foot]) < MAX_LEG_STEP);
                }
                CHECK(std::abs(now.spin - before.spin) * now.weight < 0.5f && std::abs(now.hop - before.hop) < 0.1f && std::abs(now.drop - before.drop) < 0.15f);
                before = now;
            }
        }
    });
}

TEST("Faehigkeitsposen: die fuenf Faehigkeiten einer Klasse sehen im Wirkmoment verschieden aus") {
    const game::HumanoidAnimator animator;
    Heightfield hf;
    hf.seed = 1337;
    const game::Ground ground{&hf};
    const auto& rig = game::humanoidRig();
    const game::Weapon weapons[] = {game::Weapon::Sabre, game::Weapon::LanternStaff, game::Weapon::Cleaver, game::Weapon::Rifle, game::Weapon::GreatKatana};
    const game::Offhand offhands[] = {game::Offhand::TowerShield, game::Offhand::None, game::Offhand::Cleaver, game::Offhand::None, game::Offhand::None};
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const game::ClassDef& cls = game::classDef(ClassId(c));
        std::array<std::vector<Mat4>, game::SKILL_SLOTS> joints;
        for (size_t slot = 0; slot < joints.size(); ++slot) {
            game::CharacterState s;
            s.pos = {0, hf.height(0, 0), 0};
            s.weapon = uint8_t(weapons[c]);
            s.offhand = uint8_t(offhands[c]);
            s.weaponDrawn = 1;
            s.attackStyle = cls.attackStyle;
            s.action = game::Action::Skill;
            s.ability = cls.skills[slot].id;
            s.actionTime = cls.skills[slot].impact;
            Pose pose;
            Mat4 root;
            animator.evaluate(s, ground, pose, root);
            computeWorld(rig.skel, pose, root, joints[slot]);
        }
        const auto at = [](const std::vector<Mat4>& w, int bone) { return Vec3{w[size_t(bone)].m[12], w[size_t(bone)].m[13], w[size_t(bone)].m[14]}; };
        for (size_t a = 0; a < joints.size(); ++a)
            for (size_t b = a + 1; b < joints.size(); ++b) {
                float apart = 0;
                for (const int bone : {rig.hand[0], rig.hand[1], rig.foot[0], rig.foot[1], rig.head, rig.chest}) apart += length(at(joints[a], bone) - at(joints[b], bone));
                CHECK(apart > 0.25f);
            }
    }
}

namespace {
struct NetGame {
    AbilityWorld server, client;
    game::CombatServer authority;
    game::CombatClient local;
    game::SimulatedLink<std::vector<game::CommandPacket>> up;
    game::SimulatedLink<game::CombatSnapshot> down;
    int tick = 0;
    float largestJump = 0;

    NetGame(ClassId c, game::LinkQuality quality)
        : server(c), client(c), authority(*server.sim), local(*client.sim), up(quality, 11), down(quality, 23) {}

    void step(const game::PlayerInput& input) {
        constexpr int SNAPSHOT_EVERY = 2;
        const float now = float(tick) * game::NET_TICK;
        const Vec3 before = local.shownPosition();
        up.send(now, local.step(input));
        for (const auto& commands : up.receive(now)) authority.receive(commands);
        authority.tick();
        if (++tick % SNAPSHOT_EVERY == 0) down.send(now, authority.snapshot());
        for (const game::CombatSnapshot& s : down.receive(now)) local.receive(s);
        largestJump = std::max(largestJump, length(local.shownPosition() - before));
    }
    float apart() { return length(ground2(client.player().anim.pos) - ground2(server.player().anim.pos)); }
};
constexpr game::LinkQuality LINKS[] = {{0, 0, 0}, {0.05f, 0.01f, 0}, {0.125f, 0.03f, 0.05f}};
}  // namespace

TEST("Netz: Vorhersage und Server landen bei jeder Faehigkeit am selben Ort, ohne Ruck") {
    forEachAbility([&](ClassId c, int slot, const SkillDef& sk) {
        for (const game::LinkQuality& link : LINKS) {
            NetGame g(c, link);
            for (int i = 0; i < 20; ++i) g.step(moving({}));
            game::PlayerInput press = moving({});
            press.skill = slot;
            const Vec3 start = g.local.shownPosition();
            g.step(press);
            CHECK(g.client.player().ability.active());
            for (int i = 0; i < int(sk.motion.end / game::NET_TICK) + 2; ++i) g.step(moving({}));
            CHECK(length(ground2(g.local.shownPosition()) - ground2(start)) >= 0.9f * chord(sk.motion));
            for (int i = 0; i < 120; ++i) g.step(moving({}));
            CHECK(g.apart() < 0.01f);
            CHECK_NEAR(length(g.server.moved()), chord(sk.motion), 0.06);
            CHECK_EQ(g.client.player().cooldown[size_t(slot)] > 0, g.server.player().cooldown[size_t(slot)] > 0);
            if (sk.motion.mode != MotionMode::Teleport) CHECK(g.largestJump < 0.7f);
        }
    });
}

TEST("Netz: ein laufender Kampf bleibt unter Latenz, Schwankung und Verlust beisammen") {
    for (int c = 0; c < int(ClassId::Count); ++c)
        for (const game::LinkQuality& link : LINKS) {
            NetGame g{ClassId(c), link};
            int serverMarks = 0;
            for (int i = 0; i < 1200; ++i) {
                const float angle = float(i / 40) * 0.9f;
                game::PlayerInput in = moving({std::sin(angle), std::cos(angle)});
                in.skill = i % 45 == 10 ? (i / 45) % game::SKILL_SLOTS : -1;
                in.dodge = i % 200 == 150;
                g.step(in);
                serverMarks += g.server.count(game::CombatEvent::AbilityMark);
                CHECK(g.local.pending() < 40);
            }
            CHECK(serverMarks > 12);
            for (int i = 0; i < 90; ++i) g.step(moving({}));
            CHECK(g.apart() < 0.02f);
            CHECK(length(g.local.shownPosition() - g.server.player().anim.pos) < 0.05f);
        }
}

TEST("Netz: der Server weist Unmoegliches zurueck, der Client nimmt es zurueck") {
    AbilityWorld server(ClassId::Schuetze);
    game::CombatServer authority(*server.sim);
    const float bad = std::numeric_limits<float>::quiet_NaN();
    uint32_t seq = 0;
    int casts = 0;
    float fastest = 0;
    for (int i = 0; i < 240; ++i) {
        std::vector<game::CommandPacket> flood;
        for (int k = 0; k < 10; ++k) {
            game::PlayerInput in;
            in.move = k % 3 == 0 ? Vec2{bad, 1} : Vec2{50, 0};
            in.aim = k % 2 == 0 ? Vec2{bad, bad} : Vec2{0, -900};
            in.skill = k % 4 == 0 ? 99 : 2;
            flood.push_back({++seq, in});
        }
        authority.receive(flood);
        authority.receive(flood);
        authority.tick();
        casts += server.count(game::CombatEvent::Skill);
        fastest = std::max(fastest, length(server.player().anim.velocity));
        CHECK(std::isfinite(server.player().anim.pos.x) && std::isfinite(server.player().anim.pos.z));
    }
    CHECK_EQ(casts, 1);
    CHECK(fastest < 40.0f);
    CHECK(authority.refused() > 0);

    NetGame g(ClassId::Schuetze, LINKS[1]);
    for (int i = 0; i < 20; ++i) g.step(moving({}));
    g.server.player().cooldown[2] = 5;
    game::PlayerInput press = moving({});
    press.skill = 2;
    g.step(press);
    CHECK(g.client.player().ability.active());
    for (int i = 0; i < 60; ++i) g.step(moving({}));
    CHECK(!g.client.player().ability.active());
    CHECK(length(g.server.moved()) < 0.01f);
    CHECK(length(ground2(g.local.shownPosition()) - ground2(g.server.player().anim.pos)) < 0.02f);
}

TEST("Netz: Schaden entsteht nur auf dem Server und genau einmal") {
    NetGame g(ClassId::Bollwerk, LINKS[2]);
    g.server.bringFoe(1.8f);
    for (int i = 0; i < 30; ++i) g.server.holdFoe(), g.step(moving({}));
    const float before = g.server.foe().hp;
    game::PlayerInput press = moving({});
    press.skill = 0;
    g.step(press);
    int hits = 0;
    for (int i = 0; i < 90; ++i) {
        g.server.holdFoe();
        g.step(moving({}));
        hits += g.server.count(game::CombatEvent::Hit);
    }
    CHECK_EQ(hits, 1);
    const SkillDef& sk = game::abilityDef(AbilityId::PistonStrike);
    CHECK_NEAR(before - g.server.foe().hp, sk.damage * game::classDef(ClassId::Bollwerk).damage, 3.0);
}

TEST("Netz: andere Figuren gleiten zwischen den Schnappschuessen") {
    NetGame g(ClassId::Schuetze, LINKS[1]);
    g.server.bringFoe(9.0f);
    const int id = g.server.enemy;
    Vec3 last;
    bool known = false;
    float largest = 0, travelled = 0;
    for (int i = 0; i < 300; ++i) {
        game::Actor& foe = g.server.foe();
        foe.anim.pos.x += 5.0f * game::NET_TICK;
        foe.fx.stunTime = 1, foe.attackCooldown = 100;
        g.step(moving({}));
        for (const game::RemoteBody& body : g.local.shownBodies()) {
            if (body.id != id) continue;
            if (known) largest = std::max(largest, std::abs(body.anim.pos.x - last.x)), travelled += body.anim.pos.x - last.x;
            last = body.anim.pos, known = true;
        }
    }
    CHECK(known && travelled > 18.0f);
    CHECK(largest < 3.0f * 5.0f * game::NET_TICK);
}

#include "game/content/ability_effects.hpp"

namespace {
bool drawable(const std::vector<EffectShape>& shapes) {
    for (const EffectShape& s : shapes) {
        const bool finite = std::isfinite(s.pos.x + s.pos.y + s.pos.z + s.yaw + s.span) && std::isfinite(s.size + s.height + s.alpha);
        if (!finite || s.size <= 0 || s.size > 30 || s.alpha < 0 || s.alpha > 1 || s.age < 0 || s.age > 1 || s.kind >= EffectKind::Count) return false;
    }
    return true;
}
}  // namespace

TEST("Effekte: jede Zeitmarke mit Bild zeichnet gueltige Formen und vergeht") {
    constexpr size_t MOST_SHAPES = 24;
    for (const Planned& plan : PLAN) {
        const game::SkillDef& def = game::abilityDef(plan.id);
        game::EffectAnchor anchor;
        size_t drawn = 0;
        for (int m = 0; m < def.markerCount; ++m) {
            const float life = game::markerEffectLife(def.markers[size_t(m)].vfx);
            for (float age = 0; age < life; age += 0.05f) {
                std::vector<EffectShape> shapes;
                game::appendMarkerEffect(def, m, anchor, age, shapes);
                CHECK(drawable(shapes));
                CHECK(shapes.size() <= MOST_SHAPES);
                drawn += shapes.size();
            }
            std::vector<EffectShape> late;
            game::appendMarkerEffect(def, m, anchor, life + 0.01f, late);
            CHECK(late.empty());
        }
        for (float t = 0; t < def.length; t += 0.03f) {
            std::vector<EffectShape> shapes;
            game::appendBodyEffect(def, t, anchor, {0, 1}, shapes);
            CHECK(drawable(shapes));
        }
        CHECK(drawn > 0);
    }
}

TEST("Effekte: jede Zone bleibt sichtbar, solange sie wirkt") {
    for (const Planned& plan : PLAN) {
        const game::SkillDef& def = game::abilityDef(plan.id);
        if (def.zone.kind == game::ZoneKind::None) continue;
        game::AbilityZone zone;
        zone.kind = def.zone.kind;
        zone.ability = def.id;
        for (float t = 0.1f; t < def.zone.life; t += 0.5f) {
            zone.time = t;
            zone.sinceTick = std::fmod(t, def.zone.tick);
            std::vector<EffectShape> shapes;
            game::appendZoneEffect(zone, {}, shapes);
            CHECK(!shapes.empty());
            CHECK(drawable(shapes));
        }
    }
}

TEST("Effekte: die Entwickleransicht zeigt den Weg vom Start bis zum geplanten Ziel") {
    AbilityWorld arena(ClassId::Schuetze);
    std::vector<EffectShape> idle;
    game::appendAbilityDebug(arena.player(), idle);
    CHECK(idle.empty());
    CHECK(arena.sim->useSkill(arena.player(), 2, 0));
    std::vector<EffectShape> shapes;
    game::appendAbilityDebug(arena.player(), shapes);
    CHECK(drawable(shapes));
    float farthest = 0;
    for (size_t k = 0; k <= 16 && k < shapes.size(); ++k) farthest = std::max(farthest, length(ground2(shapes[k].pos) - ground2(arena.player().ability.origin)));
    CHECK_NEAR(farthest, game::abilityDef(AbilityId::SlipstreamStep).motion.distance, 0.01f);
}

namespace {
constexpr int GREAT_ARC = 0, STEAM_MOON = 1, IRON_STANCE = 2, CLOUD_PATH = 3, SKY_SEAL = 4;
constexpr int FLOW = 0, EMBER = 1, OATH = 2;

void learn(AbilityWorld& w, int slot, int direction, int rank) {
    game::EvolutionProgress progress;
    progress.builds[game::abilityLibrary().find(game::classDef(ClassId::Ronin).skills[size_t(slot)].id)->id] = game::AbilityBuild{}.with(direction, rank);
    w.sim->adoptEvolution(progress);
}

float castTime(int slot) { return game::classDef(ClassId::Ronin).skills[size_t(slot)].length + 0.1f; }

float healthLost(AbilityWorld& w) { return w.foe().maxHp - w.foe().hp; }

float sealDamage(int breath) {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    w.bringFoe(1.6f);
    w.player().ability = {};
    w.player().breath = breath;
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
    w.run(castTime(SKY_SEAL), {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.player().breath, 0);
    return healthLost(w);
}
}  // namespace

TEST("Ronin: jeder Angriff trifft auf Entfernung, und kein Koerper wird von Hieb und Welle zugleich getroffen") {
    const auto basicHit = [](float distance) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        w.bringFoe(distance);
        game::PlayerInput attack;
        attack.attack = true;
        attack.aim = AHEAD;
        w.run(TICK, attack, TICK, [&] { w.holdFoe(); });
        w.run(1.5f, {}, TICK, [&] { w.holdFoe(); });
        return healthLost(w);
    };
    const float close = basicHit(1.8f), far = basicHit(10.0f);
    CHECK(close > 0);
    CHECK_NEAR(far / close, game::WAVE_SHARE, 0.02f);
    CHECK_NEAR(basicHit(18.0f), 0, 1e-3);
    for (const int slot : {GREAT_ARC, STEAM_MOON, SKY_SEAL}) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        w.bringFoe(9.0f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), slot, w.enemy));
        w.run(castTime(slot) + 0.6f, {}, TICK, [&] { w.holdFoe(); });
        CHECK(healthLost(w) > 0);
    }
}

TEST("Luftkampf: Grundangriff und Faehigkeiten treffen im Flug, der Held bleibt in der Luft und landet danach") {
    constexpr float HEIGHT = 3.0f;
    const auto launched = [](AbilityWorld& w) {
        w.sim->setCriticalHits(false);
        w.bringFoe(1.8f);
        w.player().ability = {};
        w.player().anim.pos.y += HEIGHT;
        w.player().anim.airborne = true;
        w.player().anim.vertVel = 0;
    };
    const auto above = [](AbilityWorld& w) { return w.player().anim.pos.y - w.hf.height(w.player().anim.pos.x, w.player().anim.pos.z); };
    for (int c = 0; c < int(ClassId::Count); ++c) {
        AbilityWorld w{ClassId(c)};
        launched(w);
        game::PlayerInput attack;
        attack.attack = true;
        attack.aim = AHEAD;
        w.run(TICK, attack, TICK, [&] { w.holdFoe(); });
        w.run(0.3f, {}, TICK, [&] { w.holdFoe(); });
        CHECK(healthLost(w) > 0);
        CHECK(above(w) > 0.5f * HEIGHT);
        w.run(3.0f, {}, TICK, [&] { w.holdFoe(); });
        CHECK(!w.player().anim.airborne);
    }
    forEachAbility([&](ClassId cls, int slot, const SkillDef& sk) {
        AbilityWorld w(cls);
        launched(w);
        CHECK(w.sim->useSkill(w.player(), slot, sk.targeting == game::Targeting::SoftEnemy ? w.enemy : 0));
        w.run(0.5f * sk.impact, {}, TICK, [&] { w.holdFoe(); });
        CHECK(w.player().ability.active() && w.player().anim.airborne);
        CHECK(above(w) > 0.6f * HEIGHT);
        w.run(sk.length + 3.0f, {}, TICK, [&] { w.holdFoe(); });
        CHECK(!w.player().anim.airborne && !w.player().ability.active());
        CHECK_NEAR(above(w), 0, 0.05f);
        const bool onlyAnswers = sk.guardTime > 0;
        if (sk.damage > 0 && !onlyAnswers && sk.targeting == game::Targeting::SoftEnemy) CHECK(healthLost(w) > 0);
    });
}

TEST("Luftkampf: der Ausweichschritt geht auch in der Luft, und Dampf haelt den Helden waehrend einer Faehigkeit oben") {
    AbilityWorld w(ClassId::Ronin);
    w.player().anim.pos.y += 4.0f;
    w.player().anim.airborne = true;
    game::PlayerInput dodge = moving(RIGHT);
    dodge.dodge = true;
    w.run(TICK, dodge);
    CHECK(w.player().anim.action == game::Action::Dodge);
    w.run(0.2f, moving(RIGHT));
    CHECK(w.player().anim.airborne);
    CHECK(length(w.moved()) > 1.5f);

    std::array<float, 2> left{};
    for (const bool held : {false, true}) {
        AbilityWorld seal(ClassId::Ronin);
        seal.player().anim.pos.y += 4.0f;
        seal.player().anim.airborne = true;
        CHECK(seal.sim->useSkill(seal.player(), SKY_SEAL, 0));
        game::PlayerInput in;
        in.jumpHeld = held;
        seal.run(1.0f, in);
        CHECK(seal.player().ability.active());
        left[held] = seal.player().anim.pos.y;
    }
    CHECK(left[1] > left[0] + 1.0f);
}

TEST("Ronin: vollendete Faehigkeiten geben Atem bis drei, ein Abbruch gibt keinen") {
    AbilityWorld w(ClassId::Ronin);
    for (const int slot : {GREAT_ARC, STEAM_MOON, IRON_STANCE, CLOUD_PATH}) {
        const int before = w.player().breath;
        w.player().cooldown = {};
        CHECK(w.sim->useSkill(w.player(), slot, 0));
        w.run(0.3f);
        CHECK_EQ(w.player().breath, before);
        w.run(castTime(slot));
        CHECK_EQ(w.player().breath, std::min(game::MAX_BREATH, before + 1));
    }
    AbilityWorld broken(ClassId::Ronin);
    CHECK(broken.sim->useSkill(broken.player(), GREAT_ARC, 0));
    broken.run(0.2f);
    game::PlayerInput dodge = moving(RIGHT);
    dodge.dodge = true;
    broken.run(TICK, dodge);
    broken.run(1.5f);
    CHECK_EQ(broken.player().breath, 0);
}

TEST("Ronin: das Himmelsiegel verbraucht allen Atem, jeder Punkt staerkt die vier Impulse um 12 %") {
    const float calm = sealDamage(0);
    CHECK(calm > 0);
    CHECK_NEAR(sealDamage(1) / calm, 1.12f, 0.01f);
    CHECK_NEAR(sealDamage(3) / calm, 1.36f, 0.01f);
}

TEST("Ronin: die Eisenruhe beantwortet genau den ersten abgewehrten Treffer und gibt dafuer einmal Atem") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    w.bringFoe(1.6f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    const auto attacked = [&](float seconds) {
        w.foe().anim.yaw = 0;
        CHECK(w.sim->externalAttack(w.enemy));
        w.run(seconds, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    };
    w.run(0.15f);
    CHECK_NEAR(healthLost(w), 0, 1e-3);
    CHECK_EQ(w.player().breath, 0);
    attacked(0.8f);
    const float counter = healthLost(w);
    CHECK(counter > 10);
    CHECK_EQ(w.player().breath, 1);
    attacked(0.8f);
    CHECK_NEAR(healthLost(w), counter, 1e-3);
    CHECK_EQ(w.player().breath, 1);
    w.run(1.5f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.player().breath, 2);
}

TEST("Ronin: in der Eisenruhe steht der Koerper still, mit Unerschuetterlich laeuft er") {
    std::array<float, 2> walked{};
    for (const int rank : {0, 3}) {
        AbilityWorld w(ClassId::Ronin);
        learn(w, IRON_STANCE, FLOW, rank);
        CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
        w.run(0.5f, moving({}));
        const Vec2 before = w.moved();
        w.run(1.2f, moving(RIGHT));
        CHECK(w.player().ability.active());
        walked[rank ? 1 : 0] = length(w.moved() - before);
    }
    CHECK(walked[0] < 0.05f);
    CHECK(walked[1] > 1.5f);
}

TEST("Ronin: Stille Uhr verkuerzt mit jedem Impuls nur die anderen Abklingzeiten") {
    std::array<std::array<float, 2>, 2> left{};
    for (const int rank : {0, 3}) {
        AbilityWorld w(ClassId::Ronin);
        learn(w, SKY_SEAL, OATH, rank);
        CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
        w.player().cooldown[size_t(CLOUD_PATH)] = 20;
        w.run(castTime(SKY_SEAL));
        left[rank ? 1 : 0] = {w.player().cooldown[size_t(CLOUD_PATH)], w.player().cooldown[size_t(SKY_SEAL)]};
    }
    CHECK_NEAR(left[0][0] - left[1][0], 4 * 0.3f, 0.02f);
    CHECK_NEAR(left[0][1], left[1][1], 0.02f);
}

TEST("Ronin: das Ruhesiegel schuetzt jeden nur einmal") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, CLOUD_PATH, OATH, 1);
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(castTime(CLOUD_PATH));
    CHECK(!w.sim->zones().empty());
    float most = 0;
    w.run(1.2f, {}, TICK, [&] {
        w.player().anim.pos = w.start;
        most = std::max(most, w.player().fx.shield);
    });
    CHECK(most > 0 && most < 12);
}

TEST("Wucht: Finsternistanz endet als Ultimate, Sichelschlag als Finisher, alles andere bleibt schnell") {
    using game::ImpactWeight;
    for (int id = 1; id < int(game::AbilityId::Count); ++id) {
        const game::AbilityMarker* blow = game::weightiestBlow(game::abilityDef(game::AbilityId(id)));
        const std::string key = game::abilityDef(game::AbilityId(id)).key;
        const ImpactWeight expected = key == "eclipse_dance" ? ImpactWeight::Ultimate : key == "ronin_great_arc" ? ImpactWeight::Finisher : ImpactWeight::Quick;
        CHECK((blow ? blow->weight : ImpactWeight::Quick) == expected);
    }
}

TEST("Wucht: das Dunkel waechst bis zum Schlag, kurz davor wird es still") {
    const game::SkillDef& dance = game::abilityDef(game::AbilityId::EclipseDance);
    const float blow = game::weightiestBlow(dance)->time;
    CHECK(!game::anticipationOf(dance, 0).active());
    CHECK(game::anticipationOf(dance, 0.3f * blow).darkness < game::anticipationOf(dance, 0.8f * blow).darkness);
    CHECK(!game::anticipationOf(dance, 0.8f * blow).quiet);
    CHECK(game::anticipationOf(dance, blow - 0.02f).quiet);
    CHECK(!game::anticipationOf(dance, blow + 0.01f).active());
}

TEST("Wucht: ein Ultimate steht laenger als ein Finisher, ein schneller Treffer gar nicht") {
    using game::ImpactWeight;
    const auto stands = [](ImpactWeight weight) {
        game::ImpactShow show;
        show.land(weight);
        float seconds = 0;
        for (; show.frozen(); seconds += 0.01f) show.update(0.01f);
        return seconds;
    };
    CHECK_EQ(stands(ImpactWeight::Quick), 0.0f);
    CHECK_NEAR(stands(ImpactWeight::Finisher), 0.15f, 0.02f);
    CHECK_NEAR(stands(ImpactWeight::Ultimate), 0.3f, 0.02f);
}

TEST("Wucht: das Dunkel hebt sich nach dem Schlag und die Bilder laufen wieder") {
    game::ImpactShow show;
    show.anticipate({0.7f, 1.0f, 0.05f, true});
    CHECK(show.quiet());
    show.land(game::ImpactWeight::Ultimate);
    CHECK(!show.quiet());
    CHECK(show.pictureTime(0.1f) < 0.01f);
    for (int k = 0; k < 100; ++k) show.update(0.01f);
    CHECK_EQ(show.darkness(), 0.0f);
    CHECK_EQ(show.pictureTime(0.1f), 0.1f);
}

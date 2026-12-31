#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <set>
#include <string>
#include <tuple>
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
    {AbilityId::PistonStrike, ClassId::Bollwerk, MotionMode::Lunge, 2, 4.5f},
    {AbilityId::IronBastion, ClassId::Bollwerk, MotionMode::ShieldedAdvance, 2, 12},
    {AbilityId::SteamCharge, ClassId::Bollwerk, MotionMode::Dash, 7, 10},
    {AbilityId::SeismicHammer, ClassId::Bollwerk, MotionMode::Leap, 4, 14},
    {AbilityId::FortressProtocol, ClassId::Bollwerk, MotionMode::ShieldedAdvance, 2, 30},
    {AbilityId::LanternPulse, ClassId::Feldscher, MotionMode::Lunge, 1, 2},
    {AbilityId::AetherInfusion, ClassId::Feldscher, MotionMode::Strafe, 1.5f, 8},
    {AbilityId::RestorationBeacon, ClassId::Feldscher, MotionMode::Lunge, 2, 20},
    {AbilityId::EmergencyWard, ClassId::Feldscher, MotionMode::Backstep, 2.5f, 15},
    {AbilityId::LifelineProtocol, ClassId::Feldscher, MotionMode::Channel, 4, 90},
    {AbilityId::TwinArc, ClassId::Klinge, MotionMode::Lunge, 2, 3},
    {AbilityId::Shadowstep, ClassId::Klinge, MotionMode::Teleport, 5, 8},
    {AbilityId::Whirlwind, ClassId::Klinge, MotionMode::Lunge, 0, 10},
    {AbilityId::PhantomGuard, ClassId::Klinge, MotionMode::Strafe, 1.5f, 8},
    {AbilityId::EclipseDance, ClassId::Klinge, MotionMode::Lunge, 0, 24},
    {AbilityId::AetherPulse, ClassId::Schuetze, MotionMode::Strafe, 1.2f, 2.5f},
    {AbilityId::PowderMine, ClassId::Schuetze, MotionMode::Lunge, 0.6f, 8},
    {AbilityId::ScatterShot, ClassId::Schuetze, MotionMode::Backstep, 4, 7},
    {AbilityId::GrappleHook, ClassId::Schuetze, MotionMode::Grapple, 22, 9},
    {AbilityId::AirStrike, ClassId::Schuetze, MotionMode::Lunge, 0, 60},
    {AbilityId::GreatArc, ClassId::Ronin, MotionMode::Lunge, 3, 8},
    {AbilityId::SteamMoon, ClassId::Ronin, MotionMode::Lunge, 0, 14},
    {AbilityId::IronStance, ClassId::Ronin, MotionMode::Lunge, 0, 12},
    {AbilityId::CloudPath, ClassId::Ronin, MotionMode::Dash, 8, 8},
    {AbilityId::SkySeal, ClassId::Ronin, MotionMode::Leap, 3, 24},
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
        CHECK(sk.impact > 0 && sk.impact < sk.recovery && sk.recovery < sk.length && sk.length <= (sk.motion.hang > 0 ? 3.0f : sk.motion.distance > 0 ? 1.5f : 2.5f));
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
        {ClassId::Schuetze, 2, {}, AHEAD * -1.0f},             {ClassId::Schuetze, 2, AHEAD, AHEAD * -1.0f},
        {ClassId::Schuetze, 3, {}, AHEAD},                     {ClassId::Feldscher, 3, {}, AHEAD * -1.0f},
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
        if (!sk.motion.throughBodies && sk.huntRange <= 0) CHECK(beyond < 1.2f);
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
        if (sk.motion.mode == MotionMode::Strafe || sk.motion.mode == MotionMode::Backstep || sk.motion.mode == MotionMode::Channel || sk.stanceWalk > 0) return;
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
        if (sk.parries || (sk.stun <= 0 && sk.taunt <= 0)) return;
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
    for (const auto& [cls, slot] : {std::pair{ClassId::Klinge, 1}, std::pair{ClassId::Klinge, 3}, std::pair{ClassId::Klinge, 4}, std::pair{ClassId::Feldscher, 3}}) {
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

TEST("Kampfsystem: Mine wartet, Bake heilt, Barriere folgt, alle vergehen") {
    {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(20.0f);
        CHECK(w.sim->useSkill(w.player(), 1, 0));
        w.run(0.6f, {}, TICK, [&] { w.holdFoe(); });
        CHECK_EQ(int(w.sim->zones().size()), 1);
        const Vec3 nest = w.sim->zones()[0].pos;
        w.run(5.0f, moving(RIGHT), TICK, [&] { w.holdFoe(); });
        CHECK_EQ(int(w.sim->zones().size()), 1);
        CHECK(length(w.sim->zones()[0].pos - nest) < 1e-4f);
        w.run(game::abilityDef(AbilityId::PowderMine).zone.life, {}, TICK, [&] { w.holdFoe(); });
        CHECK(w.sim->zones().empty());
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
            if (sk.motion.mode != MotionMode::Teleport) CHECK(g.largestJump < (sk.motion.mode == MotionMode::Grapple ? 1.2f : 0.7f));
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

TEST("Schuetze: der geladene Aetherpuls trifft haerter und stoppt beim ersten Gegner") {
    const auto lost = [](float seconds) {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(8.0f);
        const SkillDef& sk = game::abilityDef(AbilityId::AetherPulse);
        game::Actor second = w.foe();
        second.id = 90001;
        second.anim.pos = second.anim.pos + Vec3{AHEAD.x, 0, AHEAD.y} * 3.0f;
        w.sim->actors().push_back(second);
        game::PlayerInput in = moving({});
        in.skill = 0, in.heldSkill = 0;
        w.sim->update(TICK, in);
        in.skill = -1;
        const auto hold = [&] {
            for (game::Actor& a : w.sim->actors())
                if (a.faction == game::Faction::Hostile) a.attackCooldown = 100, a.fx.stunTime = std::max(a.fx.stunTime, 0.1f);
        };
        w.run(seconds, in, TICK, hold);
        in.heldSkill = -1;
        w.run(sk.length + 0.8f, in, TICK, hold);
        return std::pair{5000.0f - w.foe().hp, 5000.0f - w.sim->find(90001)->hp};
    };
    const auto tapped = lost(0.0f), full = lost(1.4f);
    CHECK(tapped.first > 0 && tapped.second <= 0);
    CHECK(full.first > tapped.first * 1.8f && full.second <= 0);
}

TEST("Schuetze: drei Minen warten scharf und gehen unter dem ersten Gegner hoch") {
    AbilityWorld w(ClassId::Schuetze);
    w.bringFoe(18.0f);
    const auto mines = [&] { return int(std::count_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Mine; })); };
    for (int k = 0; k < 3; ++k) {
        CHECK(w.sim->useSkill(w.player(), 1, 0));
        w.run(0.9f, moving(RIGHT), TICK, [&] { w.holdFoe(); });
        CHECK_EQ(mines(), k + 1);
    }
    CHECK(!w.sim->useSkill(w.player(), 1, 0));
    CHECK_EQ(mines(), 3);
    const float before = w.foe().hp;
    w.foe().anim.pos = w.sim->zones()[0].pos;
    int blasts = 0;
    w.run(0.2f, {}, TICK, [&] { w.holdFoe(), blasts += w.count(game::CombatEvent::Blast); });
    CHECK(blasts >= 1 && mines() < 3);
    CHECK(before - w.foe().hp >= game::abilityDef(AbilityId::PowderMine).zone.damage * 0.5f);
    w.foe().anim.pos = w.start + Vec3{60, 0, 60};
    w.run(game::abilityDef(AbilityId::PowderMine).cooldown + 0.5f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->useSkill(w.player(), 1, 0));
}

TEST("Schuetze: die Donnerbuechse zerreisst aus der Naehe und wirft den Schuetzen zurueck") {
    const auto shot = [](float ahead) {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(ahead);
        CHECK(w.sim->useSkill(w.player(), 2, w.enemy));
        w.run(0.9f, {}, TICK, [&] { w.holdFoe(); });
        return std::pair{5000.0f - w.foe().hp, dot(w.moved(), AHEAD)};
    };
    const auto close = shot(1.8f), far = shot(8.0f), beyond = shot(13.0f);
    CHECK(far.first > 0 && close.first > far.first * 2.5f);
    CHECK(beyond.first <= 0);
    CHECK(close.second < -3.0f && far.second < -3.0f);
}

TEST("Schuetze: der Enterhaken zieht zum Gegner und an die Wand, nicht hindurch") {
    {
        AbilityWorld w(ClassId::Schuetze);
        w.bringFoe(15.0f);
        CHECK(w.sim->useSkill(w.player(), 3, w.enemy));
        w.run(0.9f, {}, TICK, [&] { w.holdFoe(); });
        const float gap = length(ground2(w.foe().anim.pos) - ground2(w.player().anim.pos));
        CHECK(gap > 0.5f && gap < 2.6f);
        CHECK(w.foe().hp < w.foe().maxHp);
    }
    {
        AbilityWorld w(ClassId::Schuetze);
        const Vec2 wall = ground2(w.start) + AHEAD * 10.0f;
        w.colliders.push_back({wall.x, wall.y, 1.5f});
        CHECK(w.sim->useSkill(w.player(), 3, 0));
        w.run(0.9f);
        const float way = dot(w.moved(), AHEAD);
        CHECK(way > 5.5f && way < 9.0f);
    }
    {
        AbilityWorld w(ClassId::Schuetze);
        CHECK(w.sim->useSkill(w.player(), 3, 0));
        w.run(0.9f);
        CHECK_NEAR(dot(w.moved(), AHEAD), game::abilityDef(AbilityId::GrappleHook).motion.distance, 0.3f);
        CHECK(!w.player().anim.airborne);
    }
}

TEST("Schuetze: der Luftschlag wirft jede Bombe einzeln auf das Ziel") {
    AbilityWorld w(ClassId::Schuetze);
    w.bringFoe(14.0f);
    CHECK(w.sim->useSkill(w.player(), 4, w.enemy));
    int blasts = 0, most = 0;
    float first = 0, t = 0;
    w.run(9.0f, {}, TICK, [&] {
        w.holdFoe();
        t += TICK;
        const int now = w.count(game::CombatEvent::Blast);
        blasts += now, most = std::max(most, now);
        if (now && first <= 0) first = t;
    });
    const game::ZoneDef& strike = game::abilityDef(AbilityId::AirStrike).zone;
    CHECK_EQ(blasts, strike.bombs());
    CHECK_EQ(most, 1);
    CHECK(first > 0.8f);
    CHECK(5000.0f - w.foe().hp > strike.damage * 2.0f);
    CHECK(w.sim->zones().empty());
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
    CHECK_NEAR(farthest, game::abilityDef(AbilityId::ScatterShot).motion.distance, 0.01f);
}

namespace {
constexpr int GREAT_ARC = 0, STEAM_MOON = 1, IRON_STANCE = 2, CLOUD_PATH = 3, SKY_SEAL = 4;
constexpr int FLOW = 0, EMBER = 1, OATH = 2;

void learn(AbilityWorld& w, int slot, int direction, int rank) {
    game::EvolutionProgress progress;
    progress.builds[game::abilityLibrary().find(game::classDef(w.player().cls).skills[size_t(slot)].id)->id] = game::AbilityBuild{}.with(direction, rank);
    w.sim->adoptEvolution(progress);
}

float castTime(int slot, ClassId cls = ClassId::Ronin) { return game::classDef(cls).skills[size_t(slot)].length + 0.1f; }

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
    for (const int slot : {GREAT_ARC, SKY_SEAL}) {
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

namespace {
struct ChargedCut {
    float damage = 0, width = 0, pushed = 0, walked = 0, charge = 0;
};

ChargedCut chargedCut(float holdSeconds, float distance, float dt = TICK, int steam = 0) {
    AbilityWorld w(ClassId::Ronin);
    learn(w, GREAT_ARC, FLOW, steam);
    w.sim->setCriticalHits(false);
    w.bringFoe(distance);
    w.player().ability = {};
    game::PlayerInput press = moving(RIGHT * -1.0f);
    press.skill = press.heldSkill = GREAT_ARC;
    press.target = w.enemy;
    w.run(dt, press, dt, [&] { w.holdFoe(); });
    game::PlayerInput hold = press;
    hold.skill = -1;
    w.run(holdSeconds, hold, dt, [&] { w.holdFoe(); });
    ChargedCut cut;
    cut.walked = length(w.moved());
    const Vec2 foe = ground2(w.foe().anim.pos);
    w.run(2.0f, {}, dt, [&] {
        w.holdFoe();
        cut.charge = std::max(cut.charge, w.player().ability.charge);
        for (const game::Projectile& p : w.sim->projectiles()) cut.width = std::max(cut.width, p.width);
    });
    cut.damage = healthLost(w);
    cut.pushed = length(ground2(w.foe().anim.pos) - foe);
    return cut;
}
}  // namespace

TEST("Ronin: der Sichelschlag laedt beim Halten auf, Klinge und Schaden wachsen mit, der Rueckstoss kommt erst mit dem Dampf") {
    const ChargedCut tap = chargedCut(0.0f, 9.0f), half = chargedCut(1.05f, 9.0f), full = chargedCut(2.2f, 9.0f);
    CHECK_NEAR(tap.charge, 0, 1e-3);
    CHECK_NEAR(half.charge, 0.5f, 0.05f);
    CHECK_NEAR(full.charge, 1.0f, 1e-3);
    CHECK(tap.damage > 0);
    CHECK(half.damage > 1.5f * tap.damage && full.damage > 1.3f * half.damage);
    CHECK_NEAR(full.damage / tap.damage, 2.5f, 0.05f);
    CHECK_NEAR(full.width / tap.width, 2.2f, 0.02f);
    CHECK(full.pushed < 0.3f);
    CHECK_NEAR(full.pushed, tap.pushed, 0.05f);
    const auto steamed = [](float hold) { return chargedCut(hold, 9.0f, TICK, 1).pushed; };
    const float light = steamed(0.0f), heavy = steamed(2.2f);
    CHECK(light > 0.6f);
    CHECK(heavy > light + 1.5f);
}

TEST("Ronin: beim Aufladen laeuft der Held weiter, und nach zu langem Halten loest der Hieb von selbst aus") {
    CHECK(chargedCut(1.5f, 9.0f).walked > 4.0f);
    AbilityWorld w(ClassId::Ronin);
    game::PlayerInput hold = moving({});
    hold.skill = hold.heldSkill = GREAT_ARC;
    w.run(TICK, hold);
    hold.skill = -1;
    w.run(2.0f, hold);
    CHECK(game::charging(w.player()));
    w.run(4.0f, hold);
    CHECK(!w.player().ability.active());
}

TEST("Ronin: Ladung haengt nicht an der Bildrate, und Ausweichen bricht sie ab") {
    CHECK_NEAR(chargedCut(1.0f, 9.0f, 1.0f / 30.0f).charge, chargedCut(1.0f, 9.0f, 1.0f / 120.0f).charge, 0.04f);
    AbilityWorld w(ClassId::Ronin);
    game::PlayerInput hold = moving(RIGHT);
    hold.skill = hold.heldSkill = GREAT_ARC;
    w.run(TICK, hold);
    hold.skill = -1;
    w.run(1.0f, hold);
    hold.dodge = true;
    w.run(TICK, hold);
    CHECK(!w.player().ability.active());
    CHECK(w.sim->projectiles().empty());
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

TEST("Ronin: das Himmelsiegel verbraucht allen Atem, jeder Punkt staerkt die Hiebe um 12 %") {
    const float calm = sealDamage(0);
    CHECK(calm > 0);
    CHECK_NEAR(sealDamage(1) / calm, 1.12f, 0.01f);
    CHECK_NEAR(sealDamage(3) / calm, 1.36f, 0.01f);
}

TEST("Ronin: die Eisenruhe pariert genau einen Angriff ganz, die Druckwelle trifft") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    w.bringFoe(1.6f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    const auto attacked = [&](float seconds) {
        const Vec2 at = ground2(w.player().anim.pos) + AHEAD * 1.6f;
        w.foe().anim.pos = {at.x, w.hf.height(at.x, at.y), at.y};
        w.foe().anim.yaw = 0;
        CHECK(w.sim->externalAttack(w.enemy));
        w.run(seconds, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    };
    w.run(0.15f);
    const float health = w.player().hp;
    CHECK_NEAR(healthLost(w), 0, 1e-3);
    CHECK_EQ(w.player().fx.shield, 0.0f);
    attacked(1.0f);
    const float answer = healthLost(w);
    CHECK(answer > 20);
    CHECK(length(ground2(w.foe().anim.pos) - ground2(w.player().anim.pos)) < 2.5f);
    CHECK_EQ(w.player().hp, health);
    CHECK_EQ(w.player().breath, 2);
    CHECK(!w.player().ability.active());
    w.foe().dashTime = 0;
    w.foe().fx = {};
    w.foe().anim.action = game::Action::None;
    attacked(0.8f);
    CHECK(w.player().hp < health);
    CHECK_NEAR(healthLost(w), answer, 1e-3);
}

TEST("Ronin: Blutung verbraucht die Parade nicht, und ohne Angriff verfaellt sie") {
    AbilityWorld w(ClassId::Ronin);
    w.bringFoe(6.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    w.run(0.1f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.player().fx.parryTime > 0);
    const float health = w.player().hp;
    w.player().fx.bleedTime = 1.0f, w.player().fx.bleed = 5, w.player().fx.bleedTick = 0, w.player().fx.bleedBy = w.enemy;
    w.run(0.3f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.player().hp < health);
    CHECK(w.player().fx.parryTime > 0);
    CHECK_NEAR(healthLost(w), 0, 1e-3);
    w.run(2.5f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.player().fx.parryTime, 0.0f);
}

TEST("Ronin: in der Eisenruhe geht der Held weiter") {
    AbilityWorld w(ClassId::Ronin);
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    w.run(0.5f, moving({}));
    const Vec2 before = w.moved();
    w.run(1.2f, moving(RIGHT));
    CHECK(w.player().ability.active());
    CHECK(length(w.moved() - before) > 2.0f);
}

namespace {
struct HeldGuard {
    float damage = 0, pushed = 0;
    bool stood = false, steamed = false;
};

HeldGuard heldGuard(int rank, float hold, float distance, bool attackedMidway = false) {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    learn(w, IRON_STANCE, FLOW, rank);
    w.bringFoe(distance);
    w.foe().anim.yaw = 0;
    w.player().ability = {};
    game::PlayerInput press = moving({});
    press.skill = press.heldSkill = IRON_STANCE;
    w.run(TICK, press, TICK, [&] { w.holdFoe(); });
    press.skill = -1;
    const Vec2 stood = ground2(w.foe().anim.pos);
    HeldGuard out;
    w.run(0.5f * hold, press, TICK, [&] { w.holdFoe(); });
    if (attackedMidway) CHECK(w.sim->externalAttack(w.enemy));
    w.run(0.5f * hold, press);
    out.stood = w.player().fx.parryTime > 0;
    w.run(0.6f);
    out.steamed = std::any_of(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Steam; });
    out.damage = healthLost(w), out.pushed = length(ground2(w.foe().anim.pos) - stood);
    return out;
}
}  // namespace

TEST("Ronin: gehalten laedt die Eisenruhe ihre Druckwelle auf und entlaedt sie beim Loslassen auch ohne Parade") {
    CHECK_NEAR(heldGuard(1, 1.0f, 2.0f).damage, 0, 1e-3);
    const HeldGuard light = heldGuard(2, 0.7f, 2.0f), full = heldGuard(2, 3.0f, 2.0f);
    CHECK(light.stood && full.stood);
    CHECK(light.damage > 0);
    CHECK(full.damage > 1.4f * light.damage);
    CHECK(full.pushed > light.pushed + 1.0f);
    CHECK_NEAR(heldGuard(2, 0.7f, 8.5f).damage, 0, 1e-3);
    CHECK(heldGuard(2, 3.0f, 8.5f).damage > 0);
    CHECK(!full.steamed);
    CHECK(heldGuard(3, 1.0f, 2.0f).steamed);
}

TEST("Ronin: ein Angriff beim Aufladen wird pariert und entlaedt die Druckwelle sofort") {
    const HeldGuard met = heldGuard(2, 1.6f, 1.6f, true);
    CHECK(met.damage > 0);
    CHECK(!met.stood);
}

TEST("Ronin: die Dampfwolke verschluckt feindliche Geschosse und draengt Gegner hinaus, dann vergeht sie") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, IRON_STANCE, FLOW, 3);
    w.bringFoe(20.0f);
    w.player().ability = {};
    game::PlayerInput press = moving({});
    press.skill = press.heldSkill = IRON_STANCE;
    w.run(TICK, press, TICK, [&] { w.holdFoe(); });
    press.skill = -1;
    w.run(0.8f, press, TICK, [&] { w.holdFoe(); });
    w.run(0.3f, {}, TICK, [&] { w.holdFoe(); });
    const auto shoot = [&] {
        game::Projectile shot;
        shot.owner = w.enemy, shot.from = game::Faction::Hostile;
        const Vec2 from = ground2(w.player().anim.pos) + AHEAD * 8.0f;
        shot.pos = {from.x, w.player().anim.pos.y + 1.2f, from.y};
        shot.dir = AHEAD * -1.0f, shot.speed = 24, shot.left = 30;
        w.sim->launch(shot);
        const float health = w.player().hp + w.player().fx.shield;
        w.run(0.6f, {}, TICK, [&] { w.holdFoe(); });
        return health - w.player().hp - w.player().fx.shield;
    };
    CHECK_NEAR(shoot(), 0, 1e-3);
    w.bringFoe(1.5f);
    w.run(0.8f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(length(ground2(w.foe().anim.pos) - ground2(w.player().anim.pos)) > 3.2f);
    w.bringFoe(20.0f);
    w.run(4.0f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(shoot() > 0);
}

TEST("Ronin: das Himmelsiegel springt hoch, schlaegt elfmal aus der Luft und landet wieder") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    w.bringFoe(9.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, w.enemy));
    int blows = 0;
    float highest = 0, lowestBlow = 100;
    w.run(castTime(SKY_SEAL) + 0.6f, {}, TICK, [&] {
        w.holdFoe();
        const float height = w.player().anim.pos.y - w.hf.height(w.player().anim.pos.x, w.player().anim.pos.z);
        highest = std::max(highest, height);
        for (const game::CombatEvent& e : w.sim->events())
            if (e.type == game::CombatEvent::AbilityMark && w.player().ability.active() && game::skillOf(w.player(), SKY_SEAL).markers[e.step].cue == game::AbilityCue::Strike) ++blows, lowestBlow = std::min(lowestBlow, height);
    });
    CHECK_EQ(blows, 11);
    CHECK(highest > 2.5f);
    CHECK(lowestBlow > 2.0f);
    CHECK(healthLost(w) > 40);
    CHECK(!w.player().anim.airborne);
}

TEST("Bollwerk: Glockenschlag verkuerzt mit jedem Treffer nur die anderen Abklingzeiten") {
    constexpr int PISTON = 0, BASTION = 1, HOLY = 2;
    std::array<std::array<float, 2>, 2> left{};
    for (const int rank : {2, 3}) {
        AbilityWorld w(ClassId::Bollwerk);
        game::EvolutionProgress progress;
        progress.builds[game::abilityLibrary().find(AbilityId::PistonStrike)->id] = game::AbilityBuild{}.with(HOLY, rank);
        w.sim->adoptEvolution(progress);
        w.bringFoe(2.0f);
        CHECK(w.sim->useSkill(w.player(), PISTON, 0));
        w.player().cooldown[size_t(BASTION)] = 20;
        w.run(castTime(PISTON));
        left[size_t(rank - 2)] = {w.player().cooldown[size_t(BASTION)], w.player().cooldown[size_t(PISTON)]};
    }
    CHECK(left[0][0] - left[1][0] >= 0.55f);
    CHECK_NEAR(left[0][1], left[1][1], 0.35f);
}

TEST("Ronin: der Wolkenpfad schneidet jeden auf dem Weg genau einmal und gleitet hindurch") {
    for (const float distance : {2.0f, 4.5f, 7.0f}) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        w.bringFoe(distance);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
        int hits = 0;
        w.run(castTime(CLOUD_PATH) + 0.5f, {}, TICK, [&] {
            w.holdFoe();
            hits += w.count(game::CombatEvent::Hit);
        });
        CHECK_EQ(hits, 1);
        CHECK(healthLost(w) > 20);
        CHECK(length(w.moved()) > 7.5f);
    }
    AbilityWorld aside(ClassId::Ronin);
    aside.bringFoe(4.5f, 5.0f);
    aside.player().ability = {};
    CHECK(aside.sim->useSkill(aside.player(), CLOUD_PATH, 0));
    aside.run(castTime(CLOUD_PATH), {}, TICK, [&] { aside.holdFoe(); });
    CHECK_NEAR(healthLost(aside), 0, 1e-3);
}

TEST("Ronin: Susanoo gibt Schild und Tempo und laedt das Ausweichen schneller, dann vergeht es") {
    const game::ArmorRule armor = game::abilityDef(AbilityId::SteamMoon).armor;
    std::array<float, 2> ran{}, energy{};
    for (const bool armored : {false, true}) {
        AbilityWorld w(ClassId::Ronin);
        game::PlayerInput run = moving({0, 1});
        if (armored) CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
        w.run(castTime(STEAM_MOON) + 0.1f, run);
        if (armored) CHECK_NEAR(w.player().fx.shield, armor.shield, 1e-3);
        w.player().energy = 0, w.player().energyDelay = game::ENERGY_REGEN_DELAY;
        const Vec3 from = w.player().anim.pos;
        w.run(1.5f, run);
        ran[armored] = length(w.player().anim.pos - from), energy[armored] = w.player().energy;
        if (!armored) continue;
        w.run(armor.seconds, run);
        CHECK_NEAR(w.player().fx.shield, 0, 1e-3);
        CHECK_NEAR(w.player().fx.hasteFactor(), 1, 1e-3);
        CHECK_NEAR(w.player().fx.dodgeFactor(), 1, 1e-3);
    }
    CHECK(ran[1] > ran[0] * (1 + 0.8f * armor.haste));
    CHECK(energy[1] > energy[0] * 2);
}

TEST("Ronin: Susanoo laesst sich im Laufen beschwoeren") {
    AbilityWorld w(ClassId::Ronin);
    CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
    w.run(0.5f, moving({0, 1}));
    CHECK(length(w.moved()) > 1.0f);
    CHECK(w.player().fx.armorTime > 0);
}

TEST("Ronin: ohne Netz stoesst keine Faehigkeit zurueck, erst der Dampfpfad schiebt") {
    for (const SkillDef& skill : game::classDef(ClassId::Ronin).skills) {
        const SkillDef& plain = game::abilityDef(skill.id);
        CHECK_EQ(plain.knockback, 0.0f);
        for (int k = 0; k < plain.triggerCount; ++k) CHECK_EQ(plain.triggers[size_t(k)].knockback, 0.0f);
        const SkillDef& steamed = game::abilityDef(skill.id, game::AbilityBuild{}.with(FLOW, 2));
        float push = steamed.knockback;
        for (int k = 0; k < steamed.triggerCount; ++k) push = std::max(push, steamed.triggers[size_t(k)].knockback);
        if (skill.id != AbilityId::SkySeal) CHECK(push > 0);
    }
    AbilityWorld w(ClassId::Ronin);
    learn(w, IRON_STANCE, FLOW, 1);
    w.bringFoe(1.6f);
    w.foe().anim.yaw = 0;
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    w.run(0.15f);
    CHECK(w.sim->externalAttack(w.enemy));
    w.run(1.0f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(length(ground2(w.foe().anim.pos) - ground2(w.player().anim.pos)) > 4.0f);
}

TEST("Ronin: das Kesselrad trifft rundum, und sein Umkreis waechst mit der Ladung") {
    const auto behind = [](float distance, float hold, int rank) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, GREAT_ARC, FLOW, rank);
        w.bringFoe(-distance);
        w.player().ability = {};
        game::PlayerInput press;
        press.aim = AHEAD;
        press.skill = press.heldSkill = GREAT_ARC;
        w.run(TICK, press, TICK, [&] { w.holdFoe(); });
        press.skill = -1;
        w.run(hold, press, TICK, [&] { w.holdFoe(); });
        w.run(2.0f, {}, TICK, [&] { w.holdFoe(); });
        return healthLost(w);
    };
    CHECK(game::abilityDef(AbilityId::GreatArc, game::AbilityBuild{}.with(FLOW, 1)).halfAngle < 0.5f * game::FULL_CIRCLE_CONE);
    CHECK(behind(1.0f, 0, 2) > 0);
    CHECK_NEAR(behind(5.5f, 0, 2), 0, 1e-3);
    CHECK(behind(5.5f, 2.0f, 2) > 0);
}

TEST("Ronin: wer mit Dampfmal stirbt, explodiert und stoesst andere weg, auch wenn ein anderer ihn toetet") {
    for (const bool marked : {true, false}) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, GREAT_ARC, FLOW, marked ? 3 : 2);
        w.bringFoe(2.5f);
        game::Actor second = w.foe();
        second.id = 70001;
        second.anim.pos.x += 6.0f;
        w.sim->actors().push_back(second);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
        const auto calm = [&] {
            w.holdFoe();
            game::Actor& other = *w.sim->find(70001);
            other.attackCooldown = 100, other.fx.stunTime = 0.1f;
        };
        w.run(castTime(GREAT_ARC), {}, TICK, calm);
        CHECK_EQ(w.foe().fx.markTime > 0, marked);
        game::Actor& other = *w.sim->find(70001);
        const Vec3 beside = w.foe().anim.pos + Vec3{2.0f, 0, 0};
        other.anim.pos = {beside.x, w.hf.height(beside.x, beside.z), beside.z};
        other.hp = other.maxHp;
        other.fx.markTime = 0;
        w.foe().hp = 1, w.foe().fx.bleed = 50, w.foe().fx.bleedTime = 2, w.foe().fx.bleedTick = 0.05f, w.foe().fx.bleedBy = 0;
        w.run(1.0f, {}, TICK, calm);
        CHECK(!w.foe().alive());
        CHECK_EQ(w.sim->find(70001)->hp < other.maxHp, marked);
        const float apart = length(ground2(w.sim->find(70001)->anim.pos) - ground2(beside));
        CHECK_EQ(apart > 2.0f, marked);
    }
}

TEST("Ronin: Susanoo stoesst beim Ausweichen Dampf aus und pulsiert von selbst") {
    const auto bursts = [](int rank, bool dodge) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, STEAM_MOON, FLOW, rank);
        w.bringFoe(2.0f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
        w.run(castTime(STEAM_MOON), {}, TICK, [&] { w.holdFoe(); });
        w.foe().hp = w.foe().maxHp;
        game::PlayerInput in = moving(RIGHT);
        in.dodge = dodge;
        w.run(TICK, in, TICK, [&] { w.holdFoe(); });
        w.run(0.4f, {}, TICK, [&] { w.holdFoe(); });
        const bool pushed = healthLost(w) > 0;
        int beats = 0;
        w.run(6.0f, {}, TICK, [&] { beats += w.count(game::CombatEvent::Evolved); });
        return std::pair{pushed, beats};
    };
    CHECK(!bursts(1, false).first);
    CHECK(bursts(1, true).first);
    CHECK_EQ(bursts(1, false).second, 0);
    CHECK(bursts(2, false).second >= 2);
}

TEST("Ronin: in der Ruestung zeichnet der erste Hieb, der naechste zuendet das Dampfmal") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    learn(w, STEAM_MOON, FLOW, 3);
    w.bringFoe(9.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
    w.run(castTime(STEAM_MOON), {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.foe().fx.markTime, 0.0f);
    const Vec2 stood = ground2(w.foe().anim.pos);
    game::PlayerInput attack;
    attack.attack = true, attack.aim = AHEAD, attack.target = w.enemy;
    bool marked = false, detonated = false;
    w.run(2.5f, attack, TICK, [&] {
        w.holdFoe();
        if (marked && w.foe().fx.markTime <= 0) detonated = true;
        marked = marked || w.foe().fx.markTime > 0;
    });
    CHECK(marked && detonated);
    CHECK(length(ground2(w.foe().anim.pos) - stood) > 2.0f);
}

TEST("Ronin: der gelenkte Wolkenpfad folgt der Eingabe und reicht weiter") {
    const auto dashed = [](int rank) {
        AbilityWorld w(ClassId::Ronin);
        learn(w, CLOUD_PATH, FLOW, rank);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
        w.run(0.2f, moving(AHEAD));
        w.run(0.35f, moving(RIGHT));
        return w.moved();
    };
    const Vec2 plain = dashed(0), steered = dashed(1);
    CHECK(std::abs(dot(plain, RIGHT)) < 1.0f);
    CHECK(dot(steered, RIGHT) > 3.0f);
    const float reach = game::abilityDef(AbilityId::CloudPath, game::AbilityBuild{}.with(FLOW, 1)).motion.distance;
    CHECK(reach >= 12.0f && reach < 13.0f);
}

TEST("Ronin: der Dampfschnitt stoesst zurueck und hinterlaesst ein Dampfmal") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, CLOUD_PATH, FLOW, 2);
    w.bringFoe(4.0f);
    w.player().ability = {};
    const Vec2 stood = ground2(w.foe().anim.pos);
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(castTime(CLOUD_PATH), {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.foe().fx.markTime > 0);
    CHECK(length(ground2(w.foe().anim.pos) - stood) > 1.5f);
}

TEST("Ronin: drei Aufladungen lassen sich nacheinander nutzen und kommen einzeln zurueck") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, CLOUD_PATH, FLOW, 3);
    const auto dash = [&] {
        const bool went = w.sim->useSkill(w.player(), CLOUD_PATH, 0);
        w.run(castTime(CLOUD_PATH));
        return went;
    };
    CHECK_EQ(game::skillCharges(w.player(), CLOUD_PATH), 3);
    CHECK(dash() && dash() && dash());
    CHECK_EQ(game::skillCharges(w.player(), CLOUD_PATH), 0);
    CHECK(!dash());
    const float refill = game::skillOf(w.player(), CLOUD_PATH).cooldown;
    CHECK(refill > 4.0f && refill <= 5.0f);
    int before = 0, steps = 0;
    w.run(3 * refill, {}, TICK, [&] {
        const int now = game::skillCharges(w.player(), CLOUD_PATH);
        CHECK(now - before <= 1);
        steps += now > before, before = now;
    });
    CHECK_EQ(steps, 3);
    CHECK_EQ(before, 3);
    AbilityWorld plain(ClassId::Ronin);
    CHECK_EQ(game::skillCharges(plain.player(), CLOUD_PATH), 1);
}

TEST("Ronin: Dampf beschleunigt das Himmelsiegel ohne Hiebe zu verlieren") {
    const auto cuts = [](const SkillDef& def) { return std::count_if(def.markers.begin(), def.markers.begin() + def.markerCount, [](const game::AbilityMarker& m) { return m.cue == game::AbilityCue::Strike; }); };
    const SkillDef &plain = game::abilityDef(AbilityId::SkySeal), &fast = game::abilityDef(AbilityId::SkySeal, game::AbilityBuild{}.with(FLOW, 1));
    CHECK(fast.tempo >= 1.4f);
    CHECK_NEAR(fast.length, plain.length / fast.tempo, 0.02f);
    CHECK_NEAR(fast.motion.end, plain.motion.end / fast.tempo, 0.02f);
    CHECK_EQ(cuts(fast), cuts(plain));
}

TEST("Ronin: Ueberdruck gibt je zwei getroffene Gegner einen Hieb mehr, hoechstens sechs") {
    const auto cuts = [](int foes, int rank) {
        AbilityWorld w(ClassId::Ronin);
        learn(w, SKY_SEAL, FLOW, rank);
        w.bringFoe(3.0f);
        std::vector<int> ids{w.enemy};
        for (int k = 1; k < foes; ++k) {
            const int id = w.sim->addExternal("Ziel", ground2(w.start) + AHEAD * 3.0f + RIGHT * (0.25f * float(k % 5) - 0.5f), 100000.0f, 1);
            w.sim->find(id)->faction = game::Faction::Hostile;
            ids.push_back(id);
        }
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
        int swings = 0;
        for (float t = 0; t < 6.0f && w.player().ability.active(); t += TICK) {
            swings = std::max(swings, w.player().ability.swings);
            for (const int id : ids) w.sim->find(id)->hp = w.sim->find(id)->maxHp;
            w.run(TICK);
        }
        CHECK(!w.player().ability.active());
        CHECK(!w.player().anim.airborne);
        return swings;
    };
    const int plain = cuts(4, 1);
    CHECK_EQ(plain, 11);
    CHECK_EQ(cuts(1, 2), plain);
    CHECK_EQ(cuts(3, 2), plain + 1);
    CHECK_EQ(cuts(4, 2), plain + 2);
    CHECK_EQ(cuts(16, 2), plain + 6);
}

TEST("Ronin: das geteilte Himmelsiegel zieht erst heran und schlaegt beim zweiten Druck zu") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, SKY_SEAL, FLOW, 3);
    w.bringFoe(9.0f);
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
    CHECK(!w.player().ability.active());
    CHECK(w.player().cooldown[SKY_SEAL] <= 0);
    CHECK(!w.sim->useSkill(w.player(), SKY_SEAL, 0));
    w.run(1.2f);
    CHECK_EQ(w.sim->zones().size(), size_t(1));
    const Vec2 centre = ground2(w.sim->zones().front().pos);
    CHECK(length(ground2(w.foe().anim.pos) - centre) < 1.6f);
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
    CHECK(w.player().ability.active());
    CHECK(w.player().cooldown[SKY_SEAL] > 0);

    AbilityWorld idle(ClassId::Ronin);
    learn(idle, SKY_SEAL, FLOW, 3);
    CHECK(idle.sim->useSkill(idle.player(), SKY_SEAL, 0));
    idle.run(4.2f);
    CHECK(idle.player().cooldown[SKY_SEAL] > 0);
    CHECK(!idle.sim->useSkill(idle.player(), SKY_SEAL, 0));
}

TEST("Ronin: der Hitzepfad laesst Boden und Gegner brennen, auch nachdem sie das Feuer verlassen haben") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    learn(w, STEAM_MOON, EMBER, 2);
    w.bringFoe(2.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
    w.run(3.0f, {}, TICK, [&] { w.holdFoe(); });
    const float burnt = healthLost(w);
    CHECK(burnt > 10);
    CHECK(w.foe().fx.bleedTime > 0);
    CHECK(game::abilityDef(w.foe().fx.bleedFrom).burns);
    const Vec2 away = ground2(w.player().anim.pos) + AHEAD * 14.0f;
    w.foe().anim.pos = {away.x, w.hf.height(away.x, away.y), away.y};
    w.run(1.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(healthLost(w) > burnt + 2);
}

namespace {
float powerOf(AbilityWorld& w) { return game::classDef(w.player().cls).damage * w.player().boosts.factor(game::HeroStat::Attack); }

void setFire(AbilityWorld& w, game::Actor& body, float seconds) {
    body.fx.bleedTime = seconds, body.fx.bleed = 4, body.fx.bleedTick = 1, body.fx.bleedBy = w.player().id, body.fx.bleedFrom = AbilityId::GreatArc;
}

int bystander(AbilityWorld& w, Vec2 at) {
    const int id = w.sim->addExternal("Ziel", at, 100000.0f, 1);
    w.sim->find(id)->faction = game::Faction::Hostile;
    return id;
}
}  // namespace

TEST("Ronin: jeder Hitzetreffer schuert das Feuer, aber nicht ueber zwoelf je Sekunde") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    learn(w, SKY_SEAL, EMBER, 1);
    w.bringFoe(3.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
    float first = 0, hottest = 0;
    w.run(castTime(SKY_SEAL), {}, TICK, [&] {
        w.holdFoe();
        if (first == 0) first = w.foe().fx.bleed;
        hottest = std::max(hottest, w.foe().fx.bleed);
    });
    const float power = powerOf(w);
    CHECK(first > 0);
    CHECK(hottest > 2 * first);
    CHECK(hottest <= 12.01f * power);
}

TEST("Ronin: ein Ueberhitzter wird immer roeter, platzt dann und setzt seinen Nachbarn in Brand") {
    AbilityWorld w(ClassId::Ronin);
    w.sim->setCriticalHits(false);
    learn(w, GREAT_ARC, EMBER, 3);
    w.bringFoe(3.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
    w.run(1.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.foe().fx.heatTime > 0);
    const int other = bystander(w, ground2(w.foe().anim.pos) + RIGHT * 2.0f);
    w.sim->find(other)->fx = {};
    float glow = w.foe().fx.glow(), most = 0, before = w.foe().hp;
    bool rising = true;
    while (w.foe().fx.heatTime > 0) {
        rising = rising && w.foe().fx.glow() >= glow - 1e-4f;
        glow = w.foe().fx.glow(), most = std::max(most, glow), before = w.foe().hp;
        w.run(TICK, {}, TICK, [&] { w.holdFoe(); });
    }
    w.run(2 * TICK);
    CHECK(rising);
    CHECK(most > 0.9f);
    CHECK(before - w.foe().hp >= 39 * powerOf(w));
    CHECK(w.sim->find(other)->hp <= w.sim->find(other)->maxHp - 19 * powerOf(w));
    CHECK(w.sim->find(other)->fx.bleedTime > 0);
    CHECK_EQ(w.foe().fx.blastBy, 0);
}

TEST("Ronin: stirbt ein Ueberhitzter vorher, platzt er sofort") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, GREAT_ARC, EMBER, 3);
    w.bringFoe(3.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
    w.run(1.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.foe().fx.heatTime > 0);
    const int other = bystander(w, ground2(w.foe().anim.pos) + RIGHT * 2.0f);
    w.sim->find(other)->fx = {};
    w.foe().hp = 0.1f;
    setFire(w, w.foe(), 3);
    w.foe().fx.bleedTick = TICK;
    w.run(0.3f);
    CHECK(!w.foe().alive());
    CHECK(w.sim->find(other)->hp < w.sim->find(other)->maxHp);
}

TEST("Ronin: der Zuendschnitt frisst das Feuer, trifft sofort haerter und verkuerzt die Abklingzeit") {
    const auto cut = [](bool burning) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, CLOUD_PATH, EMBER, 2);
        w.bringFoe(4.0f);
        if (burning) setFire(w, w.foe(), 4);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
        w.run(0.5f, {}, TICK, [&] { w.holdFoe(); });
        return std::pair{healthLost(w), w.player().cooldown[CLOUD_PATH]};
    };
    const auto [plain, wait] = cut(false);
    const auto [fed, shorter] = cut(true);
    CHECK(fed > plain + 20);
    CHECK_NEAR(wait - shorter, 1.0f, 0.05f);
}

TEST("Ronin: die Feuerschneise legt Lava entlang der Flugbahn") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, GREAT_ARC, EMBER, 2);
    CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
    w.run(1.5f);
    int patches = 0;
    float farthest = 0;
    for (const game::AbilityZone& z : w.sim->zones()) {
        CHECK(z.kind == game::ZoneKind::Fire);
        ++patches, farthest = std::max(farthest, dot(ground2(z.pos) - ground2(w.start), AHEAD));
    }
    CHECK(patches >= 4);
    CHECK(farthest > 9.0f);
}

TEST("Ronin: Letztes Urteil reisst den Boden auf und explodiert erst danach, jeder Brennende macht es staerker") {
    const auto judged = [](int burning, float& early) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, SKY_SEAL, EMBER, 3);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
        const auto rift = [&] { return std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Rift; }); };
        for (int k = 0; k < 400 && rift() == w.sim->zones().end(); ++k) w.run(TICK);
        CHECK(rift() != w.sim->zones().end());
        CHECK(!w.player().anim.airborne);
        const Vec2 centre = ground2(rift()->pos);
        std::vector<int> ids;
        for (int k = 0; k < 10; ++k) ids.push_back(bystander(w, centre + AHEAD * (9.5f + 0.1f * float(k)) + RIGHT * (0.6f * float(k) - 2.7f)));
        w.run(1.3f);
        CHECK(w.sim->find(ids[0])->fx.glow() > 0.7f);
        early = w.sim->find(ids[9])->maxHp - w.sim->find(ids[9])->hp;
        for (int k = 0; k < burning; ++k) setFire(w, *w.sim->find(ids[size_t(k)]), 4);
        w.run(0.3f);
        return (w.sim->find(ids[9])->maxHp - w.sim->find(ids[9])->hp) / powerOf(w);
    };
    float early = 1;
    const float plain = judged(0, early);
    CHECK_NEAR(early, 0, 1e-3);
    CHECK(plain >= 120 && plain < 140);
    CHECK_NEAR(judged(4, early), plain + 60, 1);
    CHECK_NEAR(judged(9, early), plain + 120, 1);
}

TEST("Ronin: im Schmelzofen waechst die Hitze um den Helden") {
    const SkillDef& def = game::abilityDef(AbilityId::IronStance, game::AbilityBuild{}.with(EMBER, 2));
    CHECK(def.charge.active());
    const auto heat = std::find_if(def.zones.begin(), def.zones.begin() + def.zoneCount, [](const game::ZoneDef& z) { return z.growth > 0; });
    CHECK(heat != def.zones.begin() + def.zoneCount);
    CHECK_NEAR(heat->reachAt(0), 3, 1e-4);
    CHECK_NEAR(heat->reachAt(heat->life), 6, 1e-4);
}

TEST("Ronin: die Eisbarriere haelt Gegner und ihre Geschosse auf, eigene Hiebe gehen hindurch") {
    const auto walled = [](AbilityWorld& w) {
        w.sim->setCriticalHits(false);
        learn(w, GREAT_ARC, OATH, 3);
        w.bringFoe(20.0f, 20.0f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
        w.run(castTime(GREAT_ARC), {}, TICK, [&] { w.holdFoe(); });
        const auto wall = std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Wall; });
        CHECK(wall != w.sim->zones().end());
        return ground2(wall->pos);
    };
    AbilityWorld body(ClassId::Ronin);
    const Vec2 wall = walled(body);
    float nearest = 100;
    for (int k = 0; k < 60; ++k) {
        const Vec2 at = k == 0 ? wall - AHEAD * 1.5f : ground2(body.foe().anim.pos) + AHEAD * 0.06f;
        body.foe().anim.pos = {at.x, body.hf.height(at.x, at.y), at.y};
        body.run(TICK, {}, TICK, [&] { body.holdFoe(); });
        nearest = std::min(nearest, dot(wall - ground2(body.foe().anim.pos), AHEAD));
    }
    CHECK(nearest > 0.4f);

    for (const bool hostile : {true, false}) {
        AbilityWorld w(ClassId::Ronin);
        const Vec2 ice = walled(w);
        const Vec2 from = ice - AHEAD * 3.0f;
        game::Projectile shot;
        shot.owner = hostile ? w.enemy : w.player().id;
        shot.from = hostile ? game::Faction::Hostile : w.player().faction;
        shot.pos = {from.x, w.hf.height(from.x, from.y) + 1.2f, from.y};
        shot.dir = AHEAD, shot.speed = 12;
        w.sim->launch(shot);
        w.run(0.4f, {}, TICK, [&] { w.holdFoe(); });
        CHECK_EQ(w.sim->projectiles().empty(), hostile);
    }
}

TEST("Ronin: das Ruhesiegel schuetzt jeden nur einmal") {
    AbilityWorld w(ClassId::Ronin);
    learn(w, CLOUD_PATH, OATH, 2);
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(castTime(CLOUD_PATH));
    CHECK(!w.sim->zones().empty());
    float most = 0;
    w.run(1.2f, {}, TICK, [&] {
        w.player().anim.pos = w.start;
        most = std::max(most, w.player().fx.shield);
    });
    CHECK(most > 0 && most < 20);
}

namespace {
/** Someone of the party who only stands there. */
int comrade(AbilityWorld& w, Vec2 at) {
    const int id = w.sim->addExternal("Gefaehrte", at, 100, 1);
    w.sim->find(id)->slot = 1;
    return id;
}

void setFrozen(AbilityWorld& w, game::Actor& body, float seconds) {
    body.fx.frozenTime = seconds, body.fx.frozenBy = w.player().id;
}

void coldWorld(AbilityWorld& w, int slot, int rank, float foeAhead) {
    w.sim->setCriticalHits(false);
    learn(w, slot, OATH, rank);
    w.bringFoe(foeAhead);
    w.player().ability = {};
}

bool foeFreezes(AbilityWorld& w, int slot, float seconds) {
    CHECK(w.sim->useSkill(w.player(), slot, 0));
    bool frozen = false;
    w.run(seconds, {}, TICK, [&] { w.foe().attackCooldown = 100, frozen = frozen || w.foe().fx.frozenTime > 0; });
    return frozen;
}
}  // namespace

TEST("Kaelte: drei Frost frieren ein, danach ist der Koerper eine Weile dagegen gefeit") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, GREAT_ARC, 1, 3.0f);
    w.foe().fx.frost = 2, w.foe().fx.frostTime = 5;
    CHECK(foeFreezes(w, GREAT_ARC, castTime(GREAT_ARC)));
    CHECK(game::heldInIce(w.foe()));
    const Vec3 stood = w.foe().anim.pos;
    w.run(1.0f);
    CHECK(length(ground2(w.foe().anim.pos) - ground2(stood)) < 0.05f);
    w.run(2.0f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK_EQ(w.foe().fx.frozenTime, 0.0f);
    CHECK(w.foe().fx.thawTime > 0);
    w.foe().fx.frost = 0;
    w.player().cooldown = {};
    w.player().anim.pos = w.start, w.player().anim.yaw = PI;
    w.bringFoe(3.0f);
    CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
    w.run(0.9f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.foe().fx.frost, 0);
}

TEST("Kaelte: eine Faehigkeit zersplittert das Eis, trifft Nachbarn und schildet Verbuendete, ein Grundangriff nicht") {
    const auto struck = [](bool ability) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        w.bringFoe(2.5f);
        w.player().ability = {};
        const int other = bystander(w, ground2(w.foe().anim.pos) - AHEAD * 0.2f + RIGHT * 3.3f);
        const int mate = comrade(w, ground2(w.start) - AHEAD * 2.0f);
        setFrozen(w, w.foe(), 5);
        float shield = 0;
        if (ability) CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
        game::PlayerInput in;
        in.attack = !ability, in.aim = AHEAD;
        w.run(1.1f, in, TICK, [&] { shield = std::max(shield, w.sim->find(mate)->fx.shield); });
        CHECK(healthLost(w) > 0);
        CHECK_EQ(w.foe().fx.frozenTime > 0, !ability);
        CHECK_EQ(shield > 0, ability);
        CHECK_EQ(w.sim->find(other)->fx.frost > 0, ability);
        return healthLost(w);
    };
    CHECK(struck(true) > 30);
    struck(false);
}

TEST("Kaelte: Bosse bleiben unter dem Eis beweglich, es bricht aber auch an ihnen") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, SKY_SEAL, 1, 3.0f);
    w.foe().kind = game::EnemyKind::Boss;
    CHECK(foeFreezes(w, SKY_SEAL, 0.5f));
    CHECK(!game::heldInIce(w.foe()));
    CHECK_EQ(w.foe().fx.stunTime, 0.0f);
    CHECK(w.foe().fx.slow > 0.2f);
}

TEST("Kaelte: die Reifklinge heilt Verbuendete, voll aufgeladen ein Vielfaches") {
    const auto healed = [](bool hold) {
        AbilityWorld w(ClassId::Ronin);
        coldWorld(w, GREAT_ARC, 1, 3.0f);
        const int mate = comrade(w, ground2(w.start) - AHEAD * 3.0f);
        w.sim->find(mate)->hp = 10, w.sim->find(mate)->regenDelay = 100;
        CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
        game::PlayerInput in;
        in.aim = AHEAD, in.heldSkill = hold ? GREAT_ARC : -1;
        w.run(1.9f, in, TICK, [&] { w.holdFoe(); });
        w.run(1.6f, {}, TICK, [&] { w.holdFoe(); });
        return w.sim->find(mate)->hp - 10;
    };
    const float quick = healed(false), full = healed(true);
    CHECK(quick > 3);
    CHECK(full > 2.5f * quick);
}

TEST("Kaelte: der geteilte Geist steigt auf jeden Verbuendeten, wer sie schlaegt, bekommt Frost") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, STEAM_MOON, 3, 1.6f);
    const int mate = comrade(w, ground2(w.foe().anim.pos) + AHEAD * 1.6f), far = comrade(w, ground2(w.start) - AHEAD * 30.0f);
    CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
    w.run(castTime(STEAM_MOON), {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->find(mate)->fx.armorTime > 0);
    CHECK(w.sim->find(mate)->fx.shield > 0);
    CHECK_EQ(w.sim->find(far)->fx.armorTime, 0.0f);
    std::vector<EffectShape> shapes;
    w.foe().fx = {};
    w.foe().anim.yaw = PI;
    CHECK(w.sim->externalAttack(w.enemy));
    w.run(0.8f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(w.foe().fx.frost > 0);
}

TEST("Kaelte: die schuetzende Ruhe pariert fuer jeden Nahen einmal") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, IRON_STANCE, 2, 20.0f);
    const int near = comrade(w, ground2(w.start) + RIGHT * 3.0f), far = comrade(w, ground2(w.start) - RIGHT * 12.0f);
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    w.run(0.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->find(near)->fx.parryTime > 0);
    CHECK_EQ(w.sim->find(far)->fx.parryTime, 0.0f);
    const Vec2 beside = ground2(w.sim->find(near)->anim.pos) + AHEAD * 1.6f;
    w.foe().fx = {};
    w.foe().anim.pos = {beside.x, w.hf.height(beside.x, beside.y), beside.y}, w.foe().anim.yaw = 0;
    CHECK(w.sim->externalAttack(w.enemy));
    w.run(0.6f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK_EQ(w.sim->find(near)->hp, w.sim->find(near)->maxHp);
    CHECK(w.foe().fx.frozenTime > 0);
}

namespace {
const game::AbilityZone* stillnessOf(const AbilityWorld& w) {
    const auto found = std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Stillness; });
    return found == w.sim->zones().end() ? nullptr : &*found;
}

/** The hero parries a blow of the foe; returns once the world stands still. */
void parryIntoStillness(AbilityWorld& w) {
    coldWorld(w, IRON_STANCE, 3, 1.6f);
    CHECK(w.sim->useSkill(w.player(), IRON_STANCE, 0));
    w.run(0.15f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    w.bringFoe(1.6f);
    w.foe().fx = {}, w.foe().anim.yaw = 0;
    w.foe().hp = w.foe().maxHp = 5000;
    CHECK(w.sim->externalAttack(w.enemy));
    for (int k = 0; k < 90 && !stillnessOf(w); ++k) w.run(TICK, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    w.run(0.1f);
    CHECK(stillnessOf(w) != nullptr);
}

/** Runs until just after everything has broken out. */
void untilItBreaks(AbilityWorld& w) {
    for (int k = 0; k < 240 && stillnessOf(w) && !stillnessOf(w)->blasted; ++k) w.run(TICK);
}
}  // namespace

TEST("Kaelte: im Nullpunkt erstarren Gegner und Geschosse, der Schaden bricht erst am Ende aus") {
    AbilityWorld w(ClassId::Ronin);
    parryIntoStillness(w);
    if (!stillnessOf(w)) return;
    CHECK(game::heldInIce(w.foe()));
    const Vec2 centre = ground2(stillnessOf(w)->pos), from = centre + RIGHT * 6.0f;
    game::Projectile shot;
    shot.owner = w.enemy, shot.from = game::Faction::Hostile;
    shot.pos = {from.x, w.hf.height(from.x, from.y) + 1.2f, from.y};
    shot.dir = RIGHT * -1.0f, shot.speed = 12, shot.damage = 20;
    w.sim->launch(shot);
    const float health = w.foe().hp, own = w.player().hp;
    const Vec3 stood = w.foe().anim.pos;
    w.run(0.2f);
    game::Projectile blow;
    blow.owner = w.player().id, blow.from = w.player().faction;
    blow.pos = stood + Vec3{0, 1.0f, 0} - Vec3{AHEAD.x, 0, AHEAD.y} * 1.0f;
    blow.dir = AHEAD, blow.speed = 12, blow.damage = 70, blow.left = 5;
    w.sim->launch(blow);
    w.run(0.4f);
    CHECK_EQ(w.foe().hp, health);
    CHECK_EQ(w.sim->projectiles().size(), size_t(1));
    if (!w.sim->projectiles().empty()) CHECK(length(ground2(w.sim->projectiles()[0].pos) - from) < 0.01f);
    CHECK(length(ground2(w.foe().anim.pos) - ground2(stood)) < 0.05f);
    untilItBreaks(w);
    const float base = game::zoneDef(game::abilityDef(stillnessOf(w)->ability, stillnessOf(w)->build), stillnessOf(w)->part).damage;
    CHECK(health - w.foe().hp > 70 + 0.5f * base);
    CHECK(w.sim->projectiles().empty());
    CHECK_EQ(w.player().hp, own);
    CHECK_EQ(w.foe().fx.stillTime, 0.0f);
}

TEST("Kaelte: der Nullpunkt endet nach seiner Zeit und laesst Ferne in Ruhe") {
    AbilityWorld w(ClassId::Ronin);
    parryIntoStillness(w);
    if (!stillnessOf(w)) return;
    const Vec2 far = ground2(w.start) + AHEAD * 25.0f;
    w.foe().fx = {};
    w.foe().anim.pos = {far.x, w.hf.height(far.x, far.y), far.y};
    w.run(0.3f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(!game::heldInIce(w.foe()));
    const float health = w.foe().hp;
    untilItBreaks(w);
    w.run(1.0f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK_EQ(w.foe().hp, health);
    CHECK(stillnessOf(w) == nullptr);
    CHECK_EQ(w.player().fx.sheatheTime, 0.0f);
}

TEST("Kaelte: ein Boss watet durch den Nullpunkt, sein Schaden sammelt sich trotzdem") {
    AbilityWorld w(ClassId::Ronin);
    parryIntoStillness(w);
    if (!stillnessOf(w)) return;
    w.foe().fx = {};
    w.foe().kind = game::EnemyKind::Boss;
    w.run(0.2f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(!game::heldInIce(w.foe()));
    CHECK(w.foe().fx.slow > 0.5f);
    CHECK(w.foe().fx.stillTime > 0);
}

TEST("Kaelte: der Eisklon verspottet, zerspringt nach seiner Zeit und verschwindet") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, CLOUD_PATH, 1, 3.0f);
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(castTime(CLOUD_PATH), {}, TICK, [&] { w.foe().attackCooldown = 100; });
    const game::Actor* clone = w.sim->decoyOf(w.player(), CLOUD_PATH);
    CHECK(clone != nullptr);
    if (!clone) return;
    CHECK(length(ground2(clone->anim.pos) - ground2(w.start)) < 0.5f);
    CHECK_EQ(clone->look, w.player().look);
    w.run(0.6f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(w.foe().fx.tauntTime > 0);
    CHECK_EQ(w.foe().fx.tauntBy, w.sim->decoyOf(w.player(), CLOUD_PATH)->id);
    CHECK(!w.sim->canSwap(w.player(), CLOUD_PATH));
    const float before = healthLost(w);
    w.run(5.0f, {}, TICK, [&] {
        const Vec2 at = ground2(w.start) + AHEAD * 2.0f;
        w.foe().anim.pos = {at.x, w.hf.height(at.x, at.y), at.y};
        w.foe().attackCooldown = 100;
    });
    CHECK(w.sim->decoyOf(w.player(), CLOUD_PATH) == nullptr);
    CHECK(healthLost(w) > before + 15);
}

TEST("Kaelte: der Platztausch geht genau einmal, der Klon friert dann am neuen Ort ein") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, CLOUD_PATH, 3, 25.0f);
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(game::skillOf(w.player(), CLOUD_PATH).length + 0.5f, {}, TICK, [&] { w.holdFoe(); });
    const Vec2 there = ground2(w.player().anim.pos);
    CHECK(length(there - ground2(w.start)) > 4);
    CHECK(w.sim->canSwap(w.player(), CLOUD_PATH));
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(TICK);
    CHECK(length(ground2(w.player().anim.pos) - ground2(w.start)) < 0.6f);
    CHECK(length(ground2(w.sim->decoyOf(w.player(), CLOUD_PATH)->anim.pos) - there) < 0.6f);
    CHECK(!w.sim->canSwap(w.player(), CLOUD_PATH));
    CHECK(!w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    bool frozen = false;
    w.run(5.0f, {}, TICK, [&] {
        const Vec2 at = there + AHEAD * 2.0f;
        w.foe().anim.pos = {at.x, w.hf.height(at.x, at.y), at.y};
        w.foe().attackCooldown = 100;
        frozen = frozen || w.foe().fx.frozenTime > 0;
    });
    CHECK(frozen);
}

TEST("Kaelte: der Wolkenpfad des Eises reicht weit, laesst sich lenken und trifft gewaltig") {
    const auto dashed = [](int rank) {
        AbilityWorld w(ClassId::Ronin);
        w.sim->setCriticalHits(false);
        learn(w, CLOUD_PATH, OATH, rank);
        w.bringFoe(3.0f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
        const float length = game::skillOf(w.player(), CLOUD_PATH).length;
        w.run(0.4f, moving(AHEAD), TICK, [&] { w.holdFoe(); });
        w.run(length - 0.4f, moving(RIGHT), TICK, [&] { w.holdFoe(); });
        return std::pair{w.moved(), healthLost(w)};
    };
    const auto [plainWay, plainHarm] = dashed(0);
    const auto [way, harm] = dashed(3);
    CHECK(dot(way, RIGHT) > 6.0f);
    CHECK(length(way) > 1.4f * length(plainWay));
    CHECK(harm > 4 * plainHarm);
}

TEST("Kaelte: drei Frost brechen am Boss sofort und weit haerter als an gewoehnlichen Gegnern") {
    const auto harm = [](bool boss, int frost) {
        AbilityWorld w(ClassId::Ronin);
        coldWorld(w, GREAT_ARC, 1, 3.0f);
        if (boss) w.foe().kind = game::EnemyKind::Boss;
        w.foe().fx.frost = frost, w.foe().fx.frostTime = 5;
        CHECK(w.sim->useSkill(w.player(), GREAT_ARC, 0));
        w.run(castTime(GREAT_ARC), {}, TICK, [&] { w.holdFoe(); });
        CHECK_EQ(w.foe().fx.frozenTime > 0, !boss && frost > 0);
        return healthLost(w);
    };
    CHECK_NEAR(harm(false, 2), harm(false, 0), 1e-2);
    CHECK(harm(true, 2) > harm(true, 0) + 60);
}

TEST("Kaelte: der rettende Pfad loest Verlangsamungen und schildet") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, CLOUD_PATH, 2, 25.0f);
    const int mate = comrade(w, ground2(w.start) + AHEAD * 4.0f + RIGHT);
    w.sim->find(mate)->fx.slow = 0.5f, w.sim->find(mate)->fx.slowTime = 9;
    CHECK(w.sim->useSkill(w.player(), CLOUD_PATH, 0));
    w.run(castTime(CLOUD_PATH), {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.sim->find(mate)->fx.slowTime, 0.0f);
    CHECK(w.sim->find(mate)->fx.shield > 0);
}

TEST("Kaelte: der Absprung friert alle Nahen ein, die eigenen Hiebe brechen das Eis nicht") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, SKY_SEAL, 1, 3.0f);
    const int behind = bystander(w, ground2(w.start) - AHEAD * 4.0f), far = bystander(w, ground2(w.start) - AHEAD * 14.0f);
    CHECK(foeFreezes(w, SKY_SEAL, 0.4f));
    CHECK(w.sim->find(behind)->fx.frozenTime > 0);
    CHECK_EQ(w.sim->find(far)->fx.frozenTime, 0.0f);
    w.run(1.4f);
    CHECK(healthLost(w) > 0);
    CHECK(w.foe().fx.frozenTime > 0);
}

TEST("Kaelte: die Eisklone in der Luft greifen von selbst an, jeder einen anderen Gegner") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, SKY_SEAL, 3, 5.0f);
    const int left = bystander(w, ground2(w.start) - RIGHT * 6.0f), back = bystander(w, ground2(w.start) - AHEAD * 7.0f);
    CHECK(w.sim->useSkill(w.player(), SKY_SEAL, 0));
    w.run(castTime(SKY_SEAL), {}, TICK, [&] { w.holdFoe(); });
    CHECK(std::any_of(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Clones && z.pos.y > 0; }));
    CHECK(!w.player().ability.active());
    const float foe = w.foe().hp, one = w.sim->find(left)->hp, two = w.sim->find(back)->hp;
    w.run(1.5f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.foe().hp < foe);
    CHECK(w.sim->find(left)->hp < one);
    CHECK(w.sim->find(back)->hp < two);
    w.run(4.0f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(std::none_of(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Clones; }));
}

TEST("Kaelte: auf eigenem Eis laufen Verbuendete schneller") {
    AbilityWorld w(ClassId::Ronin);
    coldWorld(w, STEAM_MOON, 2, 25.0f);
    const int mate = comrade(w, ground2(w.start) + RIGHT * 2.0f);
    CHECK(w.sim->useSkill(w.player(), STEAM_MOON, 0));
    w.run(castTime(STEAM_MOON) + 0.6f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->find(mate)->fx.glideTime > 0);
    CHECK(w.sim->find(mate)->fx.hasteFactor() > 1.1f);
}

TEST("Wucht: Finsternistanz endet als Ultimate, Sichelschlag und Bebenhammer als Finisher, alles andere bleibt schnell") {
    using game::ImpactWeight;
    for (int id = 1; id < int(game::AbilityId::Count); ++id) {
        const game::AbilityMarker* blow = game::weightiestBlow(game::abilityDef(game::AbilityId(id)));
        const std::string key = game::abilityDef(game::AbilityId(id)).key;
        const ImpactWeight expected = key == "eclipse_dance" ? ImpactWeight::Ultimate : key == "ronin_great_arc" || key == "seismic_hammer" ? ImpactWeight::Finisher : ImpactWeight::Quick;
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

namespace {
constexpr int PULSE = 0, MINE = 1, BUCKSHOT = 2, HOOK = 3, STRIKE = 4;

/** A gunner with an invested ability among still targets. */
struct GunnerRange : AbilityWorld {
    static constexpr float HEALTH = 5000;
    int slot;
    Vec2 aim = AHEAD;
    GunnerRange(int used, int current, int powder, int machines) : AbilityWorld(ClassId::Schuetze), slot(used) {
        game::EvolutionProgress progress;
        progress.builds[game::abilityLibrary().find(game::classDef(ClassId::Schuetze).skills[size_t(slot)].id)->id] = game::AbilityBuild{}.with(0, current).with(1, powder).with(2, machines);
        sim->adoptEvolution(progress);
        sim->setCriticalHits(false);
    }
    int add(float ahead, float aside) {
        const int id = 90001 + int(sim->actors().size());
        game::Actor other = foe();
        other.id = id;
        other.hp = HEALTH, other.fx = {};
        const Vec2 at = ground2(player().anim.pos) + AHEAD * ahead + RIGHT * aside;
        other.anim.pos = {at.x, hf.height(at.x, at.y), at.y};
        sim->actors().push_back(other);
        return id;
    }
    void hold() {
        for (game::Actor& a : sim->actors())
            if (a.faction == game::Faction::Hostile) a.attackCooldown = 100, a.fx.stunTime = std::max(a.fx.stunTime, 0.03f);
    }
    void wait(float seconds, const std::function<void()>& each = {}) {
        game::PlayerInput in;
        in.aim = aim;
        run(seconds, in, TICK, [&] {
            hold();
            if (each) each();
        });
    }
    void cast(int target, float seconds, const std::function<void()>& each = {}) {
        if (const game::Actor* o = sim->find(target)) aim = normalize(ground2(o->anim.pos - player().anim.pos));
        player().anim.yaw = std::atan2(aim.x, aim.y);
        CHECK(sim->useSkill(player(), slot, target));
        wait(seconds, each);
    }
    void castFull(float seconds, const std::function<void()>& each = {}) {
        game::PlayerInput in = moving({});
        in.skill = slot, in.heldSkill = slot;
        sim->update(TICK, in);
        in.skill = -1;
        const auto step = [&] {
            hold();
            if (each) each();
        };
        run(1.4f, in, TICK, step);
        in.heldSkill = -1;
        run(seconds, in, TICK, step);
    }
    float lost(int id) { return HEALTH - sim->find(id)->hp; }
    Vec2 at(int id) { return ground2(sim->find(id)->anim.pos); }
    float gap(int a, int b) { return length(at(a) - at(b)); }
    int zones(game::ZoneKind kind) {
        return int(std::count_if(sim->zones().begin(), sim->zones().end(), [&](const game::AbilityZone& z) { return z.kind == kind; }));
    }
};
}  // namespace

TEST("Schuetze: vom getroffenen Gegner springen Blitze auf die Nachbarn") {
    const auto chained = [](int current) {
        GunnerRange w(PULSE, current, 0, 0);
        w.bringFoe(9.0f);
        const int near = w.add(9.0f, 4.0f), next = w.add(9.0f, 8.5f), far = w.add(9.0f, -14.0f);
        w.cast(w.enemy, 1.2f);
        return std::array{w.lost(near), w.lost(next), w.lost(far)};
    };
    const auto plain = chained(0), struck = chained(1);
    CHECK(plain[0] <= 0 && plain[1] <= 0);
    CHECK(struck[0] > 4.0f && struck[1] > 4.0f && struck[2] <= 0);
}

TEST("Schuetze: ab Rang 2 der Elektrizitaet fliegt der Puls durch Gegner hindurch") {
    const auto behind = [](int current) {
        GunnerRange w(PULSE, current, 0, 0);
        w.bringFoe(17.0f);
        const int other = w.add(25.0f, 0.0f);
        const Vec2 stand = ground2(w.player().anim.pos), far = stand + normalize(w.at(w.enemy) - stand) * 25.0f;
        w.sim->find(other)->anim.pos = {far.x, w.hf.height(far.x, far.y), far.y};
        w.cast(w.enemy, 1.4f);
        return w.lost(other);
    };
    CHECK(behind(1) <= 0);
    CHECK(behind(2) > 15.0f);
}

TEST("Schuetze: Rang 3 der Elektrizitaet zieht verkettete Gegner zueinander, Bosse bleiben stehen") {
    const auto gaps = [](int current, bool boss) {
        GunnerRange w(PULSE, current, 0, 0);
        w.bringFoe(10.0f, -3.0f);
        const int other = w.add(10.0f, 3.0f);
        if (boss) w.sim->find(other)->kind = game::EnemyKind::Boss;
        const Vec2 stood = w.at(other);
        w.cast(w.enemy, 1.2f);
        return std::pair{w.gap(w.enemy, other), length(w.at(other) - stood)};
    };
    CHECK(gaps(2, false).first > 5.0f);
    CHECK(gaps(3, false).first < 2.5f);
    CHECK(gaps(3, true).second < 0.5f);
}

TEST("Schuetze: der Puls explodiert, rammt und prallt weiter") {
    const auto beside = [](int powder) {
        GunnerRange w(PULSE, 0, powder, 0);
        w.bringFoe(8.0f);
        const int other = w.add(8.0f, 2.2f);
        w.cast(w.enemy, 0.9f);
        return w.lost(other);
    };
    CHECK(beside(0) <= 0 && beside(1) > 5.0f);
    const auto behind = [](int powder) {
        GunnerRange w(PULSE, 0, powder, 0);
        w.bringFoe(6.0f);
        const int other = w.add(9.4f, 0.0f);
        w.cast(w.enemy, 1.2f);
        return w.lost(other);
    };
    CHECK(behind(2) > behind(1) + 6.0f);
    const auto far = [](int powder) {
        GunnerRange w(PULSE, 0, powder, 0);
        w.bringFoe(8.0f);
        const int other = w.add(8.0f, 7.0f);
        w.castFull(1.5f);
        return w.lost(other);
    };
    CHECK(far(2) <= 0 && far(3) > 5.0f);
}

TEST("Schuetze: zwei Drohnen sind immer da und schiessen im Kampf selbst Aetherpulse") {
    GunnerRange w(PULSE, 0, 0, 1);
    w.bringFoe(40.0f);
    w.wait(8.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Wingman), 2);
    CHECK(w.lost(w.enemy) <= 0);
    w.bringFoe(8.0f);
    w.foe().target = w.player().id;
    w.wait(4.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Wingman), 2);
    CHECK(w.lost(w.enemy) > 30.0f && w.lost(w.enemy) < 80.0f);
    GunnerRange bare(PULSE, 0, 0, 0);
    bare.wait(2.0f);
    CHECK_EQ(bare.zones(game::ZoneKind::Wingman), 0);
}

TEST("Schuetze: die Pulse der Drohnen tragen die Effekte der anderen Wege, auch auf Dauer") {
    const auto beside = [](int electricity) {
        GunnerRange w(PULSE, electricity, 0, 1);
        w.bringFoe(8.0f);
        const int neighbour = w.add(8.0f, 3.0f);
        w.foe().target = w.player().id;
        w.sim->find(neighbour)->anim.pos.y = w.foe().anim.pos.y;
        w.wait(20.0f);
        return w.lost(neighbour);
    };
    CHECK(beside(1) > beside(0) + 60.0f);
}

TEST("Schuetze: auf Rang 2 sucht sich der Puls seinen Weg durch mehrere Gegner") {
    const auto struck = [](int machines) {
        GunnerRange w(PULSE, 0, 0, machines);
        w.bringFoe(6.0f);
        const std::array<int, 3> others{w.add(9.0f, 5.0f), w.add(14.0f, 1.0f), w.add(10.0f, -6.0f)};
        w.castFull(2.5f);
        return int(std::count_if(others.begin(), others.end(), [&](int id) { return w.lost(id) > 40.0f; }));
    };
    CHECK_EQ(struck(0), 0);
    CHECK_EQ(struck(2), 3);
}

TEST("Schuetze: weiter gehalten entlaedt sich die volle Ladung mit den Drohnen als Strahl") {
    GunnerRange w(PULSE, 0, 0, 3);
    w.bringFoe(8.0f);
    const int behind = w.add(12.0f, 0.0f), aside = w.add(8.0f, 6.0f);
    w.wait(1.0f);
    game::PlayerInput in = moving({});
    in.aim = w.aim, in.skill = in.heldSkill = PULSE, in.target = w.enemy;
    w.sim->update(TICK, in);
    in.skill = -1;
    float burned = 0, atFull = -1;
    w.run(7.0f, in, TICK, [&] {
        w.hold();
        burned = std::max(burned, w.player().ability.beaming);
        if (w.player().ability.beaming > 0 && atFull < 0) atFull = w.lost(behind);
        if (w.player().ability.active() && !w.player().ability.released) CHECK(w.lost(aside) <= 0 || w.player().ability.beaming <= 0 || w.lost(aside) < w.lost(behind) + 60.0f);
    });
    CHECK(burned > 2.7f && burned < 3.3f);
    CHECK(w.lost(behind) > atFull + 90.0f);
    CHECK(!w.player().ability.active());
    GunnerRange early(PULSE, 0, 0, 3);
    early.bringFoe(8.0f);
    float none = 0;
    early.castFull(0.5f, [&] { none = std::max(none, early.player().ability.beaming); });
    CHECK(none < 0.2f);
}

TEST("Schuetze: die Schockmine laehmt und ihre Blitze springen auf Nachbarn") {
    GunnerRange w(MINE, 1, 0, 0);
    w.bringFoe(20.0f);
    w.cast(0, 1.2f);
    const Vec3 mine = w.sim->zones()[0].pos;
    const Vec3 right{RIGHT.x, 0, RIGHT.y};
    const int beside = w.add(20.0f, 0.0f), far = w.add(20.0f, 0.0f);
    w.foe().anim.pos = mine;
    w.sim->find(beside)->anim.pos = mine + right * 5.5f;
    w.sim->find(far)->anim.pos = mine + right * 20.0f;
    float struck = 0, shocked = 0;
    w.wait(0.4f, [&] { struck = std::max(struck, w.foe().fx.stunTime), shocked = std::max(shocked, w.sim->find(beside)->fx.stunTime); });
    CHECK(struck > 0.9f);
    CHECK(shocked > 0.4f);
    CHECK(w.lost(beside) > 5.0f);
    CHECK_EQ(w.lost(far), 0.0f);
    CHECK_EQ(w.player().fx.surgeTime, 0.0f);
}

TEST("Schuetze: Minen leiten den Blitz weiter, ohne hochzugehen") {
    float lost[2] = {};
    for (const int rank : {1, 2}) {
        GunnerRange w(MINE, rank, 0, 0);
        w.bringFoe(30.0f);
        w.cast(0, 0.9f);
        const Vec3 right{RIGHT.x, 0, RIGHT.y};
        w.player().anim.pos = w.start + right * 9.0f;
        w.cast(0, 1.2f);
        CHECK_EQ(w.zones(game::ZoneKind::Mine), 2);
        const Vec3 first = w.sim->zones()[0].pos, second = w.sim->zones()[1].pos;
        const int behind = w.add(30.0f, 0.0f);
        w.sim->find(behind)->anim.pos = second + right * 5.5f;
        w.foe().anim.pos = first;
        w.wait(0.3f);
        CHECK(w.lost(w.enemy) > 20.0f);
        CHECK_EQ(w.zones(game::ZoneKind::Mine), 1);
        lost[rank - 1] = w.lost(behind);
    }
    CHECK_EQ(lost[0], 0.0f);
    CHECK(lost[1] > 10.0f);
}

TEST("Schuetze: Hochspannung laedt den Helden auf und macht ihn schneller") {
    GunnerRange w(MINE, 3, 0, 0);
    w.bringFoe(20.0f);
    w.cast(0, 1.2f);
    const float chance = game::critChanceOf(w.player()), harder = game::critDamageOf(w.player());
    w.foe().anim.pos = w.sim->zones()[0].pos;
    w.wait(0.3f);
    CHECK(w.player().fx.surgeTime > 5.0f);
    const SkillDef& charged = game::skillOf(w.player(), MINE);
    CHECK(charged.surgeCrit >= 0.2f && charged.surgeCritDamage >= 0.4f);
    CHECK_NEAR(game::critChanceOf(w.player()), chance + charged.surgeCrit, 1e-4f);
    CHECK_NEAR(game::critDamageOf(w.player()), harder + charged.surgeCritDamage, 1e-4f);
    const auto castSeconds = [&] {
        w.player().cooldown.fill(0);
        CHECK(w.sim->useSkill(w.player(), 0, 0));
        int ticks = 0;
        for (; w.player().ability.active() && ticks < 300; ++ticks) w.wait(TICK);
        return float(ticks) * TICK;
    };
    const float quick = castSeconds();
    w.player().fx.surgeTime = 0;
    CHECK_EQ(game::critChanceOf(w.player()), chance);
    CHECK_NEAR(castSeconds() / quick, 1.25f, 0.12f);
}

TEST("Schuetze: die Mine wirft hoch, zerspringt und steigert sich") {
    GunnerRange w(MINE, 0, 3, 0);
    w.bringFoe(20.0f);
    w.cast(0, 1.3f);
    w.foe().anim.pos = w.sim->zones()[0].pos;
    float height = 0;
    std::vector<float> strengths;
    int most = 0;
    w.wait(2.5f, [&] {
        height = std::max(height, w.foe().fx.tossHeight);
        most = std::max(most, w.zones(game::ZoneKind::Mine));
        if (w.zones(game::ZoneKind::Mine) >= 2 && strengths.size() == 1) w.foe().anim.pos = w.sim->zones()[0].pos;
        for (const game::CombatEvent& e : w.sim->events())
            if (e.type == game::CombatEvent::Blast) strengths.push_back(e.damage);
    });
    CHECK(height > 1.0f);
    CHECK(most >= 3);
    CHECK(strengths.size() >= 3);
    CHECK_EQ(w.player().fx.dominoes > 0 || w.player().fx.dominoTime <= 0, true);
}

TEST("Schuetze: die Krabbeldrohne legt Minen, erst auf Rang 2 laufen sie selbst") {
    const auto laid = [](int machines) {
        GunnerRange w(MINE, 0, 0, machines);
        w.bringFoe(11.0f);
        std::set<int> small;
        float walked = 0, ownWalked = 0, farthest = 0;
        w.cast(0, 14.0f, [&] {
            for (const game::AbilityZone& z : w.sim->zones()) {
                if (z.kind == game::ZoneKind::Mine && z.part > 0) small.insert(z.serial), walked = std::max(walked, z.walked);
                if (z.kind == game::ZoneKind::Mine && z.part == 0) ownWalked = std::max(ownWalked, z.walked);
                if (z.kind == game::ZoneKind::Layer) farthest = std::max(farthest, length(ground2(z.pos) - ground2(w.player().anim.pos)));
            }
        });
        CHECK(small.size() >= 4 && small.size() <= 7);
        CHECK(farthest > 3.0f && farthest < 12.0f);
        const float lost = w.lost(w.enemy);
        w.wait(16.0f);
        CHECK_EQ(w.zones(game::ZoneKind::Layer), 0);
        return std::tuple{walked, ownWalked, lost};
    };
    const auto [still, resting, spared] = laid(1);
    const auto [walks, runs, hurt] = laid(2);
    CHECK(still <= 0 && resting <= 0);
    CHECK(walks > 1.5f && runs > 1.5f);
    CHECK(hurt > spared + 20.0f);
}

TEST("Schuetze: auf Rang 3 schiesst die Mine, bevor sie hochgeht") {
    GunnerRange w(MINE, 0, 0, 3);
    w.bringFoe(11.0f);
    w.cast(0, 0.9f);
    bool blown = false;
    float beforeBlast = 0;
    w.wait(8.0f, [&] {
        blown |= w.count(game::CombatEvent::Blast) > 0;
        if (!blown) beforeBlast = w.lost(w.enemy);
    });
    CHECK(blown && beforeBlast > 5.0f);
}

TEST("Schuetze: der Schockschrot betaeubt alle Getroffenen und laesst Strom springen") {
    GunnerRange w(BUCKSHOT, 1, 0, 0);
    w.bringFoe(7.0f);
    const int aside = w.add(5.0f, 5.0f);
    float stunned = 0, shocked = 0;
    w.cast(w.enemy, 0.9f, [&] { stunned = std::max(stunned, w.foe().fx.stunTime), shocked = std::max(shocked, w.sim->find(aside)->fx.stunTime); });
    CHECK(stunned > 0.6f);
    CHECK(shocked > 0.3f);
    CHECK(w.lost(aside) > 4.0f);
}

TEST("Schuetze: Halten buendelt den Schrot, trifft haerter und streut weniger") {
    const auto shot = [](bool held, int machines) {
        GunnerRange w(BUCKSHOT, 2, 0, machines);
        w.bringFoe(2.2f);
        float cone = 0;
        const auto look = [&] {
            for (const game::CombatEvent& e : w.sim->events())
                if (e.type == game::CombatEvent::AbilityMark && e.charge > 0) cone = e.charge;
        };
        if (held) w.castFull(1.4f, look);
        else w.cast(w.enemy, 1.4f, look);
        CHECK(held ? cone > 0.99f : cone < 0.1f);
        return w.lost(w.enemy);
    };
    const float quick = shot(false, 0), full = shot(true, 0);
    CHECK_NEAR(full / quick, 2.0f, 0.25f);
    CHECK(shot(true, 2) > shot(false, 2) * 1.6f);
    const game::AbilityBuild build = game::AbilityBuild{}.with(0, 2);
    const game::SkillDef& loose = game::abilityDef(AbilityId::ScatterShot, build);
    CHECK_NEAR(game::chargedSkill(loose, 1).halfAngle, 0.3f * loose.halfAngle, 1e-4f);
    CHECK(!game::abilityDef(AbilityId::ScatterShot).charge.active());
}

TEST("Schuetze: beim Laden zeigen zwei Blitze, wie eng der Schrot wird") {
    const auto width = [](float charge) {
        std::vector<mm::EffectShape> shapes;
        game::EffectAnchor anchor;
        anchor.pos = {40, 12, -30};
        game::appendChargeEffect(game::abilityDef(AbilityId::ScatterShot, game::AbilityBuild{}.with(0, 2)), charge, 3.0f, anchor, shapes);
        std::vector<Vec3> ways;
        for (const mm::EffectShape& s : shapes)
            if (s.kind == mm::EffectKind::Bolt && s.size >= 0.3f && s.height > 5.0f && length(s.pos - anchor.pos) < 3.0f) ways.push_back(s.up);
        CHECK_EQ(ways.size(), size_t(2));
        return ways.size() == 2 ? length(ways[0] - ways[1]) : 0.0f;
    };
    CHECK(width(0) > 0.6f);
    CHECK(width(1) < 0.45f * width(0));
}

TEST("Schuetze: die Doppelspule haelt zwei Ladungen mit kurzer Pause und laedt laenger nach") {
    GunnerRange w(BUCKSHOT, 3, 0, 0);
    w.bringFoe(7.0f);
    const game::SkillDef& doubled = game::skillOf(w.player(), BUCKSHOT);
    CHECK_NEAR(doubled.cooldown, game::abilityDef(AbilityId::ScatterShot).cooldown + 3.0f, 0.2f);
    CHECK_EQ(game::skillCharges(w.player(), BUCKSHOT), 2);
    w.cast(w.enemy, 0.0f);
    CHECK_EQ(game::skillCharges(w.player(), BUCKSHOT), 1);
    while (w.player().ability.active()) w.wait(TICK);
    CHECK(!game::skillReady(w.player(), BUCKSHOT));
    w.wait(0.3f);
    CHECK(!game::skillReady(w.player(), BUCKSHOT));
    w.wait(0.3f);
    CHECK(game::skillReady(w.player(), BUCKSHOT));
    w.cast(w.enemy, 1.5f);
    CHECK(!game::skillReady(w.player(), BUCKSHOT));
    CHECK_EQ(game::skillCharges(w.player(), BUCKSHOT), 0);
    w.wait(8.5f);
    CHECK_EQ(game::skillCharges(w.player(), BUCKSHOT), 1);
    GunnerRange both(BUCKSHOT, 3, 2, 0);
    CHECK_EQ(game::skillCharges(both.player(), BUCKSHOT), 2);
}

TEST("Schuetze: genug Schrot sprengt den Gegner sofort, Streifschuesse nicht") {
    const auto beside = [](int powder, float metres) {
        GunnerRange w(BUCKSHOT, 0, powder, 0);
        w.bringFoe(metres);
        const int near = w.add(metres + 1.2f, 2.0f);
        w.sim->find(near)->kind = game::EnemyKind::Boss;
        GunnerRange bare(BUCKSHOT, 0, 0, 0);
        bare.bringFoe(metres);
        const int same = bare.add(metres + 1.2f, 2.0f);
        w.cast(w.enemy, 0.4f), bare.cast(bare.enemy, 0.4f);
        return w.lost(near) - bare.lost(same);
    };
    CHECK_NEAR(beside(0, 2.5f), 0.0f, 0.5f);
    CHECK(beside(1, 2.5f) > 15.0f);
    const auto blasts = [](float metres) {
        GunnerRange w(BUCKSHOT, 0, 1, 0);
        w.bringFoe(metres);
        w.cast(w.enemy, 0.4f);
        CHECK(w.lost(w.enemy) > 1.0f);
        return int(w.player().triggered[BUCKSHOT][0]);
    };
    CHECK_EQ(blasts(2.5f), 1);
    CHECK_EQ(blasts(7.5f), 0);
}

TEST("Schuetze: Minidrohnen bremsen keinen Weggeschleuderten") {
    const auto flown = [](int technology) {
        GunnerRange w(BUCKSHOT, 0, 3, technology);
        w.bringFoe(2.5f);
        float fastest = 0;
        w.cast(w.enemy, 0.3f, [&] { fastest = std::max(fastest, w.foe().dashSpeed); });
        return std::pair{fastest, w.foe().dashSpeed};
    };
    const auto [alone, aloneAfter] = flown(0);
    const auto [hunted, huntedAfter] = flown(2);
    CHECK(alone > 15.0f);
    CHECK_NEAR(hunted, alone, 0.5f);
    CHECK_NEAR(huntedAfter, aloneAfter, 0.5f);
}

TEST("Schuetze: der Schuss nach unten hebt ab, sprengt unter sich und zuendet den Boden an") {
    const auto jump = [](int powder, bool down) {
        GunnerRange w(BUCKSHOT, 0, powder, 0);
        w.bringFoe(2.0f);
        const float ground = w.player().anim.pos.y;
        float top = 0;
        int fires = 0;
        game::PlayerInput in;
        in.aim = w.aim, in.skill = BUCKSHOT, in.aimsDown = down;
        w.sim->update(TICK, in);
        in.skill = -1;
        w.run(1.2f, in, TICK, [&] { w.hold(), top = std::max(top, w.player().anim.pos.y - ground), fires = std::max(fires, w.zones(game::ZoneKind::Fire)); });
        return std::tuple{top, fires, w.lost(w.enemy)};
    };
    const auto [low, none, shot] = jump(2, false);
    CHECK(low < 1.0f && none == 0 && shot > 40.0f);
    const auto [plain, cold, hit] = jump(1, true);
    CHECK(plain < 1.0f && cold == 0);
    const auto [high, fire, blown] = jump(2, true);
    CHECK(high > 3.5f && high < 8.0f);
    CHECK_EQ(fire, 1);
    CHECK(blown > 35.0f);
}

TEST("Schuetze: auf Rang 3 explodieren Weggeschleuderte beim Aufprall") {
    const auto bowled = [](int powder) {
        GunnerRange w(BUCKSHOT, 0, powder, 0);
        w.bringFoe(2.2f);
        const int behind = w.add(5.4f, 0.0f), witness = w.add(5.4f, 2.8f);
        w.sim->find(behind)->kind = w.sim->find(witness)->kind = game::EnemyKind::Boss;
        const Vec2 before = w.at(w.enemy);
        int crashes = 0;
        w.cast(w.enemy, 1.0f, [&] { crashes += w.count(game::CombatEvent::Crash); });
        return std::tuple{crashes, length(w.at(w.enemy) - before), w.lost(behind)};
    };
    const auto [none, stood, grazed] = bowled(2);
    const auto [crashes, flown, struck] = bowled(3);
    CHECK(none == 0 && stood < 1.0f);
    CHECK(crashes >= 1 && flown > 1.0f);
    CHECK(struck > grazed + 35.0f);
}

TEST("Schuetze: ein Koerper faengt den Schrot ab, Durchschlag trifft auch den dahinter voll") {
    const auto behind = [](int machines) {
        GunnerRange w(BUCKSHOT, 0, 0, machines);
        w.bringFoe(3.0f);
        const int second = w.add(4.6f, 0.0f), aside = w.add(4.6f, 1.6f);
        w.cast(w.enemy, 0.4f);
        return std::tuple{w.lost(w.enemy), w.lost(second), w.lost(aside)};
    };
    const auto [front, covered, free] = behind(0);
    const auto [same, pierced, open] = behind(1);
    CHECK_NEAR(front, same, 0.5f);
    CHECK_NEAR(free, open, 0.5f);
    CHECK(covered > 1.0f && covered < 0.4f * free);
    CHECK(pierced > 0.9f * open);
}

TEST("Schuetze: Minidrohnen jagen durch mehrere Gegner, auch hinter dem Schuetzen, und erloeschen") {
    GunnerRange w(BUCKSHOT, 0, 0, 2);
    w.bringFoe(5.0f);
    const int back = w.add(-9.0f, 1.0f), side = w.add(2.0f, 9.0f);
    size_t most = 0, struck = 0;
    w.cast(w.enemy, 4.5f, [&] {
        size_t drones = 0;
        for (const game::Projectile& p : w.sim->projectiles()) drones += p.drone, struck = std::max(struck, p.hits.size());
        most = std::max(most, drones);
    });
    CHECK_EQ(int(most), 8);
    CHECK(struck >= 2);
    CHECK(w.lost(back) > 5.0f);
    CHECK(w.lost(side) > 5.0f);
    CHECK(w.sim->projectiles().empty());
}

TEST("Schuetze: auf Rang 3 deckt ein Drohnenschirm die Donnerbuechse") {
    GunnerRange w(BUCKSHOT, 0, 0, 3);
    w.bringFoe(14.0f);
    w.cast(w.enemy, 0.6f);
    CHECK_EQ(w.zones(game::ZoneKind::Screen), 1);
}

TEST("Schuetze: die Beobachterdrohne ruft von selbst kleine Luftschlaege mit den Effekten der Bomben") {
    const auto called = [](int electricity, int powder) {
        GunnerRange w(STRIKE, electricity, powder, 1);
        w.bringFoe(14.0f);
        const int far = w.add(-12.0f, 0.0f);
        int strikes = 0, duds = 0;
        std::set<int> seen, left;
        w.cast(w.enemy, 17.5f, [&] {
            for (const game::AbilityZone& z : w.sim->zones())
                if (z.kind == game::ZoneKind::Airstrike && z.part > 0 && seen.insert(z.serial).second) ++strikes;
            for (const game::AbilityZone& z : w.sim->zones())
                if (z.kind == game::ZoneKind::Dud && left.insert(z.serial).second) ++duds;
        });
        CHECK_EQ(w.zones(game::ZoneKind::Spotter), 0);
        return std::tuple{strikes, duds, w.lost(w.enemy) + w.lost(far)};
    };
    const auto [strikes, none, plain] = called(0, 0);
    CHECK(strikes >= 5 && strikes <= 8);
    CHECK_EQ(none, 0);
    const auto [again, duds, blown] = called(1, 2);
    CHECK(again >= 2 && duds == 5 * (again + 1));
    CHECK(blown * (strikes + 1) > plain * (again + 1));
    const SkillDef& sk = game::abilityDef(AbilityId::AirStrike, game::AbilityBuild{}.with(1, 3).with(2, 1));
    const auto small = std::find_if(sk.zones.begin(), sk.zones.end(), [](const game::ZoneDef& z) { return z.kind == game::ZoneKind::Airstrike; });
    CHECK(small != sk.zones.end() && small->crash > 0 && small->knockback > 0 && small->last > 0 && small->solo > 0);
    CHECK(small->solo * small->damage < sk.zone.solo * sk.zone.damage);
}

namespace {
/** Throws the hook at an enemy 14 m ahead, waits until the rope is taut and clears the way. */
struct RopeRange : GunnerRange {
    Vec2 winch, far;
    RopeRange(int current, int powder = 0) : GunnerRange(HOOK, current, powder, 0) {
        bringFoe(14.0f);
        winch = ground2(player().anim.pos);
        cast(enemy, 1.1f);
        if (zones(game::ZoneKind::Winch)) far = ground2(rope().far);
    }
    const game::AbilityZone& rope() {
        return *std::find_if(sim->zones().begin(), sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Winch; });
    }
    /** Presses the jump key once and returns how long the ride took, 0 when none began. */
    float ride() {
        game::PlayerInput in;
        in.aim = aim, in.jump = true;
        sim->update(TICK, in);
        float seconds = 0;
        for (in.jump = false; player().ride.active() && seconds < 5.0f; seconds += TICK) hold(), sim->update(TICK, in);
        return seconds;
    }
    Vec2 here() { return ground2(player().anim.pos); }
};
}  // namespace

TEST("Schuetze: die Seilwinde bleibt stehen und traegt hin und zurueck, mit eigener Pause") {
    CHECK(GunnerRange(HOOK, 0, 0, 0).zones(game::ZoneKind::Winch) == 0);
    RopeRange w(1);
    CHECK(w.zones(game::ZoneKind::Winch) == 1);
    CHECK(length(ground2(w.rope().pos) - w.winch) < 0.5f && length(w.far - w.here()) < 1.0f && length(w.far - w.winch) > 8.0f);
    const float cooldown = w.player().cooldown[HOOK];
    const float back = w.ride();
    CHECK(back > 0.4f && back < 1.5f);
    CHECK(length(w.here() - w.winch) < 1.5f && !w.player().anim.airborne);
    CHECK(w.player().ropePause > 3.0f && std::abs(w.player().cooldown[HOOK] - (cooldown - back)) < 0.2f);
    CHECK(w.player().fx.surgeTime <= 0);
    CHECK(w.ride() == 0 && w.player().anim.airborne);
    w.wait(4.1f);
    CHECK(w.ride() > 0.4f);
    CHECK(length(w.here() - w.far) < 1.0f);
    w.wait(6.0f);
    CHECK(w.zones(game::ZoneKind::Winch) == 0);
}

TEST("Schuetze: auch Verbuendete fahren am Seil, jeder mit seiner eigenen Pause") {
    RopeRange w(2);
    game::Actor mate = w.player();
    mate.id = 70001, mate.slot = 1, mate.bot = false, mate.cls = ClassId::Klinge, mate.ability = {};
    w.sim->actors().push_back(mate);
    CHECK(w.ride() > 0);
    CHECK(!w.sim->ropeInReach(w.player()));
    const game::Actor* other = w.sim->find(70001);
    CHECK(w.sim->ropeInReach(*other) != nullptr);
    game::Actor stranger = *other;
    stranger.faction = game::Faction::Hostile;
    CHECK(w.sim->ropeInReach(stranger) == nullptr);
}

TEST("Schuetze: unter Strom laedt das Seil auf, in Blitzgeschwindigkeit schockt die Ankunft") {
    RopeRange charged(2);
    CHECK(charged.player().fx.surgeTime <= 0);
    const float usual = charged.ride();
    const game::SkillEffects& fx = charged.player().fx;
    CHECK(fx.surgeTime > 5.0f && fx.surgeCrit > 0.1f && fx.surgeCritDamage > 0.3f && fx.surgeTempo > 0.2f && fx.hasteFactor() > 1.25f);
    RopeRange flash(3);
    const int waiting = flash.add(0, 0);
    flash.sim->find(waiting)->anim.pos = flash.rope().pos + Vec3{0, 0, 2.5f};
    const float before = flash.lost(waiting);
    CHECK(flash.ride() < 0.45f * usual);
    CHECK(flash.lost(waiting) > before + 15.0f && flash.sim->find(waiting)->fx.stunTime > 0.6f);
}

TEST("Schuetze: am Seil laesst ein Ausweichen los, und die Winde steht auch beim Zughaken") {
    RopeRange w(1);
    game::PlayerInput in;
    in.jump = true;
    w.sim->update(TICK, in);
    CHECK(w.player().ride.active());
    in.jump = false;
    w.run(0.3f, in);
    in.dodge = true;
    w.sim->update(TICK, in);
    CHECK(!w.player().ride.active() && w.player().ropePause > 0);
    w.wait(1.5f);
    CHECK(!w.player().anim.airborne);
    RopeRange reel(1, 1);
    CHECK(reel.zones(game::ZoneKind::Winch) == 1);
    CHECK(length(reel.far - reel.winch) > 8.0f && length(reel.here() - reel.winch) < 1.0f);
    CHECK(reel.ride() > 0.4f);
    CHECK(length(reel.here() - reel.far) < 1.0f);
}

TEST("Schuetze: der Zughaken holt den Gegner und alle auf dem Weg, ein Boss zieht den Schuetzen") {
    GunnerRange w(HOOK, 0, 2, 0);
    w.bringFoe(14.0f);
    const int between = w.add(8.0f, 0.9f);
    const Vec2 stood = ground2(w.player().anim.pos);
    w.cast(w.enemy, 1.3f);
    CHECK(length(ground2(w.player().anim.pos) - stood) < 1.0f);
    CHECK(length(w.at(w.enemy) - stood) < 5.0f);
    CHECK(length(w.at(between) - stood) < 6.0f);
    CHECK(w.lost(w.enemy) > 15.0f && w.lost(between) > 10.0f);
    GunnerRange heavy(HOOK, 0, 3, 0);
    heavy.bringFoe(14.0f);
    heavy.foe().kind = game::EnemyKind::Boss;
    const Vec2 boss = heavy.at(heavy.enemy), here = ground2(heavy.player().anim.pos);
    heavy.cast(heavy.enemy, 1.3f);
    CHECK(length(heavy.at(heavy.enemy) - boss) < 1.0f);
    CHECK(length(ground2(heavy.player().anim.pos) - here) > 8.0f);
}

TEST("Schuetze: die Harpune durchstoesst eine ganze Linie, der Rueckschlag wirft alle wieder weg") {
    const auto line = [](int powder) {
        GunnerRange w(HOOK, 0, powder, 0);
        w.bringFoe(10.0f);
        const int first = w.add(6.0f, 0.4f), last = w.add(17.0f, -0.4f), aside = w.add(12.0f, 5.0f), heavy = w.add(14.0f, 0.0f);
        w.sim->find(heavy)->kind = game::EnemyKind::Boss;
        const Vec2 boss = w.at(heavy), stood = w.at(aside), here = ground2(w.player().anim.pos);
        w.cast(w.enemy, 1.6f);
        CHECK(length(w.at(heavy) - boss) < 1.0f && length(w.at(aside) - stood) < 1.0f && w.lost(aside) <= 0);
        CHECK_EQ(w.lost(heavy) > 0, powder >= 2);
        const auto far = [&](int id) { return length(w.at(id) - here); };
        return std::array{far(w.enemy), far(first), far(last), w.lost(last), w.lost(first)};
    };
    const auto single = line(1), pierced = line(2), blown = line(3);
    CHECK(single[0] < 4.0f && single[2] > 15.0f && single[3] <= 0);
    CHECK(pierced[0] < 4.0f && pierced[1] < 4.0f && pierced[2] < 4.0f && pierced[3] > 10.0f);
    CHECK(blown[0] > pierced[0] + 2.0f && blown[2] > pierced[2] + 2.0f);
    CHECK(blown[3] > pierced[3] + 25.0f);
}

TEST("Schuetze: ein vom Puls Getroffener gluht auf, explodiert und schleudert die Nachbarn weg") {
    GunnerRange w(PULSE, 0, 2, 0);
    w.bringFoe(10.0f);
    const int near = w.add(11.0f, 2.6f);
    const Vec2 before = w.at(near);
    float glow = 0;
    w.cast(w.enemy, 0.8f, [&] { glow = std::max(glow, w.foe().fx.glow()); });
    const float early = w.lost(near);
    w.wait(1.2f);
    CHECK(glow > 0.2f);
    CHECK(w.lost(near) > early + 10.0f);
    CHECK(length(w.at(near) - before) > 1.0f);
}

TEST("Schuetze: auf Rang 3 hinterlaesst jede Mine ein Feuerfeld, vorher keine") {
    const auto burning = [](int powder) {
        GunnerRange w(MINE, 0, powder, 0);
        w.bringFoe(20.0f);
        w.cast(0, 1.3f);
        w.foe().anim.pos = w.sim->zones()[0].pos;
        int fires = 0;
        bool alight = false;
        w.wait(2.0f, [&] { fires = std::max(fires, w.zones(game::ZoneKind::Fire)), alight |= w.foe().fx.bleedTime > 0; });
        CHECK_EQ(alight, powder >= 3);
        return fires;
    };
    CHECK_EQ(burning(2), 0);
    CHECK(burning(3) >= 1);
}

TEST("Schuetze: nach oben gezielt haelt die Ankerdrohne den Haken in der Luft, das Seil traegt alle hinauf") {
    const auto rises = [](int current, int machines, float rise) {
        GunnerRange w(HOOK, current, 0, machines);
        w.bringFoe(40.0f);
        const float floor = w.player().anim.pos.y;
        w.player().aimRise = rise;
        float highest = 0;
        w.cast(0, 1.0f, [&] { highest = std::max(highest, w.player().anim.pos.y - floor); });
        return highest;
    };
    CHECK(rises(0, 0, 0.5f) < 2.0f);
    CHECK(rises(0, 1, 0.0f) < 2.0f);
    CHECK(rises(0, 1, 0.5f) > 7.0f && rises(0, 1, 3.0f) < 13.0f);
    GunnerRange w(HOOK, 1, 0, 1);
    w.bringFoe(40.0f);
    const Vec3 stood = w.player().anim.pos;
    w.player().aimRise = 0.5f;
    w.cast(0, 1.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Winch), 1);
    const game::AbilityZone& rope = *std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Winch; });
    CHECK(rope.settled && rope.hangs && rope.far.y > stood.y + 7.0f);
    const float far = rope.far.y;
    w.wait(6.5f);
    CHECK(!w.player().anim.airborne);
    w.player().anim.pos = stood;
    game::PlayerInput in;
    in.aim = w.aim, in.jump = true;
    w.sim->update(TICK, in);
    CHECK(w.player().ride.active());
    in.jump = false;
    float highest = 0;
    w.run(2.0f, in, TICK, [&] { highest = std::max(highest, w.player().anim.pos.y); });
    CHECK(highest > far - 0.5f);
    CHECK(w.player().ride.active() && w.player().ride.hung > 0);
    in.jump = true;
    w.sim->update(TICK, in);
    CHECK(!w.player().ride.active() && w.player().anim.airborne);
}

TEST("Schuetze: am Seil einer Drohne wirken Faehigkeiten, ohne sie nicht") {
    const auto shootsAloft = [](int slot) {
        GunnerRange w(HOOK, 0, 0, 1);
        w.bringFoe(26.0f);
        w.player().aimRise = 0.5f;
        w.cast(0, 1.0f);
        const Vec3 hangs = w.player().anim.pos;
        CHECK(w.player().ride.hung > 0 && hangs.y > 7.0f);
        game::PlayerInput in;
        in.aim = w.aim, in.skill = slot, in.target = w.enemy;
        w.sim->update(TICK, in);
        CHECK(w.player().ability.active() && w.player().ability.slot == slot);
        in.skill = -1;
        float strays = 0;
        w.run(1.6f, in, TICK, [&] { w.hold(), strays = std::max(strays, length(w.player().anim.pos - hangs)); });
        CHECK(strays < 1.0f && w.player().ride.hung > 0);
        w.run(4.0f, in, TICK, [&] { w.hold(); });
        CHECK(!w.player().ride.active() && !w.player().anim.airborne);
        return w.lost(w.enemy);
    };
    CHECK(shootsAloft(PULSE) > 10.0f);
    shootsAloft(MINE);
    const auto shootsRiding = [](int machines) {
        GunnerRange w(HOOK, 1, 0, machines);
        w.bringFoe(14.0f);
        w.cast(w.enemy, 1.1f);
        game::PlayerInput in;
        in.aim = w.aim, in.jump = true;
        w.sim->update(TICK, in);
        CHECK(w.player().ride.active());
        in.jump = false, in.skill = PULSE, in.target = w.enemy;
        const float before = w.lost(w.enemy);
        w.sim->update(TICK, in);
        in.skill = -1;
        const bool casts = w.player().ability.active() && w.player().ride.active();
        w.run(1.5f, in, TICK, [&] { w.hold(); });
        CHECK(!w.player().ride.active() && !w.player().anim.airborne);
        CHECK_EQ(casts, w.lost(w.enemy) > before);
        return casts;
    };
    CHECK(!shootsRiding(0));
    CHECK(shootsRiding(1));
}

TEST("Schuetze: die Hakendrohne zieht Gegner zum Seilende, mit den Effekten der anderen Wege") {
    struct Catch { float away, lost, stunned, passed, boss; };
    const auto hauls = [](int current, int powder, int machines) {
        GunnerRange w(HOOK, current, powder, machines);
        w.bringFoe(10.0f);
        w.cast(w.enemy, 0.9f);
        const Vec2 here = ground2(w.player().anim.pos);
        const float ahead = dot(here - ground2(w.player().anim.pos), AHEAD);
        w.foe().anim.pos = {here.x + AHEAD.x * 60, w.foe().anim.pos.y, here.y + AHEAD.y * 60};
        const int far = w.add(ahead + 8.0f, 0.0f), behind = w.add(ahead + 10.0f, 0.3f), boss = w.add(ahead, 9.0f);
        for (const int id : {far, behind, boss}) w.sim->find(id)->dashTime = 0, w.sim->find(id)->anim.velocity = {};
        w.sim->find(boss)->kind = game::EnemyKind::Boss;
        const Vec2 stood = w.at(boss);
        Catch c{99, 0, 0, 99, 0};
        w.wait(2.6f, [&] {
            c.away = std::min(c.away, length(w.at(far) - here)), c.passed = std::min(c.passed, length(w.at(behind) - here));
            c.stunned = std::max(c.stunned, w.sim->find(far)->fx.stunTime);
        });
        c.lost = w.lost(far), c.boss = length(w.at(boss) - stood);
        return c;
    };
    const Catch none = hauls(0, 0, 1), plain = hauls(0, 0, 2), live = hauls(2, 0, 2), harpoon = hauls(0, 2, 2), blast = hauls(0, 3, 2);
    CHECK(none.away > 7.0f && none.lost <= 0);
    CHECK(plain.away < 3.0f && plain.lost > 10.0f && plain.boss < 1.0f);
    CHECK(live.lost > plain.lost + 5.0f && live.stunned > plain.stunned + 0.1f);
    CHECK(harpoon.away < 3.5f && harpoon.passed < 3.5f);
    CHECK(blast.lost > plain.lost + 12.0f);
}

TEST("Schuetze: aus dem Drohnenkaefig kommt niemand heraus, Schwere nehmen darin mehr Schaden") {
    const auto flees = [](int current, int powder, int machines) {
        GunnerRange w(HOOK, current, powder, machines);
        w.bringFoe(10.0f);
        const int heavy = w.add(11.0f, 1.5f);
        w.sim->find(heavy)->kind = game::EnemyKind::Boss;
        w.cast(w.enemy, 1.1f);
        const auto cage = std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Cage; });
        const Vec3 middle = cage != w.sim->zones().end() ? cage->pos : w.player().anim.pos;
        const float before = w.lost(w.enemy);
        float farthest = 0, shocked = 0;
        w.wait(1.6f, [&] {
            const Vec2 out = normalize(w.at(w.enemy) - ground2(middle) + AHEAD * 0.01f);
            w.foe().anim.pos.x += out.x * 5.0f * TICK, w.foe().anim.pos.z += out.y * 5.0f * TICK;
            farthest = std::max(farthest, length(w.at(w.enemy) - ground2(middle)));
            shocked = std::max(shocked, w.foe().fx.fencePause);
        });
        return std::tuple{farthest, w.sim->find(heavy)->fx.exposeTime > 0, w.lost(w.enemy) - before, shocked > 0};
    };
    const auto [free, exposed0, lost0, shocked0] = flees(0, 0, 2);
    const auto [held, exposed1, lost1, shocked1] = flees(0, 0, 3);
    const auto [wired, exposed2, lost2, shocked2] = flees(2, 0, 3);
    CHECK(free > 7.0f && !exposed0);
    CHECK(held < 5.3f && exposed1 && !shocked1);
    CHECK(wired < 5.3f && shocked2 && lost2 > lost1 + 5.0f);
    GunnerRange w(HOOK, 0, 3, 3);
    w.bringFoe(10.0f);
    float farthest = 0;
    int crashes = 0;
    Vec2 middle{};
    w.cast(w.enemy, 2.6f, [&] {
        for (const game::AbilityZone& z : w.sim->zones())
            if (z.kind == game::ZoneKind::Cage) middle = ground2(z.pos), farthest = std::max(farthest, length(w.at(w.enemy) - middle));
        for (const game::CombatEvent& e : w.sim->events()) crashes += e.type == game::CombatEvent::Crash;
    });
    CHECK(farthest > 2.0f && farthest < 5.5f);
    CHECK(crashes >= 1);
}

TEST("Schuetze: aus der geladenen Zone springt jeder Angriff weiter, von ausserhalb nicht") {
    const auto leaps = [](bool inside) {
        GunnerRange w(STRIKE, 1, 0, 0);
        w.bringFoe(14.0f);
        w.cast(w.enemy, 4.0f);
        CHECK_EQ(w.zones(game::ZoneKind::Charged), 1);
        const int near = w.add(14.0f, 4.0f);
        if (inside) w.player().anim.pos = w.foe().anim.pos - Vec3{AHEAD.x, 0, AHEAD.y} * 5.0f;
        CHECK_EQ(w.player().fx.sparkTime > 0, false);
        game::PlayerInput in;
        in.aim = w.aim, in.attack = true, in.target = w.enemy;
        w.run(2.0f, in, TICK, [&] { w.hold(); });
        CHECK_EQ(w.player().fx.sparkTime > 0, inside);
        CHECK(w.lost(w.enemy) > 0);
        return w.lost(near);
    };
    CHECK(leaps(true) > 15.0f);
    CHECK(leaps(false) <= 0);
}

TEST("Schuetze: die Waende der geladenen Zone betaeuben wer hindurch will") {
    const auto crossing = [](int current) {
        GunnerRange w(STRIKE, current, 0, 0);
        w.bringFoe(14.0f);
        w.cast(w.enemy, 4.0f);
        const Vec3 middle = w.sim->zones().front().pos;
        const int runner = w.add(14.0f, 12.0f), calm = w.add(14.0f, 3.0f);
        w.sim->find(runner)->anim.pos = middle + Vec3{RIGHT.x, 0, RIGHT.y} * 8.2f;
        w.sim->update(TICK, {});
        const float stun = w.sim->find(runner)->fx.stunTime;
        CHECK(w.sim->find(calm)->fx.stunTime < 0.5f);
        return std::pair{stun, w.lost(runner)};
    };
    const auto [open, unhurt] = crossing(1);
    const auto [walled, hurt] = crossing(2);
    CHECK(open < 0.5f && unhurt <= 0);
    CHECK(walled > 1.0f && hurt > 8.0f);
}

TEST("Schuetze: der zweite Druck zieht Zone und Gegner zusammen, der Donner waechst mit der Restzeit") {
    const auto thunder = [](float waited) {
        GunnerRange w(STRIKE, 3, 0, 0);
        w.bringFoe(14.0f);
        w.cast(w.enemy, waited);
        const Vec2 middle = ground2(w.sim->zones().front().pos);
        const int edge = w.add(14.0f, 5.5f), outside = w.add(14.0f, 13.0f);
        CHECK(w.sim->fieldToCollapse(w.player(), STRIKE) != nullptr);
        CHECK(!game::skillReady(w.player(), STRIKE));
        CHECK(w.sim->useSkill(w.player(), STRIKE, 0));
        CHECK(w.sim->fieldToCollapse(w.player(), STRIKE) == nullptr);
        w.wait(1.3f);
        CHECK(length(w.at(edge) - middle) < 2.5f);
        CHECK(w.lost(outside) <= 0 && w.sim->find(edge)->fx.stunTime > 0.8f);
        CHECK_EQ(w.zones(game::ZoneKind::Charged), 0);
        return w.lost(edge);
    };
    const float early = thunder(3.5f), late = thunder(8.5f);
    CHECK(late > 60.0f && early > 1.4f * late);
    GunnerRange plain(STRIKE, 2, 0, 0);
    plain.bringFoe(14.0f);
    plain.cast(plain.enemy, 4.0f);
    CHECK(plain.sim->fieldToCollapse(plain.player(), STRIKE) == nullptr);
}

TEST("Schuetze: gehalten faellt eine einzige Riesenbombe, kurz gedrueckt die Reihe") {
    const auto strike = [](bool held, int powder) {
        GunnerRange w(STRIKE, 0, powder, 0);
        w.bringFoe(14.0f);
        std::vector<float> sizes;
        float hardest = 0, last = w.HEALTH;
        const auto look = [&] {
            for (const game::CombatEvent& e : w.sim->events())
                if (e.type == game::CombatEvent::Blast) sizes.push_back(e.damage);
            hardest = std::max(hardest, last - w.foe().hp), last = w.foe().hp;
        };
        if (held) w.castFull(4.0f, look);
        else w.cast(w.enemy, 4.0f, look);
        return std::pair{sizes, hardest};
    };
    const auto [row, light] = strike(false, 1);
    const auto [single, heavy] = strike(true, 1);
    CHECK_EQ(row.size(), size_t(game::abilityDef(AbilityId::AirStrike).zone.bombs()));
    CHECK_EQ(single.size(), size_t(1));
    CHECK(single[0] > 2.0f * row[0]);
    CHECK(heavy > 300.0f && heavy > 3.0f * light);
    const auto [ending, mighty] = strike(false, 3);
    CHECK(*std::max_element(ending.begin(), ending.end()) > 1.5f * *std::min_element(ending.begin(), ending.end()));
}

TEST("Schuetze: Blindgaenger bleiben liegen, bis ein Schuss sie zuendet, und zuenden einander") {
    GunnerRange w(STRIKE, 0, 2, 0);
    w.bringFoe(14.0f);
    w.cast(w.enemy, 5.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Dud), 5);
    w.wait(2.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Dud), 5);
    const Vec3 dud = std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Dud; })->pos;
    w.foe().anim.pos = dud + Vec3{RIGHT.x, 0, RIGHT.y} * 2.5f;
    const float before = w.lost(w.enemy);
    w.player().anim.pos = dud - Vec3{AHEAD.x, 0, AHEAD.y} * 7.0f;
    game::PlayerInput in;
    in.aim = AHEAD, in.attack = true;
    w.player().anim.yaw = std::atan2(AHEAD.x, AHEAD.y);
    w.run(2.5f, in, TICK, [&] { w.hold(); });
    CHECK(w.zones(game::ZoneKind::Dud) < 5);
    CHECK(w.lost(w.enemy) > before + 30.0f);
}

TEST("Schuetze: der Golem schlaegt ein, kaempft und uebernimmt die anderen Wege") {
    GunnerRange w(STRIKE, 1, 1, 3);
    w.bringFoe(14.0f);
    const int marked = w.add(14.0f, 13.0f);
    int golems = 0, fists = 0;
    w.cast(w.enemy, 14.0f, [&] {
        golems = std::max(golems, w.zones(game::ZoneKind::Golem));
        for (const game::CombatEvent& e : w.sim->events()) fists += e.type == game::CombatEvent::Blast && game::ZoneKind(e.step) == game::ZoneKind::Golem;
    });
    CHECK(w.lost(marked) > 20.0f);
    CHECK_EQ(golems, 1);
    CHECK(fists >= 5);
    const SkillDef& sk = game::abilityDef(AbilityId::AirStrike, w.player().ability.build.invested() ? w.player().ability.build : game::AbilityBuild{}.with(0, 1).with(1, 1).with(2, 3));
    const auto golem = std::find_if(sk.zones.begin(), sk.zones.end(), [](const game::ZoneDef& z) { return z.kind == game::ZoneKind::Golem; });
    CHECK(golem != sk.zones.end() && golem->crash > 0 && golem->heir);
    w.wait(14.0f);
    CHECK_EQ(w.zones(game::ZoneKind::Golem), 0);
}

namespace {
constexpr int BLOOD = 0, HOLY = 1, TECH = 2;
constexpr int LANTERN = 0, INFUSION = 1, BEACON = 2, WARD = 3, LIFELINE = 4;

void healerWorld(AbilityWorld& w, int slot, int path, int rank, float foeAhead) {
    w.sim->setCriticalHits(false);
    learn(w, slot, path, rank);
    w.bringFoe(foeAhead);
    w.player().ability = {};
}

void holdCast(AbilityWorld& w, int slot, float seconds, const std::function<void()>& each = {}) {
    CHECK(w.sim->useSkill(w.player(), slot, 0));
    w.run(seconds, {}, TICK, [&] {
        w.holdFoe();
        if (each) each();
    });
}

bool showed(const AbilityWorld& w, game::BodyFlourish kind) {
    const auto& events = w.sim->events();
    return std::any_of(events.begin(), events.end(), [&](const game::CombatEvent& e) { return e.type == game::CombatEvent::Flourish && e.step == uint8_t(kind); });
}

int zonesOf(const AbilityWorld& w, game::ZoneKind kind) {
    const auto& zones = w.sim->zones();
    return int(std::count_if(zones.begin(), zones.end(), [&](const game::AbilityZone& z) { return z.kind == kind; }));
}
}  // namespace

TEST("Blut: was der Puls dem Gegner nimmt, fliesst zum am schwersten Verletzten") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, LANTERN, BLOOD, 2, 4.0f);
    const int hurt = comrade(w, ground2(w.start) - AHEAD * 11.0f + RIGHT * 2.0f), hale = comrade(w, ground2(w.start) - AHEAD * 11.0f);
    w.sim->find(hurt)->hp = 20, w.sim->find(hurt)->regenDelay = 100, w.sim->find(hale)->regenDelay = 100;
    w.player().hp = w.player().maxHp;
    bool flowed = false;
    holdCast(w, LANTERN, 1.2f, [&] { flowed = flowed || showed(w, game::BodyFlourish::LifeFlow); });
    CHECK(healthLost(w) > 6);
    CHECK(flowed);
    CHECK(w.sim->find(hurt)->hp > 20);
    CHECK_EQ(w.sim->find(hale)->hp, w.sim->find(hale)->maxHp);
}

TEST("Blut: der Preis wird bezahlt, bringt den Feldscher aber nie um") {
    for (const float share : {1.0f, 0.2f, 0.1f}) {
        AbilityWorld w(ClassId::Feldscher);
        healerWorld(w, WARD, BLOOD, 3, 20.0f);
        w.player().hp = share * w.player().maxHp;
        const float before = w.player().hp;
        float lowest = before;
        bool paid = false;
        CHECK(w.sim->useSkill(w.player(), WARD, 0));
        paid = showed(w, game::BodyFlourish::BloodPaid), lowest = w.player().hp;
        w.run(0.3f, {}, TICK, [&] { w.holdFoe(), lowest = std::min(lowest, w.player().hp); });
        CHECK_EQ(paid, share > 0.15f);
        CHECK_EQ(lowest < before, share > 0.15f);
        CHECK(lowest >= std::min(before, 0.149f * w.player().maxHp));
    }
}

TEST("Blut: die Ernte reisst eine offene Wunde auf und bringt den Rest doppelt auf einmal") {
    const auto harvested = [](float bleed) {
        AbilityWorld w(ClassId::Feldscher);
        healerWorld(w, INFUSION, BLOOD, 3, 3.0f);
        w.player().hp = 0.5f * w.player().maxHp;
        if (bleed > 0) w.foe().fx.bleed = bleed, w.foe().fx.bleedTime = 60, w.foe().fx.bleedFrom = AbilityId::LanternPulse, w.foe().fx.bleedBy = w.player().id;
        bool torn = false;
        holdCast(w, INFUSION, 1.4f, [&] { torn = torn || showed(w, game::BodyFlourish::WoundTorn); });
        CHECK_EQ(torn, bleed > 0);
        CHECK_EQ(w.foe().fx.bleedTime, 0.0f);
        return healthLost(w);
    };
    const float plain = harvested(0), wounded = harvested(4);
    CHECK(plain > 0);
    CHECK(wounded > plain + 100);
}

TEST("Blut: im Blutpakt heilt eigener Schaden, ohne ihn nicht") {
    const auto gained = [](float pact) {
        AbilityWorld w(ClassId::Feldscher);
        w.sim->setCriticalHits(false);
        w.bringFoe(3.0f);
        w.player().ability = {};
        w.player().hp = 0.3f * w.player().maxHp;
        w.player().fx.pact = pact, w.player().fx.pactTime = pact > 0 ? 10.0f : 0.0f, w.player().fx.pactBy = w.player().id;
        const float before = w.player().hp;
        game::PlayerInput in;
        in.attack = true, in.aim = AHEAD;
        w.run(1.5f, in, TICK, [&] { w.holdFoe(); });
        CHECK(healthLost(w) > 0);
        return w.player().hp - before;
    };
    CHECK(gained(0.5f) > gained(0) + 1);
}

TEST("Blut: die Blutsbande teilt Treffer auf, daran stirbt aber niemand") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, LIFELINE, BLOOD, 1, 1.6f);
    const int mate = comrade(w, ground2(w.start) - AHEAD * 4.0f);
    w.sim->find(mate)->regenDelay = 100;
    for (game::Actor* a : {&w.player(), w.sim->find(mate)}) a->fx.bloodBond = 0.4f, a->fx.bloodBondTime = 30, a->fx.bloodBondBy = w.player().id;
    w.sim->find(mate)->hp = 1.5f;
    const float before = w.player().hp;
    w.foe().fx = {}, w.foe().anim.yaw = 0;
    CHECK(w.sim->externalAttack(w.enemy));
    w.run(0.8f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(w.player().hp < before);
    CHECK(w.sim->find(mate)->alive());
    CHECK_NEAR(w.sim->find(mate)->hp, 1.0f, 0.01f);
}

TEST("Licht: der Schutzengel rettet genau einmal, danach ist der Schutz verbraucht") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, INFUSION, HOLY, 1, 20.0f);
    w.player().hp = 0.5f * w.player().maxHp;
    holdCast(w, INFUSION, 1.2f);
    CHECK(w.player().fx.graceTime > 0);
    w.sim->strikeDown(w.player().id);
    CHECK(w.player().alive());
    CHECK(w.player().hp >= 0.29f * w.player().maxHp);
    CHECK(showed(w, game::BodyFlourish::Saved));
    w.sim->strikeDown(w.player().id);
    CHECK(w.player().alive());
    w.run(1.2f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.player().fx.graceTime, 0.0f);
    w.sim->strikeDown(w.player().id);
    CHECK(!w.player().alive());
}

TEST("Licht: wer durch den Bollwerk nicht fallen kann, behaelt seinen Schutzengel") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, INFUSION, HOLY, 1, 20.0f);
    w.player().hp = 0.5f * w.player().maxHp;
    holdCast(w, INFUSION, 1.2f);
    const float guarded = w.player().fx.graceTime;
    CHECK(guarded > 0);
    w.player().fx.undyingTime = 1.0f;
    w.sim->strikeDown(w.player().id);
    CHECK_EQ(w.player().hp, 1.0f);
    CHECK_EQ(w.player().fx.graceTime, guarded);
}

TEST("Licht: Geblendete richten weniger Schaden an") {
    const auto hurt = [](float dazzle) {
        AbilityWorld w(ClassId::Feldscher);
        w.sim->setCriticalHits(false);
        w.bringFoe(1.6f);
        w.foe().anim.yaw = 0;
        w.foe().fx.dazzle = dazzle, w.foe().fx.dazzleTime = dazzle > 0 ? 10.0f : 0.0f;
        const float before = w.player().hp;
        CHECK(w.sim->externalAttack(w.enemy));
        w.run(0.8f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
        return before - w.player().hp;
    };
    const float seeing = hurt(0), blind = hurt(0.5f);
    CHECK(seeing > 0);
    CHECK(blind > 0 && blind < 0.75f * seeing);
}

TEST("Licht: der Himmelsstrahl schlaegt erst nach der Warnung ein, trifft Gegner und heilt Verbuendete") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, INFUSION, HOLY, 3, 2.5f);
    w.player().hp = 0.2f * w.player().maxHp;
    float struckAt = -1, seenAt = -1, time = 0;
    holdCast(w, INFUSION, 2.4f, [&] {
        time += TICK;
        if (seenAt < 0 && zonesOf(w, game::ZoneKind::Judgement) > 0) seenAt = time;
        if (struckAt < 0 && healthLost(w) > 0) struckAt = time;
    });
    CHECK(seenAt > 0);
    CHECK_NEAR(struckAt - seenAt, 0.6f, 0.05f);
    CHECK(w.foe().fx.dazzleTime > 0);
}

TEST("Licht: Ueberfluss wird zum Schild statt zu verpuffen") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, LANTERN, HOLY, 1, 20.0f);
    w.player().hp = w.player().maxHp;
    float shield = 0;
    holdCast(w, LANTERN, 1.2f, [&] { shield = std::max(shield, w.player().fx.shield); });
    CHECK(shield > 0);
}

TEST("Technik: uebertaktet laden Faehigkeiten schneller") {
    const auto left = [](float clock) {
        AbilityWorld w(ClassId::Feldscher);
        w.player().cooldown[BEACON] = 10;
        w.player().fx.clock = clock, w.player().fx.clockTime = clock > 0 ? 5.0f : 0.0f;
        w.run(2.0f);
        return w.player().cooldown[BEACON];
    };
    CHECK_NEAR(left(0), 8.0f, 0.1f);
    CHECK_NEAR(left(0.5f), 7.0f, 0.1f);
}

TEST("Technik: Naniten verlassen den Gesunden und heilen den Verletzten weiter") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, INFUSION, TECH, 1, 20.0f);
    const int mate = comrade(w, ground2(w.start) + RIGHT * 4.0f);
    w.sim->find(mate)->hp = 30, w.sim->find(mate)->regenDelay = 100;
    w.player().hp = w.player().maxHp;
    w.player().fx.nanites = {5, 0.5f, 12, 8, 3, w.player().id};
    bool hopped = false;
    w.run(4.0f, {}, TICK, [&] { w.holdFoe(), hopped = hopped || showed(w, game::BodyFlourish::NaniteHop); });
    CHECK(hopped);
    CHECK(!w.player().fx.nanites.active());
    CHECK(w.sim->find(mate)->fx.nanites.active());
    CHECK(w.sim->find(mate)->hp > 40);
}

TEST("Technik: zwei Drohnen versorgen zwei Verletzte") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, LIFELINE, TECH, 2, 20.0f);
    int most = 0;
    std::set<int> tended;
    holdCast(w, LIFELINE, 3.0f, [&] {
        w.player().hp = 0.5f * w.player().maxHp;
        most = std::max(most, zonesOf(w, game::ZoneKind::Medic));
    });
    CHECK_EQ(most, 2);
    const int mate = comrade(w, ground2(w.player().anim.pos) + RIGHT * 6.0f);
    w.run(2.0f, {}, TICK, [&] {
        w.holdFoe();
        w.player().hp = 0.5f * w.player().maxHp, w.sim->find(mate)->hp = 20;
        for (const game::AbilityZone& z : w.sim->zones())
            if (z.kind == game::ZoneKind::Medic) tended.insert(z.mark);
    });
    CHECK(tended.count(mate) && tended.count(w.player().id));
}

TEST("Technik: zwischen zwei Spulen trifft der Blitz jeden auf der Linie") {
    AbilityWorld w(ClassId::Feldscher);
    healerWorld(w, LANTERN, TECH, 3, 20.0f);
    holdCast(w, LANTERN, 1.2f);
    CHECK_EQ(zonesOf(w, game::ZoneKind::Coil), 1);
    const Vec2 first = ground2(w.start), second = first + RIGHT * 10.0f;
    w.player().anim.pos = {second.x, w.hf.height(second.x, second.y), second.y};
    w.player().cooldown = {};
    holdCast(w, LANTERN, 1.2f);
    CHECK_EQ(zonesOf(w, game::ZoneKind::Coil), 2);
    const int near = bystander(w, first + RIGHT * 1.5f), middle = bystander(w, first + RIGHT * 5.0f), aside = bystander(w, first + RIGHT * 5.0f + AHEAD * 11.0f);
    w.run(2.0f, {}, TICK, [&] { w.holdFoe(); });
    const auto lost = [&](int id) { return w.sim->find(id)->maxHp - w.sim->find(id)->hp; };
    CHECK(lost(middle) > 0);
    CHECK(lost(near) + lost(middle) > 0);
    CHECK_EQ(lost(aside), 0.0f);
}

TEST("Technik: am Kraftfeld zerschellen feindliche Geschosse, sonst treffen sie") {
    const auto shotHurts = [](int rank) {
        AbilityWorld w(ClassId::Feldscher);
        healerWorld(w, WARD, TECH, rank, 25.0f);
        holdCast(w, WARD, 1.0f);
        w.player().fx.shield = 0;
        game::Projectile shot;
        shot.owner = w.enemy, shot.from = game::Faction::Hostile;
        const Vec2 from = ground2(w.player().anim.pos) + AHEAD * 11.0f;
        shot.pos = {from.x, w.player().anim.pos.y + 1.2f, from.y};
        shot.dir = AHEAD * -1.0f, shot.speed = 24, shot.left = 30;
        w.sim->launch(shot);
        const float health = w.player().hp;
        w.run(0.7f, {}, TICK, [&] { w.holdFoe(), w.player().fx.shield = 0; });
        return health - w.player().hp;
    };
    CHECK(shotHurts(1) > 0);
    CHECK_NEAR(shotHurts(3), 0, 1e-3);
}

TEST("Feldscher: jeder Pfad hat sein eigenes Element und seine eigene Farbe") {
    for (const SkillDef& base : game::classDef(ClassId::Feldscher).skills) {
        const SkillDef& blood = game::abilityDef(base.id, game::AbilityBuild{}.with(BLOOD, 3));
        const SkillDef& holy = game::abilityDef(base.id, game::AbilityBuild{}.with(HOLY, 3));
        const SkillDef& tech = game::abilityDef(base.id, game::AbilityBuild{}.with(TECH, 3));
        CHECK(game::abilityElement(base) == Element::Nature);
        CHECK(game::abilityElement(blood) == Element::Blood);
        CHECK(game::abilityElement(holy) == Element::Radiant);
        CHECK(game::abilityElement(tech) == Element::Tech);
        const Vec3 red = game::AbilityVisualController::palette(blood).tone, gold = game::AbilityVisualController::palette(holy).tone, blue = game::AbilityVisualController::palette(tech).tone;
        CHECK(red.x > 2 * red.y && red.x > 2 * red.z);
        CHECK(gold.x > gold.y && gold.y > gold.z);
        CHECK(blue.z > blue.x && blue.y > blue.x);
    }
}

TEST("Ronin: Dampfpfad nutzt Dampf-Element, Dampfsog ist dichter, dunkler Dampf ohne Baender und Ringe") {
    const SkillDef& steam = game::abilityDef(AbilityId::SkySeal, game::AbilityBuild{}.with(FLOW, 3));
    const SkillDef& heat = game::abilityDef(AbilityId::SkySeal, game::AbilityBuild{}.with(EMBER, 3));
    const SkillDef& cold = game::abilityDef(AbilityId::SkySeal, game::AbilityBuild{}.with(OATH, 3));
    CHECK(game::abilityElement(steam) == Element::Steam);
    CHECK(game::abilityElement(heat) == Element::Fire);
    CHECK(game::abilityElement(cold) == Element::Frost);

    game::AbilityZone vortex;
    vortex.kind = game::ZoneKind::Vortex;
    vortex.ability = AbilityId::SkySeal;
    vortex.build = steam.build;
    vortex.part = 1;
    vortex.time = 0.25f;
    vortex.sinceTick = 0.05f;
    std::vector<EffectShape> frameA, frameB;
    game::appendZoneEffect(vortex, {}, frameA);
    vortex.time = 0.27f;
    game::appendZoneEffect(vortex, {}, frameB);

    int drawnLines = 0;
    float darkest = 1, highest = 0;
    std::vector<float> seedsA, seedsB;
    for (const EffectShape& s : frameA) {
        if (s.kind == EffectKind::Spiral || s.kind == EffectKind::Streak || s.kind == EffectKind::Slash || s.kind == EffectKind::Shockwave) ++drawnLines;
        if (s.kind != EffectKind::Smoke) continue;
        seedsA.push_back(s.seed);
        darkest = std::min(darkest, s.color.y);
        highest = std::max(highest, s.pos.y);
    }
    for (const EffectShape& s : frameB)
        if (s.kind == EffectKind::Smoke) seedsB.push_back(s.seed);
    CHECK_EQ(drawnLines, 0);
    CHECK(seedsA.size() >= 24);
    CHECK(darkest < 0.35f);
    CHECK(highest > 3.0f);
    CHECK_EQ(seedsA.size(), seedsB.size());
    int stable = 0;
    for (size_t i = 0; i < seedsA.size(); ++i)
        if (std::abs(seedsA[i] - seedsB[i]) < 1e-4f) ++stable;
    CHECK(stable >= int(seedsA.size()) - 3);
}

TEST("Ronin: Susanoo oeffnet beide Arme symmetrisch und Kesselrad dreht den Koerper") {
    const SkillDef& spirit = game::abilityDef(AbilityId::SteamMoon);
    const game::SkillPose open = game::skillPose(AbilityId::SteamMoon, spirit.impact + 0.08f, 1.0f);
    CHECK(open.rOut < -0.5f);
    CHECK(open.lOut > 0.5f);
    CHECK(open.offhandFree > 0.8f);

    const game::AbilityBuild wheel = game::AbilityBuild{}.with(FLOW, 2);
    const SkillDef& cut = game::abilityDef(AbilityId::GreatArc, wheel);
    const game::SkillPose mid = game::skillPose(AbilityId::GreatArc, (cut.motion.start + cut.impact) * 0.5f, 1.0f, wheel);
    CHECK(mid.spin > 1.0f);
}


namespace {
enum BulwarkSlot { PISTON, BASTION, RAM, QUAKE, FORTRESS };

struct Thrown {
    float damage = 0, moved = 0;
    bool dazed = false, crashed = false;
};

Thrown thrownByPiston(int steam, float wallBehind) {
    AbilityWorld w(ClassId::Bollwerk);
    w.sim->setCriticalHits(false);
    learn(w, PISTON, FLOW, steam);
    w.bringFoe(2.4f);
    if (wallBehind > 0) {
        const Vec2 at = ground2(w.player().anim.pos) + AHEAD * (2.4f + wallBehind);
        for (int k = -3; k <= 3; ++k) w.colliders.push_back({at.x + 0.6f * float(k), at.y, 0.4f});
    }
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), PISTON, w.enemy));
    const Vec2 stood = ground2(w.foe().anim.pos);
    Thrown out;
    w.run(1.2f, {}, TICK, [&] {
        w.foe().attackCooldown = 100;
        out.dazed |= w.foe().fx.stunTime > 0;
        for (const game::CombatEvent& e : w.sim->events()) out.crashed |= e.type == game::CombatEvent::Flourish && game::BodyFlourish(e.step) == game::BodyFlourish::Slammed;
    });
    out.damage = healthLost(w), out.moved = length(ground2(w.foe().anim.pos) - stood);
    return out;
}

void shootAt(AbilityWorld& w, const game::Actor& target, float damage, const game::PlayerInput& in = {}) {
    constexpr float FROM = 1.5f;
    game::Projectile shot;
    shot.owner = w.enemy, shot.from = game::Faction::Hostile;
    shot.pos = target.anim.pos + Vec3{0, 1.2f, FROM};
    shot.dir = {0, -1}, shot.speed = 30, shot.damage = damage;
    w.sim->launch(shot);
    w.run(0.1f, in, TICK, [&] { if (w.enemy) w.holdFoe(); });
}

struct HeldShield {
    float damage = 0, lost = 0, stored = 0;
};

HeldShield heldShield(int blows, int heat = 0, float strength = 30) {
    AbilityWorld w(ClassId::Bollwerk);
    w.sim->setCriticalHits(false);
    learn(w, BASTION, EMBER, heat);
    w.bringFoe(3.0f);
    w.player().ability = {};
    w.player().cooldown = {};
    game::PlayerInput hold = moving({});
    hold.skill = hold.heldSkill = BASTION;
    w.run(TICK, hold, TICK, [&] { w.holdFoe(); });
    hold.skill = -1;
    w.run(0.6f, hold, TICK, [&] { w.holdFoe(); });
    CHECK(game::charging(w.player()));
    const float health = w.player().hp = w.player().maxHp = 100000;
    w.player().fx.shield = 0;
    HeldShield out;
    for (int k = 0; k < blows; ++k) {
        shootAt(w, w.player(), strength, hold);
    }
    out.lost = health - w.player().hp;
    out.stored = w.player().ability.stored;
    w.run(1.2f - 0.1f * float(blows), hold, TICK, [&] { w.holdFoe(); });
    w.run(0.6f, {}, TICK, [&] { w.holdFoe(); });
    out.damage = healthLost(w);
    return out;
}

game::Actor& comrade(AbilityWorld& w, float ahead, float aside) {
    const Vec2 at = ground2(w.player().anim.pos) + AHEAD * ahead + RIGHT * aside;
    const int id = w.sim->addExternal("Gefaehrte", at, 200, 1);
    game::Actor& friendly = *w.sim->find(id);
    friendly.slot = 1;
    return friendly;
}
}  // namespace

TEST("Bollwerk: wer nach dem Schmetterhieb gegen eine Wand fliegt, nimmt Aufprallschaden und ist betaeubt") {
    const Thrown open = thrownByPiston(1, 0), walled = thrownByPiston(1, 1.6f), plain = thrownByPiston(0, 1.2f);
    CHECK(open.moved > 2.0f && !open.crashed && !open.dazed);
    CHECK(walled.crashed && walled.dazed);
    CHECK(walled.damage > open.damage + 10);
    CHECK(!plain.crashed);
}

TEST("Bollwerk: ein Geworfener reisst den Naechsten mit, beide nehmen den Aufprall") {
    AbilityWorld w(ClassId::Bollwerk);
    w.sim->setCriticalHits(false);
    learn(w, PISTON, FLOW, 1);
    w.bringFoe(2.4f);
    const Vec2 behind = ground2(w.player().anim.pos) + AHEAD * 5.0f;
    const int second = w.sim->addExternal("Hintermann", behind, 5000, 0);
    w.sim->find(second)->faction = game::Faction::Hostile;
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), PISTON, w.enemy));
    w.run(1.2f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    CHECK(w.sim->find(second)->hp < 5000);
}

TEST("Bollwerk: die Bastion speichert abgewehrten Schaden bis zur Grenze und entlaedt ihn beim Loslassen") {
    const HeldShield calm = heldShield(0), struck = heldShield(2), flooded = heldShield(6), boiler = heldShield(6, 2);
    CHECK_NEAR(calm.stored, 0, 1e-3);
    CHECK(struck.stored > 5 && struck.lost > 0);
    CHECK(struck.damage > calm.damage + 0.8f * struck.stored);
    CHECK(flooded.stored <= 60.001f);
    CHECK(flooded.stored > struck.stored);
    CHECK(boiler.stored >= flooded.stored);
    CHECK_NEAR(heldShield(1, 0, 4000).stored, 60, 1e-3);
    CHECK_NEAR(heldShield(1, 2, 4000).stored, 120, 5);
}

TEST("Bollwerk: vollendete Faehigkeiten und Abwehr geben Druck, das Festungsprotokoll verbraucht ihn fuer Schild und Wucht") {
    const auto shielded = [](int pressure) {
        AbilityWorld w(ClassId::Bollwerk);
        w.player().breath = pressure;
        CHECK(w.sim->useSkill(w.player(), FORTRESS, 0));
        float most = 0;
        w.run(castTime(FORTRESS, ClassId::Bollwerk), {}, TICK, [&] { most = std::max(most, w.player().fx.shield); });
        CHECK_EQ(w.player().breath, 0);
        return most;
    };
    CHECK_NEAR(shielded(3) / shielded(0), 1.75f, 0.02f);
    AbilityWorld w(ClassId::Bollwerk);
    CHECK(w.sim->useSkill(w.player(), PISTON, 0));
    w.run(castTime(PISTON, ClassId::Bollwerk));
    CHECK_EQ(w.player().breath, 1);
}

TEST("Bollwerk: der Lichtwall haelt feindliche Geschosse auf") {
    AbilityWorld w(ClassId::Bollwerk);
    learn(w, BASTION, OATH, 3);
    w.bringFoe(20.0f, 20.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), BASTION, 0));
    w.run(castTime(BASTION, ClassId::Bollwerk), {}, TICK, [&] { w.holdFoe(); });
    const auto wall = std::find_if(w.sim->zones().begin(), w.sim->zones().end(), [](const game::AbilityZone& z) { return z.kind == game::ZoneKind::Wall; });
    CHECK(wall != w.sim->zones().end());
    const Vec2 from = ground2(wall->pos) + AHEAD * 3.0f;
    game::Projectile shot;
    shot.owner = w.enemy, shot.from = game::Faction::Hostile;
    shot.pos = {from.x, w.hf.height(from.x, from.y) + 1.2f, from.y};
    shot.dir = AHEAD * -1.0f, shot.speed = 12;
    w.sim->launch(shot);
    w.run(0.4f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.sim->projectiles().empty());
}

TEST("Bollwerk: mit Opfermut traegt er einen Teil des Schadens seiner Verbuendeten") {
    const auto ordeal = [](int rank) {
        AbilityWorld w(ClassId::Bollwerk);
        learn(w, BASTION, OATH, rank);
        w.bringFoe(20.0f, 20.0f);
        const int id = comrade(w, -2.0f, 1.0f).id;
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), BASTION, 0));
        w.run(0.4f);
        game::Actor& friendly = *w.sim->find(id);
        friendly.fx.shield = friendly.fx.guardTime = 0;
        w.player().fx.shield = 0;
        const float before = friendly.hp, own = w.player().hp;
        shootAt(w, friendly, 50);
        return std::pair{before - friendly.hp, own - w.player().hp};
    };
    const auto alone = ordeal(1), bonded = ordeal(2);
    CHECK(bonded.first / alone.first <= 0.6f && bonded.first / alone.first > 0.5f);
    CHECK_NEAR(alone.second, 0, 1e-3);
    CHECK(bonded.second > 0 && bonded.second < 0.5f * alone.first);
}

TEST("Bollwerk: Unbezwingbar laesst niemanden fallen, danach endet der Schutz") {
    AbilityWorld w(ClassId::Bollwerk);
    learn(w, FORTRESS, OATH, 3);
    w.bringFoe(20.0f, 20.0f);
    const int id = comrade(w, -2.0f, 1.0f).id;
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), FORTRESS, 0));
    w.run(1.2f);
    CHECK(w.sim->find(id)->fx.undyingTime > 0);
    shootAt(w, *w.sim->find(id), 100000);
    CHECK(w.sim->find(id)->alive());
    w.run(4.5f);
    CHECK_EQ(w.sim->find(id)->fx.undyingTime, 0.0f);
    shootAt(w, *w.sim->find(id), 100000);
    CHECK(!w.sim->find(id)->alive());
}

TEST("Bollwerk: im heiligen Pfad kommt geblockter Schaden als Licht zurueck") {
    constexpr int FORTRESS = 4;
    const auto returned = [](int rank, float blow) {
        AbilityWorld w(ClassId::Bollwerk);
        w.sim->setCriticalHits(false);
        learn(w, FORTRESS, OATH, rank);
        w.bringFoe(2.0f);
        w.player().ability = {};
        CHECK(w.sim->useSkill(w.player(), FORTRESS, 0));
        w.run(castTime(FORTRESS, ClassId::Bollwerk), {}, TICK, [&] { w.holdFoe(); });
        const float before = healthLost(w);
        shootAt(w, w.player(), blow);
        return healthLost(w) - before;
    };
    CHECK_NEAR(returned(0, 40), 0.0f, 1e-3);
    const float little = returned(1, 10), much = returned(1, 80);
    CHECK(little > 0);
    CHECK(much > little + 10);
}

TEST("Bollwerk: die Schmelznaht laesst Gegner mehr einstecken, Demut schwaecher zuschlagen") {
    AbilityWorld melting(ClassId::Bollwerk);
    melting.sim->setCriticalHits(false);
    learn(melting, PISTON, EMBER, 2);
    melting.bringFoe(2.4f);
    melting.player().ability = {};
    CHECK(melting.sim->useSkill(melting.player(), PISTON, melting.enemy));
    melting.run(castTime(PISTON, ClassId::Bollwerk), {}, TICK, [&] { melting.holdFoe(); });
    CHECK_NEAR(melting.foe().fx.meltFactor(), 1.2f, 1e-3);
    melting.run(5.0f, {}, TICK, [&] { melting.holdFoe(); });
    CHECK_NEAR(melting.foe().fx.meltFactor(), 1.0f, 1e-3);

    AbilityWorld cowed(ClassId::Bollwerk);
    learn(cowed, QUAKE, OATH, 3);
    cowed.bringFoe(4.0f);
    cowed.player().ability = {};
    CHECK(cowed.sim->useSkill(cowed.player(), QUAKE, cowed.enemy));
    cowed.run(castTime(QUAKE, ClassId::Bollwerk), {}, TICK, [&] { cowed.holdFoe(); });
    CHECK(cowed.foe().fx.weakFactor() <= 0.701f && cowed.foe().fx.weakFactor() > 0.6f);
}

TEST("Bollwerk: auf freiem Feld endet kein Wurf in einem Aufprall, auch nicht betaeubt durch den Ansturm") {
    AbilityWorld w(ClassId::Bollwerk);
    w.bringFoe(3.0f);
    w.player().ability = {};
    CHECK(w.sim->useSkill(w.player(), RAM, w.enemy));
    const Vec2 stood = ground2(w.foe().anim.pos);
    bool crashed = false;
    w.run(1.6f, {}, TICK, [&] {
        for (const game::CombatEvent& e : w.sim->events()) crashed |= e.type == game::CombatEvent::Flourish && game::BodyFlourish(e.step) == game::BodyFlourish::Slammed;
    });
    CHECK(length(ground2(w.foe().anim.pos) - stood) > 1.0f);
    CHECK(!crashed);
}

namespace {
constexpr int TWIN_ARC = 0, SHADOWSTEP = 1, WHIRLWIND = 2, PHANTOM_GUARD = 3, ECLIPSE = 4;
constexpr int STORM = 0, VENOM = 1, STEAM = 2;

struct BladeWorld : AbilityWorld {
    BladeWorld(int slot, int path, int rank, float ahead) : AbilityWorld(ClassId::Klinge) {
        sim->setCriticalHits(false);
        bringFoe(ahead);
        game::EvolutionProgress progress;
        if (rank > 0) progress.builds[game::classDef(ClassId::Klinge).skills[size_t(slot)].key] = game::AbilityBuild{}.with(path, rank);
        sim->adoptEvolution(progress);
        player().ability = {}, player().cooldown = {};
        player().anim.yaw = PI;
    }
    void cast(int slot, float seconds, float dt = TICK) {
        player().cooldown = {};
        CHECK(sim->useSkill(player(), slot, enemy));
        run(seconds, {}, dt, [&] { if (sim->find(enemy)) foe().attackCooldown = 100, foe().dashTime = 0; });
    }
    int addFoe(float ahead, float aside) {
        const int id = sim->addExternal("Ziel", ground2(start) + AHEAD * ahead + RIGHT * aside, 5000, 0.0f);
        game::Actor& other = *sim->find(id);
        other.faction = game::Faction::Hostile, other.attackCooldown = 100;
        other.hp = other.maxHp = 5000;
        return id;
    }
};

float lostBy(game::Actor& foe) { return foe.maxHp - foe.hp; }
}  // namespace

TEST("Klinge: Hiebe hinterlassen Kerben, die fuenfte reisst den Gegner auf und heilt") {
    BladeWorld w(TWIN_ARC, STORM, 0, 1.8f);
    w.cast(TWIN_ARC, 0.7f);
    CHECK_EQ(w.foe().fx.notches, 2);
    w.foe().fx.notches = game::NOTCHES_TO_RUPTURE - 1;
    w.player().hp = 50;
    const float before = lostBy(w.foe());
    w.cast(TWIN_ARC, 0.7f);
    CHECK_EQ(w.foe().fx.notches, 1);
    CHECK(lostBy(w.foe()) - before > 60);
    CHECK(w.player().hp > 50);
    w.run(9.0f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.foe().fx.notches, 0);
}

TEST("Klinge: der letzte Schlag der Grundkette hinterlaesst eine Kerbe") {
    BladeWorld w(TWIN_ARC, STORM, 0, 1.6f);
    game::PlayerInput in;
    in.attack = true, in.target = w.enemy, in.aim = AHEAD;
    int most = 0;
    w.run(3.0f, in, TICK, [&] { w.holdFoe(), most = std::max(most, w.foe().fx.notches); });
    CHECK(most >= 1);
}

TEST("Gift: es beisst je Sekunde, lahmt ab 3, schwaecht ab 6 und laesst bei 10 zusammenbrechen") {
    BladeWorld w(TWIN_ARC, VENOM, 1, 1.8f);
    w.cast(TWIN_ARC, 0.7f);
    CHECK_EQ(w.foe().fx.venom, 2);
    const float before = lostBy(w.foe());
    w.foe().fx.bleedTime = 0;
    w.run(1.1f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(lostBy(w.foe()) > before);
    CHECK_EQ(w.foe().fx.slowTime, 0.0f);
    w.foe().fx.venom = game::VENOM_LAMES;
    w.run(1.1f, {}, TICK, [&] { w.holdFoe(); });
    CHECK(w.foe().fx.slowTime > 0);
    CHECK_EQ(w.foe().fx.weakness(), 1.0f);
    w.foe().fx.venom = game::VENOM_WEAKENS;
    CHECK(w.foe().fx.weakness() < 0.8f);
    w.foe().fx.venom = game::VENOM_COLLAPSE - 1, w.foe().fx.venomTime = 5;
    w.foe().anim.pos = w.player().anim.pos + Vec3{0, 0, -1.6f};
    w.player().anim.yaw = PI;
    w.foe().fx.stunTime = 0;
    float stunned = 0;
    w.player().cooldown = {};
    CHECK(w.sim->useSkill(w.player(), TWIN_ARC, w.enemy));
    w.run(0.6f, {}, TICK, [&] { w.foe().attackCooldown = 100, stunned = std::max(stunned, w.foe().fx.stunTime); });
    CHECK(stunned > 1.0f);
    CHECK_EQ(w.foe().fx.venom, 0);
    CHECK(w.foe().fx.venomNumb > 0);
}

TEST("Gift: stirbt ein Vergifteter mit der Seuche im Leib, steckt er seine Nachbarn an") {
    BladeWorld w(TWIN_ARC, VENOM, 3, 1.8f);
    const int neighbour = w.addFoe(4.4f, 0);
    w.cast(TWIN_ARC, 0.7f);
    CHECK(w.foe().fx.venom > 0);
    const int before = w.sim->find(neighbour)->fx.venom;
    w.foe().hp = 0.5f;
    w.run(1.5f);
    CHECK(w.sim->find(neighbour)->fx.venom >= before + 3);
}

TEST("Dampf: Treffer bauen Druck auf, er macht schneller und staerker und entweicht wieder") {
    BladeWorld w(TWIN_ARC, STEAM, 1, 1.8f);
    w.cast(TWIN_ARC, 0.7f);
    CHECK_EQ(w.player().fx.pressure, 2);
    CHECK(w.player().fx.damageFactor() > 1.09f && w.player().fx.hasteFactor() > 1.07f);
    w.run(8.0f, {}, TICK, [&] { w.holdFoe(); });
    CHECK_EQ(w.player().fx.pressure, 0);
}

TEST("Dampf: voller Druck entlaedt sich in einem schweren Schlag, halber wartet") {
    const auto damageWith = [](int pressure) {
        BladeWorld w(TWIN_ARC, STEAM, 3, 1.8f);
        w.player().fx.pressure = pressure, w.player().fx.pressureTime = 5;
        w.cast(TWIN_ARC, 0.9f);
        if (pressure == game::MAX_PRESSURE) CHECK_EQ(w.player().fx.pressure, 0);
        else CHECK(w.player().fx.pressure > 0);
        return lostBy(w.foe());
    };
    CHECK(damageWith(game::MAX_PRESSURE) > damageWith(0) + 25);
}

TEST("Klinge: der Schattenschritt landet hinter dem Ziel") {
    BladeWorld w(SHADOWSTEP, STORM, 0, 4.0f);
    const Vec3 spot = w.foe().anim.pos;
    w.cast(SHADOWSTEP, 0.4f);
    CHECK(dot(ground2(w.player().anim.pos) - ground2(spot), AHEAD) > 0.5f);
    CHECK(lostBy(w.foe()) > 10);
}

TEST("Klinge: im Wirbelsturm laeuft der Held weiter und trifft fuenfmal") {
    BladeWorld w(WHIRLWIND, STORM, 0, 1.5f);
    CHECK(w.sim->useSkill(w.player(), WHIRLWIND, 0));
    int hits = 0;
    game::PlayerInput in = moving(RIGHT);
    w.run(2.0f, in, TICK, [&] {
        w.foe().anim.pos = w.player().anim.pos + Vec3{0, 0, -1.5f}, w.foe().attackCooldown = 100;
        for (const game::CombatEvent& e : w.sim->events()) hits += e.type == game::CombatEvent::AbilityMark;
    });
    CHECK_EQ(hits, 5);
    CHECK(dot(w.moved(), RIGHT) > 2.0f);
}

TEST("Klinge: die Phantomwacht pariert ganz und schlaegt hinter dem Angreifer zu") {
    BladeWorld w(PHANTOM_GUARD, STORM, 0, 1.6f);
    CHECK(w.sim->useSkill(w.player(), PHANTOM_GUARD, 0));
    w.run(0.4f, {}, TICK, [&] { w.foe().attackCooldown = 100; });
    const float health = w.player().hp;
    const Vec2 at = ground2(w.player().anim.pos) + AHEAD * 1.6f;
    w.foe().anim.pos = {at.x, w.hf.height(at.x, at.y), at.y}, w.foe().anim.yaw = 0;
    CHECK_NEAR(lostBy(w.foe()), 0, 1e-3);
    CHECK(w.sim->externalAttack(w.enemy));
    float stunned = 0;
    w.run(0.9f, {}, TICK, [&] { w.foe().attackCooldown = 100, w.foe().dashTime = 0, stunned = std::max(stunned, w.foe().fx.stunTime); });
    CHECK_EQ(w.player().hp, health);
    CHECK(lostBy(w.foe()) > 20);
    CHECK(stunned > 0.5f);
    CHECK_EQ(w.foe().fx.notches, 2);
    CHECK(dot(ground2(w.player().anim.pos) - ground2(w.foe().anim.pos), AHEAD) > 0.5f);
}

TEST("Klinge: die Finsternistanz springt von Gegner zu Gegner, erntet am Ende und haengt nicht an der Bildrate") {
    const auto dance = [](float dt) {
        BladeWorld w(ECLIPSE, STORM, 0, 3.0f);
        std::vector<int> foes{w.enemy, w.addFoe(3.0f, 6.0f), w.addFoe(8.0f, 0), w.addFoe(8.0f, 6.0f)};
        w.cast(ECLIPSE, 2.4f, dt);
        std::vector<float> lost;
        for (const int id : foes) {
            CHECK_EQ(w.sim->find(id)->fx.notches * int(length(ground2(w.sim->find(id)->anim.pos) - ground2(w.player().anim.pos)) < 5.0f), 0);
            lost.push_back(lostBy(*w.sim->find(id)));
            CHECK(lost.back() > 10);
        }
        return lost;
    };
    const std::vector<float> fine = dance(1.0f / 120), coarse = dance(1.0f / 30);
    for (size_t k = 0; k < fine.size(); ++k) CHECK_NEAR(fine[k], coarse[k], 0.5f);
}

TEST("Klinge: die Pfade tragen Blitz, Gift und Dampf im Bild") {
    using mm::Element;
    for (const SkillDef& sk : game::classDef(ClassId::Klinge).skills) {
        const auto on = [&](int path) { return game::abilityElement(game::abilityDef(sk.id, game::AbilityBuild{}.with(path, 3))); };
        CHECK(on(STORM) == Element::Storm && on(VENOM) == Element::Nature && on(STEAM) == Element::Steam);
        CHECK(game::abilityElement(sk) == Element::Shadow);
    }
}

TEST("Klinge: Miasma nutzt stabile Zyklus-Seeds, Dampfpfad bleibt ohne Violett, Schattenschritt dreht den Rumpf") {
    const SkillDef& steamDance = game::abilityDef(AbilityId::EclipseDance, game::AbilityBuild{}.with(STEAM, 3));
    std::vector<EffectShape> standing;
    game::AbilityVisualController::appendLayers(steamDance, 0.35f, {}, {0, 1}, standing);
    int steamClouds = 0;
    for (const EffectShape& s : standing) {
        if (s.kind != EffectKind::Smoke) continue;
        ++steamClouds;
        CHECK(s.color.x > 0.65f && s.color.y > 0.65f && s.color.z > 0.65f);
    }
    CHECK(steamClouds >= 2);

    game::AbilityZone miasma;
    miasma.kind = game::ZoneKind::Miasma;
    miasma.ability = AbilityId::EclipseDance;
    miasma.build = game::AbilityBuild{}.with(VENOM, 3);
    miasma.part = 1;
    miasma.time = 0.45f;
    miasma.sinceTick = 0.1f;
    std::vector<EffectShape> frameA, frameB;
    game::appendZoneEffect(miasma, {}, frameA);
    miasma.time = 0.47f;
    game::appendZoneEffect(miasma, {}, frameB);
    int slashes = 0;
    std::vector<float> seedsA, seedsB;
    for (const EffectShape& s : frameA) {
        if (s.kind == EffectKind::Slash) ++slashes;
        if (s.kind == EffectKind::Smoke) seedsA.push_back(s.seed);
    }
    for (const EffectShape& s : frameB)
        if (s.kind == EffectKind::Smoke) seedsB.push_back(s.seed);
    CHECK(slashes >= 2);
    CHECK_EQ(seedsA.size(), seedsB.size());
    int stable = 0;
    for (size_t i = 0; i < seedsA.size(); ++i)
        if (std::abs(seedsA[i] - seedsB[i]) < 1e-4f) ++stable;
    CHECK(stable >= int(seedsA.size()) - 1);

    const SkillDef& step = game::abilityDef(AbilityId::Shadowstep);
    const game::SkillPose coiled = game::skillPose(AbilityId::Shadowstep, step.motion.start, 1.0f);
    const game::SkillPose riposte = game::skillPose(AbilityId::Shadowstep, step.impact + 0.05f, 1.0f);
    CHECK(coiled.chestYaw < -0.3f);
    CHECK(riposte.chestYaw > 0.4f);
}

TEST("Bollwerk: Lichtwall und Heilig-Schutz zeigen goldene Strahlen, Demut nutzt keinen Trichter, Bebenhammer dreht den Koerper") {
    game::AbilityZone wall;
    wall.kind = game::ZoneKind::Wall;
    wall.ability = AbilityId::IronBastion;
    wall.build = game::AbilityBuild{}.with(2, 3);
    wall.part = 1;
    wall.time = 0.5f;
    std::vector<EffectShape> wallShapes;
    game::appendZoneEffect(wall, {}, wallShapes);
    int wallRays = 0, wallMist = 0;
    for (const EffectShape& s : wallShapes) {
        if (s.kind == EffectKind::Rays) ++wallRays;
        if (s.kind == EffectKind::Smoke) ++wallMist;
    }
    CHECK(wallRays >= 3);
    CHECK(wallMist >= 3);

    game::AbilityZone ward;
    ward.kind = game::ZoneKind::Ward;
    ward.ability = AbilityId::SeismicHammer;
    ward.build = game::AbilityBuild{}.with(2, 3);
    ward.part = 1;
    ward.time = 0.6f;
    std::vector<EffectShape> wardShapes;
    game::appendZoneEffect(ward, {}, wardShapes);
    int wardRays = 0, wardCrosses = 0;
    for (const EffectShape& s : wardShapes) {
        if (s.kind == EffectKind::Rays) ++wardRays;
        if (s.kind == EffectKind::Cross) ++wardCrosses;
    }
    CHECK(wardRays >= 1);
    CHECK_EQ(wardCrosses, 0);

    game::BodyCondition cowed;
    cowed.cowed = true;
    std::vector<EffectShape> condShapes;
    game::appendCondition(cowed, 0.4f, {}, condShapes);
    CHECK(!condShapes.empty());
    for (const EffectShape& s : condShapes)
        if (s.kind == EffectKind::Spiral) CHECK(s.span > 0.0f);

    const SkillDef& slam = game::abilityDef(AbilityId::SeismicHammer);
    const game::SkillPose apex = game::skillPose(AbilityId::SeismicHammer, slam.motion.end - 0.1f, 1.0f);
    const game::SkillPose hit = game::skillPose(AbilityId::SeismicHammer, slam.motion.end, 1.0f);
    CHECK(apex.chestYaw < -0.35f);
    CHECK(hit.chestYaw > 0.25f);
}

TEST("Feldscher: Blutlache nutzt stabile Nebel-Seeds, Teslaspule und Kraftfeld zeigen Stromkreise, Posen drehen und heben den Koerper") {
    game::AbilityZone blood;
    blood.kind = game::ZoneKind::Blood;
    blood.ability = AbilityId::EmergencyWard;
    blood.build = game::AbilityBuild{}.with(0, 2);
    blood.part = 1;
    blood.time = 0.55f;
    std::vector<EffectShape> bloodA, bloodB;
    game::appendZoneEffect(blood, {}, bloodA);
    blood.time = 0.57f;
    game::appendZoneEffect(blood, {}, bloodB);
    int pools = 0, bloodWaves = 0;
    std::vector<float> seedsA, seedsB;
    for (const EffectShape& s : bloodA) {
        if (s.kind == EffectKind::BloodPool) ++pools;
        if (s.kind == EffectKind::Shockwave) ++bloodWaves;
        if (s.kind == EffectKind::Smoke) seedsA.push_back(s.seed);
    }
    for (const EffectShape& s : bloodB)
        if (s.kind == EffectKind::Smoke) seedsB.push_back(s.seed);
    CHECK(pools >= 1);
    CHECK(bloodWaves >= 1);
    CHECK(seedsA.size() >= 4);
    CHECK_EQ(seedsA.size(), seedsB.size());
    int stable = 0;
    for (size_t i = 0; i < seedsA.size(); ++i)
        if (std::abs(seedsA[i] - seedsB[i]) < 1e-4f) ++stable;
    CHECK(stable >= int(seedsA.size()) - 1);

    game::AbilityZone coil;
    coil.kind = game::ZoneKind::Coil;
    coil.ability = AbilityId::RestorationBeacon;
    coil.build = game::AbilityBuild{}.with(2, 2);
    coil.part = 1;
    coil.time = 0.6f;
    std::vector<EffectShape> coilShapes;
    game::appendZoneEffect(coil, {}, coilShapes);
    int coilStreams = 0, coilRings = 0;
    for (const EffectShape& s : coilShapes) {
        if (s.kind == EffectKind::Stream) ++coilStreams;
        if (s.kind == EffectKind::GearRing) ++coilRings;
    }
    CHECK(coilStreams >= 2);
    CHECK(coilRings >= 1);

    game::AbilityZone field;
    field.kind = game::ZoneKind::Ward;
    field.ability = AbilityId::EmergencyWard;
    field.build = game::AbilityBuild{}.with(2, 3);
    field.part = 0;
    field.time = 0.5f;
    std::vector<EffectShape> fieldShapes;
    game::appendZoneEffect(field, {}, fieldShapes);
    int fieldRings = 0, fieldWaves = 0;
    for (const EffectShape& s : fieldShapes) {
        if (s.kind == EffectKind::GearRing) ++fieldRings;
        if (s.kind == EffectKind::Shockwave) ++fieldWaves;
    }
    CHECK(fieldRings >= 1);
    CHECK(fieldWaves >= 1);

    const SkillDef& beacon = game::abilityDef(AbilityId::RestorationBeacon);
    const game::SkillPose wind = game::skillPose(AbilityId::RestorationBeacon, beacon.motion.start, 1.0f);
    const game::SkillPose plant = game::skillPose(AbilityId::RestorationBeacon, beacon.impact, 1.0f);
    CHECK(wind.chestYaw < -0.25f);
    CHECK(plant.chestYaw > 0.3f);
    CHECK(plant.drop > 0.35f);

    const SkillDef& ult = game::abilityDef(AbilityId::LifelineProtocol);
    const game::SkillPose hold = game::skillPose(AbilityId::LifelineProtocol, 0.5f * (ult.motion.start + ult.recovery), 1.0f);
    CHECK(hold.rFwd > 2.6f);
    CHECK(hold.spinePitch < -0.18f);
    CHECK(hold.headPitch < -0.25f);
}


TEST("Schuetze: jede Faehigkeit holt aus, dreht den Koerper durch und zielt im Moment des Schusses geradeaus") {
    const auto pose = [](AbilityId id, float t, float side = 1.0f) { return game::skillPose(id, t, side); };
    for (const AbilityId id : {AbilityId::AetherPulse, AbilityId::ScatterShot}) {
        const SkillDef& shot = game::abilityDef(id);
        CHECK(pose(id, shot.impact - 0.08f).chestYaw < -0.2f);
        CHECK(std::abs(pose(id, shot.impact).chestYaw) < 0.12f);
        CHECK(std::abs(pose(id, shot.impact).riflePitch) < 0.12f);
        CHECK(pose(id, shot.impact + 0.08f).chestYaw > 0.35f);
        CHECK(pose(id, shot.impact).rifleGrip);
    }
    const SkillDef& mine = game::abilityDef(AbilityId::PowderMine);
    CHECK(pose(mine.id, mine.motion.start).chestYaw > 0.5f);
    CHECK(pose(mine.id, mine.impact).chestYaw < -0.55f);
    CHECK(pose(mine.id, mine.impact).drop > 0.4f);
    const SkillDef& hook = game::abilityDef(AbilityId::GrappleHook);
    for (const float side : {-1.0f, 1.0f}) {
        CHECK(pose(hook.id, 0.07f, side).chestYaw > 0.6f);
        CHECK(pose(hook.id, 0.15f, side).chestYaw < -0.4f);
    }
    const SkillDef& strike = game::abilityDef(AbilityId::AirStrike);
    CHECK(pose(strike.id, strike.impact).riflePitch > 0.9f);
    const game::SkillPose command = pose(strike.id, strike.recovery + 0.02f);
    CHECK(!command.rifleGrip);
    CHECK(command.leftWeight > 0.9f);
}

TEST("Schuetze: beim Aufladen des Aetherpulses bleiben die Beine frei zum Gehen") {
    const SkillDef& pulse = game::abilityDef(AbilityId::AetherPulse);
    CHECK(pulse.charge.walk > 0);
    CHECK_NEAR(game::skillPose(pulse.id, pulse.charge.at, 1.0f).legOverride, 0, 1e-4);
    CHECK(game::skillPose(pulse.id, (pulse.motion.start + pulse.motion.end) * 0.5f, 1.0f).legOverride > 0.9f);
}

namespace {
/** A hero in the air with one enemy far below, behind and beside the crosshair. */
void liftAbove(AbilityWorld& w, float height, float ahead) {
    w.sim->setCriticalHits(false);
    w.bringFoe(ahead);
    w.player().ability = {};
    w.player().anim.pos.y += height;
    w.player().anim.airborne = true;
    w.player().anim.vertVel = 0;
}
}  // namespace

TEST("Luftkampf: der Grundangriff jeder Klasse trifft einen Gegner weit unter dem Helden, auch senkrecht darunter und hinter dem Fadenkreuz") {
    for (int c = 0; c < int(ClassId::Count); ++c)
        for (const float ahead : {0.4f, 5.0f, -5.0f}) {
            AbilityWorld w{ClassId(c)};
            liftAbove(w, 11.0f, ahead);
            game::PlayerInput attack;
            attack.attack = true, attack.jumpHeld = true;
            attack.aim = AHEAD;
            w.run(1.2f, attack, TICK, [&] { w.holdFoe(); });
            if (healthLost(w) <= 0) std::printf("        Klasse %d trifft nicht bei %.1f m, Hoehe %.1f, Ziel %d\n", c, double(ahead), double(w.player().anim.pos.y - w.start.y), w.player().aimTarget);
            CHECK(healthLost(w) > 0);
        }
}

TEST("Luftkampf: Faehigkeiten mit Ziel treffen den Gegner elf Meter unter dem Helden") {
    forEachAbility([&](ClassId cls, int slot, const SkillDef& sk) {
        if (sk.damage <= 0 || sk.guardTime > 0 || sk.targeting != game::Targeting::SoftEnemy) return;
        AbilityWorld w(cls);
        liftAbove(w, 11.0f, 3.0f);
        const game::Actor* below = w.sim->aimAssist(w.player(), AHEAD, sk.range, false);
        CHECK(below && below->id == w.enemy);
        CHECK(w.sim->useSkill(w.player(), slot, w.enemy));
        w.run(sk.length + 2.0f, {}, TICK, [&] { w.holdFoe(); });
        if (healthLost(w) <= 0) std::printf("        %s trifft nicht nach unten\n", sk.key);
        CHECK(healthLost(w) > 0);
    });
}

TEST("Luftkampf: ein Schuss ohne Ziel fliegt dorthin, wohin der fliegende Held blickt") {
    AbilityWorld w(ClassId::Schuetze);
    liftAbove(w, 8.0f, -30.0f);
    game::PlayerInput attack;
    attack.attack = true, attack.jumpHeld = true, attack.aim = AHEAD, attack.aimRise = -1.0f;
    w.run(0.25f, attack);
    CHECK(!w.sim->projectiles().empty());
    for (const auto& shot : w.sim->projectiles()) CHECK_NEAR(shot.climb, -1.0f, 1e-3f);
}

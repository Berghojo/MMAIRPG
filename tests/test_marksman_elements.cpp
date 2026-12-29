#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::AbilityBuild;
using game::ClassId;

namespace {
constexpr float TICK = 1.0f / 60;
constexpr float STURDY = 50000;
constexpr int PULSE = 0, MINE = 1, SCATTER = 2;
constexpr float FURTHER_BURST = 1.15f;
constexpr int WIND = 3, POISON = 4, EARTH = 5;

struct Range {
    Heightfield hf;
    std::unique_ptr<game::WorldSim> sim;
    Vec3 start;
    std::vector<int> foes;

    Range() {
        hf.seed = 1337;
        sim = std::make_unique<game::WorldSim>(hf, 1, [](float, float, float, std::vector<Collider>&) {});
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", sim->findSpawn(0, 0), ClassId::Schuetze);
        sim->update(TICK, {});
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 1;
        sim->update(TICK, {});
        sim->enemyGroupsTarget = 0;
        std::vector<game::Actor>& all = sim->actors();
        for (const game::Actor& a : all)
            if (a.faction == game::Faction::Hostile && a.kind != game::EnemyKind::Brute && foes.size() < 3) foes.push_back(a.id);
        std::erase_if(all, [&](const game::Actor& a) { return a.faction == game::Faction::Hostile && std::find(foes.begin(), foes.end(), a.id) == foes.end(); });
        CHECK_EQ(int(foes.size()), 3);
        start = player().anim.pos;
        player().anim.yaw = PI;
        for (size_t k = 0; k < foes.size(); ++k) place(int(k), 40.0f + 10.0f * float(k), 30);
    }
    game::Actor& player() { return sim->player(); }
    game::Actor& foe(int k) { return *sim->find(foes[size_t(k)]); }
    void place(int k, float ahead, float aside = 0) {
        const Vec2 at{start.x + aside, start.z - ahead};
        game::Actor& a = foe(k);
        a.anim.pos = {at.x, hf.height(at.x, at.y), at.y};
        a.hp = a.maxHp = STURDY;
        a.attackCooldown = 100;
    }
    void learn(std::initializer_list<std::pair<const char*, AbilityBuild>> builds) {
        game::EvolutionProgress progress;
        for (const auto& [id, build] : builds) progress.builds[id] = build;
        sim->adoptEvolution(progress);
    }
    void run(float seconds) {
        for (int i = 0; i < int(std::lround(seconds / TICK)); ++i) {
            player().regenDelay = 100;
            player().anim.pos = start;
            player().anim.velocity = {};
            player().dashTime = 0;
            for (const int id : foes)
                if (game::Actor* a = sim->find(id); a && a->alive()) a->attackCooldown = 100, a->fx.stunTime = std::max(a->fx.stunTime, 0.1f), a->regenDelay = 100;
            sim->update(TICK, {});
        }
    }
    void cast(int slot, int k, float seconds = 1.2f) {
        player().cooldown = {};
        player().drained = {};
        player().ability = {};
        player().anim.action = game::Action::None;
        player().anim.yaw = PI;
        CHECK(sim->useSkill(player(), slot, foes[size_t(k)]));
        run(seconds);
    }
    float harmed(int k) { return STURDY - foe(k).hp; }
    void mendFoes() {
        for (int k = 0; k < 3; ++k) foe(k).hp = STURDY;
    }
};

AbilityBuild path(int direction, int rank) { return AbilityBuild{}.with(direction, rank); }
}  // namespace

TEST("Entwicklung Schuetze: jeder weitere Treffer auf die Beute macht den naechsten staerker") {
    Range r;
    r.learn({{"aether_pulse", path(WIND, 1)}});
    r.place(0, 8);
    std::vector<float> dealt;
    for (int shot = 0; shot < 4; ++shot) {
        r.mendFoes();
        r.cast(PULSE, 0);
        dealt.push_back(r.harmed(0));
    }
    CHECK_EQ(r.player().fx.preyBody, r.foes[0]);
    CHECK_EQ(r.player().fx.preySteps, 3);
    CHECK(dealt[0] > 0);
    CHECK(dealt[3] > dealt[2] && dealt[2] > dealt[1]);
}

TEST("Entwicklung Schuetze: die Beute geht verloren, wenn man sie liegen laesst") {
    Range r;
    r.learn({{"aether_pulse", path(WIND, 1)}});
    r.place(0, 8);
    r.cast(PULSE, 0);
    r.cast(PULSE, 0);
    CHECK_EQ(r.player().fx.preySteps, 1);
    r.run(5.5f);
    CHECK_EQ(r.player().fx.preySteps, 0);
    CHECK_EQ(r.player().fx.preyBody, 0);

    r.cast(PULSE, 0);
    r.cast(PULSE, 0);
    r.place(0, 40, 30);
    r.place(1, 8);
    r.cast(PULSE, 1);
    CHECK_EQ(r.player().fx.preyBody, r.foes[0]);
    r.run(2.5f);
    r.cast(PULSE, 1);
    CHECK_EQ(r.player().fx.preyBody, r.foes[1]);
    CHECK_EQ(r.player().fx.preySteps, 0);
}

TEST("Entwicklung Schuetze: stirbt die Beute, geht die halbe Stufenzahl auf die naechste ueber") {
    Range r;
    r.learn({{"aether_pulse", path(WIND, 1)}});
    r.place(0, 8);
    r.cast(PULSE, 0);
    r.player().fx.preySteps = 8;
    r.foe(0).hp = 1;
    r.cast(PULSE, 0);
    CHECK(!r.foe(0).alive());
    CHECK_EQ(r.player().fx.preyBody, 0);
    CHECK_EQ(r.player().fx.preySteps, 4);
    r.place(1, 8);
    r.cast(PULSE, 1);
    CHECK_EQ(r.player().fx.preyBody, r.foes[1]);
    CHECK_EQ(r.player().fx.preySteps, 4);
}

TEST("Entwicklung Schuetze: bei zehn Stufen faellt der Wind in die Beute und es bleiben fuenf") {
    Range r;
    r.learn({{"aether_pulse", path(WIND, 2)}});
    r.place(0, 8);
    r.cast(PULSE, 0);
    r.place(1, 9.5f, 2);
    r.player().fx.preySteps = game::MAX_PREY - 1;
    r.mendFoes();
    r.cast(PULSE, 0);
    CHECK_EQ(r.player().fx.preySteps, game::MAX_PREY / 2);
    CHECK(r.harmed(1) > 0);
}

TEST("Entwicklung Schuetze: Gift schadet beim Laufen weit mehr als im Stehen") {
    Range r;
    r.learn({{"aether_pulse", path(POISON, 1)}});
    r.place(0, 8);
    r.cast(PULSE, 0, 0.8f);
    CHECK_EQ(r.foe(0).fx.toxinDoses, 1);
    r.mendFoes();
    r.run(2);
    const float standing = r.harmed(0);
    r.mendFoes();
    float side = 1;
    for (int i = 0; i < 120; ++i) {
        r.foe(0).anim.pos.x += side * 4 * TICK;
        if (i % 30 == 29) side = -side;
        r.run(TICK);
    }
    CHECK(standing > 0);
    CHECK(r.harmed(0) > 2 * standing);
}

TEST("Entwicklung Schuetze: Gift staerkt sich nur bis zur dritten Dosis und zaehlt Spruenge als drei Meter") {
    Range r;
    r.learn({{"aether_pulse", path(POISON, 1)}});
    r.place(0, 8);
    for (int shot = 0; shot < 5; ++shot) r.cast(PULSE, 0);
    CHECK_EQ(r.foe(0).fx.toxinDoses, game::MAX_TOXIN_DOSES);
    r.foe(0).fx.toxinSpent = 0;
    r.foe(0).anim.pos.x += 10;
    r.run(TICK);
    CHECK_NEAR(r.foe(0).fx.toxinSpent, 3.0f, 0.2f);
    r.run(10);
    CHECK(r.foe(0).fx.toxinTime <= 0);
}

TEST("Entwicklung Schuetze: nach zwoelf Metern Weg bricht das Gift auf die Umgebung aus") {
    Range r;
    r.learn({{"aether_pulse", path(POISON, 2)}});
    r.place(0, 8);
    r.cast(PULSE, 0, 0.8f);
    r.place(1, 8, 2);
    r.foe(0).fx.toxinSpent = game::TOXIN_SPENT_METRES;
    r.mendFoes();
    r.run(0.1f);
    CHECK(r.harmed(1) > 0);
    CHECK_EQ(r.foe(1).fx.toxinDoses, 0);
}

TEST("Entwicklung Schuetze: erst eine andere Faehigkeit laesst Erschuetterte bersten") {
    Range r;
    r.learn({{"aether_pulse", path(EARTH, 1)}});
    r.place(0, 6);
    r.cast(PULSE, 0);
    r.place(1, 4.5f, 2.5f);
    r.mendFoes();
    r.cast(PULSE, 0);
    CHECK_EQ(r.harmed(1), 0.0f);
    CHECK(r.foe(0).fx.quakeTime > 0);
    r.cast(SCATTER, 0);
    CHECK(r.harmed(1) > 0);
    CHECK(r.foe(0).fx.quakeTime <= 0);
    CHECK(r.foe(1).fx.quakeTime <= 0);
}

TEST("Entwicklung Schuetze: jedes weitere Bersten derselben Faehigkeit ist staerker") {
    Range r;
    r.learn({{"aether_pulse", path(EARTH, 1)}});
    r.place(0, 6);
    r.cast(PULSE, 0);
    const float harm = r.foe(0).fx.quakeDamage;
    CHECK(harm > 0);
    r.place(2, 40, 30);
    r.place(1, 6, 1.0f);
    for (const int k : {0, 1}) {
        game::SkillEffects& fx = r.foe(k).fx;
        fx = r.foe(0).fx;
        fx.quakeTime = 5, fx.quakeRadius = 0.1f, fx.quakeDue = true, fx.quakeSetOffBy = SCATTER;
    }
    r.mendFoes();
    r.run(TICK);
    CHECK_NEAR(r.harmed(0) + r.harmed(1), harm * (1.0f + FURTHER_BURST), harm * 0.05f);
}

TEST("Entwicklung Schuetze: der Knall der Mine erschuettert und ein Puls laesst alle bersten") {
    Range r;
    r.learn({{"powder_mine", path(EARTH, 1)}});
    r.place(0, 1.5f);
    r.cast(MINE, 0, 2.0f);
    CHECK(r.foe(0).fx.quakeTime > 0);
    r.place(0, 6);
    r.place(1, 6, 2);
    r.mendFoes();
    r.cast(PULSE, 0);
    CHECK(r.harmed(1) > 0);
}

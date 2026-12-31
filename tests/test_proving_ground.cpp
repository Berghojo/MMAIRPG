#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "game/sim/proving_ground.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float TICK = 1.0f / 60.0f;

struct Fight {
    ProvingGround field;
    FightMeter meter;
    float suffered = 0;
    int blows = 0;

    explicit Fight(ClassId cls, MapId home = MapId::Innenstadt, uint32_t seed = 5) : field(home, {.name = "Held", .cls = cls}, seed) {}
    WorldSim& sim() { return field.sim(); }
    void step(bool heals) {
        Actor& hero = sim().player();
        const float before = hero.hp;
        field.districts().advance(TICK);
        sim().update(TICK, hero.alive() ? sim().botIntent(hero, TICK) : Intent{});
        const float lost = before - sim().player().hp;
        if (lost > 0.5f) suffered += lost, ++blows;
        if (heals && sim().player().alive()) sim().player().hp = sim().player().maxHp;
        meter.watch(sim(), TICK);
    }
    bool titanFights() { return sim().colossusFights() && sim().colossus().rising <= 0; }
    void callTitan() {
        field.districts().enterPhase(field.plan().id, DistrictPhase::Encounter);
        for (float t = 0; t < COLOSSAL_RISE_SECONDS + 1 && !titanFights(); t += TICK) field.districts().advance(TICK), sim().update(TICK, {});
    }
};

void report(const std::string& name, Fight& f) {
    const float seconds = std::max(f.meter.seconds(), 0.1f), life = f.sim().player().maxHp;
    std::printf("MESSUNG %-34s %5.0f s | Angriffe/s %4.2f | zugleich %4.1f, hoechstens %2d | Boden bedeckt %3.0f%% | in Gefahr %3.0f%% | Ruhe %3.0f%% | Verlust %4.0f%% Leben/min, %3.0f Treffer/min\n", name.c_str(),
                double(seconds), double(f.meter.attacksPerSecond()), double(f.meter.meanAttackers()), f.meter.mostAttackers(), double(100 * f.meter.coveredFloor()), double(100 * f.meter.inDanger()),
                double(100 * f.meter.calm()), double(100 * f.suffered / life / seconds * 60), double(60 * float(f.blows) / seconds));
}

float duel(ClassId hero, ClassId rival, uint32_t seed, float& left) {
    Fight f(hero, MapId::Innenstadt, seed);
    f.sim().callRivals(rival, 1);
    float t = 0;
    for (; t < 120 && f.sim().player().alive() && f.sim().rivalsStanding() > 0; t += TICK) f.step(false);
    left = f.sim().player().alive() ? f.sim().player().hp / f.sim().player().maxHp : 0.0f;
    return t;
}
}  // namespace

TEST("Leere Arena: ein Titan erscheint auf freiem Feld, greift an und laesst sich verwunden") {
    for (int m = 0; m < MAP_COUNT; ++m) {
        if (!districtCatalog().of(MapId(m))) continue;
        Fight f(ClassId::Ronin, MapId(m));
        f.callTitan();
        CHECK(f.titanFights());
        for (float t = 0; t < 60; t += TICK) f.step(true);
        CHECK(f.meter.attacksPerSecond() > 0);
        CHECK_NEAR(f.sim().colossus().footing, ProvingGround::HEIGHT, 0.1f);
        CHECK(std::abs(f.sim().player().anim.pos.y - ProvingGround::HEIGHT) < 30);
    }
}

TEST("Leere Arena: ein gegnerischer Held kaempft mit seinen Faehigkeiten, und einer von beiden faellt") {
    for (int c = 0; c < int(ClassId::Count); ++c) {
        Fight f(ClassId::Ronin);
        CHECK_EQ(f.sim().callRivals(ClassId(c), 1), 1);
        bool cast = false;
        for (float t = 0; t < 120 && f.sim().player().alive() && f.sim().rivalsStanding() > 0; t += TICK) {
            f.step(false);
            for (const Actor& a : f.sim().actors()) cast |= a.rival && a.ability.active();
        }
        CHECK(cast);
        CHECK(!f.sim().player().alive() || f.sim().rivalsStanding() == 0);
    }
}

TEST("Leere Arena: begrenzte Angreifer wechseln sich ab, die anderen warten") {
    Fight f(ClassId::Ronin);
    f.sim().setFightRules({.attackers = 2, .gap = 0.4f});
    f.sim().setTrialRules({.faction = -1, .size = 1, .waves = false});
    f.sim().enterTrial();
    f.sim().callHorde();
    for (float t = 0; t < 20; t += TICK) f.step(true);
    CHECK(f.meter.mostAttackers() <= 2);
    CHECK(f.meter.attacksPerSecond() > 0.2f);
}

TEST("Leere Arena: Messprotokoll der Probekaempfe (nur mit MM_FIGHT_PROBE=<horde|titan|duell>)") {
    const char* wanted = std::getenv("MM_FIGHT_PROBE");
    if (!wanted) return;
    const std::string kind = wanted;
    const FightRules now{}, turns{.attackers = 3, .gap = 0.5f, .titanRest = 2.0f};
    for (const FightRules& rules : {now, turns}) {
        const std::string with = rules.attackers ? " abwechselnd" : " wie jetzt";
        if (kind == "horde")
            for (int size = 0; size < 3; ++size) {
                Fight f(ClassId::Ronin);
                f.sim().setFightRules(rules);
                f.sim().setTrialRules({.faction = -1, .size = size, .waves = false});
                f.sim().enterTrial();
                f.sim().callHorde();
                for (float t = 0; t < 90 && f.sim().trial().left() > 0; t += TICK) f.step(true);
                report(std::to_string(HORDE_SIZES[size_t(size)]) + " Gegner" + with, f);
            }
        if (kind == "titan")
            for (int m = 0; m < MAP_COUNT; ++m) {
                if (!districtCatalog().of(MapId(m))) continue;
                Fight f(ClassId::Ronin, MapId(m));
                f.sim().setFightRules(rules);
                f.callTitan();
                for (float t = 0; t < 120 && f.titanFights(); t += TICK) f.step(true);
                report(std::string("Titan ") + mapInfo(MapId(m)).key + with, f);
            }
    }
    if (kind != "duell") return;
    for (int a = 0; a < int(ClassId::Count); ++a)
        for (int b = 0; b < int(ClassId::Count); ++b) {
            int won = 0;
            float seconds = 0;
            constexpr int BOUTS = 10;
            for (int k = 0; k < BOUTS; ++k) {
                float left = 0;
                seconds += duel(ClassId(a), ClassId(b), uint32_t(3 + k), left) / float(BOUTS);
                won += left > 0 ? 1 : 0;
            }
            std::printf("MESSUNG %s gegen %s: %.1f s, gewinnt %d von %d\n", classDef(ClassId(a)).name, classDef(ClassId(b)).name, double(seconds), won, BOUTS);
        }
}

TEST("Leere Arena: wer im Flug kaempft, stuerzt auf Gegner hinab und faellt nie durch den Boden") {
    constexpr float FIGHTING_HEIGHT = 8.0f;
    std::array<float, size_t(ClassId::Count)> dealt{};
    for (int k = 0; k < 3 * int(ClassId::Count); ++k) {
        const int c = k % int(ClassId::Count);
        Fight f(ClassId(c), MapId::Innenstadt, uint32_t(5 + k));
        f.sim().setTrialRules({.faction = -1, .size = 2, .waves = false});
        f.sim().enterTrial();
        f.sim().callHorde();
        float lowest = 1e9f;
        for (float t = 0; t < 20; t += TICK) {
            Actor& hero = f.sim().player();
            hero.hp = hero.maxHp;
            Intent in = f.sim().botIntent(hero, TICK);
            in.jump = !hero.anim.airborne, in.jumpHeld = hero.anim.pos.y - ProvingGround::HEIGHT < FIGHTING_HEIGHT;
            f.field.districts().advance(TICK);
            f.sim().update(TICK, in);
            for (const CombatEvent& e : f.sim().events()) dealt[size_t(c)] += e.type == CombatEvent::Hit && e.attacker == f.sim().player().id ? e.damage : 0.0f;
            const CharacterState& s = f.sim().player().anim;
            lowest = std::min(lowest, s.pos.y);
        }
        CHECK(lowest > ProvingGround::HEIGHT - 0.5f);
    }
    for (const float harm : dealt) CHECK(harm > 0);
}

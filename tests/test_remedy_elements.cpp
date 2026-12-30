#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/training_arena.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60;
constexpr int WATER = 3, NATURE = 4, WIND = 5;
constexpr int PULSE = 0, INFUSION = 1, BEACON = 2, WARD = 3;

const Heightfield& meadow() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

struct FieldHospital {
    TrainingArena arena{meadow(), [](float, float, float, std::vector<Collider>&) {}, ClassId::Feldscher, Sex::Female, {{0, 0}, 0}};
    int ally = 0;
    std::vector<int> foes;

    FieldHospital(std::initializer_list<std::pair<int, AbilityBuild>> builds) {
        arena.start(PULSE, {});
        EvolutionProgress evolution;
        for (const auto& [slot, build] : builds) evolution.builds[abilityLibrary().find(classDef(ClassId::Feldscher).skills[size_t(slot)].id)->id] = build;
        sim().adoptEvolution(evolution);
        for (Actor& a : sim().actors()) {
            a.fx = {};
            if (a.faction != Faction::Player) foes.push_back(a.id);
            else if (a.id != medic().id) ally = a.id;
        }
        ready();
    }
    WorldSim& sim() { return arena.sim(); }
    Actor& medic() { return arena.performer(); }
    Actor& friendly() { return *sim().find(ally); }
    void ready() {
        Actor& m = medic();
        m.ability = {};
        m.anim.action = Action::None;
        m.cooldown = {}, m.drained = {}, m.pause = {};
        m.energy = m.maxEnergy;
    }
    bool cast(int slot, int target = 0) {
        ready();
        return sim().useSkill(medic(), slot, target);
    }
    int run(float seconds, BodyFlourish watched = BodyFlourish::LifeSteal) {
        int seen = 0;
        for (float t = 0; t < seconds; t += FRAME) {
            for (Actor& a : sim().actors()) a.regenDelay = 1000;
            sim().update(FRAME, {});
            for (const CombatEvent& e : sim().events()) seen += e.type == CombatEvent::Flourish && BodyFlourish(e.step) == watched;
        }
        return seen;
    }
    void wound(Actor& a, float amount) {
        a.fx.bleed = amount, a.fx.bleedTime = 1.05f, a.fx.bleedTick = 0, a.fx.bleedBy = foes.front();
    }
    int sporeHosts() {
        return int(std::count_if(foes.begin(), foes.end(), [&](int id) { const Actor* a = sim().find(id); return a && a->alive() && a->fx.spore.active(); }));
    }
    int mushrooms() {
        return int(std::count_if(sim().zones().begin(), sim().zones().end(), [](const AbilityZone& z) { return z.kind == ZoneKind::Mushroom; }));
    }
    void fellEveryFoe() {
        for (const int id : foes) sim().strikeDown(id);
    }
};

AbilityBuild path(int direction, int rank) { return AbilityBuild{}.with(direction, rank); }
}  // namespace

TEST("Entwicklung Feldscher: verlorenes Leben sammelt sich nur neben einem Wasserheiler und verrinnt") {
    FieldHospital dry({{PULSE, path(NATURE, 1)}});
    dry.run(0.1f);
    dry.wound(dry.friendly(), 60);
    dry.run(1.2f);
    CHECK_NEAR(dry.friendly().fx.ebb, 0, 1e-4f);

    FieldHospital wet({{PULSE, path(WATER, 1)}});
    wet.run(0.1f);
    const float before = wet.friendly().hp;
    wet.wound(wet.friendly(), 60);
    wet.run(1.2f);
    CHECK(before > wet.friendly().hp);
    CHECK(wet.friendly().fx.ebb > 0);
    CHECK(wet.friendly().fx.ebb <= before - wet.friendly().hp + 1e-3f);
    wet.run(4.5f);
    CHECK_NEAR(wet.friendly().fx.ebb, 0, 1e-4f);
}

TEST("Entwicklung Feldscher: die Flut bringt einen Anteil zurueck und leert die Erinnerung") {
    const auto gained = [](const AbilityBuild& build) {
        FieldHospital h({{INFUSION, build}});
        h.run(0.1f);
        h.wound(h.friendly(), 80);
        h.run(1.2f);
        const float hurt = h.friendly().hp;
        CHECK(h.cast(INFUSION, h.ally));
        const int tides = h.run(0.7f, BodyFlourish::TideReturned);
        CHECK(build.invested() == 0 ? tides == 0 : tides > 0);
        CHECK_NEAR(h.friendly().fx.ebb, build.invested() == 0 ? h.friendly().fx.ebb : 0.0f, 1e-4f);
        return h.friendly().hp - hurt;
    };
    CHECK(gained(path(WATER, 1)) > gained({}) + 20);
}

TEST("Entwicklung Feldscher: eine grosse Flut loest die Folge aus, eine kleine nicht") {
    const auto shield = [](float lost) {
        FieldHospital h({{INFUSION, path(WATER, 2)}});
        h.run(0.1f);
        h.friendly().fx.ebb = lost, h.friendly().fx.ebbFade = 0;
        CHECK(h.cast(INFUSION, h.ally));
        h.run(0.7f);
        return h.friendly().fx.shield;
    };
    CHECK_NEAR(shield(20), 0, 1e-4f);
    CHECK(shield(200) > 0);
}

TEST("Entwicklung Feldscher: eine Spore springt beim Tod ihres Wirts weiter und verbraucht einen Sprung") {
    FieldHospital h({{PULSE, path(NATURE, 1)}});
    CHECK(h.cast(PULSE));
    h.run(0.6f);
    CHECK_EQ(h.sporeHosts(), 1);
    const auto host = std::find_if(h.foes.begin(), h.foes.end(), [&](int id) { return h.sim().find(id)->fx.spore.active(); });
    CHECK(host != h.foes.end());
    const int first = *host, jumps = h.sim().find(first)->fx.spore.jumps;
    h.sim().strikeDown(first);
    h.run(0.1f);
    CHECK_EQ(h.sporeHosts(), 1);
    for (const int id : h.foes)
        if (const Actor* a = h.sim().find(id); a && a->alive() && a->fx.spore.active()) {
            CHECK(id != first);
            CHECK_EQ(a->fx.spore.jumps, jumps - 1);
        }
}

TEST("Entwicklung Feldscher: ohne Gegner in der Naehe sprosst ein Heilpilz, den der Verwundete isst") {
    FieldHospital h({{INFUSION, path(NATURE, 1)}});
    h.fellEveryFoe();
    h.friendly().hp = h.friendly().maxHp * 0.3f;
    CHECK(h.cast(INFUSION, h.ally));
    h.run(0.65f);
    CHECK_EQ(h.mushrooms(), 1);
    const float before = h.friendly().hp;
    CHECK_EQ(h.run(1.0f, BodyFlourish::MushroomEaten), 1);
    CHECK_EQ(h.mushrooms(), 0);
    CHECK(h.friendly().hp > before + 25);
}

TEST("Entwicklung Feldscher: je Held stehen hoechstens sechs Heilpilze") {
    FieldHospital h({{BEACON, path(NATURE, 1)}});
    h.fellEveryFoe();
    for (int use = 0; use < 4; ++use) {
        for (Actor& a : h.sim().actors())
            if (a.faction == Faction::Player) a.hp = a.maxHp;
        CHECK(h.cast(BEACON));
        h.run(4.0f);
        CHECK(h.mushrooms() <= MOST_MUSHROOMS);
    }
    CHECK(h.mushrooms() >= 4);
}

TEST("Entwicklung Feldscher: drei verschiedene Faehigkeiten rufen den Heilsturm, eine Wiederholung beginnt neu") {
    const AbilityBuild gale = path(WIND, 1);
    FieldHospital h({{PULSE, gale}, {INFUSION, gale}, {WARD, gale}});
    CHECK(h.cast(PULSE));
    h.run(0.6f);
    CHECK(h.cast(INFUSION, h.ally));
    CHECK_EQ(h.medic().fx.breezeLinks, 2);
    h.run(0.8f);
    CHECK(h.cast(INFUSION, h.ally));
    CHECK_EQ(h.medic().fx.breezeLinks, 1);
    h.run(0.8f);
    CHECK(h.cast(PULSE));
    CHECK_EQ(h.medic().fx.breezeLinks, 2);
    h.run(0.6f);
    h.friendly().hp = h.friendly().maxHp * 0.3f;
    CHECK(h.cast(WARD));
    CHECK_EQ(h.medic().fx.breezeLinks, 0);
    const std::vector<CombatEvent>& events = h.sim().events();
    CHECK_EQ(std::count_if(events.begin(), events.end(), [](const CombatEvent& e) { return e.type == CombatEvent::Flourish && BodyFlourish(e.step) == BodyFlourish::Zephyr; }), 1);
}

TEST("Entwicklung Feldscher: die Windkette verfliegt nach acht Sekunden") {
    const AbilityBuild gale = path(WIND, 1);
    FieldHospital h({{PULSE, gale}, {INFUSION, gale}, {WARD, gale}});
    CHECK(h.cast(PULSE));
    h.run(4.0f);
    CHECK(h.cast(INFUSION, h.ally));
    CHECK_EQ(h.medic().fx.breezeLinks, 2);
    h.run(8.3f);
    CHECK_EQ(h.medic().fx.breezeLinks, 0);
    CHECK(h.cast(WARD));
    CHECK_EQ(h.medic().fx.breezeLinks, 1);
}

TEST("Entwicklung Feldscher: der Heilsturm der Barriere trifft alle Gegner ringsum") {
    const auto after = [](const AbilityBuild& gale) {
        FieldHospital h({{PULSE, gale}, {INFUSION, gale}, {WARD, gale}});
        CHECK(h.cast(PULSE));
        h.run(0.6f);
        CHECK(h.cast(INFUSION, h.ally));
        h.run(0.8f);
        float foes = 0;
        for (const int id : h.foes) foes += h.sim().find(id)->hp;
        CHECK(h.cast(WARD));
        h.run(0.2f);
        for (const int id : h.foes) foes -= h.sim().find(id)->hp;
        return foes;
    };
    const auto storm = after(path(WIND, 1)), calm = after({});
    CHECK(storm > calm + 30);
}

TEST("Entwicklung Feldscher: jede Faehigkeit bricht den Heilsturm auf ihre eigene Weise los") {
    const AbilityBuild gale = path(WIND, 1);
    FieldHospital h({{PULSE, gale}, {INFUSION, gale}, {WARD, gale}});
    CHECK(h.cast(WARD));
    h.run(0.8f);
    CHECK(h.cast(PULSE));
    h.run(0.8f);
    h.friendly().hp = h.friendly().maxHp * 0.2f;
    const float shield = h.friendly().fx.shield;
    CHECK(h.cast(INFUSION, h.ally));
    CHECK(h.friendly().fx.shield > shield + 30);
}

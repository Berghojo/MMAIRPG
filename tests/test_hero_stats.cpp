#include "game/sim/hero_stats.hpp"

#include "game/content/items.hpp"
#include "game/sim/training_arena.hpp"
#include "tests/test.hpp"

using namespace mm;
using game::Actor;
using game::HeroStat;
using game::SkillEffects;
using game::StatValue;

namespace {
StatValue statOf(const Actor& hero, HeroStat stat) { return game::heroStats(hero)[size_t(stat)]; }

Actor heroWith(const char* effects) {
    Actor hero;
    CHECK(game::parseEffects(effects, hero.maxHp, hero.fx));
    return hero;
}

struct Volley {
    int hits = 0, criticals = 0;
    float plain = 0, critical = 0;
};

Volley shootForMinutes(bool lucky, int minutes) {
    const Heightfield ground = game::levelTrainingGround();
    game::TrainingArena arena(ground, [](float, float, float, std::vector<Collider>&) {}, game::ClassId::Schuetze, game::Sex::Female, {{0, 0}, 0, true});
    arena.sim().setCriticalHits(lucky);
    arena.start(0, {});
    Volley volley;
    for (int i = 0; i < 60 * 60 * minutes; ++i) {
        arena.update(1.0f / 60);
        for (const game::CombatEvent& e : arena.sim().events()) {
            if (e.type != game::CombatEvent::Hit || e.attacker != arena.performer().id) continue;
            ++volley.hits;
            if (e.critical) ++volley.criticals, volley.critical = e.damage;
            else volley.plain = e.damage;
        }
    }
    return volley;
}

float firstHitTaken(game::ClassId cls) {
    const Heightfield ground = game::levelTrainingGround();
    game::WorldSim sim(ground, 7, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 1;
    sim.spawnPlayer("P", {0, 0}, cls);
    for (int i = 0; i < 60 * 60; ++i) {
        for (const game::Actor& a : sim.actors())
            if (a.faction == game::Faction::Hostile && a.alive()) {
                sim.player().anim.pos = a.anim.pos + Vec3{0, 0, 1.5f};
                break;
            }
        sim.update(1.0f / 60, {});
        for (const game::CombatEvent& e : sim.events())
            if (e.type == game::CombatEvent::Hit && e.target == sim.player().id) return e.damage;
    }
    return 0;
}
}  // namespace

TEST("Heldenwerte: ohne Wirkung steht jeder Wert auf seiner Grundlage") {
    for (const StatValue& value : game::heroStats(Actor{})) CHECK(!value.raised() && !value.lowered());
}

TEST("Heldenwerte: jeder Buff hebt genau seinen Wert") {
    const std::pair<const char*, HeroStat> buffs[] = {{"kraft", HeroStat::Attack}, {"dampf", HeroStat::Armor}, {"tempo", HeroStat::Speed}, {"heilung", HeroStat::Healing}};
    for (const auto& [name, raised] : buffs) {
        const auto stats = game::heroStats(heroWith(name));
        for (size_t i = 0; i < game::HERO_STATS; ++i) {
            CHECK_EQ(stats[i].raised(), HeroStat(i) == raised);
            CHECK(!stats[i].lowered());
        }
    }
}

TEST("Heldenwerte: ein Fluch senkt Ruestung, Tempo und Abklingen") {
    const Actor hero = heroWith("fluch");
    for (const HeroStat stat : {HeroStat::Armor, HeroStat::Speed, HeroStat::Recovery}) CHECK(statOf(hero, stat).lowered());
    CHECK(!statOf(hero, HeroStat::Attack).lowered());
}

TEST("Heldenwerte: abgelaufene Wirkungen zaehlen nicht mehr") {
    Actor hero = heroWith("alle,fluch");
    SkillEffects& fx = hero.fx;
    fx.powerTime = fx.guardTime = fx.hasteTime = fx.slowTime = fx.stallTime = fx.surgeTime = 0;
    fx.regenTicks = 0, fx.shield = 0, fx.curse = {};
    for (const StatValue& value : game::heroStats(hero)) CHECK(!value.raised() && !value.lowered());
}

TEST("Heldenwerte: Zahlen stimmen mit der Wirkung ueberein und sind lesbar") {
    const Actor hero = heroWith("kraft,dampf");
    const StatValue attack = statOf(hero, HeroStat::Attack);
    CHECK(attack.base > 0);
    CHECK_NEAR(attack.now / attack.base, 1.0f + hero.fx.power, 1e-4f);
    const StatValue armor = statOf(hero, HeroStat::Armor);
    CHECK_NEAR(game::armorFactor(armor.now), game::armorFactor(armor.base) * (1.0f - hero.fx.guard), 1e-4f);
    CHECK_EQ(game::heroStatText(HeroStat::CritChance, 20), std::string("20 %"));
    CHECK_EQ(game::heroStatText(HeroStat::Speed, 6.6f), std::string("6.6"));
    CHECK_EQ(game::heroStatText(HeroStat::Armor, 48), std::string("48"));
    const Actor charged = heroWith("ladung");
    const StatValue chance = statOf(charged, HeroStat::CritChance), harder = statOf(charged, HeroStat::CritDamage);
    CHECK(chance.raised() && harder.raised());
    CHECK_NEAR(chance.now - chance.base, 20.0f, 1e-3f);
    CHECK_NEAR(harder.now - harder.base, 40.0f, 1e-3f);
    SkillEffects none;
    CHECK(!game::parseEffects("quatsch", 100, none));
}

TEST("Heldenwerte: kritische Treffer fallen so oft und so hart wie angegeben") {
    const game::ClassDef& cls = game::classDef(game::ClassId::Schuetze);
    const Volley volley = shootForMinutes(true, 10);
    CHECK(volley.hits > 150);
    CHECK_NEAR(float(volley.criticals) / float(volley.hits), cls.critChance, 0.08f);
    CHECK_NEAR(volley.critical / volley.plain, cls.critDamage, 1e-3f);
    CHECK_EQ(shootForMinutes(false, 2).criticals, 0);
}

TEST("Heldenwerte: Ruestung mindert Treffer im Verhaeltnis ihrer Werte") {
    const float tank = firstHitTaken(game::ClassId::Bollwerk), rifle = firstHitTaken(game::ClassId::Schuetze);
    CHECK(tank > 0 && rifle > 0);
    CHECK_NEAR(tank / rifle, game::armorFactor(game::classDef(game::ClassId::Bollwerk).armor) / game::armorFactor(game::classDef(game::ClassId::Schuetze).armor), 1e-3f);
}

TEST("Heldenwerte: Knoten der Netze heben die Grundlage, im Kampf wie in der Anzeige") {
    const Heightfield ground = game::levelTrainingGround();
    game::WorldSim sim(ground, 3, [](float, float, float, std::vector<Collider>&) {});
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("P", {0, 0}, game::ClassId::Klinge);
    const auto before = game::heroStats(sim.player());
    game::EvolutionProgress progress;
    for (const auto& a : game::abilityLibrary().abilities) progress.builds[a->id].nodes.set();
    sim.adoptEvolution(progress);
    const auto after = game::heroStats(sim.player());
    for (const game::HeroStat stat : {game::HeroStat::Attack, game::HeroStat::Armor, game::HeroStat::CritChance, game::HeroStat::CritDamage, game::HeroStat::Healing, game::HeroStat::Speed, game::HeroStat::Recovery}) {
        CHECK(after[size_t(stat)].base > before[size_t(stat)].base);
        CHECK(!after[size_t(stat)].raised() && !after[size_t(stat)].lowered());
    }
    CHECK_NEAR(game::critChanceOf(sim.player()) * 100, after[size_t(game::HeroStat::CritChance)].base, 1e-3f);
    sim.player().hp = 50;
    sim.player().regenDelay = 1000;
    for (int i = 0; i < 60; ++i) sim.update(1.0f / 60, {});
    CHECK_NEAR(sim.player().hp, 50 + after[size_t(game::HeroStat::Healing)].base, 0.05f);
    sim.swapPlayerClass(game::ClassId::Schuetze);
    CHECK(sim.player().boosts == progress.boosts(game::ClassId::Schuetze));
}

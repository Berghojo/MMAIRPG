#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/sim/ability_composer.hpp"
#include "game/sim/skill_points.hpp"
#include "game/sim/training_arena.hpp"
#include "game/sim/world_sim.hpp"
#include "game/ui/evolution_menu.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60, STURDY = 100000.0f, NEVER = 1000.0f;
constexpr int WIND = 3, RIDER = 0, WHIRLS = 1, BLADES = 2;
constexpr int GREAT_ARC = 0, STEAM_MOON = 1, IRON_STANCE = 2, CLOUD_PATH = 3, SKY_SEAL = 4;

int nodeAt(int way, int tier) { return webNode(WIND * SPOKES_PER_DIRECTION + way, tier - 1); }
AbilityBuild only(int way, int tier) { return AbilityBuild{}.withNode(nodeAt(way, tier)); }
const AbilityDefinition& roninSkill(int slot) { return *abilityLibrary().find(classDef(ClassId::Ronin).skills[size_t(slot)].id); }

AbilityBuild chosen(const std::array<int, EVOLUTION_RINGS>& ways) {
    AbilityBuild build;
    for (int ring = 0; ring < EVOLUTION_RINGS; ++ring) build = build.withNode(nodeAt(ways[size_t(ring)], ring + 1));
    return build;
}

void forEachTieredPath(const std::function<void(const AbilityDefinition&, int)>& visit) {
    for (const auto& a : abilityLibrary().abilities)
        for (int d = 0; d < a->paths; ++d)
            if (a->directions[size_t(d)].tiered) visit(*a, d);
}

const Heightfield& plain() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

struct Field {
    std::unique_ptr<WorldSim> sim = std::make_unique<WorldSim>(plain(), 1, [](float, float, float, std::vector<Collider>&) {});

    Field() {
        sim->setCriticalHits(false);
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, ClassId::Ronin);
        hero().anim.yaw = 0;
    }
    Actor& hero() { return sim->player(); }
    float lost(int id) { return STURDY - sim->find(id)->hp; }
    void learn(int slot, const AbilityBuild& build) {
        EvolutionProgress evolution = sim->progress().evolution;
        evolution.builds[roninSkill(slot).id] = build;
        sim->adoptEvolution(evolution);
    }
    int foe(float ahead, float aside = 0) {
        const int id = sim->addExternal("Ziel", {aside, ahead}, STURDY, 0.01f);
        Actor& a = *sim->find(id);
        a.faction = Faction::Hostile;
        a.hp = a.maxHp = STURDY;
        a.anim.pos = {aside, plain().height(aside, ahead), ahead};
        return id;
    }
    void run(float seconds, const std::function<void()>& each = [] {}) {
        for (int i = 0; i < int(std::lround(seconds / FRAME)); ++i) {
            for (Actor& a : sim->actors()) a.regenDelay = NEVER, a.attackCooldown = NEVER;
            sim->update(FRAME, {});
            each();
        }
    }
    void cast(int slot, int target, float seconds, const std::function<void()>& each = [] {}) {
        hero().cooldown[size_t(slot)] = 0;
        CHECK(sim->useSkill(hero(), slot, target));
        run(seconds, each);
    }
    const AbilityZone* whirl() const {
        for (const AbilityZone& z : sim->zones())
            if (z.kind == ZoneKind::Vortex) return &z;
        return nullptr;
    }
};
}  // namespace

TEST("Ebenen: jede bietet drei Moeglichkeiten, genau eine davon laesst sich nehmen") {
    int paths = 0;
    forEachTieredPath([&](const AbilityDefinition& a, int d) {
        ++paths;
        AbilityBuild build;
        for (int ring = 0; ring < EVOLUTION_RINGS; ++ring) {
            for (int way = 0; way < SPOKES_PER_DIRECTION; ++way) {
                const int node = webNode(d * SPOKES_PER_DIRECTION + way, ring);
                CHECK(a.opens(build, node));
                if (ring + 1 < EVOLUTION_RINGS) CHECK(!a.opens(build, node + 1));
            }
            const int taken = webNode(d * SPOKES_PER_DIRECTION + ring % SPOKES_PER_DIRECTION, ring);
            build = a.choose(build, taken);
            for (int way = 0; way < SPOKES_PER_DIRECTION; ++way) {
                const int node = webNode(d * SPOKES_PER_DIRECTION + way, ring);
                CHECK(!a.opens(build, node));
                CHECK_EQ(a.swaps(build, node), node != taken);
            }
        }
        CHECK_EQ(build.invested(), EVOLUTION_RINGS);
        CHECK(a.reachable(build));
        CHECK_EQ(a.mastery(build), MASTERY_TIERS);
        for (const EvolutionWay& way : a.directions[size_t(d)].ways) CHECK(!way.name.empty() && !way.text.empty());
    });
    CHECK(paths >= SKILL_SLOTS);
}

TEST("Ebenen: Tauschen kostet nichts und laesst die Ebenen darueber stehen") {
    const SkillPointManager& points = skillPoints();
    EvolutionProgress progress;
    int coins = 0;
    const auto take = [&](int way, int tier) {
        EvolutionRequest q;
        q.cls = ClassId::Ronin, q.slot = GREAT_ARC, q.node = uint8_t(nodeAt(way, tier));
        return points.apply(progress, q, MAX_HERO_LEVEL, coins);
    };
    CHECK(take(RIDER, 2) == EvolutionAnswer::MissingRank);
    for (int tier = 1; tier <= 5; ++tier) CHECK(take(tier % SPOKES_PER_DIRECTION, tier) == EvolutionAnswer::Granted);
    const int spent = points.spentOn(progress, ClassId::Ronin, WIND);
    CHECK(take(WHIRLS, 2) == EvolutionAnswer::Granted);
    CHECK(take(WHIRLS, 2) == EvolutionAnswer::AlreadyOwned);
    const AbilityBuild now = progress.of(roninSkill(GREAT_ARC));
    CHECK_EQ(now.invested(), 5);
    CHECK(now.has(nodeAt(WHIRLS, 2)) && !now.has(nodeAt(BLADES, 2)) && now.has(nodeAt(5 % SPOKES_PER_DIRECTION, 5)));
    CHECK_EQ(points.spentOn(progress, ClassId::Ronin, WIND), spent);
}

TEST("Ebenen: auf Stufe 60 sind alle fuenf Faehigkeiten ganz ausgebaut") {
    const SkillPointManager& points = skillPoints();
    int price = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) price += points.cost(roninSkill(slot), chosen({0, 1, 2, 0, 1, 2, 0, 1, 2}));
    CHECK(price <= points.budget(MAX_HERO_LEVEL));
    CHECK(price > points.budget(MAX_HERO_LEVEL * 3 / 4));
}

TEST("Ebenen: alte Netze behalten je Ebene einen Knoten") {
    EvolutionProgress progress;
    for (int n = WIND * NODES_PER_DIRECTION; n < (WIND + 1) * NODES_PER_DIRECTION; ++n) progress.builds[roninSkill(GREAT_ARC).id].nodes.set(size_t(n));
    progress.paths[size_t(ClassId::Ronin)] = WIND;
    skillPoints().repair(progress, MAX_HERO_LEVEL);
    const AbilityBuild kept = progress.of(roninSkill(GREAT_ARC));
    CHECK_EQ(kept.invested(), EVOLUTION_RINGS);
    CHECK(roninSkill(GREAT_ARC).reachable(kept));
}

TEST("Ebenen: die Richtungen lassen sich frei mischen, jede Schluesselwahl vertraegt sich mit jeder") {
    forEachTieredPath([](const AbilityDefinition& a, int d) {
        std::map<std::string, std::pair<float, int>> replaced;
        for (int k = 0; k < NODES_PER_DIRECTION; ++k)
            for (const ModifierOperation& o : a.node(d * NODES_PER_DIRECTION + k).modifier.operations) {
                const int ring = ringOfNode(d * NODES_PER_DIRECTION + k);
                const std::string what = o.op == ModifierOp::Set ? abilityStats()[size_t(o.stat)].name : o.op == ModifierOp::Reshape ? "motion.mode" : "";
                if (what.empty()) continue;
                const auto [known, fresh] = replaced.emplace(what, std::pair{o.value, ring});
                if (!fresh && known->second.second != ring) std::printf("    %s: '%s' wird auf zwei Ebenen ersetzt\n", a.id.c_str(), what.c_str());
                CHECK(fresh || known->second.second == ring);
            }
        const AbilityComposer composer(a, abilityLibrary().balance);
        for (int code = 0; code < 729; ++code) {
            AbilityBuild build;
            int rest = code;
            for (const int ring : {0, 4, 8, 2, 6}) build = build.withNode(webNode(d * SPOKES_PER_DIRECTION + rest % 3, ring)), rest /= 3;
            for (const int ring : {1, 3, 5, 7}) build = build.withNode(webNode(d * SPOKES_PER_DIRECTION + rest % 3, ring));
            const ComposedAbility whole = composer.compose(build);
            CHECK_EQ(int(whole.trace.size()), EVOLUTION_RINGS + 1);
            CHECK(whole.def.cancel.moveFrom <= whole.def.length);
        }
    });
}

TEST("Ebenen: jeder Ausloeser jeder einzelnen Wahl feuert auf dem Uebungsplatz") {
    forEachTieredPath([](const AbilityDefinition& a, int d) {
        TrainingArena arena(plain(), [](float, float, float, std::vector<Collider>&) {}, ClassId(a.classIndex), Sex::Female, {{0, 0}, 0});
        for (int k = 0; k < NODES_PER_DIRECTION; ++k) {
            const int node = d * NODES_PER_DIRECTION + k;
            if (!a.isKey(node) && !a.isAnswer(node)) continue;
            arena.start(a.slot, AbilityBuild{}.withNode(node));
            arena.rehearse(5, 90, FRAME);
            const SkillDef& def = arena.ability();
            for (int t = 0; t < def.triggerCount; ++t) {
                if (arena.report().triggered[size_t(t)] == 0) std::printf("    %s, %s: %s bleibt stumm\n", a.id.c_str(), a.node(node).name.c_str(), triggerEventName(def.triggers[size_t(t)].on));
                CHECK(arena.report().triggered[size_t(t)] > 0);
            }
        }
    });
}

TEST("Windpfad: die Klinge kehrt zurueck und trifft auf dem Rueckweg noch einmal") {
    const auto hits = [](const AbilityBuild& build) {
        Field f;
        f.learn(GREAT_ARC, build);
        const int foe = f.foe(9);
        f.cast(GREAT_ARC, foe, 4.0f);
        CHECK(f.sim->projectiles().empty());
        return f.lost(foe);
    };
    const float once = hits(only(WHIRLS, 2)), twice = hits(only(BLADES, 1));
    CHECK(once > 0);
    CHECK(twice > once * 1.4f && twice < once * 2.0f);
}

TEST("Windpfad: die heimkehrende Klinge folgt dem Helden") {
    Field f;
    f.learn(GREAT_ARC, only(BLADES, 1));
    const int aside = f.foe(8, 9);
    bool turned = false;
    f.cast(GREAT_ARC, 0, 4.0f, [&] {
        const auto& flying = f.sim->projectiles();
        turned |= std::any_of(flying.begin(), flying.end(), [](const Projectile& p) { return p.homeward; });
        if (turned) f.hero().anim.pos = {14, plain().height(14, 4), 4};
    });
    CHECK(turned);
    CHECK(f.lost(aside) > 0);
}

TEST("Windpfad: ein Hieb schlaegt den Wirbel in Blickrichtung davon") {
    const auto farthest = [](bool strikes) {
        Field f;
        f.learn(GREAT_ARC, only(WHIRLS, 1));
        const int foe = f.foe(5);
        f.cast(GREAT_ARC, foe, 1.4f);
        const AbilityZone* whirl = f.whirl();
        CHECK(whirl != nullptr);
        if (!whirl) return 0.0f;
        const Vec3 from = whirl->pos;
        f.hero().anim.pos = {from.x - 1.5f, from.y, from.z}, f.hero().anim.yaw = PI / 2;
        float way = 0;
        const auto watch = [&] {
            if (const AbilityZone* z = f.whirl()) way = std::max(way, std::hypot(z->pos.x - from.x, z->pos.z - from.z));
        };
        if (strikes) f.cast(IRON_STANCE, 0, 0.1f), f.run(0.1f);
        PlayerInput attack;
        attack.attack = strikes, attack.aim = {1, 0};
        f.run(2.4f);
        f.sim->update(FRAME, attack);
        f.run(0.8f, watch);
        return way;
    };
    CHECK(farthest(true) > 3.0f);
    CHECK(farthest(false) < 0.1f);
}

TEST("Windpfad: die Windhose jagt von allein und zieht Gegner mit") {
    Field f;
    f.learn(CLOUD_PATH, only(WHIRLS, 9));
    const int foe = f.foe(14, 5);
    f.cast(CLOUD_PATH, 0, 1.0f);
    CHECK(f.whirl() != nullptr);
    if (!f.whirl()) return;
    const Vec3 from = f.whirl()->pos;
    f.run(2.5f);
    CHECK(f.whirl() && std::hypot(f.whirl()->pos.x - from.x, f.whirl()->pos.z - from.z) > 2.0f);
    CHECK(f.lost(foe) > 0);
}

TEST("Windpfad: Endloser Sturm behaelt die Haelfte der Boeen, sonst sind alle weg") {
    const auto left = [](const AbilityBuild& build) {
        Field f;
        f.learn(GREAT_ARC, build);
        f.hero().fx.gusts = 4;
        f.cast(GREAT_ARC, f.foe(3), 0.1f);
        return f.hero().fx.gusts;
    };
    CHECK_EQ(left(only(RIDER, 9)), 2);
    CHECK_EQ(left(only(WHIRLS, 1)), 0);
}

TEST("Windpfad: Klingenritt, Dreiklang und Klingensturm aendern den Hieb selbst") {
    const auto flying = [](const AbilityBuild& build) {
        Field f;
        f.learn(GREAT_ARC, build);
        size_t most = 0;
        f.cast(GREAT_ARC, 0, 1.2f, [&] { most = std::max(most, f.sim->projectiles().size()); });
        return std::pair{int(most), f.hero().anim.pos.z};
    };
    CHECK_EQ(flying(only(WHIRLS, 2)).first, 1);
    CHECK_EQ(flying(only(BLADES, 5)).first, 3);
    CHECK_EQ(flying(only(BLADES, 9)).first, 8);
    CHECK(flying(only(RIDER, 1)).second > flying(only(WHIRLS, 2)).second + 6.0f);
}

TEST("Ebenen: das Menue plant eine Wahl je Ebene, tauscht sie und bittet nur um das, was sich aendert") {
    EvolutionMenu menu;
    EvolutionProgress progress;
    int coins = 0;
    menu.open(ClassId::Ronin);
    menu.showPath(WIND);
    CHECK(menu.tiered());
    menu.toggle({nodeAt(BLADES, 5)}, progress, MAX_HERO_LEVEL);
    CHECK_EQ(menu.planned(progress).invested(), 5);
    CHECK(menu.state({nodeAt(RIDER, 3)}, progress, MAX_HERO_LEVEL) == NodeState::Swap);
    menu.toggle({nodeAt(RIDER, 3)}, progress, MAX_HERO_LEVEL);
    CHECK_EQ(menu.planned(progress).invested(), 5);
    for (const EvolutionRequest& q : menu.apply(progress)) CHECK(skillPoints().apply(progress, q, MAX_HERO_LEVEL, coins) == EvolutionAnswer::Granted);
    CHECK_EQ(progress.of(roninSkill(GREAT_ARC)).invested(), 5);
    CHECK(progress.of(roninSkill(GREAT_ARC)).has(nodeAt(RIDER, 3)));
    CHECK(!menu.hasPlan(progress));
    menu.toggle({nodeAt(WHIRLS, 1)}, progress, MAX_HERO_LEVEL);
    CHECK(menu.hasPlan(progress));
    CHECK_EQ(menu.pointsLeft(progress, MAX_HERO_LEVEL), skillPoints().available(progress, ClassId::Ronin, MAX_HERO_LEVEL));
    const std::vector<EvolutionRequest> swap = menu.apply(progress);
    CHECK_EQ(int(swap.size()), 1);
    CHECK(skillPoints().apply(progress, swap[0], MAX_HERO_LEVEL, coins) == EvolutionAnswer::Granted);
    CHECK_EQ(progress.of(roninSkill(GREAT_ARC)).invested(), 5);
}

TEST("Ebenen: die kurze Schreibweise fuer Bilder und Werkzeuge") {
    AbilityBuild build;
    CHECK(parseBuild("4:123000000", build));
    CHECK(build == only(RIDER, 1).withNode(nodeAt(WHIRLS, 2)).withNode(nodeAt(BLADES, 3)));
    CHECK(!parseBuild("9:123000000", build));
    CHECK(!parseBuild("4:12", build));
}

TEST("Ebenen: im Kampf laesst sich nichts tauschen, nach dem Kampf schon") {
    Field f;
    f.learn(GREAT_ARC, only(RIDER, 1));
    EvolutionRequest q;
    q.cls = ClassId::Ronin, q.slot = GREAT_ARC, q.node = uint8_t(nodeAt(BLADES, 1));
    f.hero().combatTime = 0;
    CHECK(f.sim->requestEvolution(q) == EvolutionAnswer::InCombat);
    f.hero().combatTime = 60;
    CHECK(f.sim->requestEvolution(q) == EvolutionAnswer::Granted);
    CHECK(skillOf(f.hero(), GREAT_ARC).build == only(BLADES, 1));
}

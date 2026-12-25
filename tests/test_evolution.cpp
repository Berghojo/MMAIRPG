#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "game/content/ability_effects.hpp"
#include "game/content/asset_paths.hpp"
#include "game/sim/ability_composer.hpp"
#include "game/sim/character.hpp"
#include "game/sim/combat_net.hpp"
#include "game/sim/save_game.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/sim/skill_points.hpp"
#include "game/sim/training_arena.hpp"
#include "game/ui/evolution_menu.hpp"
#include "tests/test.hpp"

using namespace mm;
using namespace game;

namespace {
constexpr float FRAME = 1.0f / 60;
constexpr int HIGHEST_RANK = EVOLUTION_RANKS;

const Heightfield& levelGround() {
    static const Heightfield ground = levelTrainingGround();
    return ground;
}

WorldSim::ColliderQuery openField() {
    return [](float, float, float, std::vector<Collider>&) {};
}

void forEachDefinition(const std::function<void(const AbilityDefinition&)>& visit) {
    for (const auto& ability : abilityLibrary().abilities) visit(*ability);
}

constexpr int RANK_BUILDS = 64;

uint64_t behaviourDigest(SkillDef def) {
    def.build = {};
    def.accent = {};
    def.evolution = {};
    return abilityDigest(def);
}

TrainingArena arenaFor(const AbilityDefinition& ability) { return {levelGround(), openField(), ClassId(ability.classIndex), Sex::Female, {{0, 0}, 0}}; }

AbilityBuild ranksOf(int code) { return buildOf(code & 3, (code >> 2) & 3, code >> 4); }

AbilityBuild everyNode() {
    AbilityBuild all;
    all.nodes.set();
    return all;
}

AbilityBuild randomWalk(const AbilityDefinition& a, Rng& rng, int nodes) {
    AbilityBuild build;
    for (int k = 0; k < nodes; ++k) {
        std::vector<int> open;
        for (int n = 0; n < EVOLUTION_NODES; ++n)
            if (!build.has(n) && a.opens(build, n)) open.push_back(n);
        if (open.empty()) break;
        build = build.withNode(open[size_t(rng.intRange(0, int(open.size()) - 1))]);
    }
    return build;
}

std::vector<AbilityBuild> sampleBuilds(const AbilityDefinition& a) {
    std::vector<AbilityBuild> builds{everyNode()};
    for (int code = 0; code < RANK_BUILDS; code += 3) {
        AbilityBuild build = ranksOf(code);
        builds.push_back(build);
        for (int k = 0; k <= code % EVOLUTION_BRIDGES; ++k) build = withBridge(build, k);
        builds.push_back(build.bridges() >= BRIDGES_FOR_CROWN ? build.withNode(CROWN_NODE) : build);
    }
    Rng rng(uint32_t(a.classIndex * SKILL_SLOTS + a.slot + 1));
    for (int size = 3; size < EVOLUTION_NODES; size += 5) builds.push_back(randomWalk(a, rng, size));
    return builds;
}

void forEachBuild(const std::function<void(const AbilityDefinition&, AbilityBuild)>& visit) {
    forEachDefinition([&](const AbilityDefinition& ability) {
        for (const AbilityBuild& build : sampleBuilds(ability)) visit(ability, build);
    });
}

std::string named(const AbilityDefinition& ability, AbilityBuild build) { return ability.id + " " + buildName(build); }

void report(bool fine, const std::string& what) {
    if (!fine) std::printf("    %s\n", what.c_str());
    CHECK(fine);
}


EvolutionRequest invest(ClassId cls, int slot, int direction, int rank) {
    EvolutionRequest q;
    q.cls = cls, q.slot = uint8_t(slot), q.node = uint8_t(rankNode(direction, rank));
    return q;
}
}  // namespace

TEST("Entwicklung: jede Faehigkeit hat ueber hundert Knoten, alles eindeutig und erreichbar") {
    std::set<std::string> ids;
    int abilities = 0;
    forEachDefinition([&](const AbilityDefinition& a) {
        ++abilities;
        std::set<std::string> names;
        for (int n = 0; n < EVOLUTION_NODES; ++n) {
            const EvolutionRank& rank = a.node(n);
            CHECK(ids.insert(rank.modifier.id).second);
            report(names.insert(rank.name).second, a.id + ": Name doppelt " + rank.name);
            CHECK(!rank.modifier.operations.empty() && !rank.text.empty());
            if (isRankNode(n)) CHECK_EQ(rank.previous, rankOfNode(n) == 1 ? std::string() : a.node(rankNode(directionOfNode(n), rankOfNode(n) - 1)).modifier.id);
        }
        CHECK(a.reachable(everyNode()));
    });
    CHECK_EQ(abilities, 20);
    CHECK(EVOLUTION_NODES >= 100);
    CHECK_EQ(int(ids.size()), 20 * EVOLUTION_NODES);
    for (const std::string& problem : compositionProblems(abilityLibrary())) report(false, problem);
}

TEST("Entwicklung: ohne Raenge bleibt jede Faehigkeit genau ihre Grundform") {
    forEachDefinition([](const AbilityDefinition& a) {
        CHECK_EQ(behaviourDigest(abilityDef(a.base.id)), behaviourDigest(abilityDef(a.base.id, {})));
        const SkillDef& def = abilityDef(a.base.id, {});
        CHECK(def.stageCount == 0 && def.triggerCount == 0 && def.zoneCount == 0);
        CHECK_NEAR(def.length, a.base.length, 1e-6);
        CHECK_EQ(def.markerCount, a.base.markerCount);
    });
}

TEST("Entwicklung: in jeder Kombination wirkt jeder gewaehlte Knoten") {
    forEachBuild([](const AbilityDefinition& a, AbilityBuild build) {
        report(a.reachable(build), named(a, build) + ": nicht erreichbar");
        const ComposedAbility& whole = composedAbility(a.base.id, build);
        CHECK_EQ(int(whole.trace.size()), build.invested());
        for (size_t k = 0; k < whole.trace.size(); ++k) {
            CHECK(!whole.trace[k].steps.empty());
            if (k > 0) CHECK(whole.trace[k - 1].modifier->priority <= whole.trace[k].modifier->priority);
        }
        for (const ModifierTrace& t : whole.trace)
            for (const AbilityFeature f : t.modifier->needs) report(offersFeature(whole.def, f), named(a, build) + ": " + t.modifier->id + " braucht, was fehlt");
    });
    forEachDefinition([](const AbilityDefinition& a) {
        const AbilityComposer composer(a, abilityLibrary().balance);
        const std::vector<const EvolutionRank*> ranks = AbilityComposer::activeRanks(a, everyNode());
        const uint64_t whole = behaviourDigest(composedAbility(a.base.id, everyNode()).def);
        for (const EvolutionRank* left : ranks) {
            std::vector<const EvolutionRank*> others = ranks;
            std::erase(others, left);
            report(behaviourDigest(composer.compose(everyNode(), others).def) != whole, a.id + ": " + left->modifier.id + " aendert im vollen Netz nichts");
        }
    });
}

TEST("Entwicklung: Zeitplan, Weg, Kosten und Abklingzeit sind in jeder Kombination gueltig") {
    forEachBuild([](const AbilityDefinition& a, AbilityBuild build) {
        const SkillDef& def = abilityDef(a.base.id, build);
        const std::string name = named(a, build);
        report(totalDistance(def) >= 1.0f && totalDistance(def) < 25.0f, name + ": Weg");
        report(def.cooldown >= 0.5f && def.cooldown <= a.base.cooldown, name + ": Abklingzeit");
        report(def.length < a.base.length + 2.0f && def.recovery <= def.length && def.cancel.chainFrom <= def.length && def.cancel.moveFrom <= def.length, name + ": Dauer");
        float from = def.motion.end;
        for (int k = 0; k < def.stageCount; ++k) {
            const MotionDef& stage = def.stages[size_t(k)];
            report(stage.start >= from && stage.end > stage.start && stage.distance > 0, name + ": Etappen");
            from = stage.end;
        }
        report(def.cancel.moveFrom >= from - 1e-4f, name + ": Bewegungsfreigabe");
        for (int m = 0; m < def.markerCount; ++m) {
            const AbilityMarker& marker = def.markers[size_t(m)];
            report(marker.time >= 0 && marker.time <= def.length && (m == 0 || marker.time >= def.markers[size_t(m - 1)].time), name + ": Zeitmarken");
            if (marker.cue == AbilityCue::Evolve) report(marker.trigger >= 0 && marker.trigger < def.triggerCount, name + ": Ausloeser");
        }
    });
}

TEST("Entwicklung: jeder Ausloeser feuert auf dem Uebungsplatz, allein und mit allem zusammen") {
    forEachDefinition([](const AbilityDefinition& a) {
        TrainingArena arena = arenaFor(a);
        std::vector<AbilityBuild> builds{buildOf(HIGHEST_RANK, HIGHEST_RANK, HIGHEST_RANK), everyNode()};
        for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) builds.push_back(AbilityBuild{}.with(d, HIGHEST_RANK));
        for (const AbilityBuild build : builds) {
            arena.start(a.slot, build);
            arena.rehearse(5, 90, FRAME);
            const SkillDef& def = arena.ability();
            for (int k = 0; k < def.triggerCount; ++k) {
                const AbilityTrigger& t = def.triggers[size_t(k)];
                report(arena.report().triggered[size_t(k)] > 0, named(a, build) + ": " + triggerEventName(t.on) + " -> " + triggerEffectName(t.effect) + " bleibt stumm");
            }
        }
    });
}

TEST("Entwicklung: keine Kombination loest endlos Folgen aus") {
    constexpr size_t MOST_PROJECTILES = 96, MOST_ZONES = 24, MOST_EVENTS = 220;
    size_t projectiles = 0, zones = 0, events = 0;
    forEachBuild([&](const AbilityDefinition& a, AbilityBuild build) {
        TrainingArena arena = arenaFor(a);
        arena.start(a.slot, build);
        arena.rehearse(1, 6, 1.0f / 30);
        const ArenaReport& r = arena.report();
        report(r.mostProjectiles <= MOST_PROJECTILES && r.mostZones <= MOST_ZONES && r.mostEvents <= MOST_EVENTS, named(a, build) + ": ufert aus");
        projectiles = std::max(projectiles, r.mostProjectiles), zones = std::max(zones, r.mostZones), events = std::max(events, r.mostEvents);
        for (const Projectile& p : arena.sim().projectiles()) CHECK(p.generation <= DEEPEST_GENERATION);
    });
    std::printf("    (hoechstens %zu Geschosse, %zu Zonen, %zu Ereignisse je Bild)\n", projectiles, zones, events);
}

TEST("Entwicklung: der Vorfuehrraum zeigt jede Faehigkeit an genau einer Puppe") {
    for (const auto& a : abilityLibrary().abilities) {
        TrainingArena arena(levelGround(), openField(), ClassId(a->classIndex), Sex::Female, {{0, 0}, 0, true});
        arena.start(a->slot, {});
        const auto& actors = arena.sim().actors();
        CHECK_EQ(std::count_if(actors.begin(), actors.end(), [](const Actor& b) { return std::hypot(b.anim.pos.x, b.anim.pos.z) < 40; }), 2);
        arena.rehearse(2, 30);
        CHECK(arena.report().casts >= 2);
    }
}

TEST("Entwicklung: keine Kombination verlaesst einen eingezaeunten Platz") {
    constexpr float FENCE = 3.0f, POST = 0.35f;
    constexpr int POSTS = 60;
    const WorldSim::ColliderQuery fence = [](float, float, float, std::vector<Collider>& out) {
        for (int k = 0; k < POSTS; ++k) {
            const float angle = float(k) / POSTS * 2 * PI;
            out.push_back(Collider{std::sin(angle) * (FENCE + POST), std::cos(angle) * (FENCE + POST), POST});
        }
    };
    forEachBuild([&](const AbilityDefinition& a, AbilityBuild build) {
        TrainingArena arena(levelGround(), fence, ClassId(a.classIndex), Sex::Male, {{0, 0}, 0.7f});
        arena.start(a.slot, build);
        const float length = abilityDef(a.base.id, build).length;
        float farthest = 0;
        for (float t = 0; t < length; t += FRAME) {
            arena.update(FRAME);
            const Vec3 p = arena.performer().anim.pos;
            farthest = std::max(farthest, std::hypot(p.x, p.z));
            CHECK(std::isfinite(p.y) && p.y >= levelGround().height(p.x, p.z) - 0.05f);
        }
        report(farthest <= FENCE, named(a, build) + ": durch den Zaun");
    });
}

TEST("Entwicklung: der Koerper legt jede Etappe zurueck, bei jeder Bildrate gleich weit") {
    forEachDefinition([](const AbilityDefinition& a) {
        const AbilityBuild build = AbilityBuild{}.with(0, HIGHEST_RANK);
        std::vector<Vec3> ends;
        for (const float dt : {1.0f / 144, 1.0f / 60, 1.0f / 30}) {
            WorldSim sim(levelGround(), 1, openField());
            sim.enemyGroupsTarget = 0;
            sim.spawnPlayer("P", {0, 0}, ClassId(a.classIndex));
            sim.adoptEvolution({{{a.id, build}}});
            CHECK(sim.useSkill(sim.player(), a.slot, 0));
            const SkillDef& def = skillOf(sim.player(), a.slot);
            float travelled = 0;
            while (sim.player().ability.active() && sim.player().ability.time < def.cancel.moveFrom) {
                sim.update(dt, {});
                if (sim.player().ability.active()) travelled = sim.player().ability.travelled;
            }
            float planned = 0;
            for (int k = -1; k < def.stageCount; ++k)
                if (motionStage(def, k).aim != StageAim::Target && motionStage(def, k).aim != StageAim::Origin) planned += motionStage(def, k).distance;
            report(travelled >= planned * 0.93f, named(a, build) + ": " + std::to_string(travelled) + " statt " + std::to_string(planned) + " m");
            ends.push_back(sim.player().anim.pos);
        }
        for (const Vec3& end : ends) report(length(end - ends.front()) < 0.35f, a.id + ": Weg haengt an der Bildrate");
    });
}

TEST("Entwicklung: Posen bleiben in jeder Kombination endlich und beginnen und enden in Ruhe") {
    constexpr float STEP = 1.0f / 60;
    forEachBuild([&](const AbilityDefinition& a, AbilityBuild build) {
        const SkillDef& def = abilityDef(a.base.id, build);
        const SkillDef& clip = abilityDef(a.base.id);
        CHECK_NEAR(skillPose(def.id, 0, 1, build).weight, 0, 1e-5);
        CHECK_NEAR(skillPose(def.id, def.length, 1, build).weight, 0, 1e-5);
        report(std::cos(skillPose(def.id, def.length, 1, build).spin) > 0.999f, named(a, build) + ": endet verdreht");
        float before = 0;
        for (float t = 0; t <= def.length; t += STEP) {
            const SkillPose pose = skillPose(def.id, t, 1, build);
            CHECK(std::isfinite(pose.spin + pose.drop + pose.hop + pose.spinePitch + pose.rFwd + pose.lFwd));
            const float now = AnimationEventController::clipTime(def, clip, t);
            CHECK(now >= 0 && now <= clip.length + 1e-4f);
            report(std::abs(now - before) < 0.45f, named(a, build) + ": Pose springt");
            before = now;
        }
        if (build.invested() > 0) CHECK_NEAR(AnimationEventController::clipTime(def, clip, clip.impact), clip.impact, 1e-5);
    });
}

TEST("Entwicklung: jede Kombination zeichnet gueltige Bilder und nennt ihre Wirkung") {
    std::vector<EffectShape> shapes;
    forEachBuild([&](const AbilityDefinition& a, AbilityBuild build) {
        const ComposedAbility& whole = composedAbility(a.base.id, build);
        const SkillDef& def = whole.def;
        shapes.clear();
        EffectAnchor anchor;
        for (float t = 0; t < def.length; t += 0.1f) appendBodyEffect(def, t, anchor, {0, 1}, shapes);
        for (int m = 0; m < def.markerCount; ++m) appendMarkerEffect(def, m, anchor, 0.1f, shapes);
        for (int k = 0; k < def.triggerCount; ++k) {
            const AbilityTrigger& t = def.triggers[size_t(k)];
            const size_t before = shapes.size();
            AbilityVisualController::appendTrigger(def, k, t.vfx, anchor, {2, 1, 0}, 0.1f, shapes);
            report(shapes.size() > before, named(a, build) + ": Ausloeser ohne Bild");
        }
        for (int part = def.zone.kind == ZoneKind::None ? 1 : 0; part <= def.zoneCount; ++part) {
            AbilityZone zone;
            zone.kind = zoneDef(def, part).kind, zone.ability = def.id, zone.build = build, zone.part = part, zone.time = 0.3f, zone.sinceTick = 0.1f;
            const size_t before = shapes.size();
            appendZoneEffect(zone, anchor, shapes);
            report(shapes.size() > before, named(a, build) + ": Zone ohne Bild");
        }
        const bool sound = std::all_of(shapes.begin(), shapes.end(), [](const EffectShape& s) {
            return std::isfinite(s.pos.x + s.pos.y + s.pos.z + s.yaw + s.span + s.height) && s.size > 0 && s.size < 30 && s.age >= 0 && s.age <= 1 && s.alpha >= 0 && s.alpha <= 1.001f;
        });
        report(sound, named(a, build) + ": ungueltige Form");
        CHECK(!movementSummary(def).empty() && !effectSummary(def).empty());
        for (const EvolutionRank* rank : AbilityComposer::activeRanks(a, build)) {
            const std::string text = rankTooltip(whole, *rank);
            report(text.find('{') == std::string::npos && text.find('?') == std::string::npos, rank->modifier.id + ": " + text);
        }
    });
}

TEST("Entwicklung: Aetherpuls 2/1/3 vereint alle sechs Raenge in einem Schuss") {
    const AbilityDefinition& pulse = *abilityLibrary().find("aether_pulse");
    TrainingArena arena = arenaFor(pulse);
    arena.start(pulse.slot, buildOf(2, 1, 3));
    const SkillDef& def = arena.ability();
    CHECK(def.motion.anyDirection && def.stageCount == 1 && def.ricochet >= 1);
    std::set<ZoneKind> zones;
    int shots = 0, splinters = 0, rebounds = 0, echoes = 0;
    std::set<int> triggered;
    for (int i = 0; i < 180; ++i) {
        arena.update(FRAME);
        for (const AbilityZone& z : arena.sim().zones()) zones.insert(z.kind);
        for (const CombatEvent& e : arena.sim().events()) {
            if (e.type == CombatEvent::AbilityMark && def.markers[e.step].cue == AbilityCue::Shot) ++shots;
            if (e.type == CombatEvent::Evolved) triggered.insert(e.step);
            if (e.type == CombatEvent::ZoneTick && e.from.y != 0) ++rebounds;
            if (e.type == CombatEvent::ZoneTick && e.target == 0) ++echoes;
        }
        for (const Projectile& p : arena.sim().projectiles()) splinters += p.generation > 0 ? 1 : 0;
    }
    CHECK(shots >= 2);
    CHECK(splinters > 0 && rebounds > 0 && echoes > 0);
    CHECK(zones.count(ZoneKind::Scout) == 1 && zones.count(ZoneKind::Relay) == 1);
    CHECK(triggered.size() >= 3);
}

EvolutionRequest buyEntry(ClassId cls, int slot, int direction) {
    EvolutionRequest q = invest(cls, slot, direction, 1);
    q.node = uint8_t(webNode(direction * SPOKES_PER_DIRECTION, 0));
    return q;
}

TEST("Entwicklung: Punkte, Reihenfolge und Klasse entscheidet nur der Server") {
    WorldSim sim(levelGround(), 1, openField());
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("P", {0, 0}, ClassId::Schuetze);
    const SkillPointManager& points = skillPoints();
    const int budget = points.budget(1);
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Schuetze, 0, 0, 2))), int(EvolutionAnswer::MissingRank));
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Klinge, 0, 0, 1))), int(EvolutionAnswer::WrongClass));
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Schuetze, 9, 0, 1))), int(EvolutionAnswer::UnknownNode));
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Schuetze, 0, 7, 1))), int(EvolutionAnswer::UnknownNode));
    EvolutionRequest beyond = invest(ClassId::Schuetze, 0, 0, 1);
    beyond.node = EVOLUTION_NODES;
    CHECK_EQ(int(sim.requestEvolution(beyond)), int(EvolutionAnswer::UnknownNode));
    CHECK(sim.progress().evolution.builds.empty());
    int granted = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) granted += sim.requestEvolution(buyEntry(ClassId::Schuetze, slot, d)) == EvolutionAnswer::Granted ? 1 : 0;
    CHECK_EQ(granted, budget / points.nodeCost(webNode(0, 0)));
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 0, 0))), int(EvolutionAnswer::AlreadyOwned));
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 3, 2))), int(EvolutionAnswer::NoPoints));
    CHECK(skillOf(sim.player(), 0).build.has(webNode(0, 0)));
    EvolutionRequest reset;
    reset.kind = EvolutionRequest::Kind::ResetClass, reset.cls = ClassId::Schuetze;
    CHECK_EQ(int(sim.requestEvolution(reset)), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(sim.requestEvolution(reset)), int(EvolutionAnswer::NothingToReset));
    CHECK_EQ(points.available(sim.progress().evolution, ClassId::Schuetze, 1), budget);
    CHECK_EQ(skillOf(sim.player(), 0).build.invested(), 0);
}

TEST("Entwicklung: viele Wege fuehren zum selben Knoten, die Krone braucht zwei Bruecken") {
    const SkillPointManager& points = skillPoints();
    const AbilityDefinition& a = *abilityLibrary().find("piston_strike");
    constexpr int LEVEL = MAX_HERO_LEVEL;
    int coins = 0;
    EvolutionProgress progress;
    const auto buy = [&](int node) {
        EvolutionRequest q;
        q.cls = ClassId(a.classIndex), q.slot = uint8_t(a.slot), q.node = uint8_t(node);
        return points.apply(progress, q, LEVEL, coins);
    };
    CHECK_EQ(int(buy(bridgeNode(0))), int(EvolutionAnswer::MissingRank));
    CHECK_EQ(int(buy(webNode(1, 0))), int(EvolutionAnswer::MissingRank));
    CHECK_EQ(int(buy(webNode(0, 0))), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(buy(webNode(1, 0))), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(buy(webNode(1, 1))), int(EvolutionAnswer::Granted));
    const AbilityBuild flank = progress.of(a);
    CHECK(a.opens(flank, webNode(1, 2)) && a.opens(flank, webNode(2, 1)) && a.opens(flank, rankNode(0, 1)));
    CHECK(!a.opens(flank, rankNode(0, 3)));
    CHECK_EQ(int(buy(CROWN_NODE)), int(EvolutionAnswer::MissingRank));
    for (const int bridge : {0, 1}) {
        const AbilityBuild way = points.route(a, progress.of(a), bridgeNode(bridge));
        CHECK(a.reachable(way) && way.has(bridgeNode(bridge)));
        progress.builds[a.id] = way;
    }
    CHECK_EQ(int(buy(CROWN_NODE)), int(EvolutionAnswer::Granted));
    CHECK(a.reachable(progress.of(a)));
    CHECK(!a.reachable(AbilityBuild{}.withNode(CROWN_NODE)));
    for (int node = 0; node < EVOLUTION_NODES; ++node) {
        const AbilityBuild way = points.route(a, {}, node);
        report(way.has(node) && a.reachable(way), "kein Weg zu " + a.node(node).modifier.id);
    }
}

TEST("Entwicklung: jede Kombination laesst sich in jeder Reihenfolge erreichen, Raenge kosten nie doppelt") {
    const SkillPointManager& points = skillPoints();
    for (int code = 1; code < RANK_BUILDS; ++code) {
        const AbilityBuild goal = ranksOf(code);
        for (const bool backwards : {false, true}) {
            EvolutionProgress progress;
            int coins = 0;
            for (int k = 0; k < EVOLUTION_DIRECTIONS; ++k) {
                const int d = backwards ? EVOLUTION_DIRECTIONS - 1 - k : k;
                for (int r = 1; r <= goal.rank(d); ++r) for (int ring = r == 1 ? 0 : ringOfRank(r - 1) + 1; ring <= ringOfRank(r); ++ring) {
                    EvolutionRequest q = invest(ClassId::Klinge, 0, d, r);
                    q.node = uint8_t(webNode(d * SPOKES_PER_DIRECTION, ring));
                    CHECK_EQ(int(points.apply(progress, q, MAX_HERO_LEVEL, coins)), int(EvolutionAnswer::Granted));
                }
            }
            CHECK(progress.of(ClassId::Klinge, 0) == goal);
            CHECK_EQ(points.spent(progress, ClassId::Klinge), points.cost(goal));
        }
    }
}

TEST("Entwicklung: Raenge ueberstehen Speichern, Laden und Klassenwechsel; Unmoegliches wird erstattet") {
    WorldSim sim(levelGround(), 1, openField());
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("P", {0, 0}, ClassId::Schuetze);
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 0, 1))), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Schuetze, 0, 1, 1))), int(EvolutionAnswer::Granted));
    SaveGame save;
    sim.saveProgress(save);
    save.abilities["vergessene_faehigkeit"] = buildOf(1, 0, 2);
    SaveGame loaded;
    std::vector<std::string> problems;
    CHECK(readSave(writeSave(save), loaded, problems));
    CHECK(loaded.abilities == save.abilities);
    WorldSim next(levelGround(), 1, openField());
    next.enemyGroupsTarget = 0;
    next.restoreProgress(loaded);
    next.spawnPlayer("P", {0, 0}, ClassId::Klinge);
    CHECK_EQ(skillOf(next.player(), 0).build.invested(), 0);
    next.swapPlayerClass(ClassId::Schuetze);
    CHECK_EQ(skillOf(next.player(), 0).build.rank(1), 1);
    SaveGame again;
    next.saveProgress(again);
    CHECK_EQ(int(again.abilities.count("vergessene_faehigkeit")), 1);

    loaded.abilities["aether_pulse"] = everyNode();
    next.restoreProgress(loaded);
    CHECK_EQ(skillOf(next.player(), 0).build.invested(), 0);
    CHECK(!readSave(R"({"version": 1, "abilities": [{"id": "aether_pulse", "ranks": [4, 0, 0]}]})", again, problems));
    SaveGame old;
    std::vector<std::string> none;
    CHECK(readSave(R"({"version": 1, "level": 1, "abilities": [{"id": "aether_pulse", "ranks": [2, 0, 1]}]})", old, none));
    CHECK(old.abilities["aether_pulse"] == buildOf(2, 0, 1));
}

TEST("Entwicklung: Client und Server setzen aus denselben Raengen dieselbe Faehigkeit zusammen") {
    std::vector<std::string> problems;
    const AbilityLibrary other = loadAbilityLibrary(resolveAssetDir("abilities"), problems);
    CHECK(problems.empty());
    CHECK_EQ(other.fingerprint, abilityLibrary().fingerprint);
    forEachBuild([&](const AbilityDefinition& a, AbilityBuild build) {
        const AbilityComposer remote(*other.find(a.id), other.balance);
        CHECK_EQ(abilityDigest(remote.compose(build).def), abilityDigest(abilityDef(a.base.id, build)));
    });
}

TEST("Entwicklung: Raenge kommen ueber das Netz an, geschummelte nicht, Mitspieler sehen sie") {
    WorldSim serverSim(levelGround(), 1, openField()), clientSim(levelGround(), 1, openField());
    for (WorldSim* sim : {&serverSim, &clientSim}) {
        sim->enemyGroupsTarget = 0;
        sim->spawnPlayer("P", {0, 0}, ClassId::Klinge);
    }
    CombatServer server(serverSim);
    CombatClient client(clientSim);
    const auto exchange = [&](const PlayerInput& input) {
        const std::vector<CommandPacket> commands = client.step(input);
        server.receive(commands);
        server.receive(commands);
        server.tick();
        client.receive(server.snapshot());
    };
    client.request(buyEntry(ClassId::Klinge, 0, 1));
    client.request(invest(ClassId::Klinge, 0, 1, 1));
    client.request(invest(ClassId::Klinge, 0, 2, 3));
    exchange({});
    CHECK_EQ(int(client.answers().size()), 3);
    CHECK_EQ(int(client.answers()[0]), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(client.answers()[1]), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(client.answers()[2]), int(EvolutionAnswer::MissingRank));
    CHECK(client.sameAbilities());
    CHECK(clientSim.progress().evolution == serverSim.progress().evolution);
    CHECK_EQ(abilityDigest(skillOf(clientSim.player(), 0)), abilityDigest(skillOf(serverSim.player(), 0)));

    clientSim.adoptEvolution({{{"twin_arc", buildOf(3, 3, 3)}}});
    exchange({});
    CHECK_EQ(skillOf(clientSim.player(), 0).build.invested(), 2);

    PlayerInput cast;
    cast.skill = 0;
    exchange(cast);
    exchange({});
    CHECK(clientSim.player().ability.active() && clientSim.player().anim.build == serverSim.player().anim.build);
    CHECK_EQ(serverSim.player().anim.build.rank(1), 1);
    CHECK_NEAR(clientSim.player().cooldown[0], serverSim.player().cooldown[0], 0.05f);
}

TEST("Entwicklung: ein ausgewichener Schlag erwidert, danach herrscht kurz Ruhe") {
    const AbilityDefinition& guard = *abilityLibrary().find("phantom_guard");
    TrainingArena arena = arenaFor(guard);
    arena.start(guard.slot, buildOf(0, 1, 0));
    arena.rehearse(5, 30, FRAME);
    CHECK(arena.report().triggered[0] >= 1);
}

TEST("Entwicklung: fehlerhafte Dateien werden mit Fundstelle abgelehnt") {
    namespace fs = std::filesystem;
    const fs::path source = resolveAssetDir("abilities");
    const fs::path broken = fs::temp_directory_path() / "mm_abilities_kaputt";
    const auto problemsWith = [&](const std::string& find, const std::string& put) {
        fs::remove_all(broken);
        fs::copy(source, broken);
        std::ifstream in(broken / "schuetze.json");
        std::stringstream text;
        text << in.rdbuf();
        in.close();
        std::string content = text.str();
        const size_t at = content.find(find);
        CHECK(at != std::string::npos);
        content.replace(at, find.size(), put);
        std::ofstream(broken / "schuetze.json") << content;
        std::vector<std::string> problems;
        loadAbilityLibrary(broken.string(), problems);
        return problems;
    };
    CHECK(problemsWith("aether_pulse", "aether_pulse").empty());
    CHECK(!problemsWith("\"requires\": \"aether_pulse.mobility.1\"", "\"requires\": \"aether_pulse.mobility.3\"").empty());
    CHECK(!problemsWith("aether_pulse.energy.2", "aether_pulse.energy.1").empty());
    CHECK(!problemsWith("\"op\": \"enable\"", "\"op\": \"zaubern\"").empty());
    CHECK(!problemsWith("\"stat\": \"turnRate\"", "\"stat\": \"unfug\"").empty());
    CHECK(!problemsWith("\"priority\"", "\"prioritaet\"").empty());
    fs::remove_all(broken);
}

TEST("Entwicklung: Werkstatt plant Wege und bittet erst beim Einbauen darum") {
    EvolutionMenu menu;
    EvolutionProgress progress;
    constexpr int LEVEL = 12;
    menu.open(ClassId::Schuetze);
    int coins = 0;
    const int budget = skillPoints().budget(LEVEL);
    CHECK(menu.state({webNode(0, 0)}, progress, LEVEL) == NodeState::Open);
    CHECK(menu.state({rankNode(0, 1)}, progress, LEVEL) == NodeState::Locked);
    menu.toggle({CROWN_NODE}, progress, 1);
    CHECK(!menu.hasPlan(progress));
    CHECK(menu.notice() == evolutionAnswerText(EvolutionAnswer::NoPoints));
    menu.toggle({rankNode(0, 2)}, progress, LEVEL);
    CHECK(menu.planned(progress).has(rankNode(0, 2)));
    menu.press(EvolutionKey::Undo, progress, LEVEL);
    menu.plan(buildOf(2, 1, 3), progress, LEVEL);
    CHECK(menu.planned(progress) == buildOf(2, 1, 3));
    CHECK(menu.owned(progress) == AbilityBuild{});
    CHECK_EQ(menu.pointsLeft(progress, LEVEL), budget - skillPoints().cost(buildOf(2, 1, 3)));
    menu.toggle({rankNode(2, 2)}, progress, LEVEL);
    const AbilityBuild trimmed = menu.planned(progress);
    CHECK_EQ(trimmed.rank(2), 1);
    CHECK(!trimmed.has(rankNode(2, 3)));
    CHECK_EQ(menu.previewed(progress).rank(2), 2);
    const std::vector<EvolutionRequest> requests = menu.press(EvolutionKey::Apply, progress, LEVEL);
    CHECK_EQ(int(requests.size()), trimmed.invested());
    for (const EvolutionRequest& r : requests) CHECK(skillPoints().apply(progress, r, LEVEL, coins) == EvolutionAnswer::Granted);
    CHECK(menu.owned(progress) == trimmed);
    CHECK(!menu.hasPlan(progress));
    menu.toggle({rankNode(1, 2)}, progress, LEVEL);
    CHECK(menu.hasPlan(progress));
    CHECK(menu.press(EvolutionKey::Reset, progress, LEVEL).empty());
    CHECK(!menu.hasPlan(progress));
    const std::vector<EvolutionRequest> reset = menu.press(EvolutionKey::Reset, progress, LEVEL);
    CHECK_EQ(int(reset.size()), 1);
    CHECK(skillPoints().apply(progress, reset[0], LEVEL, coins) == EvolutionAnswer::Granted);
    CHECK_EQ(skillPoints().available(progress, ClassId::Schuetze, LEVEL), budget);
}

TEST("Entwicklung: Werkstatt plant nie mehr als die Punkte hergeben") {
    EvolutionMenu menu;
    const EvolutionProgress progress;
    menu.open(ClassId::Klinge);
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        menu.selectSlot(slot);
        menu.plan(buildOf(3, 3, 3), progress, 1);
        CHECK(menu.pointsLeft(progress, 1) >= 0);
        CHECK(menu.hasPlan(progress));
    }
}

TEST("Entwicklung: Werkstatt passt auf jeden Schirm und jeder Knoten ist einzeln zu treffen") {
    for (const auto& [w, h] : {std::pair{1280, 720}, std::pair{1920, 1080}, std::pair{2560, 1080}, std::pair{1600, 1200}, std::pair{3840, 2160}}) {
        const EvolutionLayout L = evolutionLayout(w, h, float(h) / 1080);
        const auto inside = [](const HeroBox& in, const HeroBox& out) { return in.x >= out.x && in.y >= out.y && in.x + in.w <= out.x + out.w && in.y + in.h <= out.y + out.h; };
        const HeroBox screen{0, 0, float(w), float(h)};
        for (const HeroBox& panel : {L.tree, L.preview, L.details}) CHECK(inside(panel, screen));
        CHECK(L.details.y >= L.preview.y + L.preview.h);
        CHECK(L.preview.x >= L.tree.x + L.tree.w);
        for (int n = 0; n < EVOLUTION_NODES; ++n) {
            const HeroBox& node = L.nodes[size_t(n)];
            CHECK(inside(node, L.tree));
            CHECK(L.nodeAt(node.x + node.w / 2, node.y + node.h / 2) == (EvolutionNode{n}));
            CHECK(node.y > L.tabs[0].y + L.tabs[0].h && node.y + node.h < L.buttons[0].box.y);
            for (int m = n + 1; m < EVOLUTION_NODES; ++m) {
                const HeroBox& other = L.nodes[size_t(m)];
                CHECK(node.x + node.w <= other.x || other.x + other.w <= node.x || node.y + node.h <= other.y || other.y + other.h <= node.y);
            }
        }
        for (int k = 0; k < SKILL_SLOTS; ++k) CHECK_EQ(L.tabAt(L.tabs[size_t(k)].x + 2, L.tabs[size_t(k)].y + 2), k);
        for (const EvolutionButton& b : L.buttons) CHECK(L.buttonAt(b.box.x + 2, b.box.y + 2)->action == b.action);
    }
}

TEST("Entwicklung: Meisterschaft laesst jede Faehigkeit sichtbar wachsen und am Ende glaenzen") {
    for (const auto& entry : abilityLibrary().abilities) {
        const AbilityDefinition& a = *entry;
        const SkillDef full = abilityDef(a.base.id, everyNode());
        const SkillDef plain = abilityDef(a.base.id, AbilityBuild{});
        report(masteryTier(full.build) == MASTERY_TIERS && full.accent.spins == std::floor(full.accent.spins), a.base.key);
        report(full.accent.reach > plain.accent.reach || full.accent.reach >= 1.0f, a.base.key);
        size_t shapes = 0;
        AbilityBuild growing;
        int tier = 0;
        for (int target : NODES_FOR_TIER) {
            for (bool grew = true; grew && growing.invested() < target;) {
                grew = false;
                for (int n = 0; n < EVOLUTION_NODES && growing.invested() < target; ++n)
                    if (!growing.has(n) && a.opens(growing, n)) growing = growing.withNode(n), grew = true;
            }
            std::vector<EffectShape> out;
            AbilityVisualController::appendLayers(abilityDef(a.base.id, growing), 0.7f, {}, {0, 1}, out);
            ++tier;
            report(masteryTier(growing) == tier && out.size() > shapes, a.base.key + std::string(" Stufe ") + std::to_string(tier));
            shapes = out.size();
        }
        report(shapes < 200, a.base.key + std::string(": zu viele Formen"));
    }
}

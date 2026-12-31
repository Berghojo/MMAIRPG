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

AbilityBuild wholePath(const AbilityDefinition& a, int direction) { return a.everyNode().onPath(direction); }

int coresOf(const AbilityDefinition& a, const AbilityBuild& build) {
    int cores = 0;
    for (int d = 0; d < a.paths; ++d) cores += a.directions[size_t(d)].tiered && build.onPath(d).invested() > 0;
    return cores;
}

AbilityBuild oneOfTheElements(int code) { return ranksOf(code).with(FIRST_DIRECTIONS + code % 3, 1 + code % EVOLUTION_RANKS); }

AbilityBuild randomWalk(const AbilityDefinition& a, Rng& rng, int nodes) {
    AbilityBuild build;
    for (int k = 0; k < nodes; ++k) {
        std::vector<int> open;
        for (int n = 0; n < a.nodeCount(); ++n)
            if (!build.has(n) && a.opens(build, n)) open.push_back(n);
        if (open.empty()) break;
        build = build.withNode(open[size_t(rng.intRange(0, int(open.size()) - 1))]);
    }
    return build;
}

bool hasTiers(const AbilityDefinition& a) {
    return std::any_of(a.directions.begin(), a.directions.begin() + a.paths, [](const EvolutionDefinition& d) { return d.tiered; });
}

/** A hero walks one path at a time; only the webs are still tried in every mixture. */
std::vector<AbilityBuild> apart(const AbilityDefinition& a, const std::vector<AbilityBuild>& mixed) {
    if (!hasTiers(a)) return mixed;
    std::vector<AbilityBuild> single;
    for (const AbilityBuild& build : mixed)
        for (int d = 0; d < a.paths; ++d)
            if (const AbilityBuild part = build.onPath(d); part.invested() > 0 && std::find(single.begin(), single.end(), part) == single.end()) single.push_back(part);
    return single;
}

std::vector<AbilityBuild> sampleBuilds(const AbilityDefinition& a) {
    std::vector<AbilityBuild> builds{a.everyNode()};
    for (int code = 0; code < RANK_BUILDS; code += 3) {
        builds.push_back(ranksOf(code));
        if (a.paths > FIRST_DIRECTIONS) builds.push_back(oneOfTheElements(code));
    }
    Rng rng(uint32_t(a.classIndex * SKILL_SLOTS + a.slot + 1));
    for (int d = 0; d < a.paths; ++d) builds.push_back(wholePath(a, d));
    for (int size = 3; size < a.nodeCount(); size += 5) builds.push_back(randomWalk(a, rng, size));
    return apart(a, builds);
}

void forEachBuild(const std::function<void(const AbilityDefinition&, const AbilityBuild&)>& visit) {
    forEachDefinition([&](const AbilityDefinition& ability) {
        for (const AbilityBuild& build : sampleBuilds(ability)) visit(ability, build);
    });
}

std::string named(const AbilityDefinition& ability, const AbilityBuild& build) { return ability.id + " " + buildName(build); }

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

TEST("Entwicklung: jede Faehigkeit hat drei oder sechs Pfade zu je 27 Knoten, alles eindeutig und erreichbar") {
    std::set<std::string> ids;
    int abilities = 0, nodes = 0;
    forEachDefinition([&](const AbilityDefinition& a) {
        ++abilities, nodes += a.nodeCount();
        std::set<std::string> names;
        for (int n = 0; n < a.nodeCount(); ++n) {
            const EvolutionRank& rank = a.node(n);
            CHECK(ids.insert(rank.modifier.id).second);
            report(names.insert(rank.name).second, a.id + ": Name doppelt " + rank.name);
            CHECK(!rank.text.empty());
            report(!rank.modifier.operations.empty(), rank.modifier.id + ": aendert die Faehigkeit nicht");
            report(rank.boosts.size() == 1u && std::all_of(rank.boosts.begin(), rank.boosts.end(), [](const StatBoost& b) { return b.active() && b.amount > 0; }), rank.modifier.id + ": gibt keinen Heldenwert");
            if (isRankNode(n) && !a.tiered(n)) CHECK_EQ(rank.previous, rankOfNode(n) == 1 ? std::string() : a.node(rankNode(directionOfNode(n), rankOfNode(n) - 1)).modifier.id);
        }
        CHECK(a.reachable(a.everyNode()));
    });
    CHECK_EQ(abilities, 25);
    CHECK_EQ(NODES_PER_DIRECTION, 27);
    CHECK_EQ(int(ids.size()), nodes);
    for (const std::string& problem : compositionProblems(abilityLibrary())) report(false, problem);
}

TEST("Entwicklung: ohne Raenge bleibt jede Faehigkeit genau ihre Grundform") {
    forEachDefinition([](const AbilityDefinition& a) {
        CHECK_EQ(behaviourDigest(abilityDef(a.base.id)), behaviourDigest(abilityDef(a.base.id, {})));
        const SkillDef& def = abilityDef(a.base.id, {});
        CHECK(def.stageCount == 0 && def.triggerCount == a.base.triggerCount && def.zoneCount == 0);
        CHECK_NEAR(def.length, a.base.length, 1e-6);
        CHECK_EQ(def.markerCount, a.base.markerCount);
    });
}

TEST("Entwicklung: in jeder Kombination wirkt jeder gewaehlte Knoten") {
    forEachBuild([](const AbilityDefinition& a, const AbilityBuild& build) {
        report(a.reachable(build), named(a, build) + ": nicht erreichbar");
        const ComposedAbility& whole = composedAbility(a.base.id, build);
        CHECK_EQ(int(whole.trace.size()), build.invested() + coresOf(a, build));
        for (size_t k = 0; k < whole.trace.size(); ++k) {
            CHECK(!whole.trace[k].steps.empty());
            if (k > 0) CHECK(whole.trace[k - 1].modifier->priority <= whole.trace[k].modifier->priority);
        }
        for (const ModifierTrace& t : whole.trace)
            for (const AbilityFeature f : t.modifier->needs) report(offersFeature(whole.def, f), named(a, build) + ": " + t.modifier->id + " braucht, was fehlt");
    });
    forEachDefinition([](const AbilityDefinition& a) {
        const AbilityComposer composer(a, abilityLibrary().balance);
        const std::vector<const EvolutionRank*> ranks = AbilityComposer::activeRanks(a, a.everyNode());
        const uint64_t whole = behaviourDigest(composedAbility(a.base.id, a.everyNode()).def);
        for (const EvolutionRank* left : ranks) {
            std::vector<const EvolutionRank*> others = ranks;
            std::erase(others, left);
            report(behaviourDigest(composer.compose(a.everyNode(), others).def) != whole, a.id + ": " + left->modifier.id + " aendert im vollen Netz nichts");
        }
    });
}

TEST("Entwicklung: Zeitplan, Weg, Kosten und Abklingzeit sind in jeder Kombination gueltig") {
    forEachBuild([](const AbilityDefinition& a, const AbilityBuild& build) {
        const SkillDef& def = abilityDef(a.base.id, build);
        const std::string name = named(a, build);
        report(totalDistance(def) >= std::min(1.0f, a.base.motion.distance) && totalDistance(def) < (a.base.motion.mode == MotionMode::Grapple ? 30.0f : 25.0f), name + ": Weg");
        report(def.cooldown >= 0.5f && def.cooldown <= a.base.cooldown * std::max(1.0f, def.charges / a.base.charges), name + ": Abklingzeit");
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
    int silent = 0;
    forEachDefinition([&silent](const AbilityDefinition& a) {
        TrainingArena arena = arenaFor(a);
        std::vector<AbilityBuild> builds{buildOf(HIGHEST_RANK, HIGHEST_RANK, HIGHEST_RANK), a.everyNode()};
        for (int d = 0; d < a.paths; ++d) builds.push_back(AbilityBuild{}.with(d, HIGHEST_RANK)), builds.push_back(wholePath(a, d));
        for (const AbilityBuild& build : apart(a, builds)) {
            arena.start(a.slot, build);
            arena.rehearse(5, 90, FRAME);
            const SkillDef& def = arena.ability();
            for (int k = 0; k < def.triggerCount; ++k) {
                const AbilityTrigger& t = def.triggers[size_t(k)];
                if (arena.report().triggered[size_t(k)] > 0) continue;
                ++silent;
                std::printf("    %s: %s -> %s bleibt stumm\n", named(a, build).c_str(), triggerEventName(t.on), triggerEffectName(t.effect));
            }
        }
    });
    CHECK_EQ(silent, 0);
}

TEST("Entwicklung: keine Kombination loest endlos Folgen aus") {
    constexpr size_t MOST_PROJECTILES = 96, MOST_ZONES = 24, MOST_EVENTS = 240;
    size_t projectiles = 0, zones = 0, events = 0;
    forEachBuild([&](const AbilityDefinition& a, const AbilityBuild& build) {
        TrainingArena arena = arenaFor(a);
        arena.start(a.slot, build);
        arena.rehearse(1, 6, 1.0f / 30);
        const ArenaReport& r = arena.report();
        report(r.mostProjectiles <= MOST_PROJECTILES && r.mostZones <= MOST_ZONES && r.mostEvents <= MOST_EVENTS, named(a, build) + ": ufert aus, " + std::to_string(r.mostProjectiles) + " Geschosse, " + std::to_string(r.mostZones) + " Zonen, " + std::to_string(r.mostEvents) + " Ereignisse");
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
    forEachBuild([&](const AbilityDefinition& a, const AbilityBuild& build) {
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
            if (def.prelude > 0) {
                while (sim.player().prelude[size_t(a.slot)] > 0.5f * def.prelude) sim.update(dt, {});
                CHECK(sim.useSkill(sim.player(), a.slot, 0));
            }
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
    forEachBuild([&](const AbilityDefinition& a, const AbilityBuild& build) {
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
            report(std::abs(now - before) < 0.45f, named(a, build) + ": Pose springt bei " + std::to_string(t) + " s von " + std::to_string(before) + " nach " + std::to_string(now));
            before = now;
        }
        if (build.invested() > 0) CHECK_NEAR(AnimationEventController::clipTime(def, clip, clip.impact / def.tempo), clip.impact, 1e-5);
    });
}

TEST("Entwicklung: jede Kombination zeichnet gueltige Bilder und nennt ihre Wirkung") {
    std::vector<EffectShape> shapes;
    forEachBuild([&](const AbilityDefinition& a, const AbilityBuild& build) {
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
            report(shapes.size() > before, named(a, build) + ": " + triggerEventName(t.on) + " -> " + triggerEffectName(t.effect) + " ohne Bild");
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

TEST("Entwicklung: die grosse Explosion zeichnet nur gueltige Formen und vergeht") {
    std::vector<EffectShape> shapes;
    for (float age = 0; age < GREAT_BLAST_SECONDS; age += 0.05f) appendGreatBlast(shapes, {1, 2, 3}, 12.0f, age);
    CHECK(!shapes.empty());
    for (const EffectShape& s : shapes) CHECK(s.size > 0 && s.size < 30 && s.age >= 0 && s.age <= 1 && s.alpha >= 0 && s.alpha <= 1.001f);
    shapes.clear();
    appendGreatBlast(shapes, {}, 12.0f, GREAT_BLAST_SECONDS);
    CHECK(shapes.empty());
}

TEST("Entwicklung: Aetherpuls 1/1/3 vereint alle fuenf Raenge in einem Schuss") {
    const AbilityDefinition& pulse = *abilityLibrary().find("aether_pulse");
    TrainingArena arena = arenaFor(pulse);
    arena.start(pulse.slot, buildOf(1, 1, 3));
    const SkillDef& def = arena.ability();
    CHECK(def.seeks > 0 && def.beam > 0);
    std::set<ZoneKind> zones;
    std::set<TriggerEffect> triggered;
    int shots = 0;
    size_t most = 0;
    float beamed = 0;
    for (int i = 0; i < 420; ++i) {
        arena.update(FRAME);
        beamed = std::max(beamed, arena.sim().actors()[0].ability.beaming);
        most = std::max(most, arena.sim().projectiles().size());
        for (const AbilityZone& z : arena.sim().zones()) zones.insert(z.kind);
        for (const CombatEvent& e : arena.sim().events()) {
            if (e.type == CombatEvent::AbilityMark && def.markers[e.step].cue == AbilityCue::Shot) ++shots;
            if (e.type == CombatEvent::Evolved) triggered.insert(def.triggers[e.step].effect);
        }
    }
    CHECK(shots >= 1);
    CHECK(most >= 2);
    CHECK(beamed > 1.0f);
    CHECK(zones.count(ZoneKind::Wingman) == 1);
    CHECK(triggered.count(TriggerEffect::Chain) == 1 && triggered.count(TriggerEffect::Burst) == 1);
}

EvolutionRequest buyEntry(ClassId cls, int slot, int direction) {
    EvolutionRequest q = invest(cls, slot, direction, 1);
    q.node = uint8_t(entryNode(direction));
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
    CHECK_EQ(int(sim.requestEvolution(invest(ClassId::Schuetze, 0, EVOLUTION_DIRECTIONS, 1))), int(EvolutionAnswer::UnknownNode));
    EvolutionRequest beyond = invest(ClassId::Schuetze, 0, 0, 1);
    beyond.node = EVOLUTION_NODES;
    CHECK_EQ(int(sim.requestEvolution(beyond)), int(EvolutionAnswer::UnknownNode));
    CHECK(sim.progress().evolution.builds.empty());
    int granted = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        for (int ring = 0; ring < 2; ++ring) {
            EvolutionRequest q = buyEntry(ClassId::Schuetze, slot, 0);
            q.node = uint8_t(webNode(rankSpoke(0), ring));
            granted += sim.requestEvolution(q) == EvolutionAnswer::Granted ? points.nodeCost(q.node) : 0;
        }
    CHECK_EQ(granted, budget);
    CHECK_EQ(sim.progress().evolution.path(ClassId::Schuetze), 0);
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 0, 0))), int(EvolutionAnswer::AlreadyOwned));
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 4, 0))), int(EvolutionAnswer::NoPoints));
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Schuetze, 4, 2))), int(EvolutionAnswer::OtherPath));
    CHECK(skillOf(sim.player(), 0).build.has(entryNode(0)));
    EvolutionRequest reset;
    reset.kind = EvolutionRequest::Kind::ResetClass, reset.cls = ClassId::Schuetze;
    CHECK_EQ(int(sim.requestEvolution(reset)), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(sim.requestEvolution(reset)), int(EvolutionAnswer::NothingToReset));
    CHECK_EQ(points.available(sim.progress().evolution, ClassId::Schuetze, 1), budget);
    CHECK_EQ(skillOf(sim.player(), 0).build.invested(), 0);
}

TEST("Entwicklung: die Pfade sind getrennt und jeder ist fuer sich zu Ende auszubauen") {
    const SkillPointManager& points = skillPoints();
    forEachDefinition([&](const AbilityDefinition& a) {
        for (int d = 0; d < a.paths; ++d) {
            const AbilityBuild whole = wholePath(a, d);
            report(a.reachable(whole), a.id + ": Pfad braucht einen anderen");
            for (int n = 0; n < a.nodeCount(); ++n) {
                if (directionOfNode(n) == d) CHECK_EQ(a.node(n).modifier.direction, d);
                else report(a.opens(whole, n) == (a.tiered(n) ? ringOfNode(n) == 0 : AbilityDefinition::isEntry(n)), a.id + ": Uebergang zwischen Pfaden bei " + a.node(n).modifier.id);
            }
        }
        for (int node = 0; node < a.nodeCount(); ++node) {
            const AbilityBuild way = points.route(a, {}, node);
            report(way.has(node) && a.reachable(way), "kein Weg zu " + a.node(node).modifier.id);
            for (int n = 0; n < a.nodeCount(); ++n)
                if (way.has(n)) CHECK_EQ(directionOfNode(n), directionOfNode(node));
        }
    });
    const AbilityDefinition& a = *abilityLibrary().find("piston_strike");
    int coins = 0;
    EvolutionProgress progress;
    const auto buy = [&](int node) {
        EvolutionRequest q;
        q.cls = ClassId(a.classIndex), q.slot = uint8_t(a.slot), q.node = uint8_t(node);
        return points.apply(progress, q, MAX_HERO_LEVEL, coins);
    };
    const int entry = entryNode(0), beside = entry + EVOLUTION_RINGS;
    CHECK_EQ(int(buy(beside)), int(EvolutionAnswer::MissingRank));
    CHECK_EQ(int(buy(entry)), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(buy(beside)), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(buy(beside + EVOLUTION_RINGS)), int(EvolutionAnswer::OtherPath));
    CHECK_EQ(int(buy(beside + 1)), int(EvolutionAnswer::Granted));
    CHECK(a.opens(progress.of(a), rankNode(0, 1)) && !a.opens(progress.of(a), rankNode(0, 3)));
    for (int d = 1; d < a.paths; ++d) CHECK_EQ(int(buy(entryNode(d))), int(EvolutionAnswer::OtherPath));
    CHECK(a.reachable(progress.of(a)));
}

TEST("Entwicklung: alte Spielstaende behalten ihre Pfade, Bruecken und Krone kommen als Punkte zurueck") {
    SaveGame old;
    std::vector<std::string> problems;
    CHECK(readSave(R"({"version": 1, "level": 60, "abilities": [{"id": "aether_pulse", "nodes": [0, 1, 9, 10, 19, 22, 28, 36, 37, 99, 108]}]})", old, problems));
    AbilityBuild moved = AbilityBuild{}.with(0, 1).with(1, 1);
    moved = moved.withNode(webNode(2, 0)).withNode(webNode(2, 1)).withNode(webNode(3, 1)).withNode(webNode(0, 0));
    CHECK(old.abilities["aether_pulse"] == moved);
    CHECK(!readSave(R"({"version": 1, "level": 60, "abilities": [{"id": "aether_pulse", "nodes": [109]}]})", old, problems));
    CHECK(!readSave(R"({"version": 2, "level": 60, "abilities": [{"id": "aether_pulse", "nodes": [162]}]})", old, problems));

    EvolutionProgress progress;
    progress.builds["aether_pulse"] = moved.withNode(webNode(7, 8));
    CHECK_EQ(skillPoints().repair(progress, MAX_HERO_LEVEL), 1);
    CHECK(progress.builds["aether_pulse"] == moved);
    CHECK_EQ(progress.path(ClassId::Schuetze), moved.onPath(0).invested() >= moved.onPath(1).invested() ? 0 : 1);
}

EvolutionRequest walk(ClassId cls, int path) { return {EvolutionRequest::Kind::ChoosePath, cls, 0, uint8_t(path)}; }

TEST("Entwicklung: ein Held geht einen Pfad, der Ausbau der anderen wartet auf ihn") {
    WorldSim sim(levelGround(), 1, openField());
    sim.enemyGroupsTarget = 0;
    sim.spawnPlayer("P", {0, 0}, ClassId::Klinge);
    const SkillPointManager& points = skillPoints();
    const int budget = points.budget(1);
    CHECK_EQ(sim.progress().evolution.path(ClassId::Klinge), NO_PATH);
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Klinge, 0, 1))), int(EvolutionAnswer::Granted));
    CHECK_EQ(sim.progress().evolution.path(ClassId::Klinge), 1);
    CHECK_EQ(int(sim.player().anim.attackForm), 2);
    CHECK_EQ(int(sim.requestEvolution(walk(ClassId::Klinge, 1))), int(EvolutionAnswer::SamePath));
    CHECK_EQ(int(sim.requestEvolution(walk(ClassId::Klinge, EVOLUTION_DIRECTIONS))), int(EvolutionAnswer::UnknownNode));

    CHECK_EQ(int(sim.requestEvolution(walk(ClassId::Klinge, 4))), int(EvolutionAnswer::Granted));
    CHECK_EQ(int(sim.player().anim.attackForm), 5);
    CHECK_EQ(skillOf(sim.player(), 0).build.invested(), 0);
    CHECK_EQ(points.available(sim.progress().evolution, ClassId::Klinge, 1), budget);
    CHECK_EQ(int(sim.requestEvolution(buyEntry(ClassId::Klinge, 0, 4))), int(EvolutionAnswer::Granted));
    EvolutionRequest reset;
    reset.kind = EvolutionRequest::Kind::ResetClass, reset.cls = ClassId::Klinge;
    CHECK_EQ(int(sim.requestEvolution(reset)), int(EvolutionAnswer::Granted));

    SaveGame save, loaded;
    std::vector<std::string> problems;
    sim.saveProgress(save);
    CHECK(readSave(writeSave(save), loaded, problems));
    WorldSim next(levelGround(), 1, openField());
    next.enemyGroupsTarget = 0;
    next.restoreProgress(loaded);
    next.spawnPlayer("P", {0, 0}, ClassId::Klinge);
    CHECK_EQ(next.progress().evolution.path(ClassId::Klinge), 4);
    CHECK_EQ(int(next.requestEvolution(walk(ClassId::Klinge, 1))), int(EvolutionAnswer::Granted));
    CHECK(skillOf(next.player(), 0).build == AbilityBuild{}.withNode(entryNode(1)));

    next.player().combatTime = 0;
    CHECK_EQ(int(next.requestEvolution(walk(ClassId::Klinge, 4))), int(EvolutionAnswer::InCombat));
    CHECK_EQ(next.progress().evolution.path(ClassId::Klinge), 1);
}

TEST("Entwicklung: auf Stufe 60 reicht es fuer jede Ebene eines Pfads oder fuer mehr als die Haelfte eines Netzes") {
    const SkillPointManager& points = skillPoints();
    forEachDefinition([&](const AbilityDefinition& a) {
        for (int d = 0; d < a.paths; ++d) {
            const float share = float(points.budget(MAX_HERO_LEVEL)) / float(points.cost(a, wholePath(a, d)) * SKILL_SLOTS);
            report(a.directions[size_t(d)].tiered ? share >= 1.0f && share < 1.1f : share > 0.6f && share < 0.85f, a.id);
        }
    });
}

TEST("Entwicklung: jede Kombination laesst sich in jeder Reihenfolge erreichen, Raenge kosten nie doppelt") {
    const SkillPointManager& points = skillPoints();
    for (int code = 1; code < RANK_BUILDS; ++code) {
        const AbilityBuild goal = ranksOf(code);
        for (const bool backwards : {false, true}) {
            EvolutionProgress progress;
            int coins = 0;
            for (int k = 0; k < FIRST_DIRECTIONS; ++k) {
                const int d = backwards ? FIRST_DIRECTIONS - 1 - k : k;
                if (goal.rank(d) == 0) continue;
                points.apply(progress, walk(ClassId::Klinge, d), MAX_HERO_LEVEL, coins);
                for (int r = 1; r <= goal.rank(d); ++r) for (int ring = r == 1 ? 0 : ringOfRank(r - 1) + 1; ring <= ringOfRank(r); ++ring) {
                    EvolutionRequest q = invest(ClassId::Klinge, 0, d, r);
                    q.node = uint8_t(webNode(rankSpoke(d), ring));
                    CHECK_EQ(int(points.apply(progress, q, MAX_HERO_LEVEL, coins)), int(EvolutionAnswer::Granted));
                }
            }
            const AbilityDefinition& a = *abilityLibrary().find(classDef(ClassId::Klinge).skills[0].id);
            for (int d = 0; d < FIRST_DIRECTIONS; ++d) {
                CHECK(progress.stored(a, d) == goal.onPath(d));
                CHECK_EQ(points.spentOn(progress, ClassId::Klinge, d), points.cost(goal.onPath(d)));
            }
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
    CHECK(skillOf(next.player(), 0).build.invested() > 0);
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) CHECK(skillPoints().spentOn(next.progress().evolution, ClassId::Schuetze, d) <= skillPoints().budget(1));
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
    forEachBuild([&](const AbilityDefinition& a, const AbilityBuild& build) {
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
    CHECK_EQ(int(client.answers()[2]), int(EvolutionAnswer::OtherPath));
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
    CHECK(!problemsWith("\"requires\": \"aether_pulse.electricity.1\"", "\"requires\": \"aether_pulse.electricity.3\"").empty());
    CHECK(!problemsWith("aether_pulse.powder.2", "aether_pulse.powder.1").empty());
    CHECK(!problemsWith("\"op\": \"trigger\"", "\"op\": \"zaubern\"").empty());
    CHECK(!problemsWith("\"stat\": \"crash\"", "\"stat\": \"unfug\"").empty());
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
    CHECK(menu.state({entryNode(0)}, progress, LEVEL) == NodeState::Open);
    CHECK(menu.state({rankNode(0, 1)}, progress, LEVEL) == NodeState::Locked);
    menu.toggle({rankNode(0, HIGHEST_RANK)}, progress, 1);
    CHECK(!menu.hasPlan(progress));
    CHECK(menu.notice() == evolutionAnswerText(EvolutionAnswer::NoPoints));
    menu.toggle({rankNode(0, 2)}, progress, LEVEL);
    CHECK(menu.planned(progress).has(rankNode(0, 2)));
    menu.press(EvolutionKey::Undo, progress, LEVEL);
    menu.showPath(2);
    menu.plan(buildOf(2, 1, 3), progress, LEVEL);
    CHECK(menu.planned(progress) == buildOf(0, 0, 3));
    CHECK(menu.owned(progress) == AbilityBuild{});
    CHECK_EQ(menu.pointsLeft(progress, LEVEL), budget - skillPoints().cost(buildOf(0, 0, 3)));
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
    CHECK(!menu.hasPlan(progress));
    CHECK(menu.notice() == evolutionAnswerText(EvolutionAnswer::OtherPath));
    CHECK(menu.press(EvolutionKey::Reset, progress, LEVEL).empty());
    const std::vector<EvolutionRequest> turn = menu.press(EvolutionKey::Apply, progress, LEVEL);
    CHECK(turn.size() == 1 && turn[0].kind == EvolutionRequest::Kind::ChoosePath && turn[0].node == 1);
    menu.showPath(2);
    menu.press(EvolutionKey::Left, progress, LEVEL);
    menu.press(EvolutionKey::Left, progress, LEVEL);
    menu.press(EvolutionKey::Left, progress, LEVEL);
    CHECK_EQ(menu.path(), 2);
    menu.toggle({rankNode(2, 2)}, progress, LEVEL);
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
        for (const int paths : {FIRST_DIRECTIONS, EVOLUTION_DIRECTIONS}) {
        for (int shown = 0; shown < paths; ++shown) {
        const EvolutionLayout L = evolutionLayout(w, h, float(h) / 1080, {}, paths, shown);
        const auto inside = [](const HeroBox& in, const HeroBox& out) { return in.x >= out.x && in.y >= out.y && in.x + in.w <= out.x + out.w && in.y + in.h <= out.y + out.h; };
        const HeroBox screen{0, 0, float(w), float(h)};
        for (const HeroBox& panel : {L.tree, L.preview, L.details}) CHECK(inside(panel, screen));
        CHECK(inside(L.about, L.tree) && L.about.x + L.about.w <= L.web.x);
        for (int d = 0; d < paths; ++d) CHECK_EQ(L.pathAt(L.paths[size_t(d)].x + 2, L.paths[size_t(d)].y + 2), d);
        CHECK(L.details.y >= L.preview.y + L.preview.h);
        CHECK(L.preview.x >= L.tree.x + L.tree.w);
        for (int n = shown * NODES_PER_DIRECTION; n < (shown + 1) * NODES_PER_DIRECTION; ++n) {
            const HeroBox& node = L.nodes[size_t(n)];
            CHECK(inside(node, L.tree));
            CHECK(node.x >= L.about.x + L.about.w && node.y > L.paths[0].y + L.paths[0].h);
            CHECK(L.nodeAt(node.x + node.w / 2, node.y + node.h / 2) == (EvolutionNode{n}));
            CHECK(node.y > L.tabs[0].y + L.tabs[0].h && node.y + node.h < L.buttons[0].box.y);
            for (int m = n + 1; m < (shown + 1) * NODES_PER_DIRECTION; ++m) {
                const HeroBox& other = L.nodes[size_t(m)];
                CHECK(node.x + node.w <= other.x || other.x + other.w <= node.x || node.y + node.h <= other.y || other.y + other.h <= node.y);
            }
        }
        for (int k = 0; k < SKILL_SLOTS; ++k) CHECK_EQ(L.tabAt(L.tabs[size_t(k)].x + 2, L.tabs[size_t(k)].y + 2), k);
        for (const EvolutionButton& b : L.buttons) CHECK(L.buttonAt(b.box.x + 2, b.box.y + 2)->action == b.action);
        }
        }
    }
}

TEST("Entwicklung: das Netz laesst sich ziehen, ein Klick ohne Ziehen trifft weiter den Knoten") {
    constexpr int WIDTH = 1280, HEIGHT = 720;
    EvolutionMenu menu;
    const EvolutionProgress progress;
    menu.open(ClassId::Klinge);
    const auto layout = [&] { return evolutionLayout(WIDTH, HEIGHT, float(HEIGHT) / 1080, menu.view(), FIRST_DIRECTIONS, menu.path()); };
    const EvolutionLayout rest = layout();
    const HeroBox start = rest.nodes[size_t(webNode(1, 4))];
    const float x = start.x + start.w / 2, y = start.y + start.h / 2;

    menu.grabWeb(x, y);
    menu.dragWeb(x + 1, y + 1, layout());
    CHECK(!menu.dragsWeb());
    const std::optional<ScreenPoint> click = menu.releaseWeb();
    CHECK(click && rest.nodeAt(click->x, click->y) == (EvolutionNode{webNode(1, 4)}));
    CHECK(menu.view() == WebView{});

    menu.grabWeb(x, y);
    menu.dragWeb(x + 60, y - 40, layout());
    CHECK(menu.dragsWeb());
    CHECK_NEAR(layout().nodes[size_t(webNode(1, 4))].x, start.x + 60, 0.1f);
    CHECK_NEAR(layout().nodes[size_t(webNode(1, 4))].y, start.y - 40, 0.1f);
    CHECK(!menu.releaseWeb());
    CHECK(!menu.holdsWeb());
    menu.dragWeb(x + 200, y, layout());
    CHECK_NEAR(layout().nodes[size_t(webNode(1, 4))].x, start.x + 60, 0.1f);

    menu.grabWeb(x, y);
    menu.dragWeb(x + 10000, y + 10000, layout());
    menu.releaseWeb();
    const EvolutionLayout farthest = layout();
    CHECK(farthest.web.contains(farthest.centreX, farthest.centreY));
    for (int n = 0; n < FIRST_DIRECTIONS * NODES_PER_DIRECTION; ++n) {
        const HeroBox& node = farthest.nodes[size_t(n)];
        if (!farthest.web.contains(node.x + node.w / 2, node.y + node.h / 2)) CHECK(!farthest.nodeAt(node.x + node.w / 2, node.y + node.h / 2));
    }
    for (int n = 0; n < FIRST_DIRECTIONS * NODES_PER_DIRECTION; ++n) {
        menu.moveWeb({300, 300});
        menu.focusOn({n});
        menu.showFocus(layout());
        const HeroBox node = layout().nodes[size_t(n)];
        CHECK(layout().nodeAt(node.x + node.w / 2, node.y + node.h / 2) == (EvolutionNode{n}));
    }
    menu.open(ClassId::Klinge);
    CHECK(menu.view() == WebView{});
}

TEST("Entwicklung: das Mausrad vergroessert das Netz um den Mauszeiger") {
    EvolutionMenu menu;
    menu.open(ClassId::Klinge);
    const auto layout = [&] { return evolutionLayout(1280, 720, 720.0f / 1080, menu.view(), FIRST_DIRECTIONS, menu.path()); };
    const auto middle = [&](int n) { const HeroBox node = layout().nodes[size_t(n)]; return ScreenPoint{node.x + node.w / 2, node.y + node.h / 2}; };
    const int node = webNode(1, 5);
    const ScreenPoint pointer = middle(node);
    const float size = layout().nodes[size_t(node)].w;
    menu.zoomWeb(3, pointer.x, pointer.y, layout());
    CHECK(layout().nodes[size_t(node)].w > size * 1.3f);
    CHECK_NEAR(middle(node).x, pointer.x, 0.1f);
    CHECK_NEAR(middle(node).y, pointer.y, 0.1f);

    menu.grabWeb(pointer.x, pointer.y);
    menu.dragWeb(pointer.x - 30, pointer.y + 20, layout());
    CHECK_NEAR(middle(node).x, pointer.x - 30, 0.1f);
    menu.zoomWeb(1, pointer.x - 30, pointer.y + 20, layout());
    menu.dragWeb(pointer.x - 30, pointer.y + 20, layout());
    CHECK_NEAR(middle(node).x, pointer.x - 30, 0.1f);
    CHECK_NEAR(middle(node).y, pointer.y + 20, 0.1f);
    menu.releaseWeb();

    menu.zoomWeb(100, pointer.x, pointer.y, layout());
    CHECK_NEAR(menu.view().zoom, 2.5f, 1e-4f);
    for (int n = 0; n < FIRST_DIRECTIONS * NODES_PER_DIRECTION; ++n) {
        menu.focusOn({n});
        menu.showFocus(layout());
        CHECK(layout().nodeAt(middle(n).x, middle(n).y) == (EvolutionNode{n}));
    }
    menu.zoomWeb(-100, pointer.x, pointer.y, layout());
    CHECK_NEAR(menu.view().zoom, 1.0f, 1e-4f);
}

TEST("Entwicklung: Meisterschaft laesst jede Faehigkeit sichtbar wachsen und am Ende glaenzen") {
    for (const auto& entry : abilityLibrary().abilities) {
        const AbilityDefinition& a = *entry;
        const SkillDef full = abilityDef(a.base.id, a.everyNode());
        const SkillDef plain = abilityDef(a.base.id, AbilityBuild{});
        report(masteryTier(full.build) == MASTERY_TIERS && full.accent.spins == std::floor(full.accent.spins), a.base.key);
        report(full.accent.reach > plain.accent.reach || full.accent.reach >= 1.0f, a.base.key);
        size_t shapes = 0;
        AbilityBuild growing;
        int tier = 0;
        for (int target : NODES_FOR_TIER) {
            for (bool grew = true; grew && growing.invested() < target;) {
                grew = false;
                for (int n = 0; n < a.nodeCount() && growing.invested() < target; ++n)
                    if (!growing.has(n) && a.opens(growing, n)) growing = growing.withNode(n), grew = true;
            }
            std::vector<EffectShape> out;
            const SkillDef& grown = abilityDef(a.base.id, growing);
            AbilityVisualController::appendLayers(grown, std::min(0.7f, 0.5f * grown.length), {}, {0, 1}, out);
            ++tier;
            report(masteryTier(growing) == tier && out.size() > shapes, a.base.key + std::string(" Stufe ") + std::to_string(tier));
            shapes = out.size();
        }
        report(shapes < 200, a.base.key + std::string(": zu viele Formen"));
    }
}

TEST("Entwicklung: Bilder und Haltungen passen zur Klasse und bleiben aufgeraeumt") {
    constexpr size_t MAX_STANDING_SHAPES = 18;
    constexpr size_t MAX_MARKER_SHAPES = 12;
    const auto hasKind = [](const std::vector<EffectShape>& shapes, EffectKind kind) {
        return std::any_of(shapes.begin(), shapes.end(), [&](const EffectShape& s) { return s.kind == kind; });
    };
    forEachDefinition([&](const AbilityDefinition& a) {
        const ClassId cls = ClassId(a.classIndex);
        const SkillDef full = abilityDef(a.base.id, a.everyNode());
        if (cls != ClassId::Klinge) report(full.accent.spins == 0, a.id + ": unpassende Drehung fuer diese Klasse");
        std::vector<EffectShape> layers;
        AbilityVisualController::appendLayers(full, std::min(0.7f, full.length * 0.5f), {}, {0, 1}, layers);
        report(layers.size() <= MAX_STANDING_SHAPES, a.id + ": zu viele stehende Formen (" + std::to_string(layers.size()) + ")");
        if (cls == ClassId::Klinge || cls == ClassId::Ronin) report(!hasKind(layers, EffectKind::GearRing), a.id + ": Zahnrad passt nicht zur Klasse");
        if (cls == ClassId::Schuetze) report(!hasKind(layers, EffectKind::Slash), a.id + ": Klingenbogen passt nicht zum Schuetzen");
        for (int m = 0; m < full.markerCount; ++m) {
            std::vector<EffectShape> burst;
            appendMarkerEffect(full, m, {}, 0.08f, burst);
            report(burst.size() <= MAX_MARKER_SHAPES, a.id + ": Marker ueberladen (" + std::to_string(burst.size()) + ")");
            if (cls == ClassId::Schuetze) report(!hasKind(burst, EffectKind::GroundCrack) && !hasKind(burst, EffectKind::Pillar), a.id + ": unpassender Schuetzen-Ausbruch");
        }
    });
    for (const AbilityId id : {AbilityId::PhantomGuard, AbilityId::IronStance}) {
        std::vector<EffectShape> body;
        const SkillDef& plain = abilityDef(id);
        appendBodyEffect(plain, plain.impact * 0.5f, {}, {0, 1}, body);
        report(!hasKind(body, EffectKind::Dome), std::string(plain.key) + ": Kuppel passt nicht zur Paradehaltung");
    }
    const SkillDef& pulse = abilityDef(AbilityId::AetherPulse, everyNode());
    const SkillPose aimPose = skillPose(pulse.id, pulse.impact, 1, everyNode());
    CHECK_NEAR(aimPose.lOut, 0.0f, 1e-4f);
    const SkillDef& plainArc = abilityDef(AbilityId::GreatArc);
    const SkillPose baseRonin = skillPose(plainArc.id, plainArc.impact, 1);
    const SkillPose evolvedRonin = skillPose(plainArc.id, plainArc.impact, 1, everyNode());
    CHECK_NEAR(evolvedRonin.lOut, baseRonin.lOut, 1e-4f);
    CHECK_NEAR(evolvedRonin.rOut, baseRonin.rOut, 1e-4f);
}

TEST("Entwicklung: der Ronin zeichnet Mondsiegel statt Zahnraeder, und der Rauch der Heiler ist gruen") {
    const auto shapesOf = [](const SkillDef& def) {
        std::vector<EffectShape> shapes;
        for (float time = 0.05f; time < def.length; time += 0.1f) {
            AbilityVisualController::appendLayers(def, time, {}, {0, 1}, shapes);
            appendBodyEffect(def, time, {}, {0, 1}, shapes);
        }
        for (int m = 0; m < def.markerCount; ++m) appendMarkerEffect(def, m, {}, 0.08f, shapes);
        for (int k = 0; k < def.triggerCount; ++k) AbilityVisualController::appendTrigger(def, k, def.triggers[size_t(k)].vfx, {}, {2, 1, 0}, 0.1f, shapes);
        for (int part = 0; part <= int(def.zones.size()); ++part) {
            AbilityZone zone;
            zone.ability = def.id, zone.build = def.build, zone.part = part;
            zone.kind = part == 0 ? def.zone.kind : def.zones[size_t(part - 1)].kind;
            zone.time = zone.sinceTick = 0.3f;
            appendZoneEffect(zone, {}, shapes);
        }
        return shapes;
    };
    const auto count = [](const std::vector<EffectShape>& shapes, EffectKind kind) {
        return std::count_if(shapes.begin(), shapes.end(), [&](const EffectShape& s) { return s.kind == kind; });
    };
    forEachDefinition([&](const AbilityDefinition& a) {
        const bool ronin = ClassId(a.classIndex) == ClassId::Ronin;
        for (const AbilityBuild& build : {AbilityBuild{}, buildOf(3, 0, 0), buildOf(0, 3, 0), buildOf(0, 0, 3), a.everyNode()}) {
            const std::vector<EffectShape> shapes = shapesOf(abilityDef(a.base.id, build));
            if (!ronin) report(count(shapes, EffectKind::MoonSeal) == 0, a.id + ": Mondsiegel gehoert dem Ronin");
            if (ronin) report(count(shapes, EffectKind::GroundRune) == 0 && count(shapes, EffectKind::GearRing) == 0, a.id + ": Zahnrad beim Ronin");
            if (ronin && build == a.everyNode()) report(count(shapes, EffectKind::MoonSeal) > 0, a.id + ": kein Mondsiegel");
            if (ClassId(a.classIndex) != ClassId::Feldscher) continue;
            for (const EffectShape& s : shapes)
                if (s.kind == EffectKind::Smoke) report(s.color.y >= s.color.z, a.id + ": violetter Rauch beim Feldscher");
        }
    });
}

TEST("Entwicklung: Themen praegen jede Klasse und mischen sich bei Mehrfachentwicklung") {
    const auto kindsOf = [](const SkillDef& def) {
        std::vector<EffectShape> layers;
        AbilityVisualController::appendLayers(def, std::min(0.6f, def.length * 0.5f), {}, {0, 1}, layers);
        std::set<EffectKind> kinds;
        for (const EffectShape& s : layers) kinds.insert(s.kind);
        return kinds;
    };
    const AbilityId sample[] = {AbilityId::PistonStrike, AbilityId::LanternPulse, AbilityId::TwinArc, AbilityId::AetherPulse, AbilityId::GreatArc};
    for (int c = 0; c < int(ClassId::Count); ++c) {
        const AbilityId id = sample[size_t(c)];
        CHECK_EQ(themeSummary(abilityDef(id)), std::string(classIdentityName(c)));
        const SkillDef d0 = abilityDef(id, buildOf(2, 0, 0));
        const SkillDef d1 = abilityDef(id, buildOf(0, 2, 0));
        const SkillDef d2 = abilityDef(id, buildOf(0, 0, 2));
        CHECK_EQ(themeSummary(d0), std::string(classThemeName(c, 0)));
        CHECK_EQ(themeSummary(d1), std::string(classThemeName(c, 1)));
        CHECK_EQ(themeSummary(d2), std::string(classThemeName(c, 2)));
        const auto k0 = kindsOf(d0), k1 = kindsOf(d1), k2 = kindsOf(d2);
        report(k0 != k1 && k1 != k2 && k0 != k2, std::string(d0.key) + ": Richtungen haben keine eigenen Bildthemen");

        const SkillDef mix01 = abilityDef(id, buildOf(2, 2, 0));
        const auto kmix = kindsOf(mix01);
        for (const EffectKind k : k0) report(kmix.contains(k), std::string(mix01.key) + ": Mischung verliert Thema 0");
        for (const EffectKind k : k1) report(kmix.contains(k), std::string(mix01.key) + ": Mischung verliert Thema 1");
        CHECK(themeSummary(mix01).find(" + ") != std::string::npos);

        const SkillDef full = abilityDef(id, abilityLibrary().find(id)->everyNode());
        for (int d = 0; d < abilityLibrary().find(id)->paths; ++d) CHECK(full.evolution.theme[size_t(d)] > 0.9f);
    }
}

TEST("Entwicklung: jeder Knoten staerkt den Helden, Raenge am meisten") {
    for (int c = 0; c < int(ClassId::Count); ++c) {
        EvolutionProgress progress;
        StatBoosts byHand;
        for (const auto& a : abilityLibrary().abilities) {
            if (a->classIndex != c) continue;
            progress.builds[a->id] = a->everyNode();
            for (int n = 0; n < a->nodeCount(); ++n)
                if (a->everyNode().has(n))
                for (const StatBoost& boost : a->node(n).boosts) byHand.add(boost);
            const StatBoosts own = a->boosts(a->everyNode());
            for (const HeroStat stat : {HeroStat::Attack, HeroStat::Armor, HeroStat::CritChance, HeroStat::CritDamage, HeroStat::Healing, HeroStat::Speed, HeroStat::Recovery})
                report(own.at(stat) > 0, a->id + " staerkt nicht: " + heroStatName(stat));
        }
        const StatBoosts summed = progress.boosts(ClassId(c));
        for (size_t i = 0; i < HERO_STATS; ++i) CHECK_NEAR(summed.amount[i], byHand.amount[i], 1e-3f);
        std::printf("    (%s voll: %s)\n", classDef(ClassId(c)).name, boostSummary(summed).c_str());
        CHECK(progress.boosts(ClassId((c + 1) % int(ClassId::Count))) == StatBoosts{});
    }
    std::array<float, HERO_STATS> largestSmall{}, smallestRank{};
    smallestRank.fill(1000);
    forEachDefinition([&](const AbilityDefinition& a) {
        for (int n = 0; n < a.nodeCount(); ++n)
            for (const StatBoost& b : a.node(n).boosts) {
                float& bound = a.isKey(n) ? smallestRank[size_t(b.stat)] : largestSmall[size_t(b.stat)];
                bound = a.isKey(n) ? std::min(bound, b.amount) : std::max(bound, b.amount);
            }
    });
    for (size_t i = 0; i < HERO_STATS; ++i) CHECK(smallestRank[i] >= largestSmall[i] * 0.999f);
    CHECK_EQ(boostText({HeroStat::Attack, 0.5f}), std::string("+0,5 % Angriff"));
    CHECK_EQ(boostText({HeroStat::Armor, 3}), std::string("+3 Ruestung"));
    CHECK_EQ(boostText({HeroStat::Healing, 0.05f}), std::string("+0,05 Heilung/s"));
}

TEST("Entwicklung: Zustaende und Treffer am Koerper zeichnen gueltige Bilder") {
    std::vector<EffectShape> shapes;
    const auto sound = [&](const char* what) {
        report(!shapes.empty(), std::string(what) + ": kein Bild");
        for (const EffectShape& s : shapes) report(std::isfinite(s.pos.x + s.pos.y + s.pos.z + s.yaw + s.height) && s.size > 0 && s.age >= 0 && s.age <= 1 && s.alpha >= 0 && s.alpha <= 1, what);
        shapes.clear();
    };
    for (const float time : {0.0f, 0.37f, 12.6f}) {
        for (int k = 0; k < 25; ++k) {
            BodyCondition c;
            CHECK(!c.any());
            if (k == 0) c.wound = AbilityId::Shadowstep;
            c.chilled = k == 1, c.dazed = k == 2, c.shielded = k == 3, c.untouchable = k == 4;
            c.pact = k == 5, c.graced = k == 6, c.hallowed = k == 7, c.dazzled = k == 8, c.overclocked = k == 9, c.bound = k == 10, c.nanites = k == 11;
            c.molten = k == 15, c.cowed = k == 16, c.bonded = k == 17, c.undying = k == 18;
            if (k == 12) c.venom = 9;
            if (k == 13) c.notches = 4;
            if (k == 14) c.pressure = MAX_PRESSURE;
            if (k == 19) c.gusts = MAX_GUSTS;
            if (k == 20) c.cuts = MAX_CUTS;
            if (k == 21) c.petals = MAX_PETALS;
            if (k == 22) c.hunted = true, c.huntedSteps = MAX_PREY;
            if (k == 23) c.toxin = MAX_TOXIN_DOSES;
            if (k == 24) c.shaken = true;
            CHECK(c.any());
            appendCondition(c, time, {}, shapes);
            sound("Zustand");
        }
    }
    for (const BodyFlourish kind : {BodyFlourish::LifeSteal, BodyFlourish::Knocked, BodyFlourish::Finisher, BodyFlourish::Revival, BodyFlourish::Frozen, BodyFlourish::Shattered, BodyFlourish::Swapped,
                                    BodyFlourish::Ruptured, BodyFlourish::Collapsed, BodyFlourish::Flashed, BodyFlourish::Slammed, BodyFlourish::LifeFlow, BodyFlourish::WoundTorn, BodyFlourish::BloodPaid, BodyFlourish::Saved, BodyFlourish::MendBeam, BodyFlourish::CoilArc, BodyFlourish::NaniteHop, BodyFlourish::CutsOpen, BodyFlourish::PetalGone, BodyFlourish::PreyFull, BodyFlourish::ToxinSpent, BodyFlourish::Quaked}) {
        for (const float t : {0.2f, 0.5f, 0.8f}) {
            appendFlourish(kind, {}, {2, 0, 1}, t * flourishLife(kind), shapes);
            sound("Treffer");
        }
        appendFlourish(kind, {}, {2, 0, 1}, flourishLife(kind), shapes);
        CHECK(shapes.empty());
    }
}

TEST("Entwicklung: Lebensraub, Rueckstoss, Gnadenstoss und Wiederbelebung melden ihr Bild") {
    const auto seen = [](const char* ability, BodyFlourish kind, bool wounded) {
        const AbilityDefinition& a = *abilityLibrary().find(ability);
        TrainingArena arena = arenaFor(a);
        arena.start(a.slot, a.everyNode());
        for (int i = 0; i < 60 * 8; ++i) {
            if (wounded)
                for (const Actor& other : arena.sim().actors())
                    if (other.faction == Faction::Hostile) arena.sim().find(other.id)->hp = other.maxHp * 0.1f;
            arena.update(FRAME);
            for (const CombatEvent& e : arena.sim().events())
                if (e.type == CombatEvent::Flourish && e.step == uint8_t(kind)) return true;
        }
        return false;
    };
    CHECK(seen("eclipse_dance", BodyFlourish::LifeSteal, false));
    CHECK(seen("twin_arc", BodyFlourish::Ruptured, false));
    CHECK(seen("twin_arc", BodyFlourish::Collapsed, false));
    CHECK(seen("eclipse_dance", BodyFlourish::Flashed, false));
    CHECK(seen("piston_strike", BodyFlourish::Knocked, false));
    CHECK(seen("eclipse_dance", BodyFlourish::Finisher, true));
}

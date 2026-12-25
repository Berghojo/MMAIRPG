#include "game/sim/ability_composer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <tuple>
#include <unordered_map>

#include "game/sim/legendary_defs.hpp"

namespace game {
using mm::Vec3;

namespace {
constexpr float FIRST_MOMENT = 0.02f;
constexpr float CLOSING_GAP = 0.03f;
constexpr float SHOT_SHARE_OF_STAGE = 0.6f;
constexpr float SHORTEST_COOLDOWN = 0.3f;
constexpr float STRONGEST_SHARE = 0.9f;

std::string number(float value) {
    char text[32];
    const float shown = std::abs(value) >= 10 ? std::round(value * 10) / 10 : std::round(value * 100) / 100;
    std::snprintf(text, sizeof text, "%g", double(shown));
    std::string out = text;
    std::replace(out.begin(), out.end(), '.', ',');
    return out;
}

std::string percent(float share) { return number(std::round(share * 100)); }

std::string exact(float value) {
    char text[32];
    std::snprintf(text, sizeof text, "%.6g", double(value));
    return text;
}

bool repeatable(AbilityCue cue) {
    return cue == AbilityCue::Shot || cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Support || cue == AbilityCue::Infuse;
}

std::vector<AbilityMarker> mainEffect(const SkillDef& def) {
    std::vector<AbilityMarker> found;
    for (int i = 0; i < def.markerCount; ++i) {
        const AbilityMarker& m = def.markers[size_t(i)];
        if (!repeatable(m.cue)) continue;
        if (found.empty() || m.time == found.front().time) found.push_back(m);
    }
    return found;
}

void addMarker(SkillDef& def, AbilityMarker marker) {
    if (def.markerCount >= int(MAX_ABILITY_MARKERS)) throw std::length_error(std::string(def.key) + ": zu viele Marker");
    def.markers[size_t(def.markerCount++)] = marker;
}

bool hasFixedMoment(TriggerEvent on) { return on == TriggerEvent::Start || on == TriggerEvent::Effect || on == TriggerEvent::StageEnd || on == TriggerEvent::Finale; }

AbilityVfx pictureOf(const AbilityTrigger& t) {
    if (t.vfx != AbilityVfx::None) return t.vfx;
    switch (t.effect) {
        case TriggerEffect::Burst: return AbilityVfx::Shockwave;
        case TriggerEffect::Volley: return AbilityVfx::SpinRing;
        case TriggerEffect::Chain: return AbilityVfx::Sparks;
        case TriggerEffect::Mend:
        case TriggerEffect::Cleanse: return AbilityVfx::HealRing;
        case TriggerEffect::Shield:
        case TriggerEffect::Guard: return AbilityVfx::DomeBurst;
        case TriggerEffect::Pull: return AbilityVfx::Shockwave;
        case TriggerEffect::Zone: return AbilityVfx::GroundRune;
        case TriggerEffect::Echo: return AbilityVfx::Sparks;
        case TriggerEffect::Refund: return AbilityVfx::Sparks;
        case TriggerEffect::Haste: return AbilityVfx::SteamBlast;
        case TriggerEffect::Empower: return AbilityVfx::InfuseSpiral;
    }
    return AbilityVfx::None;
}

float lastMoment(const SkillDef& def) {
    float last = lastMovement(def);
    for (int i = 0; i < def.markerCount; ++i) last = std::max(last, def.markers[size_t(i)].time);
    return last;
}

/** Legendary gear never keeps its wearer in place any longer than the ability itself does. */
float lastOwnMoment(const SkillDef& def) {
    float last = lastMovement(def);
    for (int i = 0; i < def.markerCount; ++i) {
        const AbilityMarker& m = def.markers[size_t(i)];
        if (m.trigger < 0 || !bornOfGear(def.triggers[size_t(m.trigger)])) last = std::max(last, m.time);
    }
    return last;
}

std::string statName(int stat) { return abilityStats()[size_t(stat)].name; }
}

std::vector<const EvolutionRank*> AbilityComposer::activeRanks(const AbilityDefinition& definition, AbilityBuild build) {
    std::vector<const EvolutionRank*> active;
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (build.has(n)) active.push_back(&definition.node(n));
    return active;
}

void AbilityComposer::sortByPriority(std::vector<const EvolutionRank*>& ranks) {
    std::sort(ranks.begin(), ranks.end(), [](const EvolutionRank* a, const EvolutionRank* b) {
        return std::tie(a->modifier.priority, a->modifier.phase, a->modifier.id) < std::tie(b->modifier.priority, b->modifier.phase, b->modifier.id);
    });
}

ComposedAbility AbilityComposer::compose(AbilityBuild build) const { return compose(build, activeRanks(definition_, build), legendaryModifiers(definition_.base.id, build)); }

ComposedAbility AbilityComposer::compose(AbilityBuild build, std::vector<const EvolutionRank*> ranks, const std::vector<GearModifier>& gear) const {
    ComposedAbility out;
    out.source = &definition_;
    out.def = definition_.base;
    out.def.build = build;
    if (ranks.empty() && gear.empty()) return out;
    sortByPriority(ranks);
    for (const EvolutionRank* r : ranks) out.trace.push_back({&r->modifier, r, 1, -1, -1, {}});
    for (const GearModifier& g : gear) {
        out.trace.push_back({g.modifier, nullptr, g.strength, -1, -1, {}});
        out.def.evolution.colour[size_t(g.modifier->direction)] = g.colour;
    }
    const float baseEffect = out.def.firstEffect();
    std::vector<ModifierOperation> stages;
    for (ModifierTrace& t : out.trace)
        for (const ModifierOperation& o : t.modifier->operations) {
            applyStructure(out, t, o);
            if (o.op == ModifierOp::Stage) stages.push_back(o);
        }
    layOutStages(out.def, stages);
    for (const ModifierOp op : {ModifierOp::Set, ModifierOp::Add, ModifierOp::Multiply})
        for (ModifierTrace& t : out.trace)
            for (const ModifierOperation& o : t.modifier->operations)
                if (o.op == op) applyNumbers(out, t, o);
    placeTriggers(out.def, baseEffect);
    if (!ranks.empty()) settleTimeline(out.def);
    present(out);
    return out;
}

void AbilityComposer::applyStructure(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const {
    SkillDef& def = out.def;
    switch (o.op) {
        case ModifierOp::Set:
        case ModifierOp::Add:
        case ModifierOp::Multiply: return;
        case ModifierOp::Reshape:
            def.motion.mode = o.stage.mode;
            def.motion.height = o.stage.height;
            if (o.stage.mode == MotionMode::Curve) def.motion.bend = o.stage.bend;
            if (o.stage.mode == MotionMode::Teleport) addMarker(def, {def.motion.start, AbilityCue::Blink, AbilityVfx::Smoke, 1, 0});
            trace.steps.push_back(std::string("Bewegung wird ") + motionModeName(o.stage.mode));
            return;
        case ModifierOp::Enable:
            if (o.flag == AbilityFlag::AnyDirection) def.motion.anyDirection = true, trace.steps.push_back("in jede Richtung");
            if (o.flag == AbilityFlag::ThroughBodies) def.motion.throughBodies = true, trace.steps.push_back("durch Koerper hindurch");
            if (o.flag == AbilityFlag::Evasive) def.motion.evasive = true, trace.steps.push_back("unberuehrbar im Lauf");
            if (o.flag == AbilityFlag::Pierce) def.pierce = true, trace.steps.push_back("durchschlagend");
            if (o.flag == AbilityFlag::ZoneFollows) def.zone.follows = true, trace.steps.push_back("Zone folgt");
            return;
        case ModifierOp::Stage:
            if (def.stageCount >= MAX_EXTRA_STAGES) throw std::length_error(trace.modifier->id + ": zu viele Bewegungsstufen");
            trace.firstStage = def.stageCount;
            def.stages[size_t(def.stageCount++)] = o.stage;
            trace.steps.push_back("Stufe " + std::to_string(def.stageCount) + ": " + motionModeName(o.stage.mode) + " " + exact(o.stage.distance) + " m");
            return;
        case ModifierOp::Trigger: {
            if (def.triggerCount >= MAX_TRIGGERS) throw std::length_error(trace.modifier->id + ": zu viele Ausloeser");
            AbilityTrigger t = o.trigger;
            t.damage *= balance_.evolvedDamage * trace.strength;
            t.heal *= balance_.evolvedHealing * trace.strength;
            if (t.effect == TriggerEffect::Shield) t.amount *= trace.strength;
            t.vfx = pictureOf(t);
            if (t.effect == TriggerEffect::Zone) {
                if (def.zoneCount >= MAX_EXTRA_ZONES) throw std::length_error(trace.modifier->id + ": zu viele Zonen");
                ZoneDef zone = o.zone;
                zone.damage *= balance_.evolvedDamage * trace.strength;
                zone.heal *= balance_.evolvedHealing * trace.strength;
                zone.health *= trace.strength;
                t.zone = def.zoneCount;
                def.zones[size_t(def.zoneCount++)] = zone;
            }
            if (trace.firstTrigger < 0) trace.firstTrigger = def.triggerCount;
            def.triggers[size_t(def.triggerCount++)] = t;
            trace.steps.push_back(std::string("Ausloeser ") + triggerEventName(t.on) + " -> " + triggerEffectName(t.effect));
            return;
        }
    }
}

void AbilityComposer::applyNumbers(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const {
    const auto change = [&o](float& value) {
        if (o.op == ModifierOp::Set) value = o.value;
        else if (o.op == ModifierOp::Add) value += o.value;
        else value *= o.value;
    };
    static const int DISTANCE = abilityStatIndex("distance"), TURN_RATE = abilityStatIndex("turnRate");
    float& value = abilityStats()[size_t(o.stat)].of(out.def);
    const float before = value;
    change(value);
    for (int k = 0; k < out.def.stageCount; ++k) {
        MotionDef& stage = out.def.stages[size_t(k)];
        if (o.stat == DISTANCE && o.op == ModifierOp::Multiply) change(stage.distance);
        if (o.stat == TURN_RATE) change(stage.turnRate);
    }
    trace.steps.push_back(statName(o.stat) + " " + exact(before) + " -> " + exact(value));
}

void AbilityComposer::layOutStages(SkillDef& def, const std::vector<ModifierOperation>& stages) const {
    const std::vector<AbilityMarker> main = mainEffect(def);
    float cursor = lastMoment(def);
    for (size_t k = 0; k < stages.size(); ++k) {
        MotionDef& stage = def.stages[k];
        const float pause = stage.start, seconds = stage.end;
        stage.start = cursor + pause;
        stage.end = stage.start + seconds;
        stage.evasive |= def.motion.evasive;
        if (stage.mode == MotionMode::Teleport) addMarker(def, {stage.start, AbilityCue::Blink, AbilityVfx::Smoke, 1, 0, int8_t(k)});
        for (int n = 0; stages[k].recast > 0 && n < stages[k].recasts; ++n)
            for (AbilityMarker m : main) {
                const float share = m.cue == AbilityCue::Shot ? (float(n) + SHOT_SHARE_OF_STAGE) / float(stages[k].recasts) : float(n + 1) / float(stages[k].recasts);
                m.time = stage.start + seconds * share;
                m.scale *= stages[k].recast;
                addMarker(def, m);
            }
        cursor = stage.end;
    }
}

void AbilityComposer::placeTriggers(SkillDef& def, float baseEffect) const {
    const float finale = lastMoment(def);
    for (int i = 0; i < def.triggerCount; ++i) {
        const AbilityTrigger& t = def.triggers[size_t(i)];
        if (!hasFixedMoment(t.on)) continue;
        const bool waitsInTheWorld = bornOfGear(t) && t.delay > 0;
        const float delay = waitsInTheWorld ? 0 : t.delay;
        const AbilityVfx picture = waitsInTheWorld ? AbilityVfx::None : t.vfx;
        const auto place = [&](float time) { addMarker(def, {time + delay, AbilityCue::Evolve, picture, 1, 0, -1, int8_t(i)}); };
        if (t.on == TriggerEvent::Start) place(FIRST_MOMENT);
        if (t.on == TriggerEvent::Effect) place(baseEffect);
        if (t.on == TriggerEvent::Finale) place(bornOfGear(t) ? finale : finale + FIRST_MOMENT);
        if (t.on == TriggerEvent::StageEnd)
            for (int k = -1; k < def.stageCount; ++k) place(motionStage(def, k).end);
    }
    std::stable_sort(def.markers.begin(), def.markers.begin() + def.markerCount, [](const AbilityMarker& a, const AbilityMarker& b) { return a.time < b.time; });
}

void AbilityComposer::settleTimeline(SkillDef& def) const {
    const float free = std::min(def.cancel.moveFrom, def.cancel.chainFrom);
    if (const float late = lastOwnMoment(def) + CLOSING_GAP - free; late > 0) {
        def.cancel.moveFrom += late;
        def.cancel.chainFrom += late;
        def.recovery += late;
        def.length += late;
    }
    if (def.motion.evasive) {
        def.evadeFrom = def.evadeTo > 0 ? std::min(def.evadeFrom, def.motion.start) : def.motion.start;
        def.evadeTo = std::max(def.evadeTo, def.motion.end);
    }
    def.cooldown = std::max(def.cooldown, SHORTEST_COOLDOWN);
    for (float* share : {&def.slow, &def.guard, &def.allyGuard, &def.zone.slow, &def.zone.guard}) *share = std::clamp(*share, 0.0f, STRONGEST_SHARE);
}

void AbilityComposer::crownWithMastery(SkillDef& def) const {
    constexpr float REACH_PER_TIER = 0.15f, SHAKE_PER_TIER = 0.06f, CROUCH_AT_TOP = 0.08f;
    const int tier = masteryTier(def.build);
    if (tier == 0) return;
    def.accent.reach = std::min(1.0f, def.accent.reach + REACH_PER_TIER * float(tier));
    if (tier == MASTERY_TIERS) def.accent.spins += 1, def.accent.crouch += CROUCH_AT_TOP;
    for (int i = 0; i < def.markerCount; ++i)
        if (repeatable(def.markers[size_t(i)].cue)) def.markers[size_t(i)].shake += SHAKE_PER_TIER * float(tier);
}

void AbilityComposer::present(ComposedAbility& out) const {
    EvolutionLook& look = out.def.evolution;
    Vec3 sum{};
    float weight = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) look.colour[size_t(d)] = definition_.directions[size_t(d)].colour;
    for (int node = 0; node < EVOLUTION_NODES; ++node) {
        if (!out.def.build.has(node) || !isMajorNode(node)) continue;
        if (isRankNode(node)) look.rank[size_t(directionOfNode(node))]++;
        sum = sum + definition_.nodeColour(node);
        weight += 1;
    }
    for (const ModifierTrace& t : out.trace) {
        const AbilityModifier& m = *t.modifier;
        look.gears += m.gears, look.arcs += m.arcs, look.embers += m.embers, look.ghosts += m.ghosts;
        look.size += m.size;
        if (!t.rank) continue;
        AnimationAccent& a = out.def.accent;
        a.spins += m.accent.spins, a.lean += m.accent.lean, a.crouch += m.accent.crouch, a.twist += m.accent.twist, a.reach += m.accent.reach;
    }
    crownWithMastery(out.def);
    if (weight > 0) look.blend = sum * (1.0f / weight);
    constexpr float NODES_FOR_FULL_TINT = 30;
    look.strength = std::min(1.0f, float(out.def.build.invested()) / NODES_FOR_FULL_TINT);
}

namespace {
struct BuildHash {
    size_t operator()(const AbilityBuild& build) const {
        const size_t gear = size_t(build.weapon.code) << 8 | build.set.code;
        return std::hash<std::bitset<EVOLUTION_NODES>>{}(build.nodes) ^ (gear * size_t(0x9e3779b97f4a7c15ull));
    }
};

/** Abilities are composed when somebody first uses them. */
class ComposedCache {
public:
    explicit ComposedCache(const AbilityLibrary& library) : library_(library) {
        if (const std::vector<std::string> problems = compositionProblems(library); !problems.empty()) throw std::runtime_error("Die Faehigkeiten passen nicht zusammen: " + problems.front());
    }

    const ComposedAbility* find(AbilityId id, const AbilityBuild& build) {
        const AbilityDefinition* definition = library_.find(id);
        if (!definition && !isGearAbility(id)) return nullptr;
        Table& table = tables_[size_t(id)];
        {
            const std::shared_lock reading(mutex_);
            if (const auto known = table.find(build); known != table.end()) return known->second.get();
        }
        auto made = std::make_unique<const ComposedAbility>(definition ? AbilityComposer(*definition, library_.balance).compose(build) : composeGear(id, build));
        const std::unique_lock writing(mutex_);
        return table.try_emplace(build, std::move(made)).first->second.get();
    }

private:
    ComposedAbility composeGear(AbilityId id, const AbilityBuild& build) const {
        AbilityDefinition bare;
        bare.base.id = bare.base.look = id;
        ComposedAbility composed = AbilityComposer(bare, library_.balance).compose({}, {}, gearAbilityModifiers(id, build));
        composed.source = nullptr;
        composed.def.build = build;
        return composed;
    }

    using Table = std::unordered_map<AbilityBuild, std::unique_ptr<const ComposedAbility>, BuildHash>;
    const AbilityLibrary& library_;
    std::shared_mutex mutex_;
    std::array<Table, 256> tables_;
};
}

const ComposedAbility& composedAbility(AbilityId id, AbilityBuild build) {
    static ComposedCache cache(abilityLibrary());
    static const ComposedAbility neutral;
    const ComposedAbility* found = cache.find(id, build.valid() ? build : build.ranksOnly());
    return found ? *found : neutral;
}

bool offersFeature(const SkillDef& def, AbilityFeature feature) {
    const auto cue = [&](std::initializer_list<AbilityCue> wanted) {
        return std::any_of(def.markers.begin(), def.markers.begin() + def.markerCount, [&](const AbilityMarker& m) { return std::find(wanted.begin(), wanted.end(), m.cue) != wanted.end(); });
    };
    const auto trigger = [&](auto&& test) { return std::any_of(def.triggers.begin(), def.triggers.begin() + def.triggerCount, test); };
    switch (feature) {
        case AbilityFeature::Projectile: return cue({AbilityCue::Shot}) || def.zone.kind == ZoneKind::Drone || trigger([](const AbilityTrigger& t) { return t.effect == TriggerEffect::Volley; });
        case AbilityFeature::Zone: return def.zone.kind != ZoneKind::None;
        case AbilityFeature::Ally: return cue({AbilityCue::Support, AbilityCue::Infuse});
        case AbilityFeature::Strike: return cue({AbilityCue::Strike, AbilityCue::Burst}) || def.pathWidth > 0;
        case AbilityFeature::Guard: return cue({AbilityCue::Guard}) || def.evadeTo > 0;
        case AbilityFeature::Node:
            return def.zone.kind == ZoneKind::Drone ||
                   std::any_of(def.zones.begin(), def.zones.begin() + def.zoneCount, [](const ZoneDef& z) { return z.kind == ZoneKind::Scout || z.kind == ZoneKind::Relay; });
    }
    return false;
}

namespace {
AbilityBuild bareBuild(const AbilityDefinition& a, int node) {
    AbilityBuild build = AbilityBuild{}.withNode(node);
    for (int needed = a.requiredRank(node); needed >= 0; needed = a.requiredRank(needed)) build = build.withNode(needed);
    return build;
}

AbilityBuild everyNode() {
    AbilityBuild all;
    all.nodes.set();
    return all;
}
}

std::vector<std::string> compositionProblems(const AbilityLibrary& library) {
    std::vector<std::string> problems;
    for (const auto& a : library.abilities) {
        const AbilityComposer composer(*a, library.balance);
        for (int node = 0; node < EVOLUTION_NODES; ++node) {
            const AbilityModifier& m = a->node(node).modifier;
            try {
                const SkillDef def = composer.compose(bareBuild(*a, node)).def;
                for (const AbilityFeature f : m.needs)
                    if (!offersFeature(def, f)) problems.push_back(m.id + ": die Faehigkeit bietet nicht, was der Rang braucht");
            } catch (const std::length_error& e) {
                problems.push_back(m.id + ": " + e.what());
            }
        }
        try {
            composer.compose(everyNode());
        } catch (const std::length_error& e) {
            problems.push_back(a->id + ": " + e.what());
        }
    }
    return problems;
}

namespace {
void describeMotion(const std::string& name, const MotionDef& m, std::vector<std::string>& out) {
    out.push_back(name + ".mode=" + motionModeName(m.mode) + "/" + std::to_string(int(m.aim)));
    for (const auto& [key, value] : {std::pair{"distance", m.distance}, {"start", m.start}, {"end", m.end}, {"accelerate", m.accelerate}, {"decelerate", m.decelerate}, {"skew", m.skew},
                                     {"bend", m.bend}, {"height", m.height}, {"turnRate", m.turnRate}})
        out.push_back(name + "." + key + "=" + exact(value));
    out.push_back(name + ".flags=" + std::to_string(int(m.throughBodies) + 2 * int(m.anyDirection) + 4 * int(m.evasive)));
}

void describeZone(const std::string& name, const ZoneDef& z, std::vector<std::string>& out) {
    out.push_back(name + ".kind=" + zoneKindName(z.kind));
    for (const auto& [key, value] : {std::pair{"life", z.life}, {"radius", z.radius}, {"tick", z.tick}, {"heal", z.heal}, {"damage", z.damage}, {"slow", z.slow}, {"guard", z.guard},
                                     {"ahead", z.ahead}, {"pull", z.pull}, {"stun", z.stun}, {"knockback", z.knockback}, {"maxAlive", float(z.maxAlive)}, {"haste", z.haste}, {"health", z.health}})
        out.push_back(name + "." + key + "=" + exact(value));
    out.push_back(name + ".flags=" + std::to_string(int(z.follows) + 2 * int(z.atStart)));
}

void describeTrigger(const std::string& name, const AbilityTrigger& t, std::vector<std::string>& out) {
    out.push_back(name + "=" + triggerEventName(t.on) + ">" + triggerEffectName(t.effect));
    for (const auto& [key, value] : {std::pair{"depth", float(t.depth)}, {"limit", float(t.limit)}, {"count", float(t.count)}, {"every", t.every}, {"delay", t.delay}, {"damage", t.damage},
                                     {"heal", t.heal}, {"amount", t.amount}, {"radius", t.radius}, {"angle", t.angle}, {"seconds", t.seconds}, {"stun", t.stun}, {"slow", t.slow},
                                     {"slowTime", t.slowTime}, {"knockback", t.knockback}, {"zone", float(t.zone)}, {"source", float(t.source)}, {"gather", float(t.gather)}, {"offset", float(t.offset)}})
        out.push_back(name + "." + key + "=" + exact(value));
}
}

std::vector<std::string> describeAbility(const SkillDef& def) {
    std::vector<std::string> out{std::string("id=") + def.key};
    SkillDef copy = def;
    for (const AbilityStat& s : abilityStats()) out.push_back(std::string(s.name) + "=" + exact(s.of(copy)));
    for (const auto& [key, value] : {std::pair{"impact", def.impact}, {"recovery", def.recovery}, {"length", def.length},
                                     {"chainFrom", def.cancel.chainFrom}, {"moveFrom", def.cancel.moveFrom}, {"spins", def.accent.spins}, {"lean", def.accent.lean},
                                     {"crouch", def.accent.crouch}, {"twist", def.accent.twist}, {"reach", def.accent.reach}, {"size", def.evolution.size},
                                     {"gears", float(def.evolution.gears)}, {"arcs", float(def.evolution.arcs)}, {"embers", float(def.evolution.embers)}, {"ghosts", float(def.evolution.ghosts)}})
        out.push_back(std::string(key) + "=" + exact(value));
    out.push_back("flags=" + std::to_string(int(def.pierce) + 2 * int(def.cancel.interruptible)));
    describeMotion("motion", def.motion, out);
    for (int k = 0; k < def.stageCount; ++k) describeMotion("stage" + std::to_string(k), def.stages[size_t(k)], out);
    for (int k = 0; k < def.markerCount; ++k) {
        const AbilityMarker& m = def.markers[size_t(k)];
        out.push_back("marker=" + exact(m.time) + " " + cueName(m.cue) + " x" + exact(m.scale) + " stage" + std::to_string(m.stage) + " trigger" + std::to_string(m.trigger));
    }
    describeZone("zone", def.zone, out);
    for (int k = 0; k < def.zoneCount; ++k) describeZone("zone" + std::to_string(k + 1), def.zones[size_t(k)], out);
    for (int k = 0; k < def.triggerCount; ++k) describeTrigger("trigger" + std::to_string(k), def.triggers[size_t(k)], out);
    return out;
}

uint64_t abilityDigest(const SkillDef& def) {
    constexpr uint64_t FNV_OFFSET = 14695981039346656037ull, FNV_PRIME = 1099511628211ull;
    uint64_t hash = FNV_OFFSET;
    for (const std::string& line : describeAbility(def))
        for (const char c : line) hash = (hash ^ uint8_t(c)) * FNV_PRIME;
    return hash;
}

namespace {
std::map<std::string, float> triggerValues(const AbilityTrigger& t) {
    return {{"damage", t.damage}, {"heal", t.heal}, {"amount", t.amount}, {"radius", t.radius}, {"count", float(t.count)}, {"seconds", t.seconds}, {"stun", t.stun},
            {"slow", t.slow}, {"slowTime", t.slowTime}, {"knockback", t.knockback}, {"every", t.every}, {"limit", float(t.limit)}, {"gather", float(t.gather)}, {"delay", t.delay}};
}
std::map<std::string, float> zoneValues(const ZoneDef& z) {
    return {{"life", z.life}, {"radius", z.radius}, {"damage", z.damage}, {"heal", z.heal}, {"slow", z.slow}, {"guard", z.guard}, {"tick", z.tick}, {"pull", z.pull}, {"stun", z.stun}, {"maxAlive", float(z.maxAlive)}, {"haste", z.haste}, {"health", z.health}};
}

/** "trigger.damage", "zone.life" and "stage.distance" belong to the rank itself, everything else to the whole ability. */
bool placeholderValue(const ComposedAbility& ability, const ModifierTrace& trace, const std::string& name, float& out) {
    const auto pick = [&](const std::map<std::string, float>& values, size_t prefix) {
        const auto found = values.find(name.substr(prefix));
        if (found == values.end()) return false;
        out = found->second;
        return true;
    };
    const AbilityTrigger* trigger = trace.firstTrigger >= 0 ? &ability.def.triggers[size_t(trace.firstTrigger)] : nullptr;
    if (name.starts_with("trigger.")) return trigger && pick(triggerValues(*trigger), 8);
    if (name.starts_with("ground.")) return trigger && trigger->zone >= 0 && pick(zoneValues(ability.def.zones[size_t(trigger->zone)]), 7);
    if (name == "stage.distance" && trace.firstStage >= 0) {
        out = ability.def.stages[size_t(trace.firstStage)].distance;
        return true;
    }
    const int stat = abilityStatIndex(name);
    if (stat < 0) return false;
    SkillDef copy = ability.def;
    out = abilityStats()[size_t(stat)].of(copy);
    return true;
}

const char* motionWords(const MotionDef& m) {
    switch (m.mode) {
        case MotionMode::Lunge: return m.aim == StageAim::Side || m.aim == StageAim::OtherSide ? "Seitausfall" : "Ausfallschritt";
        case MotionMode::Strafe: return "Seitschritt";
        case MotionMode::Backstep: return "Rueckschritt";
        case MotionMode::Dash: return "Sprint";
        case MotionMode::Leap: return "Sprung";
        case MotionMode::Teleport: return "Versetzung";
        case MotionMode::Channel: return "Gang";
        case MotionMode::Curve: return "Bogenlauf";
        case MotionMode::ShieldedAdvance: return "Vormarsch";
    }
    return "";
}

std::string stageWords(const MotionDef& m) {
    std::string words = std::string(motionWords(m)) + " " + number(m.distance) + " m";
    if (m.aim == StageAim::Back) words += " zurueck";
    if (m.aim == StageAim::Origin) words += " zum Ausgangspunkt";
    if (m.aim == StageAim::Target) words += " zum Ziel";
    if (m.anyDirection || m.aim == StageAim::Wish) words += " in jede Richtung";
    std::string traits;
    if (m.turnRate > 0) traits += "lenkbar";
    if (m.evasive) traits += traits.empty() ? "unberuehrbar" : ", unberuehrbar";
    if (m.throughBodies) traits += traits.empty() ? "durch Gegner" : ", durch Gegner";
    return traits.empty() ? words : words + " (" + traits + ")";
}

const char* eventWords(TriggerEvent on) {
    switch (on) {
        case TriggerEvent::Start: return "Beim Start";
        case TriggerEvent::Effect: return "Bei der Wirkung";
        case TriggerEvent::StageEnd: return "Bei jeder Ankunft";
        case TriggerEvent::Finale: return "Zum Abschluss";
        case TriggerEvent::Travel: return "Unterwegs";
        case TriggerEvent::Release: return "Bei jedem Schuss";
        case TriggerEvent::Impact: return "Beim Einschlag";
        case TriggerEvent::Strike: return "Bei jedem Schlagtreffer";
        case TriggerEvent::Hit: return "Je getroffenem Gegner";
        case TriggerEvent::Kill: return "Beim Todesstoss";
        case TriggerEvent::Heal: return "Je erreichtem Verbuendeten";
        case TriggerEvent::ZoneTick: return "Bei jedem Takt der Zone";
        case TriggerEvent::ZoneEnd: return "Wenn die Zone vergeht";
        case TriggerEvent::Warded: return "Bei abgewehrtem Angriff";
    }
    return "";
}

std::string zoneWords(const ZoneDef& z) {
    const char* name = "Zone";
    switch (z.kind) {
        case ZoneKind::Drone: name = "Drohne"; break;
        case ZoneKind::Field: name = "Feld"; break;
        case ZoneKind::Beacon: name = "Bake"; break;
        case ZoneKind::Ward: name = "Barriere"; break;
        case ZoneKind::Aura: name = "Aura"; break;
        case ZoneKind::Scout: name = "Spaehdrohne"; break;
        case ZoneKind::Relay: name = "Energierelais"; break;
        case ZoneKind::Trail: name = "Spur"; break;
        case ZoneKind::Echo: name = "Nachhall"; break;
        case ZoneKind::Vortex: name = "Sog"; break;
        case ZoneKind::Lane: name = "Schnellbahn"; break;
        case ZoneKind::Decoy: name = "Koeder"; break;
        case ZoneKind::Illusion: name = "Trugbild"; break;
        case ZoneKind::None: break;
    }
    std::string words = std::string(name) + " " + number(z.radius) + " m, " + number(z.life) + " s";
    if (z.damage > 0) words += ", " + number(z.damage) + " Schaden";
    if (z.heal > 0) words += ", " + number(z.heal) + " Heilung";
    if (z.guard > 0) words += ", " + percent(z.guard) + " % Schutz";
    if (z.slow > 0) words += ", bremst " + percent(z.slow) + " %";
    if (z.haste > 0) words += ", " + percent(z.haste) + " % schneller";
    if (z.health > 0) words += ", haelt " + number(z.health) + " aus";
    if (z.kind == ZoneKind::Illusion) words += ", wiederholt den naechsten Grundangriff";
    if (z.pull > 0) words += ", zieht heran";
    if (z.stun > 0) words += ", betaeubt";
    return words;
}

std::string triggerWords(const SkillDef& def, const AbilityTrigger& t) {
    const auto within = [&] { return t.radius > 0 ? " im Umkreis " + number(t.radius) + " m" : std::string(); };
    std::string words = std::string(eventWords(t.on)) + ": ";
    switch (t.effect) {
        case TriggerEffect::Burst: words += "Explosion " + number(t.damage) + within(); break;
        case TriggerEffect::Volley: words += number(float(t.count)) + " Geschosse zu " + number(t.damage); break;
        case TriggerEffect::Chain: words += "Blitz auf " + number(float(t.count)) + " Gegner zu " + number(t.damage); break;
        case TriggerEffect::Mend: words += number(t.heal) + " Heilung" + within(); break;
        case TriggerEffect::Shield: words += number(t.amount) + " Schild" + within(); break;
        case TriggerEffect::Guard: words += percent(t.amount) + " % Schutz" + within(); break;
        case TriggerEffect::Pull: words += "zieht Gegner heran" + within(); break;
        case TriggerEffect::Zone: words += zoneWords(def.zones[size_t(t.zone)]); break;
        case TriggerEffect::Echo: words += "Drohnen wiederholen das Geschoss mit " + percent(def.echoShare) + " %"; break;
        case TriggerEffect::Refund:
            words += number(t.seconds) + " s kuerzere Abklingzeit";
            break;
        case TriggerEffect::Haste: words += percent(t.amount) + " % schneller fuer " + number(t.seconds) + " s"; break;
        case TriggerEffect::Empower: words += percent(t.amount) + " % mehr Schaden fuer " + number(t.seconds) + " s"; break;
        case TriggerEffect::Cleanse: words += "nimmt Flueche, Blutungen und Bremsen" + within(); break;
    }
    if (t.stun > 0) words += ", betaeubt " + number(t.stun) + " s";
    if (t.slow > 0) words += ", bremst " + percent(t.slow) + " %";
    return words;
}
}

std::string rankTooltip(const ComposedAbility& ability, const EvolutionRank& rank) { return modifierTooltip(ability, rank.modifier, rank.text); }

std::string modifierTooltip(const ComposedAbility& ability, const AbilityModifier& modifier, const std::string& text) {
    const auto trace = std::find_if(ability.trace.begin(), ability.trace.end(), [&](const ModifierTrace& t) { return t.modifier == &modifier; });
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t close = text[i] == '{' ? text.find('}', i) : std::string::npos;
        if (close == std::string::npos) {
            out += text[i];
            continue;
        }
        std::string name = text.substr(i + 1, close - i - 1);
        const bool share = !name.empty() && name.back() == '%';
        if (share) name.pop_back();
        float value = 0;
        if (trace == ability.trace.end() || !placeholderValue(ability, *trace, name, value)) out += "?";
        else out += share ? percent(value) : number(value);
        i = close;
    }
    return out;
}

std::string movementSummary(const SkillDef& def) {
    std::string words = stageWords(def.motion);
    for (int k = 0; k < def.stageCount; ++k) words += ", dann " + stageWords(def.stages[size_t(k)]);
    return words;
}

std::vector<std::string> effectSummary(const SkillDef& def) {
    std::vector<std::string> lines;
    int shots = 0, strikes = 0;
    for (int i = 0; i < def.markerCount; ++i) {
        shots += def.markers[size_t(i)].cue == AbilityCue::Shot;
        strikes += def.markers[size_t(i)].cue == AbilityCue::Strike || def.markers[size_t(i)].cue == AbilityCue::Burst;
    }
    const auto times = [](int n) { return n > 1 ? number(float(n)) + " x " : std::string(); };
    if (shots > 0) {
        std::string line = times(shots) + number(1 + def.volley) + (def.volley > 0 ? " Geschosse zu " : " Geschoss zu ") + number(def.damage) + " Schaden";
        if (def.pierce || def.pierceBodies > 0) line += ", durchschlagend";
        if (def.homing > 0) line += ", zielsuchend";
        if (def.ricochet > 0) line += ", prallt ueber Drohnen ab";
        lines.push_back(line);
    }
    if (strikes > 0 && def.damage > 0) lines.push_back(times(strikes) + number(def.damage) + " Schaden im Umkreis " + number(def.radius) + " m");
    if (def.pathWidth > 0 && def.damage > 0) lines.push_back("Trifft jeden im Weg mit " + number(def.damage * brushShare(def)));
    if (def.heal > 0) lines.push_back(number(def.heal) + " Heilung" + (def.allyRadius > 0 ? " im Umkreis " + number(def.allyRadius) + " m" : ""));
    if (def.regen > 0) lines.push_back(number(def.regen) + " Heilung je s fuer " + number(def.regenTime) + " s");
    if (def.shield > 0) lines.push_back(number(def.shield) + " Schild");
    if (def.guard > 0) lines.push_back(percent(def.guard) + " % Schutz fuer " + number(def.guardTime) + " s");
    if (def.dot > 0) lines.push_back("Blutung " + number(def.dot) + " je s fuer " + number(def.dotTime) + " s");
    if (def.leech > 0) lines.push_back("Heilt um " + percent(def.leech) + " % des Schadens");
    if (def.stun > 0) lines.push_back("Betaeubt " + number(def.stun) + " s");
    if (def.revive > 0) lines.push_back("Holt Gefallene mit " + percent(def.revive) + " % zurueck");
    if (def.zone.kind != ZoneKind::None) lines.push_back(zoneWords(def.zone) + (def.zone.follows ? ", begleitet" : ""));
    if (def.evadeTo > def.evadeFrom) lines.push_back("Unberuehrbar fuer " + number(def.evadeTo - def.evadeFrom) + " s");
    for (int k = 0; k < def.triggerCount; ++k) lines.push_back(triggerWords(def, def.triggers[size_t(k)]));
    return lines;
}

}  // namespace game

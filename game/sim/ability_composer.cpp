#include "game/sim/ability_composer.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/world_sim.hpp"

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
    return cue == AbilityCue::Shot || cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Support || cue == AbilityCue::Infuse || cue == AbilityCue::Hunt || cue == AbilityCue::Reap;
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

void addMarker(SkillDef& def, const AbilityMarker& marker) {
    if (def.markerCount >= int(MAX_ABILITY_MARKERS)) throw std::length_error(std::string(def.key) + ": zu viele Marker");
    def.markers[size_t(def.markerCount++)] = marker;
}

bool hasFixedMoment(TriggerEvent on) { return on == TriggerEvent::Start || on == TriggerEvent::Effect || on == TriggerEvent::StageEnd || on == TriggerEvent::Finale; }

}

AbilityVfx pictureOf(const AbilityTrigger& t) {
    if (t.vfx != AbilityVfx::None) return t.vfx;
    switch (t.effect) {
        case TriggerEffect::Burst: return AbilityVfx::Shockwave;
        case TriggerEffect::Volley: return AbilityVfx::SpinRing;
        case TriggerEffect::Chain: return AbilityVfx::Sparks;
        case TriggerEffect::Mend: return AbilityVfx::HealRing;
        case TriggerEffect::Shield:
        case TriggerEffect::Guard: return AbilityVfx::DomeBurst;
        case TriggerEffect::Pull: return AbilityVfx::Shockwave;
        case TriggerEffect::Zone: return AbilityVfx::GroundRune;
        case TriggerEffect::Echo: return AbilityVfx::Sparks;
        case TriggerEffect::Refund: return AbilityVfx::Sparks;
        case TriggerEffect::Haste: return AbilityVfx::SteamBlast;
        case TriggerEffect::Empower: return AbilityVfx::InfuseSpiral;
        case TriggerEffect::Mark: return AbilityVfx::Smoke;
        case TriggerEffect::Frost:
        case TriggerEffect::Relieve:
        case TriggerEffect::Decoy: return AbilityVfx::Sparks;
        case TriggerEffect::Freeze:
        case TriggerEffect::ShareArmor: return AbilityVfx::Shockwave;
        case TriggerEffect::Ignite: return AbilityVfx::Sparks;
        case TriggerEffect::Notch: return AbilityVfx::CounterArc;
        case TriggerEffect::Venom: return AbilityVfx::Smoke;
        case TriggerEffect::Pressure:
        case TriggerEffect::Vent: return AbilityVfx::SteamBlast;
        case TriggerEffect::Flash: return AbilityVfx::Sparks;
        case TriggerEffect::Gust: return AbilityVfx::SteamBlast;
        case TriggerEffect::Sever: return AbilityVfx::CounterArc;
        case TriggerEffect::Petal:
        case TriggerEffect::Scatter: return AbilityVfx::Sparks;
        case TriggerEffect::Prey:
        case TriggerEffect::Toxin: return AbilityVfx::Sparks;
        case TriggerEffect::Shake: return AbilityVfx::Shockwave;
        case TriggerEffect::Shade: return AbilityVfx::Smoke;
        case TriggerEffect::Thread: return AbilityVfx::Sparks;
        case TriggerEffect::Tighten: return AbilityVfx::CounterArc;
        case TriggerEffect::Kindle: return AbilityVfx::Sparks;
        case TriggerEffect::Polarize:
        case TriggerEffect::Thorns: return AbilityVfx::Sparks;
        case TriggerEffect::Current:
        case TriggerEffect::Bristle: return AbilityVfx::Shockwave;
        case TriggerEffect::Tide: return AbilityVfx::HealRing;
        case TriggerEffect::Spore: return AbilityVfx::Smoke;
        case TriggerEffect::Spend: return AbilityVfx::SteamBlast;
        case TriggerEffect::Erupt:
        case TriggerEffect::Consume:
        case TriggerEffect::Overheat:
        case TriggerEffect::Weaken: return AbilityVfx::Shockwave;
        case TriggerEffect::Melt: return AbilityVfx::Sparks;
        case TriggerEffect::Bond:
        case TriggerEffect::Undying: return AbilityVfx::DomeBurst;
        case TriggerEffect::Strike: return AbilityVfx::CounterArc;
        case TriggerEffect::Deploy:
        case TriggerEffect::Tether: return AbilityVfx::Sparks;
        case TriggerEffect::Swarm: return AbilityVfx::Sparks;
        case TriggerEffect::Advance: return AbilityVfx::SteamBlast;
        case TriggerEffect::Quicken: return AbilityVfx::Sparks;
        case TriggerEffect::Drain:
        case TriggerEffect::Harvest: return AbilityVfx::Shockwave;
        case TriggerEffect::Pact:
        case TriggerEffect::Overclock: return AbilityVfx::InfuseSpiral;
        case TriggerEffect::Grace: return AbilityVfx::LightPillars;
        case TriggerEffect::BloodBond: return AbilityVfx::HealRing;
        case TriggerEffect::Dazzle:
        case TriggerEffect::Nanites: return AbilityVfx::Sparks;
    }
    return AbilityVfx::None;
}

namespace {
float lastMoment(const SkillDef& def) {
    float last = lastMovement(def);
    for (int i = 0; i < def.markerCount; ++i) last = std::max(last, def.markers[size_t(i)].time);
    return last;
}

std::string statName(int stat) { return abilityStats()[size_t(stat)].name; }
}

std::vector<const EvolutionRank*> AbilityComposer::activeRanks(const AbilityDefinition& definition, const AbilityBuild& build) {
    std::vector<const EvolutionRank*> active;
    for (int n = 0; n < definition.nodeCount(); ++n)
        if (build.has(n)) active.push_back(&definition.node(n));
    for (int d = 0; d < definition.paths; ++d)
        if (const EvolutionDefinition& path = definition.directions[size_t(d)]; path.tiered && build.onPath(d).invested() > 0) active.push_back(&path.ranks[0]);
    return active;
}

void AbilityComposer::sortByPriority(std::vector<const EvolutionRank*>& ranks) {
    std::sort(ranks.begin(), ranks.end(), [](const EvolutionRank* a, const EvolutionRank* b) {
        return std::tie(a->modifier.priority, a->modifier.phase, a->modifier.id) < std::tie(b->modifier.priority, b->modifier.phase, b->modifier.id);
    });
}

ComposedAbility AbilityComposer::compose(const AbilityBuild& build) const { return compose(build, activeRanks(definition_, build)); }

ComposedAbility AbilityComposer::compose(const AbilityBuild& build, std::vector<const EvolutionRank*> ranks) const {
    ComposedAbility out;
    out.source = &definition_;
    out.def = definition_.base;
    out.def.build = build;
    out.def.mastery = definition_.mastery(build);
    if (ranks.empty()) return out;
    sortByPriority(ranks);
    for (const EvolutionRank* r : ranks) {
        out.trace.push_back({&r->modifier, r, -1, -1, {}});
        for (const StatBoost& boost : r->boosts) out.trace.back().steps.push_back(boostText(boost));
    }
    const float plainEffect = out.def.firstEffect();
    std::vector<ModifierOperation> stages;
    for (ModifierTrace& t : out.trace)
        for (const ModifierOperation& o : t.modifier->operations) {
            applyStructure(out, t, o);
            if (o.op == ModifierOp::Stage) stages.push_back(o);
        }
    tuneTriggers(out);
    layOutStages(out.def, stages);
    for (const ModifierOp op : {ModifierOp::Set, ModifierOp::Add, ModifierOp::Multiply})
        for (ModifierTrace& t : out.trace)
            for (const ModifierOperation& o : t.modifier->operations)
                if (o.op == op) applyNumbers(out, t, o);
    const float baseEffect = prolongTravel(out.def, plainEffect);
    hasten(out.def);
    placeTriggers(out.def, baseEffect / out.def.tempo);
    settleTimeline(out.def);
    present(out);
    return out;
}

void AbilityComposer::applyStructure(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const {
    SkillDef& def = out.def;
    switch (o.op) {
        case ModifierOp::Set:
        case ModifierOp::Add:
        case ModifierOp::Multiply:
        case ModifierOp::Tune: return;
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
            if (o.flag == AbilityFlag::Evasive) def.motion.evasive = true, trace.steps.push_back("unverwundbar im Lauf");
            if (o.flag == AbilityFlag::Pierce) def.pierce = true, trace.steps.push_back("durchschlagend");
            if (o.flag == AbilityFlag::FullCircle) {
                def.halfAngle = FULL_CIRCLE_CONE;
                def.waveRange = 0;
                def.range = std::min(def.range, def.motion.distance + def.radius);
                trace.steps.push_back("Rundumhieb statt fliegender Klinge");
            }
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
            t.damage *= balance_.evolvedDamage;
            t.heal *= balance_.evolvedHealing;
            t.vfx = pictureOf(t);
            if (t.effect == TriggerEffect::Zone || t.effect == TriggerEffect::Spore) {
                if (def.zoneCount >= MAX_EXTRA_ZONES) throw std::length_error(trace.modifier->id + ": zu viele Zonen");
                ZoneDef zone = o.zone;
                zone.damage *= balance_.evolvedDamage;
                zone.heal *= balance_.evolvedHealing;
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

/** Shares add up: every node counts from the number the rank brought, whatever other nodes have made of it. */
void AbilityComposer::tuneTriggers(ComposedAbility& out) const {
    SkillDef& def = out.def;
    const auto triggers = def.triggers;
    const auto zones = def.zones;
    for (ModifierTrace& trace : out.trace)
        for (const ModifierOperation& o : trace.modifier->operations) {
            if (o.op != ModifierOp::Tune) continue;
            const TriggerField& field = triggerFields()[size_t(o.field)];
            for (int k = 0; k < def.triggerCount; ++k) {
                if (!tunes(o, trace.modifier->direction, def.triggers[size_t(k)])) continue;
                AbilityTrigger& tuned = def.triggers[size_t(k)];
                AbilityTrigger plain = triggers[size_t(k)];
                ZoneDef none, plainGround = plain.zone >= 0 ? zones[size_t(plain.zone)] : none;
                ZoneDef& ground = tuned.zone >= 0 ? def.zones[size_t(tuned.zone)] : none;
                const float gain = field.of(plain, plainGround) * o.value;
                if (gain == 0) continue;
                field.of(tuned, ground) += gain;
                trace.steps.push_back(std::string(triggerEffectName(tuned.effect)) + "." + field.name + " +" + exact(gain));
            }
        }
}

bool AbilityComposer::tunes(const ModifierOperation& o, int direction, const AbilityTrigger& t) {
    return t.source == direction && t.effect == o.trigger.effect && (o.anyMoment || t.on == o.trigger.on);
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
                m.recast = true;
                addMarker(def, m);
            }
        cursor = stage.end;
    }
}

float AbilityComposer::prolongTravel(SkillDef& def, float baseEffect) const {
    if (def.travelTime <= 0) return baseEffect;
    const float start = def.motion.start, end = def.motion.end, stretch = (end - start + def.travelTime) / std::max(end - start, FIRST_MOMENT);
    const auto later = [&](float& moment) {
        if (moment >= end) moment += def.travelTime;
        else if (moment > start) moment = start + (moment - start) * stretch;
    };
    for (float* moment : {&def.impact, &def.recovery, &def.length, &def.cancel.chainFrom, &def.cancel.moveFrom, &def.motion.end, &baseEffect}) later(*moment);
    for (int k = 0; k < def.stageCount; ++k) later(def.stages[size_t(k)].start), later(def.stages[size_t(k)].end);
    for (int i = 0; i < def.markerCount; ++i) later(def.markers[size_t(i)].time);
    return baseEffect;
}

void AbilityComposer::hasten(SkillDef& def) const {
    if (def.tempo == 1) return;
    const auto sooner = [&](auto&... moments) { ((moments /= def.tempo), ...); };
    sooner(def.impact, def.recovery, def.length, def.cancel.chainFrom, def.cancel.moveFrom, def.evadeFrom, def.evadeTo, def.charge.at, def.motion.start, def.motion.end);
    for (int k = 0; k < def.stageCount; ++k) sooner(def.stages[size_t(k)].start, def.stages[size_t(k)].end);
    for (int i = 0; i < def.markerCount; ++i) sooner(def.markers[size_t(i)].time);
}

void AbilityComposer::placeTriggers(SkillDef& def, float baseEffect) const {
    const float finale = lastMoment(def) + FIRST_MOMENT;
    for (int i = 0; i < def.triggerCount; ++i) {
        const AbilityTrigger& t = def.triggers[size_t(i)];
        if (!hasFixedMoment(t.on)) continue;
        const auto place = [&](float time) { addMarker(def, {time + t.delay, AbilityCue::Evolve, t.vfx, 1, 0, -1, int8_t(i)}); };
        if (t.on == TriggerEvent::Start) place(FIRST_MOMENT);
        if (t.on == TriggerEvent::Effect) place(baseEffect);
        if (t.on == TriggerEvent::Finale) place(finale);
        if (t.on == TriggerEvent::StageEnd)
            for (int k = -1; k < def.stageCount; ++k) place(motionStage(def, k).end);
    }
    std::stable_sort(def.markers.begin(), def.markers.begin() + def.markerCount, [](const AbilityMarker& a, const AbilityMarker& b) { return a.time < b.time; });
}

namespace {
/** A second row of bombs, a splinter of a mine or the golem carries on what the other ranks made of the ability's own zone. */
void inherit(const SkillDef& def, ZoneDef& zone) {
    zone.heir |= zone.kind == ZoneKind::Golem && def.legacy > 0;
    if (!zone.heir) return;
    const ZoneDef& own = def.zone;
    for (float ZoneDef::*trait : {&ZoneDef::stun, &ZoneDef::knockback, &ZoneDef::toss, &ZoneDef::crash, &ZoneDef::domino}) zone.*trait = std::max(zone.*trait, own.*trait);
    if (zone.kind == ZoneKind::Mine) zone.crawl = std::max(zone.crawl, own.crawl);
    if (zone.kind == ZoneKind::Golem || zone.kind == ZoneKind::Airstrike) zone.last = std::max(zone.last, own.last);
    if (zone.kind == ZoneKind::Airstrike) zone.solo = own.solo * float(zone.bombs()) / float(std::max(own.bombs(), 1));
}
}  // namespace

void AbilityComposer::settleTimeline(SkillDef& def) const {
    const float free = std::min(def.cancel.moveFrom, def.cancel.chainFrom);
    constexpr float RISING_CUT_ENDS = 0.4f;
    const bool rises = std::any_of(def.zones.begin(), def.zones.begin() + def.zoneCount, [](const ZoneDef& z) { return z.kind == ZoneKind::Rift; });
    if (const float late = lastMoment(def) + (rises ? RISING_CUT_ENDS : CLOSING_GAP) - free; late > 0) {
        def.cancel.moveFrom += late;
        def.cancel.chainFrom += late;
        def.recovery += late;
        def.length += late;
    }
    if (def.motion.evasive) {
        def.evadeFrom = def.evadeTo > 0 ? std::min(def.evadeFrom, def.motion.start) : def.motion.start;
        def.evadeTo = std::max(def.evadeTo, def.motion.end);
    }
    for (int k = 0; k < def.zoneCount; ++k)
        if (def.zones[size_t(k)].kind == ZoneKind::Echo) def.zones[size_t(k)].radius += def.echoRadius;
    for (int k = 0; k < def.zoneCount; ++k) inherit(def, def.zones[size_t(k)]);
    def.cooldown = std::max(def.cooldown, SHORTEST_COOLDOWN);
    for (float* share : {&def.slow, &def.guard, &def.allyGuard, &def.zone.slow, &def.zone.guard}) *share = std::clamp(*share, 0.0f, STRONGEST_SHARE);
}

void AbilityComposer::growWithMastery(SkillDef& def) const {
    constexpr float SHAKE_PER_TIER = 0.03f, MAX_MASTERY_SHAKE = 0.14f;
    const int tier = def.mastery;
    if (tier == 0) return;
    const float tiers = float(tier);
    switch (classOfAbility(def.look)) {
        case ClassId::Bollwerk:
            def.accent.crouch += 0.022f * tiers;
            def.accent.lean += 0.03f * tiers;
            def.accent.reach = std::min(1.0f, def.accent.reach + 0.08f * tiers);
            break;
        case ClassId::Feldscher:
            def.accent.reach = std::min(1.0f, def.accent.reach + 0.09f * tiers);
            def.accent.twist += 0.035f * tiers;
            break;
        case ClassId::Klinge:
            def.accent.crouch += 0.018f * tiers;
            def.accent.twist += 0.06f * tiers;
            def.accent.reach = std::min(1.0f, def.accent.reach + 0.10f * tiers);
            if (tier == MASTERY_TIERS && (def.look == AbilityId::Whirlwind || def.look == AbilityId::EclipseDance)) def.accent.spins += 1;
            break;
        case ClassId::Schuetze:
            def.accent.crouch += 0.015f * tiers;
            def.accent.lean += 0.025f * tiers;
            def.accent.reach = std::min(1.0f, def.accent.reach + 0.06f * tiers);
            break;
        case ClassId::Ronin:
            def.accent.crouch += 0.02f * tiers;
            def.accent.twist += 0.075f * tiers;
            def.accent.reach = std::min(1.0f, def.accent.reach + 0.09f * tiers);
            break;
        case ClassId::Count: break;
    }
    const float bonusShake = std::min(MAX_MASTERY_SHAKE, SHAKE_PER_TIER * tiers);
    for (int i = 0; i < def.markerCount; ++i)
        if (repeatable(def.markers[size_t(i)].cue)) def.markers[size_t(i)].shake += bonusShake;
}

void AbilityComposer::present(ComposedAbility& out) const {
    constexpr float RANK_WEIGHT = 0.28f, FACET_WEIGHT = 0.06f;
    EvolutionLook& look = out.def.evolution;
    int tiers = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) look.colour[size_t(d)] = definition_.directions[size_t(d)].colour;
    for (int node = 0; node < definition_.nodeCount(); ++node) {
        if (!out.def.build.has(node)) continue;
        const size_t direction = size_t(directionOfNode(node));
        look.rank[direction] += definition_.isKey(node) ? 1 : 0;
        look.theme[direction] += definition_.isKey(node) ? RANK_WEIGHT : FACET_WEIGHT;
        tiers += definition_.tiered(node) ? 1 : 0;
    }
    Vec3 sum{};
    float weight = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) {
        look.theme[size_t(d)] = std::clamp(look.theme[size_t(d)], 0.0f, 1.0f);
        sum = sum + look.colour[size_t(d)] * look.theme[size_t(d)];
        weight += look.theme[size_t(d)];
    }
    for (const ModifierTrace& t : out.trace) {
        const AbilityModifier& m = *t.modifier;
        look.gears += m.gears, look.arcs += m.arcs, look.embers += m.embers, look.ghosts += m.ghosts;
        look.size += m.size;
        AnimationAccent& a = out.def.accent;
        a.spins += m.accent.spins, a.lean += m.accent.lean, a.crouch += m.accent.crouch, a.twist += m.accent.twist, a.reach += m.accent.reach;
    }
    AnimationAccent& accent = out.def.accent;
    accent.lean += 0.08f * look.theme[0];
    accent.twist += 0.14f * look.theme[1];
    accent.reach = std::min(1.0f, accent.reach + 0.16f * look.theme[1]);
    if (classOfAbility(out.def.look) != ClassId::Feldscher) accent.crouch += 0.045f * look.theme[2];
    else accent.reach = std::min(1.0f, accent.reach + 0.12f * look.theme[2]);
    growWithMastery(out.def);
    if (weight > 0) look.blend = sum * (1.0f / weight);
    constexpr float NODES_FOR_FULL_TINT = 30;
    look.strength = std::min(1.0f, float(out.def.build.invested()) / (tiers > 0 ? float(EVOLUTION_RINGS) : NODES_FOR_FULL_TINT));
}

namespace {
class ComposedCache {
public:
    explicit ComposedCache(const AbilityLibrary& library) : library_(library) {
        if (const std::vector<std::string> problems = compositionProblems(library); !problems.empty()) throw std::runtime_error("Die Faehigkeiten passen nicht zusammen: " + problems.front());
    }

    const ComposedAbility* find(AbilityId id, const AbilityBuild& build) {
        const AbilityDefinition* definition = library_.find(id);
        if (!definition) return nullptr;
        Table& table = tables_[size_t(id)];
        {
            const std::shared_lock reading(mutex_);
            if (const auto known = table.find(build.nodes); known != table.end()) return known->second.get();
        }
        auto made = std::make_unique<const ComposedAbility>(AbilityComposer(*definition, library_.balance).compose(build));
        const std::unique_lock writing(mutex_);
        return table.try_emplace(build.nodes, std::move(made)).first->second.get();
    }

private:
    using Table = std::unordered_map<std::bitset<EVOLUTION_NODES>, std::unique_ptr<const ComposedAbility>>;
    const AbilityLibrary& library_;
    std::shared_mutex mutex_;
    std::array<Table, 256> tables_;
};
}

// cppcheck-suppress passedByValue
const ComposedAbility& composedAbility(AbilityId id, AbilityBuild build) {
    static ComposedCache cache(abilityLibrary());
    static const ComposedAbility neutral;
    const ComposedAbility* found = cache.find(id, build);
    return found ? *found : neutral;
}

bool offersFeature(const SkillDef& def, AbilityFeature feature) {
    const auto cue = [&](std::initializer_list<AbilityCue> wanted) {
        return std::any_of(def.markers.begin(), def.markers.begin() + def.markerCount, [&](const AbilityMarker& m) { return std::find(wanted.begin(), wanted.end(), m.cue) != wanted.end(); });
    };
    const auto trigger = [&](auto&& test) { return std::any_of(def.triggers.begin(), def.triggers.begin() + def.triggerCount, test); };
    switch (feature) {
        case AbilityFeature::Projectile: return cue({AbilityCue::Shot, AbilityCue::Wave}) || def.waveRange > 0 || def.zone.kind == ZoneKind::Drone || trigger([](const AbilityTrigger& t) { return t.effect == TriggerEffect::Volley; });
        case AbilityFeature::Zone: return def.zone.kind != ZoneKind::None;
        case AbilityFeature::Ally: return cue({AbilityCue::Support, AbilityCue::Infuse});
        case AbilityFeature::Strike: return cue({AbilityCue::Strike, AbilityCue::Burst, AbilityCue::Hunt, AbilityCue::Reap}) || def.pathWidth > 0 || trigger([](const AbilityTrigger& t) { return t.effect == TriggerEffect::Strike; });
        case AbilityFeature::Guard: return cue({AbilityCue::Guard}) || def.evadeTo > 0;
        case AbilityFeature::Node:
            return def.zone.kind == ZoneKind::Drone ||
                   std::any_of(def.zones.begin(), def.zones.begin() + def.zoneCount, [](const ZoneDef& z) { return z.kind == ZoneKind::Scout || z.kind == ZoneKind::Relay || z.kind == ZoneKind::Wingman || z.kind == ZoneKind::Lens; });
    }
    return false;
}

namespace {
bool strengthensNothing(const ModifierTrace& t) {
    const auto& all = t.modifier->operations;
    return std::any_of(all.begin(), all.end(), [](const ModifierOperation& o) { return o.op == ModifierOp::Tune; }) &&
           std::none_of(t.steps.begin(), t.steps.end(), [](const std::string& s) { return s.find(" +") != std::string::npos && s.find('.') != std::string::npos; });
}

AbilityBuild bareBuild(const AbilityDefinition& a, int node) {
    AbilityBuild build = AbilityBuild{}.withNode(node);
    for (int needed = a.requiredRank(node); needed >= 0; needed = a.requiredRank(needed)) build = build.withNode(needed);
    return build;
}

}

std::vector<std::string> compositionProblems(const AbilityLibrary& library) {
    std::vector<std::string> problems;
    for (const auto& a : library.abilities) {
        const AbilityComposer composer(*a, library.balance);
        for (int node = 0; node < a->nodeCount(); ++node) {
            const AbilityModifier& m = a->node(node).modifier;
            try {
                const ComposedAbility bare = composer.compose(bareBuild(*a, node));
                const SkillDef& def = bare.def;
                for (const ModifierTrace& t : bare.trace)
                    if (a->tiered(node) && t.modifier == &m && strengthensNothing(t)) problems.push_back(m.id + " (" + a->node(node).name + "): verstaerkt nichts, was ohne andere Knoten wirkt");
                for (const AbilityFeature f : m.needs)
                    if (!offersFeature(def, f)) problems.push_back(m.id + ": die Faehigkeit bietet nicht, was der Rang braucht");
            } catch (const std::length_error& e) {
                problems.push_back(m.id + ": " + e.what());
            }
        }
        try {
            const auto whole = composer.compose(a->everyNode());
            for (const ModifierTrace& t : whole.trace)
                if (strengthensNothing(t)) problems.push_back(t.modifier->id + ": verstaerkt nichts, was der Pfad kann");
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
                                     {"bend", m.bend}, {"height", m.height}, {"turnRate", m.turnRate}, {"brush", m.brush}})
        out.push_back(name + "." + key + "=" + exact(value));
    out.push_back(name + ".flags=" + std::to_string(int(m.throughBodies) + 2 * int(m.anyDirection) + 4 * int(m.evasive)));
}

void describeZone(const std::string& name, const ZoneDef& z, std::vector<std::string>& out) {
    out.push_back(name + ".kind=" + zoneKindName(z.kind));
    for (const auto& [key, value] : {std::pair{"life", z.life}, {"radius", z.radius}, {"tick", z.tick}, {"heal", z.heal}, {"damage", z.damage}, {"slow", z.slow}, {"guard", z.guard}, {"burn", z.burn}, {"burnTime", z.burnTime},
                                     {"ahead", z.ahead}, {"pull", z.pull}, {"stun", z.stun}, {"knockback", z.knockback}, {"shield", z.shield}, {"growth", z.growth}, {"growSeconds", z.growSeconds}, {"fuse", z.fuse}, {"fuel", z.fuel}, {"frost", float(z.frost)}, {"freeze", z.freeze}, {"venom", float(z.venom)}, {"maxAlive", z.maxAlive},
                                     {"toss", z.toss}, {"crash", z.crash}, {"domino", z.domino}, {"crawl", z.crawl}, {"shots", z.shots}, {"solo", z.solo}, {"last", z.last}, {"turn", z.turn}, {"drain", z.drain}, {"dazzle", z.dazzle}, {"seeks", z.seeks}, {"repels", z.repels}, {"batted", z.batted}})
        out.push_back(name + "." + key + "=" + exact(value));
    out.push_back(name + ".flags=" + std::to_string(int(z.follows) + 2 * int(z.atStart) + 4 * int(z.shatters) + 8 * int(z.heir)));
}

void describeTrigger(const std::string& name, const AbilityTrigger& t, std::vector<std::string>& out) {
    out.push_back(name + "=" + triggerEventName(t.on) + ">" + triggerEffectName(t.effect));
    for (const auto& [key, value] : {std::pair{"depth", float(t.depth)}, {"limit", float(t.limit)}, {"count", float(t.count)}, {"every", t.every}, {"delay", t.delay}, {"damage", t.damage},
                                     {"heal", t.heal}, {"amount", t.amount}, {"radius", t.radius}, {"angle", t.angle}, {"seconds", t.seconds}, {"stun", t.stun}, {"slow", t.slow},
                                     {"burn", t.burn}, {"burnTime", t.burnTime}, {"slowTime", t.slowTime}, {"knockback", t.knockback}, {"iced", t.iced}, {"charged", t.charged}, {"venom", float(t.venom)}, {"later", t.later}, {"resource", float(t.resource)}, {"flags", float(int(t.full))}, {"zone", float(t.zone)}, {"source", float(t.source)}})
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
                                     {"gears", float(def.evolution.gears)}, {"arcs", float(def.evolution.arcs)}, {"embers", float(def.evolution.embers)}, {"ghosts", float(def.evolution.ghosts)},
                                     {"theme0", def.evolution.theme[0]}, {"theme1", def.evolution.theme[1]}, {"theme2", def.evolution.theme[2]},
                                     {"breathGain", float(def.breath.gain)}, {"breathParry", float(def.breath.parry)}, {"breathPower", def.breath.power},
                                     {"chargeAt", def.charge.at}, {"chargeSeconds", def.charge.seconds}, {"chargeWalk", def.charge.walk}, {"chargeDamage", def.charge.damage},
                                     {"chargeSize", def.charge.size}, {"chargeKnockback", def.charge.knockback}, {"chargeReach", def.charge.reach}, {"chargeSpread", def.charge.spread}})
        out.push_back(std::string(key) + "=" + exact(value));
    out.push_back("flags=" + std::to_string(int(def.pierce) + 2 * int(def.cancel.interruptible) + 4 * int(def.parries)));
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
            {"slow", t.slow}, {"slowTime", t.slowTime}, {"knockback", t.knockback}, {"burn", t.burn}, {"burnTime", t.burnTime}, {"every", t.every}, {"delay", t.delay}, {"limit", float(t.limit)}, {"later", t.later}, {"iced", t.iced}, {"venom", float(t.venom)}, {"full", t.heal * t.charged}};
}
std::map<std::string, float> zoneValues(const ZoneDef& z) {
    return {{"solo", z.solo}, {"soloDamage", z.solo * z.damage}, {"life", z.life}, {"radius", z.radius}, {"damage", z.damage}, {"heal", z.heal}, {"slow", z.slow}, {"guard", z.guard}, {"burn", z.burn}, {"burnTime", z.burnTime}, {"tick", z.tick}, {"pull", z.pull}, {"stun", z.stun}, {"knockback", z.knockback}, {"shield", z.shield}, {"maxAlive", z.maxAlive}, {"toss", z.toss}, {"crash", z.crash}, {"domino", z.domino}, {"crawl", z.crawl}, {"shots", z.shots}, {"bombs", float(z.bombs())}, {"grown", z.radius + z.growth}, {"freeze", z.freeze}, {"frost", float(z.frost)}, {"venom", float(z.venom)}, {"fuse", z.fuse}, {"fuel", z.fuel}, {"drain", z.drain}, {"dazzle", z.dazzle}, {"seeks", z.seeks}, {"most", z.damage + z.fuel * float(MOST_RIFT_FUEL)}};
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
    if (name.starts_with("ground.")) {
        const AbilityTrigger* end = ability.def.triggers.data() + ability.def.triggerCount;
        while (trigger && trigger != end && trigger->zone < 0) ++trigger;
        return trigger && trigger != end && pick(zoneValues(ability.def.zones[size_t(trigger->zone)]), 7);
    }
    if (name == "zone.soloDamage") return pick(zoneValues(ability.def.zone), 5);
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
        case MotionMode::Grapple: return "Seilzug";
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
    if (m.evasive) traits += traits.empty() ? "unverwundbar" : ", unverwundbar";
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
        case TriggerEvent::MarkBurst: return "Platzt ein Mal";
        case TriggerEvent::ArmorDodge: return "Beim Ausweichen in der Ruestung";
        case TriggerEvent::ArmorBeat: return "Im Takt der Ruestung";
        case TriggerEvent::Prelude: return "Beim ersten Druck";
        case TriggerEvent::ArmorEnd: return "Endet die Ruestung";
        case TriggerEvent::ArmorStruck: return "Wird ein Traeger der Ruestung geschlagen";
        case TriggerEvent::Shattered: return "Zersplittert ein Gefrorener";
        case TriggerEvent::DecoyEnd: return "Zerspringt der Eisklon";
        case TriggerEvent::Overheated: return "Platzt ein Ueberhitzter";
        case TriggerEvent::Ruptured: return "Reisst ein Gegner auf";
        case TriggerEvent::Collapsed: return "Bricht ein Vergifteter zusammen";
        case TriggerEvent::PoisonDeath: return "Stirbt ein Vergifteter";
        case TriggerEvent::Flight: return "Auf der Flugbahn";
        case TriggerEvent::ArmorHit: return "Bei jedem Treffer in der Ruestung";
        case TriggerEvent::Heal: return "Je erreichtem Verbuendeten";
        case TriggerEvent::ZoneTick: return "Bei jedem Takt der Zone";
        case TriggerEvent::ZoneEnd: return "Wenn die Zone vergeht";
        case TriggerEvent::Deployed: return "Beim Legen";
        case TriggerEvent::Hooked: return "Beisst der Haken";
        case TriggerEvent::TetherBeat: return "Bei jedem Stromstoss am Seil";
        case TriggerEvent::TetherEnd: return "Loest sich das Seil";
        case TriggerEvent::Passive: return "Immer";
        case TriggerEvent::Laid: return "Setzt die Krabbeldrohne etwas ab";
        case TriggerEvent::Spotted: return "Sichtet die Drohne ein Ziel";
        case TriggerEvent::Riddled: return "Bei genug Schrot in einem Gegner";
        case TriggerEvent::Crashed: return "Beim Aufprall auf Gegner oder Wand";
        case TriggerEvent::BlastJump: return "Beim Raketensprung";
        case TriggerEvent::ZoneStrike: return "Bei jedem Angriff aus der Zone";
        case TriggerEvent::FieldCollapsed: return "Ist die Zone zusammengezogen";
        case TriggerEvent::RideEnd: return "Kommt jemand am Seilende an";
        case TriggerEvent::Warded: return "Bei abgewehrtem Angriff";
        case TriggerEvent::Saved: return "Rettet der Schutzengel jemanden";
        case TriggerEvent::Pulse: return "Bei jedem Puls";
        case TriggerEvent::Slammed: return "Prallt ein Geworfener auf";
        case TriggerEvent::Gale: return "Entladen sich deine Boeen";
        case TriggerEvent::Severed: return "Oeffnen sich verborgene Schnitte";
        case TriggerEvent::PetalLost: return "Faengt eine Bluete einen Treffer ab";
        case TriggerEvent::PreyFull: return "Erreicht deine Beute 10 Stufen";
        case TriggerEvent::ToxinSpent: return "Legt ein Vergifteter 12 m zurueck";
        case TriggerEvent::Quaked: return "Birst ein Erschuetterter";
        case TriggerEvent::ShadeStruck: return "Trifft dein Schatten";
        case TriggerEvent::ThreadCut: return "Schneidet ein Faden";
        case TriggerEvent::BurntOut: return "Faellt ein reifer Gegner durch einen Hieb";
        case TriggerEvent::Clashed: return "Krachen Geladene zusammen";
        case TriggerEvent::Undertow: return "Endet der Strom";
        case TriggerEvent::ThornStruck: return "Sticht eine Dorne zurueck";
        case TriggerEvent::Flooded: return "Bringt die Flut viel Leben auf einmal zurueck";
        case TriggerEvent::Sprouted: return "Sprosst ein Heilpilz";
        case TriggerEvent::MushroomEaten: return "Isst jemand einen Heilpilz";
        case TriggerEvent::Zephyr: return "Bei einem Heilsturm";
        case TriggerEvent::Caught: return "Kehrt die Klinge zu dir zurueck";
    }
    return "";
}

std::string zoneWords(const ZoneDef& z, bool burns) {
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
        case ZoneKind::Steam: name = "Dampfwolke, haelt Geschosse auf,"; break;
        case ZoneKind::Clones: return number(float(AIR_CLONES)) + " Eisklone in der Luft, " + number(z.life) + " s, je Hieb " + number(z.damage) + " Schaden";
        case ZoneKind::Stillness:
            return "Stillstand " + number(z.radius) + " m, " + number(z.fuse) + " s: Gegner und Geschosse erstarren, der gesammelte Schaden bricht mit " + number(z.damage) + " weiterem auf einmal aus";
        case ZoneKind::Fire: name = "Lavaboden"; break;
        case ZoneKind::Rift:
            return "Glutriss " + number(z.radius) + " m: nach " + number(z.fuse) + " s Explosion mit " + number(z.damage) + " Schaden, je Brennendem +" + number(z.fuel) + ", hoechstens " +
                   number(z.damage + z.fuel * float(MOST_RIFT_FUEL));
        case ZoneKind::Mine: return "Mine: " + number(z.damage) + " Schaden im Umkreis " + number(z.radius) + " m, hoechstens " + number(z.maxAlive) + " zugleich" + (z.stun > 0 ? ", betaeubt " + number(z.stun) + " s" : std::string()) +
                                    std::string() + (z.crawl > 0 ? ", krabbelt auf Gegner zu" : "") + (z.shots > 0 ? ", schiesst mit " + number(z.shots) + " Schaden" : std::string());
        case ZoneKind::Wingman: return z.damage > 0 ? "Drohnen, die alle " + number(z.tick) + " s selbst mit " + number(z.damage) + " Schaden schiessen" : "Begleitdrohne, " + number(z.life) + " s";
        case ZoneKind::Layer: return "Krabbeldrohne, " + number(z.life) + " s, setzt alle " + number(z.tick) + " s etwas ab";
        case ZoneKind::Spotter: return "Beobachterdrohne, " + number(z.life) + " s, ruft alle " + number(z.tick) + " s einen kleinen Luftschlag";
        case ZoneKind::Dud: return "Blindgaenger: " + number(z.damage) + " Schaden im Umkreis " + number(z.radius) + " m, liegt " + number(z.life) + " s";
        case ZoneKind::Charged: name = "Geladene Zone"; break;
        case ZoneKind::Hauler: return "Hakendrohne, " + number(z.life) + " s, zieht alle " + number(z.tick) + " s Gegner aus " + number(z.radius) + " m heran, " + number(z.damage) + " Schaden";
        case ZoneKind::Cage: return "Drohnenkaefig " + number(z.radius) + " m, " + number(z.life) + " s, haelt Gegner fest, Schwere nehmen " + percent(z.expose) + " % mehr Schaden";
        case ZoneKind::Winch: return "Seilwinde, " + number(z.life) + " s";
        case ZoneKind::Lens: return "Linsendrohne in der Schusslinie";
        case ZoneKind::Storm: return "Gewitter " + number(z.radius) + " m, " + number(z.life) + " s, je Blitz " + number(z.damage) + " Schaden";
        case ZoneKind::Golem: return "Golem, kaempft " + number(z.life - z.fuse) + " s, je Schlag " + number(z.damage) + " Schaden";
        case ZoneKind::Screen: name = "Drohnenschirm, haelt Geschosse auf,"; break;
        case ZoneKind::Airstrike: return number(float(z.bombs())) + " Bomben mit je " + number(z.damage) + " Schaden im Umkreis " + number(z.radius) + " m";
        case ZoneKind::Ice: name = "Eisflaeche"; break;
        case ZoneKind::Miasma: name = "Giftwolke"; break;
        case ZoneKind::Wall: return "Eisbarriere " + number(2 * z.radius) + " m breit, " + number(z.life) + " s, haelt Geschosse und Gegner auf" + (z.freeze > 0 ? ", zerfaellt und friert Nahe " + number(z.freeze) + " s ein" : std::string());
        case ZoneKind::Blood: name = "Blutlache"; break;
        case ZoneKind::Sanctum: name = "Geweihter Boden, loest Verlangsamungen und Flueche,"; break;
        case ZoneKind::Judgement:
            return "Lichtstrahl " + number(z.radius) + " m, faellt nach " + number(z.fuse) + " s: " + number(z.damage) + " Schaden an Gegnern, " + number(z.heal) + " Heilung fuer Verbuendete";
        case ZoneKind::Medic: name = "Sanitaetsdrohne, fliegt zum am schwersten Verletzten,"; break;
        case ZoneKind::Coil: name = "Teslaspule, zwischen zwei Spulen springen Blitze,"; break;
        case ZoneKind::Mushroom: return "Heilpilz mit " + number(z.heal) + " Heilung fuer den Ersten, der ihn braucht";
        case ZoneKind::None: break;
    }
    std::string words = std::string(name) + " " + number(z.radius) + " m, " + number(z.life) + " s";
    if (z.growth > 0) words += ", waechst auf " + number(z.radius + z.growth) + " m";
    if (z.damage > 0) words += ", " + number(z.damage) + " Schaden";
    if (z.heal > 0) words += ", " + number(z.heal) + " Heilung";
    if (z.shield > 0) words += ", einmal " + number(z.shield) + " Schild";
    if (z.guard > 0) words += ", " + percent(z.guard) + " % Schutz";
    if (z.slow > 0) words += ", bremst " + percent(z.slow) + " %";
    if (z.burn > 0) words += (burns ? ", verbrennt " : ", laesst bluten: ") + number(z.burn) + " je s";
    if (z.drain > 0) words += ", gibt " + percent(z.drain) + " % des Schadens als Heilung zurueck";
    if (z.dazzle > 0) words += ", Gegner richten " + percent(z.dazzle) + " % weniger Schaden an";
    if (z.repels > 0) words += ", haelt Geschosse auf";
    if (z.pull > 0) words += ", zieht heran";
    if (z.kind == ZoneKind::Steam) words += ", draengt Gegner " + number(z.knockback) + " m zurueck";
    if (z.stun > 0) words += ", betaeubt";
    if (z.venom > 0) words += ", vergiftet";
    if (z.frost > 0) words += ", gibt Frost";
    if (z.shatters) words += ", zersplittert Gefrorene";
    return words;
}

const char* pointOf(Resource resource) {
    switch (resource) {
        case Resource::Pressure: return "Druck";
        case Resource::Petals: return "Bluete";
        case Resource::Gusts: return "Boee";
        case Resource::Thorns: return "Dorne";
    }
    return "";
}

std::string spendWords(const AbilityTrigger& t) {
    std::string gains;
    const auto add = [&](float value, const char* what) {
        if (value > 0) gains += (gains.empty() ? "" : ", ") + number(value) + what;
    };
    add(t.damage, " Schaden");
    add(t.heal, " Heilung");
    add(t.amount, " Schild");
    add(t.seconds, " s kuerzere Abklingzeit");
    return std::string("verbraucht alles auf einmal, je ") + pointOf(t.resource) + " " + gains;
}

std::string triggerWords(const SkillDef& def, const AbilityTrigger& t) {
    const auto within = [&] { return t.radius > 0 ? " im Umkreis " + number(t.radius) + " m" : std::string(); };
    std::string words = std::string(eventWords(t.on)) + (t.full ? " mit voller Ladung: " : ": ");
    switch (t.effect) {
        case TriggerEffect::Burst: words += "Explosion " + number(t.damage) + (t.amount > 0 ? " und " + percent(t.amount) + " % des geblockten Schadens" : std::string()) + within(); break;
        case TriggerEffect::Volley: words += number(float(t.count)) + " Geschosse zu " + number(t.damage); break;
        case TriggerEffect::Chain: words += "Blitz auf " + number(float(t.count)) + " Gegner zu " + number(t.damage); break;
        case TriggerEffect::Mend: words += number(t.heal) + " Heilung" + within() + (t.charged > 1 ? ", voll geladen " + number(t.heal * t.charged) : std::string()); break;
        case TriggerEffect::Shield: words += number(t.amount) + " Schild" + within() + (t.iced > 1 ? ", auf Eis " + number(t.iced) + "-fach" : std::string()); break;
        case TriggerEffect::Guard: words += percent(t.amount) + " % Schutz" + within(); break;
        case TriggerEffect::Pull: words += "zieht Gegner heran" + within(); break;
        case TriggerEffect::Zone: words += zoneWords(def.zones[size_t(t.zone)], def.burns); break;
        case TriggerEffect::Echo: words += "Drohnen wiederholen das Geschoss mit " + percent(def.echoShare) + " %"; break;
        case TriggerEffect::Refund:
            words += number(t.seconds) + " s kuerzere Abklingzeit";
            break;
        case TriggerEffect::Haste: words += percent(t.amount) + " % schneller fuer " + number(t.seconds) + " s"; break;
        case TriggerEffect::Empower: words += percent(t.amount) + " % mehr Schaden fuer " + number(t.seconds) + " s"; break;
        case TriggerEffect::Strike: words += (def.halfAngle < FULL_CIRCLE_CONE ? "Gegenbogen " : "Druckwelle ") + number(def.damage) + " im Umkreis " + number(def.radius) + " m"; break;
        case TriggerEffect::Advance: words += number(t.amount) + " m zum Ziel"; break;
        case TriggerEffect::Quicken: words += number(t.seconds) + " s kuerzere Abklingzeit der uebrigen Faehigkeiten"; break;
        case TriggerEffect::Ignite: words += "setzt in Brand oder schuert das Feuer"; break;
        case TriggerEffect::Consume: words += "verbraucht das Brennen, der Rest trifft sofort doppelt" + (t.seconds > 0 ? ", " + number(t.seconds) + " s kuerzere Abklingzeit" : std::string()); break;
        case TriggerEffect::Overheat: words += "ueberhitzt " + (t.radius > 0 ? "alle Brennenden" + within() : std::string("den Gegner")) + ", nach " + number(t.seconds) + " s " + number(t.damage) + " Schaden und das doppelte Restfeuer"; break;
        case TriggerEffect::Frost: words += number(float(t.count)) + " Frost" + within() + (t.amount > 0 ? ", voll geladen " + number(float(t.count) + t.amount) : std::string()); break;
        case TriggerEffect::Freeze: words += "friert " + (t.radius > 0 ? "alle" + within() : std::string("den Gegner")) + " " + number(t.seconds) + " s ein"; break;
        case TriggerEffect::ShareArmor: words += "die Ruestung geht auf alle Verbuendeten" + within() + " ueber"; break;
        case TriggerEffect::Relieve: words += "Verbuendete" + within() + " erhalten " + number(t.amount) + " Schild und verlieren Verlangsamungen"; break;
        case TriggerEffect::Decoy: words += "ein Eisklon verspottet " + number(t.seconds) + " s lang Gegner" + within(); break;
        case TriggerEffect::Deploy: words += "eine zweite daneben"; break;
        case TriggerEffect::Swarm: words += number(float(t.count)) + " Minidrohnen jagen " + number(t.seconds) + " s lang, " + number(t.damage) + " Schaden je Treffer"; break;
        case TriggerEffect::Tether: words += number(t.seconds) + " s Strom am Seil zu je " + number(t.damage); break;
        case TriggerEffect::Drain: words += "entzieht " + number(t.damage) + " Leben" + within() + ", " + percent(t.amount) + " % davon heilen die am schwersten Verletzten"; break;
        case TriggerEffect::Harvest: words += "reisst Wunden auf" + within() + ": " + number(t.damage) + " Schaden und die doppelte Restblutung, " + percent(t.amount) + " % davon heilen die Gruppe"; break;
        case TriggerEffect::Pact: words += percent(t.amount) + " % des eigenen Schadens als Heilung fuer " + number(t.seconds) + " s" + within(); break;
        case TriggerEffect::Grace: words += "Schutzengel fuer " + number(t.seconds) + " s" + within() + ": ein toedlicher Treffer laesst " + percent(t.amount) + " % Leben"; break;
        case TriggerEffect::Dazzle: words += "blendet " + number(t.seconds) + " s" + within() + ", " + percent(t.amount) + " % weniger Schaden durch Gegner"; break;
        case TriggerEffect::Overclock: words += "Faehigkeiten laden " + number(t.seconds) + " s lang " + percent(t.amount) + " % schneller" + within(); break;
        case TriggerEffect::Nanites: words += "Naniten heilen " + number(t.heal) + " je s fuer " + number(t.seconds) + " s und springen bis zu " + number(float(t.count)) + "-mal weiter"; break;
        case TriggerEffect::BloodBond: words += "Verbuendete" + within() + " teilen " + percent(t.amount) + " % ihres Schadens fuer " + number(t.seconds) + " s"; break;
        case TriggerEffect::Melt: words += "weicht Panzer auf, " + percent(t.amount) + " % mehr Schaden fuer " + number(t.seconds) + " s" + within(); break;
        case TriggerEffect::Weaken: words += "Gegner" + within() + " schlagen " + number(t.seconds) + " s lang " + percent(t.amount) + " % schwaecher zu"; break;
        case TriggerEffect::Bond: words += "du traegst " + number(t.seconds) + " s lang " + percent(t.amount) + " % des Schadens deiner Verbuendeten" + within(); break;
        case TriggerEffect::Undying: words += "Verbuendete" + within() + " koennen " + number(t.seconds) + " s lang nicht fallen"; break;
        case TriggerEffect::Notch: words += number(float(t.count)) + (t.count > 1 ? " Kerben" : " Kerbe") + within(); break;
        case TriggerEffect::Venom: words += number(float(t.count)) + " Gift" + within(); break;
        case TriggerEffect::Erupt: words += "das Gift platzt" + within() + ", je Gift " + number(t.damage) + " Schaden"; break;
        case TriggerEffect::Pressure: words += number(float(t.count)) + " Druck"; break;
        case TriggerEffect::Vent: words += (t.amount > 1 ? "ab " + number(t.amount) + " Druck " : std::string()) + "aller Druck entlaedt sich, je Druck " + number(t.damage) + " Schaden" + within(); break;
        case TriggerEffect::Gust: words += number(float(t.count)) + (t.count > 1 ? " Boeen" : " Boee"); break;
        case TriggerEffect::Sever: words += "verborgener Schnitt mit " + number(t.damage) + " Schaden" + within(); break;
        case TriggerEffect::Petal: words += number(float(t.count)) + (t.count > 1 ? " Blueten" : " Bluete"); break;
        case TriggerEffect::Scatter: words += "alle Blueten fliegen auf Gegner, " + number(t.damage) + " Schaden je Treffer"; break;
        case TriggerEffect::Prey: words += number(float(t.count)) + (t.count > 1 ? " Beutestufen" : " Beutestufe"); break;
        case TriggerEffect::Toxin: words += "vergiftet fuer " + number(t.seconds) + " s mit je " + number(t.amount) + " Schaden je s und " + number(t.damage) + " Schaden je Meter Weg" + within(); break;
        case TriggerEffect::Shake: words += "erschuettert" + (t.amount > 0 ? " alle im Umkreis " + number(t.amount) + " m" : std::string()) + " fuer " + number(t.seconds) + " s, eine andere Faehigkeit laesst mit " + number(t.damage) + " Schaden im Umkreis " + number(t.radius) + " m bersten"; break;
        case TriggerEffect::Shade: words += "dein Schatten bleibt " + number(t.seconds) + " s stehen und schlaegt jeden deiner Treffer mit " + percent(t.amount) + " % Schaden nach" + within(); break;
        case TriggerEffect::Thread: words += (t.radius > 0 ? "ein Faden quer vor dir fuer " : "ein Anker fuer ") + number(t.seconds) + " s, der Faden schneidet mit " + number(t.damage) + " Schaden"; break;
        case TriggerEffect::Tighten: words += "alle Faeden schnappen zu: " + number(t.damage) + " Schaden fuer jeden nah am Faden"; break;
        case TriggerEffect::Kindle: words += "setzt " + number(t.seconds) + " s in Brand" + within() + ": " + number(t.damage) + " Schaden je s, mit wenig Leben bis zu " + percent(t.amount) + " % mehr"; break;
        case TriggerEffect::Tide:
            words += percent(t.amount) + " % des eben verlorenen Lebens kehren zurueck" + within();
            if (t.damage > 0) words += ", Gegner erleiden " + number(t.damage) + " Schaden";
            break;
        case TriggerEffect::Spore:
            words += "Spore mit " + number(t.damage) + " Schaden je s fuer " + number(t.seconds) + " s, springt " + number(float(t.count)) + "-mal, dann " + zoneWords(def.zones[size_t(t.zone)], def.burns);
            break;
        case TriggerEffect::Spend: words += spendWords(t) + within(); break;
        case TriggerEffect::Flash: words += "du blitzt hinter den Gegner"; break;
        case TriggerEffect::Polarize: words += "laedt " + (t.count > 1 ? "bis zu " + number(float(t.count)) + " Gegner" : std::string("einen Gegner")) + " " + number(t.seconds) + " s auf, Zusammenprall mit je " + number(t.damage) + " Schaden bis " + number(t.radius) + " m Abstand"; break;
        case TriggerEffect::Current: words += "ein Strom verbindet Gegner" + within() + " fuer " + number(t.seconds) + " s und reicht " + percent(t.amount) + " % jedes Treffers weiter"; break;
        case TriggerEffect::Thorns: words += number(float(t.count)) + (t.count > 1 ? " Dornen" : " Dorne"); break;
        case TriggerEffect::Bristle: words += "alle Dornen schiessen hinaus, mit je Dorne " + number(t.damage) + " Schaden" + within(); break;
        case TriggerEffect::Mark: words += (classOfAbility(def.look) == ClassId::Ronin ? "Dampfmal fuer " : "Mal fuer ") + number(t.seconds) + " s, der naechste Treffer zuendet es"; break;
    }
    if (t.stun > 0) words += ", betaeubt " + number(t.stun) + " s";
    if (t.slow > 0) words += ", bremst " + percent(t.slow) + " %";
    if (t.burn > 0) words += (def.burns ? ", verbrennt " : ", laesst bluten: ") + number(t.burn) + " je s";
    if (t.venom > 0) words += ", gibt " + number(float(t.venom)) + " Gift";
    if (t.knockback > 0) words += (t.effect == TriggerEffect::Vent ? std::string(", stoesst je Druck ") : std::string(", stoesst ")) + number(t.knockback) + " m zurueck";
    return words;
}
}

std::string rankTooltip(const ComposedAbility& ability, const EvolutionRank& rank) {
    const auto trace = std::find_if(ability.trace.begin(), ability.trace.end(), [&](const ModifierTrace& t) { return t.rank == &rank; });
    std::string out;
    for (size_t i = 0; i < rank.text.size(); ++i) {
        const size_t close = rank.text[i] == '{' ? rank.text.find('}', i) : std::string::npos;
        if (close == std::string::npos) {
            out += rank.text[i];
            continue;
        }
        std::string name = rank.text.substr(i + 1, close - i - 1);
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
    std::string words = def.motion.distance > 0 ? stageWords(def.motion) : def.stanceWalk > 0 ? "Haltung im Gehen, " + percent(def.stanceWalk) + " % Lauftempo" : "Fester Stand";
    for (int k = 0; k < def.stageCount; ++k) words += ", dann " + stageWords(def.stages[size_t(k)]);
    return words;
}

std::string breathWord(const SkillDef& def) { return classOfAbility(def.look) == ClassId::Bollwerk ? "Druck" : "Atem"; }

namespace {
std::vector<std::string> traitWords(const SkillDef& def) {
    std::vector<std::string> lines;
    const auto tell = [&](float value, const std::string& words) {
        if (value > 0) lines.push_back(words);
    };
    tell(def.returns, "Fliegende Klingen kehren zurueck und treffen noch einmal mit " + percent(def.returns) + " % Schaden");
    tell(def.gustKeep, "Behaelt " + percent(def.gustKeep) + " % der entladenen Boeen");
    tell(def.pressureCuts, "Verbraucht Druck fuer weitere Hiebe, einer je Druck, hoechstens " + number(def.pressureCuts));
    tell(def.threadSlow, "Faeden bremsen Gegner in ihrer Naehe um " + percent(def.threadSlow) + " %");
    tell(def.threadHaste, "Neben deinen Faeden laeufst du " + percent(def.threadHaste) + " % schneller");
    tell(def.flanking, "Gegner zwischen dir und deinem Schatten nehmen " + percent(def.flanking) + " % mehr Schaden");
    tell(def.toxinPush, "Weggestossene Vergiftete legen den Weg zu " + percent(1 + def.toxinPush) + " % zurueck");
    tell(def.toxinScare, "Frisch Vergiftete weichen " + number(def.toxinScare) + " m vor dir zurueck");
    tell(def.quakeSlow, "Erschuetterte sind " + percent(def.quakeSlow) + " % langsamer");
    tell(def.preyHaste, "Ab 5 Beutestufen laeufst du " + percent(def.preyHaste) + " % schneller");
    tell(def.polarRest, "Nach einem Zusammenprall bleibt einer mit " + percent(def.polarRest) + " % Ladung zurueck");
    tell(def.polarStunned, "Betaeubte nehmen beim Zusammenprall " + percent(def.polarStunned) + " % mehr Schaden");
    tell(def.currentSlow, "Der Strom bremst Gegner um " + percent(def.currentSlow) + " %");
    tell(def.thornGuard, "Jede Dorne an dir haelt " + percent(def.thornGuard) + " % Schaden ab");
    tell(def.mushroomGrowth, "Heilpilze wachsen: alt heilen sie " + percent(def.mushroomGrowth) + " % mehr");
    tell(def.sporeSlow, "Sporen bremsen ihren Traeger um " + percent(def.sporeSlow) + " %");
    tell(def.gustDodge, "Mit allen Boeen weichst du einem Treffer von selbst aus, das verbraucht sie");
    tell(def.gustOnDodge, "Jedes Ausweichen bringt " + number(def.gustOnDodge) + (def.gustOnDodge > 1 ? " Boeen" : " Boee"));
    return lines;
}
}

std::vector<std::string> effectSummary(const SkillDef& def) {
    std::vector<std::string> lines;
    int shots = 0, strikes = 0;
    for (int i = 0; i < def.markerCount; ++i) {
        shots += def.markers[size_t(i)].cue == AbilityCue::Shot;
        const AbilityCue cue = def.markers[size_t(i)].cue;
        strikes += cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Hunt || cue == AbilityCue::Reap;
    }
    const auto times = [](int n) { return n > 1 ? number(float(n)) + " x " : std::string(); };
    if (def.breeze > 0) lines.push_back("Windpfad: als dritte verschiedene Faehigkeit in Folge ruft sie den Heilsturm");
    if (shots > 0) {
        std::string line = times(shots) + number(1 + def.volley) + (def.volley > 0 ? " Geschosse zu " : " Geschoss zu ") + number(def.damage) + " Schaden";
        if (def.pierce || def.pierceBodies > 0) line += ", durchschlagend";
        if (def.seeks > 0) line += ", sucht sich den Weg durch " + number(def.pierceBodies) + " Gegner";
        if (def.homing > 0) line += ", zielsuchend";
        if (def.ricochet > 0) line += ", prallt ueber Drohnen ab";
        lines.push_back(line);
    }
    if (strikes > 0 && def.damage > 0) lines.push_back(times(strikes) + number(def.damage) + " Schaden " + (def.falloff < 1 ? "aus der Naehe, " + percent(def.falloff) + " % davon auf " : std::string("im Umkreis ")) + number(def.radius) + " m");
    if (def.waveRange > 0 && def.damage > 0) lines.push_back("Klingenwelle fliegt " + number(def.waveRange) + " m mit " + number(def.damage * WAVE_SHARE) + " Schaden");
    if (def.charge.active() && def.zone.solo > 0) lines.push_back("Voll geladen faellt eine einzige Bombe: " + number(def.zone.solo * def.zone.damage) + " Schaden");
    else if (def.charge.active()) {
        const SkillDef full = chargedSkill(def, 1);
        if (def.beam > 0) lines.push_back("Weiterhalten: Drohnenstrahl, " + number(def.beamSeconds) + " s");
        lines.push_back("Halten laedt " + number(def.charge.seconds) + " s auf: bis " + number(full.damage) + " Schaden, " + (full.knockback > 0 ? number(full.knockback) + " m Rueckstoss, " : std::string()) + (def.charge.spread < 1 ? percent(1 - def.charge.spread) + " % weniger Streuung" : number(def.charge.size) + "-fache Groesse"));
    }
    if (def.huntRange > 0) lines.push_back("Jeder Sprung sucht den naechsten Gegner im Umkreis " + number(def.huntRange) + " m");
    if (def.notches > 0) lines.push_back("Jeder Treffer hinterlaesst " + number(def.notches) + (def.notches > 1 ? " Kerben, die " : " Kerbe, die ") + number(float(NOTCHES_TO_RUPTURE)) + ". reisst den Gegner auf");
    if (def.reap > 0) lines.push_back("Der letzte Hieb erntet alle Kerben im Umkreis " + number(def.reapReach()) + " m: je Kerbe " + number(def.reap) + " Schaden und etwas Leben");
    if (def.pathWidth > 0 && def.damage > 0) lines.push_back("Trifft jeden im Weg mit " + number(def.damage * brushShare(def)));
    if (def.heal > 0) lines.push_back(number(def.heal) + " Heilung" + (def.allyRadius > 0 ? " im Umkreis " + number(def.allyRadius) + " m" : ""));
    if (def.regen > 0) lines.push_back(number(def.regen) + " Heilung je s fuer " + number(def.regenTime) + " s");
    if (def.shield > 0) lines.push_back(number(def.shield) + " Schild");
    if (def.armor.active())
        lines.push_back("Geisterruestung " + number(def.armor.seconds) + " s: " + number(def.armor.shield) + " Schild, " + percent(def.armor.haste) + " % schneller, Ausweichen laedt " +
                        percent(def.armor.dodge) + " % schneller");
    if (def.parries) lines.push_back("Pariert einen Angriff vollstaendig, " + number(def.guardTime) + " s bereit");
    if (def.store.active()) lines.push_back("Speichert " + percent(def.store.share) + " % des abgewehrten Schadens, hoechstens " + number(def.store.most) + ", und entlaedt ihn beim Loslassen");
    if (def.slam > 0 && def.knockback > 0) lines.push_back("Geworfene Gegner nehmen beim Aufprall " + number(def.slam) + " Schaden");
    if (def.prey > 0) lines.push_back("Gegen deine Beute je Stufe " + percent(def.prey) + " % mehr Schaden, hoechstens 10 Stufen");
    if (def.shelter > 0) lines.push_back("Jeder Verbuendete im Umkreis " + number(def.shelter) + " m pariert ebenfalls einen Angriff");
    if (def.swaps > 0) lines.push_back("Zweiter Druck tauscht den Platz mit dem Eisklon");
    if (def.guard > 0) lines.push_back(percent(def.guard) + " % Schutz fuer " + number(def.guardTime) + " s");
    if (def.dot > 0) lines.push_back((def.burns ? "Verbrennung " : "Blutung ") + number(def.dot) + " je s fuer " + number(def.dotTime) + " s");
    if (def.tempo > 1) lines.push_back(percent(def.tempo - 1) + " % schnellerer Ablauf");
    for (const std::string& trait : traitWords(def)) lines.push_back(trait);
    if (def.surge > 0) lines.push_back("Ein Hieb mehr je 2 getroffene Gegner, hoechstens " + number(def.surge));
    if (def.anchors > 0) lines.push_back("Nach oben gezielt haelt eine Drohne den Haken in der Luft, bis " + number(def.anchors) + " m hoch");
    if (def.dangles > 0) lines.push_back("Am Seil wirken Faehigkeiten, in der Luft haengt ihr bis " + number(def.dangles) + " s daran");
    if (def.fenceStun > 0 && std::any_of(def.zones.begin(), def.zones.begin() + def.zoneCount, [](const ZoneDef& z) { return z.kind == ZoneKind::Hauler || z.kind == ZoneKind::Cage; }))
        lines.push_back("Haken der Drohne und Kaefig unter Strom: " + number(def.fenceDamage) + " Schaden, " + number(def.fenceStun) + " s betaeubt");
    if (def.prelude > 0) lines.push_back("Zwei Teile, der zweite binnen " + number(def.prelude) + " s");
    if (def.charges > 1) lines.push_back(number(def.charges) + " Aufladungen, je " + number(def.cooldown) + " s" + (def.between > 0 ? ", dazwischen " + number(def.between) + " s Pause" : std::string()));
    if (def.markTime > 0) lines.push_back("Zeichnet Getroffene fuer " + number(def.markTime) + " s");
    if (def.price > 0) lines.push_back("Kostet " + percent(def.price) + " % deines Lebens");
    if (def.overflow > 0) lines.push_back(percent(def.overflow) + " % der ueberschuessigen Heilung werden zu Schild");
    if (def.leech > 0) lines.push_back("Heilt um " + percent(def.leech) + " % des Schadens");
    if (def.stun > 0) lines.push_back("Betaeubt " + number(def.stun) + " s");
    if (def.revive > 0) lines.push_back("Holt Gefallene mit " + percent(def.revive) + " % zurueck");
    if (def.zone.kind != ZoneKind::None) lines.push_back(zoneWords(def.zone, def.burns) + (def.zone.follows ? ", begleitet" : ""));
    if (def.evadeTo > def.evadeFrom) lines.push_back("Unverwundbar fuer " + number(def.evadeTo - def.evadeFrom) + " s");
    if (def.breath.gain > 0) lines.push_back("+" + number(float(def.breath.gain)) + " " + breathWord(def) + " nach vollendeter Ausfuehrung");
    if (def.breath.parry > 0) lines.push_back("+" + number(float(def.breath.parry)) + " " + breathWord(def) + " bei erster Abwehr");
    if (def.breath.power > 0) lines.push_back("Verbraucht " + breathWord(def) + ": +" + percent(def.breath.power) + (def.shield > 0 ? " % Schaden und Schild je Punkt" : " % Schaden je Punkt"));
    for (int k = 0; k < def.triggerCount; ++k) lines.push_back(triggerWords(def, def.triggers[size_t(k)]));
    return lines;
}

const char* classIdentityName(int classIndex) {
    static constexpr std::array<const char*, size_t(ClassId::Count)> NAMES{
        "Kesselritter", "Feldarzt", "Gassenschlaechter", "Aetherschuetze", "Aethersamurai",
    };
    const size_t idx = size_t(std::clamp(classIndex, 0, int(ClassId::Count) - 1));
    return NAMES[idx];
}

const char* classThemeName(int classIndex, int direction) {
    static constexpr std::array<std::array<const char*, EVOLUTION_DIRECTIONS>, size_t(ClassId::Count)> THEMES{{
        {"Seismisch", "Hitze", "Heilig", "Blitz", "Wasser", "Natur"},
        {"Blutpfad", "Lichtpfad", "Technikpfad", "Wasserpfad", "Naturpfad", "Windpfad"},
        {"Blitzklinge", "Giftklinge", "Dampfklinge", "Schattenklinge", "Eisklinge", "Feuerklinge"},
        {"Elektrizitaet", "Schwarzpulver", "Technologie", "Wind", "Gift", "Erde"},
        {"Dampfpfad", "Hitzepfad", "Kaeltepfad", "Windpfad", "Schattenpfad", "Naturpfad"},
    }};
    const size_t cls = size_t(std::clamp(classIndex, 0, int(ClassId::Count) - 1));
    const size_t dir = size_t(std::clamp(direction, 0, EVOLUTION_DIRECTIONS - 1));
    return THEMES[cls][dir];
}

std::string themeSummary(const SkillDef& def) {
    constexpr float ACTIVE_THEME = 0.05f;
    const int cls = int(classOfAbility(def.look));
    std::vector<int> active;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        if (def.evolution.theme[size_t(d)] >= ACTIVE_THEME) active.push_back(d);
    if (active.empty()) return classIdentityName(cls);
    std::sort(active.begin(), active.end(), [&](int a, int b) {
        const float wa = def.evolution.theme[size_t(a)], wb = def.evolution.theme[size_t(b)];
        return std::abs(wa - wb) > 1e-4f ? wa > wb : a < b;
    });
    std::string out = classThemeName(cls, active[0]);
    for (size_t i = 1; i < active.size(); ++i) out += std::string(" + ") + classThemeName(cls, active[i]);
    return out;
}

}  // namespace game

#include "game/sim/ability.hpp"

#include <algorithm>
#include <cmath>

#include "game/sim/ability_composer.hpp"

namespace game {
using mm::Vec2;

float SkillDef::firstEffect() const {
    for (int i = 0; i < markerCount; ++i)
        if (markers[size_t(i)].cue != AbilityCue::Step) return markers[size_t(i)].time;
    return impact;
}

AbilityPhase abilityPhase(const SkillDef& def, float time) {
    if (time < def.motion.start) return AbilityPhase::Anticipation;
    if (time < std::max(def.motion.end, def.impact)) return AbilityPhase::Travel;
    return time < def.recovery ? AbilityPhase::Impact : AbilityPhase::Recovery;
}

const char* abilityPhaseName(AbilityPhase phase) {
    switch (phase) {
        case AbilityPhase::Anticipation: return "Ausholen";
        case AbilityPhase::Travel: return "Bewegung";
        case AbilityPhase::Impact: return "Wirkung";
        case AbilityPhase::Recovery: return "Erholung";
    }
    return "";
}

float travelFraction(const MotionDef& motion, float time) {
    const float duration = std::max(motion.end - motion.start, 1e-4f);
    const float u = std::clamp((time - motion.start) / duration, 0.0f, 1.0f);
    const float a = std::clamp(motion.accelerate, 0.0f, 1.0f);
    const float d = std::clamp(motion.decelerate, 0.0f, 1.0f - a);
    const float peak = 1.0f / (1.0f - 0.5f * a - 0.5f * d);
    if (u >= 1.0f) return 1.0f;
    if (u < a) return 0.5f * peak * u * u / a;
    if (u <= 1.0f - d) return peak * (u - 0.5f * a);
    const float left = 1.0f - u;
    return 1.0f - 0.5f * peak * left * left / d;
}

Vec2 rotateOnGround(Vec2 v, float radians) {
    const float c = std::cos(radians), s = std::sin(radians);
    return {v.x * c + v.y * s, v.y * c - v.x * s};
}

Vec2 pathOffset(const MotionDef& motion, float fraction, Vec2 direction, float side) {
    if (std::abs(motion.bend) < 1e-3f) return direction * (motion.distance * fraction);
    const float turn = -motion.bend * side;
    const float radius = motion.distance / turn;
    const Vec2 ahead = rotateOnGround(direction, -0.5f * turn);
    const Vec2 inward = rotateOnGround(ahead, 0.5f * mm::PI);
    const float angle = turn * fraction;
    return ahead * (radius * std::sin(angle)) + inward * (radius * (1.0f - std::cos(angle)));
}

SkillDef chargedSkill(const SkillDef& def, float charge) {
    SkillDef out = def;
    const auto grow = [&](float& value, float full) { value *= 1.0f + (full - 1.0f) * std::clamp(charge, 0.0f, 1.0f); };
    grow(out.damage, def.charge.damage);
    if (def.burns) grow(out.dot, def.charge.damage);
    grow(out.radius, def.charge.size);
    grow(out.pathWidth, def.charge.size);
    grow(out.knockback, def.charge.knockback);
    grow(out.waveRange, def.charge.reach);
    grow(out.halfAngle, def.charge.spread);
    for (int k = 0; k < out.triggerCount; ++k) {
        AbilityTrigger& t = out.triggers[size_t(k)];
        grow(t.heal, t.charged);
        if (t.effect == TriggerEffect::Frost) t.count += int(t.amount * charge + 1e-3f);
    }
    return out;
}

float leapHeight(const MotionDef& motion, float fraction) {
    const float rise = 0.5f * (1.0f - std::clamp(motion.hang, 0.0f, 0.9f)), edge = std::min(std::min(fraction, 1.0f - fraction), rise) / rise;
    return motion.height * edge * (2.0f - edge);
}

const MotionDef& motionStage(const SkillDef& def, int index) { return index < 0 ? def.motion : def.stages[size_t(index)]; }

const MotionDef* movingStage(const SkillDef& def, float time) {
    for (int k = -1; k < def.stageCount; ++k)
        if (const MotionDef& m = motionStage(def, k); time >= m.start && time <= m.end) return &m;
    return nullptr;
}

float lastMovement(const SkillDef& def) {
    float last = 0;
    for (int k = -1; k < def.stageCount; ++k) last = std::max(last, motionStage(def, k).end);
    return last;
}

float brushShare(const SkillDef& def) {
    constexpr float BESIDE_A_STRIKE = 0.5f;
    const SkillDef& plain = abilityDef(def.id);
    return plain.pathWidth > 0 || plain.damage <= 0 ? 1.0f : BESIDE_A_STRIKE;
}

float totalDistance(const SkillDef& def) {
    float metres = 0;
    for (int k = -1; k < def.stageCount; ++k) metres += motionStage(def, k).distance;
    return metres;
}

float evolvedHarmReach(const SkillDef& def) {
    float reach = def.zone.damage > 0 || def.zone.burn > 0 ? def.zone.radius : 0.0f;
    for (int k = 0; k < def.triggerCount; ++k) {
        const AbilityTrigger& t = def.triggers[size_t(k)];
        if (t.effect == TriggerEffect::Zone) {
            const ZoneDef& zone = def.zones[size_t(t.zone)];
            if (zone.damage > 0 || zone.burn > 0) reach = std::max(reach, zone.radius);
        } else if (t.damage > 0) reach = std::max(reach, t.radius);
    }
    return reach;
}

const ZoneDef& zoneDef(const SkillDef& def, int part) { return part <= 0 ? def.zone : def.zones[size_t(std::min(part, MAX_EXTRA_ZONES) - 1)]; }

const SkillDef& abilityDef(AbilityId id) { return abilityDef(id, {}); }

// cppcheck-suppress passedByValue
const SkillDef& abilityDef(AbilityId id, AbilityBuild build) { return composedAbility(id, build).def; }

}  // namespace game

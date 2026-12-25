#include "game/content/ability_effects.hpp"
#include "game/sim/legendary_defs.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float CHEST = 1.15f, MUZZLE_AHEAD = 1.3f, MUZZLE_HEIGHT = 1.12f;
constexpr float STEADY_RUNE_AGE = 0.4f;
constexpr float NODE_HEIGHT = 1.5f;

Vec3 ahead(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
Vec3 rightSide(float yaw) { return {-std::cos(yaw), 0, std::sin(yaw)}; }

struct Brush {
    EffectPalette palette;
    const EffectAnchor& at;
    std::vector<EffectShape>& out;

    EffectShape& add(EffectKind kind, Vec3 offset, float size, float age) {
        EffectShape s;
        s.kind = kind;
        s.pos = at.pos + offset;
        s.size = size;
        s.up = kind == EffectKind::GroundRune || kind == EffectKind::GroundCrack || kind == EffectKind::Shockwave ? at.up : Vec3{0, 1, 0};
        s.yaw = at.yaw;
        s.color = palette.tone;
        s.accent = palette.accent;
        s.age = age;
        s.seed = float(out.size() % 7) * 0.37f;
        out.push_back(s);
        return out.back();
    }
    void slash(float reach, float sweep, float tilt, float height, float age) {
        EffectShape& s = add(EffectKind::Slash, {0, height * at.scale, 0}, reach, age);
        s.span = sweep;
        s.height = tilt;
    }
    void crosses(float radius, float height, float age, int count, float size = 1) {
        for (int k = 0; k < count; ++k) {
            const float around = float(k) * 2.4f + at.yaw, out_ = radius * (0.55f + 0.45f * float((k * 3) % 5) / 4);
            const float own = std::fmod(age + float(k) * 0.23f, 1.0f);
            add(EffectKind::Cross, {std::sin(around) * out_, 0.35f + (0.3f * float(k % 3) + 0.7f * own) * height, std::cos(around) * out_}, 0.15f * size, own);
        }
    }
    void rays(float radius, float height, float age) { add(EffectKind::Rays, {}, radius, age).height = height; }
    void smoke(float size, float age, Vec3 tone, int puffs) {
        for (int k = 0; k < puffs; ++k) {
            const float around = float(k) * 2.4f + at.yaw;
            const float spread = size * (0.25f + 0.55f * age);
            EffectShape& s = add(EffectKind::Smoke, {std::sin(around) * spread, (0.35f + 0.38f * float(k % 3) + 0.4f * age) * at.scale, std::cos(around) * spread}, size * (0.75f + 0.4f * age), age);
            s.color = tone;
            s.seed = float(k) * 0.31f;
        }
    }
};

bool isEclipse(AbilityId id) { return id == AbilityId::EclipseDance; }
}  // namespace

EffectPalette effectPalette(AbilityId id) {
    switch (id) {
        case AbilityId::PistonStrike:
        case AbilityId::IronBastion:
        case AbilityId::SteamCharge:
        case AbilityId::SeismicHammer:
        case AbilityId::FortressProtocol: return {{1.0f, 0.4f, 0.02f}, {1.0f, 0.62f, 0.12f}, {1.0f, 0.55f, 0.1f}};
        case AbilityId::LanternPulse:
        case AbilityId::AetherInfusion:
        case AbilityId::RestorationBeacon:
        case AbilityId::EmergencyWard:
        case AbilityId::LifelineProtocol: return {{0.02f, 0.8f, 0.36f}, {0.3f, 1.0f, 0.56f}, {0.15f, 1.0f, 0.5f}};
        case AbilityId::GreatArc:
        case AbilityId::SteamMoon:
        case AbilityId::IronStance:
        case AbilityId::CloudPath:
        case AbilityId::SkySeal: return {{0.12f, 0.36f, 0.86f}, {0.5f, 0.72f, 1.0f}, {0.4f, 0.64f, 1.0f}};
        case AbilityId::TwinArc:
        case AbilityId::Shadowstep:
        case AbilityId::Whirlwind:
        case AbilityId::PhantomGuard: return {{0.36f, 0.04f, 1.0f}, {0.66f, 0.32f, 1.0f}, {0.55f, 0.2f, 1.0f}};
        case AbilityId::EclipseDance: return {{0.4f, 0.03f, 0.9f}, {1.0f, 0.08f, 0.16f}, {1.0f, 0.08f, 0.18f}};
        default: return {{0.02f, 0.32f, 1.0f}, {0.2f, 0.72f, 1.0f}, {0.2f, 0.6f, 1.0f}};
    }
}

float markerEffectLife(AbilityVfx vfx) {
    switch (vfx) {
        case AbilityVfx::None: return 0;
        case AbilityVfx::Dust: return 0.45f;
        case AbilityVfx::MuzzleGear: return 0.28f;
        case AbilityVfx::SlashUp:
        case AbilityVfx::SlashLeft:
        case AbilityVfx::SlashRight: return 0.36f;
        case AbilityVfx::SpinRing: return 0.34f;
        case AbilityVfx::Shockwave: return 0.6f;
        case AbilityVfx::GroundCrack: return 1.6f;
        case AbilityVfx::DomeBurst: return 0.95f;
        case AbilityVfx::GroundRune: return 1.1f;
        case AbilityVfx::LightPillars: return 1.3f;
        case AbilityVfx::HealRing: return 0.75f;
        case AbilityVfx::InfuseSpiral: return 0.9f;
        case AbilityVfx::Smoke: return 0.6f;
        case AbilityVfx::Sparks: return 0.45f;
        case AbilityVfx::SteamBlast: return 0.55f;
        case AbilityVfx::CounterArc: return 0.42f;
    }
    return 0;
}

namespace {
Vec3 around(float angle, float radius, float height) { return {std::sin(angle) * radius, height, std::cos(angle) * radius}; }

void appendMasteryBurst(const SkillDef& def, const EffectAnchor& anchor, float progress, std::vector<EffectShape>& out) {
    constexpr float TURN = 2 * mm::PI;
    const int tier = masteryTier(def.build);
    if (tier < 3) return;
    const float reach = std::max(def.radius, 2.0f);
    for (int k = 0; k < (tier == MASTERY_TIERS ? 3 : 1); ++k) {
        Brush b{AbilityVisualController::palette(def, k), anchor, out};
        b.add(EffectKind::Shockwave, {0, 0.05f + 0.12f * float(k), 0}, reach * (1.0f + 0.3f * float(k)), progress);
    }
    Brush b{AbilityVisualController::palette(def), anchor, out};
    b.add(EffectKind::Star, {0, 1.1f * anchor.scale, 0}, 1.0f + 0.4f * float(tier), progress);
    if (tier < MASTERY_TIERS) return;
    b.add(EffectKind::GroundCrack, {}, reach * 1.1f, progress);
    b.add(EffectKind::Pillar, {}, 0.55f, progress).height = 6.0f;
    for (int k = 0; k < 10; ++k) {
        Brush spark{AbilityVisualController::palette(def, k % EVOLUTION_DIRECTIONS), anchor, out};
        const float angle = TURN * float(k) / 10;
        spark.add(EffectKind::Star, around(angle, reach * progress * 1.3f, 0.4f + 2.2f * progress * (1.0f - progress)), 0.45f, progress);
    }
}
float healingSize(const SkillDef& def) {
    constexpr float LARGEST = 1.8f;
    const float plain = abilityDef(def.id).heal;
    return plain > 0 ? std::clamp(def.heal / plain, 1.0f, LARGEST) * def.evolution.size : def.evolution.size;
}

bool delivers(AbilityCue cue) {
    return cue == AbilityCue::Shot || cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Support || cue == AbilityCue::Infuse;
}

}  // namespace

void appendMarkerEffect(const SkillDef& def, int marker, const EffectAnchor& anchor, float age, std::vector<EffectShape>& out) {
    const AbilityMarker& m = def.markers[size_t(marker)];
    const float life = markerEffectLife(m.vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const float t = age / life;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    if (m.cue == AbilityCue::Evolve) return AbilityVisualController::appendTrigger(def, m.trigger, m.vfx, anchor, anchor.pos, age, out);
    const float reach = std::max(def.radius, 1.0f) * def.evolution.size;
    if (delivers(m.cue)) appendMasteryBurst(def, anchor, t, out);
    Brush b{AbilityVisualController::palette(def), anchor, out};
    switch (m.vfx) {
        case AbilityVfx::None: break;
        case AbilityVfx::Dust:
            b.add(EffectKind::Shockwave, {}, 0.85f, t);
            for (int k = 0; k < 3; ++k) {
                EffectShape& s = b.add(EffectKind::Smoke, right * (0.22f * float(k - 1)) - front * (0.25f + 0.5f * t) + Vec3{0, 0.18f + 0.12f * float(k % 2), 0}, 0.34f + 0.3f * t, t);
                s.color = {0.5f, 0.45f, 0.4f};
                s.seed = float(k) * 0.4f;
            }
            break;
        case AbilityVfx::MuzzleGear: {
            const Vec3 muzzle = front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
            b.add(EffectKind::GearRing, muzzle, 0.55f, t);
            b.add(EffectKind::GearRing, muzzle + front * 0.22f, 0.36f, t).seed = 1.4f;
            b.add(EffectKind::Star, muzzle + front * 0.1f, 0.5f * (1.0f - 0.5f * t), t);
            break;
        }
        case AbilityVfx::SlashUp:
            b.slash(reach, 3.0f * anchor.side, 1.15f * anchor.side, CHEST, t);
            b.slash(reach * 0.78f, 2.6f * anchor.side, 1.0f * anchor.side, CHEST, std::min(1.0f, t * 1.15f));
            if (def.look == AbilityId::PistonStrike) b.add(EffectKind::Shockwave, front * 1.0f, reach * 0.75f, t);
            break;
        case AbilityVfx::SlashLeft:
            b.slash(reach, -2.9f, 0.3f, CHEST, t);
            if (isEclipse(def.look)) b.slash(reach * 0.8f, -2.6f, -0.5f, CHEST + 0.2f, t);
            break;
        case AbilityVfx::SlashRight:
            b.slash(reach, 2.9f, -0.3f, CHEST - 0.1f, t);
            if (isEclipse(def.look)) b.slash(reach * 0.8f, 2.6f, 0.6f, CHEST + 0.2f, t);
            break;
        case AbilityVfx::SpinRing:
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Slash, {0, (0.95f + 0.35f * float(k)) * anchor.scale, 0}, reach * (1.0f - 0.18f * float(k)), t);
                s.span = -5.6f * anchor.side;
                s.height = 0.14f * float(1 - 2 * k);
                s.yaw += PI * float(k) + float(marker) * 1.3f;
            }
            break;
        case AbilityVfx::Shockwave:
            b.add(EffectKind::Shockwave, {}, reach * 1.1f, t);
            if (isEclipse(def.look)) {
                b.add(EffectKind::GroundCrack, {}, reach * 0.8f, t * 0.9f);
                for (const float tilt : {-0.7f, 0.0f, 0.7f}) b.slash(reach, 5.8f, tilt, CHEST, t);
            }
            break;
        case AbilityVfx::GroundCrack:
            b.add(EffectKind::GroundCrack, {}, reach, t);
            b.add(EffectKind::Shockwave, {}, reach * 1.15f, std::min(1.0f, age / 0.55f));
            if (age < 0.5f) b.smoke(1.1f, age / 0.5f, {0.62f, 0.5f, 0.36f}, 7);
            break;
        case AbilityVfx::DomeBurst: {
            const float radius = std::min(std::max(def.allyRadius, 2.0f), 5.0f) * 0.55f;
            if (def.zone.kind != ZoneKind::Ward) b.add(EffectKind::Dome, {}, radius, t).height = radius * 0.95f;
            b.add(EffectKind::Shockwave, {}, reach, std::min(1.0f, age / 0.6f));
            break;
        }
        case AbilityVfx::GroundRune:
            b.add(EffectKind::GroundRune, {}, isEclipse(def.look) ? 2.0f : 1.7f, t);
            if (def.zone.kind == ZoneKind::None || def.zone.kind == ZoneKind::Aura) b.add(EffectKind::Shockwave, {}, 2.4f, std::min(1.0f, age / 0.6f));
            break;
        case AbilityVfx::LightPillars:
            b.rays(2.7f, 3.2f, t);
            for (int k = 0; k < 6; ++k) {
                const float around = float(k) / 6 * 2 * PI + anchor.yaw;
                EffectShape& s = b.add(EffectKind::Pillar, Vec3{std::sin(around), 0, std::cos(around)} * 2.7f, 0.62f, t);
                s.height = 3.4f;
            }
            b.add(EffectKind::GroundRune, {0, 2.75f, 0}, 0.95f, t);
            b.add(EffectKind::GroundRune, {0, 1.15f, 0}, 3.0f, t).alpha = 0.35f;
            b.add(EffectKind::Shockwave, {}, std::min(reach, 5.0f), std::min(1.0f, age / 0.7f));
            break;
        case AbilityVfx::HealRing: {
            b.add(EffectKind::Shockwave, {}, std::min(def.allyRadius, 7.0f), t);
            EffectShape& s = b.add(EffectKind::Spiral, {0, 0.1f, 0}, 0.75f, t);
            s.height = 2.1f, s.span = 1.4f;
            b.add(EffectKind::Star, front * 0.35f + Vec3{0, 2.05f * anchor.scale, 0}, 1.0f, t);
            b.crosses(2.0f, 1.2f, t, 6, healingSize(def));
            break;
        }
        case AbilityVfx::InfuseSpiral: {
            EffectShape& s = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.8f, t);
            s.height = 2.2f, s.span = 2.2f;
            b.add(EffectKind::GroundRune, {}, 1.2f, t);
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.9f, t);
            b.crosses(0.9f, 1.4f, t, 4, healingSize(def));
            break;
        }
        case AbilityVfx::Smoke: b.smoke(0.85f, t, {0.26f, 0.12f, 0.5f}, 7); break;
        case AbilityVfx::Sparks:
            b.add(EffectKind::Star, front * 0.7f + Vec3{0, CHEST, 0}, 1.5f, t);
            b.add(EffectKind::Shockwave, {}, 2.6f, t);
            b.rays(0.9f, 1.6f, 0.12f + 0.88f * t);
            if (def.look == AbilityId::SteamCharge) b.add(EffectKind::GroundCrack, front * 0.6f, 2.0f, t * 0.9f);
            break;
        case AbilityVfx::SteamBlast:
            for (int k = 0; k < 6; ++k) {
                const float lateral = k % 2 ? 0.35f : -0.35f, back = 0.4f + float(k / 2) * 0.55f * (0.4f + t);
                EffectShape& s = b.add(EffectKind::Smoke, right * lateral - front * back + Vec3{0, 0.6f + 0.35f * float(k / 2), 0}, 0.45f + 0.55f * t, t);
                s.color = def.look == AbilityId::SteamCharge ? Vec3{0.85f, 0.8f, 0.72f} : Vec3{0.42f, 0.62f, 0.9f};
                s.seed = float(k) * 0.4f;
            }
            b.add(EffectKind::Shockwave, {}, 1.8f, t);
            break;
        case AbilityVfx::CounterArc:
            b.slash(1.35f, 2.6f, 1.45f, CHEST, t);
            b.slash(1.35f, -2.6f, -1.45f, CHEST, t);
            break;
    }
}

void appendBodyEffect(const SkillDef& def, float time, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    const MotionDef* stage = movingStage(def, time);
    const MotionDef& motion = stage ? *stage : def.motion;
    Brush b{AbilityVisualController::palette(def), anchor, out};
    const Vec3 front = ahead(anchor.yaw);
    const bool moving = time > motion.start && time < motion.end;
    const float travelled = travelFraction(motion, time);
    if (moving && motion.mode != MotionMode::Teleport) {
        constexpr int TRAILS = 3;
        const Vec2 step = pathOffset(motion, std::min(1.0f, travelled + 0.05f), direction, anchor.side) - pathOffset(motion, travelled, direction, anchor.side);
        for (int k = 0; k < TRAILS; ++k) {
            EffectShape& s = b.add(EffectKind::Streak, Vec3{0, (0.35f + 0.5f * float(k)) * anchor.scale, 0}, 0.05f, 0.1f);
            s.yaw = std::atan2(step.x, step.y);
            s.height = std::min(1.8f, 0.4f + motion.distance * travelled);
            s.alpha = 0.7f;
        }
    }
    if (def.build.invested()) AbilityVisualController::appendLayers(def, time, anchor, direction, out);
    constexpr float CLOCK_SPARK = 0.35f, MUCH_SOONER = 0.85f;
    if (time < CLOCK_SPARK && def.cooldown < MUCH_SOONER * abilityDef(def.id).cooldown) {
        const Vec3 chest = front * 0.35f + Vec3{0, CHEST * anchor.scale, 0};
        b.add(EffectKind::GearRing, chest, 0.3f, time / CLOCK_SPARK);
        b.add(EffectKind::Star, chest, 0.45f, time / CLOCK_SPARK);
    }
    if (stage && stage != &def.motion) return;
    switch (def.look) {
        case AbilityId::IronBastion:
            if (time > motion.start && time < def.impact) {
                const float formed = (time - motion.start) / (def.impact - motion.start);
                b.add(EffectKind::Dome, front * 0.45f, 1.35f, 0.34f * formed).height = 1.9f;
            }
            break;
        case AbilityId::SteamCharge:
            if (moving) {
                for (int k = 0; k < 5; ++k) {
                    const float side = float(k - 2) * 0.28f;
                    EffectShape& s = b.add(EffectKind::Streak, rightSide(anchor.yaw) * side + Vec3{0, 0.45f + 0.33f * float((k * 2) % 5), 0}, 0.05f, 0.1f);
                    s.height = 2.6f * std::min(1.0f, 2.0f * travelled);
                }
                b.add(EffectKind::GearRing, front * 0.9f + Vec3{0, CHEST, 0}, 1.05f, 0.25f);
            }
            break;
        case AbilityId::SlipstreamStep:
        case AbilityId::Shadowstep:
        case AbilityId::EclipseDance: {
            constexpr int GHOSTS = 4;
            const bool blink = motion.mode == MotionMode::Teleport;
            const float from = motion.start, until = blink ? motion.start + 1e-3f : motion.end;
            for (int k = 0; k < GHOSTS; ++k) {
                const float share = float(k) / float(GHOSTS);
                const float left = from + (until - from) * share;
                const float age = (time - left) / 0.42f;
                if (age <= 0 || age >= 1) continue;
                const float there = blink ? share : travelFraction(motion, left);
                const Vec2 behind = pathOffset(motion, blink ? 1.0f : travelled, direction, anchor.side) - pathOffset(motion, there, direction, anchor.side);
                EffectShape& s = b.add(EffectKind::Ghost, Vec3{-behind.x, 0, -behind.y}, 0.95f * anchor.scale, age);
                s.height = 1.9f * anchor.scale;
                s.span = 1.0f;
            }
            break;
        }
        case AbilityId::GreatArc:
            if (time < motion.start) {
                const float charged = time / motion.start;
                b.add(EffectKind::Orb, front * -0.5f + rightSide(anchor.yaw) * 0.5f + Vec3{0, 1.35f * anchor.scale, 0}, 0.08f + 0.16f * charged, 0.2f);
                EffectShape& gather = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.9f - 0.3f * charged, std::fmod(time * 2.5f, 1.0f));
                gather.height = 1.6f, gather.span = 1.4f, gather.alpha = 0.5f * charged;
            }
            break;
        case AbilityId::IronStance: {
            const float shown = std::clamp(std::min(time / 0.15f, (def.recovery - time) / 0.2f), 0.0f, 1.0f);
            if (shown <= 0) break;
            EffectShape& wall = b.add(EffectKind::Dome, front * 0.35f, 1.15f, STEADY_RUNE_AGE);
            wall.height = 2.0f, wall.alpha = 0.55f * shown;
            b.add(EffectKind::GroundRune, {}, 1.3f, STEADY_RUNE_AGE).alpha = 0.6f * shown;
            break;
        }
        case AbilityId::SkySeal: {
            const float shown = std::clamp(std::min(time / 0.4f, (motion.end - time) / 0.3f), 0.0f, 1.0f);
            if (shown <= 0) break;
            EffectShape& seal = b.add(EffectKind::GroundRune, {}, def.radius, STEADY_RUNE_AGE);
            seal.alpha = 0.7f * shown, seal.yaw = time * 0.4f;
            b.add(EffectKind::Rays, {}, def.radius * 0.95f, STEADY_RUNE_AGE).height = 0.6f + 0.8f * shown;
            break;
        }
        case AbilityId::PhantomGuard:
            if (time < def.impact) {
                EffectShape& s = b.add(EffectKind::Dome, {}, 1.15f, 0.12f + 0.5f * time / def.impact);
                s.height = 2.0f;
                s.alpha = 0.8f;
            }
            break;
        case AbilityId::LifelineProtocol:
            if (time > 0.15f) {
                const float age = std::min(0.45f, (time - 0.15f) * 1.2f);
                b.add(EffectKind::GearRing, {0, 2.35f * anchor.scale, 0}, 0.75f, 0.2f);
                b.rays(0.8f, 2.6f, age);
            }
            break;
        case AbilityId::OverclockBarrage:
            if (time > 0.1f && time < motion.end) b.add(EffectKind::GearRing, front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0}, 0.7f, 0.2f);
            break;
        default: break;
    }
}

namespace {
int zoneDirection(const SkillDef& def, int part) {
    for (int k = 0; k < def.triggerCount; ++k)
        if (def.triggers[size_t(k)].zone == part - 1) return def.triggers[size_t(k)].source;
    return 0;
}

Vec3 mixed(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

EffectPalette paletteOf(Vec3 colour) { return {colour * 0.8f, mixed(colour, {1, 1, 1}, 0.35f), colour}; }

/** Every boss collection signs its effects: souls, embers, crescent waves, gears, a clock face, thorns, lightning. */
void sign(Brush& b, int collection, float reach, float progress) {
    const float size = std::clamp(reach, 0.8f, 3.0f), rise = 0.3f + 1.4f * progress;
    const auto around = [&](int count, float radius, float turn, auto&& draw) {
        for (int k = 0; k < count; ++k) {
            const float angle = turn + float(k) * 2 * PI / float(count);
            draw(Vec3{std::sin(angle) * radius, 0, std::cos(angle) * radius}, angle);
        }
    };
    switch (collection) {
        case 0:
            around(3, size * 0.6f, progress, [&](Vec3 at, float) {
                EffectShape& soul = b.add(EffectKind::Ghost, at + Vec3{0, rise * 0.5f, 0}, 0.45f, progress);
                soul.height = 1.0f, soul.span = 1.0f;
            });
            break;
        case 1:
            around(5, size * (0.3f + 0.6f * progress), 0.4f, [&](Vec3 at, float) { b.add(EffectKind::Star, at + Vec3{0, rise, 0}, 0.35f, progress); });
            break;
        case 2:
            around(2, 0, 4 * progress, [&](Vec3, float angle) {
                EffectShape& wave = b.add(EffectKind::Slash, {0, 0.5f, 0}, size * 0.8f, progress);
                wave.yaw += angle, wave.span = 1.3f, wave.height = 0.4f;
            });
            break;
        case 3:
            around(3, size * 0.5f, 3 * progress, [&](Vec3 at, float) { b.add(EffectKind::GearRing, at + Vec3{0, 0.3f + 0.4f * rise, 0}, 0.35f, progress); });
            break;
        case 4: {
            b.add(EffectKind::GroundRune, {}, size, progress);
            EffectShape& hand = b.add(EffectKind::Streak, {0, 0.1f, 0}, 0.08f, 0.1f + 0.7f * progress);
            hand.yaw += 2 * PI * progress, hand.height = size * 0.9f;
            break;
        }
        case 5:
            b.add(EffectKind::GroundCrack, {}, size * 0.9f, progress);
            around(3, size * 0.6f, 0.9f, [&](Vec3 at, float) {
                EffectShape& vine = b.add(EffectKind::Spiral, at, 0.22f, progress);
                vine.height = 1.1f, vine.span = 1.6f;
            });
            break;
        case 6:
            around(3, 0, 2.0f + 5 * progress, [&](Vec3, float angle) {
                EffectShape& arc = b.add(EffectKind::Streak, {0, 0.9f, 0}, 0.07f, 0.1f + 0.8f * progress);
                arc.yaw += angle, arc.height = size;
            });
            break;
        default: break;
    }
}
}  // namespace

void appendFullLook(int collection, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float BREATH = 2.6f, REACH = 1.0f, STRENGTH = 0.55f;
    const float beat = std::fmod(time / BREATH, 1.0f);
    Brush b{paletteOf(legendaryCatalog().collections[size_t(collection)].colour), anchor, out};
    const size_t first = out.size();
    sign(b, collection, REACH, beat);
    for (size_t k = first; k < out.size(); ++k) out[k].alpha *= STRENGTH * std::sin(PI * beat);
}

EffectPalette AbilityVisualController::palette(const SkillDef& def) {
    constexpr float STRONGEST_TINT = 0.85f;
    EffectPalette p = effectPalette(def.look);
    if (def.build.invested() == 0) return p;
    const float tint = STRONGEST_TINT * std::sqrt(def.evolution.strength);
    p.tone = mixed(p.tone, def.evolution.blend * 0.8f, tint);
    p.accent = mixed(p.accent, def.evolution.blend, tint * 0.7f);
    p.ember = mixed(p.ember, def.evolution.blend, tint);
    return p;
}

EffectPalette AbilityVisualController::palette(const SkillDef& def, int direction) {
    if (direction < 0 || def.build.invested() == 0) return palette(def);
    const Vec3 colour = def.evolution.colour[size_t(direction)];
    return {colour * 0.8f, mixed(colour, {1, 1, 1}, 0.35f), colour};
}

namespace {

void appendMastery(const SkillDef& def, float time, float shown, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float TURN = 2 * mm::PI;
    const int tier = masteryTier(def.build);
    const auto brush = [&](int colour) { return Brush{AbilityVisualController::palette(def, colour % EVOLUTION_DIRECTIONS), anchor, out}; };
    const float tall = anchor.scale;
    if (tier >= 1) {
        Brush b = brush(0);
        EffectShape& rune = b.add(EffectKind::GroundRune, {}, 1.1f + 0.25f * float(tier), STEADY_RUNE_AGE);
        rune.alpha = 0.8f * shown, rune.yaw = time * 1.5f;
    }
    if (tier >= 2) {
        for (int k = 0; k < 3; ++k) {
            Brush b = brush(k);
            const float angle = time * 4.0f + TURN * float(k) / 3;
            b.add(EffectKind::Orb, around(angle, 0.9f, (1.0f + 0.35f * std::sin(time * 5 + float(k) * 2)) * tall), 0.13f, 0.2f).alpha = shown;
        }
        Brush b = brush(1);
        b.add(EffectKind::GearRing, {0, 2.25f * tall, 0}, 0.55f, STEADY_RUNE_AGE).alpha = shown;
    }
    if (tier >= 3) {
        for (int k = 0; k < 4; ++k) {
            Brush b = brush(k);
            EffectShape& column = b.add(EffectKind::Pillar, around(-time * 2.0f + TURN * float(k) / 4, 1.8f, 0), 0.11f, STEADY_RUNE_AGE);
            column.height = 2.2f + 0.6f * std::sin(time * 6 + float(k)), column.alpha = 0.75f * shown;
        }
        Brush b = brush(2);
        EffectShape& funnel = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.85f, std::fmod(time * 1.3f, 1.0f));
        funnel.height = 2.4f, funnel.span = 2.4f, funnel.alpha = 0.8f * shown;
    }
    if (tier < MASTERY_TIERS) return;
    for (int k = 0; k < 8; ++k) {
        Brush b = brush(k);
        EffectShape& blade = b.add(EffectKind::Slash, {0, 1.15f * tall, 0}, 1.55f, 0.3f);
        blade.yaw = time * 7.0f + TURN * float(k) / 8, blade.span = 0.45f, blade.height = 0.45f * std::sin(TURN * float(k) / 8), blade.alpha = shown;
        const float rise = std::fmod(time * 1.4f + float(k) * 0.125f, 1.0f);
        b.add(EffectKind::Star, around(TURN * float(k) / 8 + time, 1.2f + rise, 3.2f * rise), 0.34f, rise).alpha = shown;
    }
    for (int k = 0; k < 2; ++k) {
        Brush b = brush(k + 1);
        EffectShape& rune = b.add(EffectKind::GroundRune, {}, 3.4f - 1.2f * float(k), STEADY_RUNE_AGE);
        rune.alpha = 0.65f * shown, rune.yaw = time * (k == 0 ? -0.8f : 2.2f);
    }
    Brush b = brush(0);
    EffectShape& crown = b.add(EffectKind::Rays, {0, 2.3f * tall, 0}, 0.9f, STEADY_RUNE_AGE);
    crown.height = 1.4f, crown.alpha = shown;
}

}  // namespace

void AbilityVisualController::appendLayers(const SkillDef& def, float time, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    constexpr int MOST_OF_A_KIND = 4;
    constexpr float FADE_IN = 0.1f, GEAR_SPEED = 5.0f, ARC_SPEED = 9.0f;
    const EvolutionLook& look = def.evolution;
    const float shown = std::clamp(std::min(time / FADE_IN, (def.length - time) / (2 * FADE_IN)), 0.0f, 1.0f);
    if (shown <= 0) return;
    appendMastery(def, time, shown, anchor, out);
    const auto directionOf = [&](int wanted) {
        for (int step = 0; step < EVOLUTION_DIRECTIONS; ++step)
            if (look.rank[size_t((wanted + step) % EVOLUTION_DIRECTIONS)] > 0) return (wanted + step) % EVOLUTION_DIRECTIONS;
        return 0;
    };
    for (int k = 0; k < std::min(look.gears, MOST_OF_A_KIND); ++k) {
        Brush b{palette(def, directionOf(2)), anchor, out};
        const float around = time * GEAR_SPEED + float(k) * 2 * PI / float(std::min(look.gears, MOST_OF_A_KIND));
        b.add(EffectKind::GearRing, {std::sin(around) * 0.75f, (0.9f + 0.25f * float(k % 2)) * anchor.scale, std::cos(around) * 0.75f}, 0.2f, 0.2f).alpha = shown;
    }
    for (int k = 0; k < std::min(look.arcs, MOST_OF_A_KIND); ++k) {
        Brush b{palette(def, directionOf(1)), anchor, out};
        EffectShape& s = b.add(EffectKind::Slash, {0, (0.7f + 0.3f * float(k)) * anchor.scale, 0}, 0.7f + 0.08f * float(k), 0.3f);
        s.yaw += time * ARC_SPEED * (k % 2 ? -1.0f : 1.0f) + float(k) * 1.7f;
        s.span = 1.1f, s.height = 0.5f - 0.3f * float(k), s.alpha = 0.8f * shown;
    }
    for (int k = 0; k < std::min(look.embers, MOST_OF_A_KIND); ++k) {
        Brush b{palette(def, k), anchor, out};
        const float own = std::fmod(time * 1.6f + float(k) * 0.27f, 1.0f), around = float(k) * 2.4f + anchor.yaw;
        b.add(EffectKind::Star, {std::sin(around) * 0.5f, 0.3f + 1.6f * own, std::cos(around) * 0.5f}, 0.28f, own).alpha = shown;
    }
    const MotionDef* stage = movingStage(def, time);
    if (!stage || stage->mode == MotionMode::Teleport) return;
    const float covered = stage->distance * travelFraction(*stage, time);
    const int ghosts = std::min(look.ghosts, MOST_OF_A_KIND);
    for (int k = 1; k <= ghosts; ++k) {
        Brush b{palette(def, directionOf(0)), anchor, out};
        const float behind = 0.45f * float(k);
        if (behind > covered) break;
        EffectShape& s = b.add(EffectKind::Ghost, {-direction.x * behind, 0, -direction.y * behind}, 0.9f * anchor.scale, 0.3f + 0.15f * float(k));
        s.height = 1.9f * anchor.scale, s.span = 1.0f;
    }
}

void AbilityVisualController::appendTrigger(const SkillDef& def, int trigger, AbilityVfx vfx, const EffectAnchor& anchor, Vec3 from, float age, std::vector<EffectShape>& out) {
    if (trigger < 0 || trigger >= def.triggerCount) return;
    const float life = markerEffectLife(vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const AbilityTrigger& t = def.triggers[size_t(trigger)];
    const float progress = age / life;
    const float reach = t.zone >= 0 ? def.zones[size_t(t.zone)].radius : t.radius > 0 ? t.radius : 1.4f;
    Brush b{palette(def, t.source), anchor, out};
    switch (t.effect) {
        case TriggerEffect::Chain: {
            const Vec3 way = anchor.pos - from;
            const float metres = std::sqrt(way.x * way.x + way.z * way.z);
            if (metres > 0.1f) {
                EffectShape& bolt = b.add(EffectKind::Streak, {}, 0.12f, 0.1f + 0.8f * progress);
                bolt.yaw = std::atan2(way.x, way.z);
                bolt.height = metres;
            }
            b.add(EffectKind::Star, {}, 0.8f, progress);
            return;
        }
        case TriggerEffect::Pull:
            b.add(EffectKind::Shockwave, {}, reach, 1.0f - progress);
            b.add(EffectKind::Spiral, {0, 0.05f, 0}, std::min(reach * 0.3f, 1.2f), progress).height = 1.3f;
            return;
        case TriggerEffect::Shield:
        case TriggerEffect::Guard: {
            EffectShape& dome = b.add(EffectKind::Dome, {}, std::max(t.radius * 0.5f, 1.1f), progress);
            dome.height = 1.9f;
            return;
        }
        case TriggerEffect::Mend:
            b.add(EffectKind::Shockwave, {}, reach, progress);
            b.crosses(std::min(reach, 2.0f), 1.2f, progress, 4);
            return;
        case TriggerEffect::Haste:
        case TriggerEffect::Empower: {
            EffectShape& s = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.7f, progress);
            s.height = 2.0f, s.span = t.effect == TriggerEffect::Haste ? 1.2f : 2.4f;
            return;
        }
        case TriggerEffect::Strike:
            b.slash(std::max(def.radius, 1.4f), 2.4f, 0.25f, CHEST, progress);
            b.add(EffectKind::Star, ahead(anchor.yaw) * 0.8f + Vec3{0, CHEST * anchor.scale, 0}, 0.9f, progress);
            return;
        case TriggerEffect::Advance:
            for (int k = 0; k < 3; ++k) {
                EffectShape& s = b.add(EffectKind::Streak, {0, (0.35f + 0.4f * float(k)) * anchor.scale, 0}, 0.07f, 0.1f + 0.8f * progress);
                s.height = t.amount;
            }
            return;
        case TriggerEffect::Quicken:
            b.add(EffectKind::GearRing, {0, CHEST * anchor.scale, 0}, 0.45f, progress);
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.5f, progress);
            return;
        case TriggerEffect::Refund:
        case TriggerEffect::Echo: b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.7f, progress); return;
        case TriggerEffect::Volley:
            b.add(EffectKind::Star, {}, 0.7f, progress);
            b.add(EffectKind::GearRing, {}, 0.5f, progress);
            return;
        case TriggerEffect::Zone: b.add(EffectKind::Shockwave, {}, reach, progress); return;
        case TriggerEffect::Burst:
            b.add(EffectKind::Shockwave, {}, reach, progress);
            b.add(EffectKind::Star, {0, 0.6f, 0}, std::min(1.0f + 0.2f * reach, 2.0f), progress);
            if (vfx == AbilityVfx::GroundCrack) b.add(EffectKind::GroundCrack, {}, reach * 0.8f, progress);
            return;
    }
}

void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float FADE = 0.4f;
    const SkillDef& skill = abilityDef(zone.ability, zone.build);
    const ZoneDef& def = zoneDef(skill, zone.part);
    const float shown = std::clamp(std::min(zone.time / 0.2f, (def.life - zone.time) / FADE), 0.0f, 1.0f);
    const float beat = std::clamp(zone.sinceTick / std::max(def.tick, 0.1f), 0.0f, 1.0f);
    Brush b{zone.part > 0 ? AbilityVisualController::palette(skill, zoneDirection(skill, zone.part)) : AbilityVisualController::palette(skill), anchor, out};
    const auto steady = [&](EffectKind kind, float size) -> EffectShape& {
        EffectShape& s = b.add(kind, {}, size, STEADY_RUNE_AGE);
        s.alpha = shown;
        s.seed = float(zone.serial % 5) * 0.7f;
        return s;
    };
    switch (zone.kind) {
        case ZoneKind::None: break;
        case ZoneKind::Drone:
            steady(EffectKind::GroundRune, 0.8f);
            steady(EffectKind::Rays, 0.13f).height = 1.5f;
            break;
        case ZoneKind::Field:
            steady(EffectKind::GroundRune, def.radius);
            steady(EffectKind::Rays, def.radius * 0.95f).height = 1.7f;
            b.add(EffectKind::Shockwave, {}, def.radius, beat).alpha = 0.6f * shown;
            if (def.shield > 0) {
                EffectShape& shelter = steady(EffectKind::Dome, def.radius);
                shelter.height = 1.5f, shelter.alpha = 0.5f * shown;
            }
            break;
        case ZoneKind::Beacon:
            steady(EffectKind::GroundRune, 1.5f);
            b.add(EffectKind::Shockwave, {}, def.radius, beat).alpha = 0.7f * shown;
            steady(EffectKind::Rays, 0.55f).height = 2.0f;
            b.crosses(1.6f, 1.2f, beat, 5);
            if (def.slow > 0) steady(EffectKind::GroundCrack, def.radius * 0.6f).alpha = 0.3f * shown;
            if (def.damage > 0)
                for (int k = 0; k < 3; ++k) b.add(EffectKind::Star, around(float(k) * 2.1f + float(zone.serial) + std::floor(zone.time * 3.0f), def.radius * 0.6f, 0.3f), 0.45f, beat).alpha = shown;
            break;
        case ZoneKind::Ward: {
            EffectShape& s = steady(EffectKind::Dome, 1.7f);
            s.height = 2.35f, s.alpha = 0.55f * shown;
            b.crosses(1.2f, 1.2f, beat, 3);
            break;
        }
        case ZoneKind::Aura:
            steady(EffectKind::GroundRune, 2.4f).alpha = 0.75f * shown;
            if (skill.look == AbilityId::LifelineProtocol) b.crosses(2.2f, 1.5f, beat, 6);
            b.add(EffectKind::Shockwave, {}, 3.4f, beat).alpha = 0.35f * shown;
            break;
        case ZoneKind::Scout:
            steady(EffectKind::GroundRune, 0.5f).alpha = 0.6f * shown;
            b.add(EffectKind::GearRing, {0, NODE_HEIGHT, 0}, 0.3f, STEADY_RUNE_AGE).alpha = shown;
            break;
        case ZoneKind::Relay: {
            steady(EffectKind::GroundRune, 0.9f);
            EffectShape& column = steady(EffectKind::Pillar, 0.16f);
            column.height = 1.9f;
            b.add(EffectKind::GearRing, {0, NODE_HEIGHT, 0}, 0.42f, STEADY_RUNE_AGE).alpha = shown;
            b.add(EffectKind::Orb, {0, NODE_HEIGHT, 0}, 0.2f + 0.08f * (1.0f - beat), 0.2f).alpha = shown;
            b.add(EffectKind::Shockwave, {}, def.radius * 0.5f, beat).alpha = 0.4f * shown;
            break;
        }
        case ZoneKind::Trail:
            if (def.shield > 0) {
                steady(EffectKind::GroundRune, def.radius).alpha = 0.7f * shown;
                EffectShape& shelter = steady(EffectKind::Dome, def.radius * 0.8f);
                shelter.height = 0.7f, shelter.alpha = 0.4f * shown;
                break;
            }
            steady(EffectKind::GroundCrack, def.radius).alpha = 0.8f * shown;
            b.add(EffectKind::Star, {0, 0.25f + 0.5f * beat, 0}, 0.35f, beat).alpha = shown;
            break;
        case ZoneKind::Echo: {
            const float ripe = std::clamp(zone.time / std::max(def.life, 0.1f), 0.0f, 1.0f);
            EffectShape& rune = b.add(EffectKind::GroundRune, {}, def.radius, STEADY_RUNE_AGE);
            rune.alpha = 0.3f + 0.6f * ripe;
            b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - ripe).alpha = 0.6f;
            break;
        }
        case ZoneKind::Vortex: {
            steady(EffectKind::GroundRune, def.radius * 0.6f).alpha = 0.7f * shown;
            b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - beat).alpha = 0.8f * shown;
            EffectShape& funnel = steady(EffectKind::Spiral, 0.9f);
            funnel.height = 1.6f, funnel.span = 2.4f;
            break;
        }
    }
}

namespace {
constexpr EffectPalette BLOOD{{0.9f, 0.08f, 0.05f}, {1.0f, 0.32f, 0.22f}, {1.0f, 0.2f, 0.12f}};
constexpr EffectPalette VENOM{{0.16f, 0.8f, 0.12f}, {0.55f, 1.0f, 0.4f}, {0.35f, 1.0f, 0.3f}};
constexpr EffectPalette FLAME{{1.0f, 0.3f, 0.04f}, {1.0f, 0.6f, 0.2f}, {1.0f, 0.45f, 0.1f}};
constexpr EffectPalette FROST{{0.35f, 0.7f, 1.0f}, {0.75f, 0.93f, 1.0f}, {0.6f, 0.85f, 1.0f}};
constexpr EffectPalette DAZE{{1.0f, 0.75f, 0.2f}, {1.0f, 0.9f, 0.55f}, {1.0f, 0.85f, 0.4f}};
constexpr EffectPalette SLIP{{0.12f, 0.76f, 0.64f}, {0.45f, 1.0f, 0.9f}, {0.3f, 1.0f, 0.85f}};
constexpr EffectPalette DUST{{0.5f, 0.45f, 0.4f}, {0.7f, 0.64f, 0.56f}, {0.6f, 0.55f, 0.48f}};
constexpr EffectPalette SUNRISE{{0.35f, 1.0f, 0.5f}, {1.0f, 0.95f, 0.65f}, {0.6f, 1.0f, 0.6f}};

const EffectPalette& woundPalette(AbilityId wound) {
    if (wound == AbilityId::Shadowstep) return VENOM;
    return wound == AbilityId::LanternPulse || wound == AbilityId::SteamCharge ? FLAME : BLOOD;
}
}  // namespace

BodyCondition bodyCondition(const Actor& a) {
    BodyCondition c;
    if (!a.alive()) return c;
    if (a.fx.bleedTime > 0) c.wound = a.fx.bleedFrom;
    c.chilled = a.fx.slowTime > 0 && a.faction == Faction::Hostile;
    c.dazed = a.fx.stunTime > 0;
    c.shielded = a.slot >= 0 && (a.fx.shield > 0 || a.fx.guardTime > 0);
    c.untouchable = a.ability.active() && evading(a);
    if (c.shielded) c.shell = effectPalette(classDef(a.cls).skills[0].id);
    return c;
}

void appendCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float TURN = 2 * PI, SHELL_AGE = 0.6f;
    const float tall = anchor.scale;
    if (condition.wound != AbilityId::None) {
        Brush b{woundPalette(condition.wound), anchor, out};
        for (int k = 0; k < 6; ++k) {
            const float own = std::fmod(time * 0.8f + float(k) / 6, 1.0f);
            b.add(EffectKind::Star, around(float(k) * 2.4f + time * 0.6f, 0.42f * tall, (0.35f + 1.5f * own) * tall), 0.32f, own);
        }
    }
    if (condition.chilled) {
        Brush b{FROST, anchor, out};
        for (int k = 0; k < 3; ++k) {
            const float own = std::fmod(time * 0.7f + float(k) / 3, 1.0f);
            EffectShape& wisp = b.add(EffectKind::Smoke, around(TURN * float(k) / 3 + time * 0.5f, 0.45f * tall, 0.2f + 0.5f * own), 0.3f + 0.2f * own, own);
            wisp.alpha = 0.45f, wisp.seed = float(k) * 0.4f;
        }
        EffectShape& ring = b.add(EffectKind::Spiral, {0, 0.08f, 0}, 0.6f * tall, std::fmod(time * 0.6f, 1.0f));
        ring.height = 0.6f, ring.span = 1.2f, ring.alpha = 0.7f;
    }
    if (condition.dazed) {
        Brush b{DAZE, anchor, out};
        for (int k = 0; k < 4; ++k) b.add(EffectKind::Star, around(time * 4.0f + TURN * float(k) / 4, 0.38f * tall, 2.1f * tall), 0.26f, 0.15f);
    }
    if (condition.shielded) {
        Brush b{condition.shell, anchor, out};
        EffectShape& shell = b.add(EffectKind::Dome, {}, 0.85f * tall, SHELL_AGE);
        shell.height = 2.15f * tall, shell.alpha = 0.32f + 0.08f * std::sin(time * 3.0f);
    }
    if (condition.untouchable) {
        Brush b{SLIP, anchor, out};
        EffectShape& veil = b.add(EffectKind::Ghost, ahead(anchor.yaw) * 0.35f, 1.0f * tall, 0.12f);
        veil.height = 1.95f * tall, veil.span = 1.0f, veil.alpha = 0.75f;
    }
}

float flourishLife(BodyFlourish kind) {
    switch (kind) {
        case BodyFlourish::LifeSteal: return 0.6f;
        case BodyFlourish::Knocked: return 0.5f;
        case BodyFlourish::Finisher: return 0.45f;
        case BodyFlourish::Revival: return 1.6f;
    }
    return 0;
}

void appendFlourish(BodyFlourish kind, const EffectAnchor& anchor, Vec3 by, float age, std::vector<EffectShape>& out) {
    const float life = flourishLife(kind);
    if (age < 0 || age >= life) return;
    const float t = age / life;
    switch (kind) {
        case BodyFlourish::LifeSteal: {
            constexpr int WISPS = 5;
            Brush b{BLOOD, anchor, out};
            const Vec3 way = by - anchor.pos;
            const Vec3 side = rightSide(std::atan2(way.x, way.z));
            for (int k = 0; k < WISPS; ++k) {
                const float own = std::clamp(t * 1.5f - float(k) * 0.12f, 0.0f, 1.0f);
                if (own <= 0 || own >= 1) continue;
                const float bow = std::sin(own * PI) * (0.5f * float(k - WISPS / 2) / float(WISPS / 2));
                const Vec3 at = way * own + side * bow + Vec3{0, (CHEST + 0.5f * std::sin(own * PI)) * anchor.scale, 0};
                b.add(EffectKind::Orb, at, 0.11f, 0.2f);
                EffectShape& tail = b.add(EffectKind::Streak, at, 0.06f, 0.2f);
                tail.yaw = std::atan2(way.x, way.z), tail.height = 0.9f;
            }
            return;
        }
        case BodyFlourish::Knocked: {
            Brush b{DUST, anchor, out};
            b.add(EffectKind::Shockwave, {}, 1.0f, t).alpha = 0.6f;
            b.smoke(0.45f, t, DUST.tone, 4);
            return;
        }
        case BodyFlourish::Finisher: {
            Brush b{BLOOD, anchor, out};
            b.slash(1.6f, 3.0f, 0.8f, CHEST, t);
            b.slash(1.6f, -3.0f, -0.8f, CHEST, t);
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.9f, t);
            return;
        }
        case BodyFlourish::Revival: {
            Brush b{SUNRISE, anchor, out};
            b.add(EffectKind::Pillar, {}, 0.8f, t).height = 7.0f;
            b.rays(0.95f, 4.5f, t);
            b.add(EffectKind::GroundRune, {}, 1.5f, t);
            b.crosses(1.0f, 1.8f, t, 6, 1.3f);
            return;
        }
    }
}

void appendProjectileEffect(AbilityId id, Vec3 pos, float yaw, std::vector<EffectShape>& out) {
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{effectPalette(id), anchor, out};
    const bool bolt = id == AbilityId::OverclockBarrage || id == AbilityId::ClockworkDrone;
    b.add(EffectKind::Orb, {}, bolt ? 0.2f : 0.38f, 0.2f);
    b.add(EffectKind::Streak, {}, bolt ? 0.09f : 0.16f, 0.1f).height = bolt ? 2.2f : 1.5f;
}

void appendProjectileEffect(const SkillDef& def, int generation, Vec3 pos, float yaw, std::vector<EffectShape>& out) {
    if (def.build.invested() == 0) return appendProjectileEffect(def.look, pos, yaw, out);
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{AbilityVisualController::palette(def), anchor, out};
    const float size = (generation > 0 ? 0.6f : 1.0f) * def.evolution.size;
    b.add(EffectKind::Orb, {}, 0.32f * size, 0.2f);
    b.add(EffectKind::Streak, {}, 0.13f * size, 0.1f).height = 1.7f * size;
    if (generation == 0 && def.evolution.gears > 0) b.add(EffectKind::GearRing, {}, 0.3f * size, 0.2f);
    if (generation == 0 && def.homing > 0) b.add(EffectKind::Star, {}, 0.5f, 0.3f);
}

namespace {
constexpr Vec3 DEBUG_PATH{0.2f, 1.0f, 0.3f}, DEBUG_REACH{1.0f, 0.25f, 0.1f}, DEBUG_ALLIES{0.2f, 0.6f, 1.0f}, DEBUG_BODY{1.0f, 1.0f, 1.0f}, DEBUG_EVOLVED{1.0f, 0.8f, 0.1f};

void debugDot(Vec3 pos, Vec3 color, float size, std::vector<EffectShape>& out) {
    EffectShape s;
    s.kind = EffectKind::Orb;
    s.pos = pos, s.color = color, s.accent = color, s.size = size, s.age = 0.1f;
    out.push_back(s);
}

void debugCircle(Vec3 pos, float radius, Vec3 color, std::vector<EffectShape>& out) {
    for (int k = 0; k < 40; ++k) {
        const float angle = float(k) / 40 * 2 * PI;
        debugDot(pos + Vec3{std::sin(angle) * radius, 0.12f, std::cos(angle) * radius}, color, 0.07f, out);
    }
}
}  // namespace

void appendZoneDebug(const AbilityZone& zone, std::vector<EffectShape>& out) {
    debugCircle(zone.pos, zoneDef(abilityDef(zone.ability, zone.build), zone.part).radius, zone.part > 0 ? DEBUG_EVOLVED : DEBUG_ALLIES, out);
}

void appendProjectileDebug(const Projectile& shot, std::vector<EffectShape>& out) {
    debugDot(shot.pos, shot.generation > 0 ? DEBUG_EVOLVED : DEBUG_REACH, PROJECTILE_HIT_MARGIN, out);
    debugDot(shot.pos + Vec3{shot.dir.x, 0, shot.dir.y} * std::min(shot.left, 3.0f), DEBUG_PATH, 0.1f, out);
}

void appendAbilityDebug(const Actor& a, std::vector<EffectShape>& out) {
    constexpr int PATH_DOTS = 16;
    const SkillDef* sk = runningAbility(a);
    if (!sk) return;
    const MotionDef& stage = motionStage(*sk, a.ability.stage);
    const auto onPath = [&](float fraction, float height) {
        const Vec2 offset = pathOffset(stage, fraction, a.ability.direction, a.ability.side) * a.ability.stageShare;
        return a.ability.stageOrigin + Vec3{offset.x, height, offset.y};
    };
    for (int k = 0; k <= PATH_DOTS; ++k) debugDot(onPath(float(k) / PATH_DOTS, 0.12f), DEBUG_PATH, 0.09f, out);
    for (int k = 0; k < sk->markerCount; ++k) {
        const AbilityMarker& m = sk->markers[size_t(k)];
        const Vec3 pending = m.cue == AbilityCue::Evolve ? DEBUG_EVOLVED : DEBUG_REACH;
        debugDot(onPath(travelFraction(stage, m.time), 0.45f + 0.12f * float(k % 3)), k < a.ability.nextMarker ? DEBUG_BODY : pending, 0.14f, out);
    }
    debugCircle(a.anim.pos, ACTOR_RADIUS * a.anim.scale, evading(a) ? DEBUG_ALLIES : DEBUG_BODY, out);
    if (sk->allyRadius > 0) debugCircle(a.anim.pos, sk->allyRadius, DEBUG_ALLIES, out);
    for (int k = 0; k < sk->triggerCount; ++k)
        if (sk->triggers[size_t(k)].radius > 0) debugCircle(a.anim.pos, sk->triggers[size_t(k)].radius, DEBUG_EVOLVED, out);
    if (sk->radius <= 0) return;
    if (sk->halfAngle >= FULL_CIRCLE_CONE) return debugCircle(a.anim.pos, sk->radius, DEBUG_REACH, out);
    for (int k = -8; k <= 8; ++k) {
        const float angle = a.anim.yaw + sk->halfAngle * float(k) / 8;
        debugDot(a.anim.pos + Vec3{std::sin(angle) * sk->radius, 0.12f, std::cos(angle) * sk->radius}, DEBUG_REACH, 0.09f, out);
    }
}

}  // namespace game

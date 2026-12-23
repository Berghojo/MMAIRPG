#include "game/content/ability_effects.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float CHEST = 1.15f, MUZZLE_AHEAD = 1.3f, MUZZLE_HEIGHT = 1.12f;
constexpr float STEADY_RUNE_AGE = 0.4f;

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
    void crosses(float radius, float height, float age, int count) {
        for (int k = 0; k < count; ++k) {
            const float around = float(k) * 2.4f + at.yaw, out_ = radius * (0.55f + 0.45f * float((k * 3) % 5) / 4);
            const float own = std::fmod(age + float(k) * 0.23f, 1.0f);
            add(EffectKind::Cross, {std::sin(around) * out_, 0.35f + (0.3f * float(k % 3) + 0.7f * own) * height, std::cos(around) * out_}, 0.15f, own);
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

void appendMarkerEffect(const SkillDef& def, int marker, const EffectAnchor& anchor, float age, std::vector<EffectShape>& out) {
    const AbilityMarker& m = def.markers[size_t(marker)];
    const float life = markerEffectLife(m.vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const float t = age / life;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    const float reach = std::max(def.radius, 1.0f);
    Brush b{effectPalette(def.id), anchor, out};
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
            if (def.id == AbilityId::PistonStrike) b.add(EffectKind::Shockwave, front * 1.0f, reach * 0.75f, t);
            break;
        case AbilityVfx::SlashLeft:
            b.slash(reach, -2.9f, 0.3f, CHEST, t);
            if (isEclipse(def.id)) b.slash(reach * 0.8f, -2.6f, -0.5f, CHEST + 0.2f, t);
            break;
        case AbilityVfx::SlashRight:
            b.slash(reach, 2.9f, -0.3f, CHEST - 0.1f, t);
            if (isEclipse(def.id)) b.slash(reach * 0.8f, 2.6f, 0.6f, CHEST + 0.2f, t);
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
            if (isEclipse(def.id)) {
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
            b.add(EffectKind::GroundRune, {}, isEclipse(def.id) ? 2.0f : 1.7f, t);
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
            b.crosses(2.0f, 1.2f, t, 6);
            break;
        }
        case AbilityVfx::InfuseSpiral: {
            EffectShape& s = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.8f, t);
            s.height = 2.2f, s.span = 2.2f;
            b.add(EffectKind::GroundRune, {}, 1.2f, t);
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.9f, t);
            b.crosses(0.9f, 1.4f, t, 4);
            break;
        }
        case AbilityVfx::Smoke: b.smoke(0.85f, t, {0.26f, 0.12f, 0.5f}, 7); break;
        case AbilityVfx::Sparks:
            b.add(EffectKind::Star, front * 0.7f + Vec3{0, CHEST, 0}, 1.5f, t);
            b.add(EffectKind::Shockwave, {}, 2.6f, t);
            b.rays(0.9f, 1.6f, 0.12f + 0.88f * t);
            if (def.id == AbilityId::SteamCharge) b.add(EffectKind::GroundCrack, front * 0.6f, 2.0f, t * 0.9f);
            break;
        case AbilityVfx::SteamBlast:
            for (int k = 0; k < 6; ++k) {
                const float lateral = k % 2 ? 0.35f : -0.35f, back = 0.4f + float(k / 2) * 0.55f * (0.4f + t);
                EffectShape& s = b.add(EffectKind::Smoke, right * lateral - front * back + Vec3{0, 0.6f + 0.35f * float(k / 2), 0}, 0.45f + 0.55f * t, t);
                s.color = def.id == AbilityId::SteamCharge ? Vec3{0.85f, 0.8f, 0.72f} : Vec3{0.42f, 0.62f, 0.9f};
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
    const MotionDef& motion = def.motion;
    Brush b{effectPalette(def.id), anchor, out};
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
    switch (def.id) {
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

void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float FADE = 0.4f;
    const ZoneDef& def = abilityDef(zone.ability).zone;
    const float shown = std::clamp(std::min(zone.time / 0.2f, (def.life - zone.time) / FADE), 0.0f, 1.0f);
    const float beat = std::clamp(zone.sinceTick / std::max(def.tick, 0.1f), 0.0f, 1.0f);
    Brush b{effectPalette(zone.ability), anchor, out};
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
            break;
        case ZoneKind::Beacon:
            steady(EffectKind::GroundRune, 1.5f);
            b.add(EffectKind::Shockwave, {}, def.radius, beat).alpha = 0.7f * shown;
            steady(EffectKind::Rays, 0.55f).height = 2.0f;
            b.crosses(1.6f, 1.2f, beat, 5);
            break;
        case ZoneKind::Ward: {
            EffectShape& s = steady(EffectKind::Dome, 1.7f);
            s.height = 2.35f, s.alpha = 0.55f * shown;
            b.crosses(1.2f, 1.2f, beat, 3);
            break;
        }
        case ZoneKind::Aura:
            steady(EffectKind::GroundRune, 2.4f).alpha = 0.75f * shown;
            if (zone.ability == AbilityId::LifelineProtocol) b.crosses(2.2f, 1.5f, beat, 6);
            b.add(EffectKind::Shockwave, {}, 3.4f, beat).alpha = 0.35f * shown;
            break;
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

void appendAbilityDebug(const Actor& a, std::vector<EffectShape>& out) {
    constexpr Vec3 PATH{0.2f, 1.0f, 0.3f}, REACH{1.0f, 0.25f, 0.1f}, ALLIES{0.2f, 0.6f, 1.0f}, BODY{1.0f, 1.0f, 1.0f};
    constexpr int PATH_DOTS = 16;
    const SkillDef* sk = runningAbility(a);
    if (!sk) return;
    const auto dot = [&](Vec3 pos, Vec3 color, float size) {
        EffectShape s;
        s.kind = EffectKind::Orb;
        s.pos = pos, s.color = color, s.accent = color, s.size = size, s.age = 0.1f;
        out.push_back(s);
    };
    const auto circle = [&](Vec3 pos, float radius, Vec3 color) {
        for (int k = 0; k < 40; ++k) {
            const float angle = float(k) / 40 * 2 * PI;
            dot(pos + Vec3{std::sin(angle) * radius, 0.12f, std::cos(angle) * radius}, color, 0.07f);
        }
    };
    for (int k = 0; k <= PATH_DOTS; ++k) {
        const Vec2 offset = pathOffset(sk->motion, float(k) / PATH_DOTS, a.ability.direction, a.ability.side);
        dot(a.ability.origin + Vec3{offset.x, 0.12f, offset.y}, PATH, 0.09f);
    }
    for (int k = 0; k < sk->markerCount; ++k) {
        const float fraction = travelFraction(sk->motion, sk->markers[size_t(k)].time);
        const Vec2 offset = pathOffset(sk->motion, fraction, a.ability.direction, a.ability.side);
        dot(a.ability.origin + Vec3{offset.x, 0.45f + 0.12f * float(k % 3), offset.y}, k < a.ability.nextMarker ? BODY : REACH, 0.14f);
    }
    circle(a.anim.pos, ACTOR_RADIUS * a.anim.scale, evading(a) ? ALLIES : BODY);
    if (sk->allyRadius > 0) circle(a.anim.pos, sk->allyRadius, ALLIES);
    if (sk->radius <= 0) return;
    if (sk->halfAngle >= FULL_CIRCLE_CONE) return circle(a.anim.pos, sk->radius, REACH);
    for (int k = -8; k <= 8; ++k) {
        const float angle = a.anim.yaw + sk->halfAngle * float(k) / 8;
        dot(a.anim.pos + Vec3{std::sin(angle) * sk->radius, 0.12f, std::cos(angle) * sk->radius}, REACH, 0.09f);
    }
}

}  // namespace game

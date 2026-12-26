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
constexpr float TURN = 2 * mm::PI;

Vec3 ahead(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
Vec3 rightSide(float yaw) { return {-std::cos(yaw), 0, std::sin(yaw)}; }
Vec3 around(float angle, float radius, float height) { return {std::sin(angle) * radius, height, std::cos(angle) * radius}; }
Vec3 mixed(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
float visualScale(const SkillDef& def) { return std::clamp(def.evolution.size, 0.85f, 1.22f); }
bool isEclipse(AbilityId id) { return id == AbilityId::EclipseDance; }
bool hasBuiltInGhosts(AbilityId id) { return id == AbilityId::SlipstreamStep || id == AbilityId::Shadowstep || id == AbilityId::EclipseDance; }

struct Seal {
    EffectKind kind = EffectKind::GroundRune;
    SealMotif motif = SealMotif::Gears;
};
Seal sealOfClass(ClassId cls) {
    switch (cls) {
        case ClassId::Ronin: return {EffectKind::MoonSeal, SealMotif::Gears};
        case ClassId::Feldscher: return {EffectKind::GroundRune, SealMotif::Petals};
        case ClassId::Klinge: return {EffectKind::GroundRune, SealMotif::Blades};
        case ClassId::Schuetze: return {EffectKind::GroundRune, SealMotif::Reticle};
        case ClassId::Bollwerk:
        case ClassId::Count: break;
    }
    return {};
}
bool liesOnGround(EffectKind kind) {
    return kind == EffectKind::GroundRune || kind == EffectKind::MoonSeal || kind == EffectKind::GroundCrack || kind == EffectKind::Shockwave;
}
Vec3 vanishingSmoke(ClassId cls) { return cls == ClassId::Feldscher ? Vec3{0.08f, 0.42f, 0.26f} : Vec3{0.26f, 0.1f, 0.48f}; }

struct Brush {
    EffectPalette palette;
    const EffectAnchor& at;
    std::vector<EffectShape>& out;
    Seal seal{};

    EffectShape& add(EffectKind kind, Vec3 offset, float size, float age) {
        EffectShape s;
        s.kind = kind;
        s.pos = at.pos + offset;
        s.size = size;
        s.up = liesOnGround(kind) ? at.up : Vec3{0, 1, 0};
        s.yaw = at.yaw;
        s.color = palette.tone;
        s.accent = palette.accent;
        s.age = age;
        s.seed = float(out.size() % 7) * 0.37f;
        out.push_back(s);
        return out.back();
    }
    EffectShape& add(Seal figure, Vec3 offset, float size, float age) {
        EffectShape& s = add(figure.kind, offset, size, age);
        s.span = float(int(figure.motif));
        return s;
    }
    EffectShape& slash(float reach, float sweep, float tilt, float height, float age) {
        EffectShape& s = add(EffectKind::Slash, {0, height * at.scale, 0}, reach, age);
        s.span = sweep;
        s.height = tilt;
        return s;
    }
    void crosses(float radius, float height, float age, int count, float size = 1, float alpha = 0.85f) {
        for (int k = 0; k < count; ++k) {
            const float angle = float(k) * 2.4f + at.yaw;
            const float dist = radius * (0.55f + 0.45f * float((k * 3) % 5) / 4);
            const float own = std::fmod(age + float(k) * 0.23f, 1.0f);
            add(EffectKind::Cross, {std::sin(angle) * dist, 0.35f + (0.28f * float(k % 3) + 0.65f * own) * height, std::cos(angle) * dist}, 0.13f * size, own).alpha = alpha;
        }
    }
    EffectShape& rays(float radius, float height, float age) {
        EffectShape& s = add(EffectKind::Rays, {}, radius, age);
        s.height = height;
        return s;
    }
    void smoke(float size, float age, Vec3 tone, int puffs, float alpha = 0.65f) {
        for (int k = 0; k < puffs; ++k) {
            const float angle = float(k) * 2.4f + at.yaw;
            const float spread = size * (0.25f + 0.5f * age);
            EffectShape& s = add(EffectKind::Smoke, {std::sin(angle) * spread, (0.3f + 0.3f * float(k % 3) + 0.35f * age) * at.scale, std::cos(angle) * spread}, size * (0.65f + 0.35f * age), age);
            s.color = tone;
            s.alpha = alpha;
            s.seed = float(k) * 0.31f;
        }
    }
};

bool delivers(AbilityCue cue) {
    return cue == AbilityCue::Shot || cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Support || cue == AbilityCue::Infuse;
}

int climaxMarkerIndex(const SkillDef& def) {
    int chosen = -1;
    for (int i = 0; i < def.markerCount; ++i) {
        const AbilityMarker& m = def.markers[size_t(i)];
        if (m.recast || !delivers(m.cue)) continue;
        chosen = i;
    }
    return chosen;
}

float healingSize(const SkillDef& def) {
    constexpr float LARGEST = 1.45f;
    const float plain = abilityDef(def.id).heal;
    const float grown = plain > 0 ? std::clamp(def.heal / plain, 1.0f, LARGEST) : 1.0f;
    return grown * visualScale(def);
}

constexpr float THEME_VISIBLE = 0.05f;
constexpr float THEME_MARKER_MIN = 0.15f;

int dominantTheme(const SkillDef& def) {
    int best = -1;
    float bestWeight = THEME_VISIBLE;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        if (def.evolution.theme[size_t(d)] >= bestWeight) bestWeight = def.evolution.theme[size_t(d)], best = d;
    return best;
}

int secondaryTheme(const SkillDef& def, int primary) {
    int second = -1;
    float bestWeight = THEME_VISIBLE;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        if (d != primary && def.evolution.theme[size_t(d)] >= bestWeight) bestWeight = def.evolution.theme[size_t(d)], second = d;
    return second >= 0 ? second : primary;
}

EffectPalette bridgePalette(const SkillDef& def, int bridge) {
    const EffectPalette a = AbilityVisualController::palette(def, bridge);
    const EffectPalette b = AbilityVisualController::palette(def, secondDirectionOfBridge(bridge));
    return {mixed(a.tone, b.tone, 0.5f), mixed(a.accent, b.accent, 0.5f), mixed(a.ember, b.ember, 0.5f)};
}

void appendSingleThemeExtension(const SkillDef& def, int themeIdx, float weight, const EffectAnchor& anchor, float progress, std::vector<EffectShape>& out) {
    const ClassId cls = classOfAbility(def.look);
    const float reach = std::clamp(std::max(def.radius, 1.8f) * 0.85f, 1.5f, 3.8f);
    const float strength = 0.42f + 0.35f * weight;
    const Vec3 front = ahead(anchor.yaw);
    Brush b{AbilityVisualController::palette(def, themeIdx), anchor, out, sealOfClass(classOfAbility(def.look))};
    switch (cls) {
        case ClassId::Bollwerk:
            if (themeIdx == 0) {
                EffectShape& steam = b.add(EffectKind::Smoke, -front * (0.35f + 0.45f * progress) + Vec3{0, (1.1f + 0.35f * progress) * anchor.scale, 0}, 0.42f + 0.35f * progress, progress);
                steam.color = mixed(b.palette.tone, {0.9f, 0.86f, 0.78f}, 0.55f), steam.alpha = strength * 0.75f;
            } else if (themeIdx == 1) {
                b.add(EffectKind::GroundCrack, {}, reach * 0.82f, progress).alpha = strength * 0.78f;
            } else {
                b.add(EffectKind::GearRing, front * 0.35f + Vec3{0, CHEST * anchor.scale, 0}, 0.55f, progress).alpha = strength * 0.82f;
            }
            return;
        case ClassId::Feldscher:
            if (themeIdx == 0) {
                EffectShape& breeze = b.add(EffectKind::Spiral, {0, 0.1f, 0}, 0.65f, progress);
                breeze.height = 1.65f * anchor.scale, breeze.span = 1.4f, breeze.alpha = strength * 0.72f;
            } else if (themeIdx == 1) {
                EffectShape& solar = b.rays(0.7f, 2.0f * anchor.scale, progress);
                solar.alpha = strength * 0.68f;
            } else {
                b.add(EffectKind::Cross, {0, (1.15f + 0.55f * progress) * anchor.scale, 0}, 0.16f, progress).alpha = strength * 0.85f;
            }
            return;
        case ClassId::Klinge:
            if (themeIdx == 0) {
                EffectShape& dash = b.add(EffectKind::Streak, {0, CHEST * anchor.scale, 0}, 0.06f, progress);
                dash.height = 1.85f, dash.alpha = strength * 0.82f;
            } else if (themeIdx == 1) {
                b.slash(reach * 0.88f, -2.5f * anchor.side, -0.45f * anchor.side, CHEST + 0.06f, progress).alpha = strength * 0.85f;
            } else {
                EffectShape& veil = b.add(EffectKind::Smoke, {0, 0.45f * anchor.scale, 0}, 0.55f + 0.3f * progress, progress);
                veil.color = mixed(b.palette.tone, {0.18f, 0.05f, 0.35f}, 0.5f), veil.alpha = strength * 0.68f;
            }
            return;
        case ClassId::Schuetze: {
            const Vec3 muzzle = front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
            if (themeIdx == 0) {
                EffectShape& slip = b.add(EffectKind::Streak, muzzle + front * 0.15f, 0.052f, progress);
                slip.height = 1.55f, slip.alpha = strength * 0.82f;
            } else if (themeIdx == 1) {
                b.add(EffectKind::Star, muzzle + front * 0.1f, 0.62f, progress).alpha = strength * 0.85f;
            } else {
                b.add(EffectKind::GearRing, muzzle, 0.44f, progress).alpha = strength * 0.82f;
            }
            return;
        }
        case ClassId::Ronin:
            if (themeIdx == 0) {
                EffectShape& wind = b.add(EffectKind::Streak, {0, CHEST * anchor.scale, 0}, 0.052f, progress);
                wind.height = 1.9f, wind.alpha = strength * 0.78f;
            } else if (themeIdx == 1) {
                b.slash(reach * 0.96f, 2.7f, 0.1f, CHEST, progress).alpha = strength * 0.82f;
            } else {
                b.add(b.seal, {}, std::min(reach, 2.6f), progress).alpha = strength * 0.52f;
            }
            return;
        case ClassId::Count: return;
    }
}

void appendThemeMarkerExtension(const SkillDef& def, const EffectAnchor& anchor, float progress, std::vector<EffectShape>& out) {
    if (def.build.invested() == 0) return;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) {
        const float weight = def.evolution.theme[size_t(d)];
        if (weight >= THEME_MARKER_MIN) appendSingleThemeExtension(def, d, weight, anchor, progress, out);
    }
    const int tier = masteryTier(def.build);
    if (tier < 3) return;
    const ClassId cls = classOfAbility(def.look);
    const float reach = std::clamp(std::max(def.radius, 1.8f) * 0.9f, 1.6f, 4.0f);
    const int mainDir = dominantTheme(def);
    Brush b{AbilityVisualController::palette(def, mainDir), anchor, out, sealOfClass(classOfAbility(def.look))};
    if (cls == ClassId::Schuetze) {
        const Vec3 muzzle = ahead(anchor.yaw) * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
        b.add(EffectKind::Shockwave, {}, 1.6f, progress).alpha = 0.42f;
        if (tier == MASTERY_TIERS) b.add(EffectKind::Star, muzzle, 0.52f, progress).alpha = 0.58f;
        return;
    }
    if (cls == ClassId::Feldscher) {
        b.add(EffectKind::Shockwave, {}, std::min(std::max(def.allyRadius * 0.6f, 2.0f), 4.5f), progress).alpha = 0.42f;
        if (tier == MASTERY_TIERS) b.add(EffectKind::Star, {0, 2.0f * anchor.scale, 0}, 0.62f, progress).alpha = 0.58f;
        return;
    }
    b.add(EffectKind::Shockwave, {0, 0.04f, 0}, reach, progress).alpha = 0.48f;
    if (tier == MASTERY_TIERS) b.add(EffectKind::Star, ahead(anchor.yaw) * 0.6f + Vec3{0, CHEST * anchor.scale, 0}, 0.65f, progress).alpha = 0.58f;
}

void appendClassMastery(const SkillDef& def, float time, float shown, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    const int tier = masteryTier(def.build);
    if (tier <= 0) return;
    const ClassId cls = classOfAbility(def.look);
    const float tall = anchor.scale;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    const int mainDir = dominantTheme(def);
    const int secondDir = secondaryTheme(def, mainDir);
    Brush primary{AbilityVisualController::palette(def, mainDir), anchor, out, sealOfClass(classOfAbility(def.look))};
    Brush secondary{AbilityVisualController::palette(def, secondDir), anchor, out, sealOfClass(classOfAbility(def.look))};
    switch (cls) {
        case ClassId::Bollwerk:
            if (tier >= 1) {
                EffectShape& ring = primary.add(primary.seal, {}, 0.92f, STEADY_RUNE_AGE);
                ring.alpha = 0.36f * shown, ring.yaw = time * 0.55f;
            }
            if (tier >= 2) {
                primary.add(EffectKind::GearRing, -front * 0.35f + Vec3{0, 1.35f * tall, 0}, 0.32f, STEADY_RUNE_AGE).alpha = 0.44f * shown;
                const float rise = std::fmod(time * 1.1f, 1.0f);
                secondary.add(EffectKind::Star, around(time * 2.0f, 0.55f, (0.4f + 1.05f * rise) * tall), 0.19f, rise).alpha = 0.48f * shown;
            }
            if (tier >= 3) {
                for (int k = 0; k < 2; ++k) {
                    const float own = std::fmod(time * 1.15f + 0.5f * float(k), 1.0f);
                    EffectShape& puff = primary.add(EffectKind::Smoke, -front * 0.28f + right * (k == 0 ? -0.26f : 0.26f) + Vec3{0, (1.35f + 0.4f * own) * tall, 0}, 0.24f + 0.14f * own, own);
                    puff.color = mixed(primary.palette.tone, {0.86f, 0.82f, 0.74f}, 0.6f), puff.alpha = 0.28f * shown;
                }
            }
            if (tier >= MASTERY_TIERS) {
                EffectShape& rim = secondary.add(secondary.seal, {}, 1.42f, STEADY_RUNE_AGE);
                rim.alpha = 0.28f * shown, rim.yaw = -time * 0.45f;
                const float own = std::fmod(time * 1.3f, 1.0f);
                secondary.add(EffectKind::Star, around(-time * 2.2f, 0.8f, (0.4f + 1.2f * own) * tall), 0.21f, own).alpha = 0.48f * shown;
            }
            return;
        case ClassId::Feldscher:
            if (tier >= 1) {
                EffectShape& halo = primary.add(primary.seal, {}, 0.96f, STEADY_RUNE_AGE);
                halo.alpha = 0.3f * shown, halo.yaw = time * 0.45f;
            }
            if (tier >= 2) {
                for (int k = 0; k < 2; ++k) {
                    const float own = std::fmod(time * 0.85f + 0.5f * float(k), 1.0f);
                    primary.add(EffectKind::Cross, around(time * 1.4f + PI * float(k), 0.62f, (0.45f + 1.2f * own) * tall), 0.11f, own).alpha = 0.52f * shown;
                }
            }
            if (tier >= 3) {
                EffectShape& ribbon = primary.add(EffectKind::Spiral, {0, 0.08f, 0}, 0.56f, std::fmod(time * 0.9f, 1.0f));
                ribbon.height = 1.6f * tall, ribbon.span = 1.45f, ribbon.alpha = 0.34f * shown;
                secondary.rays(0.46f, 1.3f * tall, STEADY_RUNE_AGE).alpha = 0.24f * shown;
            }
            if (tier >= MASTERY_TIERS) {
                const float own = std::fmod(time * 0.95f + 0.25f, 1.0f);
                secondary.add(EffectKind::Cross, around(-time * 1.1f, 0.9f, (0.4f + 1.35f * own) * tall), 0.12f, own).alpha = 0.52f * shown;
                secondary.add(EffectKind::Star, {0, 2.02f * tall, 0}, 0.34f, 0.25f).alpha = 0.48f * shown;
            }
            return;
        case ClassId::Klinge:
            if (tier >= 1) {
                const float own = std::fmod(time * 1.1f, 1.0f);
                EffectShape& wisp = primary.add(EffectKind::Smoke, around(time * 2.0f, 0.34f, (0.25f + 0.38f * own) * tall), 0.34f, own);
                wisp.color = mixed(primary.palette.tone, {0.2f, 0.06f, 0.4f}, 0.55f), wisp.alpha = 0.3f * shown;
            }
            if (tier >= 2) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& blade = primary.add(EffectKind::Slash, {0, (0.9f + 0.22f * float(k)) * tall, 0}, 0.84f, 0.32f);
                    blade.yaw = time * 5.2f + PI * float(k), blade.span = 0.62f, blade.height = 0.24f * float(1 - 2 * k), blade.alpha = 0.42f * shown;
                }
            }
            if (tier >= 3) {
                const float own = std::fmod(time * 1.3f, 1.0f);
                EffectShape& shadow = secondary.add(EffectKind::Smoke, around(-time * 1.8f, 0.46f, (0.38f + 0.46f * own) * tall), 0.3f, own);
                shadow.color = mixed(secondary.palette.tone, {0.18f, 0.04f, 0.34f}, 0.55f), shadow.alpha = 0.26f * shown;
                secondary.add(EffectKind::Star, around(time * 3.0f, 0.62f, (0.6f + 0.85f * own) * tall), 0.19f, own).alpha = 0.44f * shown;
            }
            if (tier >= MASTERY_TIERS) {
                EffectShape& edge = secondary.add(EffectKind::Slash, {0, 1.12f * tall, 0}, 1.12f, 0.28f);
                edge.yaw = -time * 5.8f, edge.span = 0.85f, edge.height = -0.32f, edge.alpha = 0.46f * shown;
                secondary.add(EffectKind::Star, {0, CHEST * tall, 0}, 0.3f, 0.2f).alpha = 0.45f * shown;
            }
            return;
        case ClassId::Schuetze:
            if (tier >= 1) {
                EffectShape& reticle = primary.add(primary.seal, {}, 0.8f, STEADY_RUNE_AGE);
                reticle.alpha = 0.3f * shown, reticle.yaw = time * 0.65f;
            }
            if (tier >= 2) {
                primary.add(EffectKind::GearRing, front * 0.65f + Vec3{0, MUZZLE_HEIGHT * tall, 0}, 0.26f, STEADY_RUNE_AGE).alpha = 0.44f * shown;
                const float own = std::fmod(time * 1.6f, 1.0f);
                secondary.add(EffectKind::Star, around(time * 3.0f, 0.5f, (0.7f + 0.75f * own) * tall), 0.17f, own).alpha = 0.46f * shown;
            }
            if (tier >= 3) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& line = primary.add(EffectKind::Streak, right * (k == 0 ? -0.32f : 0.32f) + Vec3{0, (0.85f + 0.32f * float(k)) * tall, 0}, 0.03f, 0.18f);
                    line.height = 0.82f, line.alpha = 0.4f * shown;
                }
            }
            if (tier >= MASTERY_TIERS) {
                const float own = std::fmod(time * 1.8f, 1.0f);
                secondary.add(EffectKind::Star, around(-time * 2.8f, 0.7f, (0.55f + 0.95f * own) * tall), 0.21f, own).alpha = 0.48f * shown;
                primary.rays(0.72f, 0.68f * tall, STEADY_RUNE_AGE).alpha = 0.24f * shown;
            }
            return;
        case ClassId::Ronin:
            if (tier >= 1) {
                EffectShape& seal = primary.add(primary.seal, {}, 0.9f, STEADY_RUNE_AGE);
                seal.alpha = 0.28f * shown, seal.yaw = time * 0.35f;
            }
            if (tier >= 2) {
                EffectShape& arc = primary.add(EffectKind::Slash, {0, 1.06f * tall, 0}, 1.05f, 0.34f);
                arc.yaw = time * 3.1f, arc.span = 1.1f, arc.height = 0.12f, arc.alpha = 0.42f * shown;
                const float own = std::fmod(time * 1.1f, 1.0f);
                secondary.add(EffectKind::Star, around(time * 1.8f, 0.6f, (0.5f + 0.95f * own) * tall), 0.17f, own).alpha = 0.44f * shown;
            }
            if (tier >= 3) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& wind = primary.add(EffectKind::Streak, right * (k == 0 ? -0.34f : 0.34f) + Vec3{0, (0.72f + 0.42f * float(k)) * tall, 0}, 0.028f, 0.2f);
                    wind.height = 0.88f, wind.alpha = 0.36f * shown;
                }
            }
            if (tier >= MASTERY_TIERS) {
                EffectShape& moon = secondary.add(EffectKind::Slash, {0, 1.14f * tall, 0}, 1.24f, 0.3f);
                moon.yaw = -time * 3.6f, moon.span = 0.92f, moon.height = 0.16f, moon.alpha = 0.44f * shown;
                const float own = std::fmod(time * 1.2f + 0.35f, 1.0f);
                secondary.add(EffectKind::Star, around(-time * 2.0f, 0.76f, (0.6f + 1.05f * own) * tall), 0.21f, own).alpha = 0.46f * shown;
            }
            return;
        case ClassId::Count: return;
    }
}

void appendThemeStanding(const SkillDef& def, int themeIdx, float weight, float time, float shown, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    const ClassId cls = classOfAbility(def.look);
    const float tall = anchor.scale;
    const float alpha = (0.28f + 0.26f * weight) * shown;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    Brush b{AbilityVisualController::palette(def, themeIdx), anchor, out, sealOfClass(classOfAbility(def.look))};
    const MotionDef* stage = movingStage(def, time);
    const bool trailGhost = stage && stage->mode != MotionMode::Teleport && !hasBuiltInGhosts(def.look) && stage->distance * travelFraction(*stage, time) >= 0.45f;
    switch (cls) {
        case ClassId::Bollwerk:
            if (themeIdx == 0) {
                const float own = std::fmod(time * 1.25f, 1.0f);
                EffectShape& puff = b.add(EffectKind::Smoke, -front * (0.34f + 0.25f * own) + Vec3{0, (1.28f + 0.38f * own) * tall, 0}, 0.28f + 0.16f * own, own);
                puff.color = mixed(b.palette.tone, {0.9f, 0.84f, 0.74f}, 0.55f), puff.alpha = alpha * 0.85f;
            } else if (themeIdx == 1) {
                const float own = std::fmod(time * 1.5f + 0.3f, 1.0f);
                b.add(EffectKind::Star, around(time * 2.6f, 0.56f, (0.45f + 1.15f * own) * tall), 0.22f, own).alpha = alpha;
            } else {
                b.add(EffectKind::GearRing, around(time * 2.8f, 0.64f, 1.05f * tall), 0.2f, 0.22f).alpha = alpha;
            }
            return;
        case ClassId::Feldscher:
            if (themeIdx == 0) {
                if (trailGhost) {
                    EffectShape& echo = b.add(EffectKind::Ghost, {-direction.x * 0.5f, 0, -direction.y * 0.5f}, 0.85f * tall, 0.45f);
                    echo.height = 1.8f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.85f;
                } else {
                    EffectShape& wind = b.add(EffectKind::Spiral, {0, 0.1f, 0}, 0.52f, std::fmod(time * 1.0f, 1.0f));
                    wind.height = 1.45f * tall, wind.span = 1.35f, wind.alpha = alpha * 0.85f;
                }
            } else if (themeIdx == 1) {
                b.rays(0.55f, 1.55f * tall, STEADY_RUNE_AGE).alpha = alpha * 0.65f;
            } else {
                const float own = std::fmod(time * 0.9f + 0.4f, 1.0f);
                b.add(EffectKind::Cross, around(time * 1.3f, 0.58f, (0.45f + 1.15f * own) * tall), 0.12f, own).alpha = alpha;
            }
            return;
        case ClassId::Klinge:
            if (themeIdx == 0) {
                if (trailGhost) {
                    EffectShape& echo = b.add(EffectKind::Ghost, {-direction.x * 0.52f, 0, -direction.y * 0.52f}, 0.88f * tall, 0.42f);
                    echo.height = 1.85f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.9f;
                } else {
                    EffectShape& streak = b.add(EffectKind::Streak, right * 0.26f + Vec3{0, CHEST * tall, 0}, 0.036f, 0.22f);
                    streak.height = 0.95f, streak.alpha = alpha;
                }
            } else if (themeIdx == 1) {
                EffectShape& edge = b.add(EffectKind::Slash, {0, 1.02f * tall, 0}, 0.88f, 0.3f);
                edge.yaw += time * 5.2f, edge.span = 0.92f, edge.height = 0.34f, edge.alpha = alpha;
            } else {
                const float own = std::fmod(time * 1.05f + 0.2f, 1.0f);
                EffectShape& mist = b.add(EffectKind::Smoke, around(-time * 1.6f, 0.42f, (0.3f + 0.4f * own) * tall), 0.32f, own);
                mist.color = mixed(b.palette.tone, {0.2f, 0.06f, 0.42f}, 0.55f), mist.alpha = alpha * 0.82f;
            }
            return;
        case ClassId::Schuetze:
            if (themeIdx == 0) {
                if (trailGhost) {
                    EffectShape& echo = b.add(EffectKind::Ghost, {-direction.x * 0.5f, 0, -direction.y * 0.5f}, 0.86f * tall, 0.45f);
                    echo.height = 1.84f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.85f;
                } else {
                    EffectShape& slip = b.add(EffectKind::Streak, right * -0.28f + Vec3{0, 1.0f * tall, 0}, 0.034f, 0.18f);
                    slip.height = 0.92f, slip.alpha = alpha;
                }
            } else if (themeIdx == 1) {
                const float own = std::fmod(time * 1.7f, 1.0f);
                b.add(EffectKind::Star, front * 0.7f + Vec3{0, (MUZZLE_HEIGHT + 0.12f * std::sin(time * 8.0f)) * tall, 0}, 0.22f, own).alpha = alpha;
            } else {
                b.add(EffectKind::GearRing, front * 0.55f + Vec3{0, MUZZLE_HEIGHT * tall, 0}, 0.24f, 0.22f).alpha = alpha;
            }
            return;
        case ClassId::Ronin:
            if (themeIdx == 0) {
                if (trailGhost) {
                    EffectShape& echo = b.add(EffectKind::Ghost, {-direction.x * 0.48f, 0, -direction.y * 0.48f}, 0.85f * tall, 0.48f);
                    echo.height = 1.84f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.8f;
                } else {
                    EffectShape& wind = b.add(EffectKind::Streak, right * 0.3f + Vec3{0, 0.96f * tall, 0}, 0.03f, 0.2f);
                    wind.height = 0.95f, wind.alpha = alpha;
                }
            } else if (themeIdx == 1) {
                EffectShape& cut = b.add(EffectKind::Slash, {0, 1.04f * tall, 0}, 1.02f, 0.3f);
                cut.yaw += -time * 3.4f, cut.span = 1.05f, cut.height = 0.14f, cut.alpha = alpha;
            } else {
                EffectShape& seal = b.add(b.seal, {}, 1.02f, STEADY_RUNE_AGE);
                seal.alpha = alpha * 0.65f, seal.yaw = -time * 0.3f;
            }
            return;
        case ClassId::Count: return;
    }
}

void appendBridgeHarmonic(const SkillDef& def, float time, float shown, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    if (def.evolution.bridges == 0) return;
    const ClassId cls = classOfAbility(def.look);
    const float tall = anchor.scale;
    int drawn = 0;
    for (int k = 0; k < EVOLUTION_BRIDGES && drawn < 2; ++k) {
        if ((def.evolution.bridges & uint8_t(1u << k)) == 0) continue;
        ++drawn;
        Brush b{bridgePalette(def, k), anchor, out, sealOfClass(classOfAbility(def.look))};
        const float own = std::fmod(time * 1.15f + 0.37f * float(k), 1.0f);
        const float angle = time * (k % 2 == 0 ? 2.6f : -2.6f) + float(k) * 2.1f;
        switch (cls) {
            case ClassId::Bollwerk:
                b.add(EffectKind::Star, around(angle, 0.74f, (0.65f + 0.85f * own) * tall), 0.24f, own).alpha = 0.48f * shown;
                break;
            case ClassId::Feldscher:
                b.add(EffectKind::Cross, around(angle * 0.6f, 0.78f, (0.5f + 1.15f * own) * tall), 0.13f, own).alpha = 0.52f * shown;
                break;
            case ClassId::Klinge: {
                EffectShape& slash = b.add(EffectKind::Slash, {0, (0.96f + 0.16f * float(k)) * tall, 0}, 1.04f, 0.28f);
                slash.yaw = angle * 1.8f, slash.span = 0.85f, slash.height = 0.28f * (k == 0 ? 1.0f : -1.0f), slash.alpha = 0.45f * shown;
                break;
            }
            case ClassId::Schuetze: {
                EffectShape& line = b.add(EffectKind::Streak, around(angle, 0.44f, (0.85f + 0.25f * float(k)) * tall), 0.036f, 0.18f);
                line.height = 0.9f, line.alpha = 0.46f * shown;
                break;
            }
            case ClassId::Ronin: {
                EffectShape& moon = b.add(EffectKind::Slash, {0, (1.02f + 0.14f * float(k)) * tall, 0}, 1.18f, 0.32f);
                moon.yaw = angle, moon.span = 1.0f, moon.height = 0.12f * (k == 0 ? 1.0f : -1.0f), moon.alpha = 0.42f * shown;
                break;
            }
            case ClassId::Count: break;
        }
    }
}

int zoneDirection(const SkillDef& def, int part) {
    for (int k = 0; k < def.triggerCount; ++k)
        if (def.triggers[size_t(k)].zone == part - 1) return def.triggers[size_t(k)].source;
    return 0;
}

EffectPalette paletteOf(Vec3 colour) { return {colour * 0.8f, mixed(colour, {1, 1, 1}, 0.35f), colour}; }

void sign(Brush& b, int collection, float reach, float progress) {
    const float size = std::clamp(reach, 0.8f, 3.0f), rise = 0.3f + 1.4f * progress;
    const auto aroundRing = [&](int count, float radius, float turn, auto&& draw) {
        for (int k = 0; k < count; ++k) {
            const float angle = turn + float(k) * TURN / float(count);
            draw(Vec3{std::sin(angle) * radius, 0, std::cos(angle) * radius}, angle);
        }
    };
    switch (collection) {
        case 0:
            aroundRing(3, size * 0.6f, progress, [&](Vec3 at, float) {
                EffectShape& soul = b.add(EffectKind::Ghost, at + Vec3{0, rise * 0.5f, 0}, 0.45f, progress);
                soul.height = 1.0f, soul.span = 1.0f;
            });
            break;
        case 1:
            aroundRing(4, size * (0.3f + 0.6f * progress), 0.4f, [&](Vec3 at, float) { b.add(EffectKind::Star, at + Vec3{0, rise, 0}, 0.3f, progress); });
            break;
        case 2:
            aroundRing(2, 0, 4 * progress, [&](Vec3, float angle) {
                EffectShape& wave = b.add(EffectKind::Slash, {0, 0.5f, 0}, size * 0.8f, progress);
                wave.yaw += angle, wave.span = 1.3f, wave.height = 0.4f;
            });
            break;
        case 3:
            aroundRing(2, size * 0.5f, 3 * progress, [&](Vec3 at, float) { b.add(EffectKind::GearRing, at + Vec3{0, 0.3f + 0.4f * rise, 0}, 0.32f, progress); });
            break;
        case 4: {
            b.add(b.seal, {}, size, progress);
            EffectShape& hand = b.add(EffectKind::Streak, {0, 0.1f, 0}, 0.08f, 0.1f + 0.7f * progress);
            hand.yaw += TURN * progress, hand.height = size * 0.9f;
            break;
        }
        case 5:
            b.add(EffectKind::GroundCrack, {}, size * 0.9f, progress);
            aroundRing(2, size * 0.6f, 0.9f, [&](Vec3 at, float) {
                EffectShape& vine = b.add(EffectKind::Spiral, at, 0.22f, progress);
                vine.height = 1.1f, vine.span = 1.6f;
            });
            break;
        case 6:
            aroundRing(3, 0, 2.0f + 5 * progress, [&](Vec3, float angle) {
                EffectShape& arc = b.add(EffectKind::Streak, {0, 0.9f, 0}, 0.07f, 0.1f + 0.8f * progress);
                arc.yaw += angle, arc.height = size;
            });
            break;
        default: break;
    }
}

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

constexpr Vec3 DEBUG_PATH{0.2f, 1.0f, 0.3f}, DEBUG_REACH{1.0f, 0.25f, 0.1f}, DEBUG_ALLIES{0.2f, 0.6f, 1.0f}, DEBUG_BODY{1.0f, 1.0f, 1.0f}, DEBUG_EVOLVED{1.0f, 0.8f, 0.1f};

void debugDot(Vec3 pos, Vec3 color, float size, std::vector<EffectShape>& out) {
    EffectShape s;
    s.kind = EffectKind::Orb;
    s.pos = pos, s.color = color, s.accent = color, s.size = size, s.age = 0.1f;
    out.push_back(s);
}

void debugCircle(Vec3 pos, float radius, Vec3 color, std::vector<EffectShape>& out) {
    for (int k = 0; k < 40; ++k) {
        const float angle = float(k) / 40 * TURN;
        debugDot(pos + Vec3{std::sin(angle) * radius, 0.12f, std::cos(angle) * radius}, color, 0.07f, out);
    }
}
}  // namespace

EffectPalette effectPalette(AbilityId id) {
    if (isEclipse(id)) return {{0.44f, 0.06f, 0.92f}, {1.0f, 0.14f, 0.24f}, {0.96f, 0.14f, 0.26f}};
    switch (classOfAbility(id)) {
        case ClassId::Bollwerk: return {{1.0f, 0.46f, 0.05f}, {1.0f, 0.76f, 0.28f}, {1.0f, 0.60f, 0.14f}};
        case ClassId::Feldscher: return {{0.06f, 0.80f, 0.42f}, {0.42f, 1.0f, 0.66f}, {0.22f, 0.96f, 0.54f}};
        case ClassId::Klinge: return {{0.42f, 0.08f, 1.0f}, {0.74f, 0.40f, 1.0f}, {0.62f, 0.24f, 1.0f}};
        case ClassId::Schuetze: return {{0.06f, 0.44f, 1.0f}, {0.42f, 0.84f, 1.0f}, {0.28f, 0.72f, 1.0f}};
        case ClassId::Ronin: return {{0.16f, 0.40f, 0.90f}, {0.66f, 0.84f, 1.0f}, {0.48f, 0.72f, 1.0f}};
        case ClassId::Count: break;
    }
    return {{0.06f, 0.44f, 1.0f}, {0.42f, 0.84f, 1.0f}, {0.28f, 0.72f, 1.0f}};
}

float markerEffectLife(AbilityVfx vfx) {
    switch (vfx) {
        case AbilityVfx::None: return 0;
        case AbilityVfx::Dust: return 0.42f;
        case AbilityVfx::MuzzleGear: return 0.24f;
        case AbilityVfx::SlashUp:
        case AbilityVfx::SlashLeft:
        case AbilityVfx::SlashRight: return 0.34f;
        case AbilityVfx::SpinRing: return 0.32f;
        case AbilityVfx::Shockwave: return 0.55f;
        case AbilityVfx::GroundCrack: return 1.4f;
        case AbilityVfx::DomeBurst: return 0.85f;
        case AbilityVfx::GroundRune: return 1.0f;
        case AbilityVfx::LightPillars: return 1.2f;
        case AbilityVfx::HealRing: return 0.7f;
        case AbilityVfx::InfuseSpiral: return 0.85f;
        case AbilityVfx::Smoke: return 0.55f;
        case AbilityVfx::Sparks: return 0.42f;
        case AbilityVfx::SteamBlast: return 0.5f;
        case AbilityVfx::CounterArc: return 0.4f;
    }
    return 0;
}

void appendMarkerEffect(const SkillDef& def, int marker, const EffectAnchor& anchor, float age, std::vector<EffectShape>& out) {
    const AbilityMarker& m = def.markers[size_t(marker)];
    const float life = markerEffectLife(m.vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const float t = age / life;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    if (m.cue == AbilityCue::Evolve) return AbilityVisualController::appendTrigger(def, m.trigger, m.vfx, anchor, anchor.pos, age, out);
    const float reach = std::max(def.radius, 1.0f) * visualScale(def);
    const ClassId cls = classOfAbility(def.look);
    if (marker == climaxMarkerIndex(def)) appendThemeMarkerExtension(def, anchor, t, out);
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    switch (m.vfx) {
        case AbilityVfx::None: break;
        case AbilityVfx::Dust:
            b.add(EffectKind::Shockwave, {}, 0.72f, t).alpha = 0.52f;
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Smoke, right * (0.24f * float(2 * k - 1)) - front * (0.25f + 0.45f * t) + Vec3{0, 0.18f, 0}, 0.28f + 0.24f * t, t);
                s.color = {0.5f, 0.45f, 0.4f}, s.alpha = 0.55f, s.seed = float(k) * 0.4f;
            }
            break;
        case AbilityVfx::MuzzleGear: {
            const Vec3 muzzle = front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
            if (def.look == AbilityId::OverclockBarrage) {
                b.add(EffectKind::Star, muzzle + front * 0.12f, 0.42f * (1.0f - 0.4f * t), t).alpha = 0.8f;
                b.add(EffectKind::GearRing, muzzle, 0.36f, t).alpha = 0.45f;
            } else {
                b.add(EffectKind::GearRing, muzzle, 0.48f, t).alpha = 0.85f;
                b.add(EffectKind::Star, muzzle + front * 0.1f, 0.46f * (1.0f - 0.5f * t), t).alpha = 0.9f;
            }
            break;
        }
        case AbilityVfx::SlashUp:
            b.slash(reach, 2.9f * anchor.side, 1.1f * anchor.side, CHEST, t).alpha = 0.9f;
            if (def.look == AbilityId::PistonStrike) {
                b.add(EffectKind::Shockwave, front * 0.9f, reach * 0.72f, t).alpha = 0.72f;
                b.add(EffectKind::Star, front * 1.1f + Vec3{0, 0.4f, 0}, 0.65f, t).alpha = 0.75f;
            }
            break;
        case AbilityVfx::SlashLeft:
            b.slash(cls == ClassId::Ronin ? reach * 1.08f : reach, -2.9f, cls == ClassId::Ronin ? 0.12f : 0.32f, CHEST, t).alpha = 0.9f;
            if (isEclipse(def.look)) b.slash(reach * 0.82f, -2.5f, -0.45f, CHEST + 0.16f, t).alpha = 0.55f;
            break;
        case AbilityVfx::SlashRight:
            b.slash(cls == ClassId::Ronin ? reach * 1.12f : reach, 2.9f, cls == ClassId::Ronin ? -0.08f : -0.32f, CHEST - 0.08f, t).alpha = 0.9f;
            if (isEclipse(def.look)) b.slash(reach * 0.82f, 2.5f, 0.5f, CHEST + 0.16f, t).alpha = 0.55f;
            break;
        case AbilityVfx::SpinRing:
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Slash, {0, (0.98f + 0.24f * float(k)) * anchor.scale, 0}, reach * (1.0f - 0.16f * float(k)), t);
                s.span = -5.4f * anchor.side;
                s.height = 0.12f * float(1 - 2 * k);
                s.yaw += PI * float(k) + float(marker) * 1.3f;
                s.alpha = 0.78f;
            }
            break;
        case AbilityVfx::Shockwave:
            b.add(EffectKind::Shockwave, {}, reach * 1.05f, t).alpha = def.look == AbilityId::SkySeal ? 0.62f : 0.82f;
            if (isEclipse(def.look)) {
                b.slash(reach * 0.95f, 3.6f, 0.55f, CHEST, t).alpha = 0.85f;
                b.slash(reach * 0.95f, -3.6f, -0.55f, CHEST, t).alpha = 0.85f;
            }
            break;
        case AbilityVfx::GroundCrack:
            if (cls == ClassId::Ronin) {
                b.add(EffectKind::Shockwave, {}, reach * 1.05f, t).alpha = 0.75f;
                b.slash(reach * 0.85f, 5.2f, 0.06f, 0.35f, t).alpha = 0.68f;
                break;
            }
            b.add(EffectKind::GroundCrack, {}, reach, t).alpha = 0.88f;
            b.add(EffectKind::Shockwave, {}, reach * 1.08f, std::min(1.0f, age / 0.5f)).alpha = 0.72f;
            if (age < 0.45f) b.smoke(0.95f, age / 0.45f, {0.62f, 0.5f, 0.36f}, 4, 0.52f);
            break;
        case AbilityVfx::DomeBurst: {
            if (cls == ClassId::Ronin) {
                b.slash(1.4f, 2.5f, 0.3f, CHEST, t).alpha = 0.65f;
                b.add(EffectKind::Shockwave, {}, 1.6f, t).alpha = 0.5f;
                break;
            }
            const float radius = std::min(std::max(def.allyRadius, 2.0f), 4.6f) * 0.52f;
            if (def.zone.kind != ZoneKind::Ward) {
                EffectShape& dome = b.add(EffectKind::Dome, {}, radius, t);
                dome.height = radius * 0.95f, dome.alpha = 0.68f;
            }
            b.add(EffectKind::Shockwave, {}, std::min(reach, 4.5f), std::min(1.0f, age / 0.55f)).alpha = 0.65f;
            break;
        }
        case AbilityVfx::GroundRune:
            if (isEclipse(def.look)) {
                b.add(EffectKind::Shockwave, {}, 1.8f, t).alpha = 0.65f;
                b.smoke(0.65f, t, {0.26f, 0.08f, 0.46f}, 3, 0.48f);
                break;
            }
            if (def.look == AbilityId::SkySeal) {
                b.add(EffectKind::Shockwave, {}, std::min(reach, 4.5f), t).alpha = 0.55f;
                b.add(b.seal, {}, 1.6f, t).alpha = 0.42f;
                break;
            }
            b.add(b.seal, {}, 1.55f, t).alpha = 0.68f;
            if (def.zone.kind == ZoneKind::None || def.zone.kind == ZoneKind::Aura) b.add(EffectKind::Shockwave, {}, 2.2f, std::min(1.0f, age / 0.55f)).alpha = 0.55f;
            break;
        case AbilityVfx::LightPillars:
            b.rays(2.5f, 2.8f, t).alpha = 0.55f;
            for (int k = 0; k < 4; ++k) {
                const float angle = float(k) / 4 * TURN + anchor.yaw + 0.4f;
                EffectShape& s = b.add(EffectKind::Pillar, Vec3{std::sin(angle), 0, std::cos(angle)} * 2.5f, 0.58f, t);
                s.height = 3.0f, s.alpha = 0.72f;
            }
            b.add(EffectKind::GearRing, {0, 2.55f * anchor.scale, 0}, 0.7f, t).alpha = 0.65f;
            b.add(EffectKind::Shockwave, {}, std::min(reach, 4.6f), std::min(1.0f, age / 0.65f)).alpha = 0.62f;
            break;
        case AbilityVfx::HealRing: {
            const bool multiPulse = def.look == AbilityId::LifelineProtocol;
            b.add(EffectKind::Shockwave, {}, std::min(def.allyRadius, 6.2f), t).alpha = multiPulse ? 0.48f : 0.72f;
            if (!multiPulse) b.add(EffectKind::Star, front * 0.35f + Vec3{0, 2.05f * anchor.scale, 0}, 0.85f, t).alpha = 0.82f;
            b.crosses(1.9f, 1.15f, t, multiPulse ? 3 : 4, healingSize(def), multiPulse ? 0.62f : 0.82f);
            break;
        }
        case AbilityVfx::InfuseSpiral: {
            EffectShape& s = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.68f, t);
            s.height = 2.0f, s.span = 1.9f, s.alpha = 0.78f;
            b.add(b.seal, {}, 1.05f, t).alpha = 0.52f;
            b.crosses(0.85f, 1.3f, t, 3, healingSize(def), 0.8f);
            break;
        }
        case AbilityVfx::Smoke: b.smoke(0.75f, t, vanishingSmoke(cls), 4, 0.62f); break;
        case AbilityVfx::Sparks:
            b.add(EffectKind::Star, front * 0.65f + Vec3{0, CHEST, 0}, 1.05f, t).alpha = 0.82f;
            b.add(EffectKind::Shockwave, {}, 2.1f, t).alpha = 0.65f;
            if (def.look == AbilityId::SteamCharge) b.add(EffectKind::GroundCrack, front * 0.55f, 1.8f, t * 0.9f).alpha = 0.65f;
            break;
        case AbilityVfx::SteamBlast:
            if (cls == ClassId::Schuetze) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& streak = b.add(EffectKind::Streak, right * (k == 0 ? -0.28f : 0.28f) + Vec3{0, (0.75f + 0.35f * float(k)) * anchor.scale, 0}, 0.05f, t);
                    streak.height = 1.8f, streak.alpha = 0.72f;
                }
                b.add(EffectKind::Shockwave, {}, 1.4f, t).alpha = 0.6f;
                break;
            }
            if (cls == ClassId::Ronin) {
                EffectShape& cut = b.add(EffectKind::Streak, {0, CHEST * anchor.scale, 0}, 0.06f, t);
                cut.height = 2.2f, cut.alpha = 0.78f;
                b.smoke(0.55f, t, {0.65f, 0.78f, 0.94f}, 2, 0.38f);
                break;
            }
            for (int k = 0; k < 4; ++k) {
                const float lateral = k % 2 ? 0.34f : -0.34f, back = 0.35f + float(k / 2) * 0.5f * (0.4f + t);
                EffectShape& s = b.add(EffectKind::Smoke, right * lateral - front * back + Vec3{0, 0.65f + 0.32f * float(k / 2), 0}, 0.4f + 0.42f * t, t);
                s.color = {0.85f, 0.8f, 0.72f}, s.alpha = 0.62f, s.seed = float(k) * 0.4f;
            }
            b.add(EffectKind::Shockwave, {}, 1.6f, t).alpha = 0.58f;
            break;
        case AbilityVfx::CounterArc:
            b.slash(1.35f, 2.5f, 1.35f, CHEST, t).alpha = 0.85f;
            b.slash(1.35f, -2.5f, -1.35f, CHEST, t).alpha = 0.85f;
            break;
    }
}

void appendBodyEffect(const SkillDef& def, float time, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    const MotionDef* stage = movingStage(def, time);
    const MotionDef& motion = stage ? *stage : def.motion;
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    const Vec3 front = ahead(anchor.yaw);
    const bool moving = time > motion.start && time < motion.end;
    const float travelled = travelFraction(motion, time);
    const bool fastMotion = motion.mode == MotionMode::Dash || motion.mode == MotionMode::Curve || def.look == AbilityId::SteamCharge;
    if (moving && fastMotion && motion.mode != MotionMode::Teleport) {
        const Vec2 step = pathOffset(motion, std::min(1.0f, travelled + 0.05f), direction, anchor.side) - pathOffset(motion, travelled, direction, anchor.side);
        for (int k = 0; k < 2; ++k) {
            EffectShape& s = b.add(EffectKind::Streak, Vec3{0, (0.55f + 0.55f * float(k)) * anchor.scale, 0}, 0.042f, 0.14f);
            s.yaw = std::atan2(step.x, step.y);
            s.height = std::min(1.5f, 0.4f + motion.distance * travelled);
            s.alpha = 0.48f;
        }
    }
    if (def.build.invested()) AbilityVisualController::appendLayers(def, time, anchor, direction, out);
    if (stage && stage != &def.motion) return;
    switch (def.look) {
        case AbilityId::IronBastion:
            if (time > motion.start && time < def.impact) {
                const float formed = (time - motion.start) / (def.impact - motion.start);
                EffectShape& dome = b.add(EffectKind::Dome, front * 0.4f, 1.28f, 0.34f * formed);
                dome.height = 1.85f, dome.alpha = 0.58f;
            }
            break;
        case AbilityId::SteamCharge:
            if (moving) {
                for (int k = 0; k < 3; ++k) {
                    const float offset = float(k - 1) * 0.34f;
                    EffectShape& s = b.add(EffectKind::Streak, rightSide(anchor.yaw) * offset + Vec3{0, (0.65f + 0.32f * float(k % 2)) * anchor.scale, 0}, 0.048f, 0.12f);
                    s.height = 2.1f * std::min(1.0f, 2.0f * travelled), s.alpha = 0.62f;
                }
                b.add(EffectKind::GearRing, -front * 0.25f + Vec3{0, CHEST * anchor.scale, 0}, 0.78f, 0.28f).alpha = 0.55f;
            }
            break;
        case AbilityId::SlipstreamStep:
        case AbilityId::Shadowstep:
        case AbilityId::EclipseDance: {
            constexpr int GHOSTS = 3;
            const bool blink = motion.mode == MotionMode::Teleport;
            const float from = motion.start, until = blink ? motion.start + 1e-3f : motion.end;
            for (int k = 0; k < GHOSTS; ++k) {
                const float share = float(k) / float(GHOSTS);
                const float left = from + (until - from) * share;
                const float age = (time - left) / 0.38f;
                if (age <= 0 || age >= 1) continue;
                const float there = blink ? share : travelFraction(motion, left);
                const Vec2 behind = pathOffset(motion, blink ? 1.0f : travelled, direction, anchor.side) - pathOffset(motion, there, direction, anchor.side);
                EffectShape& s = b.add(EffectKind::Ghost, Vec3{-behind.x, 0, -behind.y}, 0.9f * anchor.scale, age);
                s.height = 1.88f * anchor.scale, s.span = 1.0f, s.alpha = 0.58f;
            }
            break;
        }
        case AbilityId::GreatArc:
            if (time < motion.start) {
                const float charged = time / motion.start;
                b.add(EffectKind::Orb, front * -0.45f + rightSide(anchor.yaw) * 0.45f + Vec3{0, 1.32f * anchor.scale, 0}, 0.06f + 0.11f * charged, 0.2f).alpha = 0.72f;
                EffectShape& gather = b.add(EffectKind::Spiral, {0, 0.08f, 0}, 0.75f - 0.22f * charged, std::fmod(time * 2.2f, 1.0f));
                gather.height = 1.35f, gather.span = 1.2f, gather.alpha = 0.32f * charged;
            }
            break;
        case AbilityId::IronStance: {
            const float shown = std::clamp(std::min(time / 0.15f, (def.recovery - time) / 0.2f), 0.0f, 1.0f);
            if (shown <= 0) break;
            EffectShape& guard = b.slash(1.22f, 2.2f, 0.35f, CHEST, 0.35f);
            guard.alpha = 0.46f * shown;
            b.add(b.seal, {}, 1.05f, STEADY_RUNE_AGE).alpha = 0.32f * shown;
            break;
        }
        case AbilityId::SkySeal: {
            const float shown = std::clamp(std::min(time / 0.4f, (motion.end - time) / 0.3f), 0.0f, 1.0f);
            if (shown <= 0) break;
            EffectShape& seal = b.add(b.seal, {}, std::min(def.radius, 4.6f), STEADY_RUNE_AGE);
            seal.alpha = 0.45f * shown, seal.yaw = time * 0.35f;
            EffectShape& rays = b.rays(std::min(def.radius, 4.6f) * 0.9f, 0.45f + 0.55f * shown, STEADY_RUNE_AGE);
            rays.alpha = 0.32f * shown;
            break;
        }
        case AbilityId::PhantomGuard:
            if (time < def.impact) {
                const float shown = std::clamp(time / std::max(def.impact, 0.1f), 0.0f, 1.0f);
                b.slash(1.18f, 2.1f, 0.9f, CHEST, 0.28f).alpha = 0.65f * shown;
                b.slash(1.18f, -2.1f, -0.9f, CHEST, 0.28f).alpha = 0.65f * shown;
            }
            break;
        case AbilityId::LifelineProtocol:
            if (time > 0.15f) {
                const float age = std::min(0.45f, (time - 0.15f) * 1.2f);
                b.add(EffectKind::GearRing, {0, 2.25f * anchor.scale, 0}, 0.62f, 0.2f).alpha = 0.55f;
                b.rays(0.72f, 2.2f, age).alpha = 0.35f;
            }
            break;
        case AbilityId::OverclockBarrage:
            if (time > 0.1f && time < motion.end) b.add(EffectKind::GearRing, front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0}, 0.52f, 0.2f).alpha = 0.68f;
            break;
        default: break;
    }
}

void appendFullLook(int collection, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float BREATH = 2.6f, REACH = 1.0f, STRENGTH = 0.42f;
    const float beat = std::fmod(time / BREATH, 1.0f);
    Brush b{paletteOf(legendaryCatalog().collections[size_t(collection)].colour), anchor, out};
    const size_t first = out.size();
    sign(b, collection, REACH, beat);
    for (size_t k = first; k < out.size(); ++k) out[k].alpha *= STRENGTH * std::sin(PI * beat);
}

EffectPalette AbilityVisualController::palette(const SkillDef& def) {
    constexpr float STRONGEST_TINT = 0.42f;
    EffectPalette p = effectPalette(def.look);
    if (def.build.invested() == 0) return p;
    const float tint = STRONGEST_TINT * std::sqrt(def.evolution.strength);
    p.tone = mixed(p.tone, def.evolution.blend * 0.85f, tint);
    p.accent = mixed(p.accent, mixed(def.evolution.blend, {1, 1, 1}, 0.25f), tint * 0.6f);
    p.ember = mixed(p.ember, def.evolution.blend, tint * 0.8f);
    return p;
}

EffectPalette AbilityVisualController::palette(const SkillDef& def, int direction) {
    EffectPalette base = palette(def);
    if (direction < 0 || def.build.invested() == 0) return base;
    const Vec3 colour = def.evolution.colour[size_t(direction % EVOLUTION_DIRECTIONS)];
    return {mixed(base.tone, colour * 0.82f, 0.5f), mixed(base.accent, mixed(colour, {1, 1, 1}, 0.3f), 0.45f), mixed(base.ember, colour, 0.55f)};
}

void AbilityVisualController::appendLayers(const SkillDef& def, float time, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    constexpr float FADE_IN = 0.1f;
    const EvolutionLook& look = def.evolution;
    const float shown = std::clamp(std::min(time / FADE_IN, (def.length - time) / (2 * FADE_IN)), 0.0f, 1.0f);
    if (shown <= 0) return;
    appendClassMastery(def, time, shown, anchor, out);
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        if (look.theme[size_t(d)] >= THEME_VISIBLE) appendThemeStanding(def, d, look.theme[size_t(d)], time, shown, anchor, direction, out);
    appendBridgeHarmonic(def, time, shown, anchor, out);
}

void AbilityVisualController::appendTrigger(const SkillDef& def, int trigger, AbilityVfx vfx, const EffectAnchor& anchor, Vec3 from, float age, std::vector<EffectShape>& out) {
    if (trigger < 0 || trigger >= def.triggerCount) return;
    const float life = markerEffectLife(vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const AbilityTrigger& t = def.triggers[size_t(trigger)];
    const float progress = age / life;
    const float reach = std::min(t.zone >= 0 ? def.zones[size_t(t.zone)].radius : t.radius > 0 ? t.radius : 1.4f, 6.0f);
    const ClassId cls = classOfAbility(def.look);
    Brush b{palette(def, t.source), anchor, out, sealOfClass(classOfAbility(def.look))};
    switch (t.effect) {
        case TriggerEffect::Chain: {
            const Vec3 way = anchor.pos - from;
            const float metres = std::sqrt(way.x * way.x + way.z * way.z);
            if (metres > 0.1f) {
                EffectShape& bolt = b.add(EffectKind::Streak, {}, 0.085f, 0.12f + 0.8f * progress);
                bolt.yaw = std::atan2(way.x, way.z);
                bolt.height = metres, bolt.alpha = 0.78f;
            }
            b.add(EffectKind::Star, {}, 0.52f, progress).alpha = 0.72f;
            return;
        }
        case TriggerEffect::Pull:
            b.add(EffectKind::Shockwave, {}, reach, 1.0f - progress).alpha = 0.65f;
            return;
        case TriggerEffect::Shield:
        case TriggerEffect::Guard:
            if (cls == ClassId::Klinge || cls == ClassId::Ronin) {
                b.slash(1.25f, 2.2f, 0.4f, CHEST, progress).alpha = 0.68f;
                return;
            }
            if (cls == ClassId::Schuetze) {
                b.rays(std::min(std::max(t.radius * 0.35f, 0.9f), 1.6f), 1.45f, progress).alpha = 0.55f;
                return;
            }
            b.add(EffectKind::Dome, {}, std::min(std::max(t.radius * 0.45f, 1.0f), 1.9f), progress).height = 1.75f;
            out.back().alpha = 0.55f;
            return;
        case TriggerEffect::Mend:
            b.add(EffectKind::Shockwave, {}, std::min(reach, 4.5f), progress).alpha = 0.55f;
            b.crosses(std::min(reach, 1.8f), 1.1f, progress, 3, 0.9f, 0.72f);
            return;
        case TriggerEffect::Haste:
        case TriggerEffect::Empower:
            if (cls == ClassId::Feldscher) {
                EffectShape& s = b.add(EffectKind::Spiral, {0, 0.05f, 0}, 0.62f, progress);
                s.height = 1.75f, s.span = 1.6f, s.alpha = 0.62f;
            } else {
                EffectShape& s = b.add(EffectKind::Streak, {0, CHEST * anchor.scale, 0}, 0.055f, 0.12f + 0.75f * progress);
                s.height = 1.4f, s.alpha = 0.68f;
            }
            return;
        case TriggerEffect::Strike:
            b.slash(std::max(def.radius, 1.4f), 2.4f, 0.22f, CHEST, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Advance:
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Streak, {0, (0.55f + 0.45f * float(k)) * anchor.scale, 0}, 0.055f, 0.1f + 0.8f * progress);
                s.height = std::min(t.amount, 3.0f), s.alpha = 0.65f;
            }
            return;
        case TriggerEffect::Quicken:
        case TriggerEffect::Refund:
            if (cls == ClassId::Bollwerk || cls == ClassId::Schuetze) {
                b.add(EffectKind::GearRing, {0, CHEST * anchor.scale, 0}, 0.36f, progress).alpha = 0.62f;
            } else if (cls == ClassId::Feldscher) {
                b.crosses(0.6f, 1.0f, progress, 2, 0.9f, 0.65f);
            } else {
                b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.45f, progress).alpha = 0.62f;
            }
            return;
        case TriggerEffect::Echo:
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.52f, progress).alpha = 0.65f;
            return;
        case TriggerEffect::Volley:
            if (cls == ClassId::Schuetze || cls == ClassId::Bollwerk) b.add(EffectKind::GearRing, {}, 0.42f, progress).alpha = 0.62f;
            else b.add(EffectKind::Star, {}, 0.52f, progress).alpha = 0.68f;
            return;
        case TriggerEffect::Zone:
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.55f;
            return;
        case TriggerEffect::Burst:
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.68f;
            if (vfx == AbilityVfx::GroundCrack && cls == ClassId::Bollwerk) b.add(EffectKind::GroundCrack, {}, reach * 0.78f, progress).alpha = 0.72f;
            else b.add(EffectKind::Star, {0, 0.55f, 0}, std::min(0.65f + 0.12f * reach, 1.15f), progress).alpha = 0.68f;
            return;
    }
}

void appendZoneEffect(const AbilityZone& zone, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float FADE = 0.4f;
    const SkillDef& skill = abilityDef(zone.ability, zone.build);
    const ZoneDef& def = zoneDef(skill, zone.part);
    const float shown = std::clamp(std::min(zone.time / 0.2f, (def.life - zone.time) / FADE), 0.0f, 1.0f);
    const float beat = std::clamp(zone.sinceTick / std::max(def.tick, 0.1f), 0.0f, 1.0f);
    const ClassId cls = classOfAbility(skill.look);
    Brush b{zone.part > 0 ? AbilityVisualController::palette(skill, zoneDirection(skill, zone.part)) : AbilityVisualController::palette(skill), anchor, out, sealOfClass(classOfAbility(skill.look))};
    const auto steady = [&](auto kind, float size, float alpha = 0.65f) -> EffectShape& {
        EffectShape& s = b.add(kind, {}, size, STEADY_RUNE_AGE);
        s.alpha = alpha * shown;
        s.seed = float(zone.serial % 5) * 0.7f;
        return s;
    };
    switch (zone.kind) {
        case ZoneKind::None: break;
        case ZoneKind::Drone:
            steady(b.seal, 0.75f, 0.58f);
            steady(EffectKind::Rays, 0.12f, 0.45f).height = 1.45f;
            break;
        case ZoneKind::Field:
            steady(b.seal, def.radius, 0.52f);
            steady(EffectKind::Rays, def.radius * 0.92f, 0.36f).height = 1.35f;
            b.add(EffectKind::Shockwave, {}, def.radius, beat).alpha = 0.45f * shown;
            if (def.shield > 0) {
                EffectShape& shelter = steady(EffectKind::Dome, def.radius, 0.32f);
                shelter.height = 1.35f;
            }
            break;
        case ZoneKind::Beacon:
            steady(b.seal, 1.35f, 0.55f);
            b.add(EffectKind::Shockwave, {}, std::min(def.radius, 6.0f), beat).alpha = 0.45f * shown;
            steady(EffectKind::Rays, 0.48f, 0.38f).height = 1.75f;
            b.crosses(1.5f, 1.1f, beat, 3, 0.95f, 0.68f * shown);
            break;
        case ZoneKind::Ward: {
            EffectShape& s = steady(EffectKind::Dome, 1.6f, 0.4f);
            s.height = 2.2f;
            b.crosses(1.1f, 1.1f, beat, 2, 0.9f, 0.65f * shown);
            break;
        }
        case ZoneKind::Aura:
            steady(b.seal, 2.2f, 0.48f);
            if (skill.look == AbilityId::LifelineProtocol) b.crosses(2.0f, 1.35f, beat, 4, 0.95f, 0.65f * shown);
            b.add(EffectKind::Shockwave, {}, 3.1f, beat).alpha = 0.28f * shown;
            break;
        case ZoneKind::Scout:
            steady(b.seal, 0.48f, 0.5f);
            b.add(EffectKind::GearRing, {0, NODE_HEIGHT, 0}, 0.26f, STEADY_RUNE_AGE).alpha = 0.7f * shown;
            break;
        case ZoneKind::Relay: {
            steady(b.seal, 0.8f, 0.5f);
            steady(EffectKind::Pillar, 0.14f, 0.55f).height = 1.7f;
            b.add(EffectKind::GearRing, {0, NODE_HEIGHT, 0}, 0.36f, STEADY_RUNE_AGE).alpha = 0.68f * shown;
            b.add(EffectKind::Shockwave, {}, def.radius * 0.45f, beat).alpha = 0.32f * shown;
            break;
        }
        case ZoneKind::Trail:
            if (def.shield > 0) {
                steady(b.seal, def.radius, 0.48f);
                break;
            }
            if (cls == ClassId::Bollwerk) steady(EffectKind::GroundCrack, def.radius, 0.62f);
            else steady(b.seal, def.radius * 0.85f, 0.42f);
            b.add(EffectKind::Star, {0, 0.25f + 0.4f * beat, 0}, 0.26f, beat).alpha = 0.58f * shown;
            break;
        case ZoneKind::Echo: {
            const float ripe = std::clamp(zone.time / std::max(def.life, 0.1f), 0.0f, 1.0f);
            b.add(b.seal, {}, def.radius, STEADY_RUNE_AGE).alpha = 0.25f + 0.42f * ripe;
            b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - ripe).alpha = 0.48f;
            break;
        }
        case ZoneKind::Vortex: {
            steady(b.seal, def.radius * 0.58f, 0.48f);
            b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - beat).alpha = 0.55f * shown;
            EffectShape& funnel = steady(EffectKind::Spiral, 0.8f, 0.55f);
            funnel.height = 1.45f, funnel.span = 2.0f;
            break;
        }
    }
    if (zone.part != 0 || skill.build.invested() == 0) return;
    const int mainDir = dominantTheme(skill);
    if (mainDir < 0) return;
    Brush tb{AbilityVisualController::palette(skill, mainDir), anchor, out, sealOfClass(classOfAbility(skill.look))};
    if (cls == ClassId::Schuetze && mainDir == 2) tb.add(EffectKind::GearRing, {0, 0.9f, 0}, 0.34f, STEADY_RUNE_AGE).alpha = 0.52f * shown;
    else if (cls == ClassId::Feldscher && mainDir == 1) tb.rays(std::min(def.radius * 0.45f, 1.2f), 1.6f, STEADY_RUNE_AGE).alpha = 0.32f * shown;
    else if (cls == ClassId::Bollwerk && mainDir == 1) tb.add(EffectKind::Star, around(zone.time * 1.8f, std::min(def.radius * 0.55f, 1.4f), 0.55f + 0.5f * beat), 0.28f, beat).alpha = 0.55f * shown;
}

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
    constexpr float SHELL_AGE = 0.6f;
    const float tall = anchor.scale;
    if (condition.wound != AbilityId::None) {
        Brush b{woundPalette(condition.wound), anchor, out};
        for (int k = 0; k < 4; ++k) {
            const float own = std::fmod(time * 0.8f + float(k) / 4, 1.0f);
            b.add(EffectKind::Star, around(float(k) * 2.4f + time * 0.6f, 0.4f * tall, (0.35f + 1.4f * own) * tall), 0.26f, own).alpha = 0.72f;
        }
    }
    if (condition.chilled) {
        Brush b{FROST, anchor, out};
        for (int k = 0; k < 2; ++k) {
            const float own = std::fmod(time * 0.7f + float(k) * 0.5f, 1.0f);
            EffectShape& wisp = b.add(EffectKind::Smoke, around(TURN * float(k) * 0.5f + time * 0.5f, 0.42f * tall, 0.2f + 0.45f * own), 0.26f + 0.16f * own, own);
            wisp.alpha = 0.36f, wisp.seed = float(k) * 0.4f;
        }
        EffectShape& ring = b.add(EffectKind::Spiral, {0, 0.08f, 0}, 0.55f * tall, std::fmod(time * 0.6f, 1.0f));
        ring.height = 0.55f, ring.span = 1.2f, ring.alpha = 0.52f;
    }
    if (condition.dazed) {
        Brush b{DAZE, anchor, out};
        for (int k = 0; k < 3; ++k) b.add(EffectKind::Star, around(time * 4.0f + TURN * float(k) / 3, 0.36f * tall, 2.08f * tall), 0.24f, 0.15f).alpha = 0.85f;
    }
    if (condition.shielded) {
        Brush b{condition.shell, anchor, out};
        EffectShape& shell = b.add(EffectKind::Dome, {}, 0.84f * tall, SHELL_AGE);
        shell.height = 2.1f * tall, shell.alpha = 0.24f + 0.06f * std::sin(time * 3.0f);
    }
    if (condition.untouchable) {
        Brush b{SLIP, anchor, out};
        EffectShape& veil = b.add(EffectKind::Ghost, ahead(anchor.yaw) * 0.35f, 0.96f * tall, 0.14f);
        veil.height = 1.9f * tall, veil.span = 1.0f, veil.alpha = 0.55f;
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
            constexpr int WISPS = 3;
            Brush b{BLOOD, anchor, out};
            const Vec3 way = by - anchor.pos;
            const Vec3 side = rightSide(std::atan2(way.x, way.z));
            for (int k = 0; k < WISPS; ++k) {
                const float own = std::clamp(t * 1.4f - float(k) * 0.14f, 0.0f, 1.0f);
                if (own <= 0 || own >= 1) continue;
                const float bow = std::sin(own * PI) * (0.45f * float(k - 1));
                const Vec3 at = way * own + side * bow + Vec3{0, (CHEST + 0.45f * std::sin(own * PI)) * anchor.scale, 0};
                b.add(EffectKind::Orb, at, 0.09f, 0.2f).alpha = 0.75f;
                EffectShape& tail = b.add(EffectKind::Streak, at, 0.05f, 0.2f);
                tail.yaw = std::atan2(way.x, way.z), tail.height = 0.75f, tail.alpha = 0.65f;
            }
            return;
        }
        case BodyFlourish::Knocked: {
            Brush b{DUST, anchor, out};
            b.add(EffectKind::Shockwave, {}, 0.9f, t).alpha = 0.52f;
            b.smoke(0.4f, t, DUST.tone, 3, 0.52f);
            return;
        }
        case BodyFlourish::Finisher: {
            Brush b{BLOOD, anchor, out};
            b.slash(1.5f, 2.8f, 0.75f, CHEST, t).alpha = 0.85f;
            b.slash(1.5f, -2.8f, -0.75f, CHEST, t).alpha = 0.85f;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.25f, t).alpha = 0.78f;
            return;
        }
        case BodyFlourish::Revival: {
            Brush b{SUNRISE, anchor, out};
            b.add(EffectKind::Pillar, {}, 0.65f, t).height = 5.5f;
            b.rays(0.85f, 3.8f, t).alpha = 0.68f;
            b.add(b.seal, {}, 1.4f, t).alpha = 0.65f;
            b.crosses(1.0f, 1.6f, t, 4, 1.2f, 0.8f);
            return;
        }
    }
}

void appendProjectileEffect(AbilityId id, Vec3 pos, float yaw, std::vector<EffectShape>& out) {
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{effectPalette(id), anchor, out};
    const bool bolt = id == AbilityId::OverclockBarrage || id == AbilityId::ClockworkDrone;
    b.add(EffectKind::Orb, {}, bolt ? 0.18f : 0.32f, 0.2f);
    b.add(EffectKind::Streak, {}, bolt ? 0.08f : 0.13f, 0.1f).height = bolt ? 2.0f : 1.45f;
}

void appendBladeWave(const SkillDef& def, Vec3 pos, float yaw, float width, float tilt, float metresLeft, std::vector<EffectShape>& out) {
    constexpr int CRESCENTS = 3;
    constexpr float CURVE = 1.55f, SWEEP = 2.3f, FULLY_DRAWN = 0.36f, FADE_METRES = 2.0f, SPACING = 0.3f;
    const Vec3 forward{std::sin(yaw), 0, std::cos(yaw)};
    const float strength = std::clamp(metresLeft / FADE_METRES, 0.0f, 1.0f);
    EffectAnchor anchor;
    anchor.yaw = yaw;
    Brush b{AbilityVisualController::palette(def), anchor, out};
    for (int k = 0; k < CRESCENTS; ++k) {
        const float reach = width * CURVE * (1.0f - 0.16f * float(k));
        anchor.pos = pos - forward * (reach + SPACING * float(k));
        EffectShape& crescent = b.slash(reach, SWEEP, tilt, 0, FULLY_DRAWN + 0.05f * float(k));
        crescent.alpha = strength * (k == 0 ? 1.5f : 1.0f - 0.3f * float(k));
        crescent.seed = 0.17f * float(k);
    }
    anchor.pos = pos - forward * 0.2f;
    EffectShape& wake = b.add(EffectKind::Streak, {}, 0.09f, 0.1f);
    wake.height = 1.8f * width, wake.alpha = 0.8f * strength;
}

void appendProjectileEffect(const SkillDef& def, int generation, Vec3 pos, float yaw, std::vector<EffectShape>& out) {
    constexpr float SMALL_WAVE = 0.55f, STEADY = 10.0f;
    if (def.waveRange > 0) return appendBladeWave(def, pos, yaw, SMALL_WAVE, 0.0f, STEADY, out);
    if (def.build.invested() == 0) return appendProjectileEffect(def.look, pos, yaw, out);
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    const float size = (generation > 0 ? 0.6f : 1.0f) * visualScale(def);
    const ClassId cls = classOfAbility(def.look);
    const auto& theme = def.evolution.theme;
    b.add(EffectKind::Orb, {}, 0.25f * size, 0.2f);
    Brush wake{theme[0] >= THEME_MARKER_MIN ? AbilityVisualController::palette(def, 0) : b.palette, anchor, out, sealOfClass(classOfAbility(def.look))};
    wake.add(EffectKind::Streak, {}, 0.11f * size, 0.1f).height = (1.55f + 0.45f * theme[0]) * size;
    if (generation > 0) return;
    if (theme[1] >= THEME_MARKER_MIN || def.homing > 0) {
        Brush edge{AbilityVisualController::palette(def, 1), anchor, out, sealOfClass(classOfAbility(def.look))};
        edge.add(EffectKind::Star, {}, 0.34f * size, 0.26f).alpha = 0.65f;
    }
    if (theme[2] >= THEME_MARKER_MIN) {
        Brush frame{AbilityVisualController::palette(def, 2), anchor, out, sealOfClass(classOfAbility(def.look))};
        if (cls == ClassId::Schuetze || cls == ClassId::Bollwerk) frame.add(EffectKind::GearRing, {}, 0.26f * size, 0.2f).alpha = 0.65f;
        else if (cls == ClassId::Feldscher) frame.add(EffectKind::Cross, {}, 0.16f * size, 0.25f).alpha = 0.7f;
    }
}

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

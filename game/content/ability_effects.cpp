#include "game/content/ability_effects.hpp"
#include "game/content/battle_drama.hpp"
#include "game/content/current_effects.hpp"
#include "game/content/element_effects.hpp"
#include "game/sim/legendary_defs.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float CHEST = FLOURISH_CHEST, MUZZLE_AHEAD = 1.3f, MUZZLE_HEIGHT = 1.12f;
constexpr float STEADY_RUNE_AGE = 0.4f;
constexpr float NODE_HEIGHT = 1.5f;
constexpr float TURN = 2 * mm::PI;

Vec3 ahead(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
Vec3 rightSide(float yaw) { return {-std::cos(yaw), 0, std::sin(yaw)}; }
Vec3 around(float angle, float radius, float height) { return {std::sin(angle) * radius, height, std::cos(angle) * radius}; }
Vec3 mixed(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
float visualScale(const SkillDef& def) { return std::clamp(def.evolution.size, 0.85f, 1.22f); }
bool isEclipse(AbilityId id) { return id == AbilityId::EclipseDance; }
bool hasBuiltInGhosts(AbilityId id) { return id == AbilityId::Shadowstep || id == AbilityId::EclipseDance; }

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
    return kind == EffectKind::GroundRune || kind == EffectKind::MoonSeal || kind == EffectKind::GroundCrack || kind == EffectKind::Shockwave || kind == EffectKind::Magma || kind == EffectKind::IceSheet || kind == EffectKind::BloodPool || kind == EffectKind::HolyGround;
}
Vec3 vanishingSmoke(ClassId cls) { return cls == ClassId::Feldscher ? Vec3{0.08f, 0.42f, 0.26f} : Vec3{0.26f, 0.1f, 0.48f}; }

constexpr EffectPalette SANGUINE{{0.62f, 0.02f, 0.02f}, {1.0f, 0.24f, 0.2f}, {0.9f, 0.08f, 0.07f}};
constexpr EffectPalette RADIANCE{{1.0f, 0.76f, 0.32f}, {1.0f, 0.96f, 0.78f}, {1.0f, 0.86f, 0.48f}};
constexpr EffectPalette VOLT{{0.08f, 0.55f, 0.82f}, {0.58f, 0.96f, 1.0f}, {0.32f, 0.86f, 1.0f}};
enum RemedyPath { BLOOD_PATH, HOLY_PATH, TECH_PATH };
const EffectPalette& remedyPalette(int path) { return path == BLOOD_PATH ? SANGUINE : path == HOLY_PATH ? RADIANCE : VOLT; }
constexpr Vec3 DUST_CLOUD{0.62f, 0.5f, 0.36f};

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
    /** Energy flowing between two points relative to the anchor. */
    void stream(Element element, Vec3 from, Vec3 to, float width, float age, float alpha = 1) {
        const Vec3 way = to - from;
        const float metres = length(way);
        if (metres < 0.1f) return;
        EffectShape& s = add(EffectKind::Stream, from, width, age);
        s.up = way * (1.0f / metres);
        s.yaw = std::atan2(way.x, way.z) + 0.5f * PI;
        s.height = metres, s.span = float(element), s.alpha = alpha;
    }
    /** A soft shaft of light from the sky. */
    void lightShaft(float width, float height, float age, float alpha = 0.72f) { stream(Element::Radiant, {0, height, 0}, {}, width, age, alpha); }
    EffectShape& burst(Element element, Vec3 offset, float size, float age) {
        EffectShape& s = add(EffectKind::Element, offset, size, age);
        s.span = float(element);
        return s;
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
    return cue == AbilityCue::Shot || cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Support || cue == AbilityCue::Infuse || cue == AbilityCue::Armor;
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

float stableSeed(int index, int cycle = 0);
void flameRing(Brush& b, int count, float radius, float height, float age, float alpha, float seconds);
constexpr float MAELSTROM_HEIGHT = 5.2f;
constexpr Vec3 MAELSTROM_DIRT{0.27f, 0.24f, 0.21f}, MAELSTROM_GREY{0.42f, 0.42f, 0.43f}, MAELSTROM_STEAM{0.70f, 0.74f, 0.78f};
void steamPuff(Brush& b, Vec3 at, float size, float age, float alpha, float seed);

void appendSingleThemeExtension(const SkillDef& def, int themeIdx, float weight, const EffectAnchor& anchor, float progress, std::vector<EffectShape>& out) {
    const ClassId cls = classOfAbility(def.look);
    const float reach = std::clamp(std::max(def.radius, 1.8f) * 0.85f, 1.5f, 3.8f);
    const float strength = 0.42f + 0.35f * weight;
    const Vec3 front = ahead(anchor.yaw);
    Brush b{AbilityVisualController::palette(def, themeIdx), anchor, out, sealOfClass(classOfAbility(def.look))};
    if (themeIdx >= FIRST_DIRECTIONS) {
        b.burst(elementalPath(cls, themeIdx), {0, CHEST * anchor.scale, 0}, 1.1f + 0.5f * weight, progress).alpha = strength;
        return;
    }
    switch (cls) {
        case ClassId::Bollwerk:
            if (themeIdx == 0) {
                EffectShape& dust = b.add(EffectKind::Smoke, -front * (0.35f + 0.45f * progress) + Vec3{0, (0.25f + 0.35f * progress) * anchor.scale, 0}, 0.45f + 0.38f * progress, progress);
                dust.color = mixed(b.palette.tone, DUST_CLOUD, 0.55f), dust.alpha = strength * 0.78f, dust.seed = stableSeed(themeIdx + 3, 1);
                b.add(EffectKind::GroundCrack, {}, reach * 0.72f, progress).alpha = strength;
            } else if (themeIdx == 1) {
                b.add(EffectKind::GroundCrack, {}, reach * 0.82f, progress).alpha = strength * 0.78f;
            } else {
                b.add(b.seal, {}, std::min(reach, 2.6f), progress).alpha = strength * 0.82f;
            }
            return;
        case ClassId::Feldscher:
            if (themeIdx == BLOOD_PATH) {
                b.burst(Element::Blood, {0, CHEST * anchor.scale, 0}, 1.1f + 0.5f * weight, progress).alpha = strength;
            } else if (themeIdx == HOLY_PATH) {
                b.rays(0.7f, 2.6f * anchor.scale, progress).alpha = strength * 0.8f;
                b.burst(Element::Radiant, {0, 1.5f * anchor.scale, 0}, 1.3f, progress).alpha = strength;
            } else {
                b.burst(Element::Tech, {0, CHEST * anchor.scale, 0}, 1.2f, progress).alpha = strength;
            }
            return;
        case ClassId::Klinge:
            if (themeIdx == 0) {
                EffectShape& bolt = b.add(EffectKind::Streak, {0, CHEST * anchor.scale, 0}, 0.068f, progress);
                bolt.height = 2.0f, bolt.alpha = strength * 0.88f;
            } else if (themeIdx == 1) {
                b.slash(reach * 0.92f, -2.6f * anchor.side, -0.45f * anchor.side, CHEST + 0.06f, progress).alpha = strength * 0.88f;
            } else {
                steamPuff(b, front * (0.25f + 0.35f * progress) + Vec3{0, (0.48f + 0.36f * progress) * anchor.scale, 0}, 0.52f + 0.38f * progress, progress, strength * 0.78f, stableSeed(7, 2));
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
    const auto elements = def.evolution.theme.begin() + FIRST_DIRECTIONS;
    const int strongestElement = int(std::max_element(elements, def.evolution.theme.end()) - def.evolution.theme.begin());
    constexpr int MOST_THEMES_SHOWN = 3;
    int shown = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d) {
        const float weight = def.evolution.theme[size_t(d)];
        if (weight < THEME_MARKER_MIN || shown == MOST_THEMES_SHOWN || (d >= FIRST_DIRECTIONS && d != strongestElement)) continue;
        appendSingleThemeExtension(def, d, weight, anchor, progress, out);
        ++shown;
    }
    const int tier = def.mastery;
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
    const int tier = def.mastery;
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
                    const float phase = std::max(time, 0.0f) * 1.15f + 0.5f * float(k);
                    const float own = std::fmod(phase, 1.0f);
                    EffectShape& puff = primary.add(EffectKind::Smoke, -front * 0.28f + right * (k == 0 ? -0.26f : 0.26f) + Vec3{0, (1.35f + 0.4f * own) * tall, 0}, 0.24f + 0.14f * own, own);
                    puff.color = mixed(primary.palette.tone, {0.86f, 0.82f, 0.74f}, 0.6f), puff.alpha = 0.28f * shown;
                    puff.seed = stableSeed(k + 73, int(std::floor(phase)));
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
                const float phase = std::max(time, 0.0f) * 1.1f;
                const float own = std::fmod(phase, 1.0f);
                const Vec3 at = around(time * 2.0f, 0.34f, (0.25f + 0.38f * own) * tall);
                if (mainDir == 2) steamPuff(primary, at, 0.32f, own, 0.34f * shown, stableSeed(77, int(std::floor(phase))));
                else {
                    EffectShape& wisp = primary.add(EffectKind::Smoke, at, 0.34f, own);
                    wisp.color = mixed(primary.palette.tone, mainDir == 1 ? Vec3{0.12f, 0.72f, 0.16f} : Vec3{0.28f, 0.62f, 1.0f}, 0.45f);
                    wisp.alpha = 0.3f * shown, wisp.seed = stableSeed(77, int(std::floor(phase)));
                }
            }
            if (tier >= 2) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& blade = primary.add(EffectKind::Slash, {0, (0.9f + 0.22f * float(k)) * tall, 0}, 0.84f, 0.32f);
                    blade.yaw = time * 5.2f + PI * float(k), blade.span = 0.62f, blade.height = 0.24f * float(1 - 2 * k), blade.alpha = 0.42f * shown;
                }
            }
            if (tier >= 3) {
                const float phase = std::max(time, 0.0f) * 1.3f;
                const float own = std::fmod(phase, 1.0f);
                const Vec3 at = around(-time * 1.8f, 0.46f, (0.38f + 0.46f * own) * tall);
                if (secondDir == 2) steamPuff(secondary, at, 0.3f, own, 0.3f * shown, stableSeed(83, int(std::floor(phase))));
                else {
                    EffectShape& mist = secondary.add(EffectKind::Smoke, at, 0.3f, own);
                    mist.color = mixed(secondary.palette.tone, secondDir == 1 ? Vec3{0.12f, 0.72f, 0.16f} : Vec3{0.28f, 0.62f, 1.0f}, 0.45f);
                    mist.alpha = 0.26f * shown, mist.seed = stableSeed(83, int(std::floor(phase)));
                }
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

constexpr float STEAM_REACH = 3.5f;

float stableSeed(int index, int cycle) {
    return std::fmod(std::abs(float(index) * 0.618034f + float(cycle) * 0.371f), 1.0f);
}

/** Tongues of fire standing in a ring of `radius` around the anchor, slowly wandering with `seconds`. */
void flameRing(Brush& b, int count, float radius, float height, float age, float alpha, float seconds) {
    for (int k = 0; k < count; ++k) {
        EffectShape& tongue = b.add(EffectKind::Flame, around(TURN * float(k) / float(count) + seconds * 0.7f, radius, 0.0f), 0.24f + 0.16f * height, age);
        tongue.height = height * (0.75f + 0.25f * std::sin(seconds * 5.0f + 2.4f * float(k))), tongue.alpha = std::clamp(alpha, 0.0f, 1.0f), tongue.seed = float(k) * 0.37f;
    }
}
void steamPuff(Brush& b, Vec3 at, float size, float age, float alpha, float seed) {
    EffectShape& puff = b.add(EffectKind::Smoke, at, std::clamp(size, 0.08f, 30.0f), std::clamp(age, 0.0f, 1.0f));
    puff.color = mixed(b.palette.tone, {0.92f, 0.96f, 1.0f}, 0.8f);
    puff.alpha = std::clamp(alpha, 0.0f, 1.0f);
    puff.seed = std::fmod(std::abs(seed), 1.0f);
}

struct MaelstromPuff {
    float turn = 0, away = 0, lift = 0, size = 0;
    Vec3 tone;
};

/** Dirt and steam dragged along the floor towards the eye. */
MaelstromPuff draggedAlongFloor(float reach, float own, float start, float time) {
    const float left = 1.0f - own;
    return {start - 3.6f * own * own - time * 0.7f, reach * (0.2f + 0.85f * left), 0.25f + 0.5f * own, reach * (0.13f + 0.09f * left), mixed(MAELSTROM_DIRT, MAELSTROM_GREY, own)};
}

/** The leaning column that carries everything up and opens at the top. */
MaelstromPuff carriedUpwards(float reach, float own, float start, float time) {
    const float open = 0.1f + 0.3f * own * own;
    return {start - 5.0f * own - time * 1.9f, reach * open, MAELSTROM_HEIGHT * own, reach * (0.11f + 0.13f * own), mixed(MAELSTROM_GREY, MAELSTROM_STEAM, own)};
}

/** Around a hero only a low, thin wreath, so that they stay in sight. */
void appendSteamMaelstrom(Brush& b, float reach, float time, float shown, bool aroundHero = false) {
    constexpr int ON_FLOOR = 16, IN_COLUMN = 18;
    constexpr float FLOOR_PACE = 0.62f, COLUMN_PACE = 0.8f;
    const auto layer = [&](int puffs, float pace, float strength, int family, auto&& place) {
        for (int k = 0; k < puffs; ++k) {
            const float phase = time * pace + float(k) * 0.618034f, own = std::fmod(phase, 1.0f);
            const MaelstromPuff puff = place(reach, own, TURN * float(k) / float(puffs), time);
            EffectShape& s = b.add(EffectKind::Smoke, around(puff.turn, puff.away, puff.lift), puff.size, 0.1f + 0.5f * own);
            s.color = puff.tone;
            s.alpha = std::clamp(strength * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f)), 0.0f, 1.0f);
            s.seed = stableSeed(k + family, int(std::floor(phase)));
        }
    };
    constexpr float WREATH = 0.22f;
    layer(ON_FLOOR, FLOOR_PACE, aroundHero ? WREATH : 0.8f, 29, draggedAlongFloor);
    if (aroundHero) return;
    layer(IN_COLUMN, COLUMN_PACE, 0.9f, 61, carriedUpwards);
}

/** A push of the steam path: billowing volumetric steam rolling outwards, plus wind-shear ring and exhaust jets on standalone bursts. */
void steamWreath(Brush& b, float reach, float progress, int puffs, bool burstJets = false) {
    const float clamped = std::clamp(progress, 0.0f, 1.0f);
    const float spread = 1.0f - (1.0f - clamped) * (1.0f - clamped);
    const float fade = 1.0f - clamped;
    const float scale = std::clamp(reach / STEAM_REACH, 0.85f, 1.6f);
    if (burstJets) {
        EffectShape& arc = b.slash(std::clamp(reach * (0.35f + 0.65f * spread), 0.5f, 28.0f), 5.6f, 0.04f, 0.55f, clamped);
        arc.yaw += 0.6f * spread;
        arc.color = {0.78f, 0.88f, 0.96f};
        arc.accent = {0.96f, 0.99f, 1.0f};
        arc.alpha = 0.74f * fade;
        constexpr int JETS = 3;
        for (int k = 0; k < JETS; ++k) {
            const float angle = TURN * (float(k) + 0.5f) / float(JETS) + b.at.yaw;
            EffectShape& jet = b.add(EffectKind::Streak, around(angle, reach * (0.28f + 0.72f * spread), 0.42f + 0.25f * clamped), 0.07f * scale, std::min(1.0f, 0.12f + 0.88f * clamped));
            jet.yaw = angle;
            jet.height = std::clamp(reach * 0.45f * (0.4f + 0.6f * fade), 0.35f, 4.5f);
            jet.color = {0.82f, 0.91f, 0.98f};
            jet.accent = {0.98f, 1.0f, 1.0f};
            jet.alpha = 0.8f * fade;
        }
    }
    for (int k = 0; k < puffs; ++k) {
        const float angle = TURN * float(k) / float(puffs) + b.at.yaw;
        const float radius = reach * (0.2f + 0.72f * spread);
        const float lift = 0.3f + 0.55f * clamped + 0.16f * float(k % 2);
        steamPuff(b, around(angle, radius, lift), (0.62f + 0.8f * spread) * scale, clamped, 0.85f * (1.0f - 0.8f * clamped), stableSeed(k, 1));
    }
}

void appendThemeStanding(const SkillDef& def, int themeIdx, float weight, float time, float shown, const EffectAnchor& anchor, Vec2 direction, std::vector<EffectShape>& out) {
    const ClassId cls = classOfAbility(def.look);
    const float tall = anchor.scale;
    const float alpha = (0.28f + 0.26f * weight) * shown;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    Brush b{AbilityVisualController::palette(def, themeIdx), anchor, out, sealOfClass(classOfAbility(def.look))};
    if (themeIdx >= FIRST_DIRECTIONS) {
        EffectShape& ribbon = b.add(EffectKind::Orbit, {0, (0.55f + 0.3f * float(themeIdx - FIRST_DIRECTIONS)) * tall, 0}, 0.7f * tall, STEADY_RUNE_AGE);
        ribbon.span = float(elementalPath(cls, themeIdx)), ribbon.height = 0.15f * tall, ribbon.alpha = alpha, ribbon.yaw = time * 5.0f + float(themeIdx);
        return;
    }
    const MotionDef* stage = movingStage(def, time);
    const bool trailGhost = stage && stage->mode != MotionMode::Teleport && !hasBuiltInGhosts(def.look) && stage->distance * travelFraction(*stage, time) >= 0.45f;
    switch (cls) {
        case ClassId::Bollwerk:
            if (themeIdx == 0) {
                const float phase = std::max(time, 0.0f) * 1.25f;
                const float own = std::fmod(phase, 1.0f);
                EffectShape& puff = b.add(EffectKind::Smoke, -front * (0.34f + 0.25f * own) + Vec3{0, (0.15f + 0.4f * own) * tall, 0}, 0.28f + 0.18f * own, own);
                puff.color = mixed(b.palette.tone, DUST_CLOUD, 0.55f), puff.alpha = alpha * 0.85f;
                puff.seed = stableSeed(4, int(std::floor(phase)));
            } else if (themeIdx == 1) {
                const float own = std::fmod(std::max(time, 0.0f) * 1.5f + 0.3f, 1.0f);
                b.add(EffectKind::Star, around(time * 2.6f, 0.56f, (0.45f + 1.15f * own) * tall), 0.22f, own).alpha = alpha;
                flameRing(b, 2, 0.48f * tall, 0.55f * tall, STEADY_RUNE_AGE, alpha * 0.58f, time);
            } else {
                b.rays(0.55f, 2.0f * tall, 0.3f).alpha = alpha * 0.8f;
            }
            return;
        case ClassId::Feldscher:
            if (themeIdx == BLOOD_PATH) {
                for (int k = 0; k < 2; ++k) {
                    const float turn = time * 2.2f + PI * float(k);
                    b.stream(Element::Blood, around(turn, 0.62f, 0.15f), around(turn + 1.6f, 0.3f, 1.55f * tall), 0.16f, STEADY_RUNE_AGE, std::min(1.0f, alpha * 1.6f));
                }
            } else if (themeIdx == HOLY_PATH) {
                b.rays(0.55f, 1.9f * tall, STEADY_RUNE_AGE).alpha = alpha * 0.9f;
            } else {
                EffectShape& spark = b.burst(Element::Tech, around(time * 3.1f, 0.56f, (0.65f + 0.72f * std::fmod(std::max(time, 0.0f) * 0.7f, 1.0f)) * tall), 0.32f, std::fmod(std::max(time, 0.0f) * 2.6f, 1.0f));
                spark.alpha = std::min(1.0f, alpha * 1.15f);
            }
            return;
        case ClassId::Klinge:
            if (themeIdx == 0) {
                if (trailGhost) {
                    EffectShape& echo = b.add(EffectKind::Ghost, {-direction.x * 0.52f, 0, -direction.y * 0.52f}, 0.88f * tall, 0.42f);
                    echo.height = 1.85f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.9f;
                } else {
                    EffectShape& streak = b.add(EffectKind::Streak, right * 0.26f + Vec3{0, CHEST * tall, 0}, 0.04f, 0.22f);
                    streak.height = 1.05f, streak.alpha = alpha * 0.95f;
                }
            } else if (themeIdx == 1) {
                EffectShape& edge = b.add(EffectKind::Slash, {0, 1.02f * tall, 0}, 0.9f, 0.3f);
                edge.yaw += time * 5.2f, edge.span = 0.96f, edge.height = 0.34f, edge.alpha = alpha * 0.9f;
            } else {
                const float phase = std::max(time, 0.0f) * 1.15f + 0.2f;
                const float own = std::fmod(phase, 1.0f);
                steamPuff(b, around(-time * 1.6f, 0.42f, (0.35f + 0.55f * own) * tall), 0.28f + 0.22f * own, own, alpha * 0.8f, stableSeed(9, int(std::floor(phase))));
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
                    echo.height = 1.84f * tall, echo.span = 1.0f, echo.alpha = alpha * 0.75f;
                } else {
                    EffectShape& wind = b.add(EffectKind::Streak, right * 0.3f + Vec3{0, 0.96f * tall, 0}, 0.03f, 0.2f);
                    wind.height = 0.95f, wind.alpha = alpha * 0.85f;
                }
                const float phase = time * 1.35f;
                const float own = std::fmod(phase, 1.0f);
                steamPuff(b, -front * (0.32f + 0.42f * own) + Vec3{0, (0.72f + 0.58f * own) * tall, 0}, 0.28f + 0.26f * own, own, alpha * 0.82f, stableSeed(2, int(std::floor(phase))));
            } else if (themeIdx == 1) {
                EffectShape& cut = b.add(EffectKind::Slash, {0, 1.04f * tall, 0}, 0.96f, 0.3f);
                cut.yaw += -time * 3.4f, cut.span = 1.05f, cut.height = 0.14f, cut.alpha = alpha * 0.75f;
                flameRing(b, 3, 0.46f * tall, 0.62f * tall, STEADY_RUNE_AGE, alpha * 0.58f, time);
            } else {
                EffectShape& seal = b.add(b.seal, {}, 1.02f, STEADY_RUNE_AGE);
                seal.alpha = alpha * 0.5f, seal.yaw = -time * 0.3f;
            }
            return;
        case ClassId::Count: return;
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
constexpr EffectPalette LAVA{{1.0f, 0.3f, 0.05f}, {1.0f, 0.72f, 0.3f}, {1.0f, 0.45f, 0.1f}};
constexpr EffectPalette BRASS{{0.95f, 0.66f, 0.2f}, {1.0f, 0.86f, 0.5f}, {1.0f, 0.74f, 0.32f}};
constexpr EffectPalette HOLY{{1.0f, 0.8f, 0.38f}, {1.0f, 0.97f, 0.84f}, {1.0f, 0.89f, 0.6f}};

EffectPalette elementPalette(Element element) {
    const ElementColours colours = elementColours(element);
    return {colours.tone, colours.light, colours.tone};
}
constexpr EffectPalette SLIP{{0.12f, 0.76f, 0.64f}, {0.45f, 1.0f, 0.9f}, {0.3f, 1.0f, 0.85f}};
constexpr EffectPalette DUST{{0.5f, 0.45f, 0.4f}, {0.7f, 0.64f, 0.56f}, {0.6f, 0.55f, 0.48f}};
constexpr EffectPalette SUNRISE{{0.35f, 1.0f, 0.5f}, {1.0f, 0.95f, 0.65f}, {0.6f, 1.0f, 0.6f}};

const EffectPalette& woundPalette(AbilityId wound) {
    if (abilityDef(wound).burns) return FLAME;
    if (wound == AbilityId::Shadowstep) return VENOM;
    return wound == AbilityId::SteamCharge ? FLAME : BLOOD;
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

namespace {
constexpr int VENOM_PATH = 1, STEAM_PATH = 2;
constexpr EffectPalette LIGHTNING{{0.30f, 0.58f, 1.0f}, {0.86f, 0.95f, 1.0f}, {0.62f, 0.84f, 1.0f}};

bool blowsSteam(ClassId cls, int source) { return cls == ClassId::Ronin || (cls == ClassId::Klinge && source == STEAM_PATH); }

void lightning(Brush& b, Vec3 from, Vec3 to, float t, int salt) {
    constexpr int KINKS = 5;
    constexpr float SWERVE = 0.11f, FLICKERS = 4.0f;
    const Vec3 way = to - from;
    const float metres = std::sqrt(way.x * way.x + way.z * way.z);
    if (metres < 0.2f) return;
    const Vec3 side{way.z / metres, 0, -way.x / metres};
    const int flicker = int(t * FLICKERS);
    Vec3 last = from;
    for (int k = 1; k <= KINKS; ++k) {
        const float share = float(k) / KINKS;
        const float swerve = k == KINKS ? 0.0f : (stableSeed(k + 5 * salt, flicker) - 0.5f) * 2.0f * SWERVE * metres;
        const float lift = k == KINKS ? 0.0f : (stableSeed(k + 19 * salt, flicker) - 0.5f) * 0.24f;
        const Vec3 next = from + way * share + side * swerve + Vec3{0, lift, 0};
        const Vec3 leg = next - last;
        EffectShape& bolt = b.add(EffectKind::Streak, next, 0.14f * (1.0f - 0.55f * t), 0.08f + 0.82f * t);
        bolt.yaw = std::atan2(leg.x, leg.z), bolt.height = std::sqrt(leg.x * leg.x + leg.z * leg.z), bolt.alpha = 0.98f;
        if (k == 2 || k == 4) {
            const float branchSign = k == 2 ? 1.0f : -1.0f;
            const Vec3 tip = next + (way * 0.18f) + side * (branchSign * 0.22f * metres) + Vec3{0, 0.16f * branchSign, 0};
            const Vec3 bleg = tip - next;
            EffectShape& fork = b.add(EffectKind::Streak, tip, 0.065f * (1.0f - 0.6f * t), 0.14f + 0.78f * t);
            fork.yaw = std::atan2(bleg.x, bleg.z), fork.height = std::sqrt(bleg.x * bleg.x + bleg.z * bleg.z), fork.alpha = 0.72f;
        }
        last = next;
    }
}

void venomBurst(Brush& b, float reach, float t) {
    constexpr int CLOUDS = 6;
    b.palette = VENOM;
    const float spread = 1.0f - (1.0f - t) * (1.0f - t);
    const float fade = 1.0f - t;
    EffectShape& splash = b.add(EffectKind::Element, {0, 0.9f, 0}, std::min(reach, 3.2f), t);
    splash.span = float(Element::Nature);
    b.add(EffectKind::Shockwave, {}, reach, t).alpha = 0.82f;
    for (int k = 0; k < CLOUDS; ++k) {
        const float angle = TURN * float(k) / CLOUDS + 0.35f * spread;
        const float lift = 0.35f + 0.95f * t + 0.18f * float(k % 2);
        EffectShape& cloud = b.add(EffectKind::Smoke, around(angle, reach * (0.28f + 0.52f * spread), lift), 0.52f + 0.78f * spread, t);
        cloud.color = mixed(VENOM.tone, {0.32f, 0.96f, 0.24f}, 0.35f);
        cloud.alpha = 0.76f * fade;
        cloud.seed = stableSeed(k + 23, 0);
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
        case AbilityVfx::BuckShot: return 0.38f;
        case AbilityVfx::Rope: return 0.25f;
        case AbilityVfx::SkyBolt: return SKY_BOLT_SECONDS;
    }
    return 0;
}

/** Of a steered way only the last metres lie straight behind the body. */
float straightEnd(const MotionDef& motion) {
    constexpr float STRAIGHT = 6.0f;
    return motion.turnRate > 0 ? std::min(motion.distance, STRAIGHT) : motion.distance;
}

/** The cut hangs in the air along the whole way the dash took, then thins out with trailing steam eddies. */
void appendDashCut(Brush& b, float metres, float width, float t) {
    constexpr int BLADES = 3;
    const Vec3 side = rightSide(b.at.yaw), back = ahead(b.at.yaw) * -1.0f;
    for (int k = 0; k < BLADES; ++k) {
        const float off = float(k - 1);
        EffectShape& cut = b.add(EffectKind::Streak, side * (0.35f * width * off) + Vec3{0, (CHEST + 0.22f * off) * b.at.scale, 0}, (k == 1 ? 0.3f : 0.13f) * (1.0f - 0.6f * t), 0.1f + 0.8f * t);
        cut.height = std::clamp(metres * (k == 1 ? 1.0f : 0.8f), 0.5f, 24.0f), cut.alpha = k == 1 ? 0.95f : 0.68f;
    }
    for (int k = 0; k < 3; ++k) {
        const float dist = metres * (0.2f + 0.3f * float(k));
        const float sideOff = (k % 2 ? 0.32f : -0.32f) * width;
        steamPuff(b, back * dist + side * sideOff + Vec3{0, (0.55f + 0.45f * t) * b.at.scale, 0}, 0.42f + 0.55f * t, t, 0.72f * (1.0f - t), stableSeed(k, 3));
    }
}

/** One swing of the Himmelsiegel, each leaning another way; the last one is a cross of two far larger cuts. */
void appendFlurryCut(Brush& b, int cut, float reach, bool last, float t) {
    constexpr std::array<float, 6> LEAN{0.3f, -0.75f, 1.05f, -0.25f, 0.7f, -1.1f};
    if (last) {
        b.slash(reach * 1.35f, 3.4f, 0.85f, CHEST, t);
        b.slash(reach * 1.35f, -3.4f, -0.85f, CHEST, t);
        b.add(EffectKind::Shockwave, {}, reach * 1.1f, t).alpha = 0.7f;
        return;
    }
    const float turn = cut % 2 ? -1.0f : 1.0f, own = float(cut * 5 % 7) / 7.0f;
    b.slash(reach * (0.8f + 0.35f * own), 3.0f * turn, LEAN[size_t(cut) % LEAN.size()], CHEST + 0.25f * own, t).alpha = 0.95f;
}

/** A cone of pellets; those that pierce bodies fly as long bright bolts. */
void appendPellets(Brush& b, const SkillDef& def, float yaw, float reach, float t) {
    constexpr int PELLETS = 5;
    const Vec3 front = ahead(yaw), muzzle = front * (MUZZLE_AHEAD * b.at.scale) + Vec3{0, MUZZLE_HEIGHT * b.at.scale, 0};
    const float flown = 1.0f - (1.0f - t) * (1.0f - t), pierces = def.behind >= 1 ? 1.7f : 1.0f;
    for (int k = 0; k < PELLETS; ++k) {
        const float fan = def.halfAngle * (float(k) / float(PELLETS - 1) * 2.0f - 1.0f), wild = std::fmod(float(k) * 0.618f, 1.0f);
        const Vec3 way = ahead(yaw + fan);
        EffectShape& s = b.add(EffectKind::Streak, muzzle + way * (reach * flown * (0.72f + 0.28f * wild)) + Vec3{0, (wild - 0.5f) * 0.9f * flown, 0}, 0.055f * pierces, 0.1f + 0.7f * t);
        s.yaw = yaw + fan, s.height = pierces * (1.1f + 1.6f * (1.0f - t)), s.alpha = 1.0f - t * t;
    }
    b.add(EffectKind::Star, muzzle + front * 0.3f, 1.5f * (1.0f - 0.5f * t), t);
    EffectShape& smoke = b.add(EffectKind::Smoke, muzzle + front * (0.5f + 1.2f * flown), 0.6f + 1.0f * t, t);
    smoke.color = {0.62f, 0.58f, 0.54f}, smoke.alpha = 0.6f;
}

void appendMarkerEffect(const SkillDef& def, int marker, const EffectAnchor& anchor, float age, std::vector<EffectShape>& out) {
    const AbilityMarker& m = def.markers[size_t(marker)];
    const float life = markerEffectLife(m.vfx);
    if (life <= 0 || age < 0 || age >= life) return;
    const float t = age / life;
    const Vec3 front = ahead(anchor.yaw), right = rightSide(anchor.yaw);
    if (m.cue == AbilityCue::Evolve) return AbilityVisualController::appendTrigger(def, m.trigger, m.vfx, anchor, anchor.pos, age, out);
    const float reach = std::max(m.cue == AbilityCue::Reap ? def.reapReach() : def.radius, 1.0f) * visualScale(def);
    const ClassId cls = classOfAbility(def.look);
    if (marker == climaxMarkerIndex(def)) appendThemeMarkerExtension(def, anchor, t, out);
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    const bool hardest = def.look != AbilityId::SkySeal || m.scale > 1;
    if (cls == ClassId::Klinge && dominantTheme(def) == STEAM_PATH && def.knockback > 0 && (m.cue == AbilityCue::Strike || m.cue == AbilityCue::Burst))
        steamPuff(b, front * (0.5f * reach) + Vec3{0, 0.6f + 0.6f * t, 0}, 0.6f + 0.8f * t, t, 0.7f * (1.0f - t), stableSeed(marker, 19));
    if (cls == ClassId::Ronin && def.knockback > 0 && m.cue == AbilityCue::Strike && hardest) steamWreath(b, def.halfAngle >= FULL_CIRCLE_CONE ? reach : std::min(reach, STEAM_REACH), t, 4);
    if (def.look == AbilityId::CloudPath && m.vfx == AbilityVfx::SlashRight) appendDashCut(b, straightEnd(def.motion), def.pathWidth, t);
    if (def.look == AbilityId::SkySeal && m.cue == AbilityCue::Strike) return appendFlurryCut(b, marker, reach, m.scale > 1, t);
    switch (m.vfx) {
        case AbilityVfx::None: break;
        case AbilityVfx::Rope: b.add(EffectKind::Star, front * 0.6f + Vec3{0, 1.4f * anchor.scale, 0}, 0.4f, t).alpha = 0.7f; break;
        case AbilityVfx::SkyBolt: break;
        case AbilityVfx::BuckShot: appendPellets(b, def, anchor.yaw, reach, t); break;
        case AbilityVfx::Dust:
            b.add(EffectKind::Shockwave, {}, 0.72f, t).alpha = 0.52f;
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Smoke, right * (0.24f * float(2 * k - 1)) - front * (0.25f + 0.45f * t) + Vec3{0, 0.18f, 0}, 0.28f + 0.24f * t, t);
                s.color = {0.5f, 0.45f, 0.4f}, s.alpha = 0.55f, s.seed = float(k) * 0.4f;
            }
            break;
        case AbilityVfx::MuzzleGear: {
            const Vec3 muzzle = front * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
            if (def.look == AbilityId::AirStrike) {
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
            if (cls == ClassId::Ronin && def.halfAngle >= FULL_CIRCLE_CONE) {
                for (int k = 0; k < 2; ++k) {
                    EffectShape& half = b.slash(reach, 3.4f, 0.03f, CHEST, t);
                    half.yaw += PI * float(k), half.alpha = 1.0f;
                }
                b.add(EffectKind::Shockwave, {}, reach, t).alpha = 0.9f;
                break;
            }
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
            b.add(EffectKind::Shockwave, {}, reach * 1.05f, t).alpha = 0.82f;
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
                const Vec3 cloudTone = def.build.invested() > 0 ? mixed(b.palette.tone, {0.82f, 0.92f, 0.96f}, dominantTheme(def) == STEAM_PATH ? 0.65f : 0.15f) : Vec3{0.26f, 0.08f, 0.46f};
                b.smoke(0.65f, t, cloudTone, 3, 0.5f);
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
        case AbilityVfx::Smoke: {
            if (cls == ClassId::Klinge && def.build.invested() > 0) {
                if (dominantTheme(def) == STEAM_PATH) {
                    for (int k = 0; k < 4; ++k) {
                        const float ang = TURN * float(k) / 4.0f + anchor.yaw;
                        steamPuff(b, around(ang, 0.25f + 0.55f * t, (0.35f + 0.5f * t + 0.16f * float(k % 2)) * anchor.scale), 0.48f + 0.4f * t, t, 0.72f * (1.0f - t), stableSeed(k + 31, 0));
                    }
                    break;
                }
                b.smoke(0.75f, t, b.palette.tone, 4, 0.62f);
                break;
            }
            b.smoke(0.75f, t, vanishingSmoke(cls), 4, 0.62f);
            break;
        }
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
                for (int k = 0; k < 3; ++k) {
                    const float lat = float(k - 1) * 0.24f;
                    EffectShape& jet = b.add(EffectKind::Streak, right * lat - front * (0.15f + 0.2f * float(k % 2)) + Vec3{0, (CHEST - 0.12f + 0.14f * float(k % 2)) * anchor.scale, 0}, k == 1 ? 0.08f : 0.048f, t);
                    jet.height = 2.4f - 0.35f * float(k % 2), jet.alpha = k == 1 ? 0.86f : 0.62f;
                }
                for (int k = 0; k < 3; ++k) {
                    const float lat = float(k - 1) * 0.32f;
                    steamPuff(b, right * lat - front * (0.4f + (0.7f + 0.35f * float(k % 2)) * t) + Vec3{0, (0.7f + 0.45f * t) * anchor.scale, 0}, 0.38f + 0.48f * t, t, 0.78f * (1.0f - t), stableSeed(k, 5));
                }
                b.add(EffectKind::Shockwave, {}, 1.65f, t).alpha = 0.55f;
                break;
            }
            // Bollwerk heavy steam-pack launch: twin thruster jets + billowing boiler exhaust clouds
            for (int k = 0; k < 2; ++k) {
                const float lat = k == 0 ? -0.28f : 0.28f;
                EffectShape& jet = b.add(EffectKind::Streak, right * lat - front * 0.22f + Vec3{0, (1.18f + 0.1f * float(k)) * anchor.scale, 0}, 0.085f, t);
                jet.height = 2.2f, jet.alpha = 0.84f;
            }
            for (int k = 0; k < 3; ++k) {
                const float lateral = float(k - 1) * 0.36f, back = 0.35f + (0.55f + 0.25f * float(k % 2)) * (0.35f + t);
                EffectShape& s = b.add(EffectKind::Smoke, right * lateral - front * back + Vec3{0, (0.72f + 0.45f * t) * anchor.scale, 0}, 0.46f + 0.52f * t, t);
                s.color = mixed(b.palette.tone, {0.9f, 0.88f, 0.82f}, 0.68f);
                s.alpha = 0.74f * (1.0f - t);
                s.seed = stableSeed(k + 47, 0);
            }
            b.add(EffectKind::Shockwave, {}, 1.75f, t).alpha = 0.62f;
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
        case AbilityId::Shadowstep:
        case AbilityId::EclipseDance: {
            constexpr int GHOSTS = 3;
            if (motion.distance <= 0) break;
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
            EffectShape& seal = b.add(b.seal, {}, 1.7f, STEADY_RUNE_AGE);
            seal.alpha = 0.6f * shown, seal.yaw = time * 0.35f;
            break;
        }
        case AbilityId::PhantomGuard:
            if (time < def.recovery) {
                const float shown = std::clamp(std::min(time / 0.12f, (def.recovery - time) / 0.2f), 0.0f, 1.0f);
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
        case AbilityId::AirStrike:
            if (const float up = (time - def.impact) / 0.45f; up > 0 && up < 1) {
                const Vec3 flare{0, 2.2f + 16.0f * up, 0};
                b.add(EffectKind::Orb, front * 0.6f + flare, 0.3f, 0.2f);
                b.add(EffectKind::Star, front * 0.6f + flare, 0.8f, 0.25f).alpha = 1.0f - up;
                EffectShape& trail = b.add(EffectKind::Pillar, front * 0.6f + Vec3{0, 1.8f, 0}, 0.07f, 0.2f + 0.6f * up);
                trail.height = 16.0f * up, trail.alpha = 0.7f * (1.0f - up);
            }
            break;
        default: break;
    }
}

namespace {

/** A black sun stands behind the shoulders, ink creeps round the feet and a few sparks climb past the figure. */
void burnLikeAnEclipse(Brush& b, const EffectAnchor& chest, float time) {
    constexpr float SUN_ABOVE = 0.30f, SUN_BEHIND = 0.155f, SUN_REACH = 0.80f, HEARTBEAT = 3.4f;
    constexpr float INK_SECONDS = 4.5f, EMBER_SECONDS = 3.6f, EMBER_CLIMB = 1.9f;
    constexpr int INK_CLOUDS = 7, EMBERS = 14;
    constexpr Vec3 INK{0.012f, 0.007f, 0.012f}, EMBER{1.0f, 0.20f, 0.05f};
    const float scale = b.at.scale, beat = 0.88f + 0.12f * std::sin(TURN * time / HEARTBEAT);
    EffectShape& sun = b.add(EffectKind::Eclipse, {}, SUN_REACH * chest.scale, STEADY_RUNE_AGE);
    const Vec3 back = normalize(chest.up * dot(ahead(chest.yaw), chest.up) - ahead(chest.yaw));
    sun.pos = chest.pos + (chest.up * SUN_ABOVE + back * SUN_BEHIND) * chest.scale;
    sun.alpha = beat, sun.yaw = chest.yaw, sun.up = chest.up;
    const auto outward = [](float angle) { return Vec3{std::sin(angle), 0, std::cos(angle)}; };
    for (int k = 0; k < INK_CLOUDS; ++k) {
        const float life = time / INK_SECONDS + float(k) / float(INK_CLOUDS), age = std::fmod(life, 1.0f);
        const float angle = 2.4f * float(k) + 1.7f * std::floor(life) + 0.5f * age;
        EffectShape& ink = b.add(EffectKind::Smoke, outward(angle) * ((0.22f + 0.42f * age) * scale) + Vec3{0, (0.06f + 0.16f * age) * scale, 0}, (0.24f + 0.24f * age) * scale, 0.2f + 0.5f * age);
        ink.color = INK, ink.alpha = 0.62f * std::sin(PI * age), ink.seed = stableSeed(k, int(std::floor(life)) % 7);
    }
    for (int k = 0; k < EMBERS; ++k) {
        const float life = time / EMBER_SECONDS + float(k) / float(EMBERS), age = std::fmod(life, 1.0f), turn = std::floor(life);
        const float angle = 2.4f * float(k) + 1.9f * turn + 1.1f * age, wide = 0.42f + 0.16f * std::sin(3.7f * float(k) + 2.3f * turn);
        EffectShape& ember = b.add(EffectKind::Orb, outward(angle) * (wide * scale) + Vec3{0, (0.1f + EMBER_CLIMB * age) * scale, 0}, (0.022f - 0.010f * age) * scale, STEADY_RUNE_AGE);
        ember.color = ember.accent = EMBER, ember.alpha = std::sin(PI * age) * (0.7f + 0.3f * std::sin(time * 9.0f + 2.0f * float(k)));
    }
}

}  // namespace

float eclipseSeamLight(float time) {
    constexpr float SECONDS = 3.4f, SECOND_BEAT = 0.16f, SHARPNESS = 60.0f, REST = 0.55f, SWELL = 1.15f;
    const float t = std::fmod(time / SECONDS, 1.0f);
    const auto beat = [&](float at) { return std::exp(-SHARPNESS * (t - at) * (t - at)); };
    return REST + SWELL * std::max(beat(0.3f), 0.7f * beat(0.3f + SECOND_BEAT));
}

void appendFullLook(int collection, float time, const EffectAnchor& anchor, const EffectAnchor& chest, std::vector<EffectShape>& out) {
    constexpr float BREATH = 2.6f, REACH = 1.0f, STRENGTH = 0.42f;
    const float beat = std::fmod(time / BREATH, 1.0f);
    Brush b{paletteOf(legendaryCatalog().collections[size_t(collection)].colour), anchor, out};
    if (legendaryCatalog().collections[size_t(collection)].everywhere) return burnLikeAnEclipse(b, chest, time);
    const size_t first = out.size();
    sign(b, collection, REACH, beat);
    for (size_t k = first; k < out.size(); ++k) out[k].alpha *= STRENGTH * std::sin(PI * beat);
}

EffectPalette AbilityVisualController::palette(const SkillDef& def) {
    const ClassId cls = classOfAbility(def.look);
    const float TINT = cls == ClassId::Bollwerk || cls == ClassId::Klinge ? 0.85f : 0.42f;
    constexpr float REMEDY_TINT = 0.95f;
    EffectPalette p = effectPalette(def.look);
    if (def.build.invested() == 0) return p;
    const bool remedy = cls == ClassId::Feldscher;
    const float tint = remedy ? REMEDY_TINT : TINT * std::sqrt(def.evolution.strength);
    p.tone = mixed(p.tone, def.evolution.blend * 0.85f, tint);
    p.accent = mixed(p.accent, mixed(def.evolution.blend, {1, 1, 1}, 0.25f), tint * 0.6f);
    p.ember = mixed(p.ember, def.evolution.blend, tint * 0.8f);
    return p;
}

EffectPalette AbilityVisualController::palette(const SkillDef& def, int direction) {
    EffectPalette base = palette(def);
    if (direction < 0 || def.build.invested() == 0) return base;
    if (direction >= FIRST_DIRECTIONS) {
        const Vec3 pure = def.evolution.colour[size_t(direction)];
        return {pure * 0.82f, mixed(pure, {1, 1, 1}, 0.45f), pure};
    }
    if (classOfAbility(def.look) == ClassId::Feldscher) return remedyPalette(direction % EVOLUTION_DIRECTIONS);
    const Vec3 colour = def.evolution.colour[size_t(direction % EVOLUTION_DIRECTIONS)];
    const ClassId cls = classOfAbility(def.look);
    if (cls == ClassId::Bollwerk || cls == ClassId::Klinge) return {colour * 0.82f, mixed(colour, {1, 1, 1}, 0.45f), colour};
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
        case TriggerEffect::Tether:
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.7f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Deploy:
            b.add(EffectKind::Shockwave, {}, 0.9f, progress).alpha = 0.6f;
            return;
        case TriggerEffect::Swarm:
            b.add(EffectKind::GearRing, {0, CHEST * anchor.scale, 0}, 0.4f + 0.9f * progress, progress).alpha = 0.7f * (1.0f - progress);
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.9f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Chain: {
            if (cls == ClassId::Schuetze) {
                if (length(anchor.pos - from) > 0.4f) appendBolt(out, from, anchor.pos, 0.42f, 0.3f, 1.0f - progress, b.at.pos.x);
                b.add(EffectKind::Star, {}, 0.75f, progress).alpha = 0.85f;
            } else if (cls == ClassId::Klinge) {
                b.palette = LIGHTNING;
                const Vec3 chest{0, CHEST * anchor.scale, 0};
                lightning(b, from - anchor.pos + chest, chest, progress, trigger);
                b.add(EffectKind::Star, chest, 0.8f, progress).alpha = 0.9f;
                return;
            }
            const Vec3 way = anchor.pos - from;
            const float metres = std::sqrt(way.x * way.x + way.z * way.z);
            if (cls == ClassId::Feldscher) {
                b.stream(Element::Tech, from - anchor.pos + Vec3{0, 0.1f, 0}, {}, 0.45f, progress);
                b.burst(Element::Tech, {}, 0.9f, progress);
                return;
            }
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
            if (blowsSteam(cls, dominantTheme(def)) && def.knockback > 0) steamWreath(b, def.radius, progress, 4, true);
            if (def.halfAngle >= FULL_CIRCLE_CONE) {
                b.add(EffectKind::Shockwave, {}, def.radius * 1.05f, progress).alpha = 0.95f;
                b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.3f, progress).alpha = 0.8f;
                return;
            }
            b.slash(std::max(def.radius, 1.4f), 2.4f, 0.22f, CHEST, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Advance:
            for (int k = 0; k < 2; ++k) {
                EffectShape& s = b.add(EffectKind::Streak, {0, (0.55f + 0.45f * float(k)) * anchor.scale, 0}, 0.055f, 0.1f + 0.8f * progress);
                s.height = std::min(t.amount, 3.0f), s.alpha = 0.65f;
            }
            return;
        case TriggerEffect::Mark:
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.6f, progress).alpha = 0.7f;
            for (int k = 0; k < 2; ++k) steamPuff(b, around(PI * float(k) + 0.6f, 0.35f + 0.4f * progress, (0.8f + 0.5f * progress) * anchor.scale), 0.35f + 0.3f * progress, progress, 0.8f * (1.0f - progress), stableSeed(k, 7));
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
            if (const ZoneKind kind = def.zones[size_t(t.zone)].kind; kind == ZoneKind::Wingman || kind == ZoneKind::Hauler || kind == ZoneKind::Cage || kind == ZoneKind::Spotter || kind == ZoneKind::Layer || kind == ZoneKind::Lens || kind == ZoneKind::Screen || kind == ZoneKind::Golem || kind == ZoneKind::Airstrike || kind == ZoneKind::Storm) {
                b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.45f, progress).alpha = 0.6f;
                return;
            }
            if (def.zones[size_t(t.zone)].kind == ZoneKind::Rift) {
                b.palette = LAVA;
                for (const float share : {1.0f, 0.78f}) b.slash(5.5f * share, 3.0f, 1.4f, CHEST + 0.5f, progress).alpha = 1.0f;
                b.slash(4.0f, 2.6f, 1.75f, CHEST + 0.3f, progress).alpha = 0.8f;
                EffectShape& sheet = b.add(EffectKind::Flare, ahead(anchor.yaw) * 1.6f, 0.9f, progress);
                sheet.height = 4.5f * (1.0f - 0.5f * progress);
                return;
            }
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.55f;
            return;
        case TriggerEffect::Ignite:
            b.palette = LAVA;
            flameRing(b, 4, 0.35f * anchor.scale, 1.7f * anchor.scale, progress, 0.95f, progress);
            return;
        case TriggerEffect::Consume:
            b.palette = LAVA;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.1f, progress).alpha = 0.95f;
            b.slash(1.6f, 2.8f, 0.6f, CHEST, progress).alpha = 0.95f;
            flameRing(b, 5, 0.9f * (1.0f - progress), 2.2f * (1.0f - 0.5f * progress), progress, 1.0f, progress * 3.0f);
            return;
        case TriggerEffect::Frost:
            b.palette = FROST;
            b.add(EffectKind::Shockwave, {}, t.radius > 0 ? t.radius : 0.8f, progress).alpha = 0.5f;
            return;
        case TriggerEffect::Freeze:
            b.palette = FROST;
            if (t.radius <= 0) {
                b.add(EffectKind::Shockwave, {}, 1.4f, progress).alpha = 0.8f;
                return;
            }
            b.add(EffectKind::IceSheet, {}, t.radius * std::min(1.0f, 3.0f * progress), progress).alpha = std::min(1.0f, 2.2f * (1.0f - progress));
            b.add(EffectKind::Shockwave, {}, t.radius, progress).alpha = 1.0f;
            return;
        case TriggerEffect::Notch:
            b.palette = BLOOD;
            for (const float lean : {0.7f, -0.7f}) b.slash(std::max(t.radius, 1.2f), 2.6f, lean, CHEST, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Venom:
            b.palette = VENOM;
            b.add(EffectKind::Shockwave, {}, t.radius > 0 ? t.radius : 0.9f, progress).alpha = t.radius > 0 ? 0.75f : 0.4f;
            b.smoke(t.radius > 0 ? 0.35f * t.radius : 0.35f, progress, VENOM.tone, t.radius > 0 ? 5 : 2, 0.55f);
            return;
        case TriggerEffect::Erupt: return venomBurst(b, t.radius > 0 ? t.radius : 1.6f, progress);
        case TriggerEffect::Pressure:
            for (int k = 0; k < 2; ++k) steamPuff(b, around(PI * float(k) + 0.4f, 0.3f + 0.35f * progress, (1.1f + 0.7f * progress) * anchor.scale), 0.3f + 0.3f * progress, progress, 0.7f * (1.0f - progress), stableSeed(k, 13));
            return;
        case TriggerEffect::Vent:
            steamWreath(b, reach, progress, 4, true);
            b.add(EffectKind::Shockwave, {}, reach * 1.1f, progress).alpha = 1.0f;
            b.add(EffectKind::GroundCrack, {}, reach * 0.85f, progress).alpha = 1.0f - progress;
            b.add(EffectKind::Star, {0, 1.0f, 0}, 1.6f, progress).alpha = 0.9f;
            return;
        case TriggerEffect::Spend:
            if (t.resource == Resource::Pressure) steamWreath(b, std::max(reach, 1.6f), progress, 3, true);
            else b.burst(t.resource == Resource::Gusts ? Element::Wind : Element::Nature, {0, CHEST * anchor.scale, 0}, 2.0f, progress).alpha = 0.9f;
            b.add(EffectKind::Shockwave, {}, std::max(reach, 1.6f), progress).alpha = 0.8f;
            return;
        case TriggerEffect::Gust:
            b.burst(Element::Wind, {0, CHEST * anchor.scale, 0}, 0.9f, progress).alpha = 0.75f;
            return;
        case TriggerEffect::Sever:
            for (const float lean : {0.9f, -0.9f}) b.slash(std::max(t.radius, 1.3f), 2.8f, lean, CHEST, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Petal:
        case TriggerEffect::Scatter:
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, t.effect == TriggerEffect::Scatter ? 1.8f : 0.7f, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Prey:
            b.burst(Element::Wind, {0, CHEST * anchor.scale, 0}, 0.8f, progress).alpha = 0.7f;
            return;
        case TriggerEffect::Toxin:
            b.burst(Element::Nature, {0, 0.6f * anchor.scale, 0}, t.radius > 0 ? reach * 0.7f : 0.9f, progress).alpha = 0.75f;
            return;
        case TriggerEffect::Shake:
            b.add(EffectKind::Shockwave, {}, t.amount > 0 ? std::min(t.amount, 6.0f) : 1.2f, progress).alpha = 0.7f * (1.0f - progress);
            b.burst(Element::Quake, {0, 0.3f * anchor.scale, 0}, 0.9f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Polarize:
            b.burst(Element::Storm, {0, CHEST * anchor.scale, 0}, 0.9f * anchor.scale, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Current: {
            const ElementColours water = elementColours(Element::Water);
            b.palette = {water.tone, water.light, water.tone};
            b.add(EffectKind::Shockwave, {}, t.radius, 1.0f - progress).alpha = 0.7f * (1.0f - progress);
            b.burst(Element::Water, {0, CHEST * anchor.scale, 0}, 1.4f, progress).alpha = 0.8f;
            return;
        }
        case TriggerEffect::Thorns:
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, 0.55f * anchor.scale, progress).alpha = 0.6f;
            return;
        case TriggerEffect::Bristle: {
            constexpr int SPIKES = 10;
            const ElementColours nature = elementColours(Element::Nature);
            b.palette = {nature.tone, nature.light, nature.tone};
            const float reached = std::min(1.0f, 2.5f * progress);
            for (int k = 0; k < SPIKES; ++k) {
                const Vec3 way = around(TURN * float(k) / SPIKES, 1.0f, 0);
                b.stream(Element::Nature, way * (t.radius * 0.6f * reached) + Vec3{0, CHEST, 0}, way * (t.radius * reached) + Vec3{0, CHEST, 0}, 0.2f, progress, 0.95f);
            }
            b.add(EffectKind::Shockwave, {}, t.radius, progress).alpha = 0.9f;
            return;
        }
        case TriggerEffect::Tide:
            b.burst(Element::Water, {0, 0.35f * anchor.scale, 0}, std::max(t.radius * 0.45f, 1.2f), progress).alpha = 0.8f;
            b.add(EffectKind::Shockwave, {0, 0.1f, 0}, std::max(t.radius, 2.0f), progress).alpha = 0.6f * (1.0f - progress);
            return;
        case TriggerEffect::Spore:
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, 0.8f, progress).alpha = 0.7f;
            return;
        case TriggerEffect::Flash:
            b.palette = LIGHTNING;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.0f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::ShareArmor:
            b.add(EffectKind::Shockwave, {}, 6.0f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Relieve:
            b.palette = cls == ClassId::Feldscher ? RADIANCE : FROST;
            b.add(EffectKind::Shockwave, {}, t.radius, progress).alpha = 0.3f;
            return;
        case TriggerEffect::Decoy:
            b.palette = FROST;
            b.add(EffectKind::Shockwave, {}, 2.0f, progress).alpha = 0.9f;
            return;
        case TriggerEffect::Drain:
        case TriggerEffect::Harvest: {
            b.palette = SANGUINE;
            const float wide = t.radius > 0 ? t.radius : 1.2f;
            b.add(EffectKind::Shockwave, {}, wide, 1.0f - progress).alpha = 0.9f;
            b.burst(Element::Blood, {0, 0.9f, 0}, std::min(wide * 0.7f, 3.0f), progress);
            if (t.effect == TriggerEffect::Harvest) b.add(EffectKind::BloodPool, {}, wide * 0.8f * std::min(1.0f, 4.0f * progress), progress).alpha = 0.8f * (1.0f - progress);
            return;
        }
        case TriggerEffect::Pact:
        case TriggerEffect::BloodBond: {
            constexpr int VEINS = 5;
            b.palette = SANGUINE;
            for (int k = 0; k < VEINS; ++k) {
                const float turn = TURN * float(k) / VEINS + anchor.yaw;
                b.stream(Element::Blood, {0, CHEST * anchor.scale, 0}, around(turn, std::min(reach, 4.0f) * std::min(1.0f, 0.3f + 2.0f * progress), 0.6f), 0.2f, progress, 0.9f);
            }
            return;
        }
        case TriggerEffect::Grace:
            b.palette = RADIANCE;
            b.add(EffectKind::HolyGround, {}, t.radius > 0 ? reach : 1.6f, progress).alpha = 1.0f - progress;
            b.lightShaft(0.8f * anchor.scale, 7.0f, progress);
            b.burst(Element::Radiant, {0, 1.6f * anchor.scale, 0}, 1.8f, progress);
            return;
        case TriggerEffect::Dazzle:
            b.palette = RADIANCE;
            b.burst(Element::Radiant, {0, 1.4f * anchor.scale, 0}, t.radius > 0 ? std::min(reach, 3.0f) : 1.3f, progress);
            return;
        case TriggerEffect::Overclock:
        case TriggerEffect::Nanites:
            b.palette = VOLT;
            b.burst(Element::Tech, {0, CHEST * anchor.scale, 0}, 1.3f, progress);
            if (t.radius > 0 && t.effect == TriggerEffect::Overclock) b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.6f;
            return;
        case TriggerEffect::Melt:
            if (const Element look = abilityElement(def, t.source); look != Element::Fire) {
                b.palette = elementPalette(look);
                b.burst(look, {0, CHEST * anchor.scale, 0}, 0.7f * anchor.scale, progress).alpha = 0.7f;
                return;
            }
            b.palette = LAVA;
            flameRing(b, 3, 0.3f * anchor.scale, 1.2f * anchor.scale, progress, 0.8f, progress);
            return;
        case TriggerEffect::Weaken:
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.85f;
            b.add(EffectKind::Shockwave, {}, reach, 1.0f - progress).alpha = 0.4f;
            return;
        case TriggerEffect::Bond: {
            constexpr int LINKS = 2;
            for (int k = 0; k < LINKS; ++k) {
                EffectShape& chain = b.add(EffectKind::Spiral, {0, 0.1f + 0.5f * float(k), 0}, (0.7f + 0.15f * float(k)) * anchor.scale, progress);
                chain.height = 0.9f, chain.span = k ? -1.4f : 1.4f, chain.alpha = 0.7f;
            }
            return;
        }
        case TriggerEffect::Undying:
            b.add(EffectKind::Dome, {}, reach, progress).height = 3.2f;
            out.back().alpha = 0.7f;
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.9f;
            return;
        case TriggerEffect::Overheat:
            b.palette = LAVA;
            b.add(EffectKind::Shockwave, {}, t.radius > 0 ? t.radius : 1.5f, 1.0f - progress).alpha = 0.8f;
            return;
        case TriggerEffect::Burst:
            if (vfx == AbilityVfx::SkyBolt) return appendSkyBolt(out, anchor.pos, 3.2f, age);
            if (t.on == TriggerEvent::Overheated || t.on == TriggerEvent::Riddled || t.on == TriggerEvent::Crashed || t.on == TriggerEvent::BlastJump) {
                b.palette = LAVA;
                const float spread = 1.0f - (1.0f - progress) * (1.0f - progress);
                EffectShape& ball = b.add(EffectKind::Dome, {}, reach * (0.35f + 0.65f * spread), progress);
                ball.height = reach * 0.8f * (0.4f + 0.6f * spread);
                for (const float share : {0.9f, 0.4f}) {
                    EffectShape& fire = b.add(EffectKind::Flare, {}, reach * share * (0.3f + 0.7f * spread), 0.1f + 0.9f * progress);
                    fire.height = (3.6f - 2.0f * share) * (1.0f - 0.5f * progress);
                }
                b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 1.0f;
                b.add(EffectKind::Orb, {0, 1.1f, 0}, 0.8f + 1.4f * spread, progress).alpha = 1.0f - progress;
                b.add(EffectKind::Star, {0, 1.1f, 0}, 2.2f, progress).alpha = 0.95f;
                return;
            }
            b.add(EffectKind::Shockwave, {}, reach, progress).alpha = 0.68f;
            if (cls == ClassId::Klinge && (t.source == VENOM_PATH || t.on == TriggerEvent::PoisonDeath || t.on == TriggerEvent::Ruptured)) return venomBurst(b, reach, progress);
            if (abilityElement(def, t.source) == Element::Quake) {
                b.add(EffectKind::GroundCrack, {}, reach, progress).alpha = 0.95f;
                b.smoke(0.8f, progress, DUST_CLOUD, 4, 0.5f);
            }
            if (blowsSteam(cls, t.source) && t.knockback > 0) steamWreath(b, reach, progress, 4, true);
            if (t.burn > 0) {
                EffectShape& blast = b.add(EffectKind::Flare, {}, reach * (0.3f + 0.6f * progress), progress);
                blast.height = 1.5f * (1.0f - 0.5f * progress), blast.alpha = 0.95f;
            }
            if (vfx == AbilityVfx::GroundCrack && cls == ClassId::Bollwerk) b.add(EffectKind::GroundCrack, {}, reach * 0.78f, progress).alpha = 0.72f;
            else b.add(EffectKind::Star, {0, 0.55f, 0}, std::min(0.65f + 0.12f * reach, 1.15f), progress).alpha = 0.68f;
            return;
        case TriggerEffect::Shade:
            b.burst(Element::Shadow, {0, CHEST * anchor.scale, 0}, 1.1f, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Thread:
            b.burst(Element::Frost, {0, 0.6f, 0}, 0.6f, progress).alpha = 0.8f;
            return;
        case TriggerEffect::Tighten:
            for (const float lean : {1.3f, -1.3f}) b.slash(2.2f, 2.8f, lean, CHEST, progress).alpha = 0.85f;
            return;
        case TriggerEffect::Kindle:
            b.burst(Element::Fire, {0, CHEST * anchor.scale, 0}, 0.9f, progress).alpha = 0.85f;
            return;
    }
}

void appendGreatBlast(std::vector<EffectShape>& out, Vec3 at, float reach, float age) {
    constexpr float FIRE_SECONDS = 0.6f, WAVE_SECONDS = 0.75f;
    constexpr int SKIRT = 9, CROWN = 7;
    if (age < 0 || age >= GREAT_BLAST_SECONDS) return;
    EffectAnchor anchor;
    anchor.pos = at;
    Brush b{LAVA, anchor, out, {EffectKind::Shockwave}};
    const float whole = age / GREAT_BLAST_SECONDS, fire = age / FIRE_SECONDS, wave = age / WAVE_SECONDS;
    const auto opened = [](float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); };
    if (fire < 1) {
        const float spread = opened(fire);
        EffectShape& dome = b.add(EffectKind::Dome, {}, reach * (0.25f + 0.65f * spread), fire);
        dome.height = reach * 0.85f * (0.3f + 0.7f * spread);
        for (const float share : {0.95f, 0.6f, 0.3f}) {
            EffectShape& flames = b.add(EffectKind::Flare, {}, reach * share * (0.3f + 0.7f * spread), 0.1f + 0.85f * fire);
            flames.height = reach * (1.15f - 0.6f * share) * (1.0f - 0.4f * fire);
        }
        b.add(EffectKind::Orb, {0, reach * (0.2f + 0.25f * spread), 0}, reach * (0.18f + 0.2f * spread), fire).alpha = 1.0f - fire;
        b.add(EffectKind::Star, {0, reach * 0.3f, 0}, reach * 0.7f, fire).alpha = 1.0f - fire;
    }
    if (wave < 1)
        for (const float share : {1.0f, 0.7f}) b.add(EffectKind::Shockwave, {0, 0.1f, 0}, reach * share, wave).alpha = 1.0f;
    const float rises = opened(whole), thin = std::min(1.0f, 8.0f * whole) * (1.0f - whole);
    for (int k = 0; k < SKIRT + CROWN; ++k) {
        const bool crown = k >= SKIRT;
        const float turn = 2.4f * float(k), out_ = crown ? reach * (0.12f + 0.2f * rises) : reach * (0.35f + 0.5f * rises), high = crown ? reach * (0.25f + 0.85f * rises) : reach * 0.12f;
        EffectShape& puff = b.add(EffectKind::Smoke, {std::sin(turn) * out_, high, std::cos(turn) * out_}, reach * (crown ? 0.2f + 0.16f * rises : 0.14f + 0.12f * rises), 0.15f + 0.8f * whole);
        const float glow = crown ? std::max(0.0f, 1.0f - 2.2f * whole) : 0.0f;
        puff.color = {0.2f + 0.8f * glow, 0.18f + 0.3f * glow, 0.17f}, puff.alpha = 0.85f * thin, puff.seed = 0.37f * float(k);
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
        case ZoneKind::Mine: {
            const bool armed = zone.time >= def.fuse;
            const float blink = zone.primed > 0 ? 1.6f : armed ? 0.5f + 0.5f * std::sin(zone.time * 5.0f) : 0.25f;
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.24f, 0.1f};
            steady(EffectKind::Orb, 0.07f + 0.05f * blink, 0.9f).pos.y += 0.42f;
            if (!armed) b.add(EffectKind::Star, {0, 0.42f, 0}, 0.5f, zone.time / def.fuse).alpha = 0.7f;
            if (def.stun > 0 && armed) appendCrackle(out, anchor.pos, 0.42f, zone.time + float(zone.serial), 0.55f);
            break;
        }
        case ZoneKind::Dud: {
            const float blink = zone.primed > 0 ? 1.6f : 0.5f + 0.5f * std::sin(zone.time * 7.0f + float(zone.serial));
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.3f, 0.08f};
            steady(EffectKind::Orb, 0.09f + 0.06f * blink, 0.9f).pos.y += 0.95f;
            for (int k = 0; k < 2; ++k) {
                const float own = std::fmod(zone.time * 0.7f + 0.5f * float(k), 1.0f);
                EffectShape& puff = b.add(EffectKind::Smoke, {0.1f * std::sin(zone.time + float(k)), 0.9f + 1.1f * own, 0}, 0.16f + 0.3f * own, own);
                puff.color = {0.22f, 0.2f, 0.19f}, puff.alpha = 0.6f * shown, puff.seed = 0.3f * float(k);
            }
            break;
        }
        case ZoneKind::Airstrike: {
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.24f, 0.1f};
            const float left = std::clamp(1.0f - (zone.time - def.fuse) / 0.6f, 0.0f, 1.0f);
            EffectShape& signal = steady(EffectKind::Pillar, 0.16f, 0.8f * std::max(left, 0.25f));
            signal.height = 9.0f;
            for (int k = 0; k < 4; ++k) {
                const float own = std::fmod(zone.time * 0.9f + 0.25f * float(k), 1.0f);
                EffectShape& puff = b.add(EffectKind::Smoke, {0.15f * std::sin(zone.time * 2.0f + float(k)), 0.3f + 3.2f * own, 0}, 0.3f + 0.7f * own, own);
                puff.color = {0.85f, 0.2f, 0.12f}, puff.alpha = 0.7f * shown, puff.seed = 0.3f * float(k);
            }
            break;
        }
        case ZoneKind::Layer: {
            const float lays = std::clamp(zone.sinceTick / std::max(def.tick, 0.1f), 0.0f, 1.0f);
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.55f, 0.15f};
            steady(EffectKind::Orb, 0.06f + 0.08f * lays, 0.9f).pos.y += 0.95f;
            if (lays < 0.15f && zone.time > def.tick) b.add(EffectKind::Shockwave, {}, 0.9f, lays / 0.15f).alpha = 0.6f;
            break;
        }
        case ZoneKind::Spotter: {
            constexpr float EYE = 6.3f;
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.3f, 0.1f};
            steady(EffectKind::Star, 0.5f + 0.15f * std::sin(zone.time * 8.0f), 0.8f).pos.y += EYE;
            steady(EffectKind::Orb, 0.12f, 0.9f).pos.y += EYE;
            break;
        }
        case ZoneKind::Wingman: steady(EffectKind::Star, 0.32f, 0.5f).pos.y += NODE_HEIGHT; break;
        case ZoneKind::Lens:
            steady(EffectKind::Orb, 0.34f, 0.7f).pos.y += NODE_HEIGHT;
            b.add(EffectKind::Star, {0, NODE_HEIGHT, 0}, 0.8f, 0.3f).alpha = 0.7f * shown;
            break;
        case ZoneKind::Charged: {
            constexpr float CLOSES = 0.85f;
            appendChargedField(out, anchor.pos, chargedReach(zone), zone.time + std::max(zone.collapse, 0.0f), shown, skill.fenceStun > 0, std::clamp(zone.collapse / CLOSES, 0.0f, 1.0f));
            return;
        }
        case ZoneKind::Hauler: {
            constexpr float EYE = 2.35f;
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.62f, 0.2f};
            steady(EffectKind::Star, 0.42f + 0.1f * std::sin(zone.time * 9.0f), 0.8f).pos.y += EYE;
            if (skill.fenceStun > 0) appendCrackle(out, anchor.pos + Vec3{0, EYE - 1.0f, 0}, 0.6f, zone.time, 0.9f * shown);
            if (zone.primed > 0) b.add(EffectKind::Shockwave, {}, 1.8f, std::clamp(1.0f - zone.primed / 0.4f, 0.0f, 1.0f)).alpha = 0.6f;
            break;
        }
        case ZoneKind::Cage: appendCage(out, anchor.pos, def.radius, zone.time, shown, skill.fenceStun > 0); return;
        case ZoneKind::Winch: {
            const Vec3 coil = anchor.pos + ahead(anchor.yaw) * -0.2f;
            steady(EffectKind::Orb, 0.09f + 0.02f * std::sin(zone.time * 6.0f), 0.8f).pos = coil + Vec3{0, 0.24f, 0};
            if (skill.surgeTime > 0) appendCrackle(out, anchor.pos, 0.6f, zone.time, 0.9f * shown);
            return;
        }
        case ZoneKind::Storm: appendStormClouds(out, anchor.pos, def.radius, zone.time, std::min(1.0f, 2.0f * zone.time) * shown); break;
        case ZoneKind::Screen: {
            EffectShape& dome = steady(EffectKind::Dome, def.radius, 0.16f);
            dome.height = 2.3f;
            break;
        }
        case ZoneKind::Golem: {
            constexpr float GOLEM_SCALE = 2.5f;
            if (zone.time >= def.fuse) {
                appendElementAura(out, Element::Storm, {anchor.pos, GOLEM_SCALE}, zone.time, 0.45f * shown);
                break;
            }
            const float near = zone.time / def.fuse;
            b.palette.tone = b.palette.accent = b.palette.ember = {1.0f, 0.62f, 0.2f};
            steady(EffectKind::Pillar, 0.2f, 0.8f).height = 9.0f;
            b.add(EffectKind::Shockwave, {}, 1.4f * def.radius, 1.0f - std::fmod(3.0f * near, 1.0f)).alpha = 0.4f + 0.5f * near;
            break;
        }
        case ZoneKind::Field:
            steady(b.seal, def.radius, 0.52f);
            steady(EffectKind::Rays, def.radius * 0.92f, 0.36f).height = 1.35f;
            b.add(EffectKind::Shockwave, {}, def.radius, beat).alpha = 0.45f * shown;
            if (def.shield > 0) {
                EffectShape& shelter = steady(EffectKind::Dome, def.radius, 0.32f);
                shelter.height = 1.35f;
            }
            break;
        case ZoneKind::Beacon: {
            if (def.drain > 0) steady(EffectKind::BloodPool, def.radius * 0.55f, 0.9f);
            steady(b.seal, 1.35f, 0.55f);
            const float pulse = std::fmod(std::max(zone.time, 0.0f) / 1.25f, 1.0f);
            b.add(EffectKind::Shockwave, {}, std::min(def.radius, 6.0f), pulse).alpha = 0.42f * shown;
            steady(EffectKind::Rays, 0.48f, 0.38f).height = 1.75f;
            b.crosses(1.5f, 1.1f, beat, 3, 0.95f, 0.68f * shown);
            break;
        }
        case ZoneKind::Ward: {
            if (cls == ClassId::Bollwerk) {
                const float rad = std::clamp(def.radius, 1.8f, 5.5f);
                b.palette = HOLY;
                steady(b.seal, rad * 0.92f, 0.56f).yaw = zone.time * 0.35f;
                steady(EffectKind::Rays, rad * 0.78f, 0.42f).height = 2.4f;
                EffectShape& s = steady(EffectKind::Dome, rad, 0.42f);
                s.height = std::min(rad * 0.75f, 2.8f);
                const float pulse = std::fmod(std::max(zone.time, 0.0f) / 1.35f, 1.0f);
                b.add(EffectKind::Shockwave, {}, rad, pulse).alpha = 0.38f * shown;
                break;
            }
            const bool repels = def.repels > 0;
            const float rad = repels ? def.radius : 1.6f;
            EffectShape& s = steady(EffectKind::Dome, rad, repels ? 0.44f : 0.4f);
            s.height = repels ? 0.8f * def.radius : 2.2f;
            if (repels) {
                b.palette = VOLT;
                s.color = VOLT.tone, s.accent = VOLT.accent;
                const float tPos = std::max(zone.time, 0.0f);
                const float pulse = std::fmod(tPos / 1.15f, 1.0f);
                steady(b.seal, rad * 0.92f, 0.45f).yaw = tPos * 0.55f;
                EffectShape& circuit = b.add(EffectKind::GearRing, {0, 0.14f, 0}, rad * 0.58f, STEADY_RUNE_AGE);
                circuit.yaw = -tPos * 0.9f, circuit.alpha = 0.56f * shown;
                b.add(EffectKind::Shockwave, {}, rad, pulse).alpha = 0.38f * shown;
            }
            b.crosses(1.1f, 1.1f, beat, 2, 0.9f, 0.65f * shown);
            break;
        }
        case ZoneKind::Aura:
            if (def.burn > 0 && skill.burns) {
                const float reach = def.reachAt(zone.time);
                b.palette = LAVA;
                flameRing(b, 5, 0.6f, 1.7f, STEADY_RUNE_AGE, 0.95f * shown, zone.time);
                steady(EffectKind::Flare, reach, 0.55f).height = 0.35f;
                break;
            }
            if (def.burn > 0) steady(EffectKind::BloodPool, 0.7f * def.radius, 0.85f);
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
        case ZoneKind::Fire: {
            const float reach = def.reachAt(zone.time);
            b.palette = LAVA;
            steady(EffectKind::Magma, reach * 1.12f, 1.0f).span = 0;
            EffectShape& flames = steady(EffectKind::Flare, reach * 0.86f, 0.55f);
            flames.height = std::min(0.32f + 0.05f * reach, 0.6f);
            for (int k = 0; k < 3; ++k) {
                const float own = std::fmod(zone.time * 0.75f + float(k) * 0.37f + float(zone.serial % 7) * 0.13f, 1.0f);
                EffectShape& spurt = b.add(EffectKind::Flame, around(2.4f * float(k) + 1.9f * std::floor(zone.time * 0.75f + float(k) * 0.37f), reach * (0.25f + 0.2f * float(k)), 0.0f), 0.3f + 0.14f * std::sqrt(reach), own);
                spurt.height = 0.7f + 0.9f * std::sin(PI * own), spurt.alpha = 0.9f * shown;
            }
            break;
        }
        case ZoneKind::Rift: {
            constexpr float TEARS = 0.22f, BLAST = 0.95f;
            b.palette = LAVA;
            const float torn = std::clamp(zone.time / (TEARS * def.fuse), 0.0f, 1.0f);
            EffectShape& gap = steady(EffectKind::Magma, def.radius, 1.0f);
            gap.span = 1.0f + torn;
            const float since = zone.time - def.fuse;
            if (since < 0) {
                const float ripe = zone.time / def.fuse;
                b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - std::fmod(ripe * 3.0f, 1.0f)).alpha = 0.35f + 0.5f * ripe;
                for (int k = 0; k < 5; ++k) {
                    const float ahead_ = def.radius * (0.1f + 0.17f * float(k));
                    if (ahead_ > torn * def.radius) break;
                    EffectShape& jet = b.add(EffectKind::Flame, ahead(anchor.yaw) * ahead_, 0.55f + 0.45f * ripe, 0.3f);
                    jet.height = 1.0f + 3.4f * ripe * ripe, jet.alpha = 0.7f + 0.3f * ripe;
                }
                break;
            }
            EffectShape& embers = steady(EffectKind::Magma, def.radius * 0.56f, 1.0f);
            embers.span = 0;
            if (since >= BLAST) break;
            const float t = since / BLAST, spread = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            for (const float share : {1.0f, 0.62f}) {
                EffectShape& dome = b.add(EffectKind::Dome, {}, def.radius * share * (0.25f + 0.75f * spread), t);
                dome.height = def.radius * 0.6f * (0.3f + 0.7f * spread) * (share < 1 ? 1.35f : 1.0f), dome.alpha = 1.0f - 0.4f * t;
            }
            for (const float share : {0.95f, 0.6f, 0.28f}) {
                EffectShape& wall = b.add(EffectKind::Flare, {}, def.radius * share * (0.2f + 0.8f * spread), 0.12f + 0.88f * t);
                wall.height = (9.0f - 5.5f * share) * (1.0f - 0.6f * t), wall.alpha = 1.0f;
            }
            b.add(EffectKind::Shockwave, {}, def.radius * 1.15f, t).alpha = 1.0f;
            b.add(EffectKind::Shockwave, {}, def.radius * 0.8f, std::min(1.0f, t * 1.3f)).alpha = 0.9f;
            b.add(EffectKind::GroundCrack, {}, def.radius * 0.95f, t).alpha = 1.0f;
            b.add(EffectKind::Orb, {0, 2.2f, 0}, 2.0f + 3.5f * spread, t).alpha = 1.0f - t;
            for (int k = 0; k < 5; ++k) {
                EffectShape& cloud = b.add(EffectKind::Smoke, around(TURN * float(k) / 5, def.radius * 0.45f * spread, 1.2f + 5.0f * spread), 2.0f + 2.2f * spread, t);
                cloud.color = mixed(LAVA.tone, {0.12f, 0.09f, 0.08f}, std::min(1.0f, t * 1.8f)) * (2.2f - 1.4f * t), cloud.alpha = 0.85f * (1.0f - t);
            }
            break;
        }
        case ZoneKind::Steam: {
            constexpr int OUTER = 8, INNER = 3;
            const float reach = std::max(def.radius, 1.5f);
            const float pulse = std::fmod(std::max(zone.time, 0.0f) / 1.15f, 1.0f);
            // Sweeping deflection wind-arcs orbiting the barrier perimeter
            for (int k = 0; k < 3; ++k) {
                EffectShape& arc = b.slash(std::clamp(reach * 0.96f, 0.6f, 28.0f), 1.65f, 0.08f * float(k - 1), 0.95f + 0.18f * float(k % 2), 0.34f);
                arc.yaw = TURN * float(k) / 3.0f + zone.time * 2.4f;
                arc.color = {0.76f, 0.86f, 0.94f};
                arc.accent = {0.95f, 0.98f, 1.0f};
                arc.alpha = std::clamp(0.55f * shown, 0.0f, 1.0f);
            }
            for (int k = 0; k < OUTER + INNER; ++k) {
                const bool outer = k < OUTER;
                const float phase = std::max(zone.time, 0.0f) * (outer ? 0.52f : 0.68f) + float(k) * 0.618f;
                const float own = std::fmod(phase, 1.0f);
                const int cycle = int(std::floor(phase));
                const float turn = TURN * float(k) / float(outer ? OUTER : INNER) + zone.time * (outer ? 0.85f : -1.1f);
                const float rad = reach * (outer ? (0.82f + 0.14f * std::sin(own * PI)) : 0.42f);
                const float puffSize = outer ? (0.72f + 0.58f * own) : (0.5f + 0.4f * own);
                const float puffAlpha = (outer ? 0.78f : 0.42f) * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
                steamPuff(b, around(turn, rad, 0.28f + (outer ? 1.25f : 0.95f) * own), puffSize, own, puffAlpha, stableSeed(k + 11, cycle));
            }
            b.add(EffectKind::Shockwave, {}, reach, pulse).alpha = std::clamp(0.52f * shown, 0.0f, 1.0f);
            break;
        }
        case ZoneKind::Blood: {
            b.palette = SANGUINE;
            const float tPos = std::max(zone.time, 0.0f);
            const float reach = def.radius * (0.35f + 0.65f * std::min(1.0f, tPos * 3.0f));
            steady(EffectKind::BloodPool, reach * 1.08f, 1.0f);
            for (int k = 0; k < 3; ++k) {
                const float phase = tPos * 1.15f + float(k) * 0.37f;
                const float own = std::fmod(phase, 1.0f);
                const int cycle = int(std::floor(phase));
                const float turn = 2.4f * float(k) + 1.7f * float(cycle);
                EffectShape& spurt = b.burst(Element::Blood, around(turn, def.radius * (0.28f + 0.2f * float(k)), 0.24f), 0.52f, own);
                spurt.seed = stableSeed(k + 23, cycle);
                spurt.alpha = 0.82f * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
            }
            for (int k = 0; k < 4; ++k) {
                const float phase = tPos * 0.48f + float(k) * 0.618f;
                const float own = std::fmod(phase, 1.0f);
                const int cycle = int(std::floor(phase));
                EffectShape& mist = b.add(EffectKind::Smoke, around(TURN * float(k) / 4.0f + 0.55f * tPos, reach * (0.28f + 0.42f * std::sin(PI * own)), 0.22f + 0.95f * own), 0.42f + 0.36f * own, own);
                mist.color = {0.42f, 0.032f, 0.016f};
                mist.seed = stableSeed(k + 31, cycle);
                mist.alpha = 0.62f * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
            }
            const float pulse = std::fmod(tPos / 1.3f, 1.0f);
            b.add(EffectKind::Shockwave, {}, reach, pulse).alpha = 0.32f * shown;
            break;
        }
        case ZoneKind::Sanctum: {
            b.palette = RADIANCE;
            const float tPos = std::max(zone.time, 0.0f);
            const float reach = def.radius * (0.4f + 0.6f * std::min(1.0f, tPos * 2.5f));
            steady(EffectKind::HolyGround, reach, 1.0f);
            steady(EffectKind::Rays, reach * 0.94f, 0.32f).height = 1.25f;
            const float pulse = std::fmod(tPos / 1.4f, 1.0f);
            b.add(EffectKind::Shockwave, {}, reach, pulse).alpha = 0.3f * shown;
            break;
        }
        case ZoneKind::Judgement: {
            constexpr float SHINES = 0.8f, TALL = 16.0f;
            b.palette = RADIANCE;
            const float since = zone.time - def.fuse;
            if (since < 0) {
                const float ripe = std::clamp(zone.time / def.fuse, 0.0f, 1.0f);
                b.add(EffectKind::HolyGround, {}, def.radius, STEADY_RUNE_AGE).alpha = 0.35f + 0.65f * ripe;
                b.lightShaft(0.1f + 0.3f * ripe, TALL, STEADY_RUNE_AGE, 0.25f + 0.48f * ripe);
                break;
            }
            if (since >= SHINES) break;
            const float t = since / SHINES, spread = 1.0f - (1.0f - t) * (1.0f - t);
            b.lightShaft(def.radius * 1.0f * (1.0f - 0.6f * t), TALL, 0.1f + 0.9f * t, 0.42f);
            b.lightShaft(def.radius * 0.55f * (1.0f - 0.6f * t), TALL, 0.1f + 0.9f * t, 0.58f);
            b.lightShaft(def.radius * 0.25f * (1.0f - 0.6f * t), TALL, 0.1f + 0.9f * t, 0.72f);
            b.rays(def.radius * (0.5f + 0.5f * spread), 5.0f * (1.0f - 0.5f * t), t).alpha = 0.85f;
            b.add(EffectKind::HolyGround, {}, def.radius * 1.1f, STEADY_RUNE_AGE).alpha = 1.0f - t;
            b.burst(Element::Radiant, {0, 1.0f, 0}, def.radius * 0.75f, t);
            b.add(EffectKind::Shockwave, {}, def.radius * 1.15f, t).alpha = 0.95f;
            break;
        }
        case ZoneKind::Medic: {
            constexpr float HOVERS = 1.9f;
            b.palette = VOLT;
            b.add(EffectKind::Orb, {0, HOVERS, 0}, 0.34f, STEADY_RUNE_AGE).alpha = 0.45f * shown;
            b.add(EffectKind::Streak, {0, HOVERS, 0}, 0.05f, 0.2f).alpha = 0.5f * shown;
            break;
        }
        case ZoneKind::Coil: {
            constexpr float TIP = 1.5f;
            b.palette = VOLT;
            const float tPos = std::max(zone.time, 0.0f);
            EffectShape& halo = b.add(EffectKind::GearRing, {0, TIP, 0}, 0.44f, STEADY_RUNE_AGE);
            halo.yaw = tPos * 1.4f, halo.alpha = 0.72f * shown;
            for (int k = 0; k < 2; ++k) {
                b.burst(Element::Tech, {0, TIP, 0}, 0.62f - 0.18f * float(k), std::fmod(tPos * 2.2f + 0.5f * float(k), 1.0f)).alpha = 0.82f * shown;
                const float turn = 1.9f * std::floor(tPos * 6.5f + float(k) * 0.5f) + PI * float(k);
                b.stream(Element::Tech, {0, TIP, 0}, around(turn, 0.95f + 0.25f * float(k), 0.06f), 0.18f, STEADY_RUNE_AGE, (0.76f - 0.14f * float(k)) * shown);
            }
            const float pulse = std::fmod(tPos / 1.1f, 1.0f);
            b.add(EffectKind::Shockwave, {}, std::min(def.radius, 6.0f), pulse).alpha = 0.34f * shown;
            break;
        }
        case ZoneKind::Mushroom: {
            constexpr int BREATHS = 2;
            const float tPos = std::max(zone.time, 0.0f), grown = std::min(1.0f, tPos / 0.6f);
            for (int k = 0; k < 2; ++k) {
                EffectShape& ring = steady(EffectKind::Orbit, def.radius * grown * (0.75f - 0.3f * float(k)), 0.85f);
                ring.span = float(Element::Nature) + CLOSED_RIBBON, ring.height = 0.1f, ring.pos.y += 0.08f + 0.14f * float(k), ring.yaw = tPos * (1.1f - 2.0f * float(k));
            }
            for (int k = 0; k < BREATHS; ++k) b.burst(Element::Nature, {0, 0.3f, 0}, 0.6f * grown, std::fmod(tPos * 0.7f + 0.5f * float(k), 1.0f)).alpha = 0.7f * shown;
            b.stream(Element::Nature, {0, 1.1f, 0}, {}, 0.14f * grown, STEADY_RUNE_AGE, 0.45f * shown);
            break;
        }
        case ZoneKind::Miasma: {
            constexpr int CLOUDS = 9, BUBBLES = 5;
            b.palette = VENOM;
            const float tPos = std::max(zone.time, 0.0f);
            const float grown = std::min(1.0f, tPos * 3.0f), reach = std::max(def.radius * grown, 0.8f);
            const float pulse = std::fmod(tPos / 1.25f, 1.0f);
            for (int k = 0; k < 2; ++k) {
                EffectShape& swirl = b.slash(std::clamp(reach * (0.62f + 0.3f * float(k)), 0.6f, 24.0f), 2.1f, 0.06f * float(1 - 2 * k), 0.35f + 0.16f * float(k), 0.35f);
                swirl.yaw = tPos * (1.5f - 0.5f * float(k)) + PI * float(k);
                swirl.color = VENOM.tone, swirl.accent = VENOM.accent;
                swirl.alpha = std::clamp(0.42f * shown, 0.0f, 1.0f);
            }
            for (int k = 0; k < CLOUDS; ++k) {
                const float phase = tPos * 0.38f + float(k) * 0.618f;
                const float own = std::fmod(phase, 1.0f);
                const int cycle = int(std::floor(phase));
                const float puffSize = 0.55f + 0.25f * reach * (0.45f + 0.55f * std::sin(PI * own));
                EffectShape& cloud = b.add(EffectKind::Smoke, around(2.4f * float(k) + 0.45f * tPos, reach * std::sqrt((float(k) + 0.5f) / CLOUDS), 0.25f + 0.9f * own), puffSize, own);
                cloud.color = mixed(VENOM.tone, {0.16f, 0.85f, 0.16f}, 0.45f), cloud.seed = stableSeed(k + 17, cycle);
                cloud.alpha = 0.72f * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
            }
            for (int k = 0; k < BUBBLES; ++k) {
                const float own = std::fmod(tPos * 0.85f + float(k) * 0.23f, 1.0f);
                b.add(EffectKind::Orb, around(1.9f * float(k) + 0.6f + 0.3f * tPos, reach * (0.25f + 0.15f * float(k)), 0.14f + 0.95f * own), 0.08f + 0.08f * own, 0.2f).alpha = 0.78f * shown * (1.0f - own);
            }
            b.add(EffectKind::Shockwave, {}, reach, pulse).alpha = 0.44f * shown;
            break;
        }
        case ZoneKind::Ice: steady(EffectKind::IceSheet, def.radius * (0.4f + 0.6f * std::min(1.0f, zone.time * 4.0f)) * 1.06f, 1.0f); break;
        case ZoneKind::Stillness: {
            b.palette = FROST;
            const float since = zone.time - def.fuse;
            if (since < 0) {
                constexpr int HANGING = 16;
                const float spread = std::min(1.0f, zone.time * 5.0f);
                steady(EffectKind::IceSheet, def.radius * spread, 0.8f);
                if (zone.time < 0.5f) b.add(EffectKind::Shockwave, {}, def.radius, zone.time / 0.5f).alpha = 1.0f;
                for (int k = 0; k < HANGING; ++k) {
                    const float golden = std::fmod(float(k) * 0.618f, 1.0f);
                    b.add(EffectKind::Star, around(2.4f * float(k), def.radius * spread * std::sqrt((float(k) + 0.5f) / HANGING), 0.4f + 2.6f * golden), 0.16f + 0.14f * golden, 0.3f).alpha = 0.7f * shown;
                }
                break;
            }
            const float t = std::min(1.0f, since / std::max(def.life - def.fuse, 0.1f)), spread = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            b.add(EffectKind::Shockwave, {}, def.radius * 1.1f, t).alpha = 1.0f;
            b.add(EffectKind::Shockwave, {}, def.radius * 0.7f, std::min(1.0f, t * 1.4f)).alpha = 0.8f;
            b.add(EffectKind::GroundCrack, {}, def.radius * 0.9f, t).alpha = 1.0f - t;
            for (int k = 0; k < 9; ++k) {
                EffectShape& mist = b.add(EffectKind::Smoke, around(TURN * float(k) / 9, def.radius * 0.8f * spread, 0.6f + 1.4f * spread), 1.4f + 1.6f * spread, t);
                mist.color = mixed(FROST.tone, {0.9f, 0.97f, 1.0f}, 0.6f), mist.alpha = 0.55f * (1.0f - t);
            }
            break;
        }
        case ZoneKind::Clones:
            b.palette = FROST;
            for (int k = 0; k < AIR_CLONES; ++k) {
                EffectShape& breath = b.add(EffectKind::Smoke, clonePlace(zone, k) - zone.pos + Vec3{0, 0.5f, 0}, 0.7f + 0.4f * beat, beat);
                breath.color = mixed(FROST.tone, {0.9f, 0.97f, 1.0f}, 0.6f), breath.alpha = 0.35f * (1.0f - beat) * shown;
            }
            break;
        case ZoneKind::Wall: {
            const Vec3 along = rightSide(anchor.yaw);
            const float half = std::max(def.radius, 1.2f);
            const float tPos = std::max(zone.time, 0.0f);
            if (cls == ClassId::Bollwerk) {
                b.palette = HOLY;
                for (int k = -1; k <= 1; ++k) {
                    const float phase = tPos * 0.65f + float(k + 1) * 0.33f;
                    const float own = std::fmod(phase, 1.0f);
                    EffectShape& mist = b.add(EffectKind::Smoke, along * (half * 0.58f * float(k)) + Vec3{0, 0.25f + 0.75f * own, 0}, 0.65f + 0.35f * own, own);
                    mist.color = {1.0f, 0.92f, 0.66f}, mist.alpha = 0.42f * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
                    mist.seed = stableSeed(k + 89, int(std::floor(phase)));
                    EffectShape& glow = b.add(EffectKind::Rays, along * (half * 0.58f * float(k)), 0.48f, STEADY_RUNE_AGE);
                    glow.height = 2.5f, glow.alpha = 0.42f * shown;
                }
                break;
            }
            for (int k = -1; k <= 1; ++k) {
                const float phase = tPos * 0.55f + float(k + 1) * 0.33f;
                const float own = std::fmod(phase, 1.0f);
                EffectShape& mist = b.add(EffectKind::Smoke, along * (half * 0.55f * float(k)) + Vec3{0, 0.28f + 0.5f * own, 0}, 0.72f + 0.35f * own, own);
                mist.color = mixed(FROST.tone, {0.9f, 0.96f, 1.0f}, 0.6f), mist.alpha = 0.38f * shown * std::sin(PI * std::clamp(own, 0.02f, 0.98f));
                mist.seed = stableSeed(k + 93, int(std::floor(phase)));
            }
            break;
        }
        case ZoneKind::Trail:
            if (def.shield > 0) {
                steady(b.seal, def.radius, 0.48f);
                break;
            }
            if (cls == ClassId::Schuetze && def.stun > 0) {
                for (int k = 0; k < 3; ++k) {
                    const float tick = std::floor(zone.time * 10.0f + 0.33f * float(k)) + float(zone.serial);
                    const Vec3 from = around(2.4f * tick + float(k), def.radius * 0.8f, 0.12f), to = around(2.4f * tick + float(k) + 2.2f, def.radius * 0.8f, 0.2f);
                    appendBolt(out, anchor.pos + from, anchor.pos + to, 0.3f, 0.3f, 0.9f * shown, 0.21f * float(k));
                }
                break;
            }
            if (cls == ClassId::Bollwerk) steady(EffectKind::GroundCrack, def.radius, 0.62f);
            else steady(b.seal, def.radius * 0.85f, 0.42f);
            b.add(EffectKind::Star, {0, 0.25f + 0.4f * beat, 0}, 0.26f, beat).alpha = 0.58f * shown;
            break;
        case ZoneKind::Echo: {
            const float ripe = std::clamp(zone.time / std::max(def.life, 0.1f), 0.0f, 1.0f);
            if (cls == ClassId::Bollwerk) {
                EffectShape& crack = b.add(EffectKind::GroundCrack, {}, def.radius * (0.45f + 0.55f * ripe), std::clamp(0.15f + 0.45f * ripe, 0.0f, 1.0f));
                crack.alpha = 0.48f + 0.42f * ripe;
                b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - ripe).alpha = 0.58f;
                for (int k = 0; k < 3; ++k) {
                    const float phase = std::max(zone.time, 0.0f) * 1.4f + float(k) * 0.33f;
                    const float own = std::fmod(phase, 1.0f);
                    EffectShape& dust = b.add(EffectKind::Smoke, around(TURN * float(k) / 3.0f + zone.time, def.radius * 0.55f * (1.0f - 0.5f * ripe), 0.22f + 0.65f * own), 0.45f + 0.35f * own, own);
                    dust.color = DUST_CLOUD, dust.alpha = 0.48f * (1.0f - own), dust.seed = stableSeed(k + 97, int(std::floor(phase)));
                }
                break;
            }
            b.add(b.seal, {}, def.radius, STEADY_RUNE_AGE).alpha = 0.25f + 0.42f * ripe;
            b.add(EffectKind::Shockwave, {}, def.radius, 1.0f - ripe).alpha = 0.48f;
            break;
        }
        case ZoneKind::Vortex: {
            if (cls == ClassId::Ronin || cls == ClassId::Klinge) {
                appendSteamMaelstrom(b, std::max(def.radius, 2.0f), std::max(zone.time, 0.0f), shown, def.follows);
                break;
            }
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
    if (cls == ClassId::Schuetze && zone.kind != ZoneKind::Airstrike && mainDir == 2) tb.add(EffectKind::GearRing, {0, 0.9f, 0}, 0.34f, STEADY_RUNE_AGE).alpha = 0.52f * shown;
    else if (cls == ClassId::Feldscher && mainDir == 1) tb.rays(std::min(def.radius * 0.45f, 1.2f), 1.6f, STEADY_RUNE_AGE).alpha = 0.32f * shown;
    else if (cls == ClassId::Bollwerk && mainDir == 1) tb.add(EffectKind::Star, around(zone.time * 1.8f, std::min(def.radius * 0.55f, 1.4f), 0.55f + 0.5f * beat), 0.28f, beat).alpha = 0.55f * shown;
}

BodyCondition bodyCondition(const Actor& a) {
    BodyCondition c;
    if (!a.alive()) return c;
    if (a.fx.bleedTime > 0) c.wound = a.fx.bleedFrom;
    c.frozen = a.fx.frozenTime > 0;
    c.chilled = a.fx.slowTime > 0 && a.faction == Faction::Hostile && !c.frozen;
    c.dazed = a.fx.stunTime > 0 && !c.frozen;
    c.marked = a.fx.markTime > 0;
    c.molten = a.fx.meltTime > 0, c.meltLook = a.fx.meltLook;
    c.cowed = a.fx.weakTime > 0, c.weakLook = a.fx.weakLook;
    c.bonded = a.fx.bondTime > 0;
    c.undying = a.fx.undyingTime > 0;
    c.heat = a.fx.glow();
    c.pact = a.fx.pactTime > 0;
    c.graced = a.fx.graceTime > 0;
    c.hallowed = a.fx.hallowTime > 0;
    c.dazzled = a.fx.dazzleTime > 0;
    c.overclocked = a.fx.clockTime > 0;
    c.bound = a.fx.bloodBondTime > 0;
    c.nanites = a.fx.nanites.active();
    c.venom = a.fx.venom, c.notches = a.fx.notches, c.pressure = a.fx.pressure;
    c.gusts = a.fx.gusts, c.cuts = a.fx.cuts, c.petals = a.fx.petals;
    c.hunted = a.fx.huntedTime > 0, c.huntedSteps = a.fx.huntedSteps;
    c.toxin = a.fx.toxinTime > 0 ? a.fx.toxinDoses : 0;
    c.shaken = a.fx.quakeTime > 0;
    c.kindled = a.fx.kindle > 0 && a.fx.bleedTime > 0, c.ripe = a.fx.ripe;
    c.thorns = a.fx.thorns, c.polarised = a.fx.polarTime > 0, c.eddied = a.fx.currentTime > 0;
    constexpr float WORTH_A_TIDE = 0.05f;
    c.ebb = a.fx.ebb >= WORTH_A_TIDE * a.maxHp ? std::min(a.fx.ebb / a.maxHp, 1.0f) : 0.0f;
    c.spored = a.fx.spore.active();
    c.breeze = a.fx.breezeLinks;
    c.shielded = a.slot >= 0 && a.fx.armorTime <= 0 && (a.fx.shield > 0 || a.fx.guardTime > 0 || a.fx.parryBy != 0);
    c.untouchable = a.ability.active() && evading(a);
    if (c.shielded) c.shell = effectPalette(classDef(a.cls).skills[0].id);
    return c;
}

namespace {
}

void appendPetal(Vec3 pos, float yaw, float flown, std::vector<EffectShape>& out) {
    const EffectAnchor anchor{.pos = pos, .yaw = yaw};
    Brush b{elementPalette(Element::Nature), anchor, out};
    for (const float side : {1.0f, -1.0f}) {
        EffectShape& leaf = b.slash(0.34f, 1.7f, 0.9f * side + 0.6f * std::sin(flown * 2.0f), 0, 0.3f);
        leaf.yaw = yaw + 0.5f * PI * side, leaf.alpha = 0.95f;
    }
    b.stream(Element::Nature, ahead(yaw) * -0.9f, {}, 0.12f, STEADY_RUNE_AGE, 0.8f);
}

void appendElementalCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    const float tall = anchor.scale;
    if (condition.gusts > 0) {
        Brush b{elementPalette(Element::Wind), anchor, out};
        for (int k = 0; k < condition.gusts; ++k) {
            EffectShape& gust = b.add(EffectKind::Orbit, {0, (0.3f + 0.28f * float(k)) * tall, 0}, (0.62f + 0.06f * float(k)) * tall, 0.4f);
            gust.span = float(Element::Wind), gust.height = 0.12f * tall, gust.alpha = 0.7f, gust.yaw = time * (4.0f + 0.7f * float(k)) + 1.9f * float(k), gust.seed = 0.23f * float(k);
        }
    }
    if (condition.cuts > 0) {
        constexpr int MOST_SHOWN = 6;
        Brush b{elementPalette(Element::Shadow), anchor, out};
        for (int k = 0; k < std::min(condition.cuts, MOST_SHOWN); ++k) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 7.0f + 1.1f * float(k));
            EffectShape& cut = b.slash(0.6f * tall, 1.9f, k % 2 ? 1.0f : -1.0f, 0.6f + 0.17f * float(k), 0.26f + 0.08f * pulse);
            cut.yaw = 2.1f * float(k), cut.alpha = 0.45f + 0.3f * pulse;
        }
    }
    for (int k = 0; k < condition.petals; ++k) {
        const float turn = time * 1.9f + TURN * float(k) / float(condition.petals);
        Brush b{elementPalette(Element::Nature), anchor, out};
        EffectShape& petal = b.slash(0.3f * tall, 1.7f, 0.8f + 0.4f * std::sin(time * 2.0f + float(k)), 0, 0.3f);
        petal.pos = anchor.pos + around(turn, 0.85f * tall, (1.05f + 0.22f * std::sin(time * 1.6f + 1.7f * float(k))) * tall);
        petal.yaw = turn + 0.5f * PI, petal.alpha = 0.9f;
    }
}

void appendMarksmanCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    const float tall = anchor.scale;
    if (condition.hunted) {
        const float share = float(condition.huntedSteps) / float(MAX_PREY);
        Brush b{elementPalette(Element::Wind), anchor, out};
        for (int k = 0; k < 1 + condition.huntedSteps / 4; ++k) {
            EffectShape& ribbon = b.add(EffectKind::Orbit, {0, (1.25f - 0.4f * float(k)) * tall, 0}, (0.55f + 0.12f * float(k)) * tall, 0.4f);
            ribbon.span = float(Element::Wind), ribbon.height = (0.07f + 0.08f * share) * tall, ribbon.alpha = 0.5f + 0.4f * share;
            ribbon.yaw = -time * (3.0f + 4.0f * share) + 2.1f * float(k), ribbon.seed = 0.31f * float(k);
        }
    }
    if (condition.toxin > 0) {
        Brush b{elementPalette(Element::Nature), anchor, out};
        for (int k = 0; k < condition.toxin; ++k) {
            EffectShape& coil = b.add(EffectKind::Orbit, {0, (0.18f + 0.24f * float(k)) * tall, 0}, (0.46f - 0.04f * float(k)) * tall, 0.4f);
            coil.span = float(Element::Nature), coil.height = 0.09f * tall, coil.alpha = 0.75f, coil.yaw = time * 2.2f + 2.0f * float(k), coil.seed = 0.19f * float(k);
        }
    }
    if (condition.shaken) {
        Brush b{elementPalette(Element::Quake), anchor, out};
        b.add(EffectKind::GroundCrack, {}, 0.95f * tall, 0.3f).alpha = 0.7f + 0.2f * std::sin(time * 9.0f);
    }
}

void appendBladeElementCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    if (!condition.kindled) return;
    constexpr int TONGUES = 4;
    const float tall = anchor.scale, hot = condition.ripe ? 1.6f : 1.0f;
    Brush b{elementPalette(Element::Fire), anchor, out};
    for (int k = 0; k < TONGUES; ++k) {
        const float turn = TURN * float(k) / TONGUES + time * 0.9f;
        EffectShape& tongue = b.add(EffectKind::Flame, around(turn, 0.36f * tall, (0.35f + 0.3f * float(k % 2)) * tall), 0.16f * tall * hot, 0.3f);
        tongue.height = 0.55f * tall * hot, tongue.alpha = 0.75f, tongue.seed = 0.31f * float(k);
    }
    if (!condition.ripe) return;
    const float beat = std::fmod(time * 1.8f, 1.0f);
    b.add(EffectKind::Shockwave, {}, 0.95f * tall, beat).alpha = 0.9f;
    EffectShape& ring = b.add(EffectKind::Orbit, {0, FLOURISH_CHEST * tall, 0}, 0.7f * tall, 0.3f);
    ring.span = float(Element::Fire) + CLOSED_RIBBON, ring.height = 0.16f * tall, ring.alpha = 0.95f, ring.yaw = time * 3.0f;
}

void appendBulwarkElements(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    const float tall = anchor.scale;
    if (condition.polarised) {
        Brush b{elementPalette(Element::Storm), anchor, out};
        for (int k = 0; k < 2; ++k) {
            EffectShape& charge = b.add(EffectKind::Orbit, {0, (0.6f + 0.65f * float(k)) * tall, 0}, 0.55f * tall, 0.4f);
            charge.span = float(Element::Storm), charge.height = 0.2f * tall, charge.alpha = 0.95f, charge.yaw = (k ? -1.0f : 1.0f) * time * 9.0f, charge.seed = 0.37f * float(k);
        }
        b.burst(Element::Storm, {0, CHEST * tall, 0}, 0.55f * tall, std::fmod(time * 2.3f, 1.0f)).alpha = 0.6f;
    }
    if (condition.eddied) {
        Brush b{elementPalette(Element::Water), anchor, out};
        EffectShape& eddy = b.add(EffectKind::Orbit, {0, 0.35f * tall, 0}, 0.8f * tall, 0.4f);
        eddy.span = float(Element::Water) + CLOSED_RIBBON, eddy.height = 0.16f * tall, eddy.alpha = 0.85f, eddy.yaw = time * 3.2f;
    }
    if (condition.thorns > 0) {
        Brush b{elementPalette(Element::Nature), anchor, out};
        for (int k = 0; k < condition.thorns; ++k) {
            const float turn = TURN * float(k) / float(MAX_THORNS) + 0.6f * time;
            const Vec3 root = around(turn, 0.38f * tall, (0.7f + 0.18f * float(k % 4)) * tall);
            b.stream(Element::Nature, root, around(turn, 0.82f * tall, root.y + 0.2f * tall), 0.07f * tall, STEADY_RUNE_AGE, 0.95f);
        }
    }
}

namespace {
void appendRemedyElements(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    const float tall = anchor.scale;
    const auto ribbon = [&](Element element, float height, float radius, float turn, float alpha) {
        Brush b{elementPalette(element), anchor, out};
        EffectShape& band = b.add(EffectKind::Orbit, {0, height * tall, 0}, radius * tall, 0.4f);
        band.span = float(element), band.height = 0.1f * tall, band.alpha = alpha, band.yaw = turn;
    };
    if (condition.ebb > 0) {
        const float filled = std::min(condition.ebb * 2.0f, 1.0f);
        ribbon(Element::Water, 0.12f, 0.45f + 0.35f * filled, -time * 2.4f, 0.3f + 0.6f * filled);
    }
    if (condition.spored)
        for (int k = 0; k < 2; ++k) ribbon(Element::Nature, 0.85f + 0.35f * float(k), 0.42f, time * (2.2f - 4.0f * float(k)) + 2.0f * float(k), 0.65f);
    for (int k = 0; k < condition.breeze; ++k) ribbon(Element::Wind, 0.35f + 0.42f * float(k), 0.55f + 0.08f * float(k), time * (3.5f + 0.8f * float(k)) + 2.1f * float(k), 0.6f);
}
}

void appendCondition(const BodyCondition& condition, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float SHELL_AGE = 0.6f;
    const float tall = anchor.scale;
    appendElementalCondition(condition, time, anchor, out);
    appendMarksmanCondition(condition, time, anchor, out);
    appendBladeElementCondition(condition, time, anchor, out);
    appendBulwarkElements(condition, time, anchor, out);
    appendRemedyElements(condition, time, anchor, out);
    if (condition.wound != AbilityId::None) {
        Brush b{woundPalette(condition.wound), anchor, out};
        for (int k = 0; k < 4; ++k) {
            const float own = std::fmod(time * 0.8f + float(k) / 4, 1.0f);
            b.add(EffectKind::Star, around(float(k) * 2.4f + time * 0.6f, 0.4f * tall, (0.35f + 1.4f * own) * tall), 0.26f, own).alpha = 0.72f;
        }
    }
    if (condition.frozen) {
        Brush b{FROST, anchor, out};
        for (int k = 0; k < 3; ++k) {
            const float own = std::fmod(time * 0.45f + float(k) / 3, 1.0f);
            EffectShape& breath = b.add(EffectKind::Smoke, around(TURN * float(k) / 3, 0.5f * tall, (1.3f - 1.1f * own) * tall), (0.3f + 0.25f * own) * tall, own);
            breath.color = mixed(FROST.tone, {0.9f, 0.97f, 1.0f}, 0.6f), breath.alpha = 0.3f * (1.0f - own);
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
    if (condition.marked) {
        constexpr int JETS = 4;
        Brush b{SLIP, anchor, out};
        for (int k = 0; k < JETS; ++k) {
            const float phase = std::max(time, 0.0f) * 0.9f + float(k) / JETS;
            const float own = std::fmod(phase, 1.0f);
            steamPuff(b, around(TURN * float(k) / JETS + time * 1.2f, (0.35f + 0.15f * own) * tall, (0.5f + 1.5f * own) * tall), (0.22f + 0.28f * own) * tall, own, 0.78f, stableSeed(k + 41, int(std::floor(phase))));
        }
        EffectShape& band = b.add(EffectKind::Spiral, {0, 0.7f * tall, 0}, 0.6f * tall, std::fmod(std::max(time, 0.0f) * 0.8f, 1.0f));
        band.height = 0.8f * tall, band.span = 1.6f, band.alpha = 0.82f;
    }
    if (condition.venom > 0) {
        const float share = std::min(1.0f, float(condition.venom) / float(VENOM_COLLAPSE));
        const int wisps = 2 + condition.venom / 3;
        Brush b{VENOM, anchor, out};
        for (int k = 0; k < wisps; ++k) {
            const float phase = std::max(time, 0.0f) * 0.7f + float(k) / float(wisps);
            const float own = std::fmod(phase, 1.0f);
            EffectShape& wisp = b.add(EffectKind::Smoke, around(2.4f * float(k) + time * 0.8f, 0.4f * tall, (0.3f + 1.5f * own) * tall), (0.18f + 0.22f * share + 0.16f * own) * tall, own);
            wisp.color = mixed(VENOM.tone, {0.26f, 0.94f, 0.2f}, 0.35f), wisp.alpha = (0.45f + 0.35f * share) * (1.0f - own);
            wisp.seed = stableSeed(k + 53, int(std::floor(phase)));
            b.add(EffectKind::Orb, around(1.7f * float(k) - time, 0.34f * tall, (1.5f - 1.2f * own) * tall), 0.05f + 0.05f * share, 0.2f).alpha = 0.75f * (1.0f - own);
        }
    }
    if (condition.notches > 0) {
        Brush b{BLOOD, anchor, out};
        for (int k = 0; k < condition.notches; ++k) {
            const float pulse = 0.5f + 0.5f * std::sin(time * 5.2f + 1.3f * float(k));
            EffectShape& cut = b.slash(0.48f * tall, 1.65f, k % 2 ? 0.75f : -0.75f, 0.72f + 0.16f * float(k), 0.28f + 0.16f * pulse);
            cut.yaw = 2.4f * float(k) + time * 0.9f, cut.alpha = 0.52f + 0.22f * pulse;
        }
    }
    if (condition.pressure > 0) {
        Brush b{SLIP, anchor, out};
        for (int k = 0; k < condition.pressure; ++k) {
            const float phase = std::max(time, 0.0f) * (0.8f + 0.12f * float(condition.pressure)) + float(k) / float(condition.pressure);
            const float own = std::fmod(phase, 1.0f);
            steamPuff(b, around(2.4f * float(k), (0.28f + 0.25f * own) * tall, (1.2f + 0.9f * own) * tall), (0.14f + 0.22f * own) * tall, own, 0.55f * (1.0f - own), stableSeed(k + 61, int(std::floor(phase))));
        }
    }
    if (condition.heat > 0) {
        Brush b{LAVA, anchor, out};
        flameRing(b, 4, 0.36f * tall, (0.7f + 1.8f * condition.heat) * tall, 0.3f, 0.45f + 0.5f * condition.heat, time);
        b.add(EffectKind::Orb, {0, 1.1f * tall, 0}, (0.3f + 0.9f * condition.heat * condition.heat) * tall, 0.3f).alpha = 0.55f * condition.heat;
    }
    if (condition.pact || condition.bound) {
        Brush b{SANGUINE, anchor, out};
        const int veins = condition.pact && condition.bound ? 3 : 2;
        for (int k = 0; k < veins; ++k) {
            const float turn = time * 1.5f + TURN * float(k) / float(veins);
            b.stream(Element::Blood, around(turn, 0.45f * tall, 0.2f * tall), around(turn + 1.9f, 0.38f * tall, 1.5f * tall), 0.1f * tall, STEADY_RUNE_AGE, 0.7f);
        }
    }
    if (condition.graced || condition.hallowed) {
        Brush b{RADIANCE, anchor, out};
        for (int k = 0; k < 2; ++k) {
            EffectShape& wing = b.slash((condition.hallowed ? 1.25f : 0.95f) * tall, 1.5f, k ? 0.9f : -0.9f, 1.35f, 0.34f);
            wing.yaw += k ? -0.5f * PI - 0.7f : 0.5f * PI + 0.7f, wing.alpha = condition.hallowed ? 0.9f : 0.3f + 0.08f * std::sin(time * 2.4f);
        }
        if (condition.hallowed) b.rays(0.7f * tall, 2.6f * tall, STEADY_RUNE_AGE).alpha = 0.7f;
    }
    if (condition.dazzled) {
        Brush b{RADIANCE, anchor, out};
        b.burst(Element::Radiant, ahead(anchor.yaw) * (0.25f * tall) + Vec3{0, 1.65f * tall, 0}, 0.5f * tall, 0.3f + 0.1f * std::sin(time * 9.0f)).alpha = 0.75f;
    }
    if (condition.overclocked) {
        Brush b{VOLT, anchor, out};
        const float step = std::floor(time * 9.0f);
        b.stream(Element::Tech, around(step * 2.4f, 0.4f * tall, 0.3f * tall), around(step * 2.4f + 2.0f, 0.4f * tall, 1.6f * tall), 0.14f * tall, STEADY_RUNE_AGE, 0.75f);
    }
    if (condition.nanites) {
        constexpr int SWARM = 6;
        Brush b{VOLT, anchor, out};
        for (int k = 0; k < SWARM; ++k) {
            const float phase = time * 1.7f + TURN * float(k) / SWARM;
            b.add(EffectKind::Star, around(phase, (0.42f + 0.1f * std::sin(phase * 2.3f)) * tall, (1.0f + 0.65f * std::sin(phase * 1.3f + float(k))) * tall), 0.13f, 0.25f).alpha = 0.8f;
        }
    }
    if (condition.molten) {
        constexpr int DROPS = 4;
        Brush b{condition.meltLook == Element::Fire ? LAVA : elementPalette(condition.meltLook), anchor, out};
        for (int k = 0; k < DROPS; ++k) {
            const float own = std::fmod(std::max(time, 0.0f) * 0.9f + float(k) / DROPS, 1.0f);
            b.add(EffectKind::Orb, around(TURN * float(k) / DROPS + 0.5f, 0.38f * tall, (1.5f - 1.4f * own * own) * tall), 0.1f * tall, 0.3f).alpha = 0.8f * (1.0f - own);
        }
    }
    if (condition.cowed) {
        Brush b{condition.weakLook == Element::Holy ? HOLY : elementPalette(condition.weakLook), anchor, out};
        EffectShape& weight = b.add(EffectKind::Spiral, {0, 1.45f * tall, 0}, 0.52f * tall, 1.0f - std::fmod(std::max(time, 0.0f) * 0.7f, 1.0f));
        weight.height = 0.45f * tall, weight.span = 1.4f, weight.alpha = 0.72f;
    }
    if (condition.bonded || condition.undying) {
        Brush b{HOLY, anchor, out};
        EffectShape& band = b.add(EffectKind::Spiral, {0, 0.1f, 0}, 0.62f * tall, std::fmod(std::max(time, 0.0f) * 0.5f, 1.0f));
        band.height = (condition.undying ? 1.9f : 0.8f) * tall, band.span = 1.6f, band.alpha = condition.undying ? 0.85f : 0.45f;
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
        case BodyFlourish::Frozen: return 0.45f;
        case BodyFlourish::Shattered: return 0.6f;
        case BodyFlourish::Swapped: return 0.55f;
        case BodyFlourish::LifeFlow: return 0.65f;
        case BodyFlourish::WoundTorn: return 0.5f;
        case BodyFlourish::BloodPaid: return 0.5f;
        case BodyFlourish::Saved: return 1.4f;
        case BodyFlourish::MendBeam: return 0.7f;
        case BodyFlourish::CoilArc: return 0.24f;
        case BodyFlourish::NaniteHop: return 0.45f;
        case BodyFlourish::Slammed: return 0.5f;
        case BodyFlourish::Ruptured: return 0.45f;
        case BodyFlourish::CutsOpen: return 0.5f;
        case BodyFlourish::PetalGone: return 0.4f;
        case BodyFlourish::PreyFull: return 0.6f;
        case BodyFlourish::ToxinSpent: return 0.4f;
        case BodyFlourish::Quaked: return 0.6f;
        case BodyFlourish::ShadeStrikes: return 0.45f;
        case BodyFlourish::ThreadSnaps: return 0.3f;
        case BodyFlourish::BurntOut: return 0.6f;
        case BodyFlourish::Clash: return 0.45f;
        case BodyFlourish::Ripple: return 0.45f;
        case BodyFlourish::Undertow: return 0.8f;
        case BodyFlourish::ThornStrike: return 0.35f;
        case BodyFlourish::TideReturned: return 0.6f;
        case BodyFlourish::SporeJump: return 0.5f;
        case BodyFlourish::MushroomEaten: return 0.55f;
        case BodyFlourish::Zephyr: return 0.8f;
        case BodyFlourish::Collapsed: return 0.7f;
        case BodyFlourish::Flashed: return 0.32f;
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
        case BodyFlourish::Slammed: {
            Brush b{DUST, anchor, out};
            b.add(EffectKind::Shockwave, {}, 1.8f * anchor.scale, t).alpha = 0.9f;
            b.add(EffectKind::GroundCrack, {}, 1.3f * anchor.scale, t).alpha = 0.8f;
            b.smoke(0.7f, t, DUST.tone, 5, 0.7f);
            b.palette = BRASS;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.4f * anchor.scale, t).alpha = 0.9f;
            return;
        }
        case BodyFlourish::Finisher: {
            Brush b{BLOOD, anchor, out};
            b.slash(1.5f, 2.8f, 0.75f, CHEST, t).alpha = 0.85f;
            b.slash(1.5f, -2.8f, -0.75f, CHEST, t).alpha = 0.85f;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.25f, t).alpha = 0.78f;
            return;
        }
        case BodyFlourish::Frozen: {
            Brush b{FROST, anchor, out};
            b.add(EffectKind::Shockwave, {}, 1.3f * anchor.scale, 1.0f - t).alpha = 0.8f;
            return;
        }
        case BodyFlourish::Shattered:
        case BodyFlourish::Swapped: {
            const bool bursts = kind == BodyFlourish::Shattered;
            Brush b{FROST, anchor, out};
            EffectShape& needles = b.add(EffectKind::Element, {0, CHEST * anchor.scale, 0}, (bursts ? 2.6f : 1.8f) * anchor.scale, t);
            needles.span = float(Element::Frost);
            b.add(EffectKind::Shockwave, {}, bursts ? 3.5f : 1.8f, t).alpha = 0.8f;
            b.smoke(0.6f, t, mixed(FROST.tone, {0.9f, 0.97f, 1.0f}, 0.7f), 4, 0.5f);
            return;
        }
        case BodyFlourish::LifeFlow: {
            Brush b{SANGUINE, anchor, out};
            b.stream(Element::Blood, by - anchor.pos, {0, CHEST * anchor.scale, 0}, 0.26f, t);
            b.burst(Element::Blood, {0, CHEST * anchor.scale, 0}, 0.6f, t).alpha = 0.6f;
            return;
        }
        case BodyFlourish::WoundTorn: {
            Brush b{SANGUINE, anchor, out};
            b.burst(Element::Blood, {0, CHEST * anchor.scale, 0}, 1.7f * anchor.scale, t);
            b.slash(1.2f * anchor.scale, 2.4f, 0.7f, CHEST, t).alpha = 0.9f;
            return;
        }
        case BodyFlourish::BloodPaid: {
            constexpr int VEINS = 3;
            Brush b{SANGUINE, anchor, out};
            for (int k = 0; k < VEINS; ++k) b.stream(Element::Blood, {0, CHEST * anchor.scale, 0}, around(TURN * float(k) / VEINS, 1.3f, 0.3f + 1.6f * t), 0.2f, t);
            return;
        }
        case BodyFlourish::Saved: {
            Brush b{RADIANCE, anchor, out};
            b.lightShaft(1.3f * anchor.scale, 11.0f, t, 0.45f);
            b.lightShaft(0.6f * anchor.scale, 11.0f, t, 0.68f);
            b.rays(1.2f * anchor.scale, 3.4f, t).alpha = 0.85f;
            b.burst(Element::Radiant, {0, CHEST * anchor.scale, 0}, 2.1f * anchor.scale, t);
            b.add(EffectKind::Shockwave, {}, 3.0f, t).alpha = 0.85f;
            return;
        }
        case BodyFlourish::MendBeam: {
            Brush b{VOLT, anchor, out};
            b.stream(Element::Nature, by - anchor.pos, {0, CHEST * anchor.scale, 0}, 0.18f, t);
            b.add(EffectKind::Orb, {0, CHEST * anchor.scale, 0}, 0.3f, t).alpha = 0.5f;
            return;
        }
        case BodyFlourish::CoilArc: {
            Brush b{VOLT, anchor, out};
            b.stream(Element::Tech, by - anchor.pos, {0, CHEST * anchor.scale, 0}, 0.5f, t);
            b.burst(Element::Tech, {0, CHEST * anchor.scale, 0}, 0.8f, t);
            return;
        }
        case BodyFlourish::NaniteHop: {
            constexpr int SWARM = 5;
            Brush b{VOLT, anchor, out};
            const Vec3 from = by - anchor.pos, to{0, CHEST * anchor.scale, 0};
            for (int k = 0; k < SWARM; ++k) {
                const float own = std::clamp(t * 1.3f - 0.06f * float(k), 0.0f, 1.0f);
                b.add(EffectKind::Star, from + (to - from) * own + Vec3{0, 0.5f * std::sin(PI * own), 0} + around(2.4f * float(k), 0.12f, 0), 0.16f, 0.25f).alpha = 0.9f;
            }
            return;
        }
        case BodyFlourish::CutsOpen: {
            constexpr int CUTS = 6;
            Brush b{elementPalette(Element::Shadow), anchor, out};
            for (int k = 0; k < CUTS; ++k) b.slash(1.7f * anchor.scale, 2.4f, -1.2f + 0.48f * float(k), CHEST, t).yaw = 1.05f * float(k);
            b.burst(Element::Shadow, {0, CHEST * anchor.scale, 0}, 1.3f * anchor.scale, t);
            return;
        }
        case BodyFlourish::Clash: {
            Brush b{elementPalette(Element::Storm), anchor, out};
            b.stream(Element::Storm, by - anchor.pos + Vec3{0, CHEST * anchor.scale, 0}, {0, CHEST * anchor.scale, 0}, 0.35f, t);
            b.burst(Element::Storm, {0, CHEST * anchor.scale, 0}, 1.8f * anchor.scale, t);
            b.add(EffectKind::Shockwave, {}, 2.2f * anchor.scale, t).alpha = 0.85f;
            return;
        }
        case BodyFlourish::Ripple: {
            Brush b{elementPalette(Element::Water), anchor, out};
            b.stream(Element::Water, by - anchor.pos + Vec3{0, CHEST * anchor.scale, 0}, {0, CHEST * anchor.scale, 0}, 0.2f, t);
            b.burst(Element::Water, {0, CHEST * anchor.scale, 0}, 0.8f * anchor.scale, t).alpha = 0.8f;
            return;
        }
        case BodyFlourish::Undertow: {
            Brush b{elementPalette(Element::Water), anchor, out};
            b.add(EffectKind::Shockwave, {}, 5.0f, 1.0f - t).alpha = 0.9f;
            b.add(EffectKind::Shockwave, {}, 3.0f, t).alpha = 0.8f;
            b.burst(Element::Water, {0, CHEST * anchor.scale, 0}, 2.6f * anchor.scale, t);
            return;
        }
        case BodyFlourish::ThornStrike: {
            Brush b{elementPalette(Element::Nature), anchor, out};
            b.stream(Element::Nature, by - anchor.pos + Vec3{0, CHEST, 0}, {0, CHEST * anchor.scale, 0}, 0.16f, t);
            b.slash(0.9f * anchor.scale, 2.2f, 0.9f, CHEST, t).alpha = 0.9f;
            return;
        }
        case BodyFlourish::PetalGone: {
            Brush b{elementPalette(Element::Nature), anchor, out};
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, 0.8f * anchor.scale, t).alpha = 0.8f;
            return;
        }
        case BodyFlourish::PreyFull: {
            Brush b{elementPalette(Element::Wind), anchor, out};
            for (int k = 0; k < 4; ++k) b.slash(1.5f * anchor.scale, 2.6f, k % 2 ? 0.5f : -0.5f, CHEST * (0.5f + 0.3f * float(k)), t).yaw = 1.57f * float(k);
            b.burst(Element::Wind, {0, CHEST * anchor.scale, 0}, 1.7f * anchor.scale, t);
            b.add(EffectKind::Shockwave, {}, 2.2f * anchor.scale, t).alpha = 0.6f * (1.0f - t);
            return;
        }
        case BodyFlourish::ToxinSpent: {
            Brush b{elementPalette(Element::Nature), anchor, out};
            b.burst(Element::Nature, {0, 0.6f * anchor.scale, 0}, 1.1f * anchor.scale, t).alpha = 0.85f;
            return;
        }
        case BodyFlourish::Quaked: {
            Brush b{elementPalette(Element::Quake), anchor, out};
            b.add(EffectKind::GroundCrack, {}, 2.8f, t).alpha = 1.0f - t;
            b.add(EffectKind::Shockwave, {}, 2.8f, t).alpha = 0.7f * (1.0f - t);
            b.burst(Element::Quake, {0, CHEST * anchor.scale, 0}, 1.6f * anchor.scale, t);
            return;
        }
        case BodyFlourish::ShadeStrikes: {
            Brush b{elementPalette(Element::Shadow), anchor, out};
            b.slash(1.8f * anchor.scale, 2.8f, 0.5f, CHEST, t).alpha = 0.9f;
            b.slash(1.8f * anchor.scale, -2.8f, -0.5f, CHEST, t).yaw = anchor.yaw + PI;
            b.add(EffectKind::Shockwave, {}, 2.2f, t).alpha = 0.7f;
            return;
        }
        case BodyFlourish::ThreadSnaps: {
            Brush b{elementPalette(Element::Frost), anchor, out};
            b.burst(Element::Frost, {0, 0.8f * anchor.scale, 0}, 0.8f * anchor.scale, t);
            b.add(EffectKind::Shockwave, {}, 0.7f, t).alpha = 0.6f;
            return;
        }
        case BodyFlourish::BurntOut: {
            Brush b{elementPalette(Element::Fire), anchor, out};
            b.burst(Element::Fire, {0, CHEST * anchor.scale, 0}, 2.2f, t);
            b.add(EffectKind::Shockwave, {}, 3.0f, t).alpha = 0.9f;
            b.smoke(0.8f, t, elementColours(Element::Fire).tone, 4, 0.5f);
            return;
        }
        case BodyFlourish::TideReturned: {
            Brush b{elementPalette(Element::Water), anchor, out};
            EffectShape& swell = b.add(EffectKind::Orbit, {0, (0.15f + 1.5f * t) * anchor.scale, 0}, (0.85f - 0.35f * t) * anchor.scale, t);
            swell.span = float(Element::Water), swell.height = 0.3f * anchor.scale, swell.alpha = 1.0f - t * t, swell.yaw = 7.0f * t;
            b.burst(Element::Water, {0, CHEST * anchor.scale, 0}, 0.8f * anchor.scale, t).alpha = 0.7f;
            return;
        }
        case BodyFlourish::SporeJump: {
            Brush b{elementPalette(Element::Nature), anchor, out};
            b.stream(Element::Nature, by - anchor.pos, {0, CHEST * anchor.scale, 0}, 0.2f, t);
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, 0.55f * anchor.scale, t).alpha = 0.75f;
            return;
        }
        case BodyFlourish::MushroomEaten: {
            Brush b{elementPalette(Element::Nature), anchor, out};
            b.burst(Element::Nature, {0, CHEST * anchor.scale, 0}, 1.3f * anchor.scale, t);
            b.add(EffectKind::Shockwave, {0, 0.08f, 0}, 1.6f, t).alpha = 1.0f - t;
            return;
        }
        case BodyFlourish::Zephyr: {
            constexpr int BANDS = 4;
            Brush b{elementPalette(Element::Wind), anchor, out};
            const float spread = 1.0f - (1.0f - t) * (1.0f - t);
            for (int k = 0; k < BANDS; ++k) {
                EffectShape& gale = b.add(EffectKind::Orbit, {0, (0.25f + 0.4f * float(k)) * anchor.scale, 0}, 0.8f + (4.0f + 0.7f * float(k)) * spread, t);
                gale.span = float(Element::Wind), gale.height = 0.25f * anchor.scale, gale.alpha = 1.0f - t, gale.yaw = 9.0f * t + 1.6f * float(k), gale.seed = 0.29f * float(k);
            }
            b.add(EffectKind::Shockwave, {0, 0.1f, 0}, 6.0f, t).alpha = 0.8f * (1.0f - t);
            return;
        }
        case BodyFlourish::Ruptured: {
            Brush b{BLOOD, anchor, out};
            for (int k = 0; k < NOTCHES_TO_RUPTURE; ++k) b.slash(1.3f * anchor.scale, 2.6f, -1.0f + 0.5f * float(k), CHEST, t).alpha = 0.8f;
            b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 1.4f * anchor.scale, t).alpha = 0.9f;
            b.add(EffectKind::Shockwave, {}, 1.4f * anchor.scale, t).alpha = 0.7f;
            return;
        }
        case BodyFlourish::Collapsed: {
            Brush b{VENOM, anchor, out};
            return venomBurst(b, 1.8f * anchor.scale, t);
        }
        case BodyFlourish::Flashed: {
            constexpr int GHOSTS = 3;
            Brush b{LIGHTNING, anchor, out};
            const Vec3 chest{0, CHEST * anchor.scale, 0}, way = by - anchor.pos;
            lightning(b, way + chest, chest, t, 1);
            for (int k = 1; k <= GHOSTS; ++k) {
                EffectShape& ghost = b.add(EffectKind::Ghost, way * (float(k) / GHOSTS), 0.9f * anchor.scale, t);
                ghost.height = 1.88f * anchor.scale, ghost.span = 1.0f, ghost.alpha = 0.6f - 0.12f * float(k);
            }
            b.add(EffectKind::Star, chest, 0.9f, t).alpha = 0.8f;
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

void appendProjectileEffect(AbilityId id, Vec3 pos, float yaw, std::vector<EffectShape>& out, float thick) {
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{effectPalette(id), anchor, out};
    b.add(EffectKind::Orb, {}, 0.32f * thick, 0.2f);
    b.add(EffectKind::Streak, {}, 0.13f * thick, 0.1f).height = 1.45f * thick;
    if (thick > 1.2f) b.add(EffectKind::Star, {}, 0.55f * thick, 0.24f).alpha = 0.7f;
}

void appendChargeEffect(const SkillDef& def, float charge, float seconds, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr int RIBBONS = 3;
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    if (def.charge.spread < 1) {
        constexpr float DRAWN = 0.8f;
        const Vec3 muzzle = anchor.pos + ahead(anchor.yaw) * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
        const float half = chargedSkill(def, charge).halfAngle, glow = 0.7f + 0.3f * charge;
        for (const float side : {-1.0f, 1.0f}) appendBolt(out, muzzle, muzzle + ahead(anchor.yaw + side * half) * (DRAWN * def.radius), 0.36f + 0.24f * charge, 0.3f, glow, 0.5f + 0.27f * side);
    }
    if (def.radius <= 0 || def.charge.spread < 1) {
        const float full = charge >= 1 ? 0.5f + 0.5f * std::sin(seconds * 16.0f) : 0.0f;
        const Vec3 muzzle = ahead(anchor.yaw) * (MUZZLE_AHEAD * anchor.scale) + Vec3{0, MUZZLE_HEIGHT * anchor.scale, 0};
        b.add(EffectKind::Orb, muzzle, 0.1f + 0.24f * charge + 0.05f * full, 0.2f);
        b.add(EffectKind::Star, muzzle, 0.3f + 0.7f * charge + 0.25f * full, 0.25f).alpha = 0.35f + 0.5f * charge;
        for (int k = 0; k < 5; ++k) {
            const float own = 1.0f - std::fmod(seconds * (1.4f + charge) + 0.2f * float(k), 1.0f), turn = 2.4f * float(k) + seconds;
            const Vec3 side = rightSide(anchor.yaw) * std::cos(turn) + Vec3{0, std::sin(turn), 0};
            b.add(EffectKind::Orb, muzzle + side * (0.9f * own) + ahead(anchor.yaw) * (0.4f * own), 0.03f + 0.04f * charge, 0.2f).alpha = 0.9f * (1.0f - own);
        }
        return;
    }
    const float size = 1.0f + (def.charge.size - 1.0f) * charge, pulse = charge >= 1 ? 0.5f + 0.5f * std::sin(seconds * 16.0f) : 0.0f;
    b.add(b.seal, {}, def.halfAngle >= FULL_CIRCLE_CONE ? def.radius * size : 0.8f * size, STEADY_RUNE_AGE).alpha = 0.35f + 0.4f * charge;
    for (int k = 0; k < RIBBONS; ++k) {
        EffectShape& blade = b.slash(0.75f * size + 0.12f * float(k), 2.0f, 0.5f - 0.5f * float(k), CHEST, 0.34f);
        blade.yaw += seconds * (3.0f + 5.0f * charge) + 2.0f * PI * float(k) / float(RIBBONS);
        blade.alpha = (0.25f + 0.6f * charge) * (1.0f - 0.2f * float(k));
    }
    b.add(EffectKind::Orb, {0, CHEST * anchor.scale, 0}, 0.1f + 0.18f * charge + 0.06f * pulse, 0.2f).alpha = 0.6f + 0.3f * pulse;
    if (charge >= 1) b.add(EffectKind::Star, {0, CHEST * anchor.scale, 0}, 0.9f + 0.3f * pulse, 0.25f).alpha = 0.6f + 0.3f * pulse;
}

Vec3 aboveTheWay(Vec3 forward) { return normalize(Vec3{0, 1, 0} - forward * forward.y); }

void appendBladeWave(const SkillDef& def, Vec3 pos, float yaw, float width, float tilt, float metresLeft, std::vector<EffectShape>& out, float climb) {
    constexpr int CRESCENTS = 3;
    constexpr float CURVE = 1.55f, SWEEP = 2.3f, FULLY_DRAWN = 0.36f, FADE_METRES = 2.0f, SPACING = 0.3f;
    const Vec3 forward = normalize(Vec3{std::sin(yaw), climb, std::cos(yaw)}), above = aboveTheWay(forward);
    const float strength = std::clamp(metresLeft / FADE_METRES, 0.0f, 1.0f);
    EffectAnchor anchor;
    anchor.yaw = yaw;
    Brush b{AbilityVisualController::palette(def), anchor, out};
    for (int k = 0; k < CRESCENTS; ++k) {
        const float reach = width * CURVE * (1.0f - 0.16f * float(k));
        anchor.pos = pos - forward * (reach + SPACING * float(k));
        EffectShape& crescent = b.slash(reach, SWEEP, tilt, 0, FULLY_DRAWN + 0.05f * float(k));
        crescent.alpha = strength * (k == 0 ? 1.5f : 1.0f - 0.3f * float(k));
        crescent.seed = 0.17f * float(k), crescent.up = above;
    }
    anchor.pos = pos - forward * 0.2f;
    EffectShape& wake = b.add(EffectKind::Streak, {}, 0.09f, 0.1f);
    wake.height = 1.8f * width, wake.alpha = 0.8f * strength, wake.up = above;
}

void appendProjectileEffect(const SkillDef& def, int generation, Vec3 pos, float yaw, std::vector<EffectShape>& out, float thick, float climb) {
    constexpr float SMALL_WAVE = 0.55f, STEADY = 10.0f;
    if (def.waveRange > 0 || classOfAbility(def.look) == ClassId::Ronin) return appendBladeWave(def, pos, yaw, SMALL_WAVE, 0.0f, STEADY, out, climb);
    if (def.build.invested() == 0) return appendProjectileEffect(def.look, pos, yaw, out, thick);
    EffectAnchor anchor;
    anchor.pos = pos, anchor.yaw = yaw;
    Brush b{AbilityVisualController::palette(def), anchor, out, sealOfClass(classOfAbility(def.look))};
    const float size = (generation > 0 ? 0.6f : 1.0f) * visualScale(def) * thick;
    const ClassId cls = classOfAbility(def.look);
    const auto& theme = def.evolution.theme;
    b.add(EffectKind::Orb, {}, 0.25f * size, 0.2f);
    Brush wake{theme[0] >= THEME_MARKER_MIN ? AbilityVisualController::palette(def, 0) : b.palette, anchor, out, sealOfClass(classOfAbility(def.look))};
    wake.add(EffectKind::Streak, {}, 0.11f * size, 0.1f).height = (1.55f + 0.45f * theme[0]) * size;
    out.back().up = aboveTheWay(normalize(Vec3{std::sin(yaw), climb, std::cos(yaw)}));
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

int strongestDirection(const SkillDef& def) { return dominantTheme(def); }

Element abilityElement(const SkillDef& def, int direction) {
    constexpr int RONIN_STEAM = 0, RONIN_HEAT = 1;
    constexpr std::array<Element, FIRST_DIRECTIONS> KLINGE_PATHS{Element::Storm, Element::Nature, Element::Steam};
    const ClassId cls = classOfAbility(def.look);
    const int path = direction >= 0 ? direction : dominantTheme(def);
    if (path >= FIRST_DIRECTIONS) return elementalPath(cls, path);
    if (cls == ClassId::Bollwerk) return path == 0 ? Element::Quake : path == 2 ? Element::Holy : Element::Fire;
    if (cls == ClassId::Ronin && path == RONIN_STEAM) return Element::Steam;
    if (cls == ClassId::Ronin && path == RONIN_HEAT) return Element::Fire;
    if (cls == ClassId::Klinge && path >= 0) return KLINGE_PATHS[size_t(path)];
    if (cls == ClassId::Schuetze && path == RONIN_HEAT) return Element::Fire;
    if (cls == ClassId::Feldscher && path == BLOOD_PATH) return Element::Blood;
    if (cls == ClassId::Feldscher && path == HOLY_PATH) return Element::Radiant;
    if (cls == ClassId::Feldscher && path == TECH_PATH) return Element::Tech;
    return elementOf(cls);
}

Vec3 inkOf(const Actor& hero) {
    const SkillDef* ability = hero.cls == ClassId::Feldscher ? runningAbility(hero) : nullptr;
    const int path = ability ? strongestDirection(*ability) : -1;
    return path < 0 ? heroInk(hero.cls) : remedyPalette(path).tone;
}

float zoneReach(const AbilityZone& zone) { return zoneDef(abilityDef(zone.ability, zone.build), zone.part).reachAt(zone.time); }

Element zoneElement(const AbilityZone& zone) {
    const SkillDef& def = abilityDef(zone.ability, zone.build);
    return abilityElement(def, zone.part > 0 ? zoneDirection(def, zone.part) : -1);
}

}  // namespace game

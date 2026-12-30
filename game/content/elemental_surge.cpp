#include "game/content/elemental_surge.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "game/content/element_effects.hpp"

namespace game {
using namespace mm;

namespace {

constexpr float TURN = 6.2831853f;

float hashed(float value) {
    const float wild = std::sin(value * 127.1f) * 43758.5453f;
    return wild - std::floor(wild);
}

void strengthen(std::optional<ElementSurge>& best, Element element, float share) {
    if (!best || share > best->share) best = ElementSurge{element, share};
}

struct AuraBrush {
    const EffectAnchor& anchor;
    std::vector<EffectShape>& out;
    ElementColours colours;
    float share;

    EffectShape& add(EffectKind kind, Vec3 offset, float size, float age, float seed) {
        EffectShape shape;
        shape.kind = kind, shape.pos = anchor.pos + offset * anchor.scale, shape.size = size * anchor.scale;
        shape.yaw = anchor.yaw, shape.color = colours.tone, shape.accent = colours.light;
        shape.alpha = share, shape.age = age, shape.seed = seed;
        out.push_back(shape);
        return out.back();
    }
};

Vec3 onBody(float seed) {
    constexpr float LOWEST = 0.25f, HIGHEST = 1.4f, GIRTH = 0.3f;
    const float around = hashed(seed) * TURN;
    return {std::sin(around) * GIRTH, LOWEST + (HIGHEST - LOWEST) * hashed(seed + 3.1f), std::cos(around) * GIRTH};
}

void leapingArcs(AuraBrush& brush, float time) {
    constexpr int ARCS = 4;
    constexpr float LEAPS_PER_SECOND = 7.0f;
    for (int k = 0; k < ARCS; ++k) {
        const float beat = time * LEAPS_PER_SECOND + float(k) * 0.27f, leap = std::floor(beat) + float(k) * 31.0f;
        const Vec3 from = onBody(leap), way = onBody(leap + 17.0f) - from;
        const float far = std::max(length(way), 0.35f);
        EffectShape& arc = brush.add(EffectKind::Bolt, from, 0.3f, beat - std::floor(beat), hashed(leap + 5.0f));
        arc.up = length(way) > 0.05f ? way / length(way) : Vec3{0, 1, 0};
        arc.height = far * brush.anchor.scale, arc.span = 1;
    }
}

void lickingFlames(AuraBrush& brush, float time) {
    constexpr int TONGUES = 6;
    for (int k = 0; k < TONGUES; ++k) {
        const float around = TURN * (float(k) + 0.4f * hashed(float(k))) / TONGUES, sway = 0.04f * std::sin(time * 3.0f + float(k) * 2.0f);
        EffectShape& tongue = brush.add(EffectKind::Flame, {std::sin(around) * (0.36f + sway), 0.02f, std::cos(around) * (0.36f + sway)}, 0.26f, 0.4f, hashed(float(k) + 7.0f));
        tongue.height = (0.5f + 0.3f * hashed(float(k) + 11.0f)) * brush.anchor.scale;
    }
}

void rollingMist(AuraBrush& brush, float time, Vec3 tone, float share) {
    constexpr int CLOUDS = 5;
    constexpr float SECONDS = 1.9f;
    for (int k = 0; k < CLOUDS; ++k) {
        const float life = time / SECONDS + float(k) / CLOUDS, age = life - std::floor(life), own = std::floor(life) * 7.0f + float(k);
        const float around = hashed(own) * TURN, out = 0.15f + 0.75f * age;
        EffectShape& cloud = brush.add(EffectKind::Smoke, {std::sin(around) * out, 0.16f + 0.12f * age, std::cos(around) * out}, 0.34f + 0.4f * age, age, hashed(own + 1.0f));
        cloud.color = tone, cloud.accent = tone, cloud.span = 0, cloud.alpha = share * brush.share;
    }
}

void streamingRibbons(AuraBrush& brush, Element element, float time) {
    constexpr int RIBBONS = 3;
    constexpr float SECONDS = 1.3f;
    for (int k = 0; k < RIBBONS; ++k) {
        const float life = time / SECONDS + float(k) / RIBBONS, age = life - std::floor(life), own = std::floor(life) * 5.0f + float(k);
        EffectShape& ribbon = brush.add(EffectKind::Orbit, {0, 0.2f + 0.75f * age, 0}, 0.55f, age, hashed(own));
        ribbon.yaw = hashed(own + 2.0f) * TURN + time * 2.0f, ribbon.height = 0.22f * brush.anchor.scale, ribbon.span = float(element);
    }
}

}  // namespace

std::optional<Element> elementNamed(const std::string& name) {
    constexpr std::array<const char*, 13> NAMES{"blitz", "feuer", "natur", "schatten", "eis", "dampf", "beben", "heilig", "blut", "licht", "technik", "wind", "wasser"};
    const auto found = std::find_if(NAMES.begin(), NAMES.end(), [&](const char* own) { return name == own; });
    if (found == NAMES.end()) return std::nullopt;
    return Element(found - NAMES.begin());
}

std::optional<ElementSurge> surgeOf(const Actor& hero) {
    constexpr float ABILITY = 0.65f, ULTIMATE = 1.0f, SPIRIT_ARMOUR = 0.8f, GUARD = 0.55f, ICE_UNDERFOOT = 0.5f, CHARGED = 0.55f, OVERCLOCKED = 0.4f;
    std::optional<ElementSurge> best;
    if (hero.hp <= 0) return best;
    if (const int slot = hero.ability.slot; slot >= 0 && slot < SKILL_SLOTS) strengthen(best, abilityElement(skillOf(hero, slot)), slot == SKILL_SLOTS - 1 ? ULTIMATE : ABILITY);
    const SkillEffects& fx = hero.fx;
    if (fx.armorTime > 0 && fx.armorFrom != AbilityId::None) strengthen(best, abilityElement(abilityDef(fx.armorFrom, fx.armorBuild)), SPIRIT_ARMOUR);
    if (fx.wardSlot >= 0 && fx.wardSlot < SKILL_SLOTS) strengthen(best, abilityElement(skillOf(hero, fx.wardSlot)), GUARD);
    if (fx.glideTime > 0) strengthen(best, Element::Frost, ICE_UNDERFOOT);
    if (fx.surgeTime > 0) strengthen(best, Element::Storm, CHARGED);
    if (fx.clockTime > 0) strengthen(best, Element::Tech, OVERCLOCKED);
    return best;
}

void ElementalLens::advance(float dt, const std::optional<ElementSurge>& surge) {
    constexpr float CREEPS_IN = 1.4f, FADES = 0.6f, GIVES_WAY = 3.5f;
    const bool same = surge && surge->element == glass_.element && glass_.share > 0;
    if (surge && !same && glass_.share <= 0) {
        glass_.element = surge->element;
        glass_.seed = hashed(++surges_);
        glass_.share = std::min(surge->share, dt * CREEPS_IN);
        return;
    }
    if (same && glass_.share < surge->share) {
        glass_.share = std::min(surge->share, glass_.share + dt * CREEPS_IN);
        return;
    }
    const float least = same ? surge->share : 0.0f;
    glass_.share = std::max(least, glass_.share - dt * (surge && !same ? GIVES_WAY : FADES));
}

void appendElementalAura(const ElementalGlass& surge, float time, const EffectAnchor& anchor, std::vector<EffectShape>& out) {
    constexpr float LEAST = 0.05f;
    if (surge.share < LEAST) return;
    AuraBrush brush{anchor, out, elementColours(surge.element), std::min(surge.share * 1.2f, 1.0f)};
    switch (surge.element) {
        case Element::Storm:
        case Element::Tech: return leapingArcs(brush, time);
        case Element::Fire: return lickingFlames(brush, time);
        case Element::Frost: return rollingMist(brush, time, {0.72f, 0.86f, 0.98f}, 0.5f);
        case Element::Shadow: return rollingMist(brush, time, {0.03f, 0.02f, 0.05f}, 0.75f);
        case Element::Steam: return rollingMist(brush, time, {0.8f, 0.84f, 0.88f}, 0.4f);
        case Element::Quake: return rollingMist(brush, time, {0.42f, 0.33f, 0.24f}, 0.5f);
        default: return streamingRibbons(brush, surge.element, time);
    }
}

}  // namespace game

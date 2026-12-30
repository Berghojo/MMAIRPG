#include <array>
#include "game/content/element_effects.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {

constexpr float CHEST = 1.05f, BELOW_THE_FACE = 0.2f;
constexpr float SHOWS_REACH_FROM = 1.8f;
constexpr float BELONGS_TO_BODY = 1.6f;

Vec3 leaning(float around, float tilt) { return Vec3{std::sin(around), 0, std::cos(around)} * std::sin(tilt) + Vec3{0, std::cos(tilt), 0}; }

bool isSeal(EffectKind kind) { return kind == EffectKind::GroundRune || kind == EffectKind::MoonSeal; }
bool isFlatCircle(EffectKind kind, Element element) { return isSeal(kind) || (kind == EffectKind::GroundCrack && element != Element::Quake) || kind == EffectKind::Shockwave; }

void colour(EffectShape& shape, Element element) {
    shape.color = elementColours(element).tone;
    shape.accent = elementColours(element).light;
}

EffectShape ribbon(Element element, Vec3 centre, Vec3 axis, float radius, float band) {
    EffectShape s;
    s.kind = EffectKind::Orbit;
    s.pos = centre;
    s.up = axis;
    s.size = radius;
    s.height = band;
    s.span = float(element);
    colour(s, element);
    return s;
}

EffectShape burst(Element element, Vec3 at, float size, float age, float seed) {
    EffectShape s = ribbon(element, at, {0, 1, 0}, size, 0);
    s.kind = EffectKind::Element;
    s.age = age;
    s.seed = seed;
    return s;
}

struct Embodiment {
    std::vector<EffectShape>& shapes;
    Element element;
    const CircledBody& body;
    float seconds;

    void stream(const EffectShape& circle, EffectShape s, float turn, float alpha = 1, float seed = 0) {
        s.yaw = turn;
        s.age = circle.age;
        s.alpha = circle.alpha * alpha;
        s.seed = circle.seed + seed;
        shapes.push_back(s);
    }

    EffectShape closed(EffectShape s) const {
        s.span += CLOSED_RIBBON;
        return s;
    }

    Vec3 centreOf(const EffectShape& circle) const {
        const Vec3 way = circle.pos - body.feet;
        const bool own = std::hypot(way.x, way.z) < BELONGS_TO_BODY;
        return (own ? body.feet : circle.pos) + Vec3{0, CHEST * body.scale, 0};
    }

    void seal(const EffectShape& circle) {
        constexpr int RIBBONS = 3;
        constexpr float TILT[RIBBONS] = {0.16f, 0.42f, -0.34f}, TURN[RIBBONS] = {4.6f, 5.8f, 5.2f}, BAND[RIBBONS] = {0.17f, 0.13f, 0.1f}, SHARE[RIBBONS] = {1.0f, 0.86f, 0.74f};
        const float radius = std::clamp(circle.size * 0.5f, 0.8f, 1.4f) * body.scale;
        for (int k = 0; k < RIBBONS; ++k)
            stream(circle, ribbon(element, centreOf(circle) - Vec3{0, BELOW_THE_FACE * body.scale, 0}, leaning(circle.seed * 3.0f + float(k) * 2.1f, TILT[k]), radius * SHARE[k], BAND[k]), seconds * TURN[k] + float(k) * 2.1f, 1, float(k) * 0.41f);
        if (circle.size >= SHOWS_REACH_FROM)
            stream(circle, closed(ribbon(element, circle.pos + Vec3{0, 0.16f, 0}, {0, 1, 0}, circle.size, 0.16f)), seconds * 0.4f, 0.7f);
    }

    void wave(const EffectShape& circle) {
        const float left = 1.0f - std::clamp(circle.age, 0.0f, 1.0f), front = circle.size * (0.96f - 0.84f * left * left * left);
        stream(circle, closed(ribbon(element, circle.pos + Vec3{0, 0.25f, 0}, {0, 1, 0}, front, 0.12f + std::min(0.12f * circle.size, 0.42f) * left)), seconds * 1.5f);
    }

    void eruption(const EffectShape& circle) {
        stream(circle, ribbon(element, centreOf(circle), leaning(circle.seed * 5.0f, 0.2f), std::clamp(circle.size * 0.45f, 0.8f, 1.6f), 0.3f), seconds * 5.0f);
        shapes.push_back(burst(element, circle.pos + Vec3{0, 0.5f, 0}, std::clamp(circle.size * 0.8f, 0.8f, 2.4f), circle.age, circle.seed));
    }
};

}  // namespace

Element elementOf(ClassId cls) {
    switch (cls) {
        case ClassId::Schuetze: return Element::Storm;
        case ClassId::Bollwerk: return Element::Fire;
        case ClassId::Feldscher: return Element::Nature;
        case ClassId::Klinge: return Element::Shadow;
        case ClassId::Ronin:
        case ClassId::Count: break;
    }
    return Element::Frost;
}

Element elementalPath(ClassId cls, int direction) {
    static constexpr std::array<std::array<Element, EVOLUTION_DIRECTIONS - FIRST_DIRECTIONS>, size_t(ClassId::Count)> PATHS{{
        {Element::Storm, Element::Water, Element::Nature},
        {Element::Water, Element::Nature, Element::Wind},
        {Element::Shadow, Element::Frost, Element::Fire},
        {Element::Wind, Element::Nature, Element::Quake},
        {Element::Wind, Element::Shadow, Element::Nature},
    }};
    return PATHS[size_t(cls)][size_t(direction - FIRST_DIRECTIONS)];
}

ElementColours elementColours(Element element) {
    switch (element) {
        case Element::Storm: return {{0.08f, 0.34f, 1.0f}, {0.62f, 0.88f, 1.0f}};
        case Element::Fire: return {{1.0f, 0.12f, 0.004f}, {1.0f, 0.5f, 0.05f}};
        case Element::Nature: return {{0.05f, 0.5f, 0.16f}, {0.52f, 1.0f, 0.4f}};
        case Element::Shadow: return {{0.24f, 0.03f, 0.46f}, {0.78f, 0.3f, 1.0f}};
        case Element::Steam: return {{0.74f, 0.84f, 0.92f}, {0.96f, 0.99f, 1.0f}};
        case Element::Blood: return {{0.5f, 0.01f, 0.02f}, {1.0f, 0.2f, 0.18f}};
        case Element::Radiant: return {{1.0f, 0.72f, 0.26f}, {1.0f, 0.95f, 0.74f}};
        case Element::Tech: return {{0.05f, 0.5f, 0.72f}, {0.55f, 0.98f, 1.0f}};
        case Element::Quake: return {{0.5f, 0.3f, 0.15f}, {0.86f, 0.58f, 0.34f}};
        case Element::Holy: return {{1.0f, 0.8f, 0.38f}, {1.0f, 0.97f, 0.84f}};
        case Element::Wind: return {{0.34f, 0.74f, 0.7f}, {0.86f, 1.0f, 0.97f}};
        case Element::Water: return {{0.02f, 0.3f, 0.82f}, {0.5f, 0.86f, 1.0f}};
        case Element::Frost: break;
    }
    return {{0.08f, 0.4f, 0.95f}, {0.74f, 0.94f, 1.0f}};
}

void embodyCircles(std::vector<EffectShape>& shapes, size_t first, Element element, const CircledBody& body, float seconds) {
    const size_t drawn = shapes.size();
    int circles = 0;
    for (size_t i = first; i < drawn; ++i) {
        if (shapes[i].kind == EffectKind::Slash) colour(shapes[i], element);
        if (!isFlatCircle(shapes[i].kind, element) || circles >= MOST_EMBODIED_CIRCLES) continue;
        ++circles;
        const EffectShape circle = shapes[i];
        Embodiment work{shapes, element, body, seconds};
        if (isSeal(circle.kind)) work.seal(circle);
        else if (circle.kind == EffectKind::Shockwave) work.wave(circle);
        else work.eruption(circle);
    }
    shapes.erase(std::remove_if(shapes.begin() + std::ptrdiff_t(first), shapes.begin() + std::ptrdiff_t(drawn), [&](const EffectShape& s) { return isFlatCircle(s.kind, element); }),
                 shapes.begin() + std::ptrdiff_t(drawn));
}

void appendElementAura(std::vector<EffectShape>& shapes, Element element, const CircledBody& body, float seconds, float strength) {
    constexpr int RIBBONS = 2;
    constexpr float TURN = 6.5f, BOB = 2.4f, STANDING_AGE = 0.4f;
    for (int k = 0; k < RIBBONS; ++k) {
        const float phase = float(k) * PI, high = 0.95f + 0.45f * std::sin(seconds * BOB + phase);
        EffectShape s = ribbon(element, body.feet + Vec3{0, high * body.scale, 0}, leaning(seconds * 0.8f + phase, 0.28f), (0.72f - 0.1f * float(k)) * body.scale, 0.2f * body.scale);
        s.yaw = seconds * TURN + phase;
        s.age = STANDING_AGE;
        s.alpha = strength;
        s.seed = 0.37f * float(k);
        shapes.push_back(s);
    }
}

void appendElementBurst(std::vector<EffectShape>& shapes, Element element, Vec3 at, float strength, float seed, float age) {
    if (age < 0 || age >= ELEMENT_BURST_SECONDS) return;
    shapes.push_back(burst(element, at, 0.5f + 0.5f * strength, age / ELEMENT_BURST_SECONDS, seed));
}

}  // namespace game

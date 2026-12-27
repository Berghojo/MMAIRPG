#include "game/content/current_effects.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float TURN = 2 * PI;

float chance(float a, float b) {
    const float s = std::sin(a * 12.9898f + b * 78.233f) * 43758.5453f;
    return s - std::floor(s);
}

EffectShape& shape(std::vector<EffectShape>& out, EffectKind kind, Vec3 at, float size, float age) {
    EffectShape s;
    s.kind = kind, s.pos = at, s.size = size, s.age = age;
    s.color = CURRENT_TONE, s.accent = CURRENT_LIGHT;
    s.seed = chance(float(out.size() % 13), 3.0f);
    out.push_back(s);
    return out.back();
}
}  // namespace

EffectShape& appendBolt(std::vector<EffectShape>& out, Vec3 from, Vec3 to, float width, float age, float alpha, float seed) {
    const Vec3 way = to - from;
    const float metres = std::max(length(way), 0.05f);
    EffectShape& s = shape(out, EffectKind::Bolt, from, width, age);
    s.up = way * (1.0f / metres), s.height = metres, s.alpha = alpha, s.seed = seed;
    return s;
}

void appendBeam(std::vector<EffectShape>& out, Vec3 from, Vec3 to, float strength, float seconds) {
    constexpr int WINDS = 4;
    constexpr float CHANGES = 16.0f;
    constexpr Vec3 GOLD{1.0f, 0.5f, 0.12f}, WHITE{1.0f, 0.97f, 0.88f};
    const Vec3 way = to - from, along = normalize(way), side = normalize(Vec3{along.z, 0, -along.x}), up{0, 1, 0};
    const float metres = length(way), pulse = 1.0f + 0.14f * std::sin(seconds * 40.0f);
    if (metres < 0.2f) return;
    for (const auto& [width, alpha, tone] : {std::tuple{0.95f, 0.75f, GOLD}, std::tuple{0.5f, 1.0f, GOLD}}) {
        EffectShape& beam = appendBolt(out, from, to, width * strength * pulse, 0.1f, alpha, width);
        beam.span = 0, beam.color = tone, beam.accent = WHITE;
    }
    const float tick = std::floor(seconds * CHANGES);
    for (int k = 0; k < WINDS; ++k) {
        const float turn = seconds * 9.0f + TURN * float(k) / WINDS, a = float(k) / WINDS * metres, b = std::min(metres, a + 1.3f * metres / WINDS);
        const auto on = [&](float at, float angle) { return from + along * at + (side * std::cos(angle) + up * std::sin(angle)) * (0.42f * strength); };
        appendBolt(out, on(a, turn), on(b, turn + 2.2f), 0.34f * strength, 0.3f, 0.95f, chance(tick, float(k)));
    }
    for (const Vec3& end : {from, to}) {
        shape(out, EffectKind::Orb, end, 0.42f * strength * pulse, 0.2f).color = WHITE;
        shape(out, EffectKind::Star, end, 1.5f * strength * pulse, 0.25f).color = GOLD;
    }
}

void appendSkyBolt(std::vector<EffectShape>& out, Vec3 at, float size, float age) {
    constexpr float CLOUDS = 15.0f;
    const float t = age / SKY_BOLT_SECONDS;
    if (t < 0 || t >= 1) return;
    const float own = chance(at.x, at.z), flicker = t < 0.2f || std::fmod(age * 22.0f, 2.0f) < 1.3f ? 1.0f : 0.35f, left = (1.0f - t) * flicker;
    const Vec3 cloud = at + Vec3{2.4f * (own - 0.5f), CLOUDS, 2.0f * (chance(at.z, at.x) - 0.5f)}, knee = at + (cloud - at) * 0.45f + Vec3{0.8f * size * (own - 0.5f), 0, 0.5f * size};
    appendBolt(out, at, cloud, 0.75f * size, 0.3f, left, own);
    appendBolt(out, at, cloud, 0.45f * size, 0.3f, 0.8f * left, own + 0.37f);
    appendBolt(out, knee, knee + Vec3{(own > 0.5f ? 1.0f : -1.0f) * 2.2f * size, -3.0f, 1.4f * size}, 0.32f * size, 0.3f, 0.7f * left, own + 0.61f);
    if (size > 2) {
        for (int k = 0; k < 4; ++k) {
            const float turn = TURN * (float(k) / 4 + own);
            appendBolt(out, at + Vec3{0, 0.4f, 0}, at + Vec3{std::sin(turn) * 2.4f * size, 0.3f, std::cos(turn) * 2.4f * size}, 0.3f * size, 0.3f, left, own + 0.17f * float(k));
        }
        EffectShape& dome = shape(out, EffectKind::Dome, at, 2.2f * size * (0.35f + 0.65f * std::min(1.0f, 3 * t)), t);
        dome.height = 1.1f * size, dome.alpha = 0.7f;
    }
    shape(out, EffectKind::Shockwave, at, 1.5f * size, t).alpha = 0.9f;
    shape(out, EffectKind::Star, at + Vec3{0, 0.5f, 0}, 1.0f * size, t).alpha = 0.95f;
}

void appendCrackle(std::vector<EffectShape>& out, Vec3 feet, float scale, float seconds, float alpha) {
    constexpr int ARCS = 3;
    constexpr float CHANGES = 9.0f;
    for (int k = 0; k < ARCS; ++k) {
        const float tick = std::floor(seconds * CHANGES + float(k) / ARCS), a = TURN * chance(tick, float(k)), b = a + 1.2f + 2.6f * chance(tick, float(k) + 5.0f);
        const auto on = [&](float angle, float height) { return feet + Vec3{std::sin(angle) * 0.46f, 0.15f + 1.65f * height, std::cos(angle) * 0.46f} * scale; };
        appendBolt(out, on(a, chance(tick, float(k) + 9.0f)), on(b, chance(tick, float(k) + 13.0f)), 0.26f * scale, 0.3f, alpha, chance(tick, 2.0f));
    }
    EffectShape& glow = shape(out, EffectKind::Orb, feet + Vec3{0, 1.05f * scale, 0}, 0.75f * scale, 0.4f);
    glow.alpha = 0.22f * alpha;
}

void appendRopeCurrent(std::vector<EffectShape>& out, Vec3 from, Vec3 to, float seconds) {
    appendBolt(out, from, to, 0.34f, 0.3f, 0.95f, 0.13f);
    const Vec3 way = to - from;
    for (int k = 0; k < 2; ++k) {
        const float along = std::fmod(seconds * 1.7f + 0.5f * float(k), 1.0f);
        shape(out, EffectKind::Star, from + way * along, 0.32f, 0.3f).alpha = 0.8f;
    }
}

void appendStormClouds(std::vector<EffectShape>& out, Vec3 middle, float reach, float seconds, float shown) {
    constexpr int PUFFS = 11;
    constexpr float HEIGHT = 11.0f;
    for (int k = 0; k < PUFFS; ++k) {
        const float turn = 2.4f * float(k) + 0.12f * seconds, out_ = reach * 0.85f * std::sqrt((float(k) + 0.5f) / PUFFS);
        const bool lit = chance(std::floor(seconds * 9.0f), float(k)) > 0.86f;
        EffectShape& puff = shape(out, EffectKind::Smoke, middle + Vec3{std::sin(turn) * out_, HEIGHT + 0.7f * std::sin(float(k) * 1.7f + 0.8f * seconds), std::cos(turn) * out_}, 0.42f * reach, 0.35f);
        puff.color = lit ? Vec3{0.75f, 0.95f, 1.5f} : Vec3{0.1f, 0.12f, 0.17f}, puff.alpha = 0.85f * shown, puff.seed = 0.31f * float(k);
    }
    const float tick = std::floor(seconds * 6.0f), a = TURN * chance(tick, 1.0f), b = a + 1.5f + 2.0f * chance(tick, 4.0f);
    appendBolt(out, middle + Vec3{std::sin(a) * reach * 0.7f, HEIGHT - 0.6f, std::cos(a) * reach * 0.7f}, middle + Vec3{std::sin(b) * reach * 0.7f, HEIGHT - 0.9f, std::cos(b) * reach * 0.7f}, 0.7f, 0.3f, 0.8f * shown, chance(tick, 8.0f));
}

void appendChargedField(std::vector<EffectShape>& out, Vec3 middle, float reach, float seconds, float shown, bool fenced, float closing) {
    constexpr float POST_METRES = 2.0f, FENCE_HEIGHT = 3.0f, CHANGES = 7.0f;
    const int posts = std::clamp(int(TURN * reach / POST_METRES), 6, 26);
    const auto on = [&](float index, float height) {
        const float turn = TURN * index / float(posts) + 0.25f * seconds * (1.0f + 6.0f * closing);
        return middle + Vec3{std::sin(turn) * reach, height, std::cos(turn) * reach};
    };
    for (int k = 0; k < posts; ++k) {
        const float index = float(k), tick = std::floor(seconds * CHANGES + chance(index, 1.0f)), own = chance(tick, index);
        appendBolt(out, on(index, 0.12f), on(index + 1, 0.12f), 0.6f, 0.3f, shown, own);
        if (!fenced) continue;
        const float low = 0.7f + 0.5f * own, high = FENCE_HEIGHT * (0.75f + 0.25f * chance(index, tick));
        appendBolt(out, on(index, low), on(index + 1, low + 0.4f * (chance(tick, index + 3.0f) - 0.5f)), 0.55f, 0.3f, 0.9f * shown, own + 0.3f);
        appendBolt(out, on(index, 0.05f), on(index + 1.6f * (own - 0.5f), high), 0.8f, 0.3f, shown, own + 0.6f);
        appendBolt(out, on(index, high), on(index + 1, FENCE_HEIGHT * (0.75f + 0.25f * chance(std::fmod(index + 1, float(posts)), tick))), 0.3f, 0.3f, 0.6f * shown, own + 0.8f);
    }
    const int streams = 5 + int(4 * closing);
    for (int k = 0; k < streams; ++k) {
        const float tick = std::floor(seconds * 3.5f + float(k) / float(streams)), a = TURN * chance(tick, float(k)), b = a + 0.7f + 1.2f * chance(float(k), tick);
        const float from = reach * (0.45f + 0.5f * chance(tick, float(k) + 4.0f)), to = closing > 0 ? 0.0f : reach * 0.5f * chance(tick, float(k) + 7.0f);
        appendBolt(out, middle + Vec3{std::sin(a) * from, 0.1f, std::cos(a) * from}, middle + Vec3{std::sin(b) * to, 0.1f + 1.2f * closing, std::cos(b) * to}, 0.3f + 0.4f * closing, 0.3f, 0.6f * shown, chance(tick, 11.0f));
    }
    EffectShape& pulse = shape(out, EffectKind::Shockwave, middle, reach, std::fmod(seconds * 0.7f, 1.0f));
    pulse.alpha = 0.4f * shown * (1.0f - closing);
    if (closing > 0) shape(out, EffectKind::Orb, middle + Vec3{0, 1.2f, 0}, 0.5f + 1.6f * closing, 0.4f).alpha = 0.8f * closing;
}

Vec3 cageCorner(Vec3 middle, float reach, float seconds, int index) {
    constexpr float LEANS_IN = 0.86f, TURNS = 0.18f;
    const float turn = TURN * float(index) / CAGE_DRONES + TURNS * seconds;
    return middle + Vec3{std::sin(turn) * reach * LEANS_IN, CAGE_HEIGHT, std::cos(turn) * reach * LEANS_IN};
}

void appendCage(std::vector<EffectShape>& out, Vec3 middle, float reach, float seconds, float shown, bool live) {
    constexpr Vec3 GOLD{1.0f, 0.5f, 0.12f}, WHITE{1.0f, 0.95f, 0.82f};
    constexpr float CHANGES = 9.0f;
    const auto bar = [&](Vec3 from, Vec3 to, float width, float alpha, float seed) {
        EffectShape& b = appendBolt(out, from, to, width, 0.1f, alpha * shown, seed);
        b.span = 0, b.color = GOLD, b.accent = WHITE;
    };
    const float tick = std::floor(seconds * CHANGES);
    for (int k = 0; k < CAGE_DRONES; ++k) {
        const Vec3 top = cageCorner(middle, reach, seconds, k), next = cageCorner(middle, reach, seconds, k + 1);
        const auto foot = [&](Vec3 at) { return Vec3{middle.x + (at.x - middle.x) / 0.86f, middle.y + 0.05f, middle.z + (at.z - middle.z) / 0.86f}; };
        const Vec3 low = foot(top), lowNext = foot(next);
        const auto on = [&](Vec3 from, Vec3 to, float share) { return from + (to - from) * share; };
        bar(low, top, 0.24f, 1.0f, float(k));
        bar(top, next, 0.16f, 0.85f, float(k) + 0.3f);
        bar(on(low, top, 0.42f), on(lowNext, next, 0.42f), 0.14f, 0.55f, float(k) + 0.6f);
        shape(out, EffectKind::Star, low, 0.5f, 0.3f).color = GOLD;
        if (!live) continue;
        const float own = chance(tick, float(k));
        appendBolt(out, on(low, top, own), on(lowNext, next, chance(float(k), tick)), 0.7f, 0.3f, shown, own);
        appendBolt(out, on(low, top, 0.1f + 0.3f * own), on(lowNext, next, 0.9f - 0.3f * own), 0.5f, 0.3f, 0.8f * shown, own + 0.5f);
    }
    EffectShape& ring = shape(out, EffectKind::Shockwave, middle, reach, std::min(0.9f, seconds * 1.6f));
    ring.color = GOLD, ring.alpha = seconds < 0.55f ? 0.8f : 0.0f;
}

void appendClash(std::vector<EffectShape>& out, Vec3 at, float age) {
    const float t = age / SKY_BOLT_SECONDS;
    if (t < 0 || t >= 1) return;
    const Vec3 middle = at + Vec3{0, 1.1f, 0};
    for (int k = 0; k < 6; ++k) {
        const float turn = TURN * float(k) / 6 + 0.7f * chance(at.x, float(k)), rise = chance(float(k), at.z) - 0.35f;
        appendBolt(out, middle, middle + Vec3{std::sin(turn), rise, std::cos(turn)} * (1.1f + 2.2f * std::min(1.0f, 3 * t)), 0.4f, 0.3f, 1.0f - t, 0.13f * float(k));
    }
    shape(out, EffectKind::Star, middle, 1.9f, t).alpha = 1.0f;
    shape(out, EffectKind::Shockwave, at, 2.6f, t).alpha = 0.9f;
}

}  // namespace game

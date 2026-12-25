#include "game/content/skill_icons.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "engine/core/vecmath.hpp"

namespace game {
using mm::PI;
using mm::Vec2;
using mm::Vec3;

namespace {

// ---------------------------------------------------------------------------- 2D signed distances (icon space:
// [-1, 1]^2, y up; negative inside)

Vec3 rgb(int r, int g, int b) { return {float(r) / 255.0f, float(g) / 255.0f, float(b) / 255.0f}; }
Vec2 rot(Vec2 p, float a) { return {p.x * std::cos(a) - p.y * std::sin(a), p.x * std::sin(a) + p.y * std::cos(a)}; }
Vec2 dir(float a) { return {std::cos(a), std::sin(a)}; }

float circle(Vec2 p, Vec2 c, float r) { return mm::length(p - c) - r; }
float ring(Vec2 p, Vec2 c, float r, float w) { return std::abs(mm::length(p - c) - r) - w; }
float seg(Vec2 p, Vec2 a, Vec2 b, float r) {
    const Vec2 pa = p - a, ba = b - a;
    const float h = std::clamp(mm::dot(pa, ba) / std::max(1e-9f, mm::dot(ba, ba)), 0.0f, 1.0f);
    return mm::length(pa - ba * h) - r;
}
/** Box with half extents (hx, hy) around c, turned by `ang`, corners rounded by `round`. */
float box(Vec2 p, Vec2 c, float hx, float hy, float ang = 0, float round = 0) {
    const Vec2 q0 = rot(p - c, -ang);
    const Vec2 q{std::abs(q0.x) - hx + round, std::abs(q0.y) - hy + round};
    return mm::length(Vec2{std::max(q.x, 0.0f), std::max(q.y, 0.0f)}) + std::min(std::max(q.x, q.y), 0.0f) - round;
}
/** Closed polygon (any winding). */
float poly(Vec2 p, const Vec2* v, int n) {
    float d = mm::dot(p - v[0], p - v[0]), s = 1;
    for (int i = 0, j = n - 1; i < n; j = i, ++i) {
        const Vec2 e = v[j] - v[i], w = p - v[i];
        const Vec2 b = w - e * std::clamp(mm::dot(w, e) / std::max(1e-9f, mm::dot(e, e)), 0.0f, 1.0f);
        d = std::min(d, mm::dot(b, b));
        const bool c1 = p.y >= v[i].y, c2 = p.y < v[j].y, c3 = e.x * w.y > e.y * w.x;
        if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) s = -s;
    }
    return s * std::sqrt(d);
}
float poly(Vec2 p, std::initializer_list<Vec2> v) { return poly(p, v.begin(), int(v.size())); }
/** Ring from angle a0 counter-clockwise by `span` (radians, 0 = +x), round caps. */
float arc(Vec2 p, Vec2 c, float r, float w, float a0, float span) {
    const Vec2 q = p - c;
    float t = std::atan2(q.y, q.x) - a0;
    t -= 2 * PI * std::floor(t / (2 * PI));
    if (t <= span) return std::abs(mm::length(q) - r) - w;
    return std::min(mm::length(q - dir(a0) * r), mm::length(q - dir(a0 + span) * r)) - w;
}
float star(Vec2 p, Vec2 c, float ro, float ri, int n, float ang = PI / 2) {
    Vec2 v[32];
    for (int i = 0; i < 2 * n; ++i) v[i] = c + dir(ang + PI * float(i) / float(n)) * (i % 2 ? ri : ro);
    return poly(p, v, 2 * n);
}
/** Triangle arrow head with its tip at `tip`, pointing along angle `a`. */

// ---------------------------------------------------------------------------- painter

class Painter {
public:
    explicit Painter(int n) : n_(n), px_(size_t(n) * size_t(n)), alpha_(size_t(n) * size_t(n), 0.0f) {}

    Vec2 at(int x, int y) const { return {(float(x) + 0.5f) / float(n_) * 2 - 1, 1 - (float(y) + 0.5f) / float(n_) * 2}; }
    float cov(float d) const { return std::clamp(0.5f - d * float(n_) * 0.5f, 0.0f, 1.0f); }

    /** Fills a shape with a dark outline under it and a soft top-light gradient. */
    template <class F>
    void fill(F&& sd, Vec3 col, float outline = 0.045f, float shade = 0.35f) {
        const Vec3 ink = rgb(14, 10, 8);
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const Vec2 p = at(x, y);
                const float d = sd(p);
                if (d > outline + 0.1f) continue;
                Vec3& c = px_[size_t(y * n_ + x)];
                if (outline > 0) c = mix(c, ink, cov(d - outline) * 0.92f);
                const float lit = 1.0f - shade * 0.5f + shade * (p.y * 0.5f + 0.5f);
                c = mix(c, col * lit, cov(d));
            }
    }
    /** Additive halo around a shape. */
    template <class F>
    void glow(F&& sd, Vec3 col, float width, float strength) {
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const float d = std::max(0.0f, sd(at(x, y)));
                const float k = strength * std::exp(-d / width);
                Vec3& c = px_[size_t(y * n_ + x)];
                c = {std::min(1.0f, c.x + col.x * k), std::min(1.0f, c.y + col.y * k), std::min(1.0f, c.z + col.z * k)};
            }
    }
    /** The class ground: radial light in the middle, a faint gear ring behind the symbol. */
    void ground(Vec3 inner, Vec3 outer) {
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const Vec2 p = at(x, y);
                const float r = std::clamp(mm::length(p - Vec2{-0.15f, 0.2f}) / 1.25f, 0.0f, 1.0f);
                Vec3 c = mix(inner, outer, r * r * (3 - 2 * r));
                const float a = std::atan2(p.y, p.x), l = mm::length(p);
                const float teeth = std::abs(l - 0.74f - 0.06f * (std::fmod(a * 12 / (2 * PI) + 12, 1.0f) < 0.5f ? 1.0f : 0.0f)) - 0.035f;
                c = mix(c, outer * 0.55f, cov(teeth) * 0.35f);
                px_[size_t(y * n_ + x)] = c;
            }
    }
    /** Rounded brass frame (lit from the top left); outside of it the cell is transparent. */
    void frame(Vec3 brass) {
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const Vec2 p = at(x, y);
                const float d = box(p, {0, 0}, 0.97f, 0.97f, 0, 0.17f);
                Vec3& c = px_[size_t(y * n_ + x)];
                const float bevel = std::clamp(0.5f + (p.y - p.x) * 0.45f, 0.0f, 1.0f);
                c = mix(c, rgb(10, 8, 6), cov(-d - 0.12f) * 0.0f + (1 - cov(d + 0.115f)) * cov(-(d + 0.095f)) * 0.9f);  // inner groove
                c = mix(c, brass * (0.55f + 0.75f * bevel), 1 - cov(d + 0.095f));
                c = mix(c, rgb(12, 9, 6), (1 - cov(d + 0.018f)));  // dark rim
                alpha_[size_t(y * n_ + x)] = cov(d);
            }
    }
    void write(std::vector<uint8_t>& rgba, int stride, int ox, int oy) const {
        for (int y = 0; y < n_; ++y)
            for (int x = 0; x < n_; ++x) {
                const Vec3 c = px_[size_t(y * n_ + x)];
                uint8_t* o = &rgba[(size_t(oy + y) * size_t(stride) + size_t(ox + x)) * 4];
                o[0] = uint8_t(std::lround(std::clamp(c.x, 0.0f, 1.0f) * 255));
                o[1] = uint8_t(std::lround(std::clamp(c.y, 0.0f, 1.0f) * 255));
                o[2] = uint8_t(std::lround(std::clamp(c.z, 0.0f, 1.0f) * 255));
                o[3] = uint8_t(std::lround(std::clamp(alpha_[size_t(y * n_ + x)], 0.0f, 1.0f) * 255));
            }
    }

private:
    static Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }
    int n_;
    std::vector<Vec3> px_;
    std::vector<float> alpha_;
};

/** Dark ground behind the luminous emblem, tinted in the light of the class. */
Vec3 groundTint(ClassId c) {
    switch (c) {
        case ClassId::Bollwerk: return rgb(74, 48, 20);
        case ClassId::Feldscher: return rgb(16, 66, 48);
        case ClassId::Klinge: return rgb(52, 22, 84);
        case ClassId::Ronin: return rgb(34, 42, 62);
        default: return rgb(18, 48, 86);
    }
}

const Vec3 GROUND_EDGE = rgb(10, 11, 16), BRASS = rgb(214, 162, 72);
const Vec3 GOLD = rgb(255, 208, 104), GOLD_LIGHT = rgb(255, 240, 186), TEAL = rgb(96, 240, 170), TEAL_LIGHT = rgb(218, 255, 226), VIOLET = rgb(176, 92, 255),
           VIOLET_LIGHT = rgb(238, 212, 255), CRIMSON = rgb(255, 56, 84), AZURE = rgb(74, 176, 255), AZURE_LIGHT = rgb(214, 242, 255), STEEL_BLUE = rgb(112, 160, 214), MOON = rgb(226, 236, 250), INK_BLUE = rgb(30, 44, 74), RUST = rgb(224, 110, 62);

/** A luminous emblem: dark outline, solid colour, halo in the class light. */
template <class F>
void emblem(Painter& P, F&& sd, Vec3 col, Vec3 halo) {
    P.glow(sd, halo, 0.09f, 0.45f);
    P.fill(sd, col, 0.045f);
}

float gearRing(Vec2 p, Vec2 c, float r, float width, int teeth) {
    const Vec2 q = p - c;
    const float angle = std::atan2(q.y, q.x), around = std::abs(std::fmod(angle / (2 * PI) * float(teeth) + 2.0f * float(teeth), 1.0f) - 0.5f);
    const float tooth = std::clamp((0.27f - around) * 9.0f, 0.0f, 1.0f) * 0.075f;
    return std::max(mm::length(q) - r - width - tooth, r - width - mm::length(q));
}
float plus(Vec2 p, Vec2 c, float s) { return std::min(box(p, c, 0.3f * s, 0.1f * s), box(p, c, 0.1f * s, 0.3f * s)); }
float shield(Vec2 p, Vec2 c, float s) {
    const Vec2 q = (p - c) * (1.0f / s);
    return poly(q, {{0, 0.5f}, {0.4f, 0.36f}, {0.38f, -0.06f}, {0.24f, -0.34f}, {0, -0.54f}, {-0.24f, -0.34f}, {-0.38f, -0.06f}, {-0.4f, 0.36f}}) * s;
}
float shard(Vec2 p, Vec2 foot, float ang, float length, float width) {
    const Vec2 q = rot(p - foot, PI / 2 - ang);
    return poly(q, {{0, 0}, {width, length * 0.55f}, {0, length}, {-width, length * 0.55f}});
}
float ellipse(Vec2 p, Vec2 c, float rx, float ry, float w) {
    const Vec2 q{(p.x - c.x) / rx, (p.y - c.y) / ry};
    return (std::abs(mm::length(q) - 1) - w) * std::min(rx, ry);
}
/** Curved blade from `hilt` along `ang`; `bend` bows it to one side. */
float sabre(Vec2 p, Vec2 hilt, float ang, float length, float bend) {
    const Vec2 q = rot(p - hilt, -ang);
    const float along = std::clamp(q.x / length, 0.0f, 1.0f);
    const float width = 0.085f * std::sqrt(std::max(0.0f, 1.0f - along)) + 0.008f;
    return std::max(std::abs(q.y - bend * along * (1 - along) * 4) - width, std::max(-q.x, q.x - length));
}

void paintBollwerk(Painter& P, int slot) {
    if (slot == 0 || slot == 2 || slot == 4) emblem(P, [](Vec2 p) { return gearRing(p, {0, 0}, 0.66f, 0.05f, 12); }, GOLD * 0.8f, GOLD * 0.4f);
    switch (slot) {
        case 0:
            emblem(P, [](Vec2 p) { return seg(p, {-0.5f, -0.52f}, {0.08f, 0.1f}, 0.07f); }, GOLD, GOLD);
            emblem(P, [](Vec2 p) { return box(p, {0.16f, 0.2f}, 0.36f, 0.19f, -PI / 4, 0.04f); }, GOLD_LIGHT, GOLD);
            P.fill([](Vec2 p) { return std::min(box(p, {-0.03f, 0.39f}, 0.05f, 0.22f, -PI / 4), box(p, {0.35f, 0.01f}, 0.05f, 0.22f, -PI / 4)); }, GOLD, 0.03f);
            break;
        case 1:
            emblem(P, [](Vec2 p) { return shield(p, {0, 0}, 1.45f); }, GOLD * 0.72f, GOLD);
            P.fill([](Vec2 p) { return shield(p, {0, 0.01f}, 1.12f); }, rgb(74, 46, 18), 0.03f);
            P.fill([](Vec2 p) { return std::max(shield(p, {0, 0.01f}, 1.04f), -std::min(std::abs(p.x), std::abs(p.y - 0.06f)) + 0.035f); }, GOLD, 0.0f);
            P.fill([](Vec2 p) { return star(p, {0, 0.06f}, 0.24f, 0.09f, 4); }, GOLD_LIGHT, 0.04f);
            break;
        case 2:
            emblem(P, [](Vec2 p) { return std::min({circle(p, {0.3f, 0.0f}, 0.26f), seg(p, {0.02f, 0.14f}, {-0.62f, 0.2f}, 0.06f), seg(p, {0.02f, 0.0f}, {-0.78f, -0.02f}, 0.075f), seg(p, {0.05f, -0.16f}, {-0.6f, -0.24f}, 0.06f)}); }, GOLD, GOLD);
            P.fill([](Vec2 p) { return circle(p, {0.33f, 0.02f}, 0.15f); }, GOLD_LIGHT, 0.03f);
            break;
        case 3:
            emblem(P, [](Vec2 p) { return ellipse(p, {0, -0.52f}, 0.76f, 0.2f, 0.12f); }, GOLD * 0.7f, GOLD * 0.6f);
            emblem(P, [](Vec2 p) { return std::min({shard(p, {-0.16f, -0.52f}, 2.35f, 0.85f, 0.12f), shard(p, {0.16f, -0.52f}, PI - 2.35f, 0.85f, 0.12f)}); }, GOLD * 0.85f, GOLD);
            emblem(P, [](Vec2 p) { return shard(p, {0, -0.58f}, PI / 2, 1.35f, 0.19f); }, GOLD_LIGHT, GOLD);
            P.fill([](Vec2 p) { return poly(p, {{0, -0.56f}, {0.18f, 0.16f}, {0, 0.75f}}); }, GOLD * 0.82f, 0.0f, 0.2f);
            break;
        default:
            emblem(P, [](Vec2 p) { return ellipse(p, {0, -0.42f}, 0.72f, 0.18f, 0.13f); }, GOLD, GOLD);
            emblem(P, [](Vec2 p) {
                const float battlements = std::min({box(p, {-0.23f, 0.42f}, 0.075f, 0.1f), box(p, {0, 0.42f}, 0.075f, 0.1f), box(p, {0.23f, 0.42f}, 0.075f, 0.1f)});
                return std::min({battlements, box(p, {0, 0.26f}, 0.305f, 0.09f), poly(p, {{-0.22f, 0.2f}, {0.22f, 0.2f}, {0.3f, -0.42f}, {-0.3f, -0.42f}})});
            }, GOLD_LIGHT, GOLD);
            P.fill([](Vec2 p) { return std::min(circle(p, {0, -0.22f}, 0.09f), box(p, {0, -0.33f}, 0.09f, 0.1f)); }, rgb(80, 46, 14), 0.0f);
            break;
    }
}

void paintFeldscher(Painter& P, int slot) {
    if (slot != 3) emblem(P, [](Vec2 p) { return gearRing(p, {0, 0}, 0.68f, 0.045f, 14); }, GOLD * 0.75f, TEAL * 0.35f);
    switch (slot) {
        case 0:
            emblem(P, [](Vec2 p) { return ring(p, {0, 0}, 0.5f, 0.022f); }, TEAL, TEAL);
            emblem(P, [](Vec2 p) { return plus(p, {0, 0}, 1.15f); }, TEAL_LIGHT, TEAL);
            break;
        case 1:
            emblem(P, [](Vec2 p) { return std::min(circle(p, {0, -0.14f}, 0.32f), box(p, {0, 0.26f}, 0.12f, 0.17f)); }, rgb(196, 236, 224), TEAL);
            P.fill([](Vec2 p) { return std::max(circle(p, {0, -0.14f}, 0.26f), p.y + 0.06f - 0.03f * std::sin(p.x * 14)); }, TEAL, 0.0f);
            P.fill([](Vec2 p) { return box(p, {0, 0.46f}, 0.16f, 0.055f, 0, 0.02f); }, GOLD, 0.035f);
            P.fill([](Vec2 p) { return plus(p, {0, -0.17f}, 0.5f); }, TEAL_LIGHT, 0.03f);
            break;
        case 2:
            emblem(P, [](Vec2 p) { return box(p, {0, -0.06f}, 0.24f, 0.32f, 0, 0.05f); }, rgb(58, 190, 122), TEAL);
            P.fill([](Vec2 p) { return std::min({poly(p, {{-0.36f, 0.26f}, {0.36f, 0.26f}, {0.12f, 0.5f}, {-0.12f, 0.5f}}), box(p, {0, -0.42f}, 0.38f, 0.07f, 0, 0.02f), box(p, {-0.27f, -0.08f}, 0.035f, 0.32f), box(p, {0.27f, -0.08f}, 0.035f, 0.32f), ring(p, {0, 0.58f}, 0.07f, 0.025f)}); }, GOLD, 0.04f);
            P.fill([](Vec2 p) { return plus(p, {0, -0.06f}, 0.62f); }, TEAL_LIGHT, 0.03f);
            break;
        case 3:
            emblem(P, [](Vec2 p) { return shield(p, {0, 0}, 1.5f); }, GOLD * 0.85f, TEAL);
            P.fill([](Vec2 p) { return shield(p, {0, 0.01f}, 1.18f); }, rgb(20, 82, 66), 0.03f);
            emblem(P, [](Vec2 p) { return plus(p, {0, 0.03f}, 1.05f); }, TEAL_LIGHT, TEAL);
            break;
        default:
            emblem(P, [](Vec2 p) {
                float ticks = 1e9f;
                for (int k = 0; k < 12; ++k) ticks = std::min(ticks, seg(p, dir(float(k) * PI / 6) * 0.44f, dir(float(k) * PI / 6) * 0.54f, 0.02f));
                return ticks;
            }, GOLD_LIGHT, TEAL);
            emblem(P, [](Vec2 p) { return std::min(plus(p, {0, 0}, 0.75f), arc(p, {0, 0}, 0.34f, 0.025f, 0.4f, 4.9f)); }, TEAL_LIGHT, TEAL);
            break;
    }
}

void paintKlinge(Painter& P, int slot) {
    switch (slot) {
        case 0:
            for (const float side : {-1.0f, 1.0f}) {
                emblem(P, [&](Vec2 p) { return sabre({p.x * side, p.y}, {-0.62f, -0.6f}, PI / 4, 1.75f, 0.13f); }, side < 0 ? VIOLET : VIOLET_LIGHT, VIOLET);
                P.fill([&](Vec2 p) { return seg({p.x * side, p.y}, {-0.58f, -0.34f}, {-0.36f, -0.56f}, 0.035f); }, VIOLET_LIGHT, 0.03f);
            }
            emblem(P, [](Vec2 p) { return std::min(star(p, {0, 0.66f}, 0.16f, 0.04f, 4), star(p, {0, -0.66f}, 0.16f, 0.04f, 4)); }, VIOLET_LIGHT, VIOLET);
            break;
        case 1:
            emblem(P, [](Vec2 p) { return std::min({seg(p, {-0.04f, 0.3f}, {-0.76f, 0.44f}, 0.045f), seg(p, {-0.1f, 0.08f}, {-0.84f, 0.12f}, 0.04f), seg(p, {-0.16f, -0.16f}, {-0.72f, -0.18f}, 0.035f)}); }, VIOLET * 0.7f, VIOLET);
            emblem(P, [](Vec2 p) {
                return std::min({circle(p, {0.34f, 0.52f}, 0.15f), seg(p, {0.24f, 0.32f}, {0.02f, -0.06f}, 0.13f), seg(p, {0.02f, -0.06f}, {0.3f, -0.26f}, 0.085f), seg(p, {0.3f, -0.26f}, {0.24f, -0.62f}, 0.065f),
                                 seg(p, {-0.02f, -0.08f}, {-0.26f, -0.4f}, 0.085f), seg(p, {-0.26f, -0.4f}, {-0.6f, -0.48f}, 0.06f), seg(p, {0.26f, 0.3f}, {0.56f, 0.12f}, 0.055f), seg(p, {0.16f, 0.26f}, {-0.16f, 0.16f}, 0.055f)});
            }, VIOLET_LIGHT, VIOLET);
            break;
        case 2:
            for (int k = 0; k < 3; ++k)
                emblem(P, [k](Vec2 p) {
                    const float r = mm::length(p), a = std::atan2(p.y, p.x) + r * 2.6f - float(k) * 2 * PI / 3;
                    const float off = std::abs(std::remainder(a, 2 * PI)) * r;
                    return std::max(off - 0.17f * std::clamp((0.8f - r) * 2.2f, 0.0f, 1.0f), std::max(r - 0.78f, 0.17f - r));
                }, k == 0 ? VIOLET_LIGHT : VIOLET, VIOLET * 0.7f);
            break;
        case 3:
            for (const float side : {-1.0f, 1.0f})
                for (int k = 0; k < 3; ++k) emblem(P, [&](Vec2 p) { return sabre({p.x * side, p.y}, {0.34f, -0.34f + 0.2f * float(k)}, 0.95f - 0.12f * float(k), 0.72f, -0.08f); }, VIOLET, VIOLET * 0.6f);
            emblem(P, [](Vec2 p) { return shield(p, {0, -0.04f}, 1.12f); }, VIOLET_LIGHT, VIOLET);
            P.fill([](Vec2 p) { return shield(p, {0, -0.04f}, 0.84f); }, rgb(74, 28, 132), 0.0f);
            P.fill([](Vec2 p) { return std::max(shield(p, {0, -0.04f}, 0.84f), -p.x); }, rgb(118, 56, 196), 0.0f);
            break;
        default:
            emblem(P, [](Vec2 p) {
                float rays = 1e9f;
                for (int k = 0; k < 12; ++k) rays = std::min(rays, shard(p, dir(float(k) * PI / 6) * 0.5f, float(k) * PI / 6, k % 3 ? 0.17f : 0.34f, 0.05f));
                return rays;
            }, rgb(255, 160, 190), CRIMSON);
            emblem(P, [](Vec2 p) { return ring(p, {0, 0}, 0.46f, 0.04f); }, VIOLET_LIGHT, VIOLET);
            P.fill([](Vec2 p) { return circle(p, {0, 0}, 0.42f); }, rgb(16, 4, 26), 0.0f);
            emblem(P, [](Vec2 p) { return ellipse(rot(p, -0.42f), {0, 0}, 0.84f, 0.2f, 0.12f); }, CRIMSON, CRIMSON);
            break;
    }
}

void paintSchuetze(Painter& P, int slot) {
    switch (slot) {
        case 0:
            emblem(P, [](Vec2 p) { return gearRing(p, {0, 0}, 0.66f, 0.05f, 12); }, GOLD * 0.8f, AZURE * 0.4f);
            emblem(P, [](Vec2 p) { return star(p, {0, 0}, 0.54f, 0.2f, 8); }, AZURE, AZURE);
            P.fill([](Vec2 p) { return circle(p, {0, 0}, 0.2f); }, AZURE_LIGHT, 0.04f);
            break;
        case 1:
            emblem(P, [](Vec2 p) { return gearRing(p, {0, 0}, 0.68f, 0.045f, 14); }, GOLD * 0.75f, AZURE * 0.35f);
            for (const float side : {-1.0f, 1.0f})
                for (int k = 0; k < 3; ++k) P.fill([&](Vec2 p) { return shard({p.x * side, p.y}, {0.16f, 0.08f - 0.1f * float(k)}, 0.42f - 0.34f * float(k), 0.68f - 0.13f * float(k), 0.065f); }, GOLD, 0.035f);
            P.fill([](Vec2 p) { return std::min({circle(p, {0, 0}, 0.28f), shard(p, {0, -0.2f}, -PI / 2, 0.38f, 0.07f), box(p, {0, 0.34f}, 0.04f, 0.12f), seg(p, {-0.24f, 0.46f}, {0.24f, 0.46f}, 0.03f)}); }, GOLD, 0.045f);
            emblem(P, [](Vec2 p) { return circle(p, {0, 0}, 0.17f); }, AZURE_LIGHT, AZURE);
            break;
        case 2:
            emblem(P, [](Vec2 p) { return std::min({seg(p, {-0.62f, 0.3f}, {0.16f, 0.3f}, 0.035f), seg(p, {-0.78f, -0.3f}, {0.1f, -0.3f}, 0.035f), seg(p, {-0.5f, 0.48f}, {-0.1f, 0.48f}, 0.025f), seg(p, {-0.46f, -0.48f}, {-0.06f, -0.48f}, 0.025f)}); }, AZURE * 0.8f, AZURE);
            emblem(P, [](Vec2 p) { return std::min(seg(p, {-0.8f, 0}, {0.4f, 0}, 0.075f), poly(p, {{0.86f, 0}, {0.16f, 0.4f}, {0.36f, 0}, {0.16f, -0.4f}})); }, AZURE_LIGHT, AZURE);
            break;
        case 3:
            emblem(P, [](Vec2 p) { return std::min({ellipse(p, {0, -0.4f}, 0.76f, 0.3f, 0.09f), ellipse(p, {0, -0.4f}, 0.42f, 0.16f, 0.13f)}); }, AZURE, AZURE);
            for (const float x : {-0.52f, -0.27f, 0.27f, 0.52f}) emblem(P, [x](Vec2 p) { return shard(p, {x, -0.34f}, PI / 2, 0.95f - std::abs(x) * 0.9f, 0.045f); }, AZURE, AZURE * 0.6f);
            emblem(P, [](Vec2 p) { return shard(p, {0, -0.42f}, PI / 2, 1.24f, 0.13f); }, AZURE_LIGHT, AZURE);
            break;
        default:
            emblem(P, [](Vec2 p) { return std::max(gearRing(p, {0, 0}, 0.68f, 0.05f, 14), -p.x * 0.7f + p.y * 0.7f - 0.42f); }, GOLD, AZURE * 0.35f);
            for (int k = -1; k <= 1; ++k)
                emblem(P, [k](Vec2 p) {
                    const Vec2 shift{0.27f * float(k), -0.27f * float(k)};
                    const Vec2 q = rot(p - shift, -PI / 4);
                    return std::min(poly(q, {{0.66f, 0}, {0.26f, 0.15f}, {0.34f, 0}, {0.26f, -0.15f}}), poly(q, {{0.32f, 0.055f}, {-0.6f, 0}, {0.32f, -0.055f}}));
                }, k == 0 ? AZURE_LIGHT : AZURE, AZURE);
            break;
    }
}

/** A long, slightly curved blade from its guard at `hilt`, seen flat. */
float katana(Vec2 p, Vec2 hilt, float angle, float length) {
    const Vec2 q = rot(p - hilt, -angle);
    const float along = std::clamp(q.x / length, 0.0f, 1.0f), bow = 0.16f * length * along * along;
    const float blade = std::max({std::abs(q.y - bow) - 0.055f * (1.0f - 0.85f * std::max(0.0f, along - 0.8f) * 5.0f), -q.x, q.x - length});
    return std::min({blade, box(q, {0, 0}, 0.03f, 0.13f), seg(q, {-0.34f, 0}, {0, 0}, 0.045f)});
}

float crescent(Vec2 p, Vec2 c, float r, float bite, float angle) { return std::max(circle(p, c, r), -circle(p, c + dir(angle) * bite, r * 0.92f)); }

void paintRonin(Painter& P, int slot) {
    switch (slot) {
        case 0:
            emblem(P, [](Vec2 p) { return crescent(p, {-0.02f, 0.02f}, 0.78f, 0.26f, -2.4f); }, STEEL_BLUE, AZURE);
            emblem(P, [](Vec2 p) { return katana(p, {-0.42f, -0.42f}, 0.62f, 1.2f); }, MOON, STEEL_BLUE);
            break;
        case 1:
            emblem(P, [](Vec2 p) { return circle(p, {0, 0.08f}, 0.6f); }, MOON, STEEL_BLUE);
            P.fill([](Vec2 p) { return std::min(circle(p, {-0.2f, 0.26f}, 0.1f), circle(p, {0.22f, 0.02f}, 0.14f)); }, STEEL_BLUE, 0.0f);
            for (int k = 0; k < 3; ++k)
                emblem(P, [k](Vec2 p) { return seg(p, {-0.74f + 0.2f * float(k), -0.3f - 0.18f * float(k)}, {0.42f + 0.16f * float(k), -0.3f - 0.18f * float(k)}, 0.055f); }, AZURE_LIGHT * 0.85f, INK_BLUE);
            break;
        case 2:
            emblem(P, [](Vec2 p) { return gearRing(p, {0, 0}, 0.66f, 0.055f, 12); }, BRASS, RUST * 0.6f);
            emblem(P, [](Vec2 p) { return katana(p, {0, -0.42f}, PI / 2 - 0.08f, 1.12f); }, MOON, AZURE);
            emblem(P, [](Vec2 p) { return seg(p, {-0.34f, 0.02f}, {0.34f, 0.02f}, 0.05f); }, RUST, RUST);
            break;
        case 3:
            for (int k = 0; k < 3; ++k)
                emblem(P, [k](Vec2 p) {
                    const Vec2 c{-0.46f + 0.4f * float(k), -0.42f + 0.34f * float(k)};
                    const float s = 0.72f + 0.14f * float(k);
                    return std::min({circle(p, c, 0.17f * s), circle(p, c + Vec2{0.2f, 0.05f} * s, 0.2f * s), circle(p, c + Vec2{0.42f, -0.01f} * s, 0.15f * s), box(p, c + Vec2{0.21f, -0.1f} * s, 0.3f * s, 0.07f * s)});
                }, k == 2 ? MOON : STEEL_BLUE, AZURE * 0.7f);
            emblem(P, [](Vec2 p) { return shard(p, {0.1f, 0.0f}, 0.72f, 0.9f, 0.05f); }, AZURE_LIGHT, AZURE);
            break;
        default:
            emblem(P, [](Vec2 p) { return ring(p, {0, 0}, 0.72f, 0.045f); }, AZURE, AZURE);
            for (int k = 0; k < 4; ++k) emblem(P, [k](Vec2 p) { return shard(p, dir(float(k) * PI / 2 + PI / 4) * 0.5f, float(k) * PI / 2 + PI / 4, 0.36f, 0.07f); }, STEEL_BLUE, AZURE);
            emblem(P, [](Vec2 p) { return std::min({seg(p, {-0.42f, 0.32f}, {0.42f, 0.32f}, 0.06f), seg(p, {-0.34f, 0.1f}, {0.34f, 0.1f}, 0.045f), seg(p, {-0.24f, 0.32f}, {-0.28f, -0.42f}, 0.055f), seg(p, {0.24f, 0.32f}, {0.28f, -0.42f}, 0.055f)}); }, MOON, RUST);
            break;
    }
}

}  // namespace

std::array<float, 4> IconAtlas::uv(int index) const {
    const int cx = index % std::max(1, cols), cy = index / std::max(1, cols);
    const float w = float(std::max(1, width())), h = float(std::max(1, height()));
    return {(float(cx * cell) + 0.5f) / w, (float(cy * cell) + 0.5f) / h, (float((cx + 1) * cell) - 0.5f) / w, (float((cy + 1) * cell) - 0.5f) / h};
}

IconAtlas buildSkillIcons(int cell) {
    IconAtlas a;
    a.cell = std::max(16, cell);
    a.cols = SKILL_SLOTS;
    a.rows = int(ClassId::Count);
    a.rgba.assign(size_t(a.width()) * size_t(a.height()) * 4, 0);
    for (int cls = 0; cls < int(ClassId::Count); ++cls) {
        for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
            Painter P(a.cell);
            P.ground(groundTint(ClassId(cls)), GROUND_EDGE);
            switch (ClassId(cls)) {
                case ClassId::Bollwerk: paintBollwerk(P, slot); break;
                case ClassId::Feldscher: paintFeldscher(P, slot); break;
                case ClassId::Klinge: paintKlinge(P, slot); break;
                case ClassId::Ronin: paintRonin(P, slot); break;
                default: paintSchuetze(P, slot); break;
            }
            P.frame(BRASS);
            P.write(a.rgba, a.width(), slot * a.cell, cls * a.cell);
        }
    }
    return a;
}

}  // namespace game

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
float head(Vec2 p, Vec2 tip, float a, float size) {
    const Vec2 d = dir(a), n{-d.y, d.x};
    return poly(p, {tip, tip - d * size + n * (size * 0.62f), tip - d * size - n * (size * 0.62f)});
}
float plus(Vec2 p, Vec2 c, float s, float w) { return std::min(box(p, c, s, w, 0, w * 0.3f), box(p, c, w, s, 0, w * 0.3f)); }
float drop(Vec2 p, Vec2 c, float r) {  // a blood / liquid drop, tip up
    return std::min(circle(p, c, r), poly(p, {c + Vec2{-r * 0.87f, r * 0.5f}, c + Vec2{r * 0.87f, r * 0.5f}, c + Vec2{0, r * 2.1f}}));
}
float cloud(Vec2 p, Vec2 c, float s) {
    return std::min({circle(p, c + Vec2{-0.32f, -0.02f} * s, 0.24f * s), circle(p, c + Vec2{0.02f, 0.14f} * s, 0.32f * s),
                     circle(p, c + Vec2{0.34f, -0.04f} * s, 0.22f * s), box(p, c + Vec2{0, -0.12f} * s, 0.5f * s, 0.14f * s, 0, 0.12f * s)});
}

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

struct Palette {
    Vec3 inner, outer;  // ground
    Vec3 main, accent, light;
};

Palette palette(ClassId c) {
    switch (c) {
        case ClassId::Bollwerk: return {rgb(58, 86, 128), rgb(12, 18, 34), rgb(204, 214, 226), rgb(228, 172, 76), rgb(238, 244, 250)};
        case ClassId::Feldscher: return {rgb(44, 106, 70), rgb(8, 26, 18), rgb(240, 230, 204), rgb(218, 52, 42), rgb(255, 226, 128)};
        case ClassId::Klinge: return {rgb(112, 32, 32), rgb(26, 6, 8), rgb(226, 226, 232), rgb(240, 46, 40), rgb(255, 214, 190)};
        case ClassId::Schuetze:
        default: return {rgb(118, 84, 38), rgb(28, 18, 8), rgb(246, 208, 122), rgb(255, 132, 38), rgb(222, 216, 208)};
    }
}

const Vec3 BRASS = rgb(214, 162, 72), WOOD = rgb(132, 84, 48), IRON = rgb(104, 106, 116), HEAL = rgb(120, 232, 140),
           ACID = rgb(184, 240, 60), GOLD = rgb(255, 214, 96), STUN = rgb(255, 232, 120), RED = rgb(226, 40, 36), DARK = rgb(30, 24, 20);

/** A butcher's cleaver at `c`, turned by `ang`, `s` = scale; `flip` mirrors it (crossed pair). */
void cleaver(Painter& P, Vec2 c, float ang, float s, bool flip, Vec3 steel) {
    auto local = [=](Vec2 p) {
        Vec2 q = rot(p - c, -ang) * (1.0f / s);
        if (flip) q.y = -q.y;
        return q;
    };
    P.fill([&](Vec2 p) { return seg(local(p), {-0.62f, -0.02f}, {-0.2f, -0.02f}, 0.07f) * s; }, WOOD, 0.04f);
    P.fill([&](Vec2 p) {
        const Vec2 q = local(p);
        return std::max(poly(q, {{-0.22f, 0.17f}, {0.44f, 0.17f}, {0.44f, -0.06f}, {0.3f, -0.2f}, {-0.22f, -0.2f}}), -circle(q, {0.31f, 0.06f}, 0.045f)) * s;
    }, steel, 0.04f);
}

void bullet(Painter& P, Vec2 c, float ang, float s, Vec3 casing, Vec3 tip) {
    auto local = [=](Vec2 p) { return rot(p - c, -ang) * (1.0f / s); };
    P.fill([&](Vec2 p) { return seg(local(p), {0.0f, 0}, {0.16f, 0}, 0.11f) * s; }, tip, 0.04f);
    P.fill([&](Vec2 p) { return box(local(p), {-0.12f, 0}, 0.16f, 0.11f, 0, 0.02f) * s; }, casing, 0.04f);
}

void figure(Painter& P, Vec2 feet, float s, Vec3 col) {
    P.fill([&](Vec2 p) { return std::min(circle(p, feet + Vec2{0, 0.62f} * s, 0.14f * s), seg(p, feet + Vec2{0, 0.38f} * s, feet + Vec2{0, 0.06f} * s, 0.15f * s)); }, col);
}

void stunStars(Painter& P, Vec2 a, Vec2 b) {
    P.fill([&](Vec2 p) { return std::min(star(p, a, 0.11f, 0.045f, 5), star(p, b, 0.08f, 0.033f, 5)); }, STUN, 0.035f);
}

// ---------------------------------------------------------------------------- the 32 icons

void paintBollwerk(Painter& P, int slot, const Palette& c) {
    switch (slot) {
        case 0:  // Kesselpfeife: the signal whistle, its blast spreading
            for (int i = 0; i < 3; ++i) P.fill([&](Vec2 p) { return arc(p, {0.05f, -0.05f}, 0.32f + 0.17f * float(i), 0.04f, -0.6f, 1.2f); }, c.light, 0.035f);
            P.fill([&](Vec2 p) { return std::min(seg(p, {-0.62f, -0.05f}, {-0.05f, -0.05f}, 0.17f), box(p, {-0.72f, -0.05f}, 0.08f, 0.1f)); }, c.accent);
            P.fill([&](Vec2 p) { return box(p, {-0.22f, 0.08f}, 0.09f, 0.04f); }, DARK, 0);
            P.fill([&](Vec2 p) { return std::min(circle(p, {-0.3f, 0.38f}, 0.11f), circle(p, {-0.18f, 0.52f}, 0.08f)); }, c.light, 0.03f);
            break;
        case 1:  // Dampfschild: the tower shield with the gear, steam on both sides
            P.fill([&](Vec2 p) { return std::min({circle(p, {-0.66f, -0.3f}, 0.13f), circle(p, {-0.72f, -0.05f}, 0.09f), circle(p, {0.68f, -0.22f}, 0.12f)}); },
                   c.light, 0.03f);
            P.fill([&](Vec2 p) { return poly(p, {{-0.5f, 0.62f}, {0.5f, 0.62f}, {0.5f, 0.0f}, {0.0f, -0.72f}, {-0.5f, 0.0f}}); }, c.main);
            P.fill([&](Vec2 p) {
                const Vec2 q = p - Vec2{0, 0.1f};
                float d = ring(p, {0, 0.1f}, 0.17f, 0.05f);
                for (int i = 0; i < 8; ++i) d = std::min(d, box(q, dir(float(i) * PI / 4) * 0.25f, 0.05f, 0.04f, float(i) * PI / 4));
                return d;
            }, c.accent, 0.03f);
            break;
        case 2:  // Kolbenramme: a piston slamming out
            for (int i = -1; i <= 1; ++i) P.fill([&](Vec2 p) { return seg(p, {-0.88f, 0.22f * float(i)}, {-0.68f, 0.22f * float(i)}, 0.035f); }, c.light, 0.03f);
            P.fill([&](Vec2 p) { return box(p, {0.1f, 0}, 0.3f, 0.07f); }, c.accent);
            P.fill([&](Vec2 p) { return box(p, {-0.38f, 0}, 0.24f, 0.3f, 0, 0.04f); }, c.main);
            P.fill([&](Vec2 p) { return box(p, {0.48f, 0}, 0.1f, 0.36f, 0, 0.03f); }, c.main);
            P.glow([&](Vec2 p) { return star(p, {0.7f, 0}, 0.2f, 0.08f, 6); }, STUN, 0.08f, 0.55f);
            break;
        case 3:  // Ueberdruckventil: the hand wheel, steam blowing out all round
            P.glow([&](Vec2 p) { return circle(p, {0, 0}, 0.35f); }, c.light, 0.15f, 0.35f);
            P.fill([&](Vec2 p) {
                float d = 1e9f;
                for (int i = 0; i < 8; ++i) d = std::min(d, seg(p, dir(float(i) * PI / 4 + 0.39f) * 0.5f, dir(float(i) * PI / 4 + 0.39f) * 0.74f, 0.05f));
                return d;
            }, c.light, 0.03f);
            P.fill([&](Vec2 p) { return std::min({ring(p, {0, 0}, 0.32f, 0.065f), seg(p, {-0.32f, 0}, {0.32f, 0}, 0.04f), seg(p, {0, -0.32f}, {0, 0.32f}, 0.04f)}); },
                   c.main);
            P.fill([&](Vec2 p) { return circle(p, {0, 0}, 0.09f); }, c.accent, 0.03f);
            break;
        case 4:  // Schleppanker: the anchor on its chain
            P.fill([&](Vec2 p) { return std::min({ring(p, {0.3f, 0.66f}, 0.06f, 0.025f), ring(p, {0.46f, 0.72f}, 0.06f, 0.025f), ring(p, {0.62f, 0.66f}, 0.06f, 0.025f)}); },
                   c.accent, 0.025f);
            P.fill([&](Vec2 p) {
                return std::min({seg(p, {0, 0.44f}, {0, -0.5f}, 0.065f), ring(p, {0, 0.58f}, 0.12f, 0.045f), seg(p, {-0.24f, 0.3f}, {0.24f, 0.3f}, 0.05f),
                                 arc(p, {0, -0.1f}, 0.44f, 0.06f, PI + 0.35f, PI - 0.7f), head(p, {-0.5f, 0.06f}, PI / 2 + 0.5f, 0.24f),
                                 head(p, {0.5f, 0.06f}, PI / 2 - 0.5f, 0.24f)});
            }, c.main);
            break;
        case 5:  // Schottschlag: the shield edge to the face
            P.glow([&](Vec2 p) { return star(p, {0.3f, 0.05f}, 0.34f, 0.14f, 8); }, STUN, 0.1f, 0.45f);
            P.fill([&](Vec2 p) { return star(p, {0.3f, 0.05f}, 0.36f, 0.15f, 8, 0.2f); }, STUN, 0.04f);
            P.fill([&](Vec2 p) { return box(p, {-0.32f, -0.08f}, 0.13f, 0.56f, 0.35f, 0.04f); }, c.main);
            P.fill([&](Vec2 p) { return box(p, {-0.32f, -0.08f}, 0.03f, 0.48f, 0.35f); }, c.accent, 0);
            stunStars(P, {0.12f, 0.62f}, {0.58f, 0.55f});
            break;
        case 6:  // Dampfwand: a dome of steam over the party
            P.glow([&](Vec2 p) { return arc(p, {0, -0.5f}, 0.78f, 0.05f, 0.12f, PI - 0.24f); }, c.light, 0.06f, 0.5f);
            P.fill([&](Vec2 p) {
                float d = arc(p, {0, -0.5f}, 0.78f, 0.06f, 0.12f, PI - 0.24f);
                for (int i = 0; i < 5; ++i) d = std::min(d, circle(p, Vec2{0, -0.5f} + dir(0.35f + float(i) * 0.6f) * 0.78f, 0.1f));
                return d;
            }, c.light, 0.03f);
            figure(P, {-0.36f, -0.62f}, 0.75f, c.main);
            figure(P, {0.36f, -0.62f}, 0.75f, c.main);
            figure(P, {0, -0.58f}, 0.85f, c.accent);
            break;
        case 7:  // Eiserner Beistand: charging in front of an ally
        default:
            figure(P, {0.48f, -0.56f}, 1.05f, c.light);
            P.fill([&](Vec2 p) { return std::min(seg(p, {-0.88f, -0.05f}, {-0.42f, -0.05f}, 0.055f), head(p, {-0.24f, -0.05f}, 0, 0.22f)); }, c.accent, 0.035f);
            P.fill([&](Vec2 p) { return poly(p, {{-0.18f, 0.48f}, {0.24f, 0.48f}, {0.24f, -0.05f}, {0.03f, -0.58f}, {-0.18f, -0.05f}}); }, c.main);
            P.fill([&](Vec2 p) { return ring(p, {0.03f, 0.1f}, 0.1f, 0.035f); }, c.accent, 0.02f);
            break;
    }
}

void paintFeldscher(Painter& P, int slot, const Palette& c) {
    switch (slot) {
        case 0:  // Heiltinktur: a corked vial with the cross
            P.fill([&](Vec2 p) { return std::min(circle(p, {0, -0.22f}, 0.4f), box(p, {0, 0.3f}, 0.12f, 0.2f)); }, c.main);
            P.fill([&](Vec2 p) { return std::max(circle(p, {0, -0.22f}, 0.33f), p.y + 0.08f); }, HEAL, 0);
            P.fill([&](Vec2 p) { return box(p, {0, 0.56f}, 0.16f, 0.08f, 0, 0.03f); }, WOOD, 0.035f);
            P.fill([&](Vec2 p) { return plus(p, {0, -0.26f}, 0.17f, 0.06f); }, c.accent, 0.03f);
            P.fill([&](Vec2 p) { return seg(p, {-0.2f, -0.05f}, {-0.24f, -0.25f}, 0.03f); }, rgb(255, 255, 255), 0);  // glint
            break;
        case 1:  // Heilnebel: a cloud raining healing
            P.fill([&](Vec2 p) { return cloud(p, {0, 0.25f}, 1.25f); }, c.main);
            P.glow([&](Vec2 p) { return std::min({plus(p, {-0.38f, -0.42f}, 0.11f, 0.04f), plus(p, {0, -0.6f}, 0.11f, 0.04f), plus(p, {0.38f, -0.4f}, 0.11f, 0.04f)}); },
                   HEAL, 0.06f, 0.4f);
            P.fill([&](Vec2 p) { return std::min({plus(p, {-0.38f, -0.42f}, 0.12f, 0.045f), plus(p, {0, -0.6f}, 0.12f, 0.045f), plus(p, {0.38f, -0.4f}, 0.12f, 0.045f)}); },
                   HEAL, 0.03f);
            break;
        case 2:  // Notventil: the emergency cross inside a valve wheel
            P.glow([&](Vec2 p) { return plus(p, {0, 0}, 0.28f, 0.1f); }, rgb(255, 240, 220), 0.1f, 0.5f);
            P.fill([&](Vec2 p) { return ring(p, {0, 0}, 0.52f, 0.065f); }, BRASS);
            P.fill([&](Vec2 p) {
                float d = 1e9f;
                for (int i = 0; i < 4; ++i) d = std::min(d, box(p, dir(float(i) * PI / 2 + PI / 4) * 0.62f, 0.06f, 0.05f, float(i) * PI / 2 + PI / 4));
                return d;
            }, BRASS, 0.03f);
            P.fill([&](Vec2 p) { return plus(p, {0, 0}, 0.32f, 0.11f); }, c.accent);
            break;
        case 3:  // Saeurephiole: a tilted flask of acid, dripping
        {
            const float a = -0.55f;
            auto local = [=](Vec2 p) { return rot(p - Vec2{-0.05f, 0.05f}, -a); };
            P.fill([&](Vec2 p) { return poly(local(p), {{-0.13f, 0.48f}, {0.13f, 0.48f}, {0.13f, 0.18f}, {0.42f, -0.44f}, {-0.42f, -0.44f}, {-0.13f, 0.18f}}); }, c.main);
            P.fill([&](Vec2 p) { return poly(local(p), {{-0.27f, -0.12f}, {0.27f, -0.12f}, {0.37f, -0.38f}, {-0.37f, -0.38f}}); }, ACID, 0);
            P.fill([&](Vec2 p) { return box(local(p), {0, 0.55f}, 0.16f, 0.07f, 0, 0.03f); }, WOOD, 0.035f);
            P.fill([&](Vec2 p) { return std::min({drop(p, {0.52f, -0.62f}, 0.07f), circle(p, {0.3f, -0.72f}, 0.05f), circle(p, {0.66f, -0.36f}, 0.04f)}); }, ACID, 0.03f);
            break;
        }
        case 4:  // Wundsalbe: a jar of salve, healing round the clock
            P.fill([&](Vec2 p) { return std::min(arc(p, {0, -0.02f}, 0.7f, 0.045f, 0.5f, 2.2f * PI * 0.8f), head(p, Vec2{0, -0.02f} + dir(0.5f) * 0.7f, 0.5f - PI / 2, 0.2f)); },
                   HEAL, 0.03f);
            P.fill([&](Vec2 p) { return box(p, {0, -0.18f}, 0.4f, 0.3f, 0, 0.1f); }, c.main);
            P.fill([&](Vec2 p) { return box(p, {0, 0.2f}, 0.45f, 0.1f, 0, 0.05f); }, BRASS);
            P.fill([&](Vec2 p) { return plus(p, {0, -0.2f}, 0.15f, 0.05f); }, c.accent, 0.025f);
            break;
        case 5:  // Lazarettglocke: the bell, ringing to both sides
            P.fill([&](Vec2 p) { return std::min(arc(p, {0, 0}, 0.7f, 0.04f, -0.5f, 1.0f), arc(p, {0, 0}, 0.7f, 0.04f, PI - 0.5f, 1.0f)); }, HEAL, 0.03f);
            P.fill([&](Vec2 p) { return ring(p, {0, 0.6f}, 0.09f, 0.035f); }, BRASS, 0.025f);
            P.fill([&](Vec2 p) { return circle(p, {0, -0.46f}, 0.1f); }, BRASS, 0.035f);
            P.fill([&](Vec2 p) {
                return poly(p, {{-0.13f, 0.52f}, {0.13f, 0.52f}, {0.3f, 0.32f}, {0.34f, -0.08f}, {0.56f, -0.36f}, {-0.56f, -0.36f}, {-0.34f, -0.08f}, {-0.3f, 0.32f}});
            }, BRASS);
            P.fill([&](Vec2 p) { return plus(p, {0, 0.08f}, 0.13f, 0.045f); }, c.accent, 0.025f);
            break;
        case 6:  // Blendlaterne: the lantern's shutter thrown open
            P.glow([&](Vec2 p) { return box(p, {0, 0}, 0.2f, 0.3f); }, c.light, 0.2f, 0.65f);
            P.fill([&](Vec2 p) {
                float d = 1e9f;
                for (int i = 0; i < 10; ++i) d = std::min(d, seg(p, dir(float(i) * PI / 5 + 0.3f) * 0.52f, dir(float(i) * PI / 5 + 0.3f) * 0.78f, 0.04f));
                return d;
            }, c.light, 0.03f);
            P.fill([&](Vec2 p) { return box(p, {0, 0}, 0.21f, 0.32f); }, c.light, 0.04f, 0.1f);
            P.fill([&](Vec2 p) {
                return std::min({poly(p, {{-0.27f, 0.32f}, {0.27f, 0.32f}, {0.15f, 0.48f}, {-0.15f, 0.48f}}), box(p, {0, -0.37f}, 0.28f, 0.06f), seg(p, {-0.21f, 0.32f}, {-0.21f, -0.32f}, 0.035f),
                                 seg(p, {0.21f, 0.32f}, {0.21f, -0.32f}, 0.035f), ring(p, {0, 0.58f}, 0.1f, 0.035f)});
            }, BRASS);
            break;
        case 7:  // Riechsalz: someone stands back up in a ring of light
        default:
            P.glow([&](Vec2 p) { return std::abs(mm::length(Vec2{p.x, (p.y + 0.52f) * 3.2f}) - 0.55f) * 0.3f - 0.02f; }, GOLD, 0.06f, 0.6f);
            P.fill([&](Vec2 p) { return std::abs(mm::length(Vec2{p.x, (p.y + 0.52f) * 3.2f}) - 0.55f) * 0.3f - 0.025f; }, GOLD, 0.02f);
            figure(P, {0, -0.52f}, 0.95f, c.main);
            P.fill([&](Vec2 p) {
                return std::min({seg(p, {-0.2f, 0.42f}, {0, 0.58f}, 0.05f), seg(p, {0, 0.58f}, {0.2f, 0.42f}, 0.05f), seg(p, {-0.2f, 0.62f}, {0, 0.78f}, 0.05f),
                                 seg(p, {0, 0.78f}, {0.2f, 0.62f}, 0.05f)});
            }, GOLD, 0.03f);
            break;
    }
}

void paintKlinge(Painter& P, int slot, const Palette& c) {
    switch (slot) {
        case 0:  // Hakensprung: the leap's arc, landing blade first
            P.fill([&](Vec2 p) { return std::min(arc(p, {-0.05f, -0.62f}, 0.62f, 0.04f, 0.45f, PI - 0.6f), head(p, Vec2{-0.05f, -0.62f} + dir(0.45f) * 0.62f, 0.45f - PI / 2, 0.2f)); },
                   c.light, 0.03f);
            P.fill([&](Vec2 p) { return std::min(circle(p, {-0.62f, -0.5f}, 0.06f), circle(p, {-0.5f, -0.22f}, 0.045f)); }, c.light, 0.02f);
            cleaver(P, {0.2f, 0.18f}, -0.9f, 0.75f, false, c.main);
            break;
        case 1:  // Kreiselhieb: two blades whirling
            P.fill([&](Vec2 p) {
                return std::min({arc(p, {0, 0}, 0.6f, 0.045f, 0.3f, 2.3f), arc(p, {0, 0}, 0.6f, 0.045f, PI + 0.3f, 2.3f), head(p, dir(2.6f) * 0.6f, 2.6f + PI / 2, 0.2f),
                                 head(p, dir(PI + 2.6f) * 0.6f, PI + 2.6f + PI / 2, 0.2f)});
            }, c.light, 0.03f);
            cleaver(P, {0.05f, 0.15f}, 0.4f, 0.62f, false, c.main);
            cleaver(P, {-0.05f, -0.15f}, PI + 0.4f, 0.62f, false, c.main);
            break;
        case 2:  // Saegezahn: a serrated edge that draws blood
            P.fill([&](Vec2 p) {
                Vec2 v[24];
                int n = 0;
                v[n++] = {-0.62f, 0.12f};
                v[n++] = {0.5f, 0.42f};
                for (int i = 0; i <= 8; ++i) v[n++] = Vec2{0.56f - float(i) * 0.14f, 0.18f - float(i) * 0.04f} + (i % 2 ? Vec2{0.03f, -0.12f} : Vec2{0, 0});
                return poly(p, v, n);
            }, c.main);
            P.fill([&](Vec2 p) { return std::min({drop(p, {-0.25f, -0.5f}, 0.13f), drop(p, {0.18f, -0.62f}, 0.1f), drop(p, {0.48f, -0.4f}, 0.07f)}); }, c.accent, 0.035f);
            break;
        case 3:  // Ueberdruck: the gauge needle in the red
            P.fill([&](Vec2 p) { return circle(p, {0, 0}, 0.55f); }, rgb(236, 226, 204));
            P.fill([&](Vec2 p) { return arc(p, {0, 0}, 0.4f, 0.075f, -0.4f, 1.1f); }, c.accent, 0);
            P.fill([&](Vec2 p) {
                float d = 1e9f;
                for (int i = 0; i < 7; ++i) d = std::min(d, seg(p, dir(PI + 0.4f - float(i) * 0.6f) * 0.44f, dir(PI + 0.4f - float(i) * 0.6f) * 0.52f, 0.018f));
                return d;
            }, DARK, 0);
            P.fill([&](Vec2 p) { return ring(p, {0, 0}, 0.56f, 0.065f); }, BRASS);
            P.fill([&](Vec2 p) { return seg(p, {0, 0}, dir(0.25f) * 0.42f, 0.04f); }, DARK, 0.0f);
            P.fill([&](Vec2 p) { return circle(p, {0, 0}, 0.08f); }, BRASS, 0.03f);
            break;
        case 4:  // Beilwurf: a cleaver spinning through the air
            P.fill([&](Vec2 p) { return std::min(arc(p, {0.15f, 0.05f}, 0.58f, 0.035f, 2.3f, 1.3f), arc(p, {0.15f, 0.05f}, 0.74f, 0.03f, 2.5f, 0.9f)); }, c.light, 0.025f);
            cleaver(P, {0.2f, 0.08f}, 0.7f, 0.82f, false, c.main);
            break;
        case 5:  // Knaufschlag: the pommel strike
            P.glow([&](Vec2 p) { return star(p, {0.3f, 0.3f}, 0.32f, 0.13f, 8); }, STUN, 0.1f, 0.45f);
            P.fill([&](Vec2 p) { return star(p, {0.3f, 0.3f}, 0.34f, 0.14f, 8, 0.3f); }, STUN, 0.04f);
            P.fill([&](Vec2 p) { return seg(p, {-0.66f, -0.66f}, {-0.08f, -0.08f}, 0.085f); }, WOOD);
            P.fill([&](Vec2 p) { return seg(p, {-0.28f, -0.48f}, {-0.48f, -0.28f}, 0.05f); }, BRASS, 0.035f);
            P.fill([&](Vec2 p) { return circle(p, {0, 0}, 0.17f); }, BRASS);
            stunStars(P, {-0.35f, 0.5f}, {0.62f, -0.2f});
            break;
        case 6:  // Aderlass: the wound opened, the blood drunk back
            P.fill([&](Vec2 p) { return std::min(arc(p, {0.18f, 0.12f}, 0.46f, 0.045f, 0.35f, 1.9f), head(p, Vec2{0.18f, 0.12f} + dir(0.35f) * 0.46f, 0.35f - PI / 2, 0.2f)); },
                   c.light, 0.03f);
            P.fill([&](Vec2 p) { return drop(p, {-0.18f, -0.3f}, 0.34f); }, c.accent);
            P.fill([&](Vec2 p) { return plus(p, {0.5f, -0.38f}, 0.17f, 0.06f); }, HEAL, 0.035f);
            break;
        case 7:  // Schlachterhieb: two cleavers crossed over a red slash
        default:
            P.glow([&](Vec2 p) { return seg(p, {-0.62f, -0.5f}, {0.62f, 0.62f}, 0.02f); }, c.accent, 0.08f, 0.6f);
            // the handles cross in the middle, the blades fan out into the top corners
            cleaver(P, dir(0.8f) * 0.2f + Vec2{0, -0.12f}, 0.8f, 0.85f, false, c.main);
            cleaver(P, dir(PI - 0.8f) * 0.2f + Vec2{0, -0.12f}, PI - 0.8f, 0.85f, true, c.main);
            break;
    }
}

void paintSchuetze(Painter& P, int slot, const Palette& c) {
    switch (slot) {
        case 0:  // Dampfbuechse: a bullet with its trail
            for (int i = -1; i <= 1; ++i)
                P.fill([&](Vec2 p) { return seg(p, {-0.85f + 0.12f * float(i * i), 0.2f * float(i)}, {-0.35f, 0.2f * float(i) * 0.6f}, 0.03f); }, c.light, 0.025f);
            bullet(P, {0.1f, 0}, 0, 1.7f, c.main, rgb(196, 200, 210));
            break;
        case 1:  // Schrotfaecher: five pellets in a fan
            P.glow([&](Vec2 p) { return star(p, {-0.6f, -0.55f}, 0.2f, 0.08f, 7); }, c.accent, 0.08f, 0.6f);
            for (int i = 0; i < 5; ++i) {
                const Vec2 d = dir(0.35f + 0.22f * float(i));
                P.fill([&](Vec2 p) { return seg(p, Vec2{-0.6f, -0.55f} + d * 0.3f, Vec2{-0.6f, -0.55f} + d * 1.05f, 0.022f); }, c.light, 0.02f);
                P.fill([&](Vec2 p) { return circle(p, Vec2{-0.6f, -0.55f} + d * 1.12f, 0.085f); }, c.main, 0.03f);
            }
            P.fill([&](Vec2 p) { return star(p, {-0.6f, -0.55f}, 0.22f, 0.09f, 7); }, c.accent, 0.03f);
            break;
        case 2:  // Druckgranate: the pressure grenade, fuse burning
            P.glow([&](Vec2 p) { return star(p, {0.44f, 0.56f}, 0.12f, 0.05f, 6); }, c.accent, 0.08f, 0.8f);
            P.fill([&](Vec2 p) { return box(p, {0.2f, 0.3f}, 0.1f, 0.12f, -0.6f, 0.02f); }, c.main);
            P.fill([&](Vec2 p) { return circle(p, {-0.08f, -0.14f}, 0.42f); }, IRON);
            P.fill([&](Vec2 p) { return std::max(box(p, {-0.08f, -0.14f}, 0.5f, 0.06f, -0.6f), circle(p, {-0.08f, -0.14f}, 0.42f)); }, c.main, 0);
            P.fill([&](Vec2 p) { return star(p, {0.44f, 0.56f}, 0.14f, 0.06f, 6); }, rgb(255, 230, 140), 0.025f);
            break;
        case 3:  // Rueckstoss: the jump back
            for (int i = 0; i < 3; ++i) P.fill([&](Vec2 p) { return seg(p, {0.45f, -0.25f + 0.2f * float(i)}, {0.82f, -0.25f + 0.2f * float(i)}, 0.03f); }, c.light, 0.025f);
            P.fill([&](Vec2 p) { return std::min(arc(p, {0.05f, -0.5f}, 0.6f, 0.06f, 0.25f, PI - 0.55f), head(p, Vec2{0.05f, -0.5f} + dir(PI - 0.3f) * 0.6f, PI - 0.3f + PI / 2, 0.28f)); },
                   c.main);
            break;
        case 4:  // Fernrohrschuss: the scope's crosshair
            P.glow([&](Vec2 p) { return circle(p, {0, 0}, 0.06f); }, c.accent, 0.1f, 0.7f);
            P.fill([&](Vec2 p) {
                return std::min({seg(p, {0.25f, 0}, {0.72f, 0}, 0.035f), seg(p, {-0.25f, 0}, {-0.72f, 0}, 0.035f), seg(p, {0, 0.25f}, {0, 0.72f}, 0.035f),
                                 seg(p, {0, -0.25f}, {0, -0.72f}, 0.035f), ring(p, {0, 0}, 0.2f, 0.025f)});
            }, c.light, 0.03f);
            P.fill([&](Vec2 p) { return ring(p, {0, 0}, 0.52f, 0.055f); }, c.main);
            P.fill([&](Vec2 p) { return circle(p, {0, 0}, 0.06f); }, RED, 0.02f);
            break;
        case 5:  // Prellschuss: the slug's shock pushing the target away
            P.fill([&](Vec2 p) { return std::min({arc(p, {-0.1f, 0.12f}, 0.2f, 0.04f, -0.9f, 1.8f), arc(p, {-0.1f, 0.12f}, 0.38f, 0.04f, -0.9f, 1.8f), arc(p, {-0.1f, 0.12f}, 0.56f, 0.04f, -0.9f, 1.8f)}); },
                   c.accent, 0.03f);
            bullet(P, {-0.52f, 0.12f}, 0, 1.2f, c.main, rgb(196, 200, 210));
            P.fill([&](Vec2 p) { return std::min(seg(p, {-0.3f, -0.55f}, {0.38f, -0.55f}, 0.06f), head(p, {0.66f, -0.55f}, 0, 0.3f)); }, c.light);
            stunStars(P, {0.42f, 0.66f}, {0.66f, 0.42f});
            break;
        case 6:  // Sperrfeuer: shells falling on a marked circle
            P.glow([&](Vec2 p) { return circle(p, {0.08f, -0.42f}, 0.12f); }, c.accent, 0.12f, 0.6f);
            P.fill([&](Vec2 p) { return std::abs(mm::length(Vec2{p.x, (p.y + 0.5f) * 3.0f}) - 0.62f) * 0.33f - 0.025f; }, c.accent, 0.02f);
            P.fill([&](Vec2 p) { return star(p, {0.08f, -0.38f}, 0.24f, 0.1f, 7); }, rgb(255, 210, 110), 0.03f);
            for (const Vec2 s : {Vec2{-0.4f, 0.36f}, Vec2{0.05f, 0.56f}, Vec2{0.46f, 0.3f}}) {
                P.fill([&](Vec2 p) { return seg(p, s + Vec2{0, 0.12f}, s + Vec2{0, 0.36f}, 0.025f); }, c.light, 0.02f);
                bullet(P, s, -PI / 2, 0.9f, c.main, IRON);
            }
            break;
        case 7:  // Nebeltopf: a smoke pot, the threat sinks
        default:
            P.fill([&](Vec2 p) { return std::min({cloud(p, {-0.05f, 0.08f}, 1.35f), circle(p, {-0.3f, 0.4f}, 0.16f), circle(p, {0.1f, 0.5f}, 0.12f)}); }, c.light, 0.04f, 0.5f);
            P.fill([&](Vec2 p) { return box(p, {0, -0.5f}, 0.3f, 0.18f, 0, 0.08f); }, IRON);
            P.fill([&](Vec2 p) { return box(p, {0, -0.32f}, 0.34f, 0.05f, 0, 0.02f); }, c.main);
            P.fill([&](Vec2 p) { return std::min(seg(p, {0.6f, 0.62f}, {0.6f, 0.3f}, 0.05f), head(p, {0.6f, 0.12f}, -PI / 2, 0.22f)); }, RED, 0.035f);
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
        const Palette pal = palette(ClassId(cls));
        for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
            Painter P(a.cell);
            P.ground(pal.inner, pal.outer);
            switch (ClassId(cls)) {
                case ClassId::Bollwerk: paintBollwerk(P, slot, pal); break;
                case ClassId::Feldscher: paintFeldscher(P, slot, pal); break;
                case ClassId::Klinge: paintKlinge(P, slot, pal); break;
                default: paintSchuetze(P, slot, pal); break;
            }
            // slots 5-8 get a copper frame, the core kit brass: the two groups read apart at a glance
            P.frame(slot < SKILL_SLOTS / 2 ? BRASS : rgb(196, 112, 70));
            P.write(a.rgba, a.width(), slot * a.cell, cls * a.cell);
        }
    }
    return a;
}

}  // namespace game

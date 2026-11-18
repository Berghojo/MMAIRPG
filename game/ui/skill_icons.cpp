#include "game/ui/skill_icons.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

#include "engine/core/vecmath.hpp"

namespace game {
namespace {

struct P {
    float x, y;
};
P operator-(P a, P b) { return {a.x - b.x, a.y - b.y}; }
float dot(P a, P b) { return a.x * b.x + a.y * b.y; }
float len(P a) { return std::sqrt(dot(a, a)); }
P rot(P p, float a) { return {p.x * std::cos(a) - p.y * std::sin(a), p.x * std::sin(a) + p.y * std::cos(a)}; }

// signed distances in icon space ([-1, 1], y down), negative inside
float circle(P p, P c, float r) { return len(p - c) - r; }
float ring(P p, P c, float r, float t) { return std::abs(len(p - c) - r) - t; }
float box(P p, P c, float hx, float hy, float r = 0) {
    const P q{std::abs(p.x - c.x) - hx + r, std::abs(p.y - c.y) - hy + r};
    return len({std::max(q.x, 0.0f), std::max(q.y, 0.0f)}) + std::min(std::max(q.x, q.y), 0.0f) - r;
}
float segment(P p, P a, P b, float t) {
    const P pa = p - a, ba = b - a;
    const float h = std::clamp(dot(pa, ba) / dot(ba, ba), 0.0f, 1.0f);
    return len({pa.x - ba.x * h, pa.y - ba.y * h}) - t;
}
float triangle(P p, P a, P b, P c) {  // exact for convex triangles (iq)
    const P e0 = b - a, e1 = c - b, e2 = a - c, v0 = p - a, v1 = p - b, v2 = p - c;
    auto edge = [](P v, P e) {
        const float h = std::clamp(dot(v, e) / dot(e, e), 0.0f, 1.0f);
        return P{v.x - e.x * h, v.y - e.y * h};
    };
    const P pq0 = edge(v0, e0), pq1 = edge(v1, e1), pq2 = edge(v2, e2);
    const float s = e0.x * e2.y - e0.y * e2.x > 0 ? 1.0f : -1.0f;
    const float d = std::min({dot(pq0, pq0), dot(pq1, pq1), dot(pq2, pq2)});
    const float sg = std::min({s * (v0.x * e0.y - v0.y * e0.x), s * (v1.x * e1.y - v1.y * e1.x), s * (v2.x * e2.y - v2.y * e2.x)});
    return -std::sqrt(d) * (sg > 0 ? 1.0f : -1.0f);
}
/** Ring arc between angles a0..a1 (radians, 0 = up, clockwise). */
float arc(P p, P c, float r, float t, float a0, float a1) {
    const P d = p - c;
    float ang = std::atan2(d.x, -d.y);
    if (ang < a0) ang += 2 * mm::PI;
    if (ang <= a1) return ring(p, c, r, t);
    const P e0{c.x + std::sin(a0) * r, c.y - std::cos(a0) * r}, e1{c.x + std::sin(a1) * r, c.y - std::cos(a1) * r};
    return std::min(len(p - e0), len(p - e1)) - t;
}
float U(float a, float b) { return std::min(a, b); }
float S(float a, float b) { return std::max(a, -b); }  // a minus b
float smoothU(float a, float b, float k) {
    const float h = std::clamp(0.5f + 0.5f * (b - a) / k, 0.0f, 1.0f);
    return b + (a - b) * h - k * h * (1 - h);
}
float chevron(P p, P tip, float size, float t, float dirX) {  // ">" (dirX = 1) or "<"
    return U(segment(p, {tip.x - dirX * size, tip.y - size}, tip, t), segment(p, {tip.x - dirX * size, tip.y + size}, tip, t));
}

float iconSdf(HudIcon icon, P p) {
    switch (icon) {
        case HudIcon::Taunt: {  // "!" with shouting arcs on both sides (mirrored)
            const P m{std::abs(p.x), p.y};
            float d = U(segment(p, {0, -0.58f}, {0, 0.12f}, 0.13f), circle(p, {0, 0.45f}, 0.13f));
            for (const float r : {0.5f, 0.74f}) d = U(d, arc(m, {0, -0.05f}, r, 0.055f, 0.65f, 1.3f));
            return d;
        }
        case HudIcon::Guard: {  // shield with a boss
            auto shield = [&](float k) {
                return smoothU(box(p, {0, -0.32f * k}, 0.62f * k, 0.4f * k, 0.12f * k),
                               triangle(p, {-0.62f * k, -0.05f * k}, {0.62f * k, -0.05f * k}, {0, 0.82f * k}), 0.05f);
            };
            return U(S(shield(1), shield(0.76f)), circle(p, {0, -0.08f}, 0.2f));
        }
        case HudIcon::Charge:
            return U(U(chevron(p, {0.15f, 0}, 0.42f, 0.12f, 1), chevron(p, {0.72f, 0}, 0.42f, 0.12f, 1)),
                     segment(p, {-0.8f, 0}, {-0.35f, 0}, 0.09f));
        case HudIcon::Vent: {  // burst
            float d = circle(p, {0, 0}, 0.24f);
            for (int i = 0; i < 8; ++i) {
                const float a = float(i) * mm::PI / 4;
                const P dir{std::sin(a), -std::cos(a)};
                d = U(d, segment(p, {dir.x * 0.42f, dir.y * 0.42f}, {dir.x * 0.82f, dir.y * 0.82f}, i % 2 ? 0.06f : 0.1f));
            }
            return d;
        }
        case HudIcon::Heal: return U(box(p, {0, 0}, 0.22f, 0.7f, 0.08f), box(p, {0, 0}, 0.7f, 0.22f, 0.08f));
        case HudIcon::HealArea:
            return U(U(box(p, {0, 0}, 0.13f, 0.42f, 0.05f), box(p, {0, 0}, 0.42f, 0.13f, 0.05f)), ring(p, {0, 0}, 0.74f, 0.07f));
        case HudIcon::Shot: {  // crosshair
            float d = U(ring(p, {0, 0}, 0.5f, 0.07f), circle(p, {0, 0}, 0.11f));
            d = U(d, U(segment(p, {0, -0.88f}, {0, -0.28f}, 0.06f), segment(p, {0, 0.28f}, {0, 0.88f}, 0.06f)));
            return U(d, U(segment(p, {-0.88f, 0}, {-0.28f, 0}, 0.06f), segment(p, {0.28f, 0}, {0.88f, 0}, 0.06f)));
        }
        case HudIcon::Leap: {  // arcing arrow
            const float d = arc(p, {0, 0.35f}, 0.62f, 0.09f, 2 * mm::PI - 1.45f, 2 * mm::PI + 0.95f);
            const P tip{0.82f, 0.2f};
            return U(d, triangle(p, {tip.x - 0.38f, tip.y - 0.12f}, {tip.x + 0.06f, tip.y - 0.3f}, {tip.x + 0.02f, tip.y + 0.32f}));
        }
        case HudIcon::Spin: {  // two chasing arrows
            float d = U(arc(p, {0, 0}, 0.6f, 0.1f, 0.35f, 2.75f), arc(p, {0, 0}, 0.6f, 0.1f, 0.35f + mm::PI, 2.75f + mm::PI));
            for (const float a : {2.75f, 2.75f + mm::PI}) {
                const P c{std::sin(a) * 0.6f, -std::cos(a) * 0.6f};
                const P t = rot({0, 0.32f}, a), n = rot({0.26f, 0}, a);
                d = U(d, triangle(p, {c.x + n.x, c.y + n.y}, {c.x - n.x, c.y - n.y}, {c.x + t.x, c.y + t.y}));
            }
            return d;
        }
        case HudIcon::Bleed:  // droplet
            return S(smoothU(circle(p, {0, 0.28f}, 0.46f), triangle(p, {-0.38f, 0.05f}, {0.38f, 0.05f}, {0, -0.82f}), 0.06f),
                     circle(p, {-0.16f, 0.36f}, 0.1f));
        case HudIcon::Empower: {  // rising chevrons over a bar
            auto up = [&](float y) { return U(segment(p, {-0.48f, y + 0.42f}, {0, y}, 0.12f), segment(p, {0.48f, y + 0.42f}, {0, y}, 0.12f)); };
            return U(U(up(-0.72f), up(-0.18f)), box(p, {0, 0.68f}, 0.55f, 0.08f, 0.04f));
        }
        case HudIcon::Grenade: {  // bomb with fuse and spark
            float d = U(circle(p, {-0.12f, 0.2f}, 0.52f), box(p, {0.2f, -0.28f}, 0.14f, 0.12f, 0.03f));
            d = U(d, arc(p, {0.55f, -0.35f}, 0.3f, 0.05f, 2 * mm::PI - 1.7f, 2 * mm::PI - 0.2f));
            return U(d, circle(p, {0.52f, -0.68f}, 0.13f));
        }
        case HudIcon::BackJump:
            return U(U(chevron(p, {-0.15f, 0}, 0.42f, 0.12f, -1), chevron(p, {-0.72f, 0}, 0.42f, 0.12f, -1)),
                     segment(p, {0.35f, 0}, {0.8f, 0}, 0.09f));
        case HudIcon::Pull: {  // chain dragging toward the caster (left)
            float d = triangle(p, {-0.92f, 0}, {-0.5f, -0.3f}, {-0.5f, 0.3f});
            for (const float x : {-0.22f, 0.22f, 0.66f}) d = U(d, ring(p, {x, 0}, 0.2f, 0.065f));
            return d;
        }
        case HudIcon::Stun: {  // five-pointed star with a halo arc
            float d = circle(p, {0, 0.05f}, 0.16f);
            for (int i = 0; i < 5; ++i) {
                const float a = float(i) * 2 * mm::PI / 5;
                const P tip = rot({0, -0.62f}, a), l = rot({-0.2f, 0}, a), r = rot({0.2f, 0}, a);
                d = U(d, triangle(p, {tip.x, tip.y + 0.05f}, {l.x, l.y + 0.05f}, {r.x, r.y + 0.05f}));
            }
            return U(d, arc(p, {0, 0.05f}, 0.82f, 0.05f, 2 * mm::PI - 2.2f, 2 * mm::PI - 0.9f));
        }
        case HudIcon::Intercept:  // dash into a guarding wall: ">|"
            return U(U(chevron(p, {0.2f, 0}, 0.48f, 0.12f, 1), segment(p, {-0.85f, 0}, {0.1f, 0}, 0.09f)), box(p, {0.62f, 0}, 0.1f, 0.68f, 0.04f));
        case HudIcon::Regen: {  // a small cross inside a turning arrow
            float d = U(box(p, {0, 0}, 0.1f, 0.32f, 0.04f), box(p, {0, 0}, 0.32f, 0.1f, 0.04f));
            d = U(d, arc(p, {0, 0}, 0.66f, 0.08f, 0.5f, 2 * mm::PI - 0.3f));
            const P c = rot({0, -0.66f}, 0.5f);
            return U(d, triangle(p, {c.x - 0.24f, c.y - 0.14f}, {c.x + 0.12f, c.y - 0.3f}, {c.x + 0.08f, c.y + 0.2f}));
        }
        case HudIcon::Revive: {  // heart with a cross cut out
            const float heart = smoothU(U(circle(p, {-0.3f, -0.22f}, 0.36f), circle(p, {0.3f, -0.22f}, 0.36f)),
                                        triangle(p, {-0.64f, -0.08f}, {0.64f, -0.08f}, {0, 0.78f}), 0.05f);
            return S(heart, U(box(p, {0, -0.04f}, 0.07f, 0.26f), box(p, {0, -0.04f}, 0.26f, 0.07f)));
        }
        case HudIcon::Consume:  // a droplet drawn into a closing ring
            return U(smoothU(circle(p, {0, 0.16f}, 0.28f), triangle(p, {-0.24f, 0.02f}, {0.24f, 0.02f}, {0, -0.5f}), 0.04f),
                     arc(p, {0, 0}, 0.74f, 0.08f, 0.4f, 2 * mm::PI - 0.4f));
        case HudIcon::Execute: {  // three slashes
            float d = 1;
            for (const float o : {-0.42f, 0.0f, 0.42f}) d = U(d, segment(p, {-0.45f + o, 0.7f}, {0.45f + o, -0.7f}, 0.085f - std::abs(o) * 0.05f));
            return d;
        }
        case HudIcon::Barrage: {  // three falling shells with trails
            float d = 1;
            for (const float x : {-0.55f, 0.0f, 0.55f}) {
                const float y = x == 0.0f ? 0.35f : 0.05f;
                d = U(d, circle(p, {x, y + 0.3f}, 0.17f));
                d = U(d, segment(p, {x - 0.25f, y - 0.5f}, {x - 0.06f, y + 0.12f}, 0.05f));
            }
            return d;
        }
        case HudIcon::ThreatDrop:  // a smoke cloud over a falling arrow
            return U(smoothU(smoothU(circle(p, {-0.35f, -0.25f}, 0.3f), circle(p, {0.1f, -0.42f}, 0.36f), 0.12f),
                             U(circle(p, {0.45f, -0.2f}, 0.26f), box(p, {0, -0.12f}, 0.6f, 0.14f, 0.1f)), 0.12f),
                     U(segment(p, {0, 0.18f}, {0, 0.6f}, 0.08f), triangle(p, {-0.28f, 0.52f}, {0.28f, 0.52f}, {0, 0.9f})));
        case HudIcon::Dodge: {  // swift: chevron with speed lines
            float d = chevron(p, {0.65f, 0}, 0.5f, 0.13f, 1);
            for (const float y : {-0.32f, 0.0f, 0.32f}) d = U(d, segment(p, {-0.8f + std::abs(y), y}, {0.05f, y}, 0.065f));
            return d;
        }
        case HudIcon::Attack: {  // sword
            const P q = rot(p, -mm::PI / 4);
            float d = U(triangle(q, {-0.14f, -0.25f}, {0.14f, -0.25f}, {0, -0.98f}), box(q, {0, 0.0f}, 0.14f, 0.28f));
            d = U(d, box(q, {0, 0.32f}, 0.38f, 0.07f, 0.03f));
            return U(d, U(box(q, {0, 0.58f}, 0.06f, 0.2f), circle(q, {0, 0.84f}, 0.1f)));
        }
        case HudIcon::Skull:
            return S(S(S(smoothU(circle(p, {0, -0.15f}, 0.58f), box(p, {0, 0.45f}, 0.32f, 0.25f, 0.08f), 0.1f), circle(p, {-0.23f, -0.08f}, 0.15f)),
                       circle(p, {0.23f, -0.08f}, 0.15f)),
                     triangle(p, {0, 0.08f}, {-0.08f, 0.24f}, {0.08f, 0.24f}));
        case HudIcon::Count: break;
    }
    return 1;
}

}  // namespace

static_assert(int(SkillEffect::BackJump) == int(HudIcon::BackJump) && int(SkillEffect::ThreatDrop) == int(HudIcon::ThreatDrop),
              "HudIcon starts with the SkillEffect order");
HudIcon iconFor(SkillEffect e) { return HudIcon(int(e)); }

IconAtlas bakeHudIcons(int cell) {
    IconAtlas a;
    a.cell = cell, a.width = cell * HUD_ICONS, a.height = cell;
    a.rgba.assign(size_t(a.width) * size_t(a.height) * 4, 0);
    const float pxPerUnit = float(cell) * 0.5f * 0.88f;  // 6 % margin each side
    for (int i = 0; i < HUD_ICONS; ++i)
        for (int y = 0; y < cell; ++y)
            for (int x = 0; x < cell; ++x) {
                const P p{(float(x) + 0.5f - cell * 0.5f) / pxPerUnit, (float(y) + 0.5f - cell * 0.5f) / pxPerUnit};
                const float d = iconSdf(HudIcon(i), p) * pxPerUnit;
                const float cover = std::clamp(0.5f - d, 0.0f, 1.0f);
                // top-lit: brighter at the top, a slightly darker rim just inside the edge
                const float light = std::clamp(1.0f - 0.28f * (p.y + 1) * 0.5f, 0.0f, 1.0f) * (d > -2.5f ? 0.8f : 1.0f);
                uint8_t* o = &a.rgba[(size_t(y) * size_t(a.width) + size_t(i * cell + x)) * 4];
                o[0] = o[1] = o[2] = uint8_t(255 * light);
                o[3] = uint8_t(255 * cover);
            }
    return a;
}

}  // namespace game

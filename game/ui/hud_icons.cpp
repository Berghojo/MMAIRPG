#include "game/ui/hud_icons.hpp"

#include <algorithm>
#include <cmath>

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
        case HudIcon::Guard: {  // shield with a boss
            auto shield = [&](float k) {
                return smoothU(box(p, {0, -0.32f * k}, 0.62f * k, 0.4f * k, 0.12f * k),
                               triangle(p, {-0.62f * k, -0.05f * k}, {0.62f * k, -0.05f * k}, {0, 0.82f * k}), 0.05f);
            };
            return U(S(shield(1), shield(0.76f)), circle(p, {0, -0.08f}, 0.2f));
        }
        case HudIcon::Heal: return U(box(p, {0, 0}, 0.22f, 0.7f, 0.08f), box(p, {0, 0}, 0.7f, 0.22f, 0.08f));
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
        case HudIcon::Radiation: {
            const float angle = std::atan2(p.y, p.x), radius = len(p);
            const float fold = std::abs(std::remainder(angle + mm::PI / 2, 2 * mm::PI / 3));
            const float blades = std::max(std::max(radius - 0.9f, 0.3f - radius), (fold - mm::PI / 6) * radius);
            return U(blades, circle(p, {0, 0}, 0.17f));
        }
        case HudIcon::Clock: {
            const float ring = S(circle(p, {0, 0}, 0.86f), circle(p, {0, 0}, 0.64f));
            return U(ring, U(segment(p, {0, 0}, {0, -0.42f}, 0.085f), segment(p, {0, 0}, {0.3f, 0.18f}, 0.085f)));
        }
        case HudIcon::Crosshair: {
            float d = U(S(circle(p, {0, 0}, 0.66f), circle(p, {0, 0}, 0.5f)), circle(p, {0, 0}, 0.14f));
            for (int k = 0; k < 4; ++k) d = U(d, segment(rot(p, float(k) * mm::PI / 2), {0, -0.92f}, {0, -0.44f}, 0.075f));
            return d;
        }
        case HudIcon::Burst: {
            float d = circle(p, {0, 0}, 0.3f);
            for (int k = 0; k < 8; ++k) d = U(d, triangle(rot(p, float(k) * mm::PI / 4), {-0.17f, -0.2f}, {0.17f, -0.2f}, {0, k % 2 ? -0.62f : -0.98f}));
            return d;
        }
        case HudIcon::Heart:
            return U(U(circle(p, {-0.37f, -0.26f}, 0.42f), circle(p, {0.37f, -0.26f}, 0.42f)), triangle(p, {-0.74f, -0.06f}, {0.74f, -0.06f}, {0, 0.82f}));
        case HudIcon::Count: break;
    }
    return 1;
}

}  // namespace


HudIconAtlas bakeHudIcons(int cell) {
    HudIconAtlas a;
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

HudIcon statIcon(HeroStat stat) {
    switch (stat) {
        case HeroStat::Armor: return HudIcon::Guard;
        case HeroStat::CritChance: return HudIcon::Crosshair;
        case HeroStat::CritDamage: return HudIcon::Burst;
        case HeroStat::HealingPower: return HudIcon::Heal;
        case HeroStat::Speed: return HudIcon::Dodge;
        case HeroStat::Healing: return HudIcon::Heart;
        case HeroStat::Recovery: return HudIcon::Clock;
        default: return HudIcon::Attack;
    }
}

}  // namespace game

#include "game/ui/hud_kit.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/vecmath.hpp"
#include "game/sim/party.hpp"

namespace game::hud {

using mm::FontFace;
using mm::ShapeStyle;
using mm::TextStyle;

uint32_t withAlpha(uint32_t c, float a) {
    const float base = float(c >> 24) / 255.0f;
    return (c & 0x00ffffffu) | (uint32_t(std::clamp(a * base, 0.0f, 1.0f) * 255.0f + 0.5f) << 24);
}

uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0;
    for (int s = 0; s < 32; s += 8) {
        const float x = float((a >> s) & 255u), y = float((b >> s) & 255u);
        out |= uint32_t(std::clamp(x + (y - x) * t, 0.0f, 255.0f) + 0.5f) << s;
    }
    return out;
}

uint32_t roleColor(int role) {
    return role == int(PartyRole::Tank) ? mm::packColor(112, 160, 240) : role == int(PartyRole::Healer) ? mm::packColor(100, 214, 124)
                                                                                                         : mm::packColor(236, 150, 70);
}

HudIcon roleIcon(int role) {
    return role == int(PartyRole::Tank) ? HudIcon::Guard : role == int(PartyRole::Healer) ? HudIcon::Heal : HudIcon::Attack;
}

float Trail::update(float k, float dt) {
    if (k >= shown) {
        shown = k, hold = 0;
    } else if ((hold += dt) > 0.45f) {
        shown = std::max(k, shown - dt * std::max(0.35f, (shown - k) * 3.0f));
    }
    return shown;
}

TextStyle Kit::title(float size, uint32_t c) const {
    TextStyle s;
    s.face = FontFace::Display, s.size = size * u, s.color = c, s.tracking = 0.05f, s.weight = 0.35f * u;
    return s.shadowed(mm::packColor(0, 0, 0, 200), 0, 1.5f * u, 4 * u);
}

TextStyle Kit::label(float size, uint32_t c) const {
    TextStyle s;
    s.face = FontFace::Bold, s.size = size * u, s.color = c, s.tracking = 0.06f;
    return s.shadowed(mm::packColor(0, 0, 0, 190), 0, 1 * u, 2.5f * u);
}

TextStyle Kit::body(float size, uint32_t c) const {
    TextStyle s;
    s.face = FontFace::Body, s.size = size * u, s.color = c, s.tracking = 0.01f;
    return s.shadowed(mm::packColor(0, 0, 0, 180), 0, 1 * u, 2 * u);
}

TextStyle Kit::number(float size, uint32_t c) const {
    TextStyle s;
    s.face = FontFace::Bold, s.size = size * u, s.color = c, s.tracking = 0.02f;
    return s.outlined(INK, std::max(1.0f, 1.6f * u)).shadowed(mm::packColor(0, 0, 0, 140), 0, 1.5f * u, 3 * u);
}

void Kit::panel(float x, float y, float w, float h, uint32_t accent, float alpha) const {
    const float r = 6 * u;
    b.shape(x, y + 3 * u, w, h, ShapeStyle{withAlpha(SHADOW, alpha), 0, r + 6 * u, 0, 16 * u});
    b.shape(x, y, w, h, ShapeStyle{withAlpha(PANEL, alpha), withAlpha(PANEL_EDGE, alpha), r, std::max(1.0f, u), 1, 0.72f});
    // a faint inner highlight along the top edge: glass catching the light
    b.shape(x + r, y + std::max(1.0f, u), w - 2 * r, std::max(1.0f, u), ShapeStyle{withAlpha(mm::packColor(255, 240, 210, 30), alpha)});
    if (accent) {
        b.shape(x + w * 0.5f - w * 0.3f, y - 1 * u, w * 0.6f, 2 * u, ShapeStyle{withAlpha(accent, alpha), 0, u, 0, 1});
        b.shape(x + w * 0.5f - w * 0.3f, y - 3 * u, w * 0.6f, 6 * u, ShapeStyle{withAlpha(accent, 0.25f * alpha), 0, 3 * u, 0, 8 * u});
    }
}

void Kit::bar(float x, float y, float w, float h, float k, const BarStyle& st, float chip, float shield) const {
    k = std::clamp(k, 0.0f, 1.0f);
    const float r = std::min(st.radius * u, h / 2);
    if (st.frame) {
        b.shape(x, y + 1 * u, w, h, ShapeStyle{mm::packColor(0, 0, 0, 120), 0, r + 2 * u, 0, 6 * u});
        b.shape(x - 1.5f * u, y - 1.5f * u, w + 3 * u, h + 3 * u, ShapeStyle{mm::packColor(4, 4, 6, 220), withAlpha(PANEL_EDGE, 0.8f), r + 1.5f * u,
                                                                          std::max(1.0f, 0.8f * u)});
    }
    b.shape(x, y, w, h, ShapeStyle{st.back, 0, r, 0, 1, 0.8f});
    if (chip > k) b.shape(x, y, w * std::min(chip, 1.0f), h, ShapeStyle{CHIP, 0, r, 0, 1, 0.85f});
    if (k > 0) {
        b.shape(x, y, std::max(w * k, 2 * r), h, ShapeStyle{st.fill, 0, r, 0, 1, st.gradient});
        // glossy top third
        b.shape(x + r * 0.5f, y + h * 0.08f, std::max(w * k - r, 0.0f), h * 0.3f, ShapeStyle{mm::packColor(255, 255, 255, 46), 0, h * 0.15f});
    }
    if (shield > 0) {
        const float sw = w * std::min(shield, 1.0f);
        b.shape(x, y + h * 0.55f, sw, h * 0.45f, ShapeStyle{SHIELD, 0, r * 0.6f, 0, 1, 0.8f});
    }
    for (int i = 1; i < st.segments; ++i) {
        const float sx = x + w * float(i) / float(st.segments);
        b.shape(sx - 0.75f * u, y, 1.5f * u, h, ShapeStyle{mm::packColor(4, 4, 6, 220)});
    }
}

float Kit::keycapWidth(std::string_view key, float h) const {
    TextStyle st = label(0);
    st.size = h * 0.62f;
    return std::max(h, font.measure(key, st) + h * 0.7f);
}

float Kit::keycap(std::string_view key, float x, float y, float h, uint32_t textColor) const {
    TextStyle st = label(0, textColor);
    st.size = h * 0.62f, st.tracking = 0.03f, st.shadow = 0;
    const float w = keycapWidth(key, h);
    const float r = std::min(4 * u, h * 0.3f);
    b.shape(x, y + 1.5f * u, w, h, ShapeStyle{mm::packColor(0, 0, 0, 150), 0, r, 0, 3 * u});
    b.shape(x, y, w, h, ShapeStyle{mm::packColor(52, 50, 48, 245), mm::packColor(150, 132, 104, 220), r, std::max(1.0f, u), 1, 0.65f});
    b.shape(x + r * 0.5f, y + std::max(1.0f, u), w - r, std::max(1.0f, u), ShapeStyle{mm::packColor(255, 255, 255, 40)});
    font.draw(b, key, x + w / 2, y + h / 2, st.at(mm::Align::Center, mm::VAlign::Middle));
    return w;
}

void Kit::icon(HudIcon i, float cx, float cy, float size, uint32_t color) const {
    float uv[4];
    iconInfo.uv(i, uv);
    b.draw(icons, double(cx), double(cy), size, size, {uv[0], uv[1], uv[2], uv[3]}, color);
}

void Kit::glow(float x, float y, float w, float h, uint32_t color, float spread, float radius) const {
    b.shape(x - spread * 0.5f, y - spread * 0.5f, w + spread, h + spread, ShapeStyle{color, 0, radius * u + spread * 0.5f, 0, spread});
}

void Kit::diamond(float cx, float cy, float size, uint32_t color, uint32_t border) const {
    const float e = size / std::sqrt(2.0f);
    b.shape(cx - e / 2, cy - e / 2, e, e, ShapeStyle{color, border, 0.12f * e, border ? std::max(1.0f, u) : 0.0f}, mm::PI / 4);
}

void Kit::ornament(float cx, float y, float w, uint32_t color) const {
    const int steps = 10;
    const float half = w / 2, t = std::max(1.0f, u);
    for (int i = 0; i < steps; ++i) {  // each half fades toward its end
        const float a = 1.0f - float(i) / float(steps);
        const float seg = half / float(steps);
        b.shape(cx + float(i) * seg, y - t / 2, seg + 0.5f, t, ShapeStyle{withAlpha(color, a)});
        b.shape(cx - float(i + 1) * seg, y - t / 2, seg + 0.5f, t, ShapeStyle{withAlpha(color, a)});
    }
    diamond(cx, y, 9 * u, mm::packColor(20, 18, 16, 240), color);
}

void Kit::band(float y, float h, float screenW, float alpha) const {
    b.shape(-40 * u, y, screenW + 80 * u, h, ShapeStyle{withAlpha(mm::packColor(4, 4, 6, 190), alpha), 0, 0, 0, h * 0.6f});
}

void Kit::pill(float x, float y, float w, float h, float alpha) const {
    b.shape(x, y + 1 * u, w, h, ShapeStyle{withAlpha(SHADOW, alpha * 0.8f), 0, h / 2, 0, 6 * u});
    b.shape(x, y, w, h, ShapeStyle{withAlpha(mm::packColor(10, 11, 14, 200), alpha), withAlpha(PANEL_EDGE, alpha), h / 2, std::max(1.0f, u), 1, 0.8f});
}

}  // namespace game::hud

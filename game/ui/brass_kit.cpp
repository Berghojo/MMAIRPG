#include "game/ui/brass_kit.hpp"

#include <algorithm>
#include <cmath>

namespace game::hud::brass {
using namespace mm;

uint32_t packed(const Vec3& colour, float level) {
    const auto channel = [&](float c) { return uint8_t(std::clamp(c * level, 0.0f, 1.0f) * 255); };
    return packColor(channel(colour.x), channel(colour.y), channel(colour.z));
}

void drawDisc(const Kit& K, float x, float y, float size, uint32_t fill, uint32_t border, float width, float gradient) {
    K.b.shape(x - size / 2, y - size / 2, size, size, ShapeStyle{fill, border, size / 2, width, 1, gradient});
}

void drawGlow(const Kit& K, float x, float y, float size, uint32_t colour, float softness) {
    K.b.shape(x - size / 2, y - size / 2, size, size, ShapeStyle{colour, 0, size / 2, 0, softness});
}

void drawGear(const Kit& K, float x, float y, float size, int teeth, float turn, uint32_t colour) {
    const float tooth = size * PI / float(teeth) * 0.5f, height = size * 0.09f;
    for (int k = 0; k < teeth; ++k) {
        const float angle = turn + float(k) * 2 * PI / float(teeth), reach = size / 2 + height * 0.3f;
        const float cx = x + std::sin(angle) * reach, cy = y - std::cos(angle) * reach;
        K.b.shape(cx - tooth / 2, cy - height / 2, tooth, height, ShapeStyle{colour, BRASS_DARK, height * 0.2f, std::max(1.0f, K.u * 0.7f), 1, 0.75f}, angle);
    }
    drawDisc(K, x, y, size, colour, BRASS_DARK, std::max(1.0f, K.u), 0.6f);
}

void drawRivet(const Kit& K, float x, float y) {
    drawDisc(K, x, y + K.u, 9 * K.u, packColor(0, 0, 0, 140));
    drawDisc(K, x, y, 8 * K.u, BRASS_LIGHT, BRASS_DARK, std::max(1.0f, K.u), 0.5f);
}

void drawEngravedFrame(const Kit& K, const HeroBox& box) {
    const float u = K.u, line = std::max(1.0f, u);
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{0, BRASS, 8 * u, 4 * u, 1, 0.7f});
    K.b.shape(box.x + 1.2f * u, box.y + 1.2f * u, box.w - 2.4f * u, box.h - 2.4f * u, ShapeStyle{0, withAlpha(BRASS_LIGHT, 0.75f), 7 * u, line});
    K.b.shape(box.x + 8 * u, box.y + 8 * u, box.w - 16 * u, box.h - 16 * u, ShapeStyle{0, withAlpha(BRASS, 0.45f), 5 * u, line});
    constexpr float NOTCH_STEP = 14, NOTCH = 4;
    const int notches = int((box.w - 80 * u) / (NOTCH_STEP * u));
    const float start = box.x + (box.w - float(notches - 1) * NOTCH_STEP * u) / 2;
    for (int k = 0; k < notches; ++k)
        for (const float y : {box.y + 5 * u, box.y + box.h - 5 * u})
            K.b.shape(start + float(k) * NOTCH_STEP * u - NOTCH * u / 2, y - line / 2, NOTCH * u, line, ShapeStyle{withAlpha(BRASS_LIGHT, 0.5f)});
    for (const float x : {box.x + 9 * u, box.x + box.w - 9 * u})
        for (const float y : {box.y + 9 * u, box.y + box.h - 9 * u}) {
            K.diamond(x, y, 17 * u, BRASS_DARK, BRASS_LIGHT);
            drawRivet(K, x, y);
        }
}

void drawWindow(const Kit& K, const HeroBox& box) {
    K.b.shape(box.x, box.y, box.w, box.h, ShapeStyle{WINDOW, 0, 8 * K.u, 0, 1, 0.7f});
    drawEngravedFrame(K, box);
}

void TextColumn::heading(const std::string& text, uint32_t colour) {
    if (y > bottom) return;
    if (!measuring) K.text(text, x, y, K.label(12, colour));
    y += 21 * K.u;
}

void TextColumn::line(const std::string& text, uint32_t colour, float size) {
    if (y + size * K.u > bottom) return;
    const TextStyle style = K.body(size, colour);
    y += (measuring ? K.font.wrappedHeight(text, w, style) : K.font.drawWrapped(K.b, text, x, y, w, style)) + 10 * K.u;
}

void TextColumn::bullet(const std::string& text, uint32_t colour, uint32_t mark) {
    if (y + 15 * K.u > bottom) return;
    K.diamond(x + 5 * K.u, y + 7 * K.u, 8 * K.u, mark);
    y += K.font.drawWrapped(K.b, text, x + 17 * K.u, y, w - 17 * K.u, K.body(14, colour)) + 10 * K.u;
}

}  // namespace game::hud::brass

#include "game/content/skill_icons.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/image.hpp"
#include "game/content/asset_paths.hpp"

namespace game {
using mm::Vec2;
using mm::Vec3;

namespace {

constexpr int SMALLEST_CELL = 16;
constexpr float HALF_CARD = 0.97f, CORNER = 0.17f;
constexpr float RIM = 0.025f, FRAME = 0.085f, GROOVE = 0.03f, INNER_SHADE = 0.12f;
const Vec3 INK{0.03f, 0.025f, 0.02f}, FRAME_METAL{0.50f, 0.42f, 0.30f}, MISSING{0.16f, 0.16f, 0.2f};

const mm::DecodedImage& paintedSheet() {
    static const mm::DecodedImage sheet = [] {
        mm::DecodedImage image;
        const std::string path = resolveAssetPath("abilities/icons.png");
        if (!mm::loadPngFile(path, image)) std::fprintf(stderr, "Bilder der Faehigkeiten fehlen: %s\n", path.c_str());
        return image;
    }();
    return sheet;
}

/** Mean of the painted pixels between two corners, given in pixels of the sheet. */
Vec3 meanColour(const mm::DecodedImage& sheet, Vec2 from, Vec2 to) {
    const int x0 = int(from.x), y0 = int(from.y);
    const int x1 = std::clamp(int(std::ceil(to.x)), x0 + 1, sheet.width), y1 = std::clamp(int(std::ceil(to.y)), y0 + 1, sheet.height);
    Vec3 sum;
    float weight = 0;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const float share = (std::min(to.x, float(x + 1)) - std::max(from.x, float(x))) * (std::min(to.y, float(y + 1)) - std::max(from.y, float(y)));
            const uint8_t* p = &sheet.rgba[(size_t(y) * size_t(sheet.width) + size_t(x)) * 4];
            sum = sum + Vec3{float(p[0]), float(p[1]), float(p[2])} * share;
            weight += share;
        }
    return sum * (1.0f / (255.0f * std::max(weight, 1e-6f)));
}

Vec3 mix(Vec3 a, Vec3 b, float t) { return a + (b - a) * t; }

float roundedCard(Vec2 p) {
    const Vec2 q{std::abs(p.x) - HALF_CARD + CORNER, std::abs(p.y) - HALF_CARD + CORNER};
    return mm::length(Vec2{std::max(q.x, 0.0f), std::max(q.y, 0.0f)}) + std::min(std::max(q.x, q.y), 0.0f) - CORNER;
}

struct Pen {
    int cell;
    float covered(float distance) const { return std::clamp(0.5f - distance * float(cell) * 0.5f, 0.0f, 1.0f); }
};

Vec3 framed(Vec3 picture, Vec2 p, const Pen& pen) {
    const float depth = roundedCard(p);
    const float shade = std::clamp((depth + FRAME + INNER_SHADE) / INNER_SHADE, 0.0f, 1.0f);
    const float fromAbove = std::clamp(0.5f + (p.y - p.x) * 0.45f, 0.0f, 1.0f);
    Vec3 colour = picture * (1.0f - 0.55f * shade * shade);
    colour = mix(colour, INK, 1 - pen.covered(depth + FRAME));
    colour = mix(colour, FRAME_METAL * (0.45f + 0.95f * fromAbove), 1 - pen.covered(depth + FRAME - GROOVE));
    return mix(colour, INK, 1 - pen.covered(depth + RIM));
}

void writePixel(uint8_t* out, Vec3 colour, float alpha) {
    const float channels[4] = {colour.x, colour.y, colour.z, alpha};
    for (int k = 0; k < 4; ++k) out[k] = uint8_t(std::lround(std::clamp(channels[k], 0.0f, 1.0f) * 255));
}

void paintIcon(IconAtlas& atlas, int column, int row) {
    const mm::DecodedImage& sheet = paintedSheet();
    const Vec2 step{float(sheet.width) / float(atlas.width()), float(sheet.height) / float(atlas.height())};
    const Pen pen{atlas.cell};
    for (int y = 0; y < atlas.cell; ++y)
        for (int x = 0; x < atlas.cell; ++x) {
            const int px = column * atlas.cell + x, py = row * atlas.cell + y;
            const Vec2 from{float(px) * step.x, float(py) * step.y};
            const Vec3 picture = sheet.rgba.empty() ? MISSING * (1.0f + 0.1f * float(row * atlas.cols + column)) : meanColour(sheet, from, from + step);
            const Vec2 p{(float(x) + 0.5f) / float(atlas.cell) * 2 - 1, 1 - (float(y) + 0.5f) / float(atlas.cell) * 2};
            writePixel(&atlas.rgba[(size_t(py) * size_t(atlas.width()) + size_t(px)) * 4], framed(picture, p, pen), pen.covered(roundedCard(p)));
        }
}

}  // namespace

std::array<float, 4> IconAtlas::uv(int index) const {
    const int cx = index % std::max(1, cols), cy = index / std::max(1, cols);
    const float w = float(std::max(1, width())), h = float(std::max(1, height()));
    return {(float(cx * cell) + 0.5f) / w, (float(cy * cell) + 0.5f) / h, (float((cx + 1) * cell) - 0.5f) / w, (float((cy + 1) * cell) - 0.5f) / h};
}

IconAtlas buildSkillIcons(int cell) {
    IconAtlas atlas;
    atlas.cell = std::max(SMALLEST_CELL, cell);
    atlas.cols = SKILL_SLOTS;
    atlas.rows = int(ClassId::Count);
    atlas.rgba.assign(size_t(atlas.width()) * size_t(atlas.height()) * 4, 0);
    for (int row = 0; row < atlas.rows; ++row)
        for (int column = 0; column < atlas.cols; ++column) paintIcon(atlas, column, row);
    return atlas;
}

}  // namespace game

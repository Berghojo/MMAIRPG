#include "engine/gfx/atlas.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace mm {

void Painter::set(int x, int y, uint32_t hex, uint8_t a) {
    if (!inside(x, y)) return;
    const size_t i = idx(x, y);
    px_[i] = uint8_t(hex >> 16);
    px_[i + 1] = uint8_t(hex >> 8);
    px_[i + 2] = uint8_t(hex);
    px_[i + 3] = a;
}

int64_t Painter::get(int x, int y) const {
    if (!inside(x, y)) return -1;
    const size_t i = idx(x, y);
    if (px_[i + 3] == 0) return -1;
    return (int64_t(px_[i]) << 16) | (int64_t(px_[i + 1]) << 8) | px_[i + 2];
}

uint8_t Painter::alpha(int x, int y) const { return inside(x, y) ? px_[idx(x, y) + 3] : 0; }

void Painter::rect(int x, int y, int w, int h, uint32_t hex, uint8_t a) {
    for (int j = y; j < y + h; ++j)
        for (int i = x; i < x + w; ++i) set(i, j, hex, a);
}

void Painter::circle(double cx, double cy, double r, uint32_t hex, uint8_t a) { ellipse(cx, cy, r, r, hex, a); }

void Painter::ellipse(double cx, double cy, double rx, double ry, uint32_t hex, uint8_t a) {
    for (int y = int(std::floor(cy - ry)); y <= int(std::ceil(cy + ry)); ++y)
        for (int x = int(std::floor(cx - rx)); x <= int(std::ceil(cx + rx)); ++x) {
            const double dx = (x + 0.5 - cx) / rx, dy = (y + 0.5 - cy) / ry;
            if (dx * dx + dy * dy <= 1) set(x, y, hex, a);
        }
}

void Painter::line(int x0, int y0, int x1, int y1, uint32_t hex, uint8_t a) {
    const int steps = std::max({std::abs(x1 - x0), std::abs(y1 - y0), 1});
    for (int s = 0; s <= steps; ++s) {
        const double t = double(s) / steps;
        set(int(std::lround(x0 + (x1 - x0) * t)), int(std::lround(y0 + (y1 - y0) * t)), hex, a);
    }
}

void Painter::outline(uint32_t hex) {
    std::vector<uint8_t> solid(size_t(size_ * size_));
    for (int y = 0; y < size_; ++y)
        for (int x = 0; x < size_; ++x) solid[size_t(y * size_ + x)] = alpha(x, y) > 0;
    auto at = [&](int x, int y) { return inside(x, y) && solid[size_t(y * size_ + x)]; };
    for (int y = 0; y < size_; ++y)
        for (int x = 0; x < size_; ++x)
            if (!at(x, y) && (at(x - 1, y) || at(x + 1, y) || at(x, y - 1) || at(x, y + 1))) set(x, y, hex);
}

SpriteAtlas::SpriteAtlas(int size, int cell, uint32_t seed)
    : size_(size), cell_(cell), cols_(size / cell), seed_(seed), pixels_(size_t(size) * size_t(size) * 4) {}

int SpriteAtlas::add(const std::string& name, int count, const PaintFn& paint) {
    if (has(name)) throw std::runtime_error("Sprite existiert bereits: " + name);
    if (next_ + count > capacity()) throw std::runtime_error("Sprite-Atlas ist voll");
    const int index = next_;
    for (int f = 0; f < count; ++f) {
        const int cellIndex = index + f;
        Painter p(pixels_, size_, (cellIndex % cols_) * cell_, (cellIndex / cols_) * cell_, cell_);
        Rng rng(hashString(name) ^ (seed_ * 7919u) ^ (uint32_t(f) * 104729u));
        paint(p, f, rng);
    }
    entries_[name] = {index, count};
    next_ += count;
    return index;
}

int SpriteAtlas::index(const std::string& name) const {
    auto it = entries_.find(name);
    if (it == entries_.end()) throw std::runtime_error("Unbekannter Sprite: " + name);
    return it->second.index;
}

int SpriteAtlas::count(const std::string& name) const {
    auto it = entries_.find(name);
    return it == entries_.end() ? 0 : it->second.count;
}

UvRect SpriteAtlas::uv(int index) const {
    const float s = float(size_);
    const float x = float((index % cols_) * cell_), y = float((index / cols_) * cell_);
    return {x / s, y / s, (x + cell_) / s, (y + cell_) / s};
}

UvRect SpriteAtlas::uvOf(const std::string& name, int frame) const {
    auto it = entries_.find(name);
    if (it == entries_.end()) throw std::runtime_error("Unbekannter Sprite: " + name);
    return uv(it->second.index + frame % it->second.count);
}

}  // namespace mm

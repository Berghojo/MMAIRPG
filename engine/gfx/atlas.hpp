#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/core/rng.hpp"

namespace mm {

using UvRect = std::array<float, 4>;  // u0 v0 u1 v1

/** Pixel painter for one atlas cell. Colours are 0xRRGGBB plus separate alpha. */
class Painter {
public:
    Painter(std::vector<uint8_t>& px, int stride, int ox, int oy, int size) : px_(px), stride_(stride), ox_(ox), oy_(oy), size_(size) {}

    int size() const { return size_; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < size_ && y < size_; }
    void set(int x, int y, uint32_t hex, uint8_t a = 255);
    /** 0xRRGGBB or -1 if transparent. */
    int64_t get(int x, int y) const;
    uint8_t alpha(int x, int y) const;
    void fill(uint32_t hex, uint8_t a = 255) { rect(0, 0, size_, size_, hex, a); }
    void rect(int x, int y, int w, int h, uint32_t hex, uint8_t a = 255);
    void circle(double cx, double cy, double r, uint32_t hex, uint8_t a = 255);
    void ellipse(double cx, double cy, double rx, double ry, uint32_t hex, uint8_t a = 255);
    void line(int x0, int y0, int x1, int y1, uint32_t hex, uint8_t a = 255);
    /** 1px outline around all opaque pixels. */
    void outline(uint32_t hex);

private:
    size_t idx(int x, int y) const { return (size_t(oy_ + y) * size_t(stride_) + size_t(ox_ + x)) * 4; }
    std::vector<uint8_t>& px_;
    int stride_, ox_, oy_, size_;
};

using PaintFn = std::function<void(Painter&, int frame, Rng&)>;

/**
 * Procedural texture atlas: every sprite is painted by code at startup (no image files).
 * Multi-cell sprites (variants / animation frames) occupy consecutive cells, so a shader
 * can animate with `index + frame`. CPU only - the renderer uploads `pixels()`.
 */
class SpriteAtlas {
public:
    explicit SpriteAtlas(int size = 512, int cell = 16, uint32_t seed = 1);

    int add(const std::string& name, int count, const PaintFn& paint);
    bool has(const std::string& name) const { return entries_.count(name) != 0; }
    int index(const std::string& name) const;
    int count(const std::string& name) const;
    UvRect uv(int index) const;
    UvRect uvOf(const std::string& name, int frame = 0) const;

    int size() const { return size_; }
    int cell() const { return cell_; }
    int cols() const { return cols_; }
    int used() const { return next_; }
    int capacity() const { return cols_ * cols_; }
    const std::vector<uint8_t>& pixels() const { return pixels_; }

private:
    struct Entry {
        int index, count;
    };
    int size_, cell_, cols_;
    uint32_t seed_;
    int next_ = 0;
    std::vector<uint8_t> pixels_;
    std::unordered_map<std::string, Entry> entries_;
};

}  // namespace mm

#pragma once
#include <memory>
#include <string_view>
#include <unordered_map>

#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"

namespace mm {

enum class Align { Left, Center, Right };

/**
 * Built-in 5x7 pixel font (upper case, digits, punctuation, German umlauts), defined as
 * ASCII art in code and rasterized into a small texture - no font files needed.
 * Lower case letters are rendered as upper case. Text is UTF-8.
 */
class PixelFont {
public:
    PixelFont();

    static constexpr int GLYPH_W = 5, GLYPH_H = 7, ADVANCE = 6, LINE = 9;

    /** Width in units of the batch's coordinate space. */
    float measure(std::string_view utf8, float scale) const;
    /** (x, y) = top edge; with Align::Center x is the centre. */
    void draw(SpriteBatch& batch, std::string_view utf8, double x, double y, float scale, uint32_t color,
              Align align = Align::Left, uint32_t shadow = 0xc0000000u) const;

    const Texture& texture() const { return *texture_; }

private:
    std::unique_ptr<Texture> texture_;
    std::unordered_map<char32_t, UvRect> glyphs_;
};

/** Decodes one UTF-8 code point and advances `i`. Invalid bytes yield '?'. */
char32_t nextCodepoint(std::string_view s, size_t& i);

}  // namespace mm

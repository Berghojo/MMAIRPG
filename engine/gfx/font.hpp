#pragma once
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "engine/gfx/font_atlas.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"

namespace mm {

enum class Align { Left, Center, Right };
/** What `y` refers to: the top of the capitals, their middle (centring in boxes) or the baseline. */
enum class VAlign { Top, Middle, Baseline };

/** How one run of text looks. Sizes are device pixels (em size); colours packed RGBA (packColor). */
struct TextStyle {
    FontFace face = FontFace::Body;
    float size = 16;
    uint32_t color = 0xffffffffu;
    Align align = Align::Left;
    VAlign valign = VAlign::Top;
    float tracking = 0;       // extra advance per glyph, em units (0.08 = airy capitals)
    float weight = 0;         // px of extra stroke (faux bold); negative = lighter
    uint32_t outline = 0;     // 0 = none
    float outlineWidth = 0;   // px
    uint32_t shadow = 0;      // drop shadow colour, 0 = none
    float shadowX = 0, shadowY = 1, shadowBlur = 2;  // px

    TextStyle& at(Align a, VAlign v = VAlign::Top) { align = a, valign = v; return *this; }
    TextStyle& sized(float px) { size = px; return *this; }
    TextStyle& tint(uint32_t c) { color = c; return *this; }
    TextStyle& outlined(uint32_t c, float px) { outline = c, outlineWidth = px; return *this; }
    TextStyle& shadowed(uint32_t c, float dx, float dy, float blur) { shadow = c, shadowX = dx, shadowY = dy, shadowBlur = blur; return *this; }
};

/**
 * UI text: the FontAtlas (three faces baked into one distance field) as an R8 texture, drawn through the
 * SpriteBatch's SDF mode. Any size, outlines and soft shadows come from the same atlas; all text of a frame
 * shares one texture, so it batches with the HUD's procedural panels.
 */
class Font {
public:
    explicit Font(const std::string& dir, JobSystem* jobs = nullptr);

    float measure(std::string_view utf8, const TextStyle& st) const { return atlas_.measure(st.face, utf8, st.size, st.tracking); }
    float capHeight(const TextStyle& st) const { return atlas_.capHeight(st.face, st.size); }
    float lineHeight(const TextStyle& st) const { return atlas_.lineHeight(st.face, st.size); }
    /** Draws one line; x by `align`, y by `valign`. Returns the drawn width. */
    float draw(SpriteBatch& batch, std::string_view utf8, float x, float y, const TextStyle& st) const;
    /** Shrinks the style's size until the text fits `maxWidth` (not below `minSize`). */
    TextStyle fit(std::string_view utf8, TextStyle st, float maxWidth, float minSize) const;
    /** Word-wrapped paragraph from (x, y) (top of the first line); returns the height used. */
    float drawWrapped(SpriteBatch& batch, std::string_view utf8, float x, float y, float maxWidth, const TextStyle& st,
                      float lineSpacing = 1.15f) const;
    float wrappedHeight(std::string_view utf8, float maxWidth, const TextStyle& st, float lineSpacing = 1.15f) const;

    const FontAtlas& atlas() const { return atlas_; }
    const Texture& texture() const { return *texture_; }

private:
    FontAtlas atlas_;
    std::unique_ptr<Texture> texture_;
};

}  // namespace mm

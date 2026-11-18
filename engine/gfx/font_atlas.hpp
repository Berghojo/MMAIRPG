#pragma once
// GPU-free font atlas: TrueType faces (stb_truetype) baked into one single-channel signed distance field
// atlas, plus the metrics and kerning needed to lay text out. The client uploads `pixels()` as an R8 texture
// and draws glyph quads with an SDF shader (engine/gfx/font.*), so one bake serves every text size, outlines,
// glows and drop shadows. A face whose file is missing falls back to the built-in 5x7 pixel glyphs (also
// distance-field baked) so headless tools and stripped installs still show text.
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mm {

class JobSystem;

/** The UI's type faces: Body = running text and numbers, Bold = labels/values, Display = titles and names. */
enum class FontFace : uint8_t { Body, Bold, Display, Count };
inline constexpr int FONT_FACES = int(FontFace::Count);

/** Decodes one UTF-8 code point and advances `i`. Invalid bytes yield '?'. */
char32_t nextCodepoint(std::string_view s, size_t& i);

struct GlyphQuad {
    float x0, y0, x1, y1;  // screen rectangle (y down), pixels
    float u0, v0, u1, v1;  // atlas texture coordinates
};

class FontAtlas {
public:
    /** Em size the glyphs are baked at, and the distance field's reach outside/inside the outline (atlas px). */
    static constexpr int BAKE_PX = 44;
    static constexpr int SPREAD = 7;

    /** Bakes the three faces from `dir` (Cinzel.ttf, BarlowSemiCondensed-{Medium,Bold}.ttf). Missing or
     *  unreadable files fall back to the pixel glyphs (see fromFile()). `jobs` (optional) bakes in parallel. */
    explicit FontAtlas(const std::string& dir, JobSystem* jobs = nullptr);

    int width() const { return width_; }
    int height() const { return height_; }
    /** width * height bytes: 128 = on the outline, larger = inside; one unit = 1 / distanceScale() atlas px. */
    const std::vector<uint8_t>& pixels() const { return pixels_; }
    /** Distance-field units per atlas pixel (stb's pixel_dist_scale). */
    static constexpr float distanceScale() { return 127.0f / float(SPREAD); }
    /** True if the face came from its TrueType file (false: pixel fallback). */
    bool fromFile(FontFace f) const { return faces_[size_t(f)].fromFile; }

    // ---- metrics in pixels for an em size of `px` (positive down from the baseline for descent)
    float ascent(FontFace f, float px) const { return faces_[size_t(f)].ascent * px; }
    float descent(FontFace f, float px) const { return faces_[size_t(f)].descent * px; }
    float capHeight(FontFace f, float px) const { return faces_[size_t(f)].capHeight * px; }
    float lineHeight(FontFace f, float px) const { const Face& F = faces_[size_t(f)]; return (F.ascent + F.descent + F.lineGap) * px; }
    /** Horizontal kerning between two code points, in em units (0 for unknown pairs). */
    float kerning(FontFace f, char32_t a, char32_t b) const;
    bool hasGlyph(FontFace f, char32_t cp) const { return findGlyph(f, cp) != nullptr; }

    /** Width of one line at em size `px`; `tracking` = extra advance per glyph in em units. */
    float measure(FontFace f, std::string_view utf8, float px, float tracking = 0) const;
    /** Lays out one line with its baseline at (x, y) and calls quad(GlyphQuad) per visible glyph. */
    template <class F>
    void layout(FontFace f, std::string_view utf8, float x, float y, float px, float tracking, F&& quad) const;
    /** Splits `utf8` at spaces so no line is wider than `maxWidth` (a single long word stays whole). */
    std::vector<std::string> wrap(FontFace f, std::string_view utf8, float px, float maxWidth, float tracking = 0) const;

private:
    struct Glyph {
        float advance = 0;               // em units
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // quad relative to the pen at the baseline, em units (y down)
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        bool visible = false;
    };
    struct Face {
        float ascent = 0.8f, descent = 0.2f, lineGap = 0.1f, capHeight = 0.7f;  // em units
        std::array<Glyph, 256> latin{};  // U+0000..U+00FF (index = code point)
        std::array<bool, 256> hasLatin{};
        std::unordered_map<char32_t, Glyph> other;
        std::unordered_map<uint32_t, float> kern;  // (a << 16 | b) -> em units, printable ASCII pairs only
        bool fromFile = false;
    };
    const Glyph* findGlyph(FontFace f, char32_t cp) const;
    const Glyph& glyphOrFallback(FontFace f, char32_t cp) const;

    std::array<Face, FONT_FACES> faces_{};
    std::vector<uint8_t> pixels_;
    int width_ = 0, height_ = 0;
};

template <class F>
void FontAtlas::layout(FontFace f, std::string_view s, float x, float y, float px, float tracking, F&& quad) const {
    char32_t prev = 0;
    for (size_t i = 0; i < s.size();) {
        const char32_t cp = nextCodepoint(s, i);
        if (prev) x += kerning(f, prev, cp) * px;
        const Glyph& g = glyphOrFallback(f, cp);
        if (g.visible) quad(GlyphQuad{x + g.x0 * px, y + g.y0 * px, x + g.x1 * px, y + g.y1 * px, g.u0, g.v0, g.u1, g.v1});
        x += (g.advance + tracking) * px;
        prev = cp;
    }
}

}  // namespace mm

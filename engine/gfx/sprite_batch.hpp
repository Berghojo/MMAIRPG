#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "engine/gfx/camera.hpp"
#include "engine/gfx/gl.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/texture.hpp"

namespace mm {

using UvRect = std::array<float, 4>;  // u0 v0 u1 v1

/** Procedural shape for SpriteBatch::shape(): a rounded box with an optional border, vertical gradient,
 *  soft edge (glow / drop shadow) and a pie mask (cooldown sweeps). All sizes in device pixels. */
struct ShapeStyle {
    uint32_t fill = 0xffffffffu;   // packed RGBA (top colour when `gradient` != 1)
    uint32_t border = 0;           // packed RGBA of the border band
    float radius = 0;              // corner radius (min(w, h) / 2 = pill / circle)
    float borderWidth = 0;
    float softness = 1;            // edge transition width: 1 = anti-aliased, larger = blurred (glow, shadow)
    float gradient = 1;            // fill rgb multiplier at the bottom edge (1 = flat)
    float sweep = -1;              // >= 0: only the part clockwise from 12 o'clock up to this fraction (0..1) is drawn
};

/** Signed-distance text quad parameters (see Font). */
struct SdfStyle {
    uint32_t outline = 0;      // packed RGBA of the outline
    float outlineWidth = 0;    // device px
    float dilate = 0;          // device px; > 0 makes strokes heavier
    float softness = 1;        // edge transition (device px): 1 = crisp, larger = blurred (shadows, glow)
    float unitsPerValue = 14;  // atlas px per unit of the normalised distance value (FontAtlas: 255 / distanceScale)
};

/**
 * Instanced sprite batch: one draw call per run of equal texture + blend mode. Besides textured sprites it
 * draws signed-distance glyphs and procedural rounded boxes in the same run (the shape mode ignores the
 * texture, so panels between text don't break the batch).
 * Positions are world px (centre); the batch subtracts the camera's render origin.
 */
class SpriteBatch {
public:
    explicit SpriteBatch(gl::GLuint quad, int capacity = 16384);
    ~SpriteBatch();

    void begin(const Camera2D& camera);
    void setBlend(BlendMode mode);
    /** Negative width mirrors horizontally. */
    void draw(const Texture& tex, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color = 0xffffffffu, float rotation = 0);
    /** A glyph from a distance-field atlas, `color` fill. */
    void glyph(const Texture& atlas, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, const SdfStyle& style);
    /** A rounded box with its top-left corner at (x, y). */
    void shape(float x, float y, float w, float h, const ShapeStyle& style, float rotation = 0);
    /** Plain filled rectangle (top-left corner). */
    void rect(float x, float y, float w, float h, uint32_t color) { shape(x, y, w, h, ShapeStyle{color, 0, 0, 0, 0}); }
    /** Draws only inside this box (top-left corner, unzoomed screen pixels) until unclip(). */
    void clip(float x, float y, float w, float h);
    void unclip();
    void flush();
    void end() { flush(); }

    /** Snap unrotated sprites to whole device pixels. */
    bool pixelSnap = true;

private:
    enum Mode : int { Textured = 0, Sdf = 1, Shape = 2 };
    void push(const Texture* tex, double cx, double cy, float w, float h, const UvRect& uv, uint32_t color, float rotation, uint32_t color2,
              int mode, const std::array<float, 4>& params);
    static constexpr int FLOATS = 16;
    Shader shader_;
    std::unique_ptr<Texture> white_;
    gl::GLuint vao_ = 0, buffer_ = 0;
    std::vector<float> data_;
    int capacity_, count_ = 0;
    const Texture* texture_ = nullptr;
    BlendMode blend_ = BlendMode::Alpha;
    const Camera2D* camera_ = nullptr;
};

}  // namespace mm

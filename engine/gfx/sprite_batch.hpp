#pragma once
#include <cstdint>
#include <vector>

#include <array>
#include "engine/gfx/camera.hpp"
#include "engine/gfx/gl.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/texture.hpp"

namespace mm {

using UvRect = std::array<float, 4>;  // u0 v0 u1 v1

/**
 * Instanced sprite batch: one draw call per run of equal texture + blend mode.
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
    void flush();
    void end() { flush(); }

    /** Snap unrotated sprites to whole device pixels. */
    bool pixelSnap = true;

private:
    static constexpr int FLOATS = 10;
    Shader shader_;
    gl::GLuint vao_ = 0, buffer_ = 0;
    std::vector<float> data_;
    int capacity_, count_ = 0;
    const Texture* texture_ = nullptr;
    BlendMode blend_ = BlendMode::Alpha;
    const Camera2D* camera_ = nullptr;
};

}  // namespace mm

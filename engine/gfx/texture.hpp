#pragma once
#include <cstdint>

#include "engine/gfx/gl.hpp"

namespace mm {

enum class TexFormat { RGBA8, RG8, R8 };
enum class TexFilter { Nearest, Linear };

class Texture {
public:
    Texture(int width, int height, TexFormat fmt = TexFormat::RGBA8, TexFilter filter = TexFilter::Nearest, const void* data = nullptr);
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    void upload(const void* data);
    void resize(int width, int height);
    void bind(int unit) const;
    int width() const { return w_; }
    int height() const { return h_; }
    gl::GLuint handle() const { return tex_; }

private:
    void allocate(const void* data);
    gl::GLuint tex_ = 0;
    int w_, h_;
    gl::GLenum internal_, format_;
};

/** Offscreen colour target (framebuffer + texture). */
class RenderTarget {
public:
    RenderTarget(int width, int height, TexFilter filter);
    ~RenderTarget();
    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    void resize(int width, int height) { texture_.resize(width < 1 ? 1 : width, height < 1 ? 1 : height); }
    void bind() const;
    const Texture& texture() const { return texture_; }
    int width() const { return texture_.width(); }
    int height() const { return texture_.height(); }

private:
    Texture texture_;
    gl::GLuint fbo_ = 0;
};

}  // namespace mm

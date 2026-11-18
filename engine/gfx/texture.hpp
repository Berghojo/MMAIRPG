#pragma once
#include <cstdint>

#include "engine/gfx/gl.hpp"

namespace mm {

enum class TexFormat { RGBA8, RG8, R8 };
enum class TexFilter { Nearest, Linear };

/** Immutable-size RGBA8/RG8/R8 2D texture of the 2D UI path (font atlas, sprites). */
class Texture {
public:
    Texture(int width, int height, TexFormat fmt = TexFormat::RGBA8, TexFilter filter = TexFilter::Nearest, const void* data = nullptr);
    ~Texture();
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    void bind(int unit) const;
    int width() const { return w_; }
    int height() const { return h_; }
    gl::GLuint handle() const { return tex_; }

private:
    gl::GLuint tex_ = 0;
    int w_, h_;
    gl::GLenum internal_, format_;
};

}  // namespace mm

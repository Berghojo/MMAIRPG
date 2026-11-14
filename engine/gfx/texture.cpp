#include "engine/gfx/texture.hpp"

namespace mm {

Texture::Texture(int width, int height, TexFormat fmt, TexFilter filter, const void* data) : w_(width), h_(height) {
    switch (fmt) {
        case TexFormat::RG8: internal_ = gl::RG8; format_ = gl::RG; break;
        case TexFormat::R8: internal_ = gl::R8; format_ = gl::RED; break;
        default: internal_ = gl::RGBA8; format_ = gl::RGBA; break;
    }
    gl::GenTextures(1, &tex_);
    gl::BindTexture(gl::TEXTURE_2D, tex_);
    const gl::GLint f = filter == TexFilter::Linear ? gl::GLint(gl::LINEAR) : gl::GLint(gl::NEAREST);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, f);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, f);
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::GLint(gl::CLAMP_TO_EDGE));
    gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::GLint(gl::CLAMP_TO_EDGE));
    allocate(data);
}

Texture::~Texture() {
    if (tex_) gl::DeleteTextures(1, &tex_);
}

void Texture::allocate(const void* data) {
    gl::TexImage2D(gl::TEXTURE_2D, 0, gl::GLint(internal_), w_, h_, 0, format_, gl::UNSIGNED_BYTE, data);
}

void Texture::upload(const void* data) {
    gl::BindTexture(gl::TEXTURE_2D, tex_);
    gl::TexSubImage2D(gl::TEXTURE_2D, 0, 0, 0, w_, h_, format_, gl::UNSIGNED_BYTE, data);
}

void Texture::resize(int width, int height) {
    if (width == w_ && height == h_) return;
    w_ = width;
    h_ = height;
    gl::BindTexture(gl::TEXTURE_2D, tex_);
    allocate(nullptr);
}

void Texture::bind(int unit) const {
    gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(unit));
    gl::BindTexture(gl::TEXTURE_2D, tex_);
}

RenderTarget::RenderTarget(int width, int height, TexFilter filter) : texture_(width, height, TexFormat::RGBA8, filter) {
    gl::GenFramebuffers(1, &fbo_);
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, texture_.handle(), 0);
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
}

RenderTarget::~RenderTarget() {
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
}

void RenderTarget::bind() const {
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    gl::Viewport(0, 0, width(), height());
}

}  // namespace mm

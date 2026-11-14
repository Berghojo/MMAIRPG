#include "engine/gfx3d/gpu_resources.hpp"

#include <algorithm>
#include <stdexcept>

namespace mm {

GpuMesh::GpuMesh() {
    gl::GenVertexArrays(1, &vao_);
    gl::GenBuffers(1, &vbo_);
    gl::GenBuffers(1, &ibo_);
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::ARRAY_BUFFER, vbo_);
    gl::BindBuffer(gl::ELEMENT_ARRAY_BUFFER, ibo_);
    constexpr gl::GLsizei S = sizeof(Vertex3D);
    auto attr = [](gl::GLuint loc, int n, gl::GLenum type, bool norm, size_t off) {
        gl::EnableVertexAttribArray(loc);
        gl::VertexAttribPointer(loc, n, type, norm ? gl::TRUE_ : gl::FALSE_, S, reinterpret_cast<const void*>(off));
    };
    attr(0, 3, gl::FLOAT, false, 0);
    attr(1, 3, gl::FLOAT, false, 12);
    attr(2, 4, gl::BYTE, true, 24);
    attr(3, 4, gl::UNSIGNED_BYTE, true, 28);
    attr(4, 4, gl::UNSIGNED_BYTE, false, 32);
    gl::BindVertexArray(0);
}

GpuMesh::~GpuMesh() {
    gl::DeleteBuffers(1, &vbo_);
    gl::DeleteBuffers(1, &ibo_);
    gl::DeleteVertexArrays(1, &vao_);
}

void GpuMesh::upload(const MeshBuilder& mb) {
    gl::BindVertexArray(vao_);
    gl::BindBuffer(gl::ARRAY_BUFFER, vbo_);
    gl::BufferData(gl::ARRAY_BUFFER, gl::GLsizeiptr(mb.vertices.size() * sizeof(Vertex3D)), mb.vertices.data(), gl::STATIC_DRAW);
    gl::BindBuffer(gl::ELEMENT_ARRAY_BUFFER, ibo_);
    gl::BufferData(gl::ELEMENT_ARRAY_BUFFER, gl::GLsizeiptr(mb.indices.size() * 4), mb.indices.data(), gl::STATIC_DRAW);
    gl::BindVertexArray(0);
    count_ = gl::GLsizei(mb.indices.size());
}

void GpuMesh::draw() const {
    if (!count_) return;
    gl::BindVertexArray(vao_);
    gl::DrawElements(gl::TRIANGLES, count_, gl::UNSIGNED_INT, nullptr);
    gpuStats.drawCalls++;
    gpuStats.instances += count_ / 3;
}

TextureArray::TextureArray(const SpriteAtlas& atlas) : layers_(atlas.used()) {
    const int c = atlas.cell();
    gl::GenTextures(1, &tex_);
    gl::BindTexture(gl::TEXTURE_2D_ARRAY, tex_);
    gl::TexImage3D(gl::TEXTURE_2D_ARRAY, 0, gl::GLint(gl::RGBA8), c, c, layers_, 0, gl::RGBA, gl::UNSIGNED_BYTE, nullptr);
    std::vector<uint8_t> cell(size_t(c) * size_t(c) * 4);
    const auto& px = atlas.pixels();
    for (int l = 0; l < layers_; ++l) {
        const int ox = (l % atlas.cols()) * c, oy = (l / atlas.cols()) * c;
        for (int y = 0; y < c; ++y)
            for (int x = 0; x < c * 4; ++x) cell[size_t(y * c * 4 + x)] = px[(size_t(oy + y) * size_t(atlas.size()) + size_t(ox)) * 4 + size_t(x)];
        gl::TexSubImage3D(gl::TEXTURE_2D_ARRAY, 0, 0, 0, l, c, c, 1, gl::RGBA, gl::UNSIGNED_BYTE, cell.data());
    }
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MIN_FILTER, gl::GLint(gl::NEAREST_MIPMAP_LINEAR));
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAG_FILTER, gl::GLint(gl::NEAREST));
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_S, gl::GLint(gl::REPEAT));
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_WRAP_T, gl::GLint(gl::REPEAT));
    gl::TexParameteri(gl::TEXTURE_2D_ARRAY, gl::TEXTURE_MAX_LEVEL, 3);  // keep mips crisp-ish
    gl::GenerateMipmap(gl::TEXTURE_2D_ARRAY);
}

TextureArray::~TextureArray() { gl::DeleteTextures(1, &tex_); }

void TextureArray::bind(int unit) const {
    gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(unit));
    gl::BindTexture(gl::TEXTURE_2D_ARRAY, tex_);
}

Framebuffer::Framebuffer(int w, int h, gl::GLenum colorFormat, Depth depth)
    : w_(std::max(1, w)), h_(std::max(1, h)), colorFormat_(colorFormat), depth_(depth) {
    create();
}

Framebuffer::~Framebuffer() { destroy(); }

void Framebuffer::create() {
    gl::GenFramebuffers(1, &fbo_);
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    if (colorFormat_) {
        gl::GenTextures(1, &color_);
        gl::BindTexture(gl::TEXTURE_2D, color_);
        const bool isFloat = colorFormat_ == gl::RGBA16F || colorFormat_ == gl::RGB16F || colorFormat_ == gl::R11F_G11F_B10F;
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::GLint(colorFormat_), w_, h_, 0, gl::RGBA, isFloat ? gl::HALF_FLOAT : gl::UNSIGNED_BYTE, nullptr);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::GLint(gl::LINEAR));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::GLint(gl::LINEAR));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::GLint(gl::CLAMP_TO_EDGE));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::GLint(gl::CLAMP_TO_EDGE));
        gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::COLOR_ATTACHMENT0, gl::TEXTURE_2D, color_, 0);
    } else {
        gl::DrawBuffer(gl::NONE);
        gl::ReadBuffer(gl::NONE);
    }
    if (depth_ == Depth::Renderbuffer) {
        gl::GenRenderbuffers(1, &depthRb_);
        gl::BindRenderbuffer(gl::RENDERBUFFER, depthRb_);
        gl::RenderbufferStorage(gl::RENDERBUFFER, gl::DEPTH_COMPONENT24, w_, h_);
        gl::FramebufferRenderbuffer(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::RENDERBUFFER, depthRb_);
    } else if (depth_ == Depth::ShadowTexture) {
        gl::GenTextures(1, &depthTex_);
        gl::BindTexture(gl::TEXTURE_2D, depthTex_);
        gl::TexImage2D(gl::TEXTURE_2D, 0, gl::GLint(gl::DEPTH_COMPONENT24), w_, h_, 0, gl::DEPTH_COMPONENT, gl::UNSIGNED_INT, nullptr);
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MIN_FILTER, gl::GLint(gl::LINEAR));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_MAG_FILTER, gl::GLint(gl::LINEAR));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_S, gl::GLint(gl::CLAMP_TO_EDGE));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_WRAP_T, gl::GLint(gl::CLAMP_TO_EDGE));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_COMPARE_MODE, gl::GLint(gl::COMPARE_REF_TO_TEXTURE));
        gl::TexParameteri(gl::TEXTURE_2D, gl::TEXTURE_COMPARE_FUNC, gl::GLint(gl::LEQUAL));
        gl::FramebufferTexture2D(gl::FRAMEBUFFER, gl::DEPTH_ATTACHMENT, gl::TEXTURE_2D, depthTex_, 0);
    }
    if (gl::CheckFramebufferStatus(gl::FRAMEBUFFER) != gl::FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Framebuffer unvollstaendig");
    gl::BindFramebuffer(gl::FRAMEBUFFER, 0);
}

void Framebuffer::destroy() {
    if (color_) gl::DeleteTextures(1, &color_);
    if (depthTex_) gl::DeleteTextures(1, &depthTex_);
    if (depthRb_) gl::DeleteRenderbuffers(1, &depthRb_);
    if (fbo_) gl::DeleteFramebuffers(1, &fbo_);
    color_ = depthTex_ = depthRb_ = fbo_ = 0;
}

void Framebuffer::resize(int w, int h) {
    w = std::max(1, w);
    h = std::max(1, h);
    if (w == w_ && h == h_) return;
    destroy();
    w_ = w;
    h_ = h;
    create();
}

void Framebuffer::bind() const {
    gl::BindFramebuffer(gl::FRAMEBUFFER, fbo_);
    gl::Viewport(0, 0, w_, h_);
}

void Framebuffer::bindColor(int unit) const {
    gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(unit));
    gl::BindTexture(gl::TEXTURE_2D, color_);
}

void Framebuffer::bindDepth(int unit) const {
    gl::ActiveTexture(gl::TEXTURE0 + gl::GLenum(unit));
    gl::BindTexture(gl::TEXTURE_2D, depthTex_);
}

}  // namespace mm

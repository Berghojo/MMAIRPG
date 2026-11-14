#pragma once
#include <algorithm>
#include <memory>
#include <vector>

#include "engine/gfx/atlas.hpp"
#include "engine/gfx/gl.hpp"
#include "engine/gfx3d/mesh_builder.hpp"

namespace mm {

/** Static indexed mesh in Vertex3D format. */
class GpuMesh {
public:
    GpuMesh();
    ~GpuMesh();
    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;
    void upload(const MeshBuilder& mb);
    void draw() const;
    bool empty() const { return count_ == 0; }
    size_t triangles() const { return size_t(count_) / 3; }

private:
    gl::GLuint vao_ = 0, vbo_ = 0, ibo_ = 0;
    gl::GLsizei count_ = 0;
};

/** The sprite atlas as a mip-mapped 2D texture array: one layer per atlas cell. */
class TextureArray {
public:
    explicit TextureArray(const SpriteAtlas& atlas);
    ~TextureArray();
    void bind(int unit) const;
    int layers() const { return layers_; }

private:
    gl::GLuint tex_ = 0;
    int layers_ = 0;
};

/** Framebuffer with optional colour texture (RGBA16F / RGBA8) and depth (renderbuffer or texture). */
class Framebuffer {
public:
    enum class Depth { None, Renderbuffer, ShadowTexture };
    Framebuffer(int w, int h, gl::GLenum colorFormat /* 0 = none */, Depth depth);
    ~Framebuffer();
    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;
    void resize(int w, int h);
    void bind() const;
    void bindColor(int unit) const;
    void bindDepth(int unit) const;
    int width() const { return w_; }
    int height() const { return h_; }

private:
    void create();
    void destroy();
    int w_, h_;
    gl::GLenum colorFormat_;
    Depth depth_;
    gl::GLuint fbo_ = 0, color_ = 0, depthTex_ = 0, depthRb_ = 0;
};

}  // namespace mm

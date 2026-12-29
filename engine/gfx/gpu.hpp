#pragma once
/**
 * Thin RAII wrappers over OpenGL 4.5 direct-state-access objects.
 * All objects are move-only and never bind themselves globally except when asked to.
 */
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "engine/gfx/gl.hpp"

namespace mm {

/** glMultiDrawElementsIndirect command; the culling shaders declare the same std430 struct (`Cmd`). */
struct DrawElementsCmd {
    uint32_t count, instanceCount, firstIndex;
    int32_t baseVertex;
    uint32_t baseInstance;
};

/** One indirect draw of `count` DrawElementsCmd starting at byte `offset` of `buffer` (TRIANGLES, uint indices). */
void multiDrawIndirect(gl::GLuint vao, gl::GLuint buffer, size_t offset, int count, int64_t triangles = 0);

/** Immutable-storage buffer. */
class Buffer {
public:
    Buffer() = default;
    Buffer(size_t bytes, const void* data = nullptr, gl::GLbitfield flags = gl::DYNAMIC_STORAGE_BIT);
    ~Buffer();
    Buffer(Buffer&& o) noexcept { *this = std::move(o); }
    Buffer& operator=(Buffer&& o) noexcept;
    Buffer(const Buffer&) = delete;
    Buffer& operator=(const Buffer&) = delete;

    void update(size_t offset, size_t bytes, const void* data) const;
    void copyFrom(const Buffer& src, size_t srcOffset, size_t dstOffset, size_t bytes) const;
    void bindBase(gl::GLenum target, unsigned index) const { gl::BindBufferBase(target, index, id_); }
    gl::GLuint id() const { return id_; }
    size_t size() const { return size_; }

private:
    gl::GLuint id_ = 0;
    size_t size_ = 0;
};

/**
 * Persistently mapped, coherent ring buffer for per-frame data (uniforms, instances).
 * Split into `frames` regions guarded by fences: the CPU never writes a region the GPU still reads.
 */
class RingBuffer {
public:
    RingBuffer(size_t bytesPerFrame, int frames = 3);
    ~RingBuffer();
    RingBuffer(const RingBuffer&) = delete;
    RingBuffer& operator=(const RingBuffer&) = delete;

    /** Waits (rarely) until the next region is free and starts writing into it. */
    void beginFrame();
    /** Fences the region just written. */
    void endFrame();
    /** Copies `bytes` into the current region (256-byte aligned); returns the absolute offset. */
    size_t push(const void* data, size_t bytes);
    template <typename T>
    size_t push(const std::vector<T>& v) { return push(v.data(), v.size() * sizeof(T)); }
    gl::GLuint id() const { return id_; }
    size_t used() const { return head_; }
    size_t capacity() const { return perFrame_; }
    int stalls() const { return stalls_; }

private:
    gl::GLuint id_ = 0;
    uint8_t* mapped_ = nullptr;
    size_t perFrame_;
    int frames_, current_ = 0;
    size_t head_ = 0;
    std::vector<gl::GLsync> fences_;
    int stalls_ = 0;
};

struct TextureDesc {
    int width = 1, height = 1, layers = 0;
    int levels = 1;
    gl::GLenum format = gl::RGBA8;
    gl::GLenum minFilter = gl::LINEAR, magFilter = gl::LINEAR;
    gl::GLenum wrap = gl::CLAMP_TO_EDGE;
    float anisotropy = 1;
    bool shadowCompare = false;
    bool cubemap = false;
};

/** Immutable 2D texture or 2D texture array. */
class GpuTexture {
public:
    GpuTexture() = default;
    explicit GpuTexture(const TextureDesc& d);
    ~GpuTexture();
    GpuTexture(GpuTexture&& o) noexcept { *this = std::move(o); }
    GpuTexture& operator=(GpuTexture&& o) noexcept;
    GpuTexture(const GpuTexture&) = delete;
    GpuTexture& operator=(const GpuTexture&) = delete;

    void upload(int level, int layer, gl::GLenum format, gl::GLenum type, const void* data, int w = 0, int h = 0) const;
    void generateMips() const { gl::GenerateTextureMipmap(id_); }
    void clampToEdge() const;
    void bind(unsigned unit) const { gl::BindTextureUnit(unit, id_); }
    void bindImage(unsigned unit, gl::GLenum access, int level = 0) const;
    gl::GLuint id() const { return id_; }
    const TextureDesc& desc() const { return d_; }
    int levels() const { return levels_; }

private:
    gl::GLuint id_ = 0;
    TextureDesc d_;
    int levels_ = 1;
};

/** Framebuffer with up to 4 colour attachments and an optional depth attachment (DSA). */
class FrameTarget {
public:
    FrameTarget();
    ~FrameTarget();
    FrameTarget(const FrameTarget&) = delete;
    FrameTarget& operator=(const FrameTarget&) = delete;

    void attachColor(int slot, const GpuTexture& tex, int level = 0, int layer = -1);
    void attachDepth(const GpuTexture& tex, int layer = -1);
    void setDrawBuffer(bool color);
    void setDrawBuffers(int count);
    void bind(int width, int height) const;
    void clearColor(int slot, float r, float g, float b, float a) const;
    void clearDepth(float d) const;
    gl::GLuint id() const { return id_; }

private:
    gl::GLuint id_ = 0;
};

/**
 * GPU pass timers using TIME_ELAPSED queries, read back with a few frames of latency
 * so the CPU never waits for the GPU.
 */
class GpuTimers {
public:
    static constexpr int MAX_PASSES = 24;
    static constexpr int LATENCY = 4;
    GpuTimers();
    ~GpuTimers();
    void beginFrame();
    void begin(const char* pass);
    void end();
    /** Smoothed milliseconds per pass, in submission order. */
    const std::vector<std::pair<std::string, float>>& results() const { return results_; }
    float totalMs() const;
    /** Unsmoothed time of every pass of the newest frame that came back. */
    const std::vector<float>& latest() const { return latest_; }

private:
    struct Slot {
        std::array<gl::GLuint, MAX_PASSES> queries{};
        std::array<const char*, MAX_PASSES> names{};
        int count = 0;
        bool pending = false;
    };
    std::array<Slot, LATENCY> slots_;
    int frame_ = 0;
    bool open_ = false;
    std::vector<std::pair<std::string, float>> results_;
    std::vector<float> latest_;
};

/** RAII scope for a GPU timer pass. */
struct GpuScope {
    GpuTimers& t;
    GpuScope(GpuTimers& timers, const char* name) : t(timers) { t.begin(name); }
    ~GpuScope() { t.end(); }
};

}  // namespace mm

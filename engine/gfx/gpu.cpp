#include "engine/gfx/gpu.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace mm {

// ------------------------------------------------------------------ Buffer

Buffer::Buffer(size_t bytes, const void* data, gl::GLbitfield flags) : size_(bytes) {
    gl::CreateBuffers(1, &id_);
    gl::NamedBufferStorage(id_, gl::GLsizeiptr(std::max<size_t>(bytes, 4)), data, flags);
}

Buffer::~Buffer() {
    if (id_) gl::DeleteBuffers(1, &id_);
}

Buffer& Buffer::operator=(Buffer&& o) noexcept {
    if (this != &o) {
        if (id_) gl::DeleteBuffers(1, &id_);
        id_ = std::exchange(o.id_, 0);
        size_ = std::exchange(o.size_, 0);
    }
    return *this;
}

void Buffer::update(size_t offset, size_t bytes, const void* data) const {
    if (bytes) gl::NamedBufferSubData(id_, gl::GLintptr(offset), gl::GLsizeiptr(bytes), data);
}

void Buffer::copyFrom(const Buffer& src, size_t srcOffset, size_t dstOffset, size_t bytes) const {
    gl::CopyNamedBufferSubData(src.id(), id_, gl::GLintptr(srcOffset), gl::GLintptr(dstOffset), gl::GLsizeiptr(bytes));
}

// ------------------------------------------------------------------ RingBuffer

RingBuffer::RingBuffer(size_t bytesPerFrame, int frames) : perFrame_(bytesPerFrame), frames_(frames), fences_(size_t(frames), nullptr) {
    const gl::GLbitfield flags = gl::MAP_WRITE_BIT | gl::MAP_PERSISTENT_BIT | gl::MAP_COHERENT_BIT;
    gl::CreateBuffers(1, &id_);
    gl::NamedBufferStorage(id_, gl::GLsizeiptr(perFrame_ * size_t(frames_)), nullptr, flags);
    mapped_ = static_cast<uint8_t*>(gl::MapNamedBufferRange(id_, 0, gl::GLsizeiptr(perFrame_ * size_t(frames_)), flags));
    if (!mapped_) throw std::runtime_error("Persistentes Mapping fehlgeschlagen");
}

RingBuffer::~RingBuffer() {
    for (gl::GLsync f : fences_)
        if (f) gl::DeleteSync(f);
    gl::UnmapNamedBuffer(id_);
    gl::DeleteBuffers(1, &id_);
}

void RingBuffer::beginFrame() {
    current_ = (current_ + 1) % frames_;
    if (gl::GLsync f = fences_[size_t(current_)]) {
        gl::GLenum r = gl::ClientWaitSync(f, 0, 0);
        if (r == gl::TIMEOUT_EXPIRED) {
            ++stalls_;  // the GPU is more than `frames` frames behind: wait
            while ((r = gl::ClientWaitSync(f, gl::SYNC_FLUSH_COMMANDS_BIT, 1000000)) == gl::TIMEOUT_EXPIRED) {}
        }
        gl::DeleteSync(f);
        fences_[size_t(current_)] = nullptr;
    }
    head_ = 0;
}

void RingBuffer::endFrame() { fences_[size_t(current_)] = gl::FenceSync(gl::SYNC_GPU_COMMANDS_COMPLETE, 0); }

size_t RingBuffer::push(const void* data, size_t bytes) {
    head_ = (head_ + 255) & ~size_t(255);
    if (head_ + bytes > perFrame_) throw std::runtime_error("RingBuffer voll");
    const size_t offset = size_t(current_) * perFrame_ + head_;
    std::memcpy(mapped_ + offset, data, bytes);
    head_ += bytes;
    return offset;
}

// ------------------------------------------------------------------ GpuTexture

GpuTexture::GpuTexture(const TextureDesc& d) : d_(d) {
    levels_ = d.levels;
    if (levels_ == 0) {
        levels_ = 1;
        for (int s = std::max(d.width, d.height); s > 1; s >>= 1) ++levels_;
    }
    const gl::GLenum target = d.cubemap ? gl::TEXTURE_CUBE_MAP : (d.layers > 0 ? gl::TEXTURE_2D_ARRAY : gl::TEXTURE_2D);
    gl::CreateTextures(target, 1, &id_);
    if (d.layers > 0 && !d.cubemap) gl::TextureStorage3D(id_, levels_, d.format, d.width, d.height, d.layers);
    else gl::TextureStorage2D(id_, levels_, d.format, d.width, d.height);
    gl::TextureParameteri(id_, gl::TEXTURE_MIN_FILTER, gl::GLint(d.minFilter));
    gl::TextureParameteri(id_, gl::TEXTURE_MAG_FILTER, gl::GLint(d.magFilter));
    gl::TextureParameteri(id_, gl::TEXTURE_WRAP_S, gl::GLint(d.wrap));
    gl::TextureParameteri(id_, gl::TEXTURE_WRAP_T, gl::GLint(d.wrap));
    if (d.anisotropy > 1) gl::TextureParameterf(id_, gl::TEXTURE_MAX_ANISOTROPY, d.anisotropy);
    if (d.shadowCompare) {
        gl::TextureParameteri(id_, gl::TEXTURE_COMPARE_MODE, gl::GLint(gl::COMPARE_REF_TO_TEXTURE));
        gl::TextureParameteri(id_, gl::TEXTURE_COMPARE_FUNC, gl::GLint(gl::LEQUAL));
    }
}

GpuTexture::~GpuTexture() {
    if (id_) gl::DeleteTextures(1, &id_);
}

GpuTexture& GpuTexture::operator=(GpuTexture&& o) noexcept {
    if (this != &o) {
        if (id_) gl::DeleteTextures(1, &id_);
        id_ = std::exchange(o.id_, 0);
        d_ = o.d_;
        levels_ = o.levels_;
    }
    return *this;
}

void GpuTexture::clampToEdge() const {
    gl::TextureParameteri(id_, gl::TEXTURE_WRAP_S, gl::GLint(gl::CLAMP_TO_EDGE));
    gl::TextureParameteri(id_, gl::TEXTURE_WRAP_T, gl::GLint(gl::CLAMP_TO_EDGE));
}

void GpuTexture::upload(int level, int layer, gl::GLenum format, gl::GLenum type, const void* data, int w, int h) const {
    if (!w) w = std::max(1, d_.width >> level);
    if (!h) h = std::max(1, d_.height >> level);
    if (d_.cubemap || d_.layers > 0) gl::TextureSubImage3D(id_, level, 0, 0, layer, w, h, 1, format, type, data);
    else gl::TextureSubImage2D(id_, level, 0, 0, w, h, format, type, data);
}

void GpuTexture::bindImage(unsigned unit, gl::GLenum access, int level) const {
    gl::BindImageTexture(unit, id_, level, d_.layers > 0 ? gl::TRUE_ : gl::FALSE_, 0, access, d_.format);
}

// ------------------------------------------------------------------ FrameTarget

FrameTarget::FrameTarget() { gl::CreateFramebuffers(1, &id_); }
FrameTarget::~FrameTarget() { gl::DeleteFramebuffers(1, &id_); }

void FrameTarget::attachColor(int slot, const GpuTexture& tex, int level, int layer) {
    if (layer >= 0) gl::NamedFramebufferTextureLayer(id_, gl::COLOR_ATTACHMENT0 + gl::GLenum(slot), tex.id(), level, layer);
    else gl::NamedFramebufferTexture(id_, gl::COLOR_ATTACHMENT0 + gl::GLenum(slot), tex.id(), level);
}

void FrameTarget::attachDepth(const GpuTexture& tex, int layer) {
    if (layer >= 0) gl::NamedFramebufferTextureLayer(id_, gl::DEPTH_ATTACHMENT, tex.id(), 0, layer);
    else gl::NamedFramebufferTexture(id_, gl::DEPTH_ATTACHMENT, tex.id(), 0);
}

void FrameTarget::setDrawBuffer(bool color) {
    gl::NamedFramebufferDrawBuffer(id_, color ? gl::COLOR_ATTACHMENT0 : gl::NONE);
    gl::NamedFramebufferReadBuffer(id_, color ? gl::COLOR_ATTACHMENT0 : gl::NONE);
}

void FrameTarget::setDrawBuffers(int count) {
    gl::GLenum bufs[4];
    for (int i = 0; i < count; ++i) bufs[i] = gl::COLOR_ATTACHMENT0 + gl::GLenum(i);
    gl::NamedFramebufferDrawBuffers(id_, count, bufs);
}

void FrameTarget::bind(int w, int h) const {
    gl::BindFramebuffer(gl::FRAMEBUFFER, id_);
    gl::Viewport(0, 0, w, h);
}

void FrameTarget::clearColor(int slot, float r, float g, float b, float a) const {
    const float c[4] = {r, g, b, a};
    gl::ClearNamedFramebufferfv(id_, gl::COLOR, slot, c);
}

void FrameTarget::clearDepth(float d) const { gl::ClearNamedFramebufferfv(id_, gl::DEPTH, 0, &d); }

// ------------------------------------------------------------------ GpuTimers

GpuTimers::GpuTimers() {
    for (Slot& s : slots_) gl::GenQueries(MAX_PASSES, s.queries.data());
}

GpuTimers::~GpuTimers() {
    for (Slot& s : slots_) gl::DeleteQueries(MAX_PASSES, s.queries.data());
}

void GpuTimers::beginFrame() {
    frame_ = (frame_ + 1) % LATENCY;
    Slot& s = slots_[size_t(frame_)];
    if (s.pending) {  // results from LATENCY frames ago
        gl::GLint available = 0;
        gl::GetQueryObjectiv(s.queries[size_t(s.count - 1)], gl::QUERY_RESULT_AVAILABLE, &available);
        if (available) {
            if (results_.size() != size_t(s.count)) results_.assign(size_t(s.count), {"", 0.f});
            latest_.assign(size_t(s.count), 0.0f);
            for (int i = 0; i < s.count; ++i) {
                gl::GLuint64 ns = 0;
                gl::GetQueryObjectui64v(s.queries[size_t(i)], gl::QUERY_RESULT, &ns);
                auto& r = results_[size_t(i)];
                latest_[size_t(i)] = float(double(ns) / 1e6);
                if (r.first != s.names[size_t(i)]) r = {s.names[size_t(i)], 0.f};
                r.second = r.second * 0.9f + float(double(ns) / 1e6) * 0.1f;
            }
        }
    }
    s.count = 0;
    s.pending = false;
}

void GpuTimers::begin(const char* pass) {
    Slot& s = slots_[size_t(frame_)];
    if (open_ || s.count >= MAX_PASSES) return;
    s.names[size_t(s.count)] = pass;
    gl::BeginQuery(gl::TIME_ELAPSED, s.queries[size_t(s.count)]);
    open_ = true;
}

void GpuTimers::end() {
    if (!open_) return;
    gl::EndQuery(gl::TIME_ELAPSED);
    Slot& s = slots_[size_t(frame_)];
    s.count++;
    s.pending = true;
    open_ = false;
}

float GpuTimers::totalMs() const {
    float t = 0;
    for (const auto& r : results_) t += r.second;
    return t;
}

void multiDrawIndirect(gl::GLuint vao, gl::GLuint buffer, size_t offset, int count, int64_t triangles) {
    if (count <= 0) return;
    gl::BindVertexArray(vao);
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, buffer);
    gl::MultiDrawElementsIndirect(gl::TRIANGLES, gl::UNSIGNED_INT, reinterpret_cast<const void*>(offset), count, sizeof(DrawElementsCmd));
    gl::BindBuffer(gl::DRAW_INDIRECT_BUFFER, 0);
    gpuStats.drawCalls++;
    gpuStats.triangles += triangles;
}

}  // namespace mm

#include "engine/render/texture_stream.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <limits>

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mm {

bool hasGlExtension(const char* name) {
    gl::GLint n = 0;
    gl::GetIntegerv(gl::NUM_EXTENSIONS, &n);
    for (gl::GLint i = 0; i < n; ++i) {
        const auto* e = reinterpret_cast<const char*>(gl::GetStringi(gl::EXTENSIONS, gl::GLuint(i)));
        if (e && std::strcmp(e, name) == 0) return true;
    }
    return false;
}

GpuMemoryInfo queryGpuMemory() {
    GpuMemoryInfo m;
    if (hasGlExtension("GL_NVX_gpu_memory_info")) {
        gl::GLint total = 0, avail = 0;
        gl::GetIntegerv(gl::GPU_MEMORY_INFO_DEDICATED_VIDMEM_NVX, &total);
        gl::GetIntegerv(gl::GPU_MEMORY_INFO_CURRENT_AVAILABLE_VIDMEM_NVX, &avail);
        m.totalKiB = total;
        m.availableKiB = avail;
        m.source = "GL_NVX_gpu_memory_info";
    } else if (hasGlExtension("GL_ATI_meminfo")) {
        gl::GLint v[4] = {};
        gl::GetIntegerv(gl::TEXTURE_FREE_MEMORY_ATI, v);
        m.availableKiB = v[0];  // ATI only reports free memory; total stays unknown
        m.source = "GL_ATI_meminfo";
    }
    return m;
}

float maxAnisotropy() {
    // core in GL 4.6, GL_ARB/EXT_texture_filter_anisotropic before; every desktop driver exposes one of them
    if (!hasGlExtension("GL_ARB_texture_filter_anisotropic") && !hasGlExtension("GL_EXT_texture_filter_anisotropic")) return 1.0f;
    gl::GLfloat a = 1.0f;
    gl::GetFloatv(gl::MAX_TEXTURE_MAX_ANISOTROPY, &a);
    return std::max(1.0f, a);
}

namespace {
gl::GLenum glFormat(uint32_t dxgi) {
    switch (dxgi) {
        case tex::DXGI_BC7_UNORM_SRGB: return gl::COMPRESSED_SRGB_ALPHA_BPTC_UNORM;
        case tex::DXGI_BC7_UNORM: return gl::COMPRESSED_RGBA_BPTC_UNORM;
        case tex::DXGI_BC5_UNORM: return gl::COMPRESSED_RG_RGTC2;
        default: return 0;
    }
}
}  // namespace

TextureStreamer::TextureStreamer(JobSystem& jobs, size_t stagingBytes) : jobs_(jobs), stagingSize_(stagingBytes) {
    const gl::GLbitfield flags = gl::MAP_WRITE_BIT | gl::MAP_PERSISTENT_BIT | gl::MAP_COHERENT_BIT;
    gl::CreateBuffers(1, &staging_);
    gl::NamedBufferStorage(staging_, gl::GLsizeiptr(stagingSize_), nullptr, flags);
    mapped_ = static_cast<uint8_t*>(gl::MapNamedBufferRange(staging_, 0, gl::GLsizeiptr(stagingSize_), flags));
}

TextureStreamer::~TextureStreamer() {
    for (int i = 0; i < slotCount_; ++i) {
        Slot& s = slots_[size_t((slotHead_ + i) % SLOTS)];
        jobs_.wait(s.counter);  // reads still write into the mapped buffer
        if (s.fence) gl::DeleteSync(s.fence);
    }
    for (Tex& t : textures_) {
#ifndef _WIN32
        if (t.fd >= 0) ::close(t.fd);
#endif
    }
    if (staging_) {
        if (mapped_) gl::UnmapNamedBuffer(staging_);
        gl::DeleteBuffers(1, &staging_);
    }
}

bool TextureStreamer::open(const std::string& path, const tex::DdsTexture& h, int skip, int priority, float anisotropy, GpuTexture& out,
                           std::string& error) {
    const gl::GLenum fmt = glFormat(h.format);
    if (fmt == 0 || h.width != h.height) {
        error = path + ": unerwartetes Texturformat";
        return false;
    }
    skip = std::clamp(skip, 0, std::max(0, h.mips - 3));  // keep at least 4x4
    const int levels = h.mips - skip;
    TextureDesc d;
    d.width = d.height = h.mipWidth(skip);
    d.layers = h.layers;
    d.levels = levels;
    d.format = fmt;
    d.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    d.wrap = gl::REPEAT;
    d.anisotropy = anisotropy;
    GpuTexture t(d);

    // mip tail: every level <= TAIL_SIZE, contiguous at the end of each layer in the file
    int tail = levels - 1;
    while (tail > 0 && h.mipWidth(tail - 1 + skip) <= TAIL_SIZE) --tail;
    const size_t tailOffset = h.offset(0, tail + skip) - h.offset(0, 0), tailBytes = h.layerSize() - tailOffset;
    std::vector<uint8_t> buf(tailBytes);
    {
        std::ifstream f(path, std::ios::binary);
        for (int l = 0; l < h.layers && f; ++l) {
            f.seekg(std::streamoff(tex::DDS_DATA_OFFSET + h.offset(l, tail + skip)));
            f.read(reinterpret_cast<char*>(buf.data()), std::streamsize(buf.size()));
            size_t o = 0;
            for (int m = tail; m < levels && f; ++m) {
                const size_t bytes = h.levelSize(m + skip);
                gl::CompressedTextureSubImage3D(t.id(), m, 0, 0, l, h.mipWidth(m + skip), h.mipHeight(m + skip), 1, fmt, gl::GLsizei(bytes),
                                                buf.data() + o);
                o += bytes;
            }
        }
        if (!f) {
            error = path + ": Datei zu kurz";
            return false;
        }
    }
    gl::TextureParameterf(t.id(), gl::TEXTURE_MIN_LOD, float(tail));

    Tex tx;
    tx.id = t.id();
    tx.format = fmt;
    tx.header = h;
    tx.header.data.clear();
    tx.skip = skip;
    tx.path = path;
    tx.residency.init(levels, h.layers, tail);
#ifndef _WIN32
    tx.fd = ::open(path.c_str(), O_RDONLY);
    if (tx.fd < 0) {
        error = path + ": nicht lesbar";
        return false;
    }
#endif
    const int index = int(textures_.size());
    for (int m = 0; m < tail; ++m)
        for (int l = 0; l < h.layers; ++l) {
            chunks_.push_back({index, m, l, h.mipWidth(m + skip), priority});
            queuedBytes_ += h.levelSize(m + skip);
        }
    sorted_ = false;
    for (int m = 0; m < levels; ++m) allocated_ += h.levelSize(m + skip) * size_t(h.layers);
    resident_ += tailBytes * size_t(h.layers);
    textures_.push_back(std::move(tx));
    out = std::move(t);
    return true;
}

size_t TextureStreamer::chunkBytes(const texbudget::Chunk& c) const {
    const Tex& t = textures_[size_t(c.texture)];
    return t.header.levelSize(c.level + t.skip);
}

size_t TextureStreamer::fileOffset(const texbudget::Chunk& c) const {
    const Tex& t = textures_[size_t(c.texture)];
    return tex::DDS_DATA_OFFSET + t.header.offset(c.layer, c.level + t.skip);
}

bool TextureStreamer::allocStaging(size_t bytes, size_t& offset) const {
    if (bytes > stagingSize_) return false;
    if (slotCount_ == 0) {
        offset = 0;
        return true;
    }
    const Slot& oldest = slots_[size_t(slotHead_)];
    const Slot& newest = slots_[size_t((slotHead_ + slotCount_ - 1) % SLOTS)];
    const size_t head = newest.offset + newest.bytes, tail = oldest.offset;
    if (head > tail) {  // live range [tail, head): free at the end, then at the start
        if (stagingSize_ - head >= bytes) return offset = head, true;
        if (tail >= bytes) return offset = 0, true;
        return false;
    }
    if (tail - head >= bytes) return offset = head, true;  // wrapped: free range [head, tail)
    return false;
}

void TextureStreamer::readChunk(Slot& s) {
    const texbudget::Chunk& c = chunks_[s.chunk];
    const size_t off = fileOffset(c);
    uint8_t* dst = mapped_ + s.offset;
    bool ok = true;
#ifdef _WIN32
    std::ifstream f(textures_[size_t(c.texture)].path, std::ios::binary);
    f.seekg(std::streamoff(off));
    f.read(reinterpret_cast<char*>(dst), std::streamsize(s.bytes));
    ok = bool(f);
#else
    const int fd = textures_[size_t(c.texture)].fd;
    size_t done = 0;
    while (done < s.bytes) {
        const ssize_t r = ::pread(fd, dst + done, s.bytes - done, off_t(off + done));
        if (r <= 0) {
            ok = false;
            break;
        }
        done += size_t(r);
    }
#endif
    s.ok.store(ok, std::memory_order_release);
}

void TextureStreamer::uploadSlot(Slot& s) {
    const texbudget::Chunk& c = chunks_[s.chunk];
    Tex& t = textures_[size_t(c.texture)];
    if (s.ok.load(std::memory_order_acquire)) {
        const int fl = c.level + t.skip;
        gl::CompressedTextureSubImage3D(t.id, c.level, 0, 0, c.layer, t.header.mipWidth(fl), t.header.mipHeight(fl), 1, t.format,
                                        gl::GLsizei(s.bytes), reinterpret_cast<const void*>(uintptr_t(s.offset)));
        resident_ += s.bytes;
    }
    // a failed read leaves the level at the coarser data (MIN_LOD still drops; the level stays undefined only if
    // the file was truncated after its header was validated, which readDdsHeader rules out at startup)
    if (t.residency.markLayer(c.level)) gl::TextureParameterf(t.id, gl::TEXTURE_MIN_LOD, float(t.residency.resident));
    s.fence = gl::FenceSync(gl::SYNC_GPU_COMMANDS_COMPLETE, 0);
    s.uploaded = true;
    ++uploaded_;
}

void TextureStreamer::retire() {
    while (slotCount_ > 0) {
        Slot& s = slots_[size_t(slotHead_)];
        if (!s.uploaded) break;
        if (s.fence) {
            const gl::GLenum r = gl::ClientWaitSync(s.fence, 0, 0);
            if (r != gl::ALREADY_SIGNALED && r != gl::CONDITION_SATISFIED) break;
            gl::DeleteSync(s.fence);
            s.fence = nullptr;
        }
        slotHead_ = (slotHead_ + 1) % SLOTS;
        --slotCount_;
    }
}

void TextureStreamer::update(size_t byteBudget) {
    if (!sorted_) {
        // only chunks not yet started are reordered (open() may be called after streaming began)
        std::vector<texbudget::Chunk> rest(chunks_.begin() + std::ptrdiff_t(next_), chunks_.end());
        texbudget::sortChunks(rest);
        std::copy(rest.begin(), rest.end(), chunks_.begin() + std::ptrdiff_t(next_));
        sorted_ = true;
    }
    if (done() || !mapped_) return;
    retire();
    // uploads in FIFO order (keeps the staging ring's release order), at least one per frame
    size_t spent = 0;
    bool any = false;
    gl::BindBuffer(gl::PIXEL_UNPACK_BUFFER, staging_);
    for (int i = 0; i < slotCount_; ++i) {
        Slot& s = slots_[size_t((slotHead_ + i) % SLOTS)];
        if (s.uploaded) continue;
        if (!s.counter.done() || (any && spent + s.bytes > byteBudget)) break;
        uploadSlot(s);
        spent += s.bytes;
        any = true;
    }
    gl::BindBuffer(gl::PIXEL_UNPACK_BUFFER, 0);
    // start reads for as much as the staging ring holds
    while (next_ < chunks_.size() && slotCount_ < SLOTS) {
        const size_t bytes = chunkBytes(chunks_[next_]);
        size_t off = 0;
        if (!allocStaging(bytes, off)) break;
        Slot& s = slots_[size_t((slotHead_ + slotCount_) % SLOTS)];
        s.chunk = next_++;
        s.offset = off;
        s.bytes = bytes;
        s.uploaded = false;
        s.ok.store(false, std::memory_order_relaxed);
        ++slotCount_;
        jobs_.runBackground(s.counter, [this, &s] { readChunk(s); });
    }
}

void TextureStreamer::finish() {
    while (!done() && mapped_) {
        update(std::numeric_limits<size_t>::max());
        if (slotCount_ == 0) continue;
        Slot& s = slots_[size_t(slotHead_)];
        if (!s.uploaded) jobs_.wait(s.counter);
        else if (s.fence) gl::ClientWaitSync(s.fence, gl::SYNC_FLUSH_COMMANDS_BIT, 1000000000);
    }
}

}  // namespace mm

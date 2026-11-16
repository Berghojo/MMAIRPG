#pragma once
// Asynchronous mip streaming of the baked DDS arrays.
//
// open() allocates a texture's full (budget-limited) mip chain, uploads its mip tail (levels <= TAIL_SIZE)
// synchronously - a few hundred KiB - and queues every larger level layer by layer. update() runs once per
// frame on the render thread: job threads read queued chunks straight into a persistently mapped staging
// buffer (no copies, no allocations), the render thread issues the uploads from it (PBO) up to a per-frame
// byte budget, fences the staging ranges, and lowers each texture's GL_TEXTURE_MIN_LOD as soon as a level is
// complete in all layers. The image is usable from the first frame and sharpens from coarse to fine.
//
// Immutable textures allocate every kept level up front, so VRAM use is fixed at open(); the budget is applied
// by dropping top levels (texbudget::chooseSkips) before opening. Distance-based residency (character / city
// sets) fits the same structure: a per-texture "wanted level" that holds chunks finer than it back in the
// queue, and MIN_LOD raised again when an object moves away (eviction would need sparse textures, which the
// d3d12 Mesa path does not expose, so memory stays allocated; only bandwidth and upload time are saved).
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/jobs.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/render/texcodec.hpp"
#include "engine/render/texture_budget.hpp"

namespace mm {

/** Driver-reported GPU memory in KiB (0 = not exposed by the driver). */
struct GpuMemoryInfo {
    int64_t totalKiB = 0, availableKiB = 0;
    const char* source = "keine";  // which extension answered
};
GpuMemoryInfo queryGpuMemory();
/** True if the current context exposes the GL extension `name`. */
bool hasGlExtension(const char* name);
/** Largest supported anisotropy (1 if the driver exposes none). */
float maxAnisotropy();

class TextureStreamer {
public:
    static constexpr int TAIL_SIZE = 128;  // levels this size and smaller load synchronously in open()

    explicit TextureStreamer(JobSystem& jobs, size_t stagingBytes = size_t(64) << 20);
    ~TextureStreamer();
    TextureStreamer(const TextureStreamer&) = delete;
    TextureStreamer& operator=(const TextureStreamer&) = delete;

    /**
     * Creates `out` for levels [skip, header.mips) of the DDS file at `path` (header from tex::readDdsHeader),
     * loads the tail now and queues the rest. Returns false on error (`error` set).
     */
    bool open(const std::string& path, const tex::DdsTexture& header, int skip, int priority, float anisotropy, GpuTexture& out,
             std::string& error);
    /** Per frame: finish reads, upload up to `byteBudget` (at least one chunk), start new reads. */
    void update(size_t byteBudget);
    /** Blocks until every queued level is resident (headless screenshots, tests). */
    void finish();

    bool done() const { return uploaded_ == chunks_.size(); }
    size_t allocatedBytes() const { return allocated_; }   // GPU memory of every opened texture (all kept levels)
    size_t residentBytes() const { return resident_; }     // of which already uploaded
    size_t queuedBytes() const { return queuedBytes_; }
    size_t chunkCount() const { return chunks_.size(); }
    size_t uploadedChunks() const { return uploaded_; }

private:
    struct Tex {
        gl::GLuint id = 0;
        gl::GLenum format = 0;
        tex::DdsTexture header;  // no data
        int skip = 0;
        int fd = -1;
        std::string path;
        texbudget::MipResidency residency;
    };
    struct Slot {
        size_t chunk = 0, offset = 0, bytes = 0;
        JobSystem::Counter counter;
        std::atomic<bool> ok{false};
        gl::GLsync fence = nullptr;
        bool uploaded = false;
    };
    static constexpr int SLOTS = 64;

    size_t chunkBytes(const texbudget::Chunk& c) const;
    size_t fileOffset(const texbudget::Chunk& c) const;
    bool allocStaging(size_t bytes, size_t& offset) const;
    void readChunk(Slot& s);
    void uploadSlot(Slot& s);
    void retire();

    JobSystem& jobs_;
    gl::GLuint staging_ = 0;
    uint8_t* mapped_ = nullptr;
    size_t stagingSize_ = 0;
    std::vector<Tex> textures_;
    std::vector<texbudget::Chunk> chunks_;
    bool sorted_ = true;
    size_t next_ = 0;       // next chunk to read
    size_t uploaded_ = 0;   // chunks on the GPU
    std::array<Slot, SLOTS> slots_;
    int slotHead_ = 0, slotCount_ = 0;  // FIFO of in-flight slots
    size_t allocated_ = 0, resident_ = 0, queuedBytes_ = 0;
};

}  // namespace mm

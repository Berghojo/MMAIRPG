#pragma once
// GPU-free texture residency logic: which mip levels fit a VRAM budget, in which order the streamer uploads
// them, and when a texture's minimum LOD may be lowered. Used by engine/render/texture_stream.* and the tests.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mm::texbudget {

/** One texture set whose arrays share a resolution (e.g. terrain albedo + normal + aux). */
struct SetInfo {
    int size = 0;                   // top-level width of the files
    std::vector<size_t> levelBytes; // per mip level: bytes over all arrays and layers of the set
    int priority = 0;               // higher keeps its resolution longer
    int minSize = 64;               // never dropped below this width
};

/** Bytes of a set when its `skip` largest levels are dropped. */
size_t setBytes(const SetInfo& s, int skip);

/**
 * Number of top levels to drop per set so the total fits `budget`. Levels are dropped one at a time from the
 * set with the largest current resolution (so 4K sets fall to 2K before any set goes below 2K), among equal
 * resolutions from the lowest priority, never below a set's minSize.
 * If even that does not fit, the result is the minimum and the caller reports the overshoot.
 */
std::vector<int> chooseSkips(const std::vector<SetInfo>& sets, size_t budget);

/**
 * The texture budget actually used: the preset's budget, limited to a share of the GPU's memory when the
 * driver reports it (GL_NVX_gpu_memory_info / GL_ATI_meminfo, in KiB; <= 0 = unknown). Render targets,
 * meshes and the driver need the rest; the limit only bites on small cards (an RTX 2060 with 6 GB keeps
 * every preset's budget).
 */
size_t effectiveBudget(size_t presetBudget, int64_t totalVramKiB);

/** Streaming bookkeeping of one texture: which levels have all layers on the GPU. Levels are texture levels
 *  (0 = largest kept level). */
struct MipResidency {
    int levels = 0, layers = 0;
    int resident = 0;               // smallest level from which on every level is complete (min LOD)
    std::vector<int> layersDone;    // per level

    /** Levels [residentFrom, levels) are already complete (the synchronously loaded mip tail). */
    void init(int levelCount, int layerCount, int residentFrom);
    /** One layer of `level` arrived. Returns true when `resident` decreased (the min LOD can be lowered). */
    bool markLayer(int level);
    bool complete() const { return resident == 0; }
};

/** One streamed upload: a single layer of one level of one texture. */
struct Chunk {
    int texture = 0, level = 0, layer = 0;
    int width = 0;   // texel width of the level (coarse levels go first)
    int priority = 0;
};
/** Upload order: coarse levels of every texture before fine ones (the image sharpens evenly), within a size
 *  higher priority first, then texture, layer. */
void sortChunks(std::vector<Chunk>& chunks);

}  // namespace mm::texbudget

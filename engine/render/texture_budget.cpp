#include "engine/render/texture_budget.hpp"

#include <algorithm>

namespace mm::texbudget {

size_t setBytes(const SetInfo& s, int skip) {
    size_t b = 0;
    for (size_t m = size_t(std::max(skip, 0)); m < s.levelBytes.size(); ++m) b += s.levelBytes[m];
    return b;
}

std::vector<int> chooseSkips(const std::vector<SetInfo>& sets, size_t budget) {
    std::vector<int> skip(sets.size(), 0);
    size_t total = 0;
    for (const SetInfo& s : sets) total += setBytes(s, 0);
    while (total > budget) {
        int pick = -1;
        for (size_t i = 0; i < sets.size(); ++i) {
            const SetInfo& s = sets[i];
            const int k = skip[i];
            if ((s.size >> (k + 1)) < s.minSize || size_t(k + 1) >= s.levelBytes.size()) continue;  // keep >= minSize and one level
            if (pick < 0) {
                pick = int(i);
                continue;
            }
            const SetInfo& p = sets[size_t(pick)];
            const int pk = skip[size_t(pick)], w = s.size >> k, pw = p.size >> pk;
            if (w > pw || (w == pw && (s.priority < p.priority ||
                                       (s.priority == p.priority && s.levelBytes[size_t(k)] > p.levelBytes[size_t(pk)]))))
                pick = int(i);
        }
        if (pick < 0) break;
        total -= sets[size_t(pick)].levelBytes[size_t(skip[size_t(pick)])];
        ++skip[size_t(pick)];
    }
    return skip;
}

size_t effectiveBudget(size_t presetBudget, int64_t totalVramKiB) {
    if (totalVramKiB <= 0) return presetBudget;
    // half of the card for material textures at most; the rest is render targets, shadow maps, meshes, driver
    const size_t cap = size_t(totalVramKiB) * 1024 / 2;
    return std::min(presetBudget, std::max(cap, size_t(128) << 20));
}

void MipResidency::init(int levelCount, int layerCount, int residentFrom) {
    levels = levelCount;
    layers = layerCount;
    resident = std::clamp(residentFrom, 0, levelCount);
    layersDone.assign(size_t(levelCount), 0);
    for (int l = resident; l < levels; ++l) layersDone[size_t(l)] = layers;
}

bool MipResidency::markLayer(int level) {
    if (level < 0 || level >= levels || layersDone[size_t(level)] >= layers) return false;
    ++layersDone[size_t(level)];
    const int before = resident;
    while (resident > 0 && layersDone[size_t(resident - 1)] == layers) --resident;
    return resident != before;
}

void sortChunks(std::vector<Chunk>& chunks) {
    std::stable_sort(chunks.begin(), chunks.end(), [](const Chunk& a, const Chunk& b) {
        if (a.width != b.width) return a.width < b.width;
        if (a.priority != b.priority) return a.priority > b.priority;
        if (a.texture != b.texture) return a.texture < b.texture;
        return a.layer < b.layer;
    });
}

}  // namespace mm::texbudget

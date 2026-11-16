#include "game/content/world_rules.hpp"

#include <algorithm>

#include "game/content/meshes.hpp"

namespace game {
using namespace mm;

namespace {
float sstep(float a, float b, float x) {
    const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}
}  // namespace

std::vector<VegetationMeshes> buildVegetationMeshes(uint32_t seed) {
    std::vector<VegetationMeshes> v(VEG_TYPES);
    v[VT_SPRUCE] = {makeSpruce(0, seed + 1), makeSpruce(1, seed + 1), 70.0f, 650.0f, 0.35f};
    v[VT_BIRCH] = {makeBirch(0, seed + 2), makeBirch(1, seed + 2), 60.0f, 520.0f, 0.25f};
    v[VT_ROCK_BIG] = {makeRock(0, seed + 3), makeRock(1, seed + 3), 90.0f, 650.0f, 1.3f};
    v[VT_ROCK_SMALL] = {makeRock(0, seed + 4), makeRock(1, seed + 4), 45.0f, 220.0f, 0.0f};
    return v;
}

std::vector<PlacementRule> placementRules(const Heightfield& hf) {
    std::vector<PlacementRule> r;
    const Heightfield* h = &hf;
    r.push_back({VT_SPRUCE, 5.0f, 0.75f, 1.35f, [h](float x, float z, float y, Vec3 n, uint32_t) {
                     const float alt = sstep(2.5f, 5.0f, y) * sstep(175.0f, 140.0f, y);
                     return h->forest(x, z) * 0.95f * alt * sstep(0.74f, 0.84f, n.y) * (0.55f + 0.45f * sstep(20.0f, 80.0f, y));
                 }});
    r.push_back({VT_BIRCH, 8.0f, 0.8f, 1.25f, [h](float x, float z, float y, Vec3 n, uint32_t) {
                     const float alt = sstep(2.5f, 5.0f, y) * sstep(95.0f, 60.0f, y);
                     return (h->forest(x, z) * 0.45f + 0.025f) * alt * sstep(0.82f, 0.9f, n.y);
                 }});
    r.push_back({VT_ROCK_BIG, 26.0f, 0.9f, 2.4f, [](float, float, float y, Vec3 n, uint32_t) {
                     return (0.07f + 0.5f * sstep(0.9f, 0.7f, n.y)) * sstep(0.5f, 2.0f, y);
                 }});
    r.push_back({VT_ROCK_SMALL, 6.0f, 0.25f, 0.6f, [](float, float, float y, Vec3 n, uint32_t) {
                     return (0.03f + 0.25f * sstep(0.92f, 0.75f, n.y)) * sstep(0.0f, 1.5f, y);
                 }});
    return r;
}

std::vector<PlacementRule> placementRules(const Heightfield& hf, Rect keepClear) {
    std::vector<PlacementRule> rules = placementRules(hf);
    for (PlacementRule& rule : rules) {
        auto base = std::move(rule.density);
        rule.density = [base, keepClear](float x, float z, float y, Vec3 n, uint32_t hash) {
            return keepClear.contains(x, z) ? 0.0f : base(x, z, y, n, hash);
        };
    }
    return rules;
}

// CITY: several clear areas (dungeon footprint, city district)
std::vector<PlacementRule> placementRules(const Heightfield& hf, std::vector<Rect> keepClear) {
    std::vector<PlacementRule> rules = placementRules(hf);
    for (PlacementRule& rule : rules) {
        auto base = std::move(rule.density);
        rule.density = [base, keepClear](float x, float z, float y, Vec3 n, uint32_t hash) {
            for (const Rect& r : keepClear)
                if (r.contains(x, z)) return 0.0f;
            return base(x, z, y, n, hash);
        };
    }
    return rules;
}

}  // namespace game

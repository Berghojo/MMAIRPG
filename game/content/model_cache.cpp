#include "game/content/model_cache.hpp"

#include <chrono>

#include "engine/core/jobs.hpp"

namespace game {

uint64_t meshKey(Appearance a) {
    a.colours.fill(0);
    return a.hash();
}

int ModelCache::add(const Appearance& a) {
    const uint64_t key = meshKey(a);
    if (const auto it = index_.find(key); it != index_.end()) return it->second;
    Entry e;
    e.look = a;
    e.look.colours.fill(0);
    entries_.push_back(std::move(e));
    const int i = int(entries_.size()) - 1;
    index_.emplace(key, i);
    return i;
}

int ModelCache::find(const Appearance& a) const {
    const auto it = index_.find(meshKey(a));
    return it == index_.end() ? -1 : it->second;
}

void ModelCache::build(mm::JobSystem* jobs, int lods) {
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<int> todo;
    for (size_t i = 0; i < entries_.size(); ++i)
        if (!entries_[i].model) todo.push_back(int(i));
    // one model per job: sculpting is ~1 s each and deterministic, so the order does not matter
    auto one = [&](int k) {
        Entry& e = entries_[size_t(todo[size_t(k)])];
        BuildOptions o;
        o.lods = lods;
        e.model = std::make_unique<CharacterModel>(buildCharacter(e.look, o));
    };
    if (jobs) jobs->parallelFor(int(todo.size()), 1, [&](int b, int en) {
        for (int k = b; k < en; ++k) one(k);
    });
    else
        for (int k = 0; k < int(todo.size()); ++k) one(k);
    buildMs_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

}  // namespace game

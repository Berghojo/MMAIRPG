#pragma once
// Built character models shared by many characters (crowds): keyed by the mesh-defining part of an
// Appearance (colours zeroed, they only change materials), built once in parallel on the job system.
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "game/content/characters.hpp"

namespace game {

/** Cache key of the meshes an Appearance produces: its hash with the colours zeroed. */
uint64_t meshKey(Appearance a);

class ModelCache {
public:
    /** Registers an appearance; returns the index of its (possibly shared) model. Not built yet. */
    int add(const Appearance& a);
    /** Builds every model registered since the last call, in parallel when `jobs` is given. */
    void build(mm::JobSystem* jobs, int lods = CharacterModel::LODS);
    int find(const Appearance& a) const;
    size_t size() const { return entries_.size(); }
    const CharacterModel& model(int i) const { return *entries_[size_t(i)].model; }
    const Appearance& appearance(int i) const { return entries_[size_t(i)].look; }
    bool built(int i) const { return entries_[size_t(i)].model != nullptr; }
    /** Milliseconds the last build() took. */
    double buildMs() const { return buildMs_; }

private:
    struct Entry {
        Appearance look;  // colours zeroed
        std::unique_ptr<CharacterModel> model;
    };
    std::vector<Entry> entries_;
    std::unordered_map<uint64_t, int> index_;
    double buildMs_ = 0;
};

}  // namespace game

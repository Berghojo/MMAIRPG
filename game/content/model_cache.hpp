#pragma once
// Built character models shared by many characters (crowds): keyed by the mesh-defining part of an
// Appearance (colours zeroed, they only change materials), built once in parallel on the job system.
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "game/content/characters.hpp"

namespace game {

/** Cache key of the meshes an Appearance produces: its hash with the colours zeroed. */
uint64_t meshKey(Appearance a);

/** Bump when CharacterModel's layout, its serialisation or the meshes the sculptor produces change.
 * 2: lofted garments and hard-surface armour (plates, rims, fills), cascaded LOD simplification. */
constexpr uint32_t MODEL_FILE_VERSION = 23;  // 3: hand-modelled weapons, 4: modelled armour, 5: heavy plate, beard cards, 6: stubble, 7: light armour, 8: vertex piece tag, 9: modelled boots, 10: steam weapon parts, 11: tassets, thigh rig, cuirass, pockets, cape, 12: cuirass back plate, gorget, blended tassets, 13: open coats, bodice, V neckline, 14: slim builds, coats fitted to the hips, 15: eight class looks (bustiers, short coats, asymmetric pauldrons, steam hammer), 16: triangle budgets per LOD, weapon LODs, 17: concept pass (bra cups, tailed coats, thigh boots, open faces), 18: studded dusters, 19: single-sided hair cards, simplified hair sheets, wider beard cards, 20: spiked pauldrons, heavier steam rifle, 21: V torso, heroic Schuetze proportions, 22: belts and bandoliers over hollow coats, 23: leaner, more muscular Schuetze pair

/** Writes a built model (versioned binary; `key` = meshKey, `stamp` = build fingerprint). Atomic (temp + rename). */
bool saveModel(const std::string& path, uint64_t key, uint64_t stamp, const CharacterModel& m);
/** Reads a model written by saveModel. Checks magic, version, key, stamp, counts, index ranges, bone
 * references and finite bounded positions; any mismatch or corruption is a miss (returns false). */
bool loadModel(const std::string& path, uint64_t key, uint64_t stamp, CharacterModel& out);
/** 64-bit FNV-1a of a file's bytes (0 if unreadable). */
uint64_t fileHash(const std::string& path);
/** Fingerprint of everything that shapes the meshes: the executable (size + mtime, i.e. the sculpting
 * code it was built from) and the MakeHuman asset's bytes. */
uint64_t characterBuildStamp(const std::string& executable);
/** $XDG_CACHE_HOME/mmairpg or ~/.cache/mmairpg (created); empty when unavailable. */
std::string defaultModelCacheDir();

class ModelCache {
public:
    /** Registers an appearance; returns the index of its (possibly shared) model. Not built yet. */
    int add(const Appearance& a);
    /** Persist built models in `dir` (empty = off); `stamp` from characterBuildStamp(). */
    void setDiskCache(std::string dir, uint64_t stamp) { dir_ = std::move(dir), stamp_ = stamp ^ policyStamp(); }
    /** Triangle budgets the models are built with (part of the disk cache key). Set before build(). */
    void setPolicy(const CharacterLodPolicy& policy) { policy_ = policy; }
    /** Builds every model registered since the last call, in parallel when `jobs` is given; models
     * found in the disk cache are loaded instead of sculpted, new ones are saved. */
    void build(mm::JobSystem* jobs, int lods = CharacterModel::LODS);
    int find(const Appearance& a) const;
    size_t size() const { return entries_.size(); }
    const CharacterModel& model(int i) const { return *entries_[size_t(i)].model; }
    const Appearance& appearance(int i) const { return entries_[size_t(i)].look; }
    bool built(int i) const { return entries_[size_t(i)].model != nullptr; }
    /** Milliseconds the last build() took. */
    double buildMs() const { return buildMs_; }
    /** Models the last build() loaded from disk / sculpted. */
    int loaded() const { return loaded_; }
    int sculpted() const { return sculpted_; }

private:
    struct Entry {
        Appearance look;  // colours zeroed
        std::unique_ptr<CharacterModel> model;
    };
    std::vector<Entry> entries_;
    std::unordered_map<uint64_t, int> index_;
    double buildMs_ = 0;
    std::string dir_;
    uint64_t stamp_ = 0;
    CharacterLodPolicy policy_;
    uint64_t policyStamp() const {
        uint64_t h = 0x9e3779b97f4a7c15ull;
        for (uint32_t t : policy_.triangles) h = (h ^ t) * 0x100000001b3ull;
        return h;
    }
    int loaded_ = 0, sculpted_ = 0;
};

}  // namespace game

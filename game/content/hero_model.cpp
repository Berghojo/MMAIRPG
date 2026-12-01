#include "game/content/hero_model.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <utility>

#include "game/content/model_cache.hpp"

namespace game {

namespace {
constexpr size_t MAX_CACHED_HERO_MODELS = 48;
constexpr uint64_t HERO_BANK_INDEX_PERCENT = 400, HERO_BANK_VERTEX_PERCENT = 200;
constexpr const char* HERO_FILE_PREFIX = "hero-";
constexpr const char* HERO_FILE_SUFFIX = ".mmc";

mm::MeshHandle appendPacked(PackedHeroModel& out, mm::MeshData& mesh) {
    mm::MeshHandle handle;
    if (mesh.indices.empty()) return handle;
    handle.firstIndex = uint32_t(out.indices.size());
    handle.indexCount = uint32_t(mesh.indices.size());
    handle.baseVertex = int32_t(out.vertices.size());
    mesh.bounds(handle.center, handle.radius);
    out.vertices.insert(out.vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
    if (mesh.skin.size() == mesh.vertices.size()) out.skin.insert(out.skin.end(), mesh.skin.begin(), mesh.skin.end());
    else out.skin.resize(out.vertices.size());
    out.indices.insert(out.indices.end(), mesh.indices.begin(), mesh.indices.end());
    mesh = {};
    return handle;
}

uint64_t policyFingerprint(const CharacterLodPolicy& policy) {
    uint64_t hash = 0x9e3779b97f4a7c15ull;
    for (uint32_t triangles : policy.triangles) hash = (hash ^ triangles) * 0x100000001b3ull;
    for (float share : policy.weaponShare) {
        uint32_t bits = 0;
        std::memcpy(&bits, &share, sizeof bits);
        hash = (hash ^ bits) * 0x100000001b3ull;
    }
    return hash;
}

bool modelCacheEnabled() {
    const char* disabled = std::getenv("MMAIRPG_NO_MODEL_CACHE");
    return !disabled || !*disabled || *disabled == '0';
}

struct HeroDiskCache {
    CharacterLodPolicy policy;
    std::once_flag resolved;
    std::string directory;
    uint64_t stamp = 0;

    void resolve() {
        if (!modelCacheEnabled()) return;
        directory = defaultModelCacheDir();
        stamp = characterBuildStamp(currentExecutablePath()) ^ policyFingerprint(policy);
    }
    std::string pathOf(uint64_t key) const {
        char name[64];
        std::snprintf(name, sizeof name, "/%s%016llx%s", HERO_FILE_PREFIX, static_cast<unsigned long long>(key), HERO_FILE_SUFFIX);
        return directory + name;
    }
};

CharacterModel loadOrSculpt(HeroDiskCache& cache, const Appearance& look) {
    std::call_once(cache.resolved, [&] { cache.resolve(); });
    BuildOptions options;
    options.policy = cache.policy;
    if (cache.directory.empty()) return buildCharacter(look, options);
    const uint64_t key = look.hash();
    const std::string path = cache.pathOf(key);
    CharacterModel model;
    if (loadModel(path, key, cache.stamp, model) && model.lodCount == CharacterModel::LODS) {
        std::error_code ignored;
        std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now(), ignored);
        return model;
    }
    model = buildCharacter(look, options);
    saveModel(path, key, cache.stamp, model);
    pruneHeroModels(cache.directory, MAX_CACHED_HERO_MODELS);
    return model;
}
}  // namespace

PackedHeroModel packHeroModel(CharacterModel&& model) {
    PackedHeroModel out;
    for (size_t lod = 0; lod < model.lods.size(); ++lod)
        for (size_t slot = 0; slot < SLOT_COUNT; ++slot) out.slots[lod][slot] = appendPacked(out, model.lods[lod].slots[slot]);
    out.parts.reserve(model.rigid.size());
    for (RigidPart& part : model.rigid) {
        std::array<mm::MeshHandle, CharacterModel::LODS> handles{};
        for (size_t lod = 0; lod < handles.size(); ++lod) handles[lod] = appendPacked(out, part.lods[lod]);
        out.parts.push_back(handles);
    }
    out.skeletonAndParts = std::move(model);
    return out;
}

mm::MeshHandle placedInRegion(mm::MeshHandle packed, const mm::MeshRegion& region) {
    if (packed.indexCount == 0) return packed;
    packed.firstIndex += region.firstIndex;
    packed.baseVertex += int32_t(region.firstVertex);
    return packed;
}

HeroBankSize heroBankSize(const CharacterLodPolicy& policy) {
    uint64_t triangles = 0;
    for (uint32_t budget : policy.triangles) triangles += budget;
    return {uint32_t(triangles * 3 * HERO_BANK_VERTEX_PERCENT / 100), uint32_t(triangles * 3 * HERO_BANK_INDEX_PERCENT / 100)};
}

void HeroModelBuilder::request(int look, const Appearance& appearance) {
    pending_ = Request{++generation_, look, appearance};
    launchPending();
}

void HeroModelBuilder::cancel() {
    ++generation_;
    pending_.reset();
}

void HeroModelBuilder::launchPending() {
    if (flight_ || !pending_) return;
    auto flight = std::make_shared<Flight>();
    flight->generation = pending_->generation;
    flight_ = flight;
    jobs_.runBackground(flight->counter, [flight, request = std::move(*pending_), build = build_] {
        auto result = std::make_unique<HeroBuild>();
        result->generation = request.generation;
        result->look = request.look;
        result->appearance = request.appearance;
        try {
            result->model = packHeroModel(build(request.appearance));
            result->ok = true;
        } catch (const std::exception& error) {
            std::fprintf(stderr, "Held: Modell konnte nicht gebaut werden: %s\n", error.what());
        }
        flight->result = std::move(result);
    });
    pending_.reset();
}

std::unique_ptr<HeroBuild> HeroModelBuilder::poll() {
    if (!flight_ || !flight_->counter.done()) return nullptr;
    std::unique_ptr<HeroBuild> result = std::move(flight_->result);
    flight_.reset();
    launchPending();
    if (!result || result->generation != generation_) return nullptr;
    return result;
}

std::unique_ptr<HeroBuild> HeroModelBuilder::finish() {
    std::unique_ptr<HeroBuild> latest;
    while (flight_) {
        jobs_.wait(flight_->counter);
        if (std::unique_ptr<HeroBuild> result = poll()) latest = std::move(result);
    }
    return latest;
}

HeroModelBuilder::BuildFn heroModelSource(const CharacterLodPolicy& policy) {
    auto cache = std::make_shared<HeroDiskCache>();
    cache->policy = policy;
    return [cache](const Appearance& look) { return loadOrSculpt(*cache, look); };
}

void pruneHeroModels(const std::string& directory, size_t keep) {
    namespace fs = std::filesystem;
    std::vector<std::pair<fs::file_time_type, fs::path>> files;
    std::error_code error;
    for (fs::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error)) {
        const std::string name = entry->path().filename().string();
        if (name.rfind(HERO_FILE_PREFIX, 0) != 0 || entry->path().extension() != HERO_FILE_SUFFIX) continue;
        std::error_code timeError;
        const fs::file_time_type written = entry->last_write_time(timeError);
        if (!timeError) files.emplace_back(written, entry->path());
    }
    if (files.size() <= keep) return;
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (size_t i = keep; i < files.size(); ++i) {
        std::error_code ignored;
        fs::remove(files[i].second, ignored);
    }
}

}  // namespace game

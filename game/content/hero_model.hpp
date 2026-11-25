#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/jobs.hpp"
#include "game/content/characters.hpp"

namespace game {

struct PackedHeroModel {
    std::vector<mm::MeshVertex> vertices;
    std::vector<mm::SkinInfluence> skin;
    std::vector<uint32_t> indices;
    std::array<std::array<mm::MeshHandle, SLOT_COUNT>, CharacterModel::LODS> slots{};
    std::vector<std::array<mm::MeshHandle, CharacterModel::LODS>> parts;
    CharacterModel skeletonAndParts;
};

PackedHeroModel packHeroModel(CharacterModel&& model);
mm::MeshHandle placedInRegion(mm::MeshHandle packed, const mm::MeshRegion& region);
struct HeroBankSize {
    uint32_t vertices = 0, indices = 0;
};
HeroBankSize heroBankSize(const CharacterLodPolicy& policy);

struct HeroBuild {
    uint64_t generation = 0;
    int look = 0;
    Appearance appearance;
    PackedHeroModel model;
    bool ok = false;
};

class HeroModelBuilder {
public:
    using BuildFn = std::function<CharacterModel(const Appearance&)>;

    HeroModelBuilder(mm::JobSystem& jobs, BuildFn build) : jobs_(jobs), build_(std::move(build)) {}

    void request(int look, const Appearance& appearance);
    void cancel();
    std::unique_ptr<HeroBuild> poll();
    std::unique_ptr<HeroBuild> finish();
    bool busy() const { return flight_ != nullptr || pending_.has_value(); }
    bool buildsLatest() const { return pending_.has_value() || (flight_ && flight_->generation == generation_); }

private:
    struct Request {
        uint64_t generation;
        int look;
        Appearance appearance;
    };
    struct Flight {
        uint64_t generation = 0;
        mm::JobSystem::Counter counter;
        std::unique_ptr<HeroBuild> result;
    };
    void launchPending();

    mm::JobSystem& jobs_;
    BuildFn build_;
    uint64_t generation_ = 0;
    std::optional<Request> pending_;
    std::shared_ptr<Flight> flight_;
};

HeroModelBuilder::BuildFn heroModelSource(const CharacterLodPolicy& policy);
void pruneHeroModels(const std::string& directory, size_t keep);

}  // namespace game

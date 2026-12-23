#pragma once
#include <array>
#include <string>
#include <vector>

#include "engine/render/mesh.hpp"
#include "engine/render/renderer.hpp"
#include "game/content/characters.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/enemy_rig.hpp"
#include "game/pbr_assets.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

class EnemyView {
public:
    static constexpr int LODS = 3;
    enum class Prop : uint8_t { JunkPile, SnapTrap, ScrapLump, SignalCrystal, Count };

    void load(const EnemyCatalog& catalog, PbrAssetBank& bank, mm::MeshPool& pool);
    bool hasModel(const Actor& a) const;
    int64_t draw(const Actor& a, const EnemyDef& def, const CharacterState& anim, const mm::Pose& pose, const mm::Mat4& root, int lod, mm::Renderer& renderer);
    void drawCamps(const WorldSim& sim, const std::string& map, const mm::Camera& camera, mm::Renderer& renderer);
    void drawHazards(const WorldSim& sim, const mm::Camera& camera, mm::Renderer& renderer) const;
    static bool visible(const Actor& a, const mm::Camera& camera);

private:
    struct Model {
        EnemyRig rig;
        std::array<mm::MeshHandle, LODS> mesh{};
        std::array<uint32_t, LODS> material{};
        const UploadedGlb* source = nullptr;
    };
    struct CampProp {
        Prop prop = Prop::JunkPile;
        mm::Mat4 model;
        mm::Vec3 centre;
    };
    void drawProp(Prop prop, const mm::Mat4& model, mm::Vec3 centre, const mm::Camera& camera, mm::Renderer& renderer) const;
    void placeCampProps(const WorldSim& sim, const std::string& map);
    static Model collect(const UploadedGlb* glb);
    std::vector<Model> models_;
    std::array<Model, size_t(Prop::Count)> props_{};
    std::vector<CampProp> campProps_;
    std::string placedFor_;
    std::vector<mm::Mat4> world_;
};

}  // namespace game

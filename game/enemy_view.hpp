#pragma once
#include <array>
#include <optional>
#include <span>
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

    /** `companions`: bodies that fight for the heroes; their models follow the catalog's, in order. */
    void load(const EnemyCatalog& catalog, std::span<const EnemyDef> companions, PbrAssetBank& bank, mm::MeshPool& pool);
    bool hasModel(const Actor& a) const;
    bool hovers(const Actor& a) const;
    int64_t draw(const Actor& a, const EnemyDef& def, const CharacterState& anim, const mm::Pose& pose, const mm::Mat4& root, int lod, float struckSeconds, float heat, float ice, mm::Renderer& renderer);
    void drawHideouts(const WorldSim& sim, const mm::Camera& camera, mm::Renderer& renderer) const;
    void drawHazards(const WorldSim& sim, const mm::Camera& camera, mm::Renderer& renderer) const;
    void drawBarriers(const WorldSim& sim, const mm::Camera& camera, float seconds, mm::Renderer& renderer) const;
    /** Where a bone of the body drawn last is right now. */
    std::optional<mm::Vec3> jointDrawnLast(const Actor& a, const std::string& bone) const;
    static bool visible(const Actor& a, const mm::Camera& camera);

private:
    struct Model {
        EnemyRig rig;
        std::array<mm::MeshHandle, LODS> mesh{};
        std::array<uint32_t, LODS> material{};
        const UploadedGlb* source = nullptr;
    };
    void drawProp(int prop, const mm::Mat4& model, mm::Vec3 centre, const mm::Camera& camera, mm::Renderer& renderer) const;
    static Model collect(const UploadedGlb* glb);
    std::vector<Model> models_;
    std::vector<Model> props_;
    std::vector<mm::Mat4> world_;
};

}  // namespace game

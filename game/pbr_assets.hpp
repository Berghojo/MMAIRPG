#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/core/vecmath.hpp"
#include "engine/render/glb_loader.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/pbr_material.hpp"
#include "engine/render/renderer.hpp"
#include "game/content/appearance.hpp"
#include "game/content/characters.hpp"
#include "game/content/custom_character.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/party.hpp"

namespace game {

struct UploadedSubmesh {
    mm::MeshHandle mesh;
    mm::GlbMaterial material;
    std::vector<mm::GlbImageData> images;
    std::string assetKey;
    uint32_t materialId = 0;
    uint32_t bodyRegionBit = 0;
};

struct UploadedGlb {
    std::vector<UploadedSubmesh> parts;
};

class PbrAssetBank {
public:
    const UploadedGlb* preloadGlb(const std::string& relPath, mm::MeshPool& pool);
    /** heroes = false: only the walker and raid boss glbs; bodies, hair, armour and weapons stay on the sculpt path. */
    void preloadAllCharacterAssets(mm::MeshPool& pool, bool heroes);
    void preloadAllEnvAssets(mm::MeshPool& pool);
    void registerMaterials(mm::PbrMaterialLibrary& lib);

    const UploadedGlb* find(const std::string& relPath) const;
    const mm::Skeleton& skeleton() const;
    const std::vector<mm::Mat4>& inverseBind() const;

    StowReach characterStowReach(const Appearance& a) const;
    void appendCharacterPbr(const Appearance& a, ClassId cls, Sex sex, int boneBase, const std::vector<mm::Mat4>& boneWorld,
                            float weaponDrawn, bool hideWeapons, std::vector<mm::PbrDrawItem>& out, int64_t* outTriangles = nullptr) const;
    void appendPropPbr(const std::string& relPath, const mm::Mat4& model, bool castsShadow, std::vector<mm::PbrDrawItem>& out) const;

private:
    std::unordered_map<std::string, UploadedGlb> glbs_;
    std::vector<std::string> order_;
};

}  // namespace game

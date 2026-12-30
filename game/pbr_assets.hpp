#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/core/jobs.hpp"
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
    std::string nodeName;
};

struct UploadedGlb {
    std::vector<UploadedSubmesh> parts;
    std::vector<mm::GlbSkin> skins;
};

enum class GlbJoints : uint8_t { Humanoid, Own };

class PbrAssetBank {
public:
    /** Reads models and decodes pictures on these workers from now on. */
    void workWith(mm::JobSystem& jobs) { jobs_ = &jobs; }
    /** Many models at once, in the same order and with the same result as one by one. */
    void preloadGlbs(const std::vector<std::string>& relPaths, mm::MeshPool& pool, GlbJoints joints = GlbJoints::Humanoid, const std::function<void(float)>& progress = {});
    /** Loads whatever is still missing and makes it ready to be drawn. */
    void stock(const std::vector<std::string>& relPaths, mm::MeshPool& pool, mm::PbrMaterialLibrary& lib);
    const UploadedGlb* preloadGlb(const std::string& relPath, mm::MeshPool& pool, GlbJoints joints = GlbJoints::Humanoid);
    /** heroes = false: only the walker and raid boss glbs; bodies, hair, armour and weapons stay on the sculpt path. */
    void preloadAllCharacterAssets(mm::MeshPool& pool, bool heroes);
    void preloadAllEnvAssets(mm::MeshPool& pool, const std::function<void(float)>& progress);
    /** Registers the materials of every glb loaded since the last call. */
    void registerMaterials(mm::PbrMaterialLibrary& lib);
    /** Number of glbs loaded so far; forgetSince(n) drops every glb loaded after the first n (their pool data goes with MeshPool::truncate). */
    size_t glbCount() const { return order_.size(); }
    void forgetSince(size_t count);
    /** Every glb below models/env except the per-map district folders (loaded with their map). */

    const UploadedGlb* find(const std::string& relPath) const;
    const UploadedGlb* findOrLoad(const std::string& relPath, mm::MeshPool& pool, mm::PbrMaterialLibrary& lib);
    /** A mesh made at load time that wears the named material of a loaded model. */
    void addShape(const std::string& name, const mm::MeshData& mesh, const std::string& dressedLike, const std::string& material, mm::MeshPool& pool);
    const mm::Skeleton& skeleton() const;
    const std::vector<mm::Mat4>& inverseBind() const;

    StowReach characterStowReach(const Appearance& a) const;
    void appendCharacterPbr(const Appearance& a, ClassId cls, Sex sex, int boneBase, const std::vector<mm::Mat4>& boneWorld,
                            float weaponDrawn, bool hideWeapons, std::vector<mm::PbrDrawItem>& out, int64_t* outTriangles = nullptr) const;
    void appendPropPbr(const std::string& relPath, const mm::Mat4& model, bool castsShadow, std::vector<mm::PbrDrawItem>& out) const;

private:
    const UploadedGlb* adopt(const std::string& relPath, mm::GlbAsset& asset, mm::MeshPool& pool, GlbJoints joints);
    void uploadNewTextures(mm::PbrMaterialLibrary& lib);
    void inParallel(int count, const std::function<void(int)>& work) const;

    mm::JobSystem* jobs_ = nullptr;
    std::unordered_map<std::string, UploadedGlb> glbs_;
    std::vector<std::string> order_;
    size_t registered_ = 0;
    std::unordered_set<std::string> missing_;
};

}  // namespace game

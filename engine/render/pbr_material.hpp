#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/gfx/gpu.hpp"
#include "engine/render/glb_loader.hpp"

namespace mm {

inline constexpr uint32_t PBR_CLOTH = 4;
inline constexpr uint32_t PBR_LAMP = 8;
inline constexpr uint32_t PBR_EARTH = 16;
inline constexpr uint32_t PBR_WORN = 32;

struct PbrMaterialGpu {
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    Vec4 params{0.0f, 1.0f, 1.0f, 1.0f};
    Vec4 emissiveCutoff{0.0f, 0.0f, 0.0f, 0.5f};
    uint32_t alphaMode = 0;
    uint32_t doubleSided = 0;
    uint32_t shadingModel = 0;
    uint32_t flags = 0;
};

struct PbrMaterialBinding {
    PbrMaterialGpu gpu;
    uint32_t baseColorTex = 0;
    uint32_t normalTex = 0;
    uint32_t ormTex = 0;
    uint32_t emissiveTex = 0;
    uint32_t dyeMaskTex = 0;
};

class PbrMaterialLibrary {
public:
    PbrMaterialLibrary();

    uint32_t uploadTextureRgba(const std::string& cacheKey, int width, int height, const uint8_t* rgba, bool srgb, bool repeat = true);
    bool hasTexture(const std::string& cacheKey) const { return textureCache_.count(cacheKey) != 0; }
    uint32_t uploadTextureFromMemory(const std::string& cacheKey, const std::vector<uint8_t>& pngBytes, bool srgb, bool repeat = true);
    uint32_t registerMaterial(const GlbMaterial& mat, const std::vector<uint32_t>& imageTextureIds);
    uint32_t registerGlbAssetMaterials(const std::string& assetKey, const GlbAsset& asset, std::vector<uint32_t>& outMaterialIds);
    void uploadMaterialBuffer();

    void bindMaterialTextures(uint32_t materialId) const;
    void bindMaterialTexturesCached(uint32_t materialId, std::array<uint32_t, 5>& bound, bool glassOnly = false) const;
    void bindBaseColorCached(uint32_t materialId, uint32_t& boundBase) const;
    const PbrMaterialBinding& material(uint32_t materialId) const;
    /** Materials with the same number share all their textures. */
    uint32_t textureSet(uint32_t materialId) const { return textureSets_[materialId < textureSets_.size() ? size_t(materialId) : 0u]; }
    const Buffer& gpuBuffer() const { return materialSsbo_; }
    size_t materialCount() const { return materials_.size(); }

private:
    uint32_t createSolidTexture(uint8_t r, uint8_t g, uint8_t b, uint8_t a, bool srgb);

    std::vector<GpuTexture> textures_;
    std::unordered_map<std::string, uint32_t> textureCache_;
    uint32_t textureSetOf(const PbrMaterialBinding& b);

    std::vector<PbrMaterialBinding> materials_;
    std::vector<uint32_t> textureSets_;
    std::map<std::array<uint32_t, 5>, uint32_t> textureSetNumbers_;
    std::unordered_map<std::string, uint32_t> materialCache_;
    std::unordered_map<std::string, uint32_t> bindingCache_;
    Buffer materialSsbo_;
    bool dirty_ = true;

    uint32_t defWhite_ = 0;
    uint32_t defNormal_ = 0;
    uint32_t defOrm_ = 0;
    uint32_t defBlack_ = 0;
    uint32_t defZero_ = 0;
};

}  // namespace mm

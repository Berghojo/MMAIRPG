#include "engine/render/pbr_material.hpp"

#include <algorithm>
#include <array>
#include <cctype>

#include "engine/gfx/image.hpp"

namespace mm {
namespace {

std::string lowerStr(std::string s) {
    for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool isOpenGround(const std::string& material) {
    static constexpr std::array<const char*, 5> KINDS = {"grass", "field", "dirt", "ballast", "rock_dark"};
    return std::find(KINDS.begin(), KINDS.end(), material) != KINDS.end();
}

}  // namespace

PbrMaterialLibrary::PbrMaterialLibrary() {
    defWhite_ = createSolidTexture(255, 255, 255, 255, true);
    defNormal_ = createSolidTexture(128, 128, 255, 255, false);
    defOrm_ = createSolidTexture(255, 255, 255, 255, false);
    defBlack_ = createSolidTexture(0, 0, 0, 255, true);
    defZero_ = createSolidTexture(0, 0, 0, 0, false);

    GlbMaterial defMat;
    defMat.name = "default";
    registerMaterial(defMat, {});
    uploadMaterialBuffer();
}

uint32_t PbrMaterialLibrary::createSolidTexture(uint8_t r, uint8_t g, uint8_t b, uint8_t a, bool srgb) {
    const uint8_t px[4] = {r, g, b, a};
    TextureDesc td;
    td.width = 1;
    td.height = 1;
    td.levels = 1;
    td.format = srgb ? gl::SRGB8_ALPHA8 : gl::RGBA8;
    td.minFilter = gl::LINEAR;
    td.magFilter = gl::LINEAR;
    td.wrap = gl::REPEAT;
    GpuTexture tex(td);
    tex.upload(0, 0, gl::RGBA, gl::UNSIGNED_BYTE, px);
    textures_.push_back(std::move(tex));
    return uint32_t(textures_.size() - 1);
}

uint32_t PbrMaterialLibrary::uploadTextureRgba(const std::string& cacheKey, int width, int height, const uint8_t* rgba, bool srgb, bool repeat) {
    if (!cacheKey.empty()) {
        auto it = textureCache_.find(cacheKey);
        if (it != textureCache_.end()) return it->second;
    }
    if (width <= 0 || height <= 0 || !rgba) return srgb ? defWhite_ : defOrm_;
    TextureDesc td;
    td.width = width;
    td.height = height;
    td.levels = 0;
    td.format = srgb ? gl::SRGB8_ALPHA8 : gl::RGBA8;
    td.minFilter = gl::LINEAR_MIPMAP_LINEAR;
    td.magFilter = gl::LINEAR;
    td.wrap = repeat ? gl::REPEAT : gl::CLAMP_TO_EDGE;
    td.anisotropy = 8.0f;
    GpuTexture tex(td);
    tex.upload(0, 0, gl::RGBA, gl::UNSIGNED_BYTE, rgba);
    tex.generateMips();
    textures_.push_back(std::move(tex));
    const uint32_t id = uint32_t(textures_.size() - 1);
    if (!cacheKey.empty()) textureCache_.emplace(cacheKey, id);
    return id;
}

uint32_t PbrMaterialLibrary::uploadTextureFromMemory(const std::string& cacheKey, const std::vector<uint8_t>& pngBytes, bool srgb, bool repeat) {
    if (!cacheKey.empty()) {
        auto it = textureCache_.find(cacheKey);
        if (it != textureCache_.end()) return it->second;
    }
    DecodedImage img;
    if (pngBytes.empty() || !decodePng(pngBytes.data(), pngBytes.size(), img)) return srgb ? defWhite_ : defOrm_;
    return uploadTextureRgba(cacheKey, img.width, img.height, img.rgba.data(), srgb, repeat);
}

uint32_t PbrMaterialLibrary::registerMaterial(const GlbMaterial& mat, const std::vector<uint32_t>& imageTextureIds) {
    auto pickTex = [&](int imgIdx, uint32_t fallback) -> uint32_t {
        if (imgIdx >= 0 && size_t(imgIdx) < imageTextureIds.size()) return imageTextureIds[size_t(imgIdx)];
        return fallback;
    };
    PbrMaterialBinding b;
    b.baseColorTex = pickTex(mat.baseColorTex, defWhite_);
    b.normalTex = pickTex(mat.normalTex, defNormal_);
    b.ormTex = pickTex(mat.ormTex, defOrm_);
    b.emissiveTex = pickTex(mat.emissiveTex, defBlack_);
    b.dyeMaskTex = pickTex(mat.dyeMaskTex, defZero_);

    b.gpu.baseColor = mat.baseColor;
    b.gpu.params = {mat.metallic, mat.roughness, mat.normalScale, mat.occlusionStrength};
    b.gpu.emissiveCutoff = {mat.emissiveFactor.x, mat.emissiveFactor.y, mat.emissiveFactor.z, mat.alphaCutoff};
    b.gpu.alphaMode = uint32_t(mat.alphaMode);
    b.gpu.doubleSided = mat.doubleSided ? 1u : 0u;
    b.gpu.shadingModel = uint32_t(mat.shadingModel);
    b.gpu.flags = (mat.dyeMaskTex >= 0 ? 1u : 0u) | (mat.emissiveTex >= 0 ? 2u : 0u) | (mat.name.starts_with("fabric") ? PBR_CLOTH : 0u) |
                  (mat.name.find("lamp") != std::string::npos ? PBR_LAMP : 0u) | (isOpenGround(mat.name) ? PBR_EARTH : 0u) |
                  (mat.vertexMasks ? PBR_WORN : 0u);

    static_assert(sizeof(PbrMaterialBinding) == 84);
    std::string key(reinterpret_cast<const char*>(&b), sizeof(b));
    if (auto it = bindingCache_.find(key); it != bindingCache_.end()) return it->second;
    materials_.push_back(b);
    textureSets_.push_back(textureSetOf(b));
    dirty_ = true;
    const uint32_t id = uint32_t(materials_.size() - 1);
    bindingCache_.emplace(std::move(key), id);
    return id;
}

uint32_t PbrMaterialLibrary::registerGlbAssetMaterials(const std::string& assetKey, const GlbAsset& asset, std::vector<uint32_t>& outMaterialIds) {
    outMaterialIds.clear();
    std::vector<uint32_t> imgTexIds(asset.images.size(), defWhite_);
    std::vector<uint8_t> imgIsSrgb(asset.images.size(), 1);
    for (const GlbMaterial& m : asset.materials) {
        if (m.normalTex >= 0 && size_t(m.normalTex) < imgIsSrgb.size()) imgIsSrgb[size_t(m.normalTex)] = 0;
        if (m.ormTex >= 0 && size_t(m.ormTex) < imgIsSrgb.size()) imgIsSrgb[size_t(m.ormTex)] = 0;
        if (m.dyeMaskTex >= 0 && size_t(m.dyeMaskTex) < imgIsSrgb.size()) imgIsSrgb[size_t(m.dyeMaskTex)] = 0;
    }
    for (size_t i = 0; i < asset.images.size(); ++i) {
        const std::string key = assetKey.empty() ? std::string() : (assetKey + "#img" + std::to_string(i));
        if (!asset.images[i].bytes.empty()) {
            const bool srgb = imgIsSrgb[i] != 0;
            imgTexIds[i] = uploadTextureFromMemory(key, asset.images[i].bytes, srgb, true);
            if (imgTexIds[i] == defWhite_ && !srgb) imgTexIds[i] = defOrm_;
        }
    }
    outMaterialIds.reserve(asset.materials.size());
    for (size_t i = 0; i < asset.materials.size(); ++i) {
        const std::string mKey = assetKey.empty() ? std::string() : (assetKey + "#mat" + std::to_string(i));
        if (!mKey.empty()) {
            auto it = materialCache_.find(mKey);
            if (it != materialCache_.end()) {
                outMaterialIds.push_back(it->second);
                continue;
            }
        }
        GlbMaterial mat = asset.materials[i];
        if (mat.dyeMaskTex < 0) {
            const std::string mLower = lowerStr(mat.name);
            for (size_t ii = 0; ii < asset.images.size(); ++ii) {
                const std::string uLower = lowerStr(asset.images[ii].uri);
                if (uLower.find("dyemask") != std::string::npos || (mLower.find("armor") != std::string::npos && uLower.find("mask") != std::string::npos)) {
                    mat.dyeMaskTex = int(ii);
                    break;
                }
            }
        }
        const uint32_t id = registerMaterial(mat, imgTexIds);
        if (!mKey.empty()) materialCache_.emplace(mKey, id);
        outMaterialIds.push_back(id);
    }
    return outMaterialIds.empty() ? 0u : outMaterialIds[0];
}

uint32_t PbrMaterialLibrary::textureSetOf(const PbrMaterialBinding& b) {
    const std::array<uint32_t, 5> textures = {b.baseColorTex, b.normalTex, b.ormTex, b.emissiveTex, b.dyeMaskTex};
    return textureSetNumbers_.emplace(textures, uint32_t(textureSetNumbers_.size())).first->second;
}

void PbrMaterialLibrary::uploadMaterialBuffer() {
    if (!dirty_ || materials_.empty()) return;
    std::vector<PbrMaterialGpu> gpuData;
    gpuData.reserve(materials_.size());
    for (const PbrMaterialBinding& b : materials_) gpuData.push_back(b.gpu);
    materialSsbo_ = Buffer(gpuData.size() * sizeof(PbrMaterialGpu), gpuData.data(), gl::DYNAMIC_STORAGE_BIT);
    dirty_ = false;
}

void PbrMaterialLibrary::bindMaterialTextures(uint32_t materialId) const {
    const PbrMaterialBinding& b = material(materialId);
    textures_[b.baseColorTex].bind(0);
    textures_[b.normalTex].bind(1);
    textures_[b.ormTex].bind(2);
    textures_[b.emissiveTex].bind(3);
    textures_[b.dyeMaskTex].bind(4);
}

void PbrMaterialLibrary::bindMaterialTexturesCached(uint32_t materialId, std::array<uint32_t, 5>& bound, bool glassOnly) const {
    const PbrMaterialBinding& b = material(materialId);
    const std::array<uint32_t, 5> want = {b.baseColorTex, b.normalTex, b.ormTex, b.emissiveTex, b.dyeMaskTex};
    for (unsigned unit = 0; unit < 5; ++unit) {
        if (glassOnly && unit != 0 && unit != 2) continue;
        if (bound[unit] == want[unit]) continue;
        textures_[want[unit]].bind(unit);
        bound[unit] = want[unit];
    }
}

void PbrMaterialLibrary::bindBaseColorCached(uint32_t materialId, uint32_t& boundBase) const {
    const PbrMaterialBinding& b = material(materialId);
    if (b.gpu.alphaMode != 1u || boundBase == b.baseColorTex) return;
    textures_[b.baseColorTex].bind(0);
    boundBase = b.baseColorTex;
}

const PbrMaterialBinding& PbrMaterialLibrary::material(uint32_t materialId) const {
    return materials_[materialId < materials_.size() ? size_t(materialId) : 0u];
}

}  // namespace mm

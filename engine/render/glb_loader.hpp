#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/render/mesh.hpp"

namespace mm {

enum class GlbAlphaMode : uint8_t { Opaque, Mask, Blend };
enum class GlbShadingModel : uint8_t { Standard, Skin, Hair, Water, Waterfall, Lava };

struct GlbImageData {
    std::string uri;
    std::string mimeType;
    std::vector<uint8_t> bytes;
};

struct GlbMaterial {
    std::string name;
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    float metallic = 0.0f;
    float roughness = 1.0f;
    float normalScale = 1.0f;
    float occlusionStrength = 1.0f;
    Vec3 emissiveFactor{0.0f, 0.0f, 0.0f};
    GlbAlphaMode alphaMode = GlbAlphaMode::Opaque;
    float alphaCutoff = 0.5f;
    bool doubleSided = false;
    bool vertexMasks = false;
    GlbShadingModel shadingModel = GlbShadingModel::Standard;
    uint32_t hideBodyMask = 0;
    int baseColorTex = -1;
    int normalTex = -1;
    int ormTex = -1;
    int emissiveTex = -1;
    int dyeMaskTex = -1;
};

struct GlbSkin {
    std::vector<std::string> jointNames;
    std::vector<Mat4> inverseBindMatrices;
};

struct GlbPrimitive {
    std::string materialName;
    Vec4 baseColor{1.0f, 1.0f, 1.0f, 1.0f};
    int materialIndex = -1;
    int skinIndex = -1;
    std::string nodeName;
    uint32_t bodyRegionBit = 0;
    MeshData mesh;
};

struct GlbAsset {
    std::vector<GlbPrimitive> primitives;
    std::vector<GlbMaterial> materials;
    std::vector<GlbImageData> images;
    std::vector<GlbSkin> skins;
};

/** LinkedImages leaves image files unread: `uri` then names the file. */
enum class GlbContent { Everything, LinkedImages, ShapeOnly };

bool parseGlbAsset(const uint8_t* data, size_t size, GlbAsset& out, const std::string& baseDir = {}, std::string* err = nullptr,
                   GlbContent content = GlbContent::Everything);
bool loadGlbAsset(const std::string& path, GlbAsset& out, std::string* err = nullptr, GlbContent content = GlbContent::Everything);

bool parseGlbPrimitives(const uint8_t* data, size_t size, std::vector<GlbPrimitive>& out, std::string* err = nullptr);
bool loadGlbPrimitives(const std::string& path, std::vector<GlbPrimitive>& out, std::string* err = nullptr);

bool parseGlb(const uint8_t* data, size_t size, MeshData& out, std::string* err = nullptr);
bool loadGlbFile(const std::string& path, MeshData& out, std::string* err = nullptr);

}  // namespace mm

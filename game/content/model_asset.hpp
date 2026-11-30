#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/render/hardsurface.hpp"

namespace game {

/** One material slot of a hand-modelled asset (tools/blender/mm_export.py), still or steam-driven. */
struct ModelAssetPart {
    int slot = 0;
    uint8_t motion = 0;
    mm::Vec3 pivot, axis{0, 0, 1};
    float amount = 0;
    /** The authored LOD chain, nearest first; an empty soup leaves the part out at that LOD. */
    std::vector<mm::hs::Soup> lods;
};

struct ModelAssetVent {
    mm::Vec3 pos, dir{0, 1, 0};
    float size = 0.1f;
};

struct ModelAsset {
    std::vector<ModelAssetPart> parts;
    std::vector<ModelAssetVent> vents;
    int lodCount = 0;
};

/** Parses an .mmm file's bytes; nullopt when it is malformed (bad magic, version, slot or index). */
std::optional<ModelAsset> parseModelAsset(std::vector<uint8_t> bytes);
std::optional<ModelAsset> loadModelAsset(const std::string& path);
/** Folder of the hand-modelled assets: $MM_ASSETS/models or the source tree's. */
std::string modelAssetDir();

}  // namespace game

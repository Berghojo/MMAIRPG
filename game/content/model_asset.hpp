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

/** Material roles an asset can use instead of a fixed slot; the piece's item decides the slot (leather or iron plate). */
enum MaterialRole : int { ROLE_PRIMARY = 0xF0, ROLE_ACCENT, ROLE_STRAP };
struct MaterialRoles {
    int primary, accent, strap;
};
int resolveSlot(int slot, const MaterialRoles& roles);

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
/** The asset at modelAssetDir()/`relativePath`, loaded once per process (thread-safe); nullopt when missing or broken. */
const std::optional<ModelAsset>& cachedModelAsset(const std::string& relativePath);

}  // namespace game

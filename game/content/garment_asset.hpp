#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "engine/render/mesh.hpp"
#include "game/content/appearance.hpp"
#include "game/content/model_asset.hpp"

namespace game {

struct HumanBody;

constexpr int GARMENT_SKIN_VERTICES = 4;

struct GarmentBind {
    std::array<uint32_t, GARMENT_SKIN_VERTICES> vertex{};
    std::array<float, GARMENT_SKIN_VERTICES> weight{};
    float lift = 0;
    mm::Vec3 slide{};
    uint8_t anchorBone = 0, anchorShare = 0;
};

struct GarmentAsset {
    ModelAsset model;
    uint32_t bodyVertices = 0;
    std::vector<std::vector<std::vector<GarmentBind>>> bindsPerPartAndLod;
};

std::optional<GarmentAsset> parseGarmentAsset(ModelAsset model, std::vector<uint8_t> binding);
const char* garmentAssetName(int item, bool feminine);
const GarmentAsset* cachedGarment(int item, bool feminine);
const GarmentAsset* cachedNamedGarment(const std::string& name);
/** Items of the hand-modelled class sets: their garment replaces every sculpted part of the slot. */
bool isModelledSetItem(int item);
const GarmentAsset* garmentFor(int item, bool feminine, const HumanBody& body);
/** The garment worn in a slot of a look: the relic's own if one is shown there, else the item's. */
const GarmentAsset* garmentFor(const Appearance& look, EquipSlot slot, bool feminine, const HumanBody& body);

std::vector<std::pair<int, mm::MeshData>> fitGarment(const GarmentAsset& garment, int lod, const HumanBody& body, const MaterialRoles& roles,
                                                     uint8_t pieceTag);

}  // namespace game

#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/appearance.hpp"
#include "game/content/maps.hpp"
#include "game/content/world_phase.hpp"
#include "game/sim/party.hpp"

namespace game {

enum class CivilLayer : uint8_t { Legs, Shirt, Footwear, Waistcoat, Jacket, Apron, Belt, Gloves, Neck, Bag, Head, Count };
constexpr int CIVIL_LAYERS = int(CivilLayer::Count);

enum BodyRegion : uint8_t {
    REGION_TORSO = 1,
    REGION_UPPER_ARMS = 2,
    REGION_FOREARMS = 4,
    REGION_HANDS = 8,
    REGION_HIPS = 16,
    REGION_THIGHS = 32,
    REGION_SHINS = 64,
    REGION_FEET = 128,
};

constexpr int CIVIL_SPECIES = int(Species::Count);
constexpr int CIVIL_ROLES = 8;

struct FloatRange {
    float min = 0, max = 0;
};

struct GarmentVariant {
    std::string id;
    mm::Vec3 primary, accent, strap;
};

struct ClothingDefinition {
    std::string id, name;
    CivilLayer layer = CivilLayer::Shirt;
    std::string primaryMaterial, accentMaterial, strapMaterial;
    std::vector<GarmentVariant> variants;
    uint8_t hides = 0;
    uint8_t species = 0;
    uint8_t sexes = 0;
    uint16_t excludedLayers = 0;
    std::vector<std::string> excludedIds;
    bool beardClash = false;
    bool flattensHair = false;
};

struct HairstyleDefinition {
    std::string id, name, asset;
    uint8_t species = 0;
    Hair fallback = Hair::Cropped;
};

struct FacialHairDefinition {
    std::string id, name, asset;
    uint8_t species = 0;
    FacialHair fallback = FacialHair::ShortBeard;
    bool longBeard = false;
};

struct MechanicalHeadDefinition {
    std::string id, name, asset;
    uint8_t species = 0;
};

struct FaceDefinition {
    std::string id, name, asset;
    Species species = Species::Human;
    Sex sex = Sex::Female;
};

struct CivilGarment {
    int16_t garment = -1;
    uint8_t variant = 0;
    bool worn() const { return garment >= 0; }
    bool operator==(const CivilGarment&) const = default;
};
using ClothingSelection = std::array<CivilGarment, CIVIL_LAYERS>;

struct GarmentOption {
    int garment = -1;
    float weight = 1;
};
using LayerOptions = std::array<std::vector<GarmentOption>, CIVIL_LAYERS>;

struct OutfitPreset {
    std::string id, name, profession;
    MapId district = MapId::Innenstadt;
    FloatRange dirt;
    std::vector<std::string> colours;
    LayerOptions layers;
};

struct DistrictDefinition {
    std::array<float, CIVIL_SPECIES> species{};
    std::array<std::vector<int>, CIVIL_ROLES> roles;
};

struct OutfitRule {
    CivilLayer layer = CivilLayer::Bag;
    float chance = 1;
    bool onlyIfEmpty = false;
    std::vector<GarmentOption> options;
};

struct OutfitKit {
    std::string id;
    float weight = 1;
    std::vector<OutfitRule> rules;
};

struct PhaseDefinition {
    float seconds = 0;
    FloatRange dirt;
    std::vector<OutfitKit> kits;
};

struct CharacterAppearanceDefinition {
    std::string id, name;
    MapId district = MapId::Innenstadt;
    int preset = -1;
    Species species = Species::Human;
    Sex sex = Sex::Female;
    std::optional<int> skin, eyes, glow, hairColour, beardColour;
    std::optional<int> face, hair, beard, head;
    std::array<std::optional<CivilGarment>, CIVIL_LAYERS> garments;
};

struct CivilCatalog {
    std::vector<ClothingDefinition> clothing;
    std::vector<HairstyleDefinition> hair;
    std::vector<FacialHairDefinition> beards;
    std::vector<MechanicalHeadDefinition> heads;
    std::vector<FaceDefinition> faces;
    std::vector<OutfitPreset> presets;
    std::vector<CharacterAppearanceDefinition> named;
    std::array<DistrictDefinition, MAP_COUNT> districts;
    std::array<PhaseDefinition, WORLD_PHASES> phases;
    std::vector<OutfitRule> rain, night;
    std::array<float, CIVIL_SPECIES> beardChance{};

    int clothingIndex(const std::string& id) const;
    int hairIndex(const std::string& id) const;
    int beardIndex(const std::string& id) const;
    int headIndex(const std::string& id) const;
    int faceIndex(const std::string& id) const;
    int presetIndex(const std::string& id) const;
    int namedIndex(const std::string& id) const;
    const ClothingDefinition* garment(int index) const { return at(clothing, index); }
    const HairstyleDefinition* hairstyle(int index) const { return at(hair, index); }
    const FacialHairDefinition* facialHair(int index) const { return at(beards, index); }
    const MechanicalHeadDefinition* mechanicalHead(int index) const { return at(heads, index); }
    const FaceDefinition* face(int index) const { return at(faces, index); }
    const OutfitPreset* preset(int index) const { return at(presets, index); }
    const FaceDefinition* faceOf(const Appearance& look) const;

private:
    template <typename T>
    static const T* at(const std::vector<T>& all, int index) {
        return index >= 0 && index < int(all.size()) ? &all[size_t(index)] : nullptr;
    }
};

bool addClothingDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addHairDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addBeardDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addHeadDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addFaceDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addOutfitDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addPhaseDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
bool addNamedDefinitions(const std::string& json, CivilCatalog& catalog, std::vector<std::string>& problems);
CivilCatalog loadCivilCatalog(const std::string& directory, std::vector<std::string>& problems);
const CivilCatalog& civilCatalog();

const char* civilLayerId(CivilLayer layer);
const char* speciesId(Species species);
bool parseSpeciesId(const std::string& id, Species& out);
std::string civilGarmentAsset(const ClothingDefinition& garment, Sex sex);
std::string hairUnderHatAsset(const HairstyleDefinition& hair);

}

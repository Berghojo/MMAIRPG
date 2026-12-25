#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "game/content/civil_clothing.hpp"
#include "game/content/civil_defs.hpp"

namespace game {

enum class NpcRole : uint8_t;

struct CivilEnvironment {
    bool rain = false;
    bool night = false;
};

struct CivilianIdentity {
    Species species = Species::Human;
    Sex sex = Sex::Female;
    uint8_t height = 128, weight = 128, muscle = 128, age = 128;
    uint8_t skinColour = 0, eyeColour = 0, glowColour = 0;
    int face = -1;
    int hair = -1;
    uint8_t hairColour = 0;
    int beard = -1;
    uint8_t beardColour = 0;
    int head = -1;
    bool operator==(const CivilianIdentity&) const = default;
};

struct CivilianLook {
    CivilianIdentity identity;
    int preset = -1;
    DressedClothing clothing;
    float dirt = 0;
};

struct NpcAppearanceRequest {
    uint32_t seed = 0;
    MapId district = MapId::Innenstadt;
    NpcRole role{};
    int preset = -1;
    std::string named;
    CivilEnvironment environment;
    WorldPhase phase = WorldPhase::Normal;
    std::optional<Species> species;
};

class NPCAppearanceGenerator {
public:
    explicit NPCAppearanceGenerator(const CivilCatalog& catalog) : catalog_(catalog), clothing_(catalog) {}

    int professionFor(uint32_t seed, MapId district, NpcRole role) const;
    CivilianIdentity identityFor(uint32_t seed, MapId district, std::optional<Species> species = std::nullopt) const;
    CivilianLook generate(const NpcAppearanceRequest& request) const;

private:
    void rollStyles(CivilianIdentity& identity, uint32_t seed) const;
    CivilianIdentity authored(const CharacterAppearanceDefinition& named) const;
    CivilGarment pickGarment(const std::vector<GarmentOption>& options, const ClothingWearer& wearer, const OutfitPreset& preset,
                             uint32_t roll, bool& decided) const;
    void applyRules(const std::vector<OutfitRule>& rules, const ClothingWearer& wearer, const OutfitPreset& preset, uint32_t seed,
                    ClothingSelection& chosen) const;

    const CivilCatalog& catalog_;
    ClothingLayerController clothing_;
};

Appearance civilianAppearance(const CivilianLook& look, const CivilCatalog& catalog);

}

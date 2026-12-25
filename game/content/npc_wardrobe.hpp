#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "game/content/appearance.hpp"

namespace game {

enum class NpcRole : uint8_t;
enum class MapId : uint8_t;

enum class BuildFilter : uint8_t { Any, Feminine, Masculine };

struct WardrobeChoice {
    uint8_t id;
    float weight;
    BuildFilter build = BuildFilter::Any;
};

struct SpeciesChance {
    Species species;
    float weight;
};

struct SliderRange {
    Slider slider;
    float lo, hi;
};

struct ProstheticChance {
    ProstheticSlot slot;
    uint8_t model;
    float chance;
};

struct RoleWardrobe {
    int variants = 1;
    std::vector<SpeciesChance> species;
    float feminineShare = 0.5f;
    std::vector<SliderRange> sliders;
    std::array<std::vector<WardrobeChoice>, EQ_COUNT> items;
    std::vector<WardrobeChoice> hair;
    std::vector<WardrobeChoice> facialHair;
    float facialHairChance = 0;
    std::vector<ProstheticChance> prosthetics;
};

constexpr int NPC_MESH_BUDGET = 34;

constexpr float FEMININE_BUILD_LO = 0.86f, FEMININE_BUILD_HI = 0.96f;
constexpr float MASCULINE_BUILD_LO = 0.04f, MASCULINE_BUILD_HI = 0.16f;

const RoleWardrobe& npcWardrobe(NpcRole role);

bool isFeminineBuild(const Appearance& a);

Appearance composeNpcLook(NpcRole role, int variant);

/** Shares of the townsfolk roles in percent of a district's population (workers fill the rest), the quotas
 * NpcSim::populate counts. */
struct NpcRoleMix {
    int vendor = 7, guard = 8, porter = 8, urchin = 7, beggar = 4, loiterer = 28;
};

const NpcRoleMix& districtRoleMix(MapId map);

}  // namespace game

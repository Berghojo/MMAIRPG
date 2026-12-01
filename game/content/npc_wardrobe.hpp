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

/** What a district's civilians wear: the tops, legwear and hats they pick (weights and build filters as in
 * RoleWardrobe; every top and legwear has a garment glb), how many of them follow the district rather than their
 * role's own clothes, and the district's role mix. */
struct DistrictWardrobe {
    const char* name = "";
    std::vector<WardrobeChoice> tops, trousers, heads;
    float share = 0.7f;
    float hatShare = 0.6f;
    NpcRoleMix roles;
};

const DistrictWardrobe& districtWardrobe(MapId map);

/** Roles whose clothes follow the district (workers, loiterers, urchins); guards, lamplighters, vendors, beggars and
 * the porter automatons keep theirs. */
bool dressesForDistrict(NpcRole role);

/** A civilian's look re-dressed from the district's wardrobe (deterministic in seed): for the glb crowd, which draws
 * any garment combination. Re-dressed pieces drop their own piece colours and take the wearer's. */
Appearance dressForDistrict(const Appearance& look, MapId map, NpcRole role, uint32_t seed);

/** The NPC seed re-aimed (npcVariantOf) at a role variant chosen by how well its clothes suit the district: for the
 * sculpted crowd, which can only draw the prebuilt variants. */
uint32_t districtSeed(MapId map, NpcRole role, uint32_t seed);

/** A look the sculpted crowd builds per district: role variant `variant` re-dressed in the district's top, legwear and
 * hat (DISTRICT_LOOKS per district: a masculine and a feminine worker and loiterer; Atoxic wears Die Tiefe's). */
struct DistrictLook {
    NpcRole role;
    int variant;
    Appearance look;
};
constexpr int DISTRICT_LOOKS = 4;
/** Share of a district's workers and loiterers the sculpted crowd dresses in one of its district looks. */
constexpr float DISTRICT_LOOK_SHARE = 0.5f;

/** The district looks of `map`, deterministic. */
const std::vector<DistrictLook>& districtLooks(MapId map);
/** The distinct district looks of every map: what the sculpted crowd builds next to the role variants. */
std::vector<Appearance> allDistrictLooks();
/** A townsperson's look on the sculpt path (deterministic in seed): DISTRICT_LOOK_SHARE of the district's workers and
 * loiterers wear one of its district looks in their own colours, everyone else their role variant chosen by
 * districtSeed. Its meshKey is always one of the role variants' or allDistrictLooks()'. */
Appearance districtCrowdLook(MapId map, NpcRole role, uint32_t seed);

}  // namespace game

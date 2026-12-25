#include "game/content/npc_wardrobe.hpp"

#include <algorithm>

#include "engine/core/rng.hpp"
#include "game/content/items.hpp"
#include "game/content/maps.hpp"
#include "game/content/model_cache.hpp"
#include "game/sim/npc.hpp"

namespace game {
namespace {

using C = WardrobeChoice;
constexpr BuildFilter FEM = BuildFilter::Feminine;
constexpr int MAX_UNIQUE_ATTEMPTS = 96;

constexpr uint8_t H(Hair h) { return uint8_t(h); }
constexpr uint8_t F(FacialHair f) { return uint8_t(f); }

std::vector<SpeciesChance> humans() { return {{Species::Human, 1}}; }

std::vector<WardrobeChoice> everyday(std::initializer_list<WardrobeChoice> extra = {}) {
    std::vector<WardrobeChoice> out = {
        {uint8_t(Hair::Cropped), 3},  {uint8_t(Hair::SweptBack), 2}, {uint8_t(Hair::SidePart), 3}, {uint8_t(Hair::Curls), 2},
        {uint8_t(Hair::Undercut), 1}, {uint8_t(Hair::Bald), 1},      {uint8_t(Hair::Long), 2, FEM}, {uint8_t(Hair::Bun), 2, FEM},
        {uint8_t(Hair::Ponytail), 2, FEM}, {uint8_t(Hair::Braid), 1, FEM}, {uint8_t(Hair::Topknot), 1}};
    out.insert(out.end(), extra.begin(), extra.end());
    return out;
}

std::vector<WardrobeChoice> commonBeards() {
    return {{F(FacialHair::MuttonChops), 2}, {F(FacialHair::FullBeard), 2}, {F(FacialHair::Goatee), 1},
            {F(FacialHair::Moustache), 3},   {F(FacialHair::Stubble), 2},   {F(FacialHair::ShortBeard), 2}};
}

RoleWardrobe workerWardrobe() {
    RoleWardrobe w;
    w.variants = 8;
    w.species = {{Species::Human, 0.86f}, {Species::Ratfolk, 0.14f}};
    w.feminineShare = 0.3f;
    w.sliders = {{SL_MUSCLE, 0.4f, 0.8f}, {SL_AGE, 0.2f, 0.8f}, {SL_HEIGHT, 0.3f, 0.7f}, {SL_WEIGHT, 0.3f, 0.7f}, {SL_SHOULDERS, 0.4f, 0.7f}};
    w.items[EQ_HEAD] = {{ITEM_NONE, 4}, {IT_FLAT_CAP, 3}, {IT_GOGGLES, 1}, {IT_HOOD, 1}, {IT_GAS_MASK, 1}, {IT_BOWLER, 1}};
    w.items[EQ_SHOULDERS] = {{ITEM_NONE, 8}, {IT_MANTLE, 1}};
    w.items[EQ_TOP] = {{IT_SHIRT, 3},   {IT_APRON, 2},        {IT_WORK_APRON, 3}, {IT_WAISTCOAT, 1},       {IT_JACKET, 1},
                       {IT_STREET_JACKET, 1}, {IT_GREATCOAT, 1}, {IT_JACKET_GAUNTLETS, 1}, {IT_CORSET, 1, FEM}, {IT_CORSET_GLOVES, 1, FEM}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 4}, {IT_BREECHES, 2}, {IT_LEATHER_TROUSERS, 1}, {IT_SKIRT, 2, FEM}, {IT_LEGGINGS, 1, FEM}};
    w.items[EQ_SHOES] = {{IT_WORK_BOOTS, 4}, {IT_BOOTS, 3}, {IT_BUCKLE_BOOTS, 1}};
    w.items[EQ_BACKPACK] = {{ITEM_NONE, 6}, {IT_SATCHEL, 2}, {IT_BOILER, 1}};
    w.hair = everyday();
    w.facialHair = commonBeards();
    w.facialHairChance = 0.5f;
    w.prosthetics = {{P_ARM_R, 2, 0.14f}, {P_ARM_L, 1, 0.05f}};
    return w;
}

RoleWardrobe vendorWardrobe() {
    RoleWardrobe w;
    w.variants = 5;
    w.species = {{Species::Human, 0.9f}, {Species::Ratfolk, 0.1f}};
    w.feminineShare = 0.45f;
    w.sliders = {{SL_MUSCLE, 0.25f, 0.6f}, {SL_AGE, 0.3f, 0.85f}, {SL_WEIGHT, 0.4f, 0.8f}, {SL_HEIGHT, 0.3f, 0.65f}};
    w.items[EQ_HEAD] = {{ITEM_NONE, 3}, {IT_BOWLER, 3}, {IT_FLAT_CAP, 2}, {IT_TOP_HAT, 1}, {IT_GOGGLES, 0.5f}};
    w.items[EQ_SHOULDERS] = {{ITEM_NONE, 6}, {IT_MANTLE, 2}};
    w.items[EQ_TOP] = {{IT_WAISTCOAT, 3}, {IT_WAISTCOAT_SCARF, 3}, {IT_APRON, 3}, {IT_SHIRT, 2}, {IT_STREET_JACKET, 1}, {IT_CORSET, 1, FEM}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 4}, {IT_BREECHES, 2}, {IT_SKIRT, 3, FEM}};
    w.items[EQ_SHOES] = {{IT_BOOTS, 4}, {IT_WORK_BOOTS, 1}, {IT_BUCKLE_BOOTS, 1}};
    w.items[EQ_BACKPACK] = {{ITEM_NONE, 3}, {IT_SATCHEL, 3}};
    w.hair = everyday();
    w.facialHair = commonBeards();
    w.facialHairChance = 0.45f;
    return w;
}

RoleWardrobe lamplighterWardrobe() {
    RoleWardrobe w;
    w.variants = 2;
    w.species = humans();
    w.feminineShare = 0.2f;
    w.sliders = {{SL_MUSCLE, 0.2f, 0.4f}, {SL_AGE, 0.6f, 0.85f}, {SL_HEIGHT, 0.6f, 0.8f}};
    w.items[EQ_HEAD] = {{IT_TOP_HAT, 1}};
    w.items[EQ_SHOULDERS] = {{ITEM_NONE, 3}, {IT_MANTLE, 1}};
    w.items[EQ_TOP] = {{IT_GREATCOAT, 1}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 1}};
    w.items[EQ_SHOES] = {{IT_BOOTS, 3}, {IT_WORK_BOOTS, 1}};
    w.items[EQ_BACKPACK] = {{ITEM_NONE, 2}, {IT_SATCHEL, 1}};
    w.items[EQ_WEAPON] = {{IT_LANTERN_STAFF, 1}};
    w.hair = everyday();
    w.facialHair = {{F(FacialHair::MuttonChops), 4}, {F(FacialHair::Moustache), 2}, {F(FacialHair::FullBeard), 1}};
    w.facialHairChance = 0.85f;
    return w;
}

RoleWardrobe guardWardrobe() {
    RoleWardrobe w;
    w.variants = 5;
    w.species = humans();
    w.feminineShare = 0.25f;
    w.sliders = {{SL_MUSCLE, 0.55f, 0.8f}, {SL_SHOULDERS, 0.55f, 0.7f}, {SL_AGE, 0.2f, 0.6f}, {SL_HEIGHT, 0.5f, 0.8f}};
    w.items[EQ_HEAD] = {{IT_IRON_HELM, 4}, {IT_DOME_HELM, 2}};
    w.items[EQ_SHOULDERS] = {{IT_PAULDRONS, 3}, {IT_PAULDRON, 2}, {IT_ROUNDED_PAULDRONS, 2}, {IT_CRESTED_PAULDRONS, 2}, {IT_ASYM_PAULDRONS, 1}};
    w.items[EQ_TOP] = {{IT_PLATED, 5}, {IT_PLATED_HORN, 2}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 5}, {IT_GREAVES, 2}, {IT_LEATHER_TROUSERS, 1}};
    w.items[EQ_SHOES] = {{IT_HIGH_BOOTS, 4}, {IT_PLATE_BOOTS, 2}, {IT_BUCKLE_BOOTS, 1}};
    w.items[EQ_BACKPACK] = {{ITEM_NONE, 4}, {IT_BOILER, 2}};
    w.items[EQ_WEAPON] = {{IT_SABRE, 1}};
    w.items[EQ_OFFHAND] = {{ITEM_NONE, 5}, {IT_RIOT_SHIELD, 1}};
    w.hair = {{H(Hair::Cropped), 3}, {H(Hair::Bald), 1}, {H(Hair::SweptBack), 1}};
    w.facialHair = commonBeards();
    w.facialHairChance = 0.3f;
    return w;
}

RoleWardrobe beggarWardrobe() {
    RoleWardrobe w;
    w.variants = 3;
    w.species = {{Species::Human, 0.75f}, {Species::Ratfolk, 0.25f}};
    w.feminineShare = 0.3f;
    w.sliders = {{SL_AGE, 0.75f, 1.0f}, {SL_WEIGHT, 0.05f, 0.25f}, {SL_MUSCLE, 0.1f, 0.4f}, {SL_HEIGHT, 0.3f, 0.6f}};
    w.items[EQ_HEAD] = {{IT_HOOD, 3}, {ITEM_NONE, 3}, {IT_FLAT_CAP, 1}};
    w.items[EQ_TOP] = {{IT_RAGS, 6}, {IT_ROBE, 1}, {IT_SHIRT, 1}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 3}, {IT_BREECHES, 2}, {IT_SKIRT, 2, FEM}};
    w.items[EQ_SHOES] = {{ITEM_NONE, 6}, {IT_WORK_BOOTS, 1}};
    w.hair = everyday();
    w.facialHair = {{F(FacialHair::FullBeard), 3}, {F(FacialHair::Stubble), 3}, {F(FacialHair::ShortBeard), 1}};
    w.facialHairChance = 0.6f;
    return w;
}

RoleWardrobe loitererWardrobe() {
    RoleWardrobe w;
    w.variants = 6;
    w.species = {{Species::Human, 0.88f}, {Species::Ratfolk, 0.12f}};
    w.feminineShare = 0.5f;
    w.sliders = {{SL_MUSCLE, 0.2f, 0.55f}, {SL_AGE, 0.3f, 0.85f}, {SL_HEIGHT, 0.35f, 0.75f}, {SL_WEIGHT, 0.3f, 0.7f}};
    w.items[EQ_HEAD] = {{IT_TOP_HAT, 3}, {IT_BOWLER, 3}, {IT_WIDE_HAT, 2}, {ITEM_NONE, 3}, {IT_GOGGLES, 0.5f}};
    w.items[EQ_SHOULDERS] = {{ITEM_NONE, 5}, {IT_MANTLE, 3}};
    w.items[EQ_TOP] = {{IT_GREATCOAT, 3}, {IT_WAISTCOAT, 3}, {IT_WAISTCOAT_SCARF, 2}, {IT_STREET_JACKET, 2}, {IT_DUSTER, 1},
                       {IT_ROBE, 1},      {IT_CORSET, 2, FEM},   {IT_CORSET_GLOVES, 2, FEM}, {IT_SHIRT, 1}};
    w.items[EQ_TROUSERS] = {{IT_TROUSERS, 4}, {IT_BREECHES, 1}, {IT_SKIRT, 3, FEM}, {IT_LEGGINGS, 2, FEM}};
    w.items[EQ_SHOES] = {{IT_BOOTS, 4}, {IT_HIGH_BOOTS, 2}, {IT_BUCKLE_BOOTS, 2}};
    w.items[EQ_BACKPACK] = {{ITEM_NONE, 7}, {IT_SATCHEL, 1}};
    w.hair = everyday();
    w.facialHair = commonBeards();
    w.facialHairChance = 0.5f;
    w.prosthetics = {{P_FACE, FACE_MONOCLE, 0.1f}, {P_FACE, FACE_OCULARS, 0.04f}};
    return w;
}

RoleWardrobe urchinWardrobe() {
    RoleWardrobe w;
    w.variants = 3;
    w.species = {{Species::Human, 0.7f}, {Species::Ratfolk, 0.3f}};
    w.feminineShare = 0.4f;
    w.sliders = {{SL_AGE, 0.0f, 0.05f}, {SL_HEIGHT, 0.0f, 0.15f}, {SL_MUSCLE, 0.2f, 0.3f}, {SL_HEAD, 0.7f, 0.8f}};
    w.items[EQ_HEAD] = {{IT_FLAT_CAP, 4}, {ITEM_NONE, 4}, {IT_GOGGLES, 0.5f}};
    w.items[EQ_TOP] = {{IT_SHIRT, 4}, {IT_RAGS, 3}, {IT_WAISTCOAT, 1}};
    w.items[EQ_TROUSERS] = {{IT_BREECHES, 4}, {IT_TROUSERS, 2}, {IT_SKIRT, 1, FEM}};
    w.items[EQ_SHOES] = {{IT_BOOTS, 3}, {ITEM_NONE, 3}};
    w.hair = everyday();
    return w;
}

RoleWardrobe porterWardrobe() {
    RoleWardrobe w;
    w.variants = 2;
    w.species = {{Species::Automaton, 1}};
    w.sliders = {{SL_HEIGHT, 0.45f, 0.75f}, {SL_MUSCLE, 0.5f, 0.8f}, {SL_SHOULDERS, 0.5f, 0.75f}};
    w.items[EQ_HEAD] = {{ITEM_NONE, 3}, {IT_FLAT_CAP, 2}, {IT_GOGGLES, 1}};
    w.items[EQ_BACKPACK] = {{IT_BOILER, 3}, {ITEM_NONE, 2}, {IT_SATCHEL, 1}};
    w.hair = {{H(Hair::Bald), 1}};
    w.prosthetics = {{P_ARM_L, 1, 0.3f}, {P_ARM_R, 2, 0.3f}};
    return w;
}

const std::array<RoleWardrobe, size_t(NpcRole::Count)>& wardrobes() {
    static const std::array<RoleWardrobe, size_t(NpcRole::Count)> all = {
        workerWardrobe(), vendorWardrobe(), lamplighterWardrobe(), guardWardrobe(),
        beggarWardrobe(), loitererWardrobe(), urchinWardrobe(),    porterWardrobe()};
    return all;
}

bool buildAllows(BuildFilter filter, bool feminine) {
    return filter == BuildFilter::Any || (filter == BuildFilter::Feminine) == feminine;
}

template <typename Fits>
int pickWeighted(mm::Rng& rng, const std::vector<WardrobeChoice>& choices, bool feminine, int fallback, Fits fits) {
    float total = 0;
    for (const WardrobeChoice& c : choices)
        if (buildAllows(c.build, feminine) && fits(c.id)) total += c.weight;
    if (total <= 0) return fallback;
    float roll = float(rng.range(0, total));
    for (const WardrobeChoice& c : choices) {
        if (!buildAllows(c.build, feminine) || !fits(c.id)) continue;
        roll -= c.weight;
        if (roll < 0) return c.id;
    }
    return fallback;
}

Species pickSpecies(mm::Rng& rng, const RoleWardrobe& w) {
    float roll = float(rng.range(0, 1));
    float total = 0;
    for (const SpeciesChance& s : w.species) total += s.weight;
    roll *= total;
    for (const SpeciesChance& s : w.species) {
        roll -= s.weight;
        if (roll < 0) return s.species;
    }
    return w.species.front().species;
}

void applySliders(Appearance& a, mm::Rng& rng, const RoleWardrobe& w, bool feminine) {
    if (a.species != Species::Automaton)
        a.set(SL_BUILD, feminine ? float(rng.range(FEMININE_BUILD_LO, FEMININE_BUILD_HI)) : float(rng.range(MASCULINE_BUILD_LO, MASCULINE_BUILD_HI)));
    for (const SliderRange& r : w.sliders) a.set(r.slider, float(rng.range(r.lo, r.hi)));
}

void applyProsthetics(Appearance& a, mm::Rng& rng, const RoleWardrobe& w) {
    for (const ProstheticChance& p : w.prosthetics) {
        if (!rng.chance(p.chance) || a.prosthetics[p.slot] != 0) continue;
        Appearance with = a;
        with.prosthetics[p.slot] = p.model;
        if (!augmentStats(with).overloaded()) a = with;
    }
}

Appearance composeAttempt(NpcRole role, int variant, int attempt) {
    const RoleWardrobe& w = npcWardrobe(role);
    mm::Rng rng(uint32_t(role) * 977u + uint32_t(variant) * 61u + uint32_t(attempt) * 104729u + 5u);
    const Species species = pickSpecies(rng, w);
    Appearance a = randomAppearance(species, 0x6e7063u + uint32_t(role) * 131u + uint32_t(variant) * 7919u + uint32_t(attempt) * 15485863u);
    a.equipment.fill(0);
    a.prosthetics.fill(0);
    const bool feminine = species != Species::Automaton && rng.chance(w.feminineShare);
    applySliders(a, rng, w, feminine);
    for (int s = 0; s < EQ_COUNT; ++s) {
        const EquipSlot slot = EquipSlot(s);
        a.equipment[size_t(s)] = uint8_t(pickWeighted(rng, w.items[size_t(s)], feminine, ITEM_NONE, [&](int id) { return canEquip(species, id, slot); }));
    }
    const bool bearded = species == Species::Human && !feminine && rng.chance(w.facialHairChance);
    a.styles[size_t(StyleCategory::Hair)] = uint8_t(pickWeighted(rng, w.hair, feminine, 0, [](int) { return true; }));
    a.styles[size_t(StyleCategory::FacialHair)] = bearded ? uint8_t(pickWeighted(rng, w.facialHair, feminine, 0, [](int) { return true; })) : 0;
    applyProsthetics(a, rng, w);
    a.colours.fill(0);
    a.sanitize();
    a.colours.fill(0);
    return a;
}

std::vector<Appearance> composeRole(NpcRole role) {
    std::vector<Appearance> looks;
    for (int v = 0; v < npcWardrobe(role).variants; ++v) {
        Appearance candidate;
        for (int attempt = 0; attempt < MAX_UNIQUE_ATTEMPTS; ++attempt) {
            candidate = composeAttempt(role, v, attempt);
            const uint64_t key = meshKey(candidate);
            const bool taken = std::any_of(looks.begin(), looks.end(), [&](const Appearance& o) { return meshKey(o) == key; });
            if (!taken) break;
        }
        looks.push_back(candidate);
    }
    return looks;
}

const std::vector<Appearance>& composedLooks(NpcRole role) {
    static const std::array<std::vector<Appearance>, size_t(NpcRole::Count)> all = [] {
        std::array<std::vector<Appearance>, size_t(NpcRole::Count)> out;
        for (size_t r = 0; r < out.size(); ++r) out[r] = composeRole(NpcRole(r));
        return out;
    }();
    return all[size_t(role)];
}

const std::array<NpcRoleMix, MAP_COUNT> DISTRICT_ROLES{{{10, 10, 8, 5, 2, 32},
                                                        {4, 6, 14, 8, 5, 14},
                                                        {10, 6, 12, 8, 6, 22},
                                                        {5, 4, 6, 10, 10, 24},
                                                        {5, 10, 10, 3, 2, 30},
                                                        {6, 5, 6, 8, 6, 22},
                                                        {5, 4, 6, 10, 10, 24}}};

}  // namespace

const NpcRoleMix& districtRoleMix(MapId map) { return DISTRICT_ROLES[size_t(map) < size_t(MAP_COUNT) ? size_t(map) : 0]; }

const RoleWardrobe& npcWardrobe(NpcRole role) { return wardrobes()[size_t(role) < wardrobes().size() ? size_t(role) : 0]; }

bool isFeminineBuild(const Appearance& a) { return a.species != Species::Automaton && a.s(SL_BUILD) > 0.5f; }

Appearance composeNpcLook(NpcRole role, int variant) {
    const std::vector<Appearance>& looks = composedLooks(size_t(role) < size_t(NpcRole::Count) ? role : NpcRole::Worker);
    return looks[size_t(std::clamp(variant, 0, int(looks.size()) - 1))];
}

}  // namespace game

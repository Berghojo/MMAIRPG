#include "game/content/npc_wardrobe.hpp"

#include <algorithm>
#include <tuple>

#include "engine/core/rng.hpp"
#include "game/content/items.hpp"
#include "game/content/maps.hpp"
#include "game/content/model_cache.hpp"
#include "game/sim/npc.hpp"

namespace game {
namespace {

using C = WardrobeChoice;
constexpr BuildFilter FEM = BuildFilter::Feminine;
constexpr BuildFilter MASC = BuildFilter::Masculine;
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

DistrictWardrobe innenstadtWardrobe() {
    DistrictWardrobe d;
    d.name = "Innenstadt";
    d.tops = {{IT_WAISTCOAT, 3}, {IT_STREET_JACKET, 3}, {IT_GREATCOAT, 2}, {IT_CORSET, 2, FEM}, {IT_SHIRT, 1}};
    d.trousers = {{IT_TROUSERS, 4}, {IT_SKIRT, 3, FEM}, {IT_BREECHES, 1}};
    d.heads = {{IT_TOP_HAT, 3}, {IT_BOWLER, 3}, {ITEM_NONE, 2}};
    d.roles = {10, 10, 8, 5, 2, 32};
    return d;
}

DistrictWardrobe industriebezirkWardrobe() {
    DistrictWardrobe d;
    d.name = "Industriebezirk";
    d.tops = {{IT_WORK_APRON, 4}, {IT_SHIRT, 3}, {IT_STREET_JACKET, 1}, {IT_WAISTCOAT, 1}};
    d.trousers = {{IT_TROUSERS, 3}, {IT_BREECHES, 2}};
    d.heads = {{IT_FLAT_CAP, 4}, {IT_GOGGLES, 2}, {IT_GAS_MASK, 1}, {ITEM_NONE, 3}};
    d.share = 0.8f;
    d.roles = {4, 6, 14, 8, 5, 14};
    return d;
}

DistrictWardrobe hafenviertelWardrobe() {
    DistrictWardrobe d;
    d.name = "Hafenviertel";
    d.tops = {{IT_SHIRT, 3}, {IT_GREATCOAT, 3}, {IT_WAISTCOAT, 2}, {IT_RAGS, 1}};
    d.trousers = {{IT_BREECHES, 3}, {IT_TROUSERS, 3}, {IT_SKIRT, 1, FEM}};
    d.heads = {{IT_FLAT_CAP, 2}, {IT_HOOD, 2}, {IT_WIDE_HAT, 1}, {ITEM_NONE, 3}};
    d.roles = {10, 6, 12, 8, 6, 22};
    return d;
}

DistrictWardrobe tiefeWardrobe(const char* name) {
    DistrictWardrobe d;
    d.name = name;
    d.tops = {{IT_RAGS, 4}, {IT_WORK_APRON, 2}, {IT_GREATCOAT, 2}, {IT_SHIRT, 1}};
    d.trousers = {{IT_TROUSERS, 2}, {IT_BREECHES, 2}, {IT_SKIRT, 1, FEM}};
    d.heads = {{IT_GAS_MASK, 4}, {IT_HOOD, 3}, {IT_GOGGLES, 2}};
    d.share = 0.8f;
    d.hatShare = 0.8f;
    d.roles = {5, 4, 6, 10, 10, 24};
    return d;
}

DistrictWardrobe wissenschaftWardrobe() {
    DistrictWardrobe d;
    d.name = "Wissenschaftsbezirk";
    d.tops = {{IT_GREATCOAT, 3}, {IT_WAISTCOAT, 3}, {IT_SHIRT, 2}, {IT_CORSET, 1, FEM}};
    d.trousers = {{IT_TROUSERS, 4}, {IT_SKIRT, 2, FEM}};
    d.heads = {{IT_GOGGLES, 3}, {IT_BOWLER, 2}, {ITEM_NONE, 3}};
    d.roles = {5, 10, 10, 3, 2, 30};
    return d;
}

DistrictWardrobe aussenbezirkWardrobe() {
    DistrictWardrobe d;
    d.name = "Aussenbezirk";
    d.tops = {{IT_SHIRT, 3}, {IT_RAGS, 2}, {IT_WORK_APRON, 2}, {IT_WAISTCOAT, 1}};
    d.trousers = {{IT_BREECHES, 3}, {IT_TROUSERS, 3}, {IT_SKIRT, 2, FEM}};
    d.heads = {{IT_FLAT_CAP, 3}, {IT_HOOD, 1}, {IT_WIDE_HAT, 1}, {ITEM_NONE, 4}};
    d.roles = {6, 5, 6, 8, 6, 22};
    return d;
}

const std::array<DistrictWardrobe, MAP_COUNT>& districtWardrobes() {
    static const std::array<DistrictWardrobe, MAP_COUNT> all = {
        innenstadtWardrobe(),   industriebezirkWardrobe(), hafenviertelWardrobe(), tiefeWardrobe("Die Tiefe"),
        wissenschaftWardrobe(), aussenbezirkWardrobe(),    tiefeWardrobe("Atoxic")};
    return all;
}

float choiceWeight(const std::vector<WardrobeChoice>& choices, int id) {
    float w = 0;
    for (const WardrobeChoice& c : choices)
        if (c.id == id) w += c.weight;
    return w;
}

uint32_t districtSalt(MapId map, NpcRole role) { return (uint32_t(map) + 1u) * 0x9e3779b9u ^ (uint32_t(role) + 1u) * 0x85ebca6bu; }

void dressFrom(Appearance& a, const DistrictWardrobe& d, mm::Rng& rng) {
    const bool feminine = isFeminineBuild(a);
    auto dress = [&](EquipSlot slot, const std::vector<WardrobeChoice>& choices) {
        const int current = a.equipment[size_t(slot)];
        const int id = pickWeighted(rng, choices, feminine, current, [&](int item) { return canEquip(a.species, item, slot); });
        if (id == current) return;
        a.equipment[size_t(slot)] = uint8_t(id);
        a.pieceColours[size_t(slot)] = {};
    };
    dress(EQ_TOP, d.tops);
    dress(EQ_TROUSERS, d.trousers);
    if (rng.chance(d.hatShare)) dress(EQ_HEAD, d.heads);
}

uint32_t aimSeed(uint32_t seed, uint32_t chosen, uint32_t n) {
    const uint32_t high = seed >> 8;
    uint32_t aimed = high - high % n + chosen;
    if (aimed > 0xffffffu) aimed -= n;
    return (aimed << 8) | (seed & 0xffu);
}

MapId wardrobeHome(MapId map) { return map == MapId::Atoxic ? MapId::DieTiefe : map; }

constexpr NpcRole DISTRICT_LOOK_ROLES[] = {NpcRole::Worker, NpcRole::Loiterer};

int rankedChoice(const std::vector<WardrobeChoice>& choices, const Appearance& a, EquipSlot slot, int rank) {
    std::vector<WardrobeChoice> fit;
    for (const WardrobeChoice& c : choices)
        if (buildAllows(c.build, isFeminineBuild(a)) && (c.id == ITEM_NONE || canEquip(a.species, c.id, slot))) fit.push_back(c);
    if (fit.empty()) return a.equipment[size_t(slot)];
    std::stable_sort(fit.begin(), fit.end(), [](const WardrobeChoice& x, const WardrobeChoice& y) { return x.weight > y.weight; });
    return fit[size_t(rank) % fit.size()].id;
}

std::vector<DistrictLook> composeDistrictLooks(MapId map) {
    const DistrictWardrobe& d = districtWardrobe(map);
    std::vector<DistrictLook> out;
    int index = 0;
    for (NpcRole role : DISTRICT_LOOK_ROLES) {
        const std::vector<Appearance>& looks = composedLooks(role);
        for (bool feminine : {false, true}) {
            mm::Rng rng(districtSalt(map, role) ^ (feminine ? 0x5bd1e995u : 0x27d4eb2du));
            std::vector<int> fitting;
            for (int v = 0; v < int(looks.size()); ++v)
                if (isFeminineBuild(looks[size_t(v)]) == feminine) fitting.push_back(v);
            if (fitting.empty())
                for (int v = 0; v < int(looks.size()); ++v) fitting.push_back(v);
            const int v = fitting[rng.nextU32() % uint32_t(fitting.size())];
            Appearance dressed = looks[size_t(v)];
            for (int attempt = 0; attempt < 8; ++attempt) {
                dressed = looks[size_t(v)];
                const int rank = index / 2 + attempt;
                for (auto [slot, choices, r] : {std::tuple{EQ_TOP, &d.tops, rank}, std::tuple{EQ_TROUSERS, &d.trousers, rank},
                                               std::tuple{EQ_HEAD, &d.heads, index + attempt}}) {
                    const int id = rankedChoice(*choices, dressed, slot, r);
                    if (id == dressed.equipment[size_t(slot)]) continue;
                    dressed.equipment[size_t(slot)] = uint8_t(id);
                    dressed.pieceColours[size_t(slot)] = {};
                }
                const bool taken = std::any_of(out.begin(), out.end(), [&](const DistrictLook& o) { return meshKey(o.look) == meshKey(dressed); });
                if (dressed.item(EQ_TOP) != looks[size_t(v)].item(EQ_TOP) && !taken) break;
            }
            out.push_back({role, v, dressed});
            ++index;
        }
    }
    return out;
}

}  // namespace

const DistrictWardrobe& districtWardrobe(MapId map) {
    return districtWardrobes()[size_t(map) < size_t(MAP_COUNT) ? size_t(map) : 0];
}

bool dressesForDistrict(NpcRole role) { return role == NpcRole::Worker || role == NpcRole::Loiterer || role == NpcRole::Urchin; }

Appearance dressForDistrict(const Appearance& look, MapId map, NpcRole role, uint32_t seed) {
    if (!dressesForDistrict(role)) return look;
    const DistrictWardrobe& d = districtWardrobe(map);
    mm::Rng rng(seed * 2654435761u ^ districtSalt(map, role));
    if (!rng.chance(d.share)) return look;
    Appearance a = look;
    dressFrom(a, d, rng);
    return a;
}

uint32_t districtSeed(MapId map, NpcRole role, uint32_t seed) {
    if (!dressesForDistrict(role)) return seed;
    const DistrictWardrobe& d = districtWardrobe(map);
    const std::vector<Appearance>& looks = composedLooks(role);
    const uint32_t n = uint32_t(looks.size());
    std::vector<WardrobeChoice> fits;
    for (uint32_t v = 0; v < n; ++v) {
        const Appearance& a = looks[v];
        const float suits = choiceWeight(d.tops, a.equipment[EQ_TOP]) + choiceWeight(d.trousers, a.equipment[EQ_TROUSERS]) +
                            0.5f * choiceWeight(d.heads, a.equipment[EQ_HEAD]);
        fits.push_back({uint8_t(v), 0.5f + suits});
    }
    mm::Rng rng(seed * 2246822519u ^ districtSalt(map, role));
    const uint32_t chosen = uint32_t(pickWeighted(rng, fits, false, int(npcVariantOf(role, seed)), [](int) { return true; }));
    return aimSeed(seed, chosen, n);
}

const std::vector<DistrictLook>& districtLooks(MapId map) {
    static const std::array<std::vector<DistrictLook>, MAP_COUNT> all = [] {
        std::array<std::vector<DistrictLook>, MAP_COUNT> looks;
        for (int m = 0; m < MAP_COUNT; ++m)
            if (wardrobeHome(MapId(m)) == MapId(m)) looks[size_t(m)] = composeDistrictLooks(MapId(m));
        for (int m = 0; m < MAP_COUNT; ++m) looks[size_t(m)] = looks[size_t(wardrobeHome(MapId(m)))];
        return looks;
    }();
    return all[size_t(wardrobeHome(size_t(map) < size_t(MAP_COUNT) ? map : MapId::Innenstadt))];
}

std::vector<Appearance> allDistrictLooks() {
    std::vector<Appearance> out;
    for (int m = 0; m < MAP_COUNT; ++m)
        for (const DistrictLook& d : districtLooks(MapId(m)))
            if (std::none_of(out.begin(), out.end(), [&](const Appearance& o) { return meshKey(o) == meshKey(d.look); })) out.push_back(d.look);
    return out;
}

Appearance districtCrowdLook(MapId map, NpcRole role, uint32_t seed) {
    if (!dressesForDistrict(role)) return npcLook(role, seed);
    std::vector<const DistrictLook*> mine;
    for (const DistrictLook& d : districtLooks(map))
        if (d.role == role) mine.push_back(&d);
    mm::Rng rng(seed * 0x27d4eb2fu ^ districtSalt(wardrobeHome(map), role));
    if (mine.empty() || !rng.chance(DISTRICT_LOOK_SHARE)) return npcLook(role, districtSeed(map, role, seed));
    const DistrictLook& pick = *mine[rng.nextU32() % uint32_t(mine.size())];
    Appearance a = npcLook(role, aimSeed(seed, uint32_t(pick.variant), uint32_t(composedLooks(role).size())));
    for (EquipSlot slot : {EQ_TOP, EQ_TROUSERS, EQ_HEAD}) {
        if (a.equipment[size_t(slot)] == pick.look.equipment[size_t(slot)]) continue;
        a.equipment[size_t(slot)] = pick.look.equipment[size_t(slot)];
        a.pieceColours[size_t(slot)] = {};
    }
    return a;
}

const RoleWardrobe& npcWardrobe(NpcRole role) { return wardrobes()[size_t(role) < wardrobes().size() ? size_t(role) : 0]; }

bool isFeminineBuild(const Appearance& a) { return a.species != Species::Automaton && a.s(SL_BUILD) > 0.5f; }

Appearance composeNpcLook(NpcRole role, int variant) {
    const std::vector<Appearance>& looks = composedLooks(size_t(role) < size_t(NpcRole::Count) ? role : NpcRole::Worker);
    return looks[size_t(std::clamp(variant, 0, int(looks.size()) - 1))];
}

}  // namespace game
